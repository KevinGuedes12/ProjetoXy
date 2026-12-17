#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <iostream>
#include <iomanip>
#include <numeric>

namespace xy::env {
namespace {
using persistence::SnapshotCodec;
WorldConfig tiny(int n=8) {
    WorldConfig c;
    c.grid={n*2,n,n,10};
    c.seed=17;
    return c;
}
struct Slope {
    World world{tiny()};
    Atmosphere a{&world,9.81};
    std::shared_ptr<DrainageGraph> g=std::make_shared<DrainageGraph>();
    Hydrology h;
    explicit Slope(double sill=10,double top=10,double bottom=0) {
        g->rho=1000; g->side=10; g->g=9.81;
        for(unsigned i=0;i<2;++i) {
            auto& b=g->basins.emplace_back();
            b.column=i;
            b.area=a.at(i).area;
            b.cells=64;
            b.top=b.mean=b.bottom=i ? bottom : top;
        }
        g->links.push_back({0,1,sill,1,0});
        WaterState s;
        s.pools.resize(2);
        s.clouds.resize(2);
        h=Hydrology(g,s);
    }
};
void conserved(const Hydrology& h,const Atmosphere& a,double tolerance=1e-11) {
    const auto r=h.totals(a);
    EXPECT_LT(std::abs(r.error),tolerance*r.natural());
    EXPECT_LT(std::abs(r.error_j),tolerance*std::abs(r.energy));
    EXPECT_TRUE(Hydrology::valid(h.graph(),h.state()));
}
TEST(Bio, PassiveDispersionWithoutFlow) {
    for(double threshold:{0.,15.}) {
        Slope s(threshold,0,0);
        chemistry::bio::Lab lab;
        using namespace chemistry::bio;
        auto v=lab.create(1,298.15,7);
        for(unsigned i:{0u,1u}) ASSERT_TRUE(s.h.add(i,6400000,293.15));
        ASSERT_TRUE(lab.add(v,glucose,.01));
        ASSERT_TRUE(lab.deposit(v,0,glucose,.01,s.h));
        lab.run(true);
        lab.environment(s.h,10);
        s.h.step(10,s.a,nullptr,0,&lab);
        EXPECT_NEAR(s.h.ledger().moved,0,1e-8);
        if(threshold==0.) EXPECT_GT(amount(lab.sites().at(1),glucose),0.);
        else EXPECT_FALSE(lab.sites().contains(1));
        EXPECT_TRUE(lab.valid(2));
    }
}
TEST(Bio, HydraulicAliquotsDoNotFeedNaturalReservoirs) {
    Slope s,reference;
    chemistry::bio::Lab lab;
    using namespace chemistry::bio;
    auto v=lab.create(1,298.15,7);
    for(auto sim:{&s,&reference}) ASSERT_TRUE(sim->h.add(0,6400000,293.15));
    ASSERT_TRUE(lab.add(v,maltose,.01));
    ASSERT_TRUE(lab.add(v,dppc,15));
    ASSERT_TRUE(lab.deposit(v,0,maltose,.01,s.h));
    ASSERT_TRUE(lab.deposit(v,0,dppc,15,s.h));
    ASSERT_FALSE(lab.deposit(v,0,maltose,.01,s.h));
    lab.run(true);
    lab.environment(s.h,10);
    EXPECT_GT(lab.degraded(),0);
    const auto& src=lab.sites().at(0);
    EXPECT_GT(amount(src,glucose),0);
    for(auto& x:src) if(x.id==dppc) {
        EXPECT_GT(x.adsorbed,0);
        EXPECT_GT(x.solid,0);
        EXPECT_LT(x.mol,10);
    }
    s.h.step(10,s.a,nullptr,0,&lab);
    reference.h.step(10,reference.a);
    EXPECT_EQ(s.h.state(),reference.h.state());
    EXPECT_GT(amount(lab.sites().at(1),maltose),0);
    auto audit=lab.audit();
    EXPECT_NEAR(audit.max_error,0,1e-10);
    EXPECT_NEAR(audit.mass_error,0,1e-12);
    EXPECT_TRUE(lab.valid(2));
}
TEST(Water, RunsDownhillCarriesEnergyAndIonsAndCannotCrossRidge) {
    Slope s;
    ASSERT_TRUE(s.h.add(0,6400000,293.15));
    ASSERT_TRUE(s.h.salt(0,350));
    s.h.step(10,s.a);
    EXPECT_GT(s.h.at(1).kg,0);
    EXPECT_GT(s.h.at(0).east,0);
    EXPECT_NEAR(s.h.at(1).j/s.h.at(1).kg,s.h.at(0).j/s.h.at(0).kg,1e-6);
    EXPECT_NEAR(s.h.read(1).mol/s.h.at(1).kg,s.h.read(0).mol/s.h.at(0).kg,1e-14);
    EXPECT_NEAR(s.h.read(0).mol+s.h.read(1).mol,700,1e-10);
    conserved(s.h,s.a);
    Slope closed(15);
    ASSERT_TRUE(closed.h.add(0,6400000,293.15));
    closed.h.step(10,closed.a);
    EXPECT_EQ(closed.h.at(1).kg,0);
    ASSERT_TRUE(closed.h.add(0,64000000,293.15));
    closed.h.step(10,closed.a);
    EXPECT_GT(closed.h.at(1).kg,0);
    conserved(closed.h,closed.a);
}
TEST(Water, NoFlowAtRestAndFiniteOutflowWithManyPasses) {
    Slope s(0,0,0);
    for(int i=0;i<2;++i) ASSERT_TRUE(s.h.add(i,6400000,273.15));
    s.h.step(10,s.a);
    EXPECT_EQ(s.h.ledger().moved,0);
    s.g->links.resize(500,s.g->links.front());
    ASSERT_TRUE(s.h.add(1,1e9,293));
    s.h.step(10,s.a);
    EXPECT_GT(s.h.at(1).kg,5e8);
    EXPECT_LT(s.h.at(1).east,0);
    conserved(s.h,s.a);
}
TEST(Water, EvaporationAtAmbientTemperatureAndLatentHeatThenRain) {
    Slope s(50);
    ASSERT_TRUE(s.h.add(0,6400000,288.15));
    const auto before=s.h.at(0);
    s.h.step(10,s.a);
    const double m=double(s.h.ledger().evap);
    EXPECT_GT(m,0);
    EXPECT_NEAR((before.j-s.h.at(0).j)/m,enthalpy(vapor,288.15),.01);
    EXPECT_NEAR(enthalpy(vapor,288.15)-before.j/before.kg,2.4662e6,.001);
    EXPECT_LT(s.h.read(0).k,288.15);
    conserved(s.h,s.a);
    ASSERT_TRUE(s.a.heat(0,-25*s.a.at(0).capacity()));
    auto k=s.a.at(0).kelvin();
    s.h.step(10,s.a);
    EXPECT_GT(s.h.state().clouds[0].kg,0);
    EXPECT_EQ(s.h.ledger().rain,0);
    EXPECT_GT(s.a.at(0).kelvin(),k);
    s.h.step(10,s.a);
    EXPECT_GT(s.h.ledger().rain,0);
    conserved(s.h,s.a);
}
TEST(Water, SoilPoreCapacityLimitsMassAndPreservesDissolvedElements) {
    Slope s(50);
    auto& b=s.g->basins[0];
    b.pore_kg=50; b.intake_kg_s=500;
    ASSERT_TRUE(s.h.add(0,1000,288.15));
    chemistry::Network c;
    auto id=c.create();
    ASSERT_TRUE(c.add(id,Ion::water,1000));
    ASSERT_TRUE(c.add(id,Ion::sodium,1));
    ASSERT_TRUE(c.add(id,Ion::chloride,1));
    const auto elements=c.balance().current.elemental_mol();
    for(auto ion:{Ion::sodium,Ion::chloride}) ASSERT_TRUE(s.h.dissolve(0,c,id,ion,.9));
    EXPECT_FALSE(s.h.dissolve(0,c,id,Ion::water,1));
    for(int j=0;j<10;++j) s.h.step(10,s.a);
    EXPECT_EQ(s.h.at(0).soil,50);
    EXPECT_EQ(s.h.read(0).saturation,1);
    const auto& tr=s.h.state().tracers.at(0);
    auto sum=c.balance().current;
    for(unsigned i=0;i<tr.mol.size();++i) sum.mol[i]+=tr.mol[i]+tr.soil[i];
    auto end=sum.elemental_mol();
    for(unsigned i=0;i<end.size();++i) EXPECT_NEAR(elements[i],end[i],1e-11);
    EXPECT_GT(tr.soil[unsigned(Ion::sodium)],0);
    conserved(s.h,s.a);
}
TEST(Water, PartialFreezeThawAndThermalVesselTransfer) {
    Slope s;
    Thermodynamics t;
    auto& net=t.experiment();
    auto id=net.add(*thermal_state(Material::water,2000,273.15));
    ASSERT_TRUE(s.h.pour(0,net,id,1000));
    ASSERT_TRUE(s.h.heat(0,-500*WaterThermal::fusion));
    EXPECT_EQ(s.h.read(0).ice,500);
    EXPECT_EQ(s.h.read(0).k,273.15);
    EXPECT_EQ(s.h.totals(s.a,&t).experiments,1000);
    ASSERT_TRUE(s.h.heat(0,250*WaterThermal::fusion));
    EXPECT_DOUBLE_EQ(s.h.read(0).liquid,750);
    ASSERT_TRUE(s.h.heat(0,-750*WaterThermal::fusion));
    s.a.heat(0,-20*s.a.at(0).capacity());
    s.h.step(10,s.a);
    EXPECT_EQ(s.h.ledger().evap,0);
    EXPECT_EQ(s.h.ledger().moved,0);
    conserved(s.h,s.a);
}
TEST(Water, GeographyOwnsNoSecondStockAndStorageCurveFollowsTerrain) {
    auto cfg=tiny(64);
    cfg.grid={139,69,32,10};
    cfg.hydrology.sea_level=120;
    World world(cfg);
    Simulation s{PhysicalTerrain(world)};
    auto& h=s.water();
    const auto& g=h.graph();
    EXPECT_NEAR(h.ledger().initial,world.matter_statistics().water.mass_kg,1e-11*(1+h.ledger().initial));
    ASSERT_TRUE(s.thermal().activate({0,0}));
    EXPECT_EQ(h.totals(s.air()).natural(),h.totals(s.air(),&s.thermal()).natural());
    for(Node i=0;i<g.basins.size();++i) {
        const auto& b=g.basins[i];
        double level=0;
        const double amount=b.area*g.rho*.8;
        auto area=g.flooded(i,amount,level);
        double expected=0,volume=0;
        for(Node j=0;j<b.cells;++j) {
            const double d=level-g.beds[b.start+j];
            if(d>0) {expected+=100; volume+=d*100;}
        }
        EXPECT_NEAR(volume,amount/g.rho,1e-5);
        EXPECT_EQ(area,expected);
    }
    for(int i=0;i<3600;++i) s.step();
    EXPECT_LT(std::abs(s.thermal().regional_totals().energy_residual),.05);
    conserved(h,s.air());
}
TEST(Water, SamePhysicsAtDifferentFrameRatesAndSpeeds) {
    World w(tiny(16));
    Simulation ref{PhysicalTerrain(w)};
    ASSERT_TRUE(ref.water().add(0,1e6,293));
    for(int i=0;i<7200;++i) ref.step();
    for(unsigned speed:{1u,5u,10u}) {
        Simulation s{PhysicalTerrain(w)};
        ASSERT_TRUE(s.water().add(0,1e6,293));
        ASSERT_TRUE(s.clock().start());
        ASSERT_TRUE(s.clock().set_rate(speed));
        auto frame=std::chrono::nanoseconds(1000000000/(speed==1 ? 30:120));
        while(s.clock().state().ticks<7200) s.advance(frame,7200);
        EXPECT_EQ(s.water().state(),ref.water().state());
        EXPECT_EQ(s.air().totals().energy,ref.air().totals().energy);
        conserved(s.water(),s.air());
    }
}
TEST(Water, RealNineAndTenMigrationContinuousWithRainAndSolutes) {
    for(auto minor:{"9","10"}) {
        auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures"/(std::string("universe-0.")+minor+".bin");
        auto f=SnapshotCodec::read(path);
        auto tick=f.simulation.clock.ticks;
        auto s=SnapshotCodec::restore(*f.world,std::move(f.simulation));
        auto& h=s->water();
        ASSERT_EQ(h.ledger().last_tick,tick);
        EXPECT_NEAR(h.ledger().initial,f.world->matter_statistics().water.mass_kg,1e-4);
        ASSERT_TRUE(h.add(0,1000000,295));
        ASSERT_TRUE(h.salt(0,1));
        ASSERT_TRUE(s->air().change(0,vapor,5e5));
        for(int i=0;i<1423;++i) s->step();
        auto saved=std::filesystem::temp_directory_path()/("xy-water-"+std::to_string(automatic_seed()));
        auto snap=SnapshotCodec::capture(*s);
        SnapshotCodec::write(saved,{1,3},*f.world,snap);
        auto read=SnapshotCodec::read(saved);
        std::filesystem::remove(saved);
        auto t=SnapshotCodec::restore(*read.world,std::move(read.simulation));
        ASSERT_EQ(t->water().state(),h.state());
        for(int i=0;i<4500;++i) {t->step(); s->step();}
        EXPECT_EQ(t->water().state(),h.state());
        EXPECT_EQ(t->air().totals().energy,s->air().totals().energy);
        EXPECT_EQ(t->thermal().sunlight(),s->thermal().sunlight());
        EXPECT_EQ(persistence::ArchiveReader(path).verify().checksum,f.archive.checksum);
        conserved(h,s->air());
    }
}
TEST(Water, RainWakesDryBasinAndStormRefinesFluxes) {
    Slope s(20,0,0);
    auto state=s.h.state();
    auto& cloud=state.clouds[0];
    cloud.kg=10*s.a.at(0).area;
    cloud.j=cloud.kg*thermal_state(Material::water,1,290)->stored_j;
    state.ledger.input=cloud.kg;
    state.ledger.input_j=cloud.j;
    Hydrology h(s.g,state),fine(s.g,state),half(s.g,state);
    auto a=s.a,b=s.a;
    Thermodynamics t;
    EXPECT_EQ(h.activity(0),Activity::sleeping);
    h.tick(600,60,s.a,t);
    for(unsigned i=0;i<2;++i) half.step(5,a,&t,2.5+i*5);
    for(unsigned i=0;i<4;++i) fine.step(2.5,b,&t,1.25+i*2.5);
    EXPECT_EQ(h.activity(0),Activity::critical);
    ASSERT_GT(h.at(0).kg,0);
    EXPECT_EQ(h.at(0).kg,half.at(0).kg);
    EXPECT_EQ(h.at(0).j,half.at(0).j);
    EXPECT_NEAR(h.state().clouds[0].rain*10,double(h.ledger().rain),1e-9);
    std::cout<<"XY_STORM relative="<<std::abs(h.at(0).kg/fine.at(0).kg-1)
             <<" delta_k="<<std::abs(h.read(0).k-fine.read(0).k)<<std::endl;
    EXPECT_NEAR(h.at(0).kg/fine.at(0).kg,1,.01);
    EXPECT_NEAR(h.read(0).k,fine.read(0).k,.5);
    conserved(h,s.a);
}
TEST(Water, DrySleepRainAndNeighbourTransfersWake) {
    Slope s;
    ASSERT_EQ(s.h.census()[0],2);
    s.h.wake(1);
    ASSERT_EQ(s.h.activity(1),Activity::active);
    s.h.step(10,s.a);
    ASSERT_EQ(s.h.census()[0],2);
    ASSERT_TRUE(s.h.add(0,6400000,293));
    ASSERT_EQ(s.h.activity(0),Activity::active);
    s.h.step(10,s.a);
    EXPECT_GT(s.h.at(1).kg,0);
    EXPECT_EQ(s.h.census()[0],0);
    conserved(s.h,s.a);
}
TEST(Water, ClosedLakeAndOceanStayLevel) {
    for(auto kind:{WaterKind::lake,WaterKind::ocean}) {
        Slope s(-10,-2,-2);
        for(auto& b:s.g->basins) b.kind=kind;
        for(int i=0;i<2;++i) ASSERT_TRUE(s.h.add(i,12800000,280));
        for(int j=0;j<60;++j) s.h.step(10,s.a);
        EXPECT_NEAR(s.h.read(0).level,s.h.read(1).level,.001);
        EXPECT_LT(std::abs(s.h.read(0).level),.001);
        conserved(s.h,s.a);
    }
}
TEST(Water, IrregularBottomInvertsStorageCurveWithoutOverflow) {
    Slope s(3,0,0);
    auto& g=*s.g;
    g.beds.resize(64); g.prefix={0};
    double sum=0;
    for(unsigned k=0;k<64;++k) {
        g.beds[k]=float(k/4); sum+=g.beds[k];
        if(k%16==15) g.prefix.push_back(sum);
    }
    g.basins[0].mean=7.5; g.basins[0].top=15;
    StorageSegment hint;
    for(auto x:{.001,.03,.55,1.,2.99999,3.,3.1,3.,2.,14.5,15.,16.,13.99,13.98,0.001}) {
        const auto kg=g.capacity(0,x);
        double z,cached;
        const auto area=g.flooded(0,kg,z);
        EXPECT_EQ(area,g.flooded(0,kg,cached,&hint));
        EXPECT_EQ(cached,z);
        EXPECT_NEAR(x,z,1e-10);
    }
    ASSERT_TRUE(s.h.add(0,g.capacity(0,3.05),280));
    g.links.resize(70,g.links[0]);
    s.h.step(10,s.a);
    EXPECT_GT(s.h.at(1).kg,0);
    EXPECT_GE(s.h.read(0).level,3.-1e-10);
    conserved(s.h,s.a);
}
TEST(Water, SymmetricPassesNoDirectionalDriftOrReceiverOvershoot) {
    Slope s(0,0,0);
    auto& g=*s.g;
    g.links.clear();
    for(int j=0;j<200;++j) g.links.push_back({0,1,0,j%2 ? 1.:-1.,0});
    ASSERT_TRUE(s.h.add(0,6400000,288));
    ASSERT_TRUE(s.h.add(1,6390000,288));
    s.h.step(10,s.a);
    EXPECT_GE(s.h.at(0).kg+1e-5,s.h.at(1).kg);
    EXPECT_NEAR(s.h.at(0).east,0,1e-10);
    conserved(s.h,s.a);
}
TEST(Water, ChannelAtBankfullIsNotAPerchedReservoir) {
    Slope s(0,0,0);
    s.g->basins[0].kind=WaterKind::river;
    s.g->basins[0].channel=1;
    ASSERT_TRUE(s.h.add(0,6400000,288));
    s.h.step(10,s.a);
    EXPECT_EQ(s.h.at(1).kg,0);
    ASSERT_TRUE(s.h.add(0,640000,288));
    s.h.step(10,s.a);
    EXPECT_GT(s.h.at(1).kg,0);
    conserved(s.h,s.a);
}
TEST(Water, HotFilmReturnsSteamAndItsEnthalpyToAir) {
    Slope s(100);
    ASSERT_TRUE(s.h.add(0,100,300));
    auto state=s.h.state();
    state.pools[0].j=100*(WaterThermal::saturated_liquid_h+2e5);
    state.ledger.input_j=state.pools[0].j;
    Hydrology h(s.g,state);
    const auto vapor0=s.a.at(0).kg[vapor];
    h.step(10,s.a);
    EXPECT_GT(h.ledger().evap,5);
    EXPECT_NEAR(s.a.at(0).kg[vapor]-vapor0,h.ledger().evap,1e-8);
    EXPECT_LE(h.read(0).k,WaterThermal::boiling_k);
    conserved(h,s.a);
}

TEST(Water, RejectsUnbalancedInventoryBeforePublishing) {
    World w(tiny());
    Simulation s{PhysicalTerrain(w)};
    auto snap=SnapshotCodec::capture(s);
    auto state=snap.water.state();
    state.pools[0].kg+=1.e6;
    auto graph=std::make_shared<DrainageGraph>(snap.water.graph());
    snap.water=Hydrology(graph,state);
    const auto file=std::filesystem::temp_directory_path()/("xy-reject-"+std::to_string(automatic_seed()));
    EXPECT_THROW(SnapshotCodec::write(file,{1,4},w,snap),persistence::PersistenceError);
    EXPECT_FALSE(std::filesystem::exists(file));
    state.pools[0].kg=-1;
    EXPECT_FALSE(Hydrology::valid(*graph,state));
}
TEST(Water, ThreeDaysClosedCycle) {
    World w(tiny());
    Simulation s(PhysicalTerrain(w),{60,1024},{},&w);
    auto& h=s.water();
    ASSERT_TRUE(h.add(0,1e7,296));
    ASSERT_TRUE(h.salt(0,20));
    ASSERT_TRUE(s.air().change(0,vapor,5e5));
    ASSERT_TRUE(s.thermal().activate({0,0}));
    auto gas=s.air().totals();
    ASSERT_TRUE(s.clock().start());
    for(int hour=1;hour<=72;++hour) {
        s.advance(std::chrono::hours(1));
        while(s.clock().state().pending) s.process_due(std::numeric_limits<std::uint64_t>::max());
        conserved(h,s.air(),1e-9);
        ASSERT_TRUE(s.air().valid(w,PhysicalConstants{}.gravity_m_s2));
        double salt=0;
        for(auto& [id,tr]:h.state().tracers) salt+=tr.mol[15]+tr.soil[15];
        ASSERT_NEAR(salt,20,1e-8);
        if(hour%12==0) {
            auto r=h.totals(s.air());
            std::cout<<std::setprecision(12)<<"XY_DAY hour="<<hour<<" ticks="<<s.clock().state().ticks
                <<" kg="<<r.error<<" J="<<r.error_j<<" rel="<<r.error_j/r.energy
                <<" evap="<<h.ledger().evap<<" rain="<<h.ledger().rain<<" Na="<<salt<<std::endl;
        }
    }
    EXPECT_EQ(s.clock().state().ticks,15552000);
    EXPECT_EQ(h.ledger().updates,25920);
    EXPECT_GT(h.ledger().rain,0);
    EXPECT_GT(h.ledger().evap,0);
    for(unsigned k=0;k<vapor;++k) EXPECT_NEAR(gas.kg[k],s.air().totals().kg[k]+h.dissolved_gases()[k],gas.kg[k]*1e-10);
}
}
}
