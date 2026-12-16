#include "engine/simulation/simulation.hpp"
#include "engine/world/terrain/world.hpp"

#include <benchmark/benchmark.h>

namespace {
void SolarSky(benchmark::State& state) {
    double t{};
    for (auto _ : state) {
        auto s = xy::solar::sky({}, t += 60);
        benchmark::DoNotOptimize(s);
    }
}
void SolarExchange(benchmark::State& state) {
    auto sample = *xy::thermal_state(xy::Material::sand, 75000, 300);
    auto optics = xy::solar::properties(sample.material);
    for (auto _ : state) {
        auto result = xy::solar::exchange(sample, optics, 1000, 100, 1, 3);
        benchmark::DoNotOptimize(result);
        sample.stored_j = result.stored_j;
    }
}
void SolarRegions(benchmark::State& state) {
    xy::WorldConfig c;
    c.seed = 425729344589;
    c.grid = {128,128,32,10};
    xy::World world(c);
    xy::Simulation sim(xy::PhysicalTerrain(world), {}, {}, &world);
    for (int i=0; i<state.range(0); ++i)
        if (!sim.thermal().activate({i%4,i/4})) { state.SkipWithError("activation"); return; }
    std::uint64_t ticks{};
    for (auto _ : state) {
        if (state.range(1)) {
            for (int i=0; i<60; ++i) sim.step();
        } else sim.thermal().solar_tick(ticks+=60, 60);
        benchmark::ClobberMemory();
    }
    state.counters["KiB"] = double(sim.thermal().regional_totals().memory_bytes) / 1024;
}
BENCHMARK(SolarSky);
BENCHMARK(SolarExchange);
BENCHMARK(SolarRegions)->ArgsProduct({{1,4,16},{0,1}})->Unit(benchmark::kMicrosecond);
}
