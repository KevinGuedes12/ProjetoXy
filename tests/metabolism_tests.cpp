#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <cmath>
#include <iostream>

namespace xy::chemistry::cell {
namespace {
using persistence::SnapshotCodec;
namespace b=bio;
Lab demo(unsigned mode=0) {
    Lab l;l.experiment({5.,7.},mode);l.run(true);return l;
}
void run_for(Lab& l,int steps) {while(steps--) l.update(.25);}
auto& net(const Lab& l,Id i=1) {return l.get(i)->network.front();}
double extent(const Lab& l,Pathway p,Id i=1) {return net(l,i).flux[p].extent;}
double stock(const Lab& l,Code id,Id i=1) {return l.get(i)->cytoplasm.mol(id);}
void check(const Lab& l) {
    auto a=l.audit();
    EXPECT_TRUE(a.valid);
    EXPECT_LT(std::abs(a.charge_error),1.e-18);
    EXPECT_LT(std::abs(a.mass_error),1.e-22);
    EXPECT_LT(std::abs(a.element_error),1.e-20);
    EXPECT_LT(std::abs(a.energy_error),1.e-17);
}
TEST(Metabolism,RulesAndNoAlternateYield) {
    for(unsigned i=0;i<pathway_count;++i) if(auto r=pathway(i).rule) {
        EXPECT_TRUE(b::balanced(*r))<<r->name;
        EXPECT_NE(r->id,b::oxidative);EXPECT_NE(r->id,b::respiration);
    }
    auto& p=*pathway(carbon).rule;
    auto& o=*pathway(chain).rule;
    auto& s=*pathway(synthase).rule;
    auto& total=*b::rule(b::respiration);
    EXPECT_DOUBLE_EQ(p.h*2+o.h*5+s.h*20,total.h);
    EXPECT_DOUBLE_EQ(p.g7*2+o.g7*5+s.g7*20,total.g7);
    for(auto& m:b::molecules()) {
        auto nu=[&](const b::Rule& r){for(auto t:r.terms) if(t.id==m.id) return t.coefficient;return 0;};
        EXPECT_EQ(2*nu(p)+5*nu(o)+20*nu(s),nu(total));
    }
}
TEST(Metabolism,GlucoseSupportsTransportAndCofactorCycling) {
    auto l=demo();
    auto initial=stock(l,b::nad);
    double adenylates=stock(l,b::adp)+stock(l,b::amp);
    EXPECT_EQ(stock(l,b::atp),0);
    ASSERT_TRUE(l.program(1,energy_net&~bit(kinase),1,true));
    l.configure(1,facilitated|pump,.12);
    run_for(l,240);
    std::cout<<"gradient="<<l.read(1).voltage<<" gate="<<int(net(l).flux[synthase].stop)<<" dg="<<net(l).flux[synthase].gibbs<<" pH="<<l.read(1).ph<<" outside="<<l.medium(1)->fluid.ph()<<std::endl;
    EXPECT_GT(stock(l,b::atp),0);
    EXPECT_GT(l.get(1)->atp_used,0);
    EXPECT_GT(extent(l,sugar),0);EXPECT_GT(extent(l,carbon),0);
    EXPECT_GT(extent(l,chain),0);EXPECT_GT(extent(l,synthase),0);
    EXPECT_GT(net(l).carbon_out,0);EXPECT_GT(net(l).gas_in,0);
    EXPECT_NEAR(stock(l,b::nad)+stock(l,b::nadh),initial,1.e-28);
    EXPECT_NEAR(stock(l,b::atp)+stock(l,b::adp)+stock(l,b::amp),adenylates,1.e-28);
    EXPECT_NEAR(stock(l,b::atp),net(l).produced-net(l).used-l.get(1)->atp_used,1.e-28);
    EXPECT_LE(extent(l,synthase)*4,extent(l,chain)*8+extent(l,leak));
    EXPECT_EQ(net(l).history.size(),48u);
    check(l);
}
TEST(Metabolism,AnoxiaLactateAcidificationAndNoRespiratoryYield) {
    auto l=demo(1);double ph=l.read(1).ph;
    run_for(l,240);
    EXPECT_GT(extent(l,lactate_path),0);
    EXPECT_EQ(extent(l,chain),0);EXPECT_EQ(extent(l,synthase),0);
    EXPECT_GT(stock(l,b::lactate),0);EXPECT_GT(l.medium(1)->fluid.mol(b::lactate),0);
    EXPECT_LT(l.read(1).ph,ph);
    EXPECT_NEAR(stock(l,b::lactate)+net(l).lactate_out,extent(l,lactate_path),1e-28);
    check(l);
}
TEST(Metabolism,GradientIsFiniteAndNoSourceNoATP) {
    auto l=demo(3);
    l.configure(1,0,0);l.program(1,bit(synthase),1);
    run_for(l,80);
    EXPECT_EQ(stock(l,b::atp),0);
    EXPECT_EQ(l.get(1)->state,Structure::intact);
    ASSERT_TRUE(l.dose(1,true,b::proton,6e-18));
    run_for(l,2);
    EXPECT_GT(extent(l,synthase),0);
    EXPECT_LT(l.medium(1)->fluid.mol(b::proton),6e-18);
    auto count=extent(l,synthase);
    EXPECT_GT(l.read(1).voltage,0);
    run_for(l,100);
    EXPECT_LE(extent(l,synthase),6e-18/4);
    EXPECT_NEAR(4*extent(l,synthase)+l.medium(1)->fluid.mol(b::proton),6e-18,1e-29);
    EXPECT_GE(extent(l,synthase),count);
    check(l);
}
TEST(Metabolism,LeakDischargesWithoutSynthesizing) {
    auto l=demo();
    l.program(1,bit(sugar)|bit(chain)|bit(exchange),1);
    l.configure(1,facilitated,.12);
    run_for(l,8);
    ASSERT_GT(extent(l,chain),0);
    double before=l.read(1).voltage;
    auto atp=stock(l,b::atp);
    l.program(1,bit(leak),100);
    run_for(l,3);
    EXPECT_GT(extent(l,leak),0);
    EXPECT_GT(l.read(1).voltage,before);
    EXPECT_EQ(stock(l,b::atp),atp);
    check(l);
}
TEST(Metabolism,FiniteAdenylatesAndSubstrateReplenishment) {
    auto l=demo(3);
    run_for(l,14400);
    EXPECT_EQ(extent(l,sugar),0);EXPECT_EQ(extent(l,chain),0);
    EXPECT_LT(stock(l,b::atp),1e-20);EXPECT_GT(stock(l,b::amp),4e-16);
    EXPECT_LT(net(l).produced,4.e-16);EXPECT_NE(l.get(1)->state,Structure::ruptured);
    auto before=stock(l,b::atp);
    ASSERT_TRUE(l.dose(1,true,b::glucose,6.e-16));
    run_for(l,200);
    EXPECT_GT(extent(l,sugar),0);
    EXPECT_GT(stock(l,b::atp),before);EXPECT_GT(extent(l,salvage),0);
    check(l);
}
TEST(Metabolism,MissingSubstratesAndSwitches) {
    for(auto missing:{b::glucose,b::pi,b::nad,b::adp}) {
        Lab l;l.bath({1.,2.},6,298.15,56);l.create(1,5,50,298.15);
        l.dose(1,false,b::dhp,6e-16);
        for(Code id:{b::glucose,b::pi,b::nad,b::adp}) if(id!=missing) l.dose(1,false,id,3e-16);
        l.program(1,bit(sugar),1);l.run(true);l.update(.25);
        EXPECT_EQ(extent(l,sugar),0);
        EXPECT_EQ(net(l).flux[sugar].limiting,missing);
        ASSERT_TRUE(l.dose(1,false,missing,3.e-16));
        l.program(1,bit(sugar),0);l.update(.25);EXPECT_EQ(extent(l,sugar),0);
        l.program(1,bit(sugar),1);l.update(.25);EXPECT_GT(extent(l,sugar),0);
        check(l);
    }
}
TEST(Metabolism,AnabolicProductsAndBilayer) {
    auto l=demo(2);
    auto initial=l.get(1)->lipid;
    run_for(l,480);
    for(auto path:{hexose,transaminate,amination,dipeptide,nucleotide,phospholipid,insert})
        EXPECT_GT(extent(l,path),0)<<pathway(path).name;
    EXPECT_GT(l.get(1)->lipid,initial);
    EXPECT_NEAR(l.get(1)->lipid-initial+stock(l,b::dppc),extent(l,phospholipid),1.e-28);
    check(l);
}
TEST(Metabolism,SharedClaimsDoNotDependOnConfigurationOrder) {
    auto first=demo(3),second=demo(3);
    for(auto* l:{&first,&second}) {
        auto a=bit(demand),b=bit(dipeptide);
        l->configure(1,0,0);
        l->program(1,l==&first?a:b,1);
        l->program(1,a|b,100);
        l->dose(1,false,b::gly,2e-16);l->dose(1,false,b::atp,1e-19);
        l->update(.25);
        EXPECT_GT(extent(*l,demand),0);EXPECT_GT(extent(*l,dipeptide),0);
        EXPECT_LE(extent(*l,demand)+extent(*l,dipeptide),1.e-19);
        check(*l);
    }
    EXPECT_EQ(net(first),net(second));
    EXPECT_EQ(first.get(1)->cytoplasm,second.get(1)->cytoplasm);
}
TEST(Metabolism,CellsShareOneFiniteBath) {
    auto l=demo(3);
    l.experiment({5,7},3,1);
    l.dose(1,true,b::glucose,1e-16);
    double old=l.medium(1)->fluid.mol(b::glucose);
    run_for(l,240);
    double left=l.medium(1)->fluid.mol(b::glucose);
    EXPECT_LT(left,old);EXPECT_GT(extent(l,sugar),0);EXPECT_GT(extent(l,sugar,2),0);
    EXPECT_NEAR(left+stock(l,b::glucose)+stock(l,b::glucose,2)+extent(l,sugar)+extent(l,sugar,2),old,1e-28);
    std::cout<<"share="<<extent(l,sugar)/extent(l,sugar,2)<<" remaining="<<left/old<<'\n';
    check(l);
}
TEST(Metabolism,CarbonPhosphateNewtonVersusBisection) {
    for(double k:{278.,298.15,313.}) for(double dic:{0.,1e-7,1.e-5,.0005,.001}) {
        env::Salts s{};s[3]=.003;s[env::aqueous_co2]=dic;
        for(double h=-.003;h<=.001;h+=.00005) {
            auto ref=env::speciate(k,1,s,h,0,false);
            auto fast=env::speciate(k,1,s,h,0,true);
            EXPECT_NEAR(ref.ph,fast.ph,1e-10);
        }
    }
}
TEST(Metabolism,ParallelSleepWakeMatchesFixedReference) {
    Lab a;
    for(int i=0;i<512;++i) {
        if(i%3) a.experiment({5,7},i%4,0,false);
        else {auto m=a.bath({5,7},6,298.15,50);a.program(a.create(m,5,50,298.15),energy_net,1);}
    }
    a.run(true);
    auto b=a;b.parallelism(1);b.adaptive(false);
    for(auto* l:{&a,&b}) {
        run_for(*l,15);
        l->temperature(1,303);l->dose(1,true,b::glucose,1e-16);
        run_for(*l,33);
    }
    for(Id i=1;i<=a.size();++i) {
        EXPECT_EQ(a.get(i)->cytoplasm,b.get(i)->cytoplasm);
        EXPECT_EQ(a.get(i)->separated,b.get(i)->separated);
        EXPECT_EQ(net(a,i),net(b,i));
    }
    EXPECT_TRUE(a.audit().valid);
}
TEST(Metabolism,OpenSurfaceAndPoresConserveAndResumeFrom152) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.15.2.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1502);
    auto old=SnapshotCodec::read(path);
    auto& w=*old.world;
    auto s=SnapshotCodec::restore(w,std::move(old.simulation));
    auto& l=s->cells();
    ASSERT_EQ(l.size(),1u);
    EXPECT_TRUE(l.get(1)->network.empty());
    auto& h=s->water();
    for(bool pores:{false,true}) {
        Id m=0;
        for(int y=0;y<256 && !m;++y) for(int x=0;x<256 && !m;++x) {
            auto pt=h.read(h.graph().index({x,y}));
            if(!pores && (pt.k<274 || pt.k>320 || pt.liquid<1000)) continue;
            m=l.sample(*w.grid().cell_center({x,y}),w.grid(),h,pores,.0001);
        }
        ASSERT_TRUE(m);
        auto id=l.create(m,5,0,l.medium(m)->fluid.kelvin());
        ASSERT_TRUE(l.connect(m,true));
        ASSERT_TRUE(l.program(id,energy_net,1,true));
        ASSERT_FALSE(l.dose(id,true,b::glucose,1.e-16));
        EXPECT_EQ(l.medium(m)->fluid.mol(b::glucose),0);
    }
    auto natural=s->air().totals().kg[env::oxygen];
    auto active=l.experiment({7,7},0);
    ASSERT_TRUE(active);
    l.run(true);
    for(int i=0;i<10;++i) {l.contact(h,10,&s->air());run_for(l,40);}
    auto basin=l.medium(2)->basin;
    std::cout<<"basin="<<basin<<" kg="<<h.at(basin).kg<<" k="<<h.read(basin).k<<" oxygen="<<s->air().at(h.graph().basins[basin].column).kg[env::oxygen]<<" exchanged="<<h.state().exchanged[2]<<" tracers="<<h.state().tracers.contains(basin)<<" connected="<<l.medium(2)->connected<<" run="<<l.running()<<" source="<<int(l.medium(2)->source)<<std::endl;
    EXPECT_GT(l.medium(2)->fluid.mol(b::oxygen),0);
    EXPECT_GT(h.state().exchanged[2],0);
    EXPECT_NEAR(natural,s->air().totals().kg[env::oxygen]+h.dissolved_gases()[env::oxygen]+
        h.state().exchanged[2]*env::molar_masses()[env::oxygen],1.e-10*natural);
    EXPECT_EQ(net(l,2).produced,0);EXPECT_EQ(net(l,3).produced,0);
    ASSERT_TRUE(l.valid(w.grid(),h));ASSERT_TRUE(env::Hydrology::valid_soil(h.graph(),h.state()));
    auto file=std::filesystem::temp_directory_path()/("xy-meta-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(file,{1,2},w,SnapshotCodec::capture(*s));
    auto loaded=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    auto other=SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    auto& l2=other->cells();
    EXPECT_EQ(net(l,active),net(l2,active));
    for(auto* sim:{s.get(),other.get()}) {
        sim->clock().turbo(true);sim->clock().start();sim->clock().resume();
        auto goal=sim->clock().state().ticks+1200;
        while(sim->clock().state().ticks<goal) {
            auto start=sim->clock().state().ticks;
            sim->process_due(goal);
            ASSERT_GT(sim->clock().state().ticks,start);
        }
    }
    EXPECT_EQ(l.audit().energy_error,l2.audit().energy_error);
    EXPECT_EQ(h.state(),other->water().state());
    EXPECT_TRUE(l.valid(w.grid(),h));
    for(Id i=1;i<=l.size();++i) {
        EXPECT_EQ(l.get(i)->network,l2.get(i)->network);
        EXPECT_EQ(l.get(i)->cytoplasm,l2.get(i)->cytoplasm);
        EXPECT_EQ(l.get(i)->separated,l2.get(i)->separated);
        EXPECT_EQ(l.medium(i)->received,l2.medium(i)->received);
        EXPECT_EQ(l.medium(i)->returned,l2.medium(i)->returned);
    }
}
TEST(Metabolism,TransferFromControlledBasinThroughCellBackToWater) {
    WorldConfig config;config.grid={64,64,32,10};config.seed=425729344589ull;
    World w(config);Simulation s(PhysicalTerrain(w),{60,600},{},&w);
    auto& h=s.water();
    for(bool pores:{false,true}) {
        // Closed numerical fixture with specified stocks. No world-generation path.
        auto state=h.state();
        auto i=h.graph().index({0,0});
        auto& pool=state.pools[i];
        (pores?pool.soil:pool.kg)=1;
        (pores?pool.soil_j:pool.j)=WaterThermal::fusion+25*WaterThermal::liquid_cp;
        auto& t=pores?state.tracers[i].soil:state.tracers[i].mol;
        t[b::glucose]=.00065;t[sodium]=t[chloride]=.056;
        auto graph=std::make_shared<env::DrainageGraph>(h.graph());
        env::Hydrology water(graph,state);
        Lab l;
        auto m=l.sample(*w.grid().cell_center({0,0}),w.grid(),water,pores,.0001);
        ASSERT_TRUE(m);
        auto id=l.create(m,5,50,298.15);
        ASSERT_TRUE(l.equip(id));EXPECT_FALSE(l.equip(id));
        ASSERT_TRUE(l.connect(m,true));ASSERT_TRUE(l.configure(id,facilitated,.12));
        ASSERT_TRUE(l.program(id,energy_net,1));
        l.run(true);
        for(int j=0;j<6;++j) {run_for(l,40);l.contact(water,10);}
        ASSERT_GT(extent(l,sugar),0);
        auto& tr=pores?water.state().tracers.at(i).soil:water.state().tracers.at(i).mol;
        EXPECT_GT(tr[env::lactate_slot],0);
        EXPECT_EQ(water.state().exchanged[0],0);
        EXPECT_NEAR(tr[env::lactate_slot]+l.medium(m)->fluid.mol(b::lactate)+stock(l,b::lactate),extent(l,lactate_path),1e-28);
        EXPECT_NEAR(tr[b::glucose]+l.medium(m)->fluid.mol(b::glucose)+stock(l,b::glucose)+extent(l,sugar),.00065,1e-18);
        EXPECT_TRUE(l.valid(w.grid(),water));
    }
}
TEST(Metabolism,TracerExchangeUsesBothReservoirsAndCannotDuplicateWaste) {
    WorldConfig config;config.grid={64,64,32,10};config.seed=425729344589ull;
    World w(config);Simulation s(PhysicalTerrain(w),{60,600},{},&w);
    auto& h=s.water();
    // Isolated test fixture, no changes to a player's universe.
    auto state=h.state();
    auto p=*w.grid().cell_center({0,0});
    auto i=h.graph().index({0,0});
    auto& pool=state.pools[i];
    pool.kg=1;pool.j=WaterThermal::fusion+25*WaterThermal::liquid_cp;
    auto& t=state.tracers[i].mol;
    t[b::glucose]=1.e-6;t[env::lactate_slot]=t[sodium]=1.e-7;
    auto graph=std::make_shared<env::DrainageGraph>(h.graph());
    env::Hydrology water(graph,state);
    Lab l;
    auto m=l.sample(p,w.grid(),water,false,.0001);
    ASSERT_TRUE(m);
    auto id=l.create(m,5,0,298.15);
    ASSERT_TRUE(l.connect(m,true));
    ASSERT_TRUE(l.program(id,bit(exchange),1));
    l.run(true);
    // Dilute the parent only. The sample can now return its tracers.
    ASSERT_TRUE(water.add(i,.5,298.15));
    l.contact(water,10);
    auto& returned=l.medium(m)->returned;
    ASSERT_GT(b::amount(returned,b::lactate),0);
    EXPECT_EQ(b::amount(returned,sodium),b::amount(returned,b::lactate));
    auto& tr=water.state().tracers.at(i).mol;
    EXPECT_NEAR(tr[env::lactate_slot]+l.medium(m)->fluid.mol(b::lactate),1e-7,1e-21);
    EXPECT_NEAR(tr[b::glucose]+l.medium(m)->fluid.mol(b::glucose),1e-6,1e-20);
    EXPECT_TRUE(l.valid(w.grid(),water));
    EXPECT_TRUE(l.connect(m,false));
    EXPECT_TRUE(l.dose(id,false,b::glucose,1.e-16));
    EXPECT_FALSE(l.connect(m,true));
}
}
}
