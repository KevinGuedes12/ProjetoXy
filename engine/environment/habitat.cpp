#include "engine/environment/habitat.hpp"
#include <cmath>

namespace xy::env {
Profile Profile::soil() {
    Profile p;
    p.chemistry=true;
    p.history_seconds=86400.;
    for(unsigned j=3;j<10;++j) p.min_available_mol_m2[j]=1.e-9;
    return p;
}
Verdict evaluate(const Evidence& e,const Profile& p) {
    Verdict r;
    auto range=[&](unsigned i,double v,double lo,double hi,bool defined=true) {
        if(!defined || !std::isfinite(v) || !(lo<=hi)) r.unknown|=1u<<i;
        else if(v<lo || v>hi) r.failed|=1u<<i;
    };
    range(0,e.water,p.water_kg_m2,1e30);
    range(1,e.kelvin,p.min_k,p.max_k);
    range(2,e.pa,p.min_pa,p.max_pa);
    range(3,e.rh,p.min_rh,p.max_rh);
    range(4,e.sun,p.min_sun,p.max_sun);
    if(p.chemistry) {
        range(5,e.ph,p.low_ph,p.high_ph,e.ph>=0);
        range(6,e.molality,0,p.max_molality,e.molality>=0);
    }
    if(p.chemistry && e.local) range(23,e.chemical_swing,0,1,e.chemical_seconds>=p.history_seconds);
    if(p.history_seconds>0) range(7,e.swing,0,p.max_swing,e.seconds>=p.history_seconds);
    for(unsigned k=0;k<gas_count;++k) range(k+8,e.partial[k],p.minimum_pa[k],1.e30);
    for(unsigned k=0;k<nutrients.size();++k) if(p.min_available_mol_m2[k]>0)
        range(k+13,e.accessible[k],p.min_available_mol_m2[k],1.e30);
    return r;
}
Evidence observe_site(Node id,const Atmosphere& a,const Hydrology& water,const Climate& climate,
                 const solar::Planet& planet,double seconds) {
    const auto& basin=water.graph().basins[id];
    const auto i=basin.column;
    Evidence e;
    const auto& d=climate.at(i);
    auto air=a.read(i);
    e.partial=air.partial; e.pa=air.pa; e.rh=air.relative;
    e.kelvin=d.skin_k;
    auto h=climate.history(i);
    e.seconds=h.seconds; e.measured=e.seconds>0;
    if(e.measured) e.swing=h.max_k-h.min_k;
    auto sky=climate.layer(i,a,water,planet.space_k);
    const auto beam=e.measured ? d.solar : solar::sky(planet,seconds).incident();
    e.sun=beam*sky.transmission();
    e.net=d.net;
    auto soil=water.soil(id);
    e.water=(soil.liquid+water.read(id).liquid)/basin.area;
    e.local=true; e.chemical_seconds=soil.observed; e.chemical_swing=soil.swing;
    e.molality=soil.liquid>0 ? soil.molality : -1;
    e.ph=soil.ph;
    for(unsigned j=0;j<nutrients.size();++j) e.accessible[j]=soil.available[j]/basin.area;
    return e;
}
Evidence observe(Node i,const Atmosphere& a,const Hydrology& water,const Climate& climate,
                 const solar::Planet& planet,double seconds) {
    // Never mix disconnected basins. Use the largest basin as representative.
    const auto& g=water.graph();
    auto& ids=g.catchments.at(i);
    if(ids.empty()) return {};
    Node pick=ids.front();
    for(auto id:ids) if(g.basins[id].area>g.basins[pick].area) pick=id;
    return observe_site(pick,a,water,climate,planet,seconds);
}
}
