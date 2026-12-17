#include "engine/persistence/snapshot.hpp"
#include "engine/environment/habitat.hpp"
#include <gtest/gtest.h>
#include <cmath>
#include <iostream>

namespace xy::env {
namespace {
using persistence::SnapshotCodec;
WorldConfig sample_config(int side=32) {
    WorldConfig c;c.seed=425729344589ull;c.grid={side,side,32,10};c.strata.accounted_depth_m=100;
    return c;
}

TEST(Cycles, ChargeBalanceTemperatureCarbonAndPhosphate) {
    Salts n{};
    EXPECT_EQ(speciate(300,0,n).quality,Quality::unknown);
    EXPECT_EQ(speciate(240,1,n).quality,Quality::outside);
    EXPECT_NEAR(speciate(273.15,1,n).ph,7.475,1e-10);
    EXPECT_NEAR(speciate(298.15,1,n).ph,7,1e-10);
    EXPECT_NEAR(speciate(323.15,1,n).ph,6.63,1e-10);
    n[aqueous_co2]=1.4e-5;
    const auto acid=speciate(298.15,1,n);
    ASSERT_EQ(acid.quality,Quality::calculated);
    EXPECT_NEAR(acid.ph,5.64,.05);
    EXPECT_GT(acid.hco3,acid.co3);
    n[0]=1e-5;n[3]=1e-5;n[apatite]=1e-7;
    auto mixed=speciate(298.15,1,n);
    EXPECT_NEAR(mixed.dic,2.4e-5,1.e-12);
    EXPECT_GT(mixed.buffer,acid.buffer);
    EXPECT_GT(mixed.ph,acid.ph);
    EXPECT_NEAR(mixed.residual,0.,1e-11);
    EXPECT_NEAR(mixed.alk,2.07e-5,1e-12);
    EXPECT_EQ(speciate(284,1,n).quality,Quality::estimated);
    n[2]=1;
    EXPECT_EQ(speciate(298.15,1,n).quality,Quality::outside);
    n[3]=NAN;
    EXPECT_EQ(speciate(298.15,1,n).quality,Quality::unknown);
}

TEST(Cycles, MineralRindNeverUnlocksBuriedRock) {
    SoilProfile covered,rock;
    covered.sample(Material::sand,Material::limestone,20,.1,100,0);
    rock.sample(Material::limestone,Material::limestone,20,.1,100,0);
    double mass=0;
    for(unsigned j=0;j<3;++j) {
        EXPECT_EQ(covered.accessory[j],0);
        EXPECT_GT(rock.accessory[j],0);
        mass+=rock.accessory[j]*trace_molar_kg[j];
    }
    EXPECT_LT(mass,rock.rock_kg[unsigned(Material::limestone)]*.001/20*
        chemistry::material_composition(Material::limestone).unknown);
    EXPECT_EQ(rock.reserve(1),0);
}

struct Column {
    World w{sample_config()};
    Atmosphere a{&w,9.81};
    std::shared_ptr<DrainageGraph> g=std::make_shared<DrainageGraph>();
    WaterState seed;
    Column() {
        g->rho=1000;g->side=10;g->g=9.81;g->width=32;g->catchments={{0}};
        auto& b=g->basins.emplace_back();b.cells=1024;b.area=102400;b.pore_kg=1e6;
        b.bulk_m3=2e6;b.intake_kg_s=50;b.bottom=-80;b.mean=b.top=0;
        auto& profile=g->profiles.emplace_back();
        profile.sample(Material::limestone,Material::limestone,20,.1,b.area,10);
        profile.finalize(b.area);
        g->layers.resize(1);
        g->layers[0][0]={20,30,5.e5,2e-7};g->layers[0][1]={30,50,1.e6,1.e-7};
        auto& s=seed.soil.stocks.emplace_back();
        for(unsigned j=0;j<mineral_count;++j) s.solid[j]=profile.reserve(j);
        s.last_k=271;
        auto& p=seed.pools.emplace_back();
        p.soil=seed.ledger.initial=8e5;
        p.soil_j=seed.ledger.initial_j=thermal_state(Material::water,p.soil,293.15)->stored_j;
        seed.clouds.resize(1);
    }
};

TEST(Cycles, WeatheringAdsorptionHenryRechargeSpringsAndMass) {
    Column c;
    Hydrology h(c.g,c.seed);
    // The first pulse is held on clay and does not reach the lower bed.
    h.geochemistry(3600,c.a);
    ASSERT_GT(h.state().soil.stocks[0].adsorbed,0);
    ASSERT_EQ(h.state().soil.deep.at(0)[1].kg,0);
    for(int hour=1;hour<24;++hour) h.geochemistry(3600,c.a);
    auto& state=h.state().soil;
    auto& s=state.stocks[0];
    EXPECT_GT(s.cycles,0);
    EXPECT_GT(s.weathered_kg,0);
    EXPECT_GT(s.adsorbed,0);
    EXPECT_GT(s.fragments[0],0);
    EXPECT_GT(s.solution[apatite],0);
    EXPECT_GT(s.solution[anhydrite],0);
    EXPECT_GT(s.solution[goethite],0);
    EXPECT_GT(h.soil(0).available[4],0);
    EXPECT_GT(h.soil(0).available[5],0);
    EXPECT_EQ(h.soil(0).available[3],0);
    EXPECT_GT(state.percolated,0);
    EXPECT_GT(state.springs,0);
    ASSERT_EQ(state.deep.size(),1u);
    EXPECT_GT(state.deep.at(0)[0].solution[apatite],0);
    EXPECT_GT(state.deep.at(0)[1].kg,0);
    EXPECT_GT(s.mobile[anhydrite],0);
    EXPECT_GT(h.soil(0).groundwater,0);
    EXPECT_TRUE(h.valid_soil(*c.g,h.state()));
    auto r=h.totals(c.a);
    EXPECT_NEAR(r.error/r.natural(),0,1e-11);
    EXPECT_NEAR(r.error_j/r.energy,0,1e-11);
    for(auto gas:{co2,nitrogen}) {
        EXPECT_GT(h.dissolved_gases()[gas],0);
        EXPECT_NEAR(c.a.at(0).kg[gas]+h.dissolved_gases()[gas],c.a.ledger().initial.kg[gas],1.e-5);
    }
    auto bad=h.state();bad.soil.deep[0][1].solution[apatite]+=1;
    EXPECT_FALSE(h.valid_soil(*c.g,bad));
    bad=h.state();bad.soil.stocks[0].adsorbed+=1;
    EXPECT_FALSE(h.valid_soil(*c.g,bad));
}

TEST(Cycles, SealedBedAndOutgassingHaveFiniteSources) {
    Column c;c.g->layers[0][0].conductivity=0;
    auto& s=c.seed.soil.stocks[0];
    s.solution[aqueous_co2]=500;
    s.solution[aqueous_n2]=1000;
    s.solid[apatite]-=10;
    s.solution[apatite]=10;
    Hydrology h(c.g,c.seed);
    auto initial=h.dissolved_gases();
    h.geochemistry(3600,c.a);
    EXPECT_TRUE(h.state().soil.deep.empty());
    EXPECT_GT(h.state().soil.precipitated,0);
    EXPECT_TRUE(h.valid_soil(*c.g,h.state()));
    for(auto gas:{co2,nitrogen}) {
        EXPECT_LT(h.dissolved_gases()[gas],initial[gas]);
        EXPECT_NEAR(c.a.at(0).kg[gas]+h.dissolved_gases()[gas],c.a.ledger().initial.kg[gas]+initial[gas],1.e-5);
    }
}

TEST(Cycles, MarineEquilibriumConservesAndRespectsSills) {
    auto g=std::make_shared<DrainageGraph>();g->rho=1000;g->side=10;
    WaterState d;d.clouds.resize(1);d.pools.resize(3);d.soil.stocks.resize(3);
    for(unsigned i=0;i<3;++i) {
        auto& b=g->basins.emplace_back();b.area=100;b.cells=1;b.kind=WaterKind::ocean;
        g->ocean.push_back(i);
        auto& p=d.pools[i];p.kg=i==0?400000:200000;
        p.j=thermal_state(Material::water,p.kg,290+i)->stored_j;
    }
    d.soil.stocks[0].mobile[3]=100;
    g->links={{0,1,1,1,0},{1,2,5,1,0}};g->marine={0,1};
    Hydrology h(g,d);
    h.balance_sea();
    EXPECT_EQ(h.read(0).level,3);EXPECT_EQ(h.read(1).level,3);
    EXPECT_EQ(h.read(2).level,2);
    EXPECT_DOUBLE_EQ(h.at(0).j+h.at(1).j,d.pools[0].j+d.pools[1].j);
    EXPECT_DOUBLE_EQ(h.state().soil.stocks[1].mobile[3],25);
    EXPECT_EQ(h.state().soil.stocks[0].mobile[3],75);
}

TEST(Cycles, SparseAndFullTraversalAgreeBitForBitWithParallelWakeups) {
    World w(sample_config(512));Atmosphere a(&w,9.81),b=a;
    Hydrology fast(&w,a,9.81),all=fast;
    fast.parallelism(4); all.parallelism(1);all.full_scan(true);
    ASSERT_GT(fast.graph().links.size(),1024u);
    auto id=fast.graph().index({20,50});
    for(int step=0;step<80;++step) {
        if(step==20) for(auto* h:{&all,&fast}) {
            ASSERT_TRUE(h->add(id,1.e8,300));ASSERT_TRUE(h->add_salt(id,Salt::nitrate,1));
        }
        fast.step(10,a);all.step(10,b);
        if(step==45) {fast.geochemistry(3600,a);all.geochemistry(3600,b);}
        ASSERT_TRUE(fast.state()==all.state())<<step;
    }
    EXPECT_EQ(a.totals().kg,b.totals().kg);
    EXPECT_EQ(all.processed_links(),fast.considered_links());
    EXPECT_LT(fast.processed_links(),all.processed_links());
    std::cout<<"XY_EDGES "<<fast.processed_links()<<" / "<<all.processed_links()<<"\n";
}

TEST(Cycles, ResumeWithActiveAquiferAndOlder143Snapshot) {
    const auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.14.3.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1403);
    auto old=SnapshotCodec::read(path);
    EXPECT_TRUE(old.simulation.water.state().soil.deep.empty());
    ASSERT_TRUE(Hydrology::valid_soil(old.simulation.water.graph(),old.simulation.water.state()));
    World w(sample_config(256));Simulation s(PhysicalTerrain(w),{60,600},{},&w);
    s.clock().turbo(true);s.clock().start();
    while(s.clock().state().ticks<216000) s.process_due(216000);
    ASSERT_FALSE(s.water().state().soil.deep.empty());
    auto file=std::filesystem::temp_directory_path()/("xy-cycle-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(file,{1,4},w,SnapshotCodec::capture(s));
    auto loaded=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    auto restored=SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    for(auto* sim:{&s,restored.get()}) {
        sim->clock().turbo(true);ASSERT_TRUE(sim->clock().resume());
        while(sim->clock().state().ticks<432000) sim->process_due(432000);
    }
    EXPECT_TRUE(restored->water().state()==s.water().state());
    EXPECT_EQ(restored->air().totals().kg,s.air().totals().kg);
    EXPECT_EQ(restored->climate().state(),s.climate().state());
}

TEST(Cycles, ChemicalHistoryIsIndependentOfTemperatureAndOtherBasins) {
    auto p=Profile::soil();
    Evidence e{};e.local=true;e.water=1;e.kelvin=290;e.pa=101325;e.rh=.5;e.sun=50;e.seconds=86400;
    e.partial=p.minimum_pa;e.accessible=p.min_available_mol_m2;e.ph=7;
    EXPECT_EQ(evaluate(e,p).status(),Suitability::unknown);
    e.chemical_seconds=86400;e.chemical_swing=2;
    EXPECT_EQ(evaluate(e,p).status(),Suitability::incompatible);
    e.chemical_swing=.2;
    EXPECT_EQ(evaluate(e,p).status(),Suitability::compatible);
    auto second=e;e.accessible[3]=0;second.accessible[4]=0;
    EXPECT_NE(evaluate(e,p).status(),Suitability::compatible);
    EXPECT_NE(evaluate(second,p).status(),Suitability::compatible);
}
}
}
