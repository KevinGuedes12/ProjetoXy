#include "engine/resources/estimator.hpp"
#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <cmath>

namespace xy {
namespace {
using namespace resources;
using persistence::SnapshotCodec;
WorldConfig model(double depth=100.,int chunk=32) {
    WorldConfig c;
    c.name="Cânion";
    c.grid={97,69,chunk,10};
    c.seed=425729344589ULL;
    c.strata.accounted_depth_m=depth;
    return c;
}
TEST(DynamicWorld, LimitsBeforeAllocationAndPartialChunks) {
    EXPECT_EQ(WorldConfig{}.strata.accounted_depth_m,100.);
    auto c=model();
    for(auto x:{std::int64_t(0),std::int64_t(-1),world_max_side+1,std::numeric_limits<std::int64_t>::max()}) {
        c.grid.width=x;
        EXPECT_THROW(ResourceEstimator::predict(c,{}),std::invalid_argument);
    }
    c=model();
    for(double d:{0.,-.01,5000.01,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
        c.strata.accounted_depth_m=d;
        EXPECT_THROW(c.validate(),std::invalid_argument);
    }
    c=model();
    c.grid.metres_per_cell=1e25;
    EXPECT_THROW(c.validate(),std::invalid_argument);
    World w(model());
    ASSERT_TRUE(w.chunk({3,2}));
    EXPECT_EQ(w.grid().chunk_count(),12u);
    EXPECT_EQ(w.chunk({3,2})->altitudes.size(),5u);
    Simulation sim{PhysicalTerrain(w)};
    EXPECT_TRUE(sim.thermal().activate({3,2}));
    ASSERT_TRUE(sim.step());
    c=model(.01);
    c.grid.width=c.grid.height=1;
    World tiny(c);
    Simulation single{PhysicalTerrain(tiny)};
    EXPECT_TRUE(single.step());
    EXPECT_EQ(tiny.matter_at({0,0})->solids.bulk_m3,1.);
}

TEST(DynamicWorld, AllPresetsAndDepthsAreBounded) {
    for(auto [x,y]:std::vector<std::pair<int,int>>{{256,256},{512,512},{1024,1024},{2048,2048},{4096,4096},
        {512,1024},{2048,4096}}) {
        double previous=0;
        for(int d:{20,100,500,1000,5000}) {
            auto c=model(d);
            c.grid={x,y,32,10};
            auto e=ResourceEstimator::predict(c,{});
            EXPECT_EQ(e.cells,double(x)*y);
            EXPECT_EQ(e.chunks,(x/32)*(y/32));
            EXPECT_DOUBLE_EQ(e.width_km,x*.01);
            EXPECT_NEAR(e.volume,double(x)*y*d/1.e7,1.e-9);
            EXPECT_LT(e.peak,2800);
            EXPECT_GT(e.save,0);
            EXPECT_LT(e.save,e.raw);
            EXPECT_GT(e.peak,e.ram);
            if(previous) EXPECT_EQ(e.ram,previous);
            previous=e.ram;
        }
    }
}

TEST(DynamicWorld, DeepGeologyIgnoresTilingAndConservesEveryMaterial) {
    World w(model(5000)), retiled(model(5000,17)), short_world(model(100));
    std::array<long double,static_cast<unsigned>(Material::count)> kg{};
    double changed=0;
    for(int y=0;y<69;++y) for(int x=0;x<97;++x) {
        const CellCoord p{x,y};
        auto m=*w.matter_at(p);
        auto other=*retiled.column_at(p);
        auto shallow=*short_world.column_at(p);
        auto& layers=m.geology.layers;
        ASSERT_EQ(layers.size(),8u);
        ASSERT_EQ(other.layers.size(),layers.size());
        EXPECT_EQ(layers[0].top_m,w.altitude_at(p));
        EXPECT_EQ(layers.back().bottom_m,m.geology.lower_boundary_m);
        EXPECT_NEAR(m.solids.bulk_m3,500000,1e-8);
        for(unsigned i=0;i<layers.size();++i) {
            auto& l=layers[i];
            EXPECT_GE(l.thickness_m,0.);
            EXPECT_EQ(l.material,other.layers[i].material);
            EXPECT_EQ(l.bottom_m,other.layers[i].bottom_m);
            if(i) EXPECT_EQ(l.top_m,layers[i-1].bottom_m);
            if(i<shallow.layers.size()) {
                EXPECT_EQ(l.material,shallow.layers[i].material);
                EXPECT_EQ(l.top_m,shallow.layers[i].top_m);
                EXPECT_EQ(std::max(l.bottom_m,shallow.lower_boundary_m),shallow.layers[i].bottom_m);
            }
            kg[unsigned(l.material)]+=m.layers[i].dry_mass_kg;
        }
        changed+=layers[2].thickness_m!=w.column_at({0,0})->layers[2].thickness_m;
    }
    EXPECT_GT(changed,1000);
    for(unsigned i=0;i<unsigned(Material::water);++i)
        EXPECT_NEAR(double(kg[i]),w.matter_statistics().by_material[i].mass_kg,1e-11*(1+double(kg[i])));
    EXPECT_EQ(w.metrics().strata_bytes,short_world.metrics().strata_bytes);
    EXPECT_FALSE(w.stratum_at({97,0},10));
    EXPECT_FALSE(w.stratum_at({0,0},5001));
    EXPECT_FALSE(w.stratum_at({0,0},-1));
    double pressure=-1;
    for(double d:{0.,.5,20.,50.,100.,500.,1000.,5000.}) {
        auto a=w.stratum_at({31,32},d);
        ASSERT_TRUE(a);
        EXPECT_GT(a->pressure_pa,pressure);
        EXPECT_GT(a->temperature_k,0);
        EXPECT_GE(a->pore_capacity_m3,0);
        EXPECT_GT(a->heat_capacity_j_kg_k,0);
        EXPECT_GT(a->conductivity_w_m_k,0);
        pressure=a->pressure_pa;
    }
}

TEST(DynamicWorld, NoDeepMassInActiveSoilAndSameWaterAfterTicks) {
    World small(model(20)),deep(model(5000));
    Simulation top{PhysicalTerrain(small)}, bottom{PhysicalTerrain(deep)};
    for(int y=0;y<69;++y) for(int x=0;x<97;++x) {
        CellCoord p{x,y};
        auto a=*small.surface_at(p),b=*deep.surface_at(p);
        EXPECT_EQ(a.elevation,b.elevation);
        EXPECT_EQ(a.water_depth,b.water_depth);
        EXPECT_EQ(a.water,b.water);
        EXPECT_EQ(a.geology,b.geology);
        EXPECT_EQ(a.material,b.material);
        EXPECT_EQ(small.cover_at(p),deep.cover_at(p));
    }
    EXPECT_EQ(small.matter_statistics().water.mass_kg,deep.matter_statistics().water.mass_kg);
    EXPECT_GT(deep.matter_statistics().solids.dry_mass_kg,small.matter_statistics().solids.dry_mass_kg);
    double kg=0;
    for(unsigned i=0;i<bottom.air().size();++i) kg+=bottom.water().regional_soil(i).solid_kg;
    EXPECT_NEAR(kg/small.matter_statistics().solids.dry_mass_kg,1.,1.e-11);
    ASSERT_TRUE(top.thermal().activate({0,0}));
    ASSERT_TRUE(bottom.thermal().activate({0,0}));
    for(int i=0;i<120;++i) {ASSERT_TRUE(top.step());ASSERT_TRUE(bottom.step());}
    EXPECT_EQ(top.water().state(),bottom.water().state());
    EXPECT_EQ(top.air().size(),bottom.air().size());
}

TEST(DynamicWorld, SparsePermeabilityAndClockRoundTrip) {
    auto c=model(5000);
    c.seed=UINT64_MAX;
    c.initial_base=29;
    World w(c);
    const CellCoord p{96,68};
    const auto original=w.matter_statistics().total_mass_kg;
    EXPECT_FALSE(w.set_permeability(p,0,1e-8));
    EXPECT_FALSE(w.set_permeability(p,8,1e-8));
    EXPECT_FALSE(w.set_permeability(p,4,-1));
    EXPECT_TRUE(w.set_permeability(p,7,1e-12));
    EXPECT_TRUE(w.set_permeability(p,7,2e-12));
    EXPECT_TRUE(w.set_permeability({1,1},2,3e-12));
    ASSERT_EQ(w.subsurface_edits().size(),2u);
    Simulation sim{PhysicalTerrain(w)};
    ASSERT_TRUE(sim.clock().set_base(c.initial_base));
    ASSERT_TRUE(sim.step());
    auto file=std::filesystem::temp_directory_path()/("xy-143-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(file,{1,1},w,SnapshotCodec::capture(sim));
    auto loaded=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    const auto& next=*loaded.world;
    EXPECT_EQ(next.config().name,c.name);
    EXPECT_EQ(next.config().seed,c.seed);
    EXPECT_EQ(next.config().strata.accounted_depth_m,5000);
    EXPECT_EQ(next.config().initial_base,29u);
    EXPECT_EQ(next.matter_statistics().total_mass_kg,original);
    EXPECT_EQ(next.stratum_at(p,4999)->permeability_m2,2e-12);
    EXPECT_TRUE(std::ranges::equal(w.subsurface_edits(),next.subsurface_edits()));
    EXPECT_EQ(loaded.simulation.clock.base,29u);
    EXPECT_EQ(loaded.simulation.clock.ticks,1u);
    EXPECT_EQ(loaded.simulation.water.state(),sim.water().state());
}

TEST(DynamicWorld, Existing142RemainsTwentyMetresAndOriginalUnchanged) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.14.2.bin";
    auto original_time=std::filesystem::last_write_time(path);
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1402);
    auto a=SnapshotCodec::read(path);
    ASSERT_EQ(a.world->config().strata.version,1u);
    EXPECT_EQ(a.world->config().strata.accounted_depth_m,20);
    auto dest=std::filesystem::temp_directory_path()/("xy-143-migration-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(dest,{4,5},*a.world,a.simulation);
    EXPECT_EQ(SnapshotCodec::saved_engine(dest),xy::persistence::engine_version);
    auto b=SnapshotCodec::read(dest);
    std::filesystem::remove(dest);
    EXPECT_EQ(b.world->config().strata.accounted_depth_m,20);
    EXPECT_EQ(b.world->config().strata.version,1u);
    EXPECT_EQ(b.world->matter_statistics().total_mass_kg,a.world->matter_statistics().total_mass_kg);
    EXPECT_EQ(a.simulation.water.state(),b.simulation.water.state());
    EXPECT_EQ(a.simulation.clock,b.simulation.clock);
    EXPECT_EQ(std::filesystem::last_write_time(path),original_time);
    EXPECT_TRUE(SnapshotCodec::restore(*b.world,std::move(b.simulation))->step());
}

TEST(Estimator, RiskMemorySharingAndResidentWorld) {
    Machine h;
    WorldConfig c;
    EXPECT_EQ(ResourceEstimator::predict(c,h).risk,-1);
    h.total=8192;h.available=6000;h.disk_known=true;h.free_disk=100000;h.vram=2048;
    auto single=ResourceEstimator::predict(c,h);
    EXPECT_EQ(single.risk,0);
    h.integrated=true;h.shared=4000;
    auto shared=ResourceEstimator::predict(c,h);
    EXPECT_NEAR(shared.ram-single.ram,shared.gpu,1e-9);
    Options o{5,3,single.dynamic};
    EXPECT_DOUBLE_EQ(ResourceEstimator::predict(c,h,o).peak,shared.peak+single.dynamic);
    EXPECT_NEAR(ResourceEstimator::predict(c,h,o).copies,6*shared.save,.001);
    for(int i=0;i<4;++i) {
        h.available=shared.peak*(1+shared.margin)/(.2+.25*i);
        EXPECT_EQ(ResourceEstimator::predict(c,h).risk,i);
        EXPECT_TRUE(ResourceEstimator::predict(c,h).possible);
    }
    h.free_disk=0;
    EXPECT_FALSE(ResourceEstimator::predict(c,h).possible);
}

TEST(Estimator, SQLiteSeparatesSyntheticHardwareAndUnrelatedSizes) {
    auto dir=std::filesystem::temp_directory_path()/("xy-profile-"+std::to_string(automatic_seed()));
    std::filesystem::create_directory(dir);
    Machine h;
    h.cpu="A";
    History history(dir,h);
    auto c=model();
    auto prior=ResourceEstimator::predict(c,h);
    Sample s;
    s.action="manual"; s.width=97; s.height=69; s.depth=100; s.seed=UINT64_MAX;
    s.ticks=3141; s.base=60; s.steady=prior.ram*1.1; s.compressed=prior.save*MiB*1.2;
    EXPECT_FALSE(history.record(s,true));
    EXPECT_TRUE(history.recent().empty());
    ASSERT_TRUE(history.record(s));
    ASSERT_TRUE(history.record(s));
    ASSERT_EQ(history.recent().size(),2u);
    EXPECT_EQ(history.recent().front().seed,UINT64_MAX);
    auto calibrated=ResourceEstimator::predict(c,h,{},history.recent());
    EXPECT_GT(calibrated.ram,prior.ram);
    EXPECT_GT(calibrated.save,prior.save);
    EXPECT_EQ(calibrated.tps,3141);
    EXPECT_EQ(ResourceEstimator::predict(WorldConfig{},h,{},history.recent()).samples,0u);
    h.cpu="B";
    EXPECT_TRUE(History(dir,h).recent().empty());
    std::filesystem::remove(dir/"performance.sqlite");
    std::filesystem::remove(dir);
}
}
}
