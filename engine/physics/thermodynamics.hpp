#pragma once

#include "engine/physics/heat_transfer.hpp"
#include "engine/physics/solar.hpp"
#include "engine/spatial/grid.hpp"

#include <map>

namespace xy {

class World;
namespace env {class Atmosphere; class Hydrology; class Climate;}

struct ThermalLayer {
    ReservoirId id{};
    double depth_m{};
};

using Layers = std::array<ThermalLayer, 3>; // cover, substrate, exposed water
inline ReservoirId exposed(const Layers& cell) {
    return cell[2].id ? cell[2].id : (cell[0].id ? cell[0].id : cell[1].id);
}

struct ThermalRegion {
    ChunkLayout layout;
    std::vector<Layers> cells;
    ThermalNetwork network;
    std::uint64_t radiated_tick{};
    solar::Budget sunlight{};
    std::vector<Vec3> normals{};
    std::vector<double> remainder_j{};
    std::uint64_t air_tick{};
    long double air_j{},short_air_j{};
};

struct ThermalCell {
    double estimated_k{};
    Layers layers{};
    std::array<Reservoir, 3> reservoirs{};
    bool active{};
};

struct RegionalThermalTotals {
    ThermalTotals totals;
    solar::Budget sunlight;
    std::size_t regions{}, memory_bytes{};
    long double internal_j{}, energy_residual{}, mass_residual{};
};

class Thermodynamics {
public:
    static constexpr std::size_t region_limit = 16;
    static constexpr double effective_layer_m = 0.50;
    using Regions = std::map<std::pair<std::int64_t, std::int64_t>, ThermalRegion>;

    explicit Thermodynamics(const World* world = nullptr) : world_(world) {}
    [[nodiscard]] ThermalNetwork& experiment() { return experiment_; }
    [[nodiscard]] const ThermalNetwork& experiment() const { return experiment_; }
    [[nodiscard]] const Regions& regions() const { return regions_; }
    [[nodiscard]] std::optional<ThermalCell> cell(CellCoord coord) const;
    [[nodiscard]] RegionalThermalTotals regional_totals() const;
    [[nodiscard]] std::uint64_t steps() const { return steps_; }
    [[nodiscard]] double processing_ms() const { return processing_ms_; }
    bool activate(ChunkCoord coord);
    void solar_tick(std::uint64_t tick, std::uint32_t hz);
    const solar::Planet& planet() const { return planet_; }
    bool configure_sun(solar::Planet settings, std::uint32_t hz);
    solar::Budget sunlight() const;
    void reset_experiment() { experiment_ = {}; }
    void update(double seconds);

private:
    friend struct persistence::SnapshotCodec;
    friend class env::Atmosphere;
    friend class env::Hydrology;
    friend class Simulation;
    const env::Hydrology* water_{};
    env::Climate* climate_{};
    env::Atmosphere* air_{};
    static void prepare_surfaces(const World&, ThermalRegion&, bool add_water, bool dynamic = false);
    void radiate(std::uint32_t hz);
    solar::Planet planet_;
    std::uint64_t tick_{};
    const World* world_;
    ThermalNetwork experiment_;
    Regions regions_;
    std::uint64_t steps_{};
    double processing_ms_{};
};

}
