#include "engine/persistence/snapshot.hpp"
#include <benchmark/benchmark.h>
namespace {
xy::WorldConfig environment_config(int side) {
    xy::WorldConfig c;
    c.grid={side,side,32,10};
    c.seed=425729344589;
    return c;
}
const xy::World& measured_world(int side) {
    static const xy::World small(environment_config(128));
    static const xy::World large(environment_config(4096));
    return side==128 ? small : large;
}
void AirStep(benchmark::State& state) {
    const auto& w=measured_world(int(state.range(0)));
    xy::env::Atmosphere air(&w,9.81);
    air.pressure(0,160000);
    for(auto _ : state) { air.update(5); benchmark::ClobberMemory(); }
    state.counters["regions"]=double(air.size());
}
void WaterStep(benchmark::State& state) {
    const auto& w=measured_world(int(state.range(0)));
    xy::env::Atmosphere a(&w,9.81);
    xy::env::Hydrology h(&w,a,9.81);
    const auto& g=h.graph();
    const bool mix=state.range(1);
    for(auto _ : state) {
        if(mix) {a.update(5); a.update(5);}
        h.step(10,a);
        benchmark::ClobberMemory();
    }
    state.counters["basins"]=double(g.basins.size());
    state.counters["passes"]=double(g.links.size());
    for(unsigned k=0;k<5;++k) state.counters["river"+std::to_string(k)]=g.river_receivers[k];
}
void Integrated(benchmark::State& state) {
    const auto& w=measured_world(4096);
    xy::Simulation s(xy::PhysicalTerrain(w),{}, {}, &w);
    if(!s.spawn({xy::Material::granite,10,{20480,20480,10000},{2,1,0},0})) return state.SkipWithError("spawn");
    for(int i=0;i<4;++i) if(!s.thermal().activate({64+i,64})) return state.SkipWithError("thermal");
    auto& c=s.chemistry();
    using Id=xy::chemistry::SpeciesId;
    for(int i=0;i<100;++i) {
        auto id=c.create(298.15,1);
        if(!c.add(id,Id::water,1000) || !c.add(id,Id::salt,30) ||
            !c.enable(id,xy::chemistry::ReactionId::dissolution,true)) return state.SkipWithError("chemical");
    }
    for(auto _ : state) for(int j=0;j<600;++j) s.step();
    auto biomes=s.biomes();
    biomes.update(60ull*xy::env::Biomes::period,s.air(),s.water(),s.climate(),s.thermal().planet());
    state.counters["biomes_ms"]=biomes.ms();
    state.counters["climate_ms"]=s.climate().ms();
    state.counters["soil_ms"]=s.water().soil_ms();
    state.counters["air_ms"]=s.air().ms();
    state.counters["water_ms"]=s.water().ms();
    state.counters["thermal_ms"]=s.thermal().processing_ms();
}
void ModuleStep(benchmark::State& state) {
    const auto& world=measured_world(4096);
    xy::Mechanics m{xy::PhysicalTerrain(world)};
    xy::Thermodynamics t(&world);
    xy::chemistry::Network c;
    using Id=xy::chemistry::SpeciesId;
    for(int i=0;i<4;++i) if(!t.activate({64+i,64})) return state.SkipWithError("region");
    if(!m.spawn({xy::Material::granite,10,{20480,20480,10000},{2,1,0},0})) return state.SkipWithError("spawn");
    for(int i=0;i<100;++i) {
        auto id=c.create(298.15,1);
        if(!c.add(id,Id::water,1000) || !c.add(id,Id::salt,30) ||
            !c.enable(id,xy::chemistry::ReactionId::dissolution,true)) return state.SkipWithError("chemical");
    }
    std::uint64_t tick=0;
    for(auto _ : state) {
        switch(state.range(0)) {
            case 0: m.update(1./60); break;
            case 1: c.update(.25); break;
            case 2: t.solar_tick(tick+=60,60); break;
            case 3: t.update(1.); break;
        }
        benchmark::ClobberMemory();
    }
}
BENCHMARK(ModuleStep)->DenseRange(0,3)->Unit(benchmark::kMicrosecond);
BENCHMARK(WaterStep)->Args({128,0})->Args({128,1})->Args({4096,0})->Args({4096,1})->Unit(benchmark::kMillisecond);
BENCHMARK(Integrated)->Unit(benchmark::kMillisecond);
BENCHMARK(AirStep)->Arg(128)->Arg(4096)->Unit(benchmark::kMicrosecond);
}
