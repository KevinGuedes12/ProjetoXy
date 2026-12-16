#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <numeric>
namespace xy::env {
namespace {
using persistence::SnapshotCodec;
WorldConfig config() {
    WorldConfig c;
    c.seed=17;
    c.grid={65,35,16,10};
    return c;
}
TEST(Air, PressureShockMatchesTwoHalfSteps) {
    World w(config());
    Atmosphere a(&w,9.81);
    ASSERT_TRUE(a.pressure(0,1.5*a.read(0).pa));
    Atmosphere b=a;
    Thermodynamics ta(&w),tb(&w);
    a.update(5,&ta,300,60);
    b.update(2.5,&tb,150,60);
    b.update(2.5,&tb,300,60);
    for(std::size_t i=0;i<a.size();++i) {
        EXPECT_EQ(a.at(i).kg,b.at(i).kg);
        EXPECT_EQ(a.at(i).energy,b.at(i).energy);
    }
}
TEST(Air, IdealGasDaltonAndDensity) {
    World w(config());
    Atmosphere a(&w,9.81);
    for (std::size_t i=0;i<a.size();++i) {
        auto& c=a.at(i);
        auto r=a.read(i);
        double n=0;
        for(unsigned g=0;g<gas_count;++g) n+=c.kg[g]/molar_masses()[g];
        EXPECT_NEAR(r.pa*r.volume/(n*R*r.kelvin),1,1e-13);
        EXPECT_NEAR(r.pa,9.81*c.mass()/c.area,1e-8);
        EXPECT_NEAR(r.density,c.mass()/r.volume,1e-12);
        EXPECT_NEAR(std::accumulate(r.partial.begin(),r.partial.end(),0.),r.pa,1e-8);
        EXPECT_NEAR(r.fractions[oxygen]/(1-r.fractions[vapor]),.20946/1.00006,1e-12);
        EXPECT_NEAR(r.pa,101325*std::exp(-c.altitude/r.scale_m),1e-8);
        EXPECT_NEAR(r.relative*r.saturation_pa,r.partial[vapor],1e-9);
        EXPECT_NEAR(r.absolute/r.density,r.specific,1e-12);
    }
}
TEST(Air, HumidityAndSaturation) {
    EXPECT_NEAR(saturation(293.15),2333,3);
    EXPECT_NEAR(dew_point(saturation(288.15)),288.15,1e-9);
    EXPECT_EQ(dew_point(0),0);
    World w(config());
    AirConfig cfg;
    cfg.humidity=0;
    cfg.dry={.5,.5,0,0,0};
    Atmosphere a(&w,9.81,cfg);
    EXPECT_NEAR(a.read(0).fractions[oxygen],.5,1e-12);
    EXPECT_EQ(a.read(0).relative,0);
    EXPECT_TRUE(a.change(0,vapor,.02*a.at(0).mass()));
    EXPECT_GT(a.read(0).relative,1);
    EXPECT_NEAR(a.at(0).kelvin(),cfg.temperature,1e-10);
}
TEST(Air, HydrostaticRestAndUniformComposition) {
    auto setting=config();
    setting.seed=425729344589;
    setting.grid={256,256,32,10};
    World w(setting);
    Atmosphere a(&w,9.81);
    auto before=a;
    a.update(600);
    bool relief=false;
    for(std::size_t i=0;i<a.size();++i) {
        EXPECT_EQ(a.at(i).east,0);
        EXPECT_EQ(a.at(i).south,0);
        EXPECT_EQ(a.at(i).kg,before.at(i).kg);
        EXPECT_NEAR(a.at(i).kelvin(),288.15,1e-10);
        if(a.at(i).altitude!=a.at(0).altitude) {
            relief=true;
            EXPECT_EQ(a.read(i).pa<a.read(0).pa,a.at(i).altitude>a.at(0).altitude);
        }
    }
    EXPECT_TRUE(relief);
    EXPECT_EQ(a.ledger().transported_kg,0);
}
TEST(Air, IsobaricDiffusionAndHeat) {
    World w(config());
    Atmosphere a(&w,9.81);
    const auto m=.05*a.at(0).mass();
    ASSERT_TRUE(a.change(0,nitrogen,-m));
    ASSERT_TRUE(a.change(0,oxygen,m));
    ASSERT_TRUE(a.heat(0,a.at(0).capacity()*20));
    const auto old=a.read(1);
    a.update(5);
    EXPECT_EQ(a.at(0).east,0);
    EXPECT_GT(a.read(1).fractions[oxygen],old.fractions[oxygen]);
    EXPECT_GT(a.read(1).kelvin,old.kelvin);
    EXPECT_GT(a.ledger().mixed_kg,0);
}
TEST(Air, PressureTransportIsConservativeAndStable) {
    World w(config());
    Atmosphere a(&w,9.81);
    ASSERT_TRUE(a.pressure(0,250000));
    EXPECT_NEAR(a.read(0).pa,250000,1e-7);
    ASSERT_TRUE(a.transfer(1,2,100));
    EXPECT_FALSE(a.transfer(0,1,a.at(0).mass()));
    EXPECT_FALSE(a.change(0,co2,-1e20));
    EXPECT_FALSE(a.heat(0,-1e24));
    const auto before=a.totals();
    auto b=a;
    a.update(5);
    EXPECT_GT(a.at(0).east,0);
    a.update(3595);
    b.update(3600);
    for(std::size_t i=0;i<a.size();++i) {
        EXPECT_TRUE(a.at(i).valid());
        EXPECT_EQ(a.at(i).kg,b.at(i).kg);
        EXPECT_EQ(a.at(i).energy,b.at(i).energy);
    }
    const auto after=a.totals();
    for(unsigned g=0;g<gas_count;++g) EXPECT_NEAR(after.kg[g]/before.kg[g],1,1e-12);
    EXPECT_NEAR(after.energy/before.energy,1,1e-12);
}
TEST(Air, ContactWithActiveSurfacesBalancesBothDirections) {
    World w(config());
    Thermodynamics t(&w);
    ASSERT_TRUE(t.activate({0,0}));
    Atmosphere a(&w,9.81);
    ASSERT_TRUE(a.heat(0,50*a.at(0).capacity()));
    const auto before=a.totals().energy;
    const auto initial=t.regional_totals().totals.total_j();
    a.update(5,&t,300,60);
    EXPECT_GT(a.ledger().contact_j,0);
    EXPECT_NEAR(t.regional_totals().totals.total_j()-initial,a.ledger().contact_j,.01);
    EXPECT_NEAR(a.totals().energy-before,-a.ledger().contact_j,.2);
    ASSERT_TRUE(a.heat(0,-100*a.at(0).capacity()));
    const auto old=a.ledger().contact_j;
    a.update(5,&t,600,60);
    EXPECT_LT(a.ledger().contact_j,old);
}
TEST(Air, MigratesNineAndRestoresChangedCompositionExactly) {
    const auto original=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.9.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(original),900);
    auto old=SnapshotCodec::read(original);
    auto sim=SnapshotCodec::restore(*old.world,std::move(old.simulation));
    EXPECT_EQ(sim->clock().state().ticks,73);
    ASSERT_TRUE(sim->air().change(0,co2,100.0));
    ASSERT_TRUE(sim->air().heat(1,123456.7));
    for(int i=0;i<352;++i) ASSERT_TRUE(sim->step());
    auto path=std::filesystem::temp_directory_path()/("xy-air-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(path,{1,2},*old.world,SnapshotCodec::capture(*sim));
    auto saved=SnapshotCodec::read(path);
    std::filesystem::remove(path);
    auto resumed=SnapshotCodec::restore(*saved.world,std::move(saved.simulation));
    for(int i=0;i<800;++i) { sim->step(); resumed->step(); }
    EXPECT_EQ(sim->air().at(0).kg,resumed->air().at(0).kg);
    EXPECT_EQ(sim->air().totals().energy,resumed->air().totals().energy);
    EXPECT_EQ(sim->air().ledger().contact_j,resumed->air().ledger().contact_j);
    EXPECT_EQ(persistence::ArchiveReader(original).verify().checksum,old.archive.checksum);
}
}
}
