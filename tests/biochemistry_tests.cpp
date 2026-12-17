#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <iostream>
#include <cmath>

namespace xy::chemistry::bio {
namespace {
using persistence::SnapshotCodec;
TEST(Bio,CatalogAndStoichiometry) {
    Code previous=0;
    int amino=0;
    for(auto& m:molecules()) {
        ASSERT_GT(m.id,previous);
        previous=m.id;
        EXPECT_EQ(molecule(m.id),&m);
        EXPECT_GT(m.molar_kg,0);
        if(m.group=="Aminoácido") ++amino;
    }
    EXPECT_EQ(amino,20);
    for(auto& polymer:polymers()) {
        EXPECT_TRUE(molecule(polymer.product));
        EXPECT_TRUE(rule(polymer.assembly) && rule(polymer.cleavage));
        EXPECT_EQ(polymer.residues.size(),2);
    }
    EXPECT_EQ(glucose,10);
    EXPECT_NEAR(molecule(atp)->molar_kg,.50315,.0001);
    EXPECT_FALSE(molecule(atp)->formation.has_value());
    EXPECT_EQ(*molecule(gly)->formation,-527500);
    EXPECT_EQ(molecule(gly)->reference_phase,"sólido");
    EXPECT_EQ(molecule(nad)->charge,-1);
    for(auto& r:rules()) {
        ASSERT_EQ(rule(r.id),&r);
        EXPECT_TRUE(balanced(r))<<r.name;
        auto bad=r;
        ++bad.terms[0].coefficient;
        EXPECT_FALSE(balanced(bad));
    }
}
TEST(Bio,BufferBoundariesSurviveFractionalVolumes) {
    Lab lab;
    for(double ph:{3.,11.}) for(double volume:{.053,.001,.213,1.}) {
        auto id=lab.create(volume,298.15,ph);
        ASSERT_NE(id,0u);
        EXPECT_DOUBLE_EQ(lab.get(id)->ph(),ph);
        EXPECT_TRUE(lab.valid(0));
        if(ph==3.) {
            EXPECT_FALSE(lab.add(id,proton,1.e-5));
            lab.add(id,atp,.001);
            lab.configure(id,hydrolysis,.01,true);
            EXPECT_FALSE(lab.step(id,hydrolysis,.25));
        }
    }
}
TEST(Bio,AllPathsAndBalances) {
    for(auto& r:rules()) {
        SCOPED_TRACE(std::string(r.name));
        Lab lab;
        auto v=lab.create(1,298.15,7);
        for(auto [id,n]:r.terms) if(n<0 && id!=water && id!=proton)
            ASSERT_TRUE(lab.add(v,id,-n*.001));
        ASSERT_TRUE(lab.configure(v,r.id,.00001,false));
        double g=lab.inspect(v,r.id).gibbs;
        bool done=lab.step(v,r.id,.25);
        EXPECT_EQ(done,!r.requires_coupling);
        auto c=lab.get(v)->find(r.id);
        auto a=lab.audit();
        std::cout<<"XYBIO "<<r.id<<" G_kJ="<<g/1000<<" extent_umol="<<c->extent*1e6<<" heat_J="<<a.heat
            <<" atp_umol="<<(a.atp_out-a.atp_in)*1e6<<" error_mol="<<a.max_error<<" charge_C="<<a.charge_error_c
            <<" residual_J="<<a.energy_error_j<<'\n';
        EXPECT_TRUE(a.valid);
        EXPECT_TRUE(lab.valid(0));
        EXPECT_NEAR(a.mass_error,0,1e-12);
        EXPECT_NEAR(a.species_error,0,1e-12);
        EXPECT_NEAR(a.charge_error_c,0,1e-9);
        EXPECT_NEAR(a.heat,-1000*r.h*c->extent,1e-10);
        if(done) {
            EXPECT_GT(c->extent,0);
            EXPECT_LT(g,0);
            for(auto [id,n]:r.terms) if(n>0 && id!=proton && id!=water)
                EXPECT_NEAR(amount(lab.get(v)->stock,id),c->extent*n,1e-16);
        }
    }
}
TEST(Bio,CatalystAffectsRateButNotGibbsOrEndPoint) {
    auto sample=[](double k,double ph,double cat) {
        Lab lab;auto v=lab.create(1,k,ph);
        lab.add(v,atp,.001);
        lab.add(v,adp,.001);
        lab.add(v,pi,.001);
        lab.configure(v,hydrolysis,cat,true);
        return lab;
    };
    auto a=sample(298.15,7.2,.00001),b=sample(298.15,7.2,.00002);
    auto rate=a.inspect(1,hydrolysis);
    auto warm=sample(308.15,7.2,.00001).inspect(1,hydrolysis);
    auto acidic=sample(298.15,5,.00001).inspect(1,hydrolysis);
    std::cout<<"rates_umol_s "<<1e6*rate.rate<<' '<<1e6*warm.rate<<' '<<1e6*acidic.rate<<' '<<1e6*b.inspect(1,hydrolysis).rate<<'\n';
    EXPECT_DOUBLE_EQ(rate.gibbs,b.inspect(1,hydrolysis).gibbs);
    EXPECT_DOUBLE_EQ(2*rate.rate,b.inspect(1,hydrolysis).rate);
    EXPECT_GT(warm.rate,rate.rate);
    EXPECT_LT(acidic.rate,rate.rate);
    EXPECT_EQ(sample(298.15,7,0).inspect(1,hydrolysis).rate,0);
    for(auto lab:{&a,&b}) {
        lab->run(true);
        for(int i=0;i<500;++i) lab->update(.25);
        EXPECT_TRUE(lab->audit().valid);
    }
    EXPECT_NEAR(a.get(1)->concentration(atp),b.get(1)->concentration(atp),1e-12);
    Lab eq;
    auto v=eq.create(1,298.15,7);
    eq.add(v,g6p,.001);eq.add(v,f6p,.004);
    eq.configure(v,isomerization,1,true);
    EXPECT_GT(eq.inspect(v,isomerization).gibbs,0);
    EXPECT_FALSE(eq.step(v,isomerization,.25));
    eq.add(v,g6p,.02);
    ASSERT_TRUE(eq.step(v,isomerization,.25));
    EXPECT_NEAR(eq.inspect(v,isomerization).gibbs,0,1e-6);
}
TEST(Bio,TransferFromLegacyChemistryIsDebitedOnce) {
    Network net;
    Id source=net.create(308.15);
    ASSERT_TRUE(net.add(source,SpeciesId::oxygen,.001));
    Lab lab;
    Id v=lab.create(1,298.15,7);
    auto initial=net.get(source)->thermal_j;
    EXPECT_FALSE(lab.import_solute(net,source,v,oxygen,.01));
    EXPECT_EQ(net.get(source)->thermal_j,initial);
    ASSERT_TRUE(lab.import_solute(net,source,v,oxygen,.0004));
    EXPECT_NEAR(net.get(source)->amount(SpeciesId::oxygen),.0006,1e-14);
    EXPECT_NEAR(lab.get(v)->concentration(oxygen),.0004,1e-14);
    EXPECT_NEAR(net.get(source)->thermal_j+lab.get(v)->thermal_j,initial,1e-13);
    EXPECT_TRUE(net.valid() && lab.valid(0));
}
TEST(Bio,AnoxicNetworkAndExplicitOxygenGate) {
    Lab l;
    Id v=l.create(1,298.15,7);
    for(auto code:{glucose,adp,pi,nad}) ASSERT_TRUE(l.add(v,code,.01));
    for(auto code:{glycolysis,fermentation,respiration}) ASSERT_TRUE(l.configure(v,code,1e-5,true));
    l.update(.25);
    EXPECT_EQ(l.elapsed(),0);
    l.run(true);l.update(.25);
    auto c=l.get(v);
    EXPECT_GT(c->concentration(atp),0);
    EXPECT_GT(c->concentration(lactate),0);
    EXPECT_EQ(c->concentration(co2),0);
    EXPECT_EQ(l.inspect(v,respiration).limiting,oxygen);
    l.add(v,oxygen,.001);l.update(.25);
    EXPECT_GT(c->concentration(co2),0);
    EXPECT_TRUE(l.audit().valid);
    EXPECT_FALSE(l.add(v,oxygen,NAN));
    EXPECT_FALSE(l.add(v,255,1));
    EXPECT_FALSE(l.configure(v,65535,1,true));
    EXPECT_FALSE(l.create(-1,298.15,7));
    EXPECT_FALSE(l.step(v,respiration,100));
}
TEST(Bio,SelectiveElectrochemicalExchange) {
    Lab lab;
    auto a=lab.create(1,298.15,7),b=lab.create(2,298.15,7);
    lab.add(a,atp,.002);lab.add(a,glucose,.001);lab.add(b,atp,.004);
    ASSERT_TRUE(lab.connect(a,b,atp,.1,.025));
    auto before=lab.gradient(lab.membranes()[0]);
    EXPECT_LT(before,0);
    lab.run(true);lab.update(1);
    EXPECT_GT(lab.get(b)->concentration(atp),.002);
    EXPECT_GT(lab.gradient(lab.membranes()[0]),before);
    EXPECT_EQ(lab.get(b)->concentration(glucose),0);
    ASSERT_TRUE(lab.connect(a,b,glucose,1,0));
    lab.update(1);
    EXPECT_GT(lab.get(b)->concentration(glucose),0);
    ASSERT_TRUE(lab.connect(a,b,glucose,0,0));
    EXPECT_EQ(lab.membranes().size(),1);
    EXPECT_TRUE(lab.valid(0));
}
TEST(Bio,MigrationThermalAndTurboReplay) {
    auto path=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.14.4.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(path),1404);
    auto old=SnapshotCodec::read(path);
    auto s=SnapshotCodec::restore(*old.world,std::move(old.simulation));
    auto& lab=s->biochemistry();
    EXPECT_EQ(lab.size(),0);
    auto a=lab.create(1,298.15,7),b=lab.create(1,298.15,7);
    auto& heat=s->thermal().experiment();
    auto t=heat.add(*thermal_state(Material::water,1.,310.));
    auto before=heat.get(t)->state.stored_j;
    EXPECT_FALSE(s->transfer_bio_heat(a,t,1e12));
    EXPECT_TRUE(s->transfer_bio_heat(a,t,418));
    EXPECT_NEAR(before-heat.get(t)->state.stored_j,418,1e-7);
    EXPECT_NEAR(lab.get(a)->temperature(),298.25,1e-10);
    lab.add(a,atp,.01);lab.add(a,maltose,.005);
    ASSERT_TRUE(lab.deposit(a,0,maltose,.001,s->water()));
    ASSERT_TRUE(lab.connect(a,b,maltose,.01,0));
    lab.configure(a,hydrolysis,1e-7,true);lab.run(true);
    auto run=[](Simulation& sim,unsigned ticks) {
        auto end=sim.clock().state().ticks+ticks;
        sim.clock().turbo(true);
        sim.clock().start();sim.clock().resume();
        while(sim.clock().state().ticks<end) {
            auto n=sim.clock().state().ticks;
            sim.process_due(end);
            ASSERT_GT(sim.clock().state().ticks,n);
        }
    };
    run(*s,1200);
    EXPECT_NEAR(lab.elapsed(),20,1e-10);
    auto file=std::filesystem::temp_directory_path()/("xy-bio-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(file,{1,5},*old.world,SnapshotCodec::capture(*s));
    auto save=SnapshotCodec::read(file);
    std::filesystem::remove(file);
    auto restored=SnapshotCodec::restore(*save.world,std::move(save.simulation));
    run(*s,1200);run(*restored,1200);
    auto& other=restored->biochemistry();
    EXPECT_EQ(*lab.get(a),*other.get(a));EXPECT_EQ(*lab.get(b),*other.get(b));
    EXPECT_EQ(lab.sites(),other.sites());EXPECT_EQ(lab.membranes(),other.membranes());
    EXPECT_EQ(lab.elapsed(),other.elapsed());
    EXPECT_EQ(lab.audit().heat,other.audit().heat);
    EXPECT_EQ(s->water().state(),restored->water().state());
}
}
}
