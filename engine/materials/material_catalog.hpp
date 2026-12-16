#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace xy {

enum class Material : std::uint8_t {
    rock = 0, granite = 1, basalt = 2, limestone = 3, sandstone = 4,
    clay = 5, gravel = 6, sand = 7, sediment = 8, mineral_soil = 9, water = 10, count
};

enum class MaterialCategory : std::uint8_t { consolidated, granular, sedimentary, soil, liquid };
enum class PhysicalState : std::uint8_t { solid, liquid, gas };
enum class PropertyStatus : std::uint8_t { known, approximate, unknown, not_applicable };
enum class HardnessScale : std::uint8_t { unspecified, mohs };

struct Property {
    PropertyStatus status{PropertyStatus::unknown};
    std::optional<double> value;
};

struct RadiativeProperties {
    double albedo{}, emissivity{};
    bool valid() const {
        return albedo >= 0 && albedo <= 1 && emissivity >= 0 && emissivity <= 1;
    }
};

inline constexpr RadiativeProperties ice_radiation{.35, .96};

struct MaterialProperties {
    RadiativeProperties radiation;
    Property reference_density_kg_m3;
    Property particle_density_kg_m3;
    Property dry_bulk_density_kg_m3;
    Property porosity;
    Property intrinsic_permeability_m2;
    Property specific_heat_j_kg_k;
    Property thermal_conductivity_w_m_k;
    Property compressive_strength_pa;
    Property tensile_strength_pa;
    Property cohesion_pa;
    Property internal_friction_degrees;
    Property friction_coefficient;
    Property hardness;
    HardnessScale hardness_scale{HardnessScale::unspecified};
    Property thermal_reference_temperature_k;
};

struct MaterialRecord {
    Material id;
    std::string_view name;
    MaterialCategory category;
    PhysicalState state;
    MaterialProperties properties;
};

[[nodiscard]] std::span<const MaterialRecord> material_catalog() noexcept;
[[nodiscard]] const MaterialRecord* find_material(Material id) noexcept;
[[nodiscard]] std::string_view material_name(Material id) noexcept;
[[nodiscard]] bool valid_material_properties(const MaterialRecord& material) noexcept;

}
