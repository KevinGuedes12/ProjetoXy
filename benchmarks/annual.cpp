#include "engine/persistence/snapshot.hpp"
#include "engine/environment/habitat.hpp"
#include "engine/resources/estimator.hpp"
#include <chrono>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <algorithm>
using namespace xy;
using namespace xy::env;
using Timer=std::chrono::steady_clock;

static void report(const Simulation& s,Timer::time_point start) {
    auto& h=s.water(); auto& g=h.graph(); auto& a=s.air(); auto& c=s.climate();
    auto r=h.totals(a); auto gas=a.totals(); auto held=h.dissolved_gases();
    auto& d=h.state().soil;
    auto tick=s.clock().state().ticks;
    double seconds=double(tick)/60;
    unsigned failed[std::size(factors)]{},missing[std::size(factors)]{};
    unsigned physical[3]{},strict[3]{},ph[4]{},biomes[std::size(names)]{},counts[10]{};
    Elements potential{},inventory{};
    double low=1e10,high=0,mean=0,rh=0,weathered=0,erosion=0,deposit=0,charge=0;
    std::vector<double> values;
    for(Node i=0;i<a.size();++i) {
        const auto t=c.at(i).skin_k;
        low=std::min(low,t); high=std::max(high,t); mean+=t/a.size();
        rh+=a.read(i).relative/a.size();
    }
    for(auto& patch:s.biomes().state().patches) ++biomes[unsigned(patch.current)];
    auto req=Profile::soil();
    for(Node i=0;i<g.basins.size();++i) {
        auto v=h.soil(i); auto e=observe_site(i,a,h,c,s.thermal().planet(),seconds);
        ++physical[unsigned(evaluate(e,Profile{}).status())]; auto verdict=evaluate(e,req);++strict[unsigned(verdict.status())];
        for(unsigned j=0;j<std::size(factors);++j) {
            failed[j]+=(verdict.failed>>j)&1;missing[j]+=(verdict.unknown>>j)&1;
        }
        ++ph[unsigned(v.chemistry.quality)];
        if(v.ph>=0) values.push_back(v.ph);
        charge=std::max(charge,std::abs(v.chemistry.residual));
        for(unsigned j=0;j<10;++j) {
            potential[j]+=v.available[j];
            counts[j]+=e.accessible[j]>=1.e-9;
            inventory[j]+=v.bound[j]+v.dissolved[j]+v.sorbed[j]+v.sedimentary[j]+v.surface_atoms[j]+v.ground_atoms[j];
        }
        weathered+=v.weathered;erosion+=v.erosion;deposit+=v.deposit;
    }
    std::sort(values.begin(),values.end());
    auto print=[](const auto& list){bool first=true;for(auto n:list) {if(!first) std::cout<<','; std::cout<<n; first=false;}};
    double gas_error=0;
    for(auto j:{nitrogen,oxygen,argon,co2})
        gas_error=std::max(gas_error,std::abs(gas.kg[j]+held[j]-a.ledger().initial.kg[j])/std::max(1.,a.ledger().initial.kg[j]));
    bool ok=h.valid_soil(g,h.state()) && h.valid(g,h.state()) && a.valid(*s.mechanics().terrain().source(),g.g) && c.valid(a,tick);
    std::cout<<std::setprecision(12)<<"ticks="<<tick<<" seconds="<<seconds<<" elapsed="<<std::chrono::duration<double>(Timer::now()-start).count()
        <<" ram="<<resources::working_set()<<" peak="<<resources::working_set(true)
        <<" water="<<r.liquid<<","<<r.ice<<","<<r.soil<<","<<r.deep<<","<<r.cloud<<","<<r.vapor
        <<" rain="<<h.ledger().rain<<" evap="<<h.ledger().evap<<" rh="<<rh<<" K="<<low<<","<<mean<<","<<high
        <<" air=";print(gas.kg); std::cout<<" gases_aq=";print(held);
    std::cout<<" eligible=";print(counts); std::cout<<" mol=";print(potential);std::cout<<" inventory=";print(inventory);
    std::cout<<" quality=";print(ph);
    if(values.size()) std::cout<<" ph="<<values.front()<<","<<values[values.size()/2]<<","<<values.back();
    std::cout<<" weathered="<<weathered<<" erosion="<<erosion<<" deposited="<<deposit<<" percolation="<<d.percolated<<" discharge="<<d.springs;
    std::cout<<" biomes=";print(biomes); std::cout<<" physical=";print(physical); std::cout<<" strict=";print(strict);
    std::cout<<" failed=";print(failed);std::cout<<" missing=";print(missing);
    std::cout<<" water_rel="<<r.error/r.natural()<<" energy_rel="<<r.error_j/r.energy<<" gas_rel="<<gas_error
        <<" charge="<<charge<<" valid="<<ok<<" reacted_s="<<d.elapsed<<std::endl;
}
// Audit the natural runs only. The atmosphere contributes C, O and N.
// Identical formula units and eroded grain masses are also checked by the
// snapshot reader, independently of the ten-element projection below.
using ElementTotals=std::array<long double,10>;
static ElementTotals elements(const Hydrology& h,const Atmosphere& air) {
    ElementTotals out{};
    auto gas=air.totals();
    const long double carbon=gas.kg[co2]/molar_masses()[co2];
    const long double water=h.totals(air).natural()/molar_masses()[vapor];
    out[0]=carbon;
    out[1]=2*water;
    out[2]=water+2*(carbon+gas.kg[oxygen]/molar_masses()[oxygen]);
    out[3]=2*gas.kg[nitrogen]/molar_masses()[nitrogen];
    for(Node i=0;i<h.graph().basins.size();++i) {
        auto v=h.soil(i);
        for(unsigned k=0;k<out.size();++k)
            out[k]+=v.fixed[k]+v.bound[k]+v.dissolved[k]+v.sorbed[k]+v.sedimentary[k]
                    +v.ground_atoms[k]+v.surface_atoms[k]+v.grains_in_transit[k];
    }
    return out;
}

static int audit(const std::filesystem::path& dir) {
    using xy::persistence::SnapshotCodec;
    for(Seed seed:{425729344589ull,1739ull,832173ull}) {
        WorldConfig cfg;cfg.grid={256,256,32,10};cfg.seed=seed;
        World world(cfg);Simulation sim(PhysicalTerrain(world),{60,600},{},&world);
        const auto initial=elements(sim.water(),sim.air());
        auto& clock=sim.clock();clock.turbo(true);clock.start();
        auto& p=sim.thermal().planet();
        for(auto day:{1./24,1.,7.,30.,90.,180.,360.,p.year_days}) {
            if(day>7 && seed!=425729344589ull) break;
            const auto target=std::uint64_t(std::ceil(day*p.day_s*60));
            auto file=dir/(std::to_string(seed)+"-"+std::to_string(target)+".bin");
            auto loaded=SnapshotCodec::read(file);
            auto& stored=loaded.simulation;
            if(stored.clock.ticks!=target || loaded.world->config().seed!=seed) return 2;
            const auto current=elements(stored.water,stored.air);
            auto water=stored.water.totals(stored.air);
            long double mass_error=water.error;
            const auto gas=stored.air.totals();const auto sol=stored.water.dissolved_gases();
            for(unsigned i=0;i<vapor;++i) mass_error+=gas.kg[i]+sol[i]-stored.air.ledger().initial.kg[i];
            for(Node i=0;i<stored.water.graph().basins.size();++i) {
                const auto a=stored.water.soil(i);
                // Mobile salt/mineral amounts are audited separately per
                // neutral formula by valid_soil in SnapshotCodec::read.
                mass_error+=a.sediment+a.deposit-a.erosion;
            }
            std::cout<<"seed="<<seed<<" tick="<<target<<" transfer_error_kg="<<mass_error<<" rel=";
            for(unsigned i=0;i<initial.size();++i) {
                const auto r=(current[i]-initial[i])/std::max(1.L,initial[i]);
                std::cout<<r<<",";
                if(!(std::abs(r)<1e-8)) return 3;
            }
            if(day<=1) {
                if(clock.state().mode==RunState::paused) clock.resume();
                while(clock.state().ticks<target) if(!sim.process_due(target)) return 4;
                if(stored.water.state()!=sim.water().state() || stored.air.totals().kg!=sim.air().totals().kg ||
                    stored.climate.state()!=sim.climate().state() || stored.biomes.state()!=sim.biomes().state()) return 5;
                std::cout<<" replay=identical";
            }
            std::cout<<std::endl;
        }
    }
    return 0;
}

int main(int argc,char** argv) {
    if(argc==3 && std::string_view(argv[1])=="--audit") return audit(argv[2]);
    WorldConfig cfg;cfg.grid={256,256,32,10};cfg.seed=argc>1?std::stoull(argv[1]):425729344589ull;
    cfg.strata.accounted_depth_m=100;
    World w(cfg);Simulation s(PhysicalTerrain(w),{60,600},{},&w);
    s.water().parallelism(1);
    auto& p=s.thermal().planet();
    const double year=p.year_days*p.day_s,stop=argc>2?std::min(year,std::stod(argv[2])*p.day_s):year;
    std::cout<<std::setprecision(14)<<"seed="<<cfg.seed<<" year="<<year<<" basins="<<s.water().graph().basins.size()<<std::endl;
    auto start=Timer::now();report(s,start);
    if(argc>3) std::filesystem::create_directories(argv[3]);
    auto& clock=s.clock();clock.turbo(true);clock.start();
    for(auto t:{3600.,86400.,7.*86400,30.*86400,90.*86400,180.*86400,360.*86400,year}) {
        const auto target=std::uint64_t(std::ceil(std::min(t,stop)*60));
        if(clock.state().mode==RunState::paused) clock.resume();
        while(clock.state().ticks<target) if(!s.process_due(target)) return 3;
        report(s,start);
        if(argc>3) {
            const auto dest=std::filesystem::path(argv[3])/(std::to_string(cfg.seed)+"-"+std::to_string(target)+".bin");
            persistence::SnapshotCodec::write(dest,{1,1},w,persistence::SnapshotCodec::capture(s));
            auto check=persistence::SnapshotCodec::read(dest);
            if(check.simulation.water.state()!=s.water().state()) return 4;
        }
        if(t>=stop) break;
    }
}
