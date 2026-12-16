#include "engine/world/terrain/world.hpp"

#include <benchmark/benchmark.h>
#include <numeric>
#include <string>
#include <vector>

namespace {

xy::WorldConfig config_for(std::int64_t side) {
    xy::WorldConfig config;
    config.grid.width = side;
    config.grid.height = side;
    config.seed = 425729344589ULL;
    return config;
}

void GenerateChunk(benchmark::State& state) {
    const auto config = config_for(state.range(0));
    const xy::Grid grid(config.grid);
    const auto generator = xy::make_terrain_generator(grid, config.terrain, config.seed);
    const auto layout = *grid.chunk({3, 4});
    std::vector<float> cells(layout.size());
    for (auto iteration : state) {
        (void)iteration;
        generator->generate(layout, cells);
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(layout.size()));
}

void GenerateMultipleChunks(benchmark::State& state) {
    const auto config = config_for(state.range(0));
    const xy::Grid grid(config.grid);
    const auto generator = xy::make_terrain_generator(grid, config.terrain, config.seed);
    std::vector<float> cells(1024);
    constexpr int chunk_batch = 128;
    const auto dimensions = grid.chunk_dimensions();
    for (auto iteration : state) {
        (void)iteration;
        for (int index = 0; index < chunk_batch; ++index) {
            const auto layout = *grid.chunk({(index * 17) % dimensions.x, (index * 17) / dimensions.x % dimensions.y});
            generator->generate(layout, cells);
            benchmark::ClobberMemory();
        }
    }
    state.SetItemsProcessed(state.iterations() * chunk_batch * static_cast<std::int64_t>(cells.size()));
}

void generate_world(benchmark::State& state, const xy::WorldConfig& config) {
    const auto cells = config.grid.width * config.grid.height;
    std::array<double, xy::stage_names.size()> stages{};
    xy::WorldMetrics memory;
    xy::WorldStatistics geography;
    xy::MatterStatistics matter;
    for (auto iteration : state) {
        (void)iteration;
        xy::World world(config);
        benchmark::DoNotOptimize(world);
        memory = world.metrics();
        geography = world.statistics();
        matter = world.matter_statistics();
        for (std::size_t i = 0; i < stages.size(); ++i) { stages[i] += memory.stage_ms[i]; }
    }
    state.SetItemsProcessed(state.iterations() * cells);
    state.SetLabel(std::to_string(config.seed));
    for (std::size_t i = 0; i < stages.size(); ++i) {
        state.counters[std::string(xy::stage_names[i]) + "_ms"] = stages[i] / state.iterations();
    }
    state.counters["land_percent"] = geography.water_cells[0] * 100. / cells;
    state.counters["ocean_percent"] = geography.water_cells[1] * 100. / cells;
    state.counters["lake_percent"] = geography.water_cells[2] * 100. / cells;
    state.counters["river_percent"] = geography.water_cells[3] * 100. / cells;
    state.counters["land_regions"] = geography.connected_regions[0];
    state.counters["ocean_regions"] = geography.connected_regions[1];
    state.counters["lake_regions"] = geography.connected_regions[2];
    state.counters["river_regions"] = geography.connected_regions[3];
    state.counters["elevation_min"] = geography.minimum_elevation;
    state.counters["elevation_max"] = geography.maximum_elevation;
    state.counters["elevation_mean"] = geography.mean_elevation;
    state.counters["max_water_depth"] = geography.maximum_water_depth;
    state.counters["terrain_bytes"] = static_cast<double>(memory.estimated_terrain_bytes);
    state.counters["elevation_bytes"] = static_cast<double>(memory.elevation_bytes);
    state.counters["slope_bytes"] = static_cast<double>(memory.slope_bytes);
    state.counters["hydrology_bytes"] = static_cast<double>(memory.hydrology_bytes);
    state.counters["geology_bytes"] = static_cast<double>(memory.geology_bytes);
    state.counters["surface_bytes"] = static_cast<double>(memory.surface_bytes);
    state.counters["macro_bytes"] = static_cast<double>(memory.macro_bytes);
    state.counters["environment_bytes"] = static_cast<double>(memory.environment_bytes);
    state.counters["strata_bytes"] = static_cast<double>(memory.strata_bytes);
    state.counters["hydrology_scratch_bytes"] = static_cast<double>(memory.estimated_hydrology_scratch_bytes);
    state.counters["solid_bulk_m3"] = matter.solids.bulk_m3;
    state.counters["particle_m3"] = matter.solids.particle_m3;
    state.counters["pore_m3"] = matter.solids.pore_m3;
    state.counters["dry_mass_kg"] = matter.solids.dry_mass_kg;
    state.counters["water_m3"] = matter.water.volume_m3;
    state.counters["water_mass_kg"] = matter.water.mass_kg;
    state.counters["cover_mean_m"] = matter.mean_cover_m;
    state.counters["cover_max_m"] = matter.maximum_cover_m;
    for (std::size_t i = 0; i < geography.material_cells.size(); ++i) {
        state.counters["material_" + std::to_string(i) + "_cells"] = geography.material_cells[i];
    }
    for (std::size_t i = 0; i < geography.slope_cells.size(); ++i) {
        state.counters["slope_" + std::to_string(i) + "_cells"] = geography.slope_cells[i];
    }
}

void GenerateWorld(benchmark::State& state) {
    generate_world(state, config_for(state.range(0)));
}

void GeographicSeeds(benchmark::State& state) {
    constexpr std::array<xy::Seed, 4> seeds{1, 17, 2026, UINT64_MAX};
    auto config = config_for(4096);
    config.seed = seeds[static_cast<std::size_t>(state.range(0))];
    generate_world(state, config);
}

void QueryAltitude(benchmark::State& state) {
    const auto side = state.range(0);
    const xy::World world(config_for(side));
    std::int64_t index = 0;
    for (auto iteration : state) {
        (void)iteration;
        auto height = world.altitude_at({index % side, index * 7 % side});
        benchmark::DoNotOptimize(height);
        index = (index + 17) % side;
    }
}

void ConvertCoordinates(benchmark::State& state) {
    const auto side = state.range(0);
    const xy::Grid grid(config_for(side).grid);
    std::int64_t index = 0;
    for (auto iteration : state) {
        (void)iteration;
        const auto position = grid.cell_center({index, index * 7 % side});
        const auto cell = grid.cell_at(*position);
        const auto chunk = grid.chunk_at(*cell);
        const auto local = grid.local_at(*cell);
        benchmark::DoNotOptimize(grid.global_cell(*chunk, *local));
        index = (index + 17) % side;
    }
}

void ReadChunkCells(benchmark::State& state) {
    const auto config = config_for(state.range(0));
    const xy::World world(config);
    const auto view = *world.chunk({3, 4});
    std::size_t index = 0;
    for (auto iteration : state) {
        (void)iteration;
        auto altitude = view.altitudes[index];
        benchmark::DoNotOptimize(altitude);
        index = (index + 1) % view.altitudes.size();
    }
}

void LookupMaterial(benchmark::State& state) {
    std::size_t id = 0;
    for (auto iteration : state) {
        (void)iteration;
        const auto* record = xy::find_material(static_cast<xy::Material>(id));
        auto density = *record->properties.reference_density_kg_m3.value;
        benchmark::DoNotOptimize(density);
        id = (id + 1) % static_cast<std::size_t>(xy::Material::count);
    }
}

void CalculateMass(benchmark::State& state) {
    double volume = 84.75;
    for (auto iteration : state) {
        (void)iteration;
        benchmark::DoNotOptimize(volume);
        auto mass = xy::mass_kg(1630., volume);
        benchmark::DoNotOptimize(mass);
    }
}

void CalculateVolume(benchmark::State& state) {
    double depth = 1.23;
    for (auto iteration : state) {
        (void)iteration;
        benchmark::DoNotOptimize(depth);
        auto volume = xy::layer_volume_m3(100., depth);
        benchmark::DoNotOptimize(volume);
    }
}

void MatterCell(benchmark::State& state) {
    const auto side = state.range(0);
    const xy::World world(config_for(side));
    std::int64_t cell = 0;
    for (auto iteration : state) {
        (void)iteration;
        auto matter = world.matter_at({cell % side, cell / side});
        auto mass = matter->total_mass_kg;
        benchmark::DoNotOptimize(mass);
        cell = (cell + 737) % (side * side);
    }
}

void world_sizes(benchmark::Benchmark* test) {
    for (auto size : {512, 1024, 2048, 4096}) {
        test->Arg(size);
    }
}

BENCHMARK(GenerateChunk)->Apply(world_sizes)->UseRealTime()->MinTime(0.08);
BENCHMARK(GenerateMultipleChunks)->Apply(world_sizes)->UseRealTime()->MinTime(0.08)->Unit(benchmark::kMillisecond);
BENCHMARK(GenerateWorld)->Apply(world_sizes)->UseRealTime()->Iterations(3)->Unit(benchmark::kMillisecond);
BENCHMARK(GeographicSeeds)->DenseRange(0, 3)->UseRealTime()->Iterations(1)->Unit(benchmark::kMillisecond);
BENCHMARK(QueryAltitude)->Apply(world_sizes)->UseRealTime()->Iterations(1'000'000);
BENCHMARK(ConvertCoordinates)->Apply(world_sizes)->UseRealTime()->MinTime(0.08);
BENCHMARK(ReadChunkCells)->Apply(world_sizes)->UseRealTime()->Iterations(1'000'000);
BENCHMARK(LookupMaterial)->UseRealTime()->MinTime(.20);
BENCHMARK(CalculateMass)->UseRealTime()->MinTime(.20);
BENCHMARK(CalculateVolume)->UseRealTime()->MinTime(.20);
BENCHMARK(MatterCell)->Arg(512)->Arg(4096)->UseRealTime()->Iterations(1'000'000);

}
