#include "engine/environment/habitat.hpp"
#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>

namespace xy::env {
namespace {
using persistence::SnapshotCodec;
WorldConfig settings(Seed seed) {
    WorldConfig c;c.grid={24,16,8,10}; c.seed=seed; return c;
}
TEST(Audit, MigrationFrom141AndResumeWithNewScale) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.14.1.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1401);
    auto file=SnapshotCodec::read(path);
    const auto tick=file.simulation.clock.ticks;
    auto sim=SnapshotCodec::restore(*file.world,std::move(file.simulation));
    EXPECT_EQ(sim->clock().state().base,60);
    EXPECT_EQ(sim->clock().state().mode,RunState::paused);
    EXPECT_FALSE(sim->clock().state().turbo);
    ASSERT_TRUE(sim->step());
    EXPECT_EQ(sim->clock().state().ticks,tick+1);
    auto budget=sim->water().totals(sim->air());
    EXPECT_LT(std::abs(budget.error),1e-9*(1+budget.natural()));
}

TEST(Audit, AgendaPriorityTurboAndCheckpoint) {
    World w(settings(1739));
    Simulation s(PhysicalTerrain(w),{60,600},{},&w);
    auto first=s.schedule(401,0,6,10,900);
    auto second=s.schedule(100,0,1);
    auto third=s.schedule(400,0,1);
    auto fourth=s.schedule(400,0,1);
    ASSERT_TRUE(s.reschedule(first,400,5));
    ASSERT_TRUE(s.cancel(second));
    EXPECT_FALSE(s.cancel(second));
    EXPECT_EQ(s.schedule(0,0),0);
    EXPECT_EQ(s.schedule(1,UINT32_MAX),0);
    ASSERT_TRUE(s.clock().set_base(17));
    s.clock().turbo(true);
    s.clock().start();
    auto file=std::filesystem::temp_directory_path()/("xy-142-"+std::to_string(automatic_seed()));
    auto snap=SnapshotCodec::capture(s);
    snap.stop_at=1783;
    SnapshotCodec::write(file,{10,2},w,snap);
    auto restored=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    EXPECT_EQ(restored.simulation.stop_at,1783);
    auto copy=SnapshotCodec::restore(*restored.world,std::move(restored.simulation));
    EXPECT_EQ(copy->clock().state().base,17);
    EXPECT_TRUE(copy->clock().state().turbo);
    EXPECT_EQ(copy->pending_signals(),s.pending_signals());
    std::vector<Signal> fired;
    copy->listen([&](auto batch){fired.insert(fired.end(),batch.begin(),batch.end());});
    ASSERT_TRUE(copy->clock().resume());
    for(auto* driver:{&s,copy.get()}) {
        while(driver->clock().state().mode==RunState::running) driver->process_due(1783);
        EXPECT_EQ(driver->clock().state().ticks,1783);
        EXPECT_EQ(driver->clock().state().pending,0);
    }
    ASSERT_EQ(fired.size(),3);
    EXPECT_EQ(fired[0].id,third);
    EXPECT_EQ(fired[1].id,fourth);
    EXPECT_EQ(fired[2].id,first);
    EXPECT_EQ(fired[2].subject,900);
    EXPECT_EQ(copy->water().state(),s.water().state());
    EXPECT_TRUE(copy->pending_signals().signals.empty());
    EXPECT_GT(copy->schedule(1800,0),fourth);
}
TEST(Audit, EmptyTickJumpAndParallelHydrologyMatchTickReference) {
    WorldConfig cfg; cfg.grid={1024,1024,32,10}; cfg.seed=425729344589ull;
    World w(cfg);
    Simulation a(PhysicalTerrain(w),{60,601},{},&w);
    a.water().parallelism(1);
    auto b=SnapshotCodec::restore(w,SnapshotCodec::capture(a));
    ASSERT_TRUE(b->clock().resume());
    b->water().parallelism(4);
    b->advance(std::chrono::seconds(120));
    while(b->clock().state().pending) b->process_due(UINT64_MAX);
    for(int i=0;i<7200;++i) ASSERT_TRUE(a.step());
    EXPECT_EQ(a.water().state(),b->water().state());
    EXPECT_EQ(a.air().totals().energy,b->air().totals().energy);
    EXPECT_EQ(a.climate().state(),b->climate().state());
    EXPECT_EQ(a.thermal().sunlight(),b->thermal().sunlight());
}
TEST(Audit, SixRatesSameEnvironmentalTrajectory) {
    for(Seed seed:std::array<Seed,3>{425729344589ull,1739,832173}) {
        World w(settings(seed));
        auto run=[&](unsigned rate) {
            Simulation s(PhysicalTerrain(w),{60,64},{},&w);
            EXPECT_TRUE(s.clock().set_rate(rate));
            EXPECT_TRUE(s.clock().start());
            s.advance(std::chrono::seconds(200/rate));
            while(s.clock().state().pending) s.process_due(UINT64_MAX);
            EXPECT_EQ(s.clock().state().ticks,12000);
            auto totals=s.water().totals(s.air());
            EXPECT_LT(std::abs(totals.error),1e-9*(1+totals.natural()));
            EXPECT_LT(std::abs(totals.error_j),1e-9*(1+totals.energy));
            EXPECT_TRUE(s.air().valid(w,PhysicalConstants{}.gravity_m_s2));
            for(Node i=0;i<s.air().size();++i) {
                auto r=s.air().read(i);
                double sum=0;
                for(double p:r.partial) {EXPECT_GE(p,0); sum+=p;}
                EXPECT_NEAR(sum,r.pa,1.e-8);
                EXPECT_GT(r.kelvin,0);
            }
            return SnapshotCodec::capture(s);
        };
        auto ref=run(1);
        for(unsigned rate:{2,4,10,50,100}) {
            auto next=run(rate);
            EXPECT_EQ(next.climate.state(),ref.climate.state());
            EXPECT_EQ(next.water.state(),ref.water.state());
            EXPECT_EQ(next.biomes.state(),ref.biomes.state());
            for(Node i=0;i<ref.air.size();++i) {
                EXPECT_EQ(next.air.at(i).kg,ref.air.at(i).kg);
                EXPECT_EQ(next.air.at(i).energy,ref.air.at(i).energy);
            }
        }
    }
}
TEST(Audit, PersistentWetAndDryWindows) {
    WaterWindow m;
    for(int i=0;i<27;++i) EXPECT_FALSE(m.observe(18));
    EXPECT_FALSE(m.confirmed);
    EXPECT_TRUE(m.observe(17));
    EXPECT_EQ(m.held,17);
    for(int i=0;i<27;++i) m.observe(0);
    EXPECT_FALSE(m.observe(21));
    EXPECT_EQ(m.held,17);
    for(int i=0;i<28;++i) m.observe(-1.e9);
    EXPECT_LT(m.held,0);
    Period p;
    EXPECT_FALSE(p.aridity());
    p.seconds=10; EXPECT_FALSE(p.aridity());
    p.rain=10; EXPECT_EQ(*p.aridity(),0);
    p.evap=5; EXPECT_DOUBLE_EQ(*p.aridity(),1./3.);
}
TEST(Audit, AppearanceUsesWaterInventoryAndIce) {
    World w(settings(1739)); Simulation s{PhysicalTerrain(w)};
    auto& h=s.water();
    const CellCoord p{4,4}; const auto id=h.graph().index(p);
    const auto old=h.surface();
    const auto raw=*w.surface_at(p);
    ASSERT_TRUE(h.add(id,5e10,250));
    auto now=h.surface();
    EXPECT_EQ(old->sample(p,raw).water_depth,raw.water_depth);
    EXPECT_TRUE(now->frozen(p));
    EXPECT_NEAR(now->sample(p,raw).water_depth,h.read(id).level-raw.elevation,.002);
    std::vector<std::uint8_t> whole(256*256*4),piece(128*128*4);
    paint(w,s.biomes(),{0,0},16,16,256,256,false,whole,now.get());
    paint(w,s.biomes(),{8,0},8,8,128,128,false,piece,now.get());
    for(int j=0;j<128;++j)
        ASSERT_TRUE(std::equal(piece.data()+512*j,piece.data()+512*(j+1),whole.data()+1024*j+512));
}
TEST(Audit, ProfilesUnknownAndIndependentLimits) {
    Evidence e;e.water=.5;e.kelvin=290;e.pa=101000;e.partial={76800,21800,950,50,1400};
    e.sun=300;e.rh=.58;e.molality=.001;e.seconds=86400;
    e.accessible.fill(1e-6);
    auto p=Profile::soil();
    EXPECT_EQ(evaluate(e,p).status(),Suitability::unknown);
    e.ph=7;
    EXPECT_EQ(evaluate(e,p).status(),Suitability::compatible);
    e.accessible[4]=0; e.seconds=0;
    auto r=evaluate(e,p);
    EXPECT_EQ(r.status(),Suitability::incompatible);
    EXPECT_EQ(r.failed,1u<<17); EXPECT_EQ(r.unknown,1u<<7);
    p.min_available_mol_m2[4]=0;
    EXPECT_EQ(evaluate(e,p).status(),Suitability::unknown);
    EXPECT_EQ(evaluate(e,Profile{}).status(),Suitability::compatible);
    SoilView v; v.soil=v.liquid=50;v.saturation=.3;v.kelvin=300;
    EXPECT_EQ(Requirements{}.evaluate(v),Suitability::unknown);
}
TEST(Audit, ClayWeatheringAndBufferedPh) {
    EXPECT_NEAR(*pore_ph(298.15,0,0,0,0,0),7,1.e-9);
    EXPECT_GT(*pore_ph(298.15,0,.0001,.00005,0,0),9);
    EXPECT_NEAR(*pore_ph(298.15,0,.002,0,.001,0),5.13,.22);
    EXPECT_FALSE(pore_ph(298.15,0,.012,.006,0,0));
    EXPECT_FALSE(pore_ph(278.15,0,.002,0,.001,0));
    SoilProfile clay,sand,granite,basalt;
    auto setup=[](SoilProfile& a,Material m){a.sample(m,m,1,.5,10,3);a.finalize(10);};
    setup(clay,Material::clay); setup(sand,Material::sand);
    setup(granite,Material::granite); setup(basalt,Material::basalt);
    EXPECT_GT(clay.retention,sand.retention);
    EXPECT_GT(granite.reserve(5),0); EXPECT_GT(basalt.reserve(6),0);
    SoilState d; SoilStore m;
    m.solid[5]=granite.reserve(5);m.solid[6]=basalt.reserve(6);
    mineral_equilibrium(m,500,298,86400,d);
    for(unsigned j=5;j<7;++j) {
        EXPECT_GT(m.solution[j],0);
        EXPECT_NEAR(m.solution[j]+m.solid[j],(j==5?granite:basalt).reserve(j),1.e-12);
    }
    EXPECT_EQ(m.solution[1]+m.solution[2]+m.solution[3],0);
}
TEST(Audit, MigrationFromFourteenAndResume) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.14.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1400);
    auto f=SnapshotCodec::read(path);
    auto a=SnapshotCodec::restore(*f.world,std::move(f.simulation));
    ASSERT_EQ(a->clock().state().ticks,4236);
    EXPECT_EQ(a->water().state().soil.input[1],25);
    auto b=SnapshotCodec::restore(*f.world,SnapshotCodec::capture(*a));
    for(unsigned j=0;j<3600;++j){a->step();b->step();}
    EXPECT_EQ(a->water().state(),b->water().state());
    EXPECT_EQ(a->climate().state(),b->climate().state());
    EXPECT_EQ(a->biomes().state(),b->biomes().state());
}
}
}
