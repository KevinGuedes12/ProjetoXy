#pragma once

#include "engine/physics/matter.hpp"
#include "engine/world/generation/geography.hpp"
#include "engine/world/generation/terrain_generator.hpp"

namespace xy {

inline constexpr std::uint32_t strata_generator_version = 2;
inline constexpr double maximum_accounted_depth_m = 5000.;
using CoverCentimetres = std::uint16_t;

struct StrataConfig {
    double accounted_depth_m = 100.;
    std::uint32_t version = strata_generator_version;
    double active_depth() const { return version==1 ? accounted_depth_m : std::min(20.,accounted_depth_m); }
};

// An immutable control lattice, shared across chunks. No volumetric raster.
struct RegionalGeology {
    static constexpr int stride = 64;
    struct Node { float folding, facies; };
    int pitch{};
    std::vector<Node> nodes;
    void build(const GridConfig&, StrataConfig, Seed);
    Node sample(CellCoord) const;
};

struct SubsurfaceEdit {
    std::uint32_t cell{};
    std::uint8_t layer{};
    double permeability_m2{};
    bool operator==(const SubsurfaceEdit&) const = default;
};
struct StratumReading {
    double permeability_m2{}, heat_capacity_j_kg_k{}, conductivity_w_m_k{}, temperature_k{},
           pressure_pa{}, pore_capacity_m3{};
};
struct SolidLayer {
    Material material;
    double top_m, bottom_m, thickness_m;
};

struct GeologicalColumn {
    std::vector<SolidLayer> layers;
    double surface_m, lower_boundary_m, accounted_depth_m;
};

struct ColumnMatter {
    GeologicalColumn geology;
    std::vector<SolidInventory> layers;
    SolidInventory solids;
    WaterInventory water;
    double total_mass_kg{};
};

struct MaterialAmount {
    double volume_m3{}, mass_kg{};
};

struct MatterStatistics {
    SolidInventory solids;
    WaterInventory water;
    double total_mass_kg{};
    double minimum_cover_m{}, maximum_cover_m{}, mean_cover_m{};
    std::array<MaterialAmount, static_cast<std::size_t>(Material::count)> by_material{};
};

struct StrataInputs {
    const Grid& grid;
    const TerrainGenerator& macro;
    std::span<const float> terrain; // Chunk storage order.
    std::span<const std::uint8_t> slopes; // The remaining rasters are row-major.
    std::span<const Material> surface;
    std::span<const Material> bedrock;
    const Drainage& drainage;
    const WaterDistance& water_distance;
};

[[nodiscard]] bool valid_accounted_depth(double depth_m) noexcept;
[[nodiscard]] constexpr double cover_metres(CoverCentimetres cm) noexcept { return cm / 100.; }
[[nodiscard]] GeologicalColumn make_column(double terrain_m, double depth_m, double cover_m,
                                            Material surface, Material substrate);
void stratify(GeologicalColumn&, const RegionalGeology&, CellCoord, double slope);
[[nodiscard]] ColumnMatter inventory_at(const GeologicalColumn& column, double area_m2, double water_depth_m);
[[nodiscard]] std::vector<CoverCentimetres> generate_cover(const StrataInputs& inputs,
    double depth_m, Seed seed, const StageProgress& progress);
[[nodiscard]] MatterStatistics summarize_matter(const Grid& grid, std::span<const CoverCentimetres> cover,
    std::span<const Material> surface, std::span<const Material> bedrock, std::span<const float> packed_terrain,
    const Drainage& drainage, double depth_m, double area_m2, const StageProgress& progress,
    const RegionalGeology& regions = {}, std::span<const std::uint8_t> slopes = {});

}
