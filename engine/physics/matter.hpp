#pragma once

#include "engine/materials/material_catalog.hpp"

namespace xy {

struct VolumePartition {
    double particle_m3{}, pore_m3{};
};

struct SolidInventory {
    double bulk_m3{}, particle_m3{}, pore_m3{}, dry_mass_kg{};
};

struct WaterInventory {
    double volume_m3{}, mass_kg{};
};

[[nodiscard]] double horizontal_area_m2(double side_m);
[[nodiscard]] double layer_volume_m3(double area_m2, double thickness_m);
[[nodiscard]] double mass_kg(double density_kg_m3, double volume_m3);
[[nodiscard]] VolumePartition partition_volume(double bulk_m3, double porosity);
[[nodiscard]] SolidInventory solid_inventory(double bulk_m3, double particle_density_kg_m3, double porosity);
[[nodiscard]] SolidInventory solid_inventory(double bulk_m3, Material id);
[[nodiscard]] WaterInventory water_inventory(double area_m2, double depth_m);

}
