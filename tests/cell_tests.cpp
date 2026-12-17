#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <cmath>
#include <iostream>
namespace xy::chemistry::cell {
namespace {
using persistence::SnapshotCodec;
Lab trial(double external=50,double internal=50,double pl=50) {
    Lab lab;
    auto m=lab.bath({5.5,7.75},pl,298.15,external);
    lab.create(m,5,internal,298.15);lab.run(true);
    return lab;
}
void advance(Lab& lab,int n) {for(int i=0;i<n;++i) lab.update(.25);}
void check(const Lab& lab,const char* label) {
    auto a=lab.audit();auto s=lab.read(1);auto& c=*lab.get(1);
    std::cout<<"XYCELL "<<label<<" t="<<lab.elapsed()<<" V_pL="<<s.volume*1e15<<" P_Pa="<<s.pressure
        <<" T_K="<<s.temperature<<" pH="<<s.ph<<" Vm_mV="<<s.voltage*1000<<" Nernst_mV="<<s.nernst*1000
        <<" ATP_amol="<<c.atp_used*1e18<<" degraded="<<c.degraded<<" state="<<int(c.state)
        <<" E_J="<<a.energy_error<<" mass_kg="<<a.mass_error<<" atoms_mol="<<a.element_error<<" Q_C="<<a.charge_error<<'\n';
    EXPECT_TRUE(a.valid);
    EXPECT_LT(std::abs(a.charge_error),1.e-19);
    EXPECT_LT(std::abs(a.energy_error),1.e-19);
    EXPECT_LT(a.element_error,1.e-23);
    EXPECT_LT(std::abs(a.mass_error),1.e-24);
}
TEST(Cell,IsotonicHypotonicHypertonic) {
    for(double salt:{50.,30.,90.}) {
        auto lab=trial(salt);
        auto vi=lab.read(1).volume,vo=lab.medium(1)->fluid.volume();
        advance(lab,4);
        auto state=lab.read(1);
        EXPECT_NEAR(state.volume+lab.medium(1)->fluid.volume(),vi+vo,1.e-27);
        if(salt==50) EXPECT_NEAR(state.volume,vi,1.e-28);
        if(salt==30) EXPECT_GT(state.volume,vi);
        if(salt==90) EXPECT_LT(state.volume,vi);
        check(lab,salt==50?"iso":salt==30?"hypo":"hyper");
    }
}
TEST(Cell,PressureRuptureReturnsEverythingOnce) {
    auto l=trial(0,100);auto before=l.audit().kg;
    auto lipid=l.get(1)->lipid;
    advance(l,40);
    ASSERT_EQ(l.get(1)->state,Structure::ruptured);
    EXPECT_EQ(l.get(1)->cause,1u);
    EXPECT_EQ(l.medium(1)->fluid.mol(bio::dppc),lipid);
    EXPECT_TRUE(l.get(1)->cytoplasm.stock.empty());
    EXPECT_NEAR(l.medium(1)->fluid.mass(),before,1.e-24);
    auto out=l.medium(1)->fluid;
    advance(l,10);
    EXPECT_EQ(out,l.medium(1)->fluid);
    EXPECT_FALSE(l.dose(1,false,bio::atp,1e-16));
    std::cout<<"break_seconds="<<l.get(1)->broken*.25<<'\n';
    check(l,"rupture");
}
TEST(Cell,PassiveAndFacilitated) {
    auto l=trial();
    ASSERT_TRUE(l.dose(1,false,bio::urea,5e-16));
    ASSERT_TRUE(l.dose(1,true,bio::glucose,1e-14));
    l.configure(1,simple,1);advance(l,1);
    EXPECT_GT(l.medium(1)->fluid.mol(bio::urea),0);
    EXPECT_EQ(l.get(1)->cytoplasm.mol(bio::glucose),0);
    l.configure(1,simple|facilitated,1);advance(l,2);
    EXPECT_GT(l.get(1)->cytoplasm.mol(bio::glucose),0);
    check(l,"diffusion");
}
TEST(Cell,NernstAndElectricalWork) {
    auto l=trial(51,50);
    // Match osmolarity with an impermeant solute so the reference voltage
    // does not drift with continuing water exchange.
    l.dose(1,false,bio::urea,2*l.read(1).volume);
    l.configure(1,channel,1);
    advance(l,8);
    auto s=l.read(1);
    EXPECT_GT(s.voltage,0);
    EXPECT_NEAR(s.voltage,s.nernst,2.e-6);
    EXPECT_NEAR(s.bulk_charge,0,1.e-20);
    EXPECT_GT(s.electric,0);
    EXPECT_GT(l.get(1)->electric_work,0);
    EXPECT_GT(l.get(1)->dissipated,0);
    check(l,"ion");
}
TEST(Cell,PrimaryAndSecondaryEnergyGates) {
    auto l=trial(55);
    l.configure(1,pump,1);
    double start=l.get(1)->cytoplasm.mol(sodium);
    advance(l,1);
    EXPECT_EQ(l.get(1)->cytoplasm.mol(sodium),start);
    EXPECT_EQ(l.get(1)->atp_used,0);
    ASSERT_TRUE(l.dose(1,false,bio::atp,5e-16));
    double n=l.get(1)->cytoplasm.mol(sodium);
    advance(l,1);
    auto& c=*l.get(1);
    ASSERT_GT(c.atp_used,0);
    EXPECT_NEAR(n-c.cytoplasm.mol(sodium),c.atp_used,1.e-28);
    EXPECT_EQ(c.atp_used,c.cytoplasm.mol(bio::adp));
    EXPECT_EQ(c.atp_used,c.cytoplasm.mol(bio::pi));
    EXPECT_LT(l.read(1).voltage,0);
    check(l,"pump");
    ASSERT_TRUE(l.dose(1,true,bio::glucose,5e-14));
    ASSERT_TRUE(l.dose(1,false,bio::glucose,6e-16));
    ASSERT_GT(c.cytoplasm.concentration(bio::glucose),l.medium(1)->fluid.concentration(bio::glucose));
    auto used=c.atp_used;
    l.configure(1,symport,1);advance(l,1);
    EXPECT_GT(c.flux.secondary,0);
    EXPECT_EQ(c.atp_used,used);
    check(l,"coupled");
    auto blocked=trial(10,100);
    blocked.dose(1,true,bio::glucose,1e-14);blocked.dose(1,false,bio::glucose,1e-15);
    blocked.configure(1,symport,10);advance(blocked,1);
    EXPECT_EQ(blocked.get(1)->flux.secondary,0);
}
TEST(Cell,PhosphateFastPathMatchesGeochemistry) {
    for(double k:{277.,298.15,317.}) for(double salt:{1e-7,.0002,.001,.004}) {
        env::Salts input{};input[3]=salt;
        for(double n:{-2.,-1.,-.72,-.5,-.05,0.,.01,.9}) {
            auto a=env::speciate(k,1,input,n*salt);
            auto b=env::speciate(k,1,input,n*salt,0,true);
            EXPECT_NEAR(a.ph,b.ph,1e-9);
            EXPECT_EQ(a.quality,b.quality);
        }
    }
}
TEST(Cell,PhosphateBufferAndCounterions) {
    auto a=trial(0,0),b=a;
    for(auto id:{bio::dhp,bio::pi}) b.dose(1,false,id,5e-16);
    EXPECT_EQ(a.get(1)->cytoplasm.mol(bio::proton),0);
    for(auto* l:{&a,&b}) {
        l->dose(1,false,bio::proton,5e-18);
        EXPECT_NEAR(l->get(1)->cytoplasm.charge(),0,1e-22);
    }
    EXPECT_LT(a.read(1).ph,5.1);
    EXPECT_GT(b.read(1).ph,6.9);
    check(a,"acid");check(b,"buffer");
}
TEST(Cell,LipidGrowthDamageAndThermalRupture) {
    auto l=trial();double area=l.read(1).rest;
    double n=l.get(1)->lipid*.1;
    EXPECT_FALSE(l.incorporate(1,n));
    l.dose(1,false,bio::dppc,n);
    ASSERT_TRUE(l.incorporate(1,n));
    EXPECT_NEAR(l.read(1).rest/area,1.1,1.e-13);
    EXPECT_EQ(l.get(1)->cytoplasm.mol(bio::dppc),0);
    check(l,"growth");
    l.temperature(1,322);advance(l,16);
    EXPECT_GT(l.get(1)->degraded,0);
    EXPECT_EQ(l.get(1)->state,Structure::strained);
    EXPECT_GT(l.get(1)->cytoplasm.mol(bio::glycerol),0);
    check(l,"damage");
    l.temperature(1,347);advance(l,8);
    EXPECT_EQ(l.get(1)->cause,2u);
    check(l,"thermal");
}
TEST(Cell,MembraneRespondsToChemicalAndDehydrationStress) {
    auto l=trial(0,0);
    l.dose(1,true,bio::proton,1.e-13);
    advance(l,4);
    EXPECT_EQ(l.get(1)->cause,3u);
    check(l,"chemical");
    auto dry=trial(180,0);
    advance(dry,300);
    EXPECT_EQ(dry.get(1)->cause,5u);
    check(dry,"dehydration");
}
TEST(Cell,CompetitionCannotOverdraw) {
    auto l=trial(50,50,.1);
    l.create(1,5,50,298.15);
    l.dose(1,true,bio::glucose,1.e-18);
    for(auto id:{1u,2u}) l.configure(id,facilitated,1);
    advance(l,5);
    double obtained=0;
    for(auto& c:l.cells()) {
        double n=c.cytoplasm.mol(bio::glucose);
        EXPECT_GT(n,0);
        obtained+=n;
    }
    EXPECT_LE(obtained,1.e-18);
    EXPECT_NEAR(obtained+l.medium(1)->fluid.mol(bio::glucose),1.e-18,1.e-30);
    check(l,"competition");
}
TEST(Cell,WorkersSleepAndWakeMatchFixedStep) {
    Lab a;
    for(int n=0;n<40;++n) {
        auto m=a.bath({1.,5.},200,298.15,50);
        for(int i=0;i<16;++i) {
            auto id=a.create(m,5,50,298.15);
            a.configure(id,simple|channel,1);
        }
    }
    Lab b=a;
    a.parallelism(1);b.parallelism(4);a.adaptive(false);
    a.run(true);b.run(true);
    for(auto l:{&a,&b}) {
        advance(*l,9);
        for(Id i=1;i<l->size();i+=16) {
            l->dose(i,false,bio::urea,5e-15);
            l->dose(i,true,sodium,1e-13);
        }
        advance(*l,16);
    }
    for(Id i=1;i<=a.size();++i) {
        EXPECT_EQ(a.get(i)->cytoplasm,b.get(i)->cytoplasm);
        EXPECT_EQ(a.get(i)->separated,b.get(i)->separated);
        EXPECT_EQ(a.get(i)->flux,b.get(i)->flux);
    }
    EXPECT_TRUE(a.audit().valid && b.audit().valid);
}
TEST(Cell,NativeAliquotsOldSaveAndReplay) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.15.1.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1501);
    auto old=SnapshotCodec::read(path);
    auto& world=*old.world;
    auto s=SnapshotCodec::restore(world,std::move(old.simulation));
    auto& l=s->cells();
    ASSERT_EQ(l.size(),0);
    ASSERT_EQ(s->biochemistry().size(),2);
    s->biochemistry().update(.25);
    EXPECT_NE(s->biochemistry().field_work(),0);
    auto& h=s->water();
    for(bool pores:{true,false}) {
        bool sampled=false;
        for(int y=0;y<256 && !sampled;++y) for(int x=0;x<256 && !sampled;++x) {
            auto p=*world.grid().cell_center({x,y});
            auto id=h.graph().index({x,y});
            auto before=h.at(id);
            auto m=l.sample(p,world.grid(),h,pores,.0001);
            if(!m) continue;
            sampled=true;
            const auto& b=*l.medium(m);
            EXPECT_DOUBLE_EQ(b.sample.kg,pores?before.soil-h.at(id).soil:before.kg-h.at(id).kg);
            EXPECT_NEAR(b.fluid.mol(18),b.sample.salts[1],1e-20);
            EXPECT_EQ(b.fluid.mol(bio::co2),b.sample.salts[env::aqueous_co2]);
            EXPECT_EQ(b.fluid.mol(bio::glucose),0);
            l.create(m,5,0,b.fluid.kelvin());
        }
        ASSERT_TRUE(sampled)<<pores;
    }
    for(Id m:{1u,2u}) {
        auto k=l.medium(m)->fluid.kelvin();
        ASSERT_TRUE(l.temperature(m,k>310?k-5:k+5));
    }
    l.run(true);
    auto old_heat=h.ledger().input_j;
    double local=l.medium(1)->fluid.heat+l.medium(2)->fluid.heat;
    l.contact(h,10);
    EXPECT_NE(old_heat,h.ledger().input_j);
    EXPECT_NEAR(local-(h.ledger().input_j-old_heat),l.medium(1)->fluid.heat+l.medium(2)->fluid.heat,1e-9);
    auto m=l.bath({12.125,32.75},50.,298.15,50);
    auto i=l.create(m,5,50,298.15);
    l.dose(i,false,bio::atp,2.e-16);
    l.configure(i,pump|channel,1);l.run(true);
    auto advance_ticks=[](Simulation& sim,bool turbo) {
        auto end=sim.clock().state().ticks+120;
        sim.clock().turbo(turbo);
        if(turbo) {
            sim.clock().start();sim.clock().resume();
            while(sim.clock().state().ticks<end) {
                auto prev=sim.clock().state().ticks;
                sim.process_due(end);
                ASSERT_GT(sim.clock().state().ticks,prev);
            }
        } else {
            sim.clock().pause();
            while(sim.clock().state().ticks<end) ASSERT_TRUE(sim.step());
        }
    };
    advance_ticks(*s,true);
    ASSERT_TRUE(l.valid(world.grid(),h));
    auto file=std::filesystem::temp_directory_path()/("xy-cell-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(file,{1,2},world,SnapshotCodec::capture(*s));
    auto loaded=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    auto other=SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    advance_ticks(*s,false);advance_ticks(*other,true);
    auto& b=other->cells();
    EXPECT_EQ(l.steps(),16);
    EXPECT_EQ(l.elapsed(),b.elapsed());
    EXPECT_EQ(l.audit().energy_error,b.audit().energy_error);
    for(Id n=1;n<=l.size();++n) {
        EXPECT_EQ(l.get(n)->cytoplasm,b.get(n)->cytoplasm);
        EXPECT_EQ(l.get(n)->flux,b.get(n)->flux);
        EXPECT_EQ(l.get(n)->position,b.get(n)->position);
        EXPECT_EQ(l.get(n)->separated,b.get(n)->separated);
        EXPECT_EQ(l.get(n)->atp_used,b.get(n)->atp_used);
    }
    EXPECT_EQ(s->water().state(),other->water().state());
    EXPECT_EQ(s->biochemistry().field_work(),other->biochemistry().field_work());
    EXPECT_TRUE(l.valid(world.grid(),h));
}
}
}
