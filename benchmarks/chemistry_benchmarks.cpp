#include "engine/chemistry/network.hpp"

#include <benchmark/benchmark.h>
#include <chrono>
#include <stdexcept>

namespace xy::chemistry {
namespace {
using S = SpeciesId;
using R = ReactionId;

Network prepare(std::size_t count, bool active) {
    Network network;
    for (std::size_t i = 0; i < count; ++i) {
        const Id id = network.create(reference_k, .02);
        if (!id || !network.add(id, S::water, 1000) || !network.add(id, S::salt, 30) ||
            (active && !network.enable(id, R::dissolution, true)))
            throw std::runtime_error("Cannot prepare benchmark network");
    }
    return network;
}

void BM_ChemCatalog(benchmark::State& state) {
    unsigned i = 1;
    for (auto _ : state) {
        benchmark::DoNotOptimize(element(i));
        benchmark::DoNotOptimize(species(static_cast<S>(1 + i % (species_slots - 1))));
        if (++i > element_count) i = 1;
    }
    state.SetItemsProcessed(state.iterations() * 2);
}
BENCHMARK(BM_ChemCatalog);

void BM_ChemTransfer(benchmark::State& state) {
    auto net = prepare(2, false);
    Id from = 1, to = 2;
    for (auto _ : state) {
        if (!net.transfer(from, to, S::salt, .1)) { state.SkipWithError("transfer failed"); break; }
        std::swap(from, to);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_ChemTransfer);

void BM_ChemStoichiometry(benchmark::State& state) {
    const auto net = prepare(1, false);
    const auto& reaction = reactions()[2];
    const auto& stock = *net.get(1);
    for (auto _ : state) {
        benchmark::DoNotOptimize(limiting_extent(stock, reaction));
        benchmark::DoNotOptimize(balanced(reaction.reactants, reaction.products));
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_ChemStoichiometry);

void BM_ChemElements(benchmark::State& state) {
    const auto net = prepare(state.range(0), false);
    for (auto _ : state) {
        const auto balance = net.balance();
        benchmark::DoNotOptimize(balance.current.elemental_mol());
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
    state.counters["model_bytes"] = static_cast<double>(net.memory_bytes());
}
BENCHMARK(BM_ChemElements)->Arg(100)->Arg(1000)->Arg(10000)->Arg(100000);

void BM_ChemActiveQuarterSecond(benchmark::State& state) {
    const auto initial = prepare(state.range(0), true);
    for (auto _ : state) {
        auto network = initial;
        const auto begin = std::chrono::steady_clock::now();
        network.update(.25);
        const auto end = std::chrono::steady_clock::now();
        state.SetIterationTime(std::chrono::duration<double>(end - begin).count());
        auto retained_heat = network.get(static_cast<Id>(state.range(0)))->thermal_j;
        benchmark::DoNotOptimize(retained_heat);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
    state.counters["model_bytes"] = static_cast<double>(initial.memory_bytes());
}
BENCHMARK(BM_ChemActiveQuarterSecond)->Arg(100)->Arg(1000)->Arg(10000)->Arg(100000)->UseManualTime();
}
}
