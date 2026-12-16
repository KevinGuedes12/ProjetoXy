#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
namespace xy::env {
namespace {
using persistence::SnapshotCodec;
WorldConfig area(Seed seed=17) {
    WorldConfig c; c.grid={24,16,8,10}; c.seed=seed; return c;
}
TEST(Climate, GreyLayerBothStreamsAndCloudFromExistingStock) {
    World w(area());
    Atmosphere a(&w,9.81);
    auto dry=SkyLayer::from(a.at(0),{},3);
    ASSERT_TRUE(a.change(0,co2,1e5));
    auto carbon=SkyLayer::from(a.at(0),{},3);
    EXPECT_GT(carbon.ir,dry.ir);
    ASSERT_TRUE(a.change(0,vapor,1e6));
    auto humid=SkyLayer::from(a.at(0),{},3);
    EXPECT_GT(humid.ir,carbon.ir);
    auto wet=SkyLayer::from(a.at(0),{800,0,0},3);
    EXPECT_GT(wet.ir,humid.ir);
    EXPECT_LT(wet.transmission(),dry.transmission());
    auto optics=solar::properties(Material::sand);
    for(double sunlight:{0.,1300.}) for(auto sky:{dry,wet}) {
        const double t=302;
        auto v=split(sky,optics,sunlight,1,solar::emission(t,optics.emissivity,sky.sky_k()));
        EXPECT_NEAR(v.residual(),0,1e-9);
        EXPECT_NEAR(v.long_air,sky.ir*solar::emission(t,optics.emissivity,sky.kelvin),1e-9);
        EXPECT_NEAR(v.outgoing,solar::emission(sky.kelvin,sky.ir,3)+(1-sky.ir)*solar::emission(t,optics.emissivity,3),1e-9);
    }
}
TEST(Climate, ThermalCirculationRestAndOrography) {
    World w(area());
    Simulation s{PhysicalTerrain(w)};
    auto& a=s.air();
    a.update(5,&s.thermal(),300);
    EXPECT_EQ(a.ledger().transported_kg,0);
    ASSERT_TRUE(a.heat(0,25*a.at(0).capacity()));
    const auto before=a.totals();
    a.update(5,&s.thermal(),600);
    EXPECT_GT(a.at(0).east,0);
    EXPECT_NEAR(a.totals().energy/before.energy,1,1e-13);
    for(unsigned j=0;j<gas_count;++j) EXPECT_NEAR(a.totals().kg[j]/before.kg[j],1,1e-13);
}
TEST(Climate, EmptyHistoryObservedExtremesAndEnergyAcrossSeeds) {
    for(Seed seed:{17,818,236}) {
        World w(area(seed));
        Simulation s{PhysicalTerrain(w)};
        auto& c=s.climate();
        EXPECT_EQ(c.history(0).seconds,0);
        ASSERT_TRUE(s.thermal().activate({0,0}));
        ASSERT_TRUE(s.air().change(0,vapor,1e6));
        for(int j=0;j<36000;++j) s.step();
        const auto h=c.history(0);
        EXPECT_EQ(h.seconds,600); EXPECT_GE(h.max_k,h.temperature/h.seconds);
        EXPECT_LE(h.min_k,h.temperature/h.seconds); EXPECT_FALSE(c.consolidated());
        EXPECT_GT(h.rain,0); EXPECT_GT(c.at(0).cloud,0);
        const auto& b=c.state().integral;
        EXPECT_NEAR(b.residual()/b.incoming,0,1e-12);
        const auto t=s.water().totals(s.air());
        EXPECT_LT(std::abs(t.error_j/t.energy),1e-10);
        EXPECT_LT(std::abs(t.error/t.natural()),1e-10);
    }
}
TEST(Climate, MigratesElevenAndRestoresMidWindow) {
    const auto src=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.11.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(src),1100);
    auto f=SnapshotCodec::read(src);
    auto s=SnapshotCodec::restore(*f.world,std::move(f.simulation));
    ASSERT_EQ(s->climate().history(0).seconds,0);
    for(int j=0;j<2345;++j) s->step();
    auto path=std::filesystem::temp_directory_path()/("climate-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(path,{1,2},*f.world,SnapshotCodec::capture(*s));
    auto loaded=SnapshotCodec::read(path);
    std::filesystem::remove(path);
    auto t=SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    for(int j=0;j<3600;++j){s->step();t->step();}
    EXPECT_EQ(s->climate().state(),t->climate().state());
    EXPECT_EQ(s->air().totals().energy,t->air().totals().energy);
    EXPECT_EQ(s->water().state(),t->water().state());
}
}
}
