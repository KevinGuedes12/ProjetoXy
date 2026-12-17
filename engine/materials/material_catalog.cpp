#include "engine/materials/material_catalog.hpp"
#include "engine/materials/water_thermal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace xy {
namespace {

constexpr auto known(double value) { return Property{PropertyStatus::known, value}; }
constexpr auto approximate(double value) { return Property{PropertyStatus::approximate, value}; }
constexpr Property unavailable{PropertyStatus::not_applicable, std::nullopt};

constexpr MaterialRecord solid(Material id, std::string_view name, MaterialCategory category,
                               double particle, double pores) {
    MaterialRecord record{id, name, category, PhysicalState::solid, {}};
    const auto bulk = approximate(particle * (1.0 - pores));
    record.properties.reference_density_kg_m3 = bulk;
    record.properties.dry_bulk_density_kg_m3 = bulk;
    record.properties.particle_density_kg_m3 = approximate(particle);
    record.properties.porosity = approximate(pores);
    return record;
}

constexpr auto catalog = [] {
    using C = MaterialCategory;
    std::array result{
        solid(Material::rock, "Rocha genérica", C::consolidated, 2700., .035),
        solid(Material::granite, "Granito", C::consolidated, 2670., .012),
        solid(Material::basalt, "Basalto", C::consolidated, 2970., .025),
        solid(Material::limestone, "Calcário", C::sedimentary, 2710., .08),
        solid(Material::sandstone, "Arenito", C::sedimentary, 2650., .16),
        solid(Material::clay, "Argila", C::sedimentary, 2720., .48),
        solid(Material::gravel, "Cascalho", C::granular, 2660., .34),
        solid(Material::sand, "Areia", C::granular, 2650., .40),
        solid(Material::sediment, "Sedimentos", C::sedimentary, 2680., .47),
        solid(Material::mineral_soil, "Solo mineral", C::soil, 2650., .48),
        MaterialRecord{Material::water, "Água", C::liquid, PhysicalState::liquid, {}},
    };
    // Effective shortwave reflectance and thermal infrared emissivity (different bands).
    constexpr RadiativeProperties surfaces[]{
        {.20,.93}, {.25,.92}, {.12,.95}, {.35,.94}, {.30,.91}, {.23,.95},
        {.22,.93}, {.40,.90}, {.18,.95}, {.25,.94}, {.07,.96}
    };
    static_assert(std::size(surfaces) == std::size(result));
    for (std::size_t i = 0; i < result.size(); ++i) result[i].properties.radiation = surfaces[i];
    auto& granite = result[static_cast<std::size_t>(Material::granite)].properties;
    granite.compressive_strength_pa = approximate(145.e6);
    granite.tensile_strength_pa = approximate(9.e6);

    auto& basalt = result[static_cast<std::size_t>(Material::basalt)].properties;
    basalt.compressive_strength_pa = approximate(200.e6);
    basalt.tensile_strength_pa = approximate(14.e6);

    // Representative intrinsic permeabilities in m². Preserve explicit layer
    // overrides (including sealed strata) in World::stratum_at.
    constexpr std::array<double,10> permeabilities{1e-18,1e-19,1e-16,1e-14,1e-13,
        1e-18,1e-10,4e-12,1e-15,1e-13};
    for(unsigned i=0;i<permeabilities.size();++i)
        result[i].properties.intrinsic_permeability_m2=approximate(permeabilities[i]);
    auto& sand=result[static_cast<unsigned>(Material::sand)].properties;
    sand.internal_friction_degrees = approximate(33.);
    result[static_cast<std::size_t>(Material::gravel)].properties.internal_friction_degrees = approximate(35.);

    auto& water = result[static_cast<std::size_t>(Material::water)].properties;
    water.reference_density_kg_m3 = known(998.2);
    water.specific_heat_j_kg_k = approximate(WaterThermal::liquid_cp);
    water.thermal_conductivity_w_m_k = approximate(WaterThermal::liquid_k);
    water.particle_density_kg_m3 = water.dry_bulk_density_kg_m3 = water.porosity =
        water.intrinsic_permeability_m2 = water.compressive_strength_pa = water.tensile_strength_pa =
        water.cohesion_pa = water.internal_friction_degrees = water.friction_coefficient = water.hardness = unavailable;
    // Representative dry samples near room temperature. Granular conductivity is
    // an effective bulk value, including dry pore space.
    constexpr double solid_cp[]{800, 840, 840, 710, 795, 850, 800, 830, 800, 800};
    constexpr double solid_k[]{2.5, 3.0, 1.9, 2.5, 2.3, 0.35, 0.45, 0.30, 0.38, 0.40};
    for (std::size_t i = 0; i < std::size(solid_cp); ++i) {
        auto& props = result[i].properties;
        props.specific_heat_j_kg_k = approximate(solid_cp[i]);
        props.thermal_conductivity_w_m_k = approximate(solid_k[i]);
        props.thermal_reference_temperature_k = approximate(293.15);
    }
    water.thermal_reference_temperature_k = approximate(293.15);
    return result;
}();

static_assert(catalog.size() == static_cast<std::size_t>(Material::count));
static_assert([] {
    for (std::size_t i = 0; i < catalog.size(); ++i) {
        if (static_cast<std::size_t>(catalog[i].id) != i) { return false; }
    }
    return true;
}());

bool numeric(Property property) noexcept {
    return property.status == PropertyStatus::known || property.status == PropertyStatus::approximate;
}

bool in_range(Property property, double low = 0., double high = std::numeric_limits<double>::max()) noexcept {
    if (!numeric(property)) {
        return !property.value &&
            (property.status == PropertyStatus::unknown || property.status == PropertyStatus::not_applicable);
    }
    return property.value && std::isfinite(*property.value) && *property.value >= low && *property.value <= high;
}

bool matches(double first, double second) noexcept {
    return std::abs(first - second) <= 1.e-6 * std::max(1., std::abs(second));
}

}

std::span<const MaterialRecord> material_catalog() noexcept { return catalog; }

const MaterialRecord* find_material(Material id) noexcept {
    const auto index = static_cast<std::size_t>(id);
    return index < catalog.size() ? &catalog[index] : nullptr;
}

std::string_view material_name(Material id) noexcept {
    const auto* record = find_material(id);
    return record ? record->name : "Material desconhecido";
}

bool valid_material_properties(const MaterialRecord& material) noexcept {
    const auto& p = material.properties;
    const auto tiny = std::numeric_limits<double>::min();
    if (!p.radiation.valid() || material.name.empty() || !find_material(material.id) ||
        static_cast<unsigned>(material.category) > static_cast<unsigned>(MaterialCategory::liquid) ||
        !in_range(p.reference_density_kg_m3, tiny) || !p.reference_density_kg_m3.value ||
        !in_range(p.specific_heat_j_kg_k, tiny) || !in_range(p.thermal_conductivity_w_m_k, tiny) ||
        !in_range(p.thermal_reference_temperature_k, 0.0)) {
        return false;
    }
    const std::array solid_only{p.particle_density_kg_m3, p.dry_bulk_density_kg_m3, p.porosity,
        p.intrinsic_permeability_m2, p.compressive_strength_pa, p.tensile_strength_pa, p.cohesion_pa,
        p.internal_friction_degrees, p.friction_coefficient, p.hardness};
    if (material.state == PhysicalState::liquid) {
        return material.category == MaterialCategory::liquid && p.hardness_scale == HardnessScale::unspecified &&
            std::ranges::all_of(solid_only, [](Property q) { return q.status == PropertyStatus::not_applicable && !q.value; });
    }
    if (material.state != PhysicalState::solid || material.category == MaterialCategory::liquid ||
        !in_range(p.particle_density_kg_m3, tiny) || !p.particle_density_kg_m3.value ||
        !in_range(p.dry_bulk_density_kg_m3, tiny) || !p.dry_bulk_density_kg_m3.value ||
        !in_range(p.porosity, 0., std::nextafter(1., 0.)) || !p.porosity.value ||
        !in_range(p.intrinsic_permeability_m2) || !in_range(p.compressive_strength_pa) ||
        !in_range(p.tensile_strength_pa) || !in_range(p.cohesion_pa) ||
        !in_range(p.internal_friction_degrees, 0., 90.) || !in_range(p.friction_coefficient) ||
        !in_range(p.hardness, 1., 10.) ||
        (p.hardness.value ? p.hardness_scale != HardnessScale::mohs : p.hardness_scale != HardnessScale::unspecified)) {
        return false;
    }
    const auto bulk = *p.particle_density_kg_m3.value * (1. - *p.porosity.value);
    return matches(*p.dry_bulk_density_kg_m3.value, bulk) && matches(*p.reference_density_kg_m3.value, bulk);
}

}
