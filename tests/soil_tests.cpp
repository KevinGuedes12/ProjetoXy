#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <numeric>
namespace xy::env {
namespace {
using persistence::SnapshotCodec;
TEST(Soil, WaterIonProductAndApplicability) {
    EXPECT_NEAR(*chemistry::aqueous_ph(298.15,0,0),7.,1e-10);
    EXPECT_NEAR(*chemistry::aqueous_ph(273.15,0,0),7.475,1e-10);
    EXPECT_NEAR(*chemistry::aqueous_ph(323.15,0,0),6.63,1e-10);
    EXPECT_NEAR(*chemistry::aqueous_ph(298.15,-.001,.001),11,1e-7);
    EXPECT_FALSE(chemistry::aqueous_ph(260,0,0));
    EXPECT_FALSE(chemistry::aqueous_ph(298.15,0,.1));
    EXPECT_FALSE(chemistry::aqueous_ph(360,0,0));
}
TEST(Soil, CalciteDissolvesReprecipitatesAndNeverExceedsInventory) {
    SoilStore s; SoilState counters;
    s.solid[0]=1;
    mineral_equilibrium(s,1000,298.15,86400,counters);
    EXPECT_NEAR(s.solution[0],1000*std::pow(10.,-4.24),1.e-8);
    mineral_equilibrium(s,10,298.15,10,counters);
    EXPECT_GT(counters.precipitated,0);
    EXPECT_NEAR(s.solid[0]+s.solution[0],1.,1.e-12);
    mineral_equilibrium(s,0,0,1,counters);
    EXPECT_EQ(s.solid[0],1.);
}
TEST(Soil, RetentionDrainageNutrientsSedimentAndEnergyConserve) {
    WorldConfig cfg; cfg.grid={16,8,8,10}; cfg.seed=137;
    World w(cfg);
    Atmosphere a(&w,9.81);
    auto g=std::make_shared<DrainageGraph>();
    g->rho=1000;g->side=10;g->g=9.81;
    g->profiles.resize(2); g->catchments={{0},{1}};
    for(int i=0;i<2;++i) {
        Basin b;
        b.area=6400; b.column=i; b.cells=64; b.pore_kg=1.e6; b.bulk_m3=6400;
        b.bottom=b.mean=b.top=i ? 0:5;
        b.intake_kg_s=20;
        g->basins.push_back(b);
        auto& x=g->profiles[i];
        x.sample(Material::sand,Material::basalt,1,.1,6400,30);x.finalize(6400);
    }
    g->links.push_back({0,1,5,1,0});
    WaterState d;
    d.pools.resize(2); d.clouds.resize(2); d.soil.stocks.resize(2);
    d.pools[0].soil=d.ledger.initial=8e5;
    d.pools[0].soil_j=d.ledger.initial_j=thermal_state(Material::water,8e5,293.15)->stored_j;
    Hydrology h(g,d);
    // An exposed damp surface can evaporate. Once the flat basin is
    // completely flooded only its open water exchanges vapour.
    h.step(10,a);
    const auto exposed=h.state().soil.evap;
    ASSERT_GT(exposed,0);
    ASSERT_TRUE(h.add(0,1e6,293.15));
    ASSERT_TRUE(h.add_salt(0,Salt::nitrate,400));
    ASSERT_FALSE(h.add_salt(0,Salt::calcite,10));
    for(int i=0;i<50;++i) h.step(10,a);
    const auto& b=h.state().soil;
    EXPECT_GT(b.drained,0);
    EXPECT_EQ(exposed,b.evap);
    EXPECT_GT(b.leached,0);
    EXPECT_GT(b.stocks[1].mobile[1],0);
    EXPECT_GT(h.soil(0).erosion,0);
    EXPECT_GT(h.soil(1).deposit,0);
    EXPECT_GT(h.soil(1).change,0);
    EXPECT_GT(h.soil(0).unknown,0);
    EXPECT_GT(h.soil(0).available[3],0);
    EXPECT_TRUE(Requirements{}.accepts(h.soil(0)));
    auto need=Requirements{}; need.min_mol_kg[4]=.001;
    EXPECT_FALSE(need.accepts(h.soil(0)));
    EXPECT_TRUE(Hydrology::valid_soil(*g,h.state()));
    const auto r=h.totals(a);
    EXPECT_LT(std::abs(r.error_j/r.energy),1.e-11);
    EXPECT_LT(std::abs(r.error/r.natural()),1.e-11);
    double mol=0;
    for(auto& x:b.stocks) mol+=x.solid[1]+x.solution[1]+x.mobile[1];
    EXPECT_NEAR(mol,400,1.e-10);
    auto bad=h.state(); bad.soil.stocks[0].deposit[0]+=4;
    EXPECT_FALSE(Hydrology::valid_soil(*g,bad));
}
TEST(Soil, OriginalGeologyAndUnknownFractionAcrossSeeds) {
    for(Seed seed:{17,91,1187}) {
        WorldConfig c; c.grid={75,43,16,10}; c.seed=seed; c.strata.accounted_depth_m=20;
        World w(c); Simulation s{PhysicalTerrain(w)};
        const auto& h=s.water();
        double kg=0,unmapped=0;
        for(Node i=0;i<s.air().size();++i) {
            auto v=h.regional_soil(i);
            EXPECT_NEAR(std::accumulate(v.fractions.begin(),v.fractions.end(),0.),1.,1e-10);
            EXPECT_LT(v.ph,0);
            EXPECT_EQ(v.fertility,0);
            kg+=v.solid_kg; unmapped+=v.unknown;
        }
        EXPECT_NEAR(kg/w.matter_statistics().solids.dry_mass_kg,1.,1e-11);
        EXPECT_GT(unmapped,0);
        EXPECT_LE(unmapped,kg);
    }
}
TEST(Soil, LegacyClimateAndNewMineralRecordsResumeExactly) {
    const auto src=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.12.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(src),1200);
    auto f=SnapshotCodec::read(src);
    auto a=SnapshotCodec::restore(*f.world,std::move(f.simulation));
    EXPECT_GT(a->climate().state().updates,0);
    ASSERT_TRUE(a->water().add_salt(0,Salt::sulfate,5));
    for(int i=0;i<3251;++i) a->step();
    auto path=std::filesystem::temp_directory_path()/("xy-soil-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(path,{1,2},*f.world,SnapshotCodec::capture(*a));
    auto l=SnapshotCodec::read(path);
    std::filesystem::remove(path);
    auto b=SnapshotCodec::restore(*l.world,std::move(l.simulation));
    for(int i=0;i<3600;++i){a->step();b->step();}
    EXPECT_EQ(a->climate().state(),b->climate().state());
    EXPECT_EQ(a->water().state(),b->water().state());
}
}
}
