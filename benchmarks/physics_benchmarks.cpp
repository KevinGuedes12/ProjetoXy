#include "engine/simulation/simulation.hpp"
#include "engine/world/terrain/world.hpp"

#include <benchmark/benchmark.h>
#include <algorithm>

namespace {

void PhysicsEmptyTick(benchmark::State& state) {
    xy::Simulation sim(xy::PhysicalTerrain({1024, 1024}, [](xy::WorldMetres) { return xy::TerrainPoint{}; }));
    for (auto iteration : state) {
        (void)iteration;
        benchmark::DoNotOptimize(sim.step());
    }
    state.SetItemsProcessed(state.iterations());
}

void PhysicsScheduler(benchmark::State& state) {
    const xy::Scheduler scheduler({{"mechanics", 1, 0, {}, [](std::uint64_t tick, double dt) {
        benchmark::DoNotOptimize(tick);
        benchmark::DoNotOptimize(dt);
    }}});
    std::uint64_t ticks = 0;
    for (auto iteration : state) {
        (void)iteration;
        scheduler.run(++ticks, 1.0 / 60.0);
    }
}

const xy::PhysicalTerrain& terrain() {
    static const xy::World world([] {
        xy::WorldConfig config;
        config.grid = {256, 256, 32, 10};
        config.seed = 425729344589ULL;
        return config;
    }());
    static const xy::PhysicalTerrain physical(world);
    return physical;
}

void terrain_query(benchmark::State& state, bool inclination) {
    const auto& surface = terrain();
    unsigned index = 0;
    for (auto iteration : state) {
        (void)iteration;
        index = (index + 1) % 1024;
        auto sample = *surface.query({index * 2.0, index * 2.0 + 10.0});
        if (inclination) {
            benchmark::DoNotOptimize(sample.slope_radians());
            benchmark::DoNotOptimize(sample.normal());
        } else {
            benchmark::DoNotOptimize(sample.altitude);
        }
    }
}

void PhysicsAltitude(benchmark::State& state) { terrain_query(state, false); }
void PhysicsSlopeNormal(benchmark::State& state) { terrain_query(state, true); }

void PhysicsAddForce(benchmark::State& state) {
    xy::Mechanics mechanics(terrain());
    const auto id = *mechanics.spawn({xy::Material::granite, 10, {50, 50, 10000}});
    for (auto iteration : state) {
        (void)iteration;
        benchmark::DoNotOptimize(mechanics.apply_force(id, {10, 5, -1}));
    }
}

// In flight at zero gravity isolates the integration path. The contact workload
// uses real height samples, ordinary gravity, and bodies initially at rest.
void update_bodies(benchmark::State& state, bool contact) {
    const auto& surface = terrain();
    xy::Mechanics mechanics(surface, contact ? xy::PhysicalConstants{} : xy::PhysicalConstants{0, 0});
    const auto count = state.range(0);
    for (std::int64_t i = 0; i < count; ++i) {
        const xy::WorldMetres point{20.0 + 20.0 * (i % 100), 20.0 + 20.0 * (i / 100)};
        const double altitude = surface.query(point)->altitude;
        const xy::BodySpec spec{xy::Material::granite, 10, {point.x, point.y, altitude + (contact ? 0 : 100)}};
        if (!mechanics.spawn(spec)) {
            state.SkipWithError("failed to create benchmark body");
            return;
        }
    }
    for (auto iteration : state) {
        (void)iteration;
        mechanics.update(1.0 / 60.0);
        benchmark::ClobberMemory();
    }
    const auto active = std::count_if(mechanics.bodies().begin(), mechanics.bodies().end(),
                                     [](const xy::Body& body) { return body.active; });
    state.counters["ticks/s"] = benchmark::Counter(static_cast<double>(state.iterations()), benchmark::Counter::kIsRate);
    state.counters["active"] = static_cast<double>(active);
    state.counters["live_body_bytes"] = static_cast<double>(count * sizeof(xy::Body));
    state.SetItemsProcessed(state.iterations() * count);
}

void PhysicsIntegration(benchmark::State& state) { update_bodies(state, false); }
void PhysicsContact(benchmark::State& state) { update_bodies(state, true); }

BENCHMARK(PhysicsEmptyTick)->Unit(benchmark::kNanosecond);
BENCHMARK(PhysicsScheduler)->Unit(benchmark::kNanosecond);
BENCHMARK(PhysicsAltitude)->Unit(benchmark::kNanosecond);
BENCHMARK(PhysicsSlopeNormal)->Unit(benchmark::kNanosecond);
BENCHMARK(PhysicsAddForce)->Unit(benchmark::kNanosecond);
BENCHMARK(PhysicsIntegration)->Args({1})->Args({100})->Args({1000})->Args({10000})->Unit(benchmark::kMicrosecond);
BENCHMARK(PhysicsContact)->Args({1})->Args({100})->Args({1000})->Args({10000})->Unit(benchmark::kMicrosecond);

}
