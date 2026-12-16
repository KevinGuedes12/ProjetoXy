#include "engine/environment/climate.hpp"
#include <algorithm>
#include <chrono>

namespace xy::env {
namespace {
double fourth(double x){return x*x*x*x;}
}
SkyLayer SkyLayer::from(const AirColumn& a,const Cloud& c,double space) {
    const double vapor_path=a.kg[vapor]/a.area;
    const double co2_path=a.kg[co2]/a.area;
    const double cloud=-std::expm1(-c.kg/(.16*a.area));
    const double ir=-std::expm1(-(.18+.08*std::sqrt(vapor_path)+.13*std::log1p(co2_path)+1.5*cloud));
    return {cloud,.48*cloud,.09+.09*(-std::expm1(-vapor_path/20))+.05*cloud,ir,a.kelvin(),space};
}
double SkyLayer::sky_k() const {
    return std::sqrt(std::sqrt(ir*fourth(kelvin)+(1-ir)*fourth(space)));
}
Radiation split(const SkyLayer& sky,RadiativeProperties surface,double sun,double exposure,double net) {
    Radiation r;
    const auto t=sky.transmission();
    r.incoming=sun;
    r.reflected=sun*(sky.reflection+t*surface.albedo);
    r.short_air=sun*sky.absorption;
    const double up=exposure*solar::emission(sky.kelvin,sky.ir,sky.space);
    // Longwave lost to air is the grey share of *gross* surface emission minus downwelling.
    r.long_air=sky.ir*net-(1-sky.ir)*surface.emissivity*up;
    r.outgoing=up+net-r.long_air;
    r.ground=t*sun*(1-surface.albedo)-net;
    r.air=r.short_air+r.long_air-up;
    return r;
}
void Radiation::add(const Radiation& r) {
    incoming+=r.incoming; reflected+=r.reflected; short_air+=r.short_air;
    long_air+=r.long_air; outgoing+=r.outgoing; ground+=r.ground; air+=r.air;
}
void Period::add(const Period& p) {
    seconds+=p.seconds; temperature+=p.temperature; humidity+=p.humidity;
    min_k=std::min(min_k,p.min_k); max_k=std::max(max_k,p.max_k);
    rain+=p.rain; evap+=p.evap; frozen+=p.frozen; supply+=p.supply;
}
Climate::Climate(const World* w,const Atmosphere& a) {
    if(!w) return;
    data_.cells.resize(a.size());
    data_.months.emplace_back(a.size());
    for(Node i=0;i<a.size();++i) {
        auto& d=data_.cells[i];
        const auto& cfg=w->grid().config();
        const CellCoord p{std::min<std::int64_t>(cfg.width-1,i%a.width()*a.side()+a.side()/2),
            std::min<std::int64_t>(cfg.height-1,i/a.width()*a.side()+a.side()/2)};
        auto env=w->environment_at(p);
        d.skin_k=d.dry_k=d.initial_k=env.temperature_kelvin;
        d.initial_wet=env.moisture;
        d.material=w->surface_at(p)->material;
        auto& props=find_material(d.material)->properties;
        d.capacity=.5*a.at(i).area*props.dry_bulk_density_kg_m3.value.value_or(1600)
            *props.specific_heat_j_kg_k.value.value_or(800);
    }
}
SkyLayer Climate::layer(Node i,const Atmosphere& a,const Hydrology& h,double space) const {
    return SkyLayer::from(a.at(i),h.state().clouds[i],space);
}
void Climate::record(Node i,const Radiation& x,double exposure,double k) {
    auto& d=data_.cells[i];
    d.pending.add(x); d.covered+=exposure; d.weighted_k+=exposure*k;
}
Period Climate::history(Node i) const {
    Period h;
    for(const auto& m:data_.months) h.add(m.at(i));
    return h;
}
void Climate::tick(std::uint64_t tick,unsigned hz,Atmosphere& a,const Hydrology& h,Thermodynamics& t) {
    if(!a.size()) return;
    const auto start=std::chrono::steady_clock::now();
    const double dt=double(tick-data_.last_tick)/hz;
    if(!(dt>0 && dt<=water_period)) throw std::logic_error("climate interval");
    const double flux=solar::sky(t.planet(),double(tick)/hz-.5*dt).incident();
    water_.assign(a.size(),{});
    const auto& g=h.graph();
    for(Node i=0;i<g.basins.size();++i) {
        const auto& b=g.basins[i]; auto& w=water_[b.column]; const auto& p=h.at(i);
        w.evap+=p.evaporated; w.wet+=p.kg; w.capacity+=b.pore_kg; w.soil+=p.soil;
    }
    if(data_.month_s>=month_length) {
        if(data_.months.size()==13) data_.months.erase(data_.months.begin());
        data_.months.emplace_back(a.size()); data_.month_s=0;
    }
    const double share=std::min(dt,month_length-data_.month_s);
    if(share<dt) {
        if(data_.months.size()==13) data_.months.erase(data_.months.begin());
        data_.months.emplace_back(a.size());
    }
    for(Node i=0;i<a.size();++i) {
        auto& d=data_.cells[i];
        auto& col=a.columns_[i];
        const auto sky=layer(i,a,h,t.planet().space_k);
        const double exposure=dt*col.area;
        const double uncovered=std::max(0.,exposure-d.covered);
        double contact=0;
        if(uncovered>0) {
            const auto optics=solar::properties(d.material);
            const double net=uncovered*solar::emission(d.dry_k,optics.emissivity,sky.sky_k());
            auto rad=split(sky,optics,flux*uncovered,uncovered,net);
            contact=std::min({8*uncovered,.2*d.capacity,.2*col.capacity()})*(col.kelvin()-d.dry_k);
            d.dry_k+=(rad.ground+contact)/d.capacity;
            record(i,rad,uncovered,d.dry_k);
        }
        const auto& b=d.pending;
        const double change=b.air-contact;
        col.energy+=change;
        a.ledger_.climate_j+=change;
        d.skin_k=d.weighted_k/d.covered;
        d.cloud=sky.cloud; d.solar=b.incoming/exposure;
        d.net=(b.air+b.ground)/exposure; d.air_net=change/exposure;
        d.rain=h.state().clouds[i].rain/col.area;
        d.evap=water_[i].evap/col.area;
        d.supply=std::clamp(water_[i].wet/(50*col.area)+water_[i].soil/std::max(1.,water_[i].capacity),0.,1.);
        const auto r=a.read(i);
        const auto append=[&](auto& m,double n) {
            m[i].add({n,n*r.kelvin,n*r.relative,r.kelvin,r.kelvin,d.rain*n,d.evap*n,
                d.skin_k<273.15 ? n:0.,d.supply*n});
        };
        if(share<dt) append(data_.months[data_.months.size()-2],share);
        append(data_.months.back(),share<dt ? dt-share:dt);
        data_.integral.add(b);
        d.pending={}; d.covered=d.weighted_k=0;
    }
    data_.month_s=share<dt ? dt-share : data_.month_s+dt;
    data_.elapsed+=dt; data_.last_tick=tick; ++data_.updates;
    ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
bool Climate::valid(const Atmosphere& a,std::uint64_t tick) const {
    if(data_.last_tick>tick || data_.cells.size()!=a.size() || data_.months.empty() ||
        data_.months.size()>13 || data_.month_s<0 || data_.month_s>month_length+.001 || data_.elapsed<0) return false;
    for(auto& d:data_.cells) if(!(d.capacity>0 && d.dry_k>0 && d.dry_k<thermal_limit_k &&
        d.cloud>=0 && d.cloud<=1 && d.material<Material::water && d.covered>=0)) return false;
    for(auto& month:data_.months) {
        if(month.size()!=a.size()) return false;
        for(auto& m:month) if(m.seconds<0 || m.seconds>month_length+.001 || m.frozen>m.seconds ||
            m.rain<0 || m.evap<0 || (m.seconds && m.min_k>m.max_k)) return false;
    }
    const auto& r=data_.integral;
    return std::abs(r.residual())<=1e-8*(1+r.incoming+std::abs(r.outgoing));
}
}
