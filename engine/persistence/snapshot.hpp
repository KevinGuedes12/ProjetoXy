#pragma once
#include "engine/persistence/archive.hpp"
#include "engine/simulation/simulation.hpp"
#include "engine/world/terrain/world.hpp"

namespace xy::persistence {
inline constexpr std::uint32_t engine_version = 1503, catalog_version = 2, physics_version = 1;
struct SnapshotIdentity {
    std::uint64_t world{}, revision{};
    bool operator==(const SnapshotIdentity&) const = default;
};
struct SimulationSnapshot {
    ClockConfig clock_config;
    ClockState clock;
    Pending pending;
    std::uint32_t thermal_period{};
    PhysicalConstants constants;
    solar::Planet planet;
    env::Atmosphere air;
    env::Hydrology water;
    env::Climate climate;
    env::Biomes biomes;
    std::uint64_t next_body{}, thermal_steps{};
    std::uint64_t stop_at = std::numeric_limits<std::uint64_t>::max();
    std::vector<Body> bodies;
    std::deque<MatterEvent> events;
    ThermalNetwork laboratory;
    Thermodynamics::Regions regions;
    chemistry::Network chemistry;
    chemistry::bio::Lab biochemistry;
    chemistry::cell::Lab cells;
    MechanicalBalance archived_mechanics;
};
struct LoadedSnapshot {
    SnapshotIdentity identity;
    std::unique_ptr<World> world;
    SimulationSnapshot simulation;
    ArchiveInfo archive;
};
using SnapshotProgress = std::function<void(double)>;
struct SnapshotCodec {
    static SimulationSnapshot capture(const Simulation& simulation);
    static std::unique_ptr<Simulation> restore(const World& world, SimulationSnapshot state, bool paused = true);
    static ArchiveInfo write(const std::filesystem::path& path, SnapshotIdentity identity, const World& world,
        const SimulationSnapshot& state, int level = 3, const SnapshotProgress& progress = {});
    static std::uint32_t saved_engine(const std::filesystem::path& path);
    static LoadedSnapshot read(const std::filesystem::path& path, const SnapshotProgress& progress = {});
private:
    template<class IO, class W> static void terrain(IO& io, W& world, const SnapshotProgress& progress);
    template<class IO, class N> static void network(IO& io, N& net, bool regional);
    template<class IO, class S> static void regions(IO& io, S& state, const Grid& grid, bool legacy);
    template<class IO, class C> static void cellular_state(IO&,C&);
    template<class IO, class C> static void biochemical_state(IO&,C&,std::size_t);
    template<class IO, class C> static void chemical_state(IO& io, C& state);
    template<class IO,class S> static void air_fields(IO&, S&);
    template<class IO,class S> static void water_fields(IO&, S&);
    template<class IO,class S> static void climate_fields(IO&,S&);
    template<class IO,class S> static void soil_fields(IO&,S&);
    template<class IO,class S> static void biome_fields(IO&,S&);
    static ThermalNetwork copy_network(const ThermalNetwork& network);
    static void validate(const World& world, const SimulationSnapshot& state);
};
}
