#include "engine/physics/matter.hpp"

#include <cmath>
#include <stdexcept>

namespace xy {
namespace {

bool nonnegative(double value) noexcept { return std::isfinite(value) && value >= 0.; }

double multiply(double first, double second) {
    if (!nonnegative(first) || !nonnegative(second)) {
        throw std::invalid_argument("Grandeza fisica negativa ou nao finita.");
    }
    const auto value = first * second;
    if (!std::isfinite(value)) { throw std::overflow_error("Produto de grandezas fora da faixa numerica."); }
    return value;
}

}

double horizontal_area_m2(double side_m) {
    if (!(side_m > 0.)) { throw std::invalid_argument("O lado da celula deve ser positivo."); }
    const auto area = multiply(side_m, side_m);
    if (area == 0.) { throw std::underflow_error("Area da celula abaixo da faixa numerica."); }
    return area;
}

double layer_volume_m3(double area_m2, double thickness_m) {
    return multiply(area_m2, thickness_m);
}

double mass_kg(double density_kg_m3, double volume_m3) {
    if (!(density_kg_m3 > 0.)) { throw std::invalid_argument("A densidade deve ser positiva."); }
    return multiply(density_kg_m3, volume_m3);
}

VolumePartition partition_volume(double bulk_m3, double porosity) {
    if (!(porosity >= 0. && porosity <= 1.)) {
        throw std::invalid_argument("A porosidade deve estar entre zero e um.");
    }
    const auto pores = multiply(bulk_m3, porosity);
    return {bulk_m3 - pores, pores};
}

SolidInventory solid_inventory(double bulk_m3, double particle_density_kg_m3, double porosity) {
    const auto partition = partition_volume(bulk_m3, porosity);
    return {bulk_m3, partition.particle_m3, partition.pore_m3,
        mass_kg(particle_density_kg_m3, partition.particle_m3)};
}

SolidInventory solid_inventory(double bulk_m3, Material id) {
    const auto* material = find_material(id);
    if (!material || material->state != PhysicalState::solid) {
        throw std::invalid_argument("O inventario de camada exige um material solido cadastrado.");
    }
    return solid_inventory(bulk_m3, *material->properties.particle_density_kg_m3.value,
                           *material->properties.porosity.value);
}

WaterInventory water_inventory(double area_m2, double depth_m) {
    const auto volume = layer_volume_m3(area_m2, depth_m);
    return {volume, mass_kg(*find_material(Material::water)->properties.reference_density_kg_m3.value, volume)};
}

}
