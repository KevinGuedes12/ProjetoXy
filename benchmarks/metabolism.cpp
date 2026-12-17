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
#include "engine/persistence/snapshot.hpp"
void log(const c::Lab& l, unsigned id,std::string_view kind) {
    auto& cell=*l.get(id);
    auto& net=cell.network.front();
    auto& sol=cell.cytoplasm;
    auto& out=l.medium(cell.medium)->fluid;
    auto a=l.audit();
    std::cout<<std::setprecision(10)<<kind<<'\t'<<l.elapsed()<<'\t'<<int(cell.state)<<'\t'<<sol.ph()<<'\t'<<l.read(id).voltage*1e3;
    for(auto key:{b::glucose,b::oxygen,b::atp,b::adp,b::amp,b::nad,b::nadh,b::lactate,b::co2,b::pi})
        std::cout<<'\t'<<sol.mol(key)*1.e18;
    for(auto key:{b::glucose,b::oxygen,b::lactate,b::co2}) std::cout<<'\t'<<out.mol(key)*1.e18;
    for(auto& f:net.flux) std::cout<<'\t'<<f.extent*1.e18;
    std::cout<<'\t'<<net.produced*1e18<<'\t'<<net.used*1e18<<'\t'<<cell.atp_used*1e18<<'\t'<<a.mass_error
        <<'\t'<<a.element_error<<'\t'<<a.charge_error<<'\t'<<a.energy_error<<'\t'<<a.species_error<<'\t'<<a.valid<<'\t'<<cell.cause<<'\t'<<cell.broken*.25<<'\t'<<out.ph()<<std::endl;
}
int series(int seconds) {
    std::cout<<"meio\ts\testado\tpH\tmV\tGlc\tO2\tATP\tADP\tAMP\tNAD\tNADH\tLac\tCO2\tPi\tGlc_ext\tO2_ext\tLac_ext\tCO2_ext"
        "\tglicolise\tfermentacao\toxidacao\tbomba_H\tsintase\tfuga\tAK\tAMP_rec\tG6P\tAla\tAsp\tdipeptideo\tUMP\tDPPC\tinsercao\ttrocas\tATPase"
        "\tATP_feito\tATP_rede\tATP_Na\tkg_err\tmol_atom_err\tC_err\tJ_err\tmol_err\tvalido\tcausa\truptura_s\tpH_ext\n";
    std::string_view cases[]{"aerobio","anoxico","sintese","escassez","natural"};
    for(unsigned mode=0;mode<5;++mode) {
        c::Lab l;
        WorldConfig config;config.grid={256,256,32,10};config.seed=425729344589ull;
        World world(config);Simulation sim(PhysicalTerrain(world),{60,600},{},&world);
        if(mode==4) {
            bool found=false;
            for(int y=0;y<256 && !found;++y) for(int x=0;x<256 && !found;++x) {
                auto p=*world.grid().cell_center({x,y});
                auto m=l.sample(p,world.grid(),sim.water(),false,.0001);
                if(!m) continue;
                found=true;
                auto id=l.create(m,5,0,l.medium(m)->fluid.kelvin());
                l.connect(m,true);l.configure(id,c::facilitated|c::channel|c::pump,.12);
                l.program(id,c::energy_net,1);
            }
            if(!found) return 2;
        } else l.experiment({5,7},mode,0,false);
        l.run(true);
        for(int i=0;i<=seconds*4;++i) {
            if(i>0) {
                if(mode==4 && i%40==0) l.contact(sim.water(),10,&sim.air());
                l.update(.25);
            }
            if(i==0 || i==1 || i==4 || i==16 || i==80 || i==240 || i==14400 || i==345600 || i==seconds*4)
                log(l,1,cases[mode]);
        }
        if(!l.valid(world.grid(),sim.water())) return 3;
    }
    return 0;
}
int cost(int n,std::string_view kind,unsigned threads,int count) {
    bool common=kind=="compartilhado",stable=kind=="equilibrio";
    int reps=0;
    double wall=0,work=0,mem=0,atp=0,sugar=0,initial=resources::working_set();
    int flowing=0;
    do {
        c::Lab l;
        l.parallelism(threads);l.adaptive(kind!="fixo");
        auto m=common?l.bath({5,7},6.*n,298.15,56):0u;
        for(int j=0;j<n;++j) {
            if(stable) {
                auto id=l.create(l.bath({5,7},6,298.15,50),5,50,298.15);
                l.program(id,c::energy_net,1);
                continue;
            }
            auto id=l.experiment({5,7},kind=="escassez"?3:0,m,false);
            if(common && !j) {
                l.dose(id,true,b::glucose,.65*6e-15*n);
                l.dose(id,true,b::oxygen,.25*6e-15*n);
                l.dose(id,true,b::pi,.18*6e-15*n);l.dose(id,true,b::dhp,.24*6e-15*n);
            }
            if(kind=="transporte") l.program(id,0,0);
            if(kind=="soluvel") l.program(id,c::energy_net&~(c::bit(c::chain)|c::bit(c::synthase)|c::bit(c::leak)),1);
            if(kind=="sem_Na") l.configure(id,c::facilitated,.12);
        }
        l.run(true);
        for(int h=0;h<2;++h) {
            if(h && kind=="perturbado") for(unsigned i=1;i<=l.media().size();++i) l.temperature(i,310);
            auto t=Timer::now();double t0=cpu();
            for(int i=0;i<count/2;++i) l.update(.25);
            wall+=std::chrono::duration<double>(Timer::now()-t).count();
            work+=cpu()-t0;
        }
        mem=std::max(mem,resources::working_set()-initial);
        if(!l.audit().valid) {std::cerr<<"audit failure "<<kind<<" "<<n<<std::endl;return 3;}
        for(auto& cell:l.cells()) {
            auto& net=cell.network.front();
            atp+=net.produced;
            sugar+=net.flux[c::sugar].extent;
            flowing+=net.flux[c::sugar].rate>0;
        }
        ++reps;
    } while(wall<.16 && reps<256);
    double ms=1000*wall/(count*reps);
    std::cout<<std::fixed<<std::setprecision(7)<<kind<<'\t'<<n<<'\t'<<threads<<'\t'<<count<<'\t'<<reps<<'\t'<<ms<<'\t'
        <<ms*4<<'\t'<<250/ms<<'\t'<<mem<<'\t'<<work/wall<<'\t'<<atp*1e18/(n*reps)<<'\t'
        <<sugar*1e18/(n*reps)<<'\t'<<flowing/reps<<std::endl;
    return 0;
}
int main(int argc,char** argv) {
    if(argc==2) return series(std::stoi(argv[1]));
    if(argc==5) return cost(std::stoi(argv[1]),argv[2],std::stoul(argv[3]),std::stoi(argv[4]));
    return 1;
}
