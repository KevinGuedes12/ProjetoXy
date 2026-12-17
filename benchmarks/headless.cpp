#include "engine/simulation/simulation.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <ctime>
using namespace xy;
using Timer=std::chrono::steady_clock;
static void report(const Simulation& s) {
    const auto& h=s.water();
    const auto& g=h.graph();
    auto budget=h.totals(s.air());
    double connected=0,river_max=0; unsigned pierced=0; env::Node worst=0;
    std::vector<double> stage(g.basins.size());
    for(env::Node i=0;i<g.basins.size();++i) {
        auto& b=g.basins[i];
        stage[i]=h.read(i).level-b.channel;
    }
    for(auto& e:g.links) {
        auto u=stage[e.a]>stage[e.b]?e.a:e.b,v=u==e.a?e.b:e.a;
        auto& a=g.basins[u];auto& b=g.basins[v];
        if(a.kind==WaterKind::river && b.kind==WaterKind::dry && stage[u]>e.sill+1e-9) {
            ++pierced;river_max=std::max(river_max,stage[u]-e.sill);
        }
        if(a.kind==WaterKind::ocean && b.kind==WaterKind::ocean && stage[v]>e.sill &&
            h.read(u).ice==0 && h.read(v).ice==0) {
            const auto diff=stage[u]+h.soil(u).change-stage[v]-h.soil(v).change;
            connected=std::max(connected,std::abs(diff));
        }
    }
    double area[4]{},kg[4]{},film=0,max_depth=0,sea=0;
    env::Node wet=0,peak=0;
    double sea_abs=0,marine_outliers=0;
    for(env::Node i=0;i<g.basins.size();++i) {
        const auto& b=g.basins[i];
        const auto& p=h.at(i);
        if(!p.kg) continue;
        ++wet;
        double level;
        const auto a=g.flooded(i,p.kg,level);
        area[unsigned(b.kind)]+=a;
        kg[unsigned(b.kind)]+=p.kg;
        if(b.kind==WaterKind::dry) {
            if(level-b.bottom>max_depth) { peak=b.sink; max_depth=level-b.bottom; }
            if(p.kg<.01*g.rho*a) film+=a;
        }
        if(b.kind==WaterKind::ocean) {
            if(std::abs(level)>sea) worst=i;
            sea=std::max(sea,std::abs(level));
            sea_abs+=a*std::abs(level);
            if(std::abs(level)>1) marine_outliers+=a;
        }
    }
    if(g.width==4096) {
        auto id=g.index({2888,952});
        unsigned faces=0,open=0,barriers=0;
        for(auto n:g.marine) {
            auto& e=g.links[n];
            if(e.a!=worst && e.b!=worst) continue;
            auto other=e.a==worst?e.b:e.a;
            ++faces;
            if(h.read(other).ice>0) ++barriers;
            else if(std::min(stage[worst],stage[other])>e.sill) ++open;
        }
        std::cout<<"sea_faces="<<faces<<" open="<<open<<" ice_neighbors="<<barriers<<" valley_kg="<<h.at(id).kg<<" depth="<<stage[id]-g.basins[id].bottom
            <<" sea_node="<<worst<<" sea_head="<<stage[worst]<<" sea_ice="<<h.read(worst).ice
            <<" sea_kg="<<h.at(worst).kg<<" gap="<<connected<<" banks="<<pierced<<" excess="<<river_max<<" ";
    }
    std::cout<<"edges="<<h.processed_links()<<" total="<<h.considered_links()<<" marine="<<h.marine_links()<<" ";
    const auto counts=h.census();
    std::cout<<"sleep="<<counts[0]<<" stable="<<counts[1]<<" active="<<counts[2]<<" critical="<<counts[3]<<" ";
    std::cout<<std::setprecision(12)<<"tick="<<s.clock().state().ticks<<" wet="<<wet<<" new_m2="<<area[0]
        <<" film="<<film<<" new_kg="<<kg[0]<<" peak="<<peak%g.width<<","<<peak/g.width<<" deepest="<<max_depth<<" sea_m2="<<area[1]<<" sea_max="<<sea
        <<" sea_abs_m="<<(area[1]?sea_abs/area[1]:0)<<" sea_over_1m_m2="<<marine_outliers
        <<" lake="<<area[2]<<" river="<<area[3]<<" rain="<<h.ledger().rain<<" moved="<<h.ledger().moved
        <<" water_rel="<<budget.error/budget.natural()<<" energy_rel="<<budget.error_j/budget.energy<<std::endl;
}
int main(int argc,char** argv) {
    int size=argc>1?std::stoi(argv[1]):4096;
    auto seconds=argc>2?std::stoull(argv[2]):600ull;
    if(size<=0 || size>4096 || seconds==0 || seconds>9'000'000'000ull) return 2;
    WorldConfig c; c.grid={size,size,32,10}; c.seed=425729344589ull;
    World w(c);
    Simulation s(PhysicalTerrain(w),{60,600}, {}, &w);
    std::cout<<"side="<<size<<" basins="<<s.water().graph().basins.size()<<" links="<<s.water().graph().links.size()<<std::endl;
    // Optional probe of the bed, spill height and surrounding passages at t=0.
    if(argc==7) {
        CellCoord pos{std::stoi(argv[5]),std::stoi(argv[6])};
        auto site=w.inspect(pos);
        if(!site) return 2;
        auto& g=s.water().graph();
        auto id=g.index(pos);
        auto& b=g.basins[id];
        std::cout<<"probe="<<pos.x<<","<<pos.y<<" basin="<<id<<" bottom="<<b.bottom
                 <<" storage_kg="<<g.capacity(id,site->drainage_elevation)<<" spill="<<site->drainage_elevation<<" cells="<<b.cells<<" kind="<<unsigned(b.kind)<<"\n";
        for(auto& e:g.links) if(e.a==id || e.b==id) {
            auto j=e.a==id?e.b:e.a;
            auto& other=g.basins[j];
            std::cout<<"near="<<j<<" sill="<<e.sill<<" bottom="<<other.bottom
                     <<" kind="<<unsigned(other.kind)<<" kg="<<other.initial_kg
                     <<" head="<<s.water().read(j).level-other.channel<<"\n";
        }
    }
    s.water().parallelism(argc>3?std::stoi(argv[3]):4);
    report(s);
    s.profile(true);
    const bool reference=argc>4 && std::string(argv[4])=="reference";
    if(!reference) s.clock().start();
    double elapsed=0;
    auto start=Timer::now();
    for(auto t:{10ull,60ull,600ull,3600ull,7200ull,14400ull,21600ull,32400ull,43200ull,54000ull,64800ull,75600ull,86400ull,seconds}) {
        if(t>seconds || t*60<=s.clock().state().ticks) continue;
        if(reference) while(s.clock().state().ticks<t*60) s.step();
        else {
            s.advance(std::chrono::seconds(t-s.clock().state().ticks/60));
            while(s.clock().state().pending) s.process_due(UINT64_MAX);
        }
        elapsed+=std::chrono::duration<double>(Timer::now()-start).count();
        std::cout<<"elapsed="<<elapsed<<" ";
        report(s);
        auto budget=s.water().totals(s.air());
        if(s.clock().state().ticks!=60*t || !env::Hydrology::valid(s.water().graph(),s.water().state())
           || !env::Hydrology::valid_soil(s.water().graph(),s.water().state())
           || !s.air().valid(w,PhysicalConstants{}.gravity_m_s2) || !s.climate().valid(s.air(),60*t)
           || !(std::abs(budget.error)<=1e-8*(budget.natural()+1))
           || !(std::abs(budget.error_j)<=1e-8*(std::abs(budget.energy)+1))) {
            std::cerr<<"Invalid state at "<<t<<std::endl;
            return 3;
        }
        start=Timer::now();
    }
    std::cout<<"wall="<<elapsed<<" speed="<<seconds/elapsed<<" tps="<<seconds*60/elapsed<<std::endl;
    std::cout<<"exchange soil flow total:";
    for(auto x:s.water().profile_ms) std::cout<<" "<<x;
    std::cout<<std::endl;
    s.scheduler().report([](const auto& name,auto v){ std::cout<<name<<" "<<v.calls<<" "<<v.ms<<" ms\n";});
}
