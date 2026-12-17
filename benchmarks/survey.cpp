#include "engine/simulation/simulation.hpp"
#include "engine/environment/habitat.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <cmath>
using namespace xy;
using namespace xy::env;

void examine(Simulation& s) {
    const auto& h=s.water();const auto& g=h.graph();const auto& a=s.air();
    unsigned quality[4]{},shortage[10]{},joint=0,missing=0,no_water=0,ok=0,strict=0,sites=0;
    const auto req=Profile::soil();
    for(Node i=0;i<a.size();++i) {
        auto e=observe(i,a,h,s.climate(),s.thermal().planet(),600);
        auto v=evaluate(e,req);missing+=e.ph<0;no_water+=e.molality<0;
        ok+=evaluate(e,Profile{}).status()==Suitability::compatible;
        strict+=v.status()==Suitability::compatible;
        const unsigned mask=(v.failed>>13)&1023;
        for(unsigned j=0;j<10;++j) shortage[j]+=(mask>>j)&1;
        joint+=!mask;
    }
    for(Node i=0;i<g.basins.size();++i) {
        auto d=h.soil(i);
        ++quality[unsigned(d.chemistry.quality)];
        auto e=observe_site(i,a,h,s.climate(),s.thermal().planet(),600);
        sites+=!(evaluate(e,req).failed&(1023u<<13));
    }
    std::cout<<"regions="<<a.size()<<" ph_unknown="<<missing<<" dry="<<no_water<<" physical="<<ok
        <<" strict="<<strict<<" together="<<joint<<" shortages=";
    for(auto n:shortage) std::cout<<n<<",";
    std::cout<<" basins="<<g.basins.size()<<" full_set="<<sites<<" ph_status=";
    for(auto n:quality) std::cout<<n<<",";
    std::cout<<std::endl;
}

int main(int argc,char** argv) {
    const auto size=argc>1?std::stoi(argv[1]):4096;
    const bool compare=argc>2;
    for(Seed seed:{425729344589ull,1739ull,832173ull}) {
        WorldConfig cfg;cfg.seed=seed;cfg.grid={size,size,32,10};cfg.strata.accounted_depth_m=compare?100:20;
        World w(cfg);
        Simulation s(PhysicalTerrain(w),{60,600},{},&w);
        std::cout<<"seed="<<seed<<" side="<<size<<" depth="<<cfg.strata.accounted_depth_m<<std::endl;
        auto run=[](Simulation& sim,bool all) {
            auto& h=sim.water();
            h.full_scan(all);h.parallelism(4);
            auto& c=sim.clock();c.turbo(true);c.start();
            auto start=std::chrono::steady_clock::now();
            while(c.state().ticks<36000) sim.process_due(36000);
            std::cout<<std::setprecision(9)<<"full="<<all<<" ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()
                <<" edges="<<h.processed_links()<<" marine="<<h.marine_links()<<" total="<<h.considered_links()
                <<" exchange="<<h.profile_ms[0]<<" soil="<<h.profile_ms[1]<<" flow="<<h.profile_ms[2]<<" hydro="<<h.profile_ms[3]<<std::endl;
        };
        if(compare) {
            Simulation ref(PhysicalTerrain(w),{60,600},{},&w,0,s.water());
            run(ref,true);run(s,false);
            if(ref.water().state()!=s.water().state() || ref.air().totals().kg!=s.air().totals().kg ||
                ref.climate().state()!=s.climate().state()) return 2;
            std::cout<<"identical=1"<<std::endl;
            return 0;
        }
        run(s,false);examine(s);
    }
}
