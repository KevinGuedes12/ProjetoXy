#pragma once

#include "engine/geology/strata.hpp"
#include "engine/world/generation/terrain_generator.hpp"
#include "engine/world/generation/geography.hpp"

#include "engine/simulation/clock.hpp"
#include <string>
#include <optional>
#include <span>
#include <vector>

namespace xy {

namespace env { class Hydrology; }
namespace persistence { struct SnapshotCodec; }

inline constexpr std::uint32_t world_config_version = 4;

enum class GenerationStage : std::uint8_t {
    macro, elevation, slope, hydrology, geology, surface, environment, statistics,
    strata, matter_statistics, count
};
inline constexpr std::array stage_names{"macro", "elevation", "slope", "hydrology", "geology",
                                         "surface", "environment", "statistics", "strata", "matter_statistics"};
static_assert(stage_names.size() == static_cast<std::size_t>(GenerationStage::count));
using GenerationProgress = std::function<void(GenerationStage, float)>;

struct WorldConfig {
    GridConfig grid;
    TerrainConfig terrain;
    HydrologyConfig hydrology;
    StrataConfig strata;
    Seed seed{};
    std::size_t max_terrain_bytes = 256u * 1024u * 1024u;
    std::string name;
    std::uint32_t generator_version = terrain_generator_version;
    ClockConfig clock{60,64};
    unsigned initial_base = 60;
    void validate() const;
};

struct WorldMetrics {
    double generation_ms{};
    std::size_t estimated_terrain_bytes{};
    std::array<double, static_cast<std::size_t>(GenerationStage::count)> stage_ms{};
    std::size_t elevation_bytes{}, slope_bytes{}, hydrology_bytes{}, geology_bytes{},
        surface_bytes{}, macro_bytes{}, environment_bytes{};
    std::size_t estimated_hydrology_scratch_bytes{};
    std::size_t strata_bytes{};
};

struct WorldStatistics {
    float minimum_elevation{}, maximum_elevation{}, maximum_water_depth{};
    double mean_elevation{};
    std::array<std::uint32_t, 4> water_cells{};
    std::array<std::uint32_t, 4> connected_regions{};
    std::array<std::uint32_t, static_cast<std::size_t>(Material::count)> material_cells{};
    std::array<std::uint32_t, 4> slope_cells{};
};

struct SurfaceSample {
    float elevation, slope_degrees, water_depth;
    Material geology, material;
    WaterKind water;
    std::uint8_t drainage_strength;
};

struct CellInspection {
    SurfaceSample surface;
    float water_surface, drainage_elevation;
    FlowDir drainage_direction;
    Landform landform;
    MacroSample macro;
    EnvironmentSample environment;
};

struct ChunkView {
    ChunkLayout layout;
    std::span<const float> altitudes;
};

class World {
public:
    explicit World(WorldConfig config, const GenerationProgress& progress = {});
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    [[nodiscard]] const WorldConfig& config() const noexcept { return config_; }
    [[nodiscard]] const Grid& grid() const noexcept { return grid_; }
    [[nodiscard]] const WorldMetrics& metrics() const noexcept { return metrics_; }
    [[nodiscard]] const WorldStatistics& statistics() const noexcept { return statistics_; }
    [[nodiscard]] const MatterStatistics& matter_statistics() const noexcept { return matter_statistics_; }
    [[nodiscard]] double cell_area_m2() const noexcept { return cell_area_m2_; }
    [[nodiscard]] std::optional<float> altitude_at(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<SurfaceSample> surface_at(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<CellInspection> inspect(CellCoord cell) const noexcept;
    [[nodiscard]] EnvironmentSample environment_at(CellCoord cell) const noexcept { return environment_.sample(cell); }
    [[nodiscard]] std::optional<double> cover_at(CellCoord cell) const noexcept {
        if(!grid_.contains(cell)) return {};
        return cover_metres(cover_[row_index(cell)]);
    }
    [[nodiscard]] std::optional<GeologicalColumn> column_at(CellCoord cell) const;
    // Edit only during exclusive world preparation. Permeability is independent of dry mass.
    static constexpr unsigned max_subsurface_edits = 65536;
    bool set_permeability(CellCoord, unsigned layer, double m2);
    std::span<const SubsurfaceEdit> subsurface_edits() const { return edits_; }
    std::optional<StratumReading> stratum_at(CellCoord, double depth_m) const;
    [[nodiscard]] std::optional<ColumnMatter> matter_at(CellCoord cell) const;
    [[nodiscard]] MacroSample macro_at(CellCoord cell) const noexcept { return generator_->macro_at(cell); }
    [[nodiscard]] TerrainGradient gradient_at(CellCoord cell) const noexcept;
    [[nodiscard]] Seed visual_seed() const noexcept { return visual_seed_; }
    // The view is valid for the lifetime of this world and is immutable.
    [[nodiscard]] std::optional<ChunkView> chunk(ChunkCoord coord) const noexcept;

private:
    friend struct persistence::SnapshotCodec;
    friend class env::Hydrology;
    struct RestoreTag {};
    World(WorldConfig config, RestoreTag);
    void measure_storage();
    [[nodiscard]] std::size_t row_index(CellCoord cell) const noexcept;
    [[nodiscard]] Landform landform_at(CellCoord cell, const SurfaceSample& sample, float spill) const noexcept;
    void summarize(const StageProgress& progress);

    WorldConfig config_;
    Grid grid_;
    std::unique_ptr<TerrainGenerator> generator_;
    std::vector<float> terrain_;
    std::vector<std::uint8_t> slopes_;
    Drainage drainage_;
    std::vector<Material> geology_, surface_;
    EnvironmentMap environment_;
    std::vector<CoverCentimetres> cover_;
    RegionalGeology regions_;
    std::vector<SubsurfaceEdit> edits_;
    WorldMetrics metrics_;
    WorldStatistics statistics_;
    MatterStatistics matter_statistics_;
    double cell_area_m2_{};
    Seed visual_seed_{};
};

}
