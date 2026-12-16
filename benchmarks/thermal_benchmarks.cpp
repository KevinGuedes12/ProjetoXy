#include "engine/simulation/scheduler.hpp"
#include "engine/physics/thermodynamics.hpp"

#include <benchmark/benchmark.h>

namespace {

void ThermalReadPhase(benchmark::State& state) {
    xy::ThermalState water{xy::Material::water, 1.0, xy::WaterThermal::fusion};
    for (auto iteration : state) {
        (void)iteration;
        water.stored_j = water.stored_j >= xy::WaterThermal::saturated_vapour_h ? 0 : water.stored_j + 166750;
        benchmark::DoNotOptimize(xy::phase_reading(water));
    }
}

void ThermalEnergyLedger(benchmark::State& state) {
    xy::ThermalNetwork lab;
    const auto id = lab.add_initial(*xy::thermal_state(xy::Material::water, 1, 293.15));
    for (auto iteration : state) {
        (void)iteration;
        benchmark::DoNotOptimize(lab.apply_energy(id, 41.8));
        benchmark::DoNotOptimize(lab.apply_energy(id, -41.8));
    }
    state.SetItemsProcessed(2 * state.iterations());
}

void ThermalSchedulerDispatch(benchmark::State& state) {
    xy::Thermodynamics thermal;
    const xy::Scheduler scheduler({
        {"mechanics", 1, 0, {}, [](std::uint64_t, double) {}},
        {"thermal", 60, 1, {"mechanics"}, [&](std::uint64_t, double dt) { thermal.update(dt); }},
    });
    std::uint64_t tick = 0;
    for (auto iteration : state) {
        (void)iteration;
        scheduler.run(tick += 60, 1.0 / 60.0);
        benchmark::DoNotOptimize(thermal.steps());
    }
}

void ThermalNetworkStep(benchmark::State& state) {
    xy::ThermalNetwork lab;
    const auto count = static_cast<xy::ReservoirId>(state.range(0));
    for (xy::ReservoirId i = 1; i <= count; ++i) {
        const auto t = 285.15 + static_cast<double>(i % 2) * 50;
        const auto id = lab.add_initial(*xy::thermal_state(xy::Material::water, 50, t));
        if (id != i || (i > 1 && !lab.connect(i - 1, i, 0.01, .01, .01))) {
            state.SkipWithError("thermal network setup failed");
            return;
        }
    }
    if (count == 1) lab.set_power(1, 0.001);
    else lab.set_boundary(xy::ThermalBoundary::isolated);
    lab.update(1);
    for (auto iteration : state) {
        (void)iteration;
        lab.update(1);
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * count);
    state.counters["buffer_bytes"] = static_cast<double>(lab.memory_bytes());
    state.counters["contacts"] = count - 1;
    state.counters["relative_error"] = static_cast<double>(lab.energy_balance().relative_error(lab.totals().total_j()));
}

BENCHMARK(ThermalReadPhase)->Unit(benchmark::kNanosecond);
BENCHMARK(ThermalEnergyLedger)->Unit(benchmark::kNanosecond);
BENCHMARK(ThermalSchedulerDispatch)->Unit(benchmark::kNanosecond);
BENCHMARK(ThermalNetworkStep)->Arg(1)->Arg(2)->Arg(100)->Arg(1000)->Arg(10000)->Arg(100000)->Unit(benchmark::kMicrosecond);

}
