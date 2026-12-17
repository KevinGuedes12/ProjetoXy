#include "engine/persistence/snapshot.hpp"
#include <gtest/gtest.h>
#include <algorithm>

namespace xy::env {
namespace {
using persistence::SnapshotCodec;
TEST(Biomes, ControlledHabitats) {
    using enum Biome;
    auto c=[](double t,double rain,double amplitude) {
        return Biomes::classify({t,rain,.7,.65,amplitude,.65,.4,400});
    };
    EXPECT_EQ(c(24,2100,7),tropical);
    EXPECT_EQ(c(15,1300,17),temperate);
    EXPECT_EQ(c(6,1300,28),boreal);
    EXPECT_EQ(c(26,1100,8),savanna);
    EXPECT_EQ(c(14,650,12),prairie);
    EXPECT_EQ(c(14,340,12),steppe);
    EXPECT_EQ(c(25,80,8),hot_desert);
    EXPECT_EQ(c(9,80,22),cold_desert);
    EXPECT_EQ(c(-1,300,16),tundra);
    Habitat h{26,1900,.9,.9,6,.7,.5,1};
    EXPECT_EQ(Biomes::classify(h),marsh);
    EXPECT_EQ(Biomes::classify(h,false,true),mangrove);
    EXPECT_EQ(Biomes::classify(h,true),aquatic);
    EXPECT_EQ(Biomes::classify(h,false,false,45),rock);
    h.celsius=6;
    EXPECT_EQ(Biomes::classify(h,false,true),coast);
    h.elevation=2345;
    EXPECT_EQ(Biomes::classify(h),alpine);
}
TEST(Biomes, NoInstantForest) {
    Habitat dry{25,75,.25,.14,8,.6,.2,450},rain{25,2200,.85,.8,6,.8,.3,450};
    Patch p{dry,Biome::hot_desert,Biome::hot_desert};
    for(int i=0;i<27;++i) EXPECT_FALSE(Biomes::consider(p,rain));
    EXPECT_FALSE(Biomes::consider(p,dry));
    for(int i=0;i<27;++i) EXPECT_FALSE(Biomes::consider(p,rain));
    EXPECT_EQ(p.held,dry);
    EXPECT_TRUE(Biomes::consider(p,rain));
    EXPECT_EQ(p.current,Biome::tropical);
    EXPECT_EQ(p.held,rain);
    EXPECT_FALSE(Biomes::consider(p,dry));
    EXPECT_EQ(p.current,Biome::tropical);
}
using Buffer=std::vector<std::uint8_t>;
TEST(Biomes, FourChunksEqualWholeImageAndLeavePhysicsUntouched) {
    Buffer previous;
    for(Seed seed:{55,341,7124}) {
        WorldConfig cfg;cfg.grid={97,91,32,10};cfg.seed=seed;
        World w(cfg);Simulation s{PhysicalTerrain(w)};
        auto before=SnapshotCodec::capture(s);
        const auto& b=s.biomes();
        Buffer all(1024*1024*4),piece(512*512*4);
        paint(w,b,{0,0},64,64,1024,1024,false,all);
        EXPECT_NE(previous,all);
        for(int j:{1,0}) for(int i:{1,0}) {
            paint(w,b,{32*i,32*j},32,32,512,512,false,piece);
            for(int row=0;row<512;++row)
                ASSERT_TRUE(std::equal(piece.data()+row*2048,piece.data()+(row+1)*2048,
                    all.data()+((j*512+row)*1024+i*512)*4));
        }
        paint(w,b,{0,0},64,64,512,512,true,piece);
        EXPECT_EQ(before.water.state(),s.water().state());
        EXPECT_EQ(before.climate.state(),s.climate().state());
        EXPECT_EQ(before.biomes.state(),b.state());
        EXPECT_EQ(before.clock.ticks,s.clock().state().ticks);
        previous=std::move(all);
    }
}
TEST(Biomes, PhysicalWeekOrFullYear) {
    WorldConfig cfg;cfg.grid={8,8,8,10};cfg.seed=590;
    World w(cfg); Simulation s(PhysicalTerrain(w),{60,1024},{},&w);
    ASSERT_TRUE(s.clock().start());
    auto& a=s.air();
    auto& h=s.water();
    ASSERT_TRUE(h.add(0,1e6,293.15));
    ASSERT_TRUE(h.add_salt(0,Salt::nitrate,125));
    const int days=std::getenv("XY_YEAR") ? 365 : 7;
    for(int d=1;d<=days;++d) {
        s.advance(std::chrono::hours(24));
        while(s.clock().state().pending) s.process_due(UINT64_MAX);
        auto tick=s.clock().state().ticks;
        ASSERT_EQ(tick,std::uint64_t(d)*5184000);
        ASSERT_EQ(s.biomes().state().updates,d*4u);
        ASSERT_TRUE(s.climate().valid(a,tick));
        ASSERT_TRUE(s.biomes().valid(a,tick));
        ASSERT_TRUE(Hydrology::valid_soil(h.graph(),h.state()));
        ASSERT_TRUE(a.valid(w,PhysicalConstants{}.gravity_m_s2));
        ASSERT_LE(s.climate().state().months.size(),13);
        ASSERT_EQ(s.climate().history(0).seconds,double(d)*86400.);
        const auto gas=a.totals();
        for(unsigned j=0;j<vapor;++j)
            ASSERT_NEAR(gas.kg[j]+h.dissolved_gases()[j],a.ledger().initial.kg[j],1e-9*(1+gas.kg[j]));
        const auto r=h.totals(a);
        const auto& c=s.climate().state();
        ASSERT_LT(std::abs(r.error/r.natural()),1e-8);
        ASSERT_LT(std::abs(r.error_j/r.energy),1e-8);
        ASSERT_LT(std::abs(c.integral.residual()/c.integral.incoming),1e-8);
        ASSERT_EQ(s.climate().consolidated(),d>=360);
        if(d==7 || d%30==0 || d==days)
            std::cout<<"XY_DAY day="<<d<<" ticks="<<tick<<" air_K="<<a.read(0).kelvin
                     <<" skin_K="<<c.cells[0].skin_k<<" kg_rel="<<r.error/r.natural()
                     <<" J_rel="<<r.error_j/r.energy<<" rad_rel="<<c.integral.residual()/c.integral.incoming
                     <<" revision="<<s.biomes().state().revision<<std::endl;
    }
    EXPECT_GT(s.biomes().state().revision,0);
}
TEST(Biomes, MigratesSoilAndResumesMidVote) {
    const auto src=std::filesystem::path(__FILE__).parent_path()/"fixtures/universe-0.13.bin";
    ASSERT_EQ(SnapshotCodec::saved_engine(src),1300);
    auto f=SnapshotCodec::read(src);
    auto legacy=SnapshotCodec::restore(*f.world,std::move(f.simulation));
    EXPECT_EQ(legacy->water().state().soil.input[1],25);
    EXPECT_FALSE(legacy->biomes().state().patches.empty());
    WorldConfig cfg;cfg.grid={8,8,8,10};cfg.seed=238;
    World w(cfg);Simulation s(PhysicalTerrain(w),{60,1024},{},&w);
    auto advance=[](Simulation& a) {
        ASSERT_TRUE(a.clock().start() || a.clock().resume());
        a.advance(std::chrono::hours(6));
        while(a.clock().state().pending) a.process_due(UINT64_MAX);
        a.clock().pause();
    };
    advance(s);
    ASSERT_EQ(s.biomes().state().updates,1);
    auto path=std::filesystem::temp_directory_path()/("xy-biomes-"+std::to_string(automatic_seed()));
    SnapshotCodec::write(path,{1,2},w,SnapshotCodec::capture(s));
    auto l=SnapshotCodec::read(path);
    std::filesystem::remove(path);
    auto b=SnapshotCodec::restore(*l.world,std::move(l.simulation));
    const auto frozen=b->biomes();
    advance(s);advance(*b);
    EXPECT_EQ(frozen.state().updates,1);
    EXPECT_EQ(b->biomes().state().updates,2);
    EXPECT_EQ(s.biomes().state(),b->biomes().state());
    EXPECT_EQ(s.water().state(),b->water().state());
    EXPECT_EQ(s.climate().state(),b->climate().state());
}
}
}
