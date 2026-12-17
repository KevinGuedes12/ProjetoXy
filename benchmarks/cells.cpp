#include "engine/simulation/simulation.hpp"
#include "engine/resources/estimator.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
using namespace xy;
namespace b=chemistry::bio;
namespace c=chemistry::cell;
using Timer=std::chrono::steady_clock;
double cpu() {
#ifdef _WIN32
    FILETIME start,end,kernel,user;
    GetProcessTimes(GetCurrentProcess(),&start,&end,&kernel,&user);
    auto seconds=[](FILETIME t){return (double(t.dwHighDateTime)*4294967296.+t.dwLowDateTime)*1.e-7;};
    return seconds(kernel)+seconds(user);
#else
    return double(std::clock())/CLOCKS_PER_SEC;
#endif
}
void seed(c::Lab& l,unsigned n,std::string_view kind) {
    chemistry::Id m=0;
    for(unsigned j=0;j<n;++j) {
        if(j%32==0) m=l.bath({5.5,7.25},200,298.15,50);
        auto id=l.create(m,5,50,298.15);
        if(kind=="active" || kind=="pump") {
            l.dose(id,false,b::atp,4e-16);
            l.dose(id,false,b::pi,1.e-16);
            l.dose(id,false,b::dhp,1.e-16);
        }
        if(kind=="active" || kind=="diffusion") {
            l.dose(id,false,b::urea,1.e-15);
            l.dose(id,true,b::glucose,1e-15);
        }
        if(kind=="active" || kind=="channel") l.dose(id,true,c::sodium,1e-14);
        l.configure(id,kind=="active"?31:kind=="pump"?12:kind=="channel"?4:kind=="diffusion"?3:0,.25);
    }
    l.run(true);
}
void shock(c::Lab& l) {
    for(chemistry::Id m=1;m<=l.media().size();++m) {
        l.temperature(m,304);
        l.dose(l.medium(m)->ids[0],true,c::sodium,1e-12);
    }
}
int main(int argc,char** argv) {
    if(argc!=5) return 1;
    unsigned n=std::stoul(argv[1]),threads=std::stoul(argv[3]);
    std::string_view kind=argv[2];
    bool adaptive=std::stoi(argv[4])!=0;
    double ram=resources::working_set();
    if(kind=="world") {
        WorldConfig config;config.grid={256,256,32,10};config.seed=425729344589ull;
        World world(config);Simulation s(PhysicalTerrain(world),{60,600},{},&world);
        auto& l=s.cells();seed(l,n,"active");l.parallelism(threads);
        s.clock().turbo(true);s.clock().start();
        auto time=Timer::now();
        while(s.clock().state().ticks<3600) s.process_due(3600);
        auto wall=std::chrono::duration<double>(Timer::now()-time).count();
        std::cout<<"world n="<<n<<" seconds="<<wall<<" x="<<60/wall<<" balance="<<l.audit().valid
            <<" water="<<s.water().totals(s.air()).natural()<<" steps="<<l.steps()<<'\n';
        return !l.audit().valid;
    }
    constexpr int count=16;
    double wall=0,work=0,mean=0,peak=0,used=0;
    int batches=0;
    do {
        c::Lab l;
        seed(l,n,kind);
        l.adaptive(adaptive);l.parallelism(threads);
        // All batches start at the same physical state. No snapshot copy.
        double resident=resources::working_set();
        for(int half=0;half<2;++half) {
            if(half==1 && kind=="shock") shock(l);
            auto c0=cpu();auto start=Timer::now();
            for(int j=0;j<count/2;++j) l.update(.25);
            wall+=std::chrono::duration<double>(Timer::now()-start).count();
            work+=cpu()-c0;
            resident+=resources::working_set();
        }
        mean+=resident/3;
        peak=std::max(peak,resources::working_set(true));
        ++batches;
        auto audit=l.audit();
        if(!audit.valid || l.size()!=n) {std::cerr<<"balance "<<audit.mass_error<<' '<<audit.energy_error;return 2;}
        used=l.get(1)->atp_used;
        if((kind=="active" || kind=="pump") && !(used>0)) return 3;
    } while(wall<.12 && batches<5000);
    double step=wall/(count*batches);
    std::cout<<kind<<'\t'<<n<<'\t'<<threads<<'\t'<<adaptive<<'\t'<<batches<<'\t'<<std::setprecision(8)
        <<1000*step<<'\t'<<4000*step<<'\t'<<.25/step<<'\t'<<mean/batches<<'\t'<<peak<<'\t'
        <<(mean/batches-ram)*1048576/n<<'\t'<<100*work/wall<<'\t'<<used*1e18<<'\n';
}
