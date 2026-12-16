#include "engine/environment/climate.hpp"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <stdexcept>

namespace xy::env {
namespace {
using W=WaterThermal;
constexpr double base=W::melting_k;
double liquid_h(double k) {return W::fusion+W::liquid_cp*(k-base);}
PhaseReading phases(const Pool& p) {return phase_reading({Material::water,p.kg,p.j});}
CellCoord point(const ThermalRegion& r,std::size_t i) {
    return {r.layout.origin.x+std::int64_t(i)%r.layout.width,r.layout.origin.y+std::int64_t(i)/r.layout.width};
}
bool physical(double kg,double j) {
    return kg>=0 && kg<1e29 && j>=-kg*W::ice_cp*base && j<=kg*W::saturated_liquid_h*1.000000001;
}
}
Activity Hydrology::classify(Node i) const {
    const auto& p=at(i);
    const auto& b=graph().basins[i];
    const auto& c=data_.clouds[b.column];
    if(c.rain>0 && c.rain>.01*b.area) return Activity::critical;
    if(!p.kg && !p.soil && !c.rain) {
        if(!data_.soil.stocks.empty()) {
            const auto& s=data_.soil.stocks[i];
            for(auto n:s.suspended) if(n) return Activity::active;
            for(auto n:s.solution) if(n) return Activity::active;
        }
        return Activity::sleeping;
    }
    const double flow=std::abs(p.east)+std::abs(p.south);
    if((p.kg && p.j>0 && p.j<p.kg*W::fusion) || flow*water_period>.2*p.kg)
        return Activity::critical;
    if(flow>0 || c.rain || (p.kg && p.kg<.01*b.area*graph().rho)) return Activity::active;
    return Activity::stable;
}
void Hydrology::rebuild_activity() {
    counts_={};
    states_.resize(data_.pools.size());
    shifts_.resize(states_.size());
    curves_.resize(states_.size());
    dirty_.assign(states_.size(),1);
    if(!graph_) return;
    for(Node i=0;i<states_.size();++i) {
        if(i>=graph().basins.size() || graph().basins[i].column>=data_.clouds.size() ||
            (!data_.soil.stocks.empty() && i>=data_.soil.stocks.size())) break;
        ++counts_[unsigned(states_[i]=classify(i))];
    }
}
void Hydrology::wake(Node i) {
    if(i>=states_.size()) return;
    dirty_[i]=1;
    if(states_[i]<Activity::active) {
        --counts_[unsigned(states_[i])];
        states_[i]=Activity::active;
        ++counts_[unsigned(Activity::active)];
    }
}
SurfaceSample SurfaceWater::sample(CellCoord p,SurfaceSample s) const {
    const auto i=graph->index(p);
    const auto& z=stages[i];
    if(z.initial) return s;
    s.water_depth=float(std::max(0.,z.level-s.elevation));
    if(!s.water_depth) s.water=WaterKind::dry;
    else if(s.water==WaterKind::dry) s.water=WaterKind::lake;
    return s;
}
std::shared_ptr<const SurfaceWater> Hydrology::surface() const {
    if(!surface_) {
        auto layer=std::make_shared<SurfaceWater>();
        layer->graph=graph_;
        layer->stages.reserve(data_.pools.size());
        for(Node i=0;i<data_.pools.size();++i) {
            auto& p=at(i);
            double level=-1.e9;
            if(p.kg>0) graph().flooded(i,p.kg,level);
            layer->stages.push_back({level,!ledger().updates && !graph().basins[i].channel && p.kg==graph().basins[i].initial_kg,
                p.kg>0 && phases(p).fractions[0]>.5});
        }
        surface_=std::move(layer);
    }
    return surface_;
}
WaterReading Hydrology::read(Node i) const {
    const auto& p=at(i);
    WaterReading r;
    r.area=graph().flooded(i,p.kg,r.level);
    r.depth=r.area>0 ? p.kg/(graph().rho*r.area) : 0;
    const auto ph=phases(p);
    r.k=ph.kelvin;
    r.ice=ph.fractions[0]*p.kg;
    r.liquid=ph.fractions[1]*p.kg;
    const double cap=graph().basins[i].pore_kg;
    r.saturation=cap>0 ? p.soil/cap : 0;
    if(const auto f=data_.tracers.find(i);f!=data_.tracers.end())
        r.mol=std::accumulate(f->second.mol.begin(),f->second.mol.end(),0.);
    if(!data_.soil.stocks.empty()) for(auto amount:data_.soil.stocks[i].mobile) r.mol+=2*amount;
    return r;
}
WaterTotals Hydrology::totals(const Atmosphere& a,const Thermodynamics* t,const chemistry::Network* c) const {
    WaterTotals r;
    for(const auto& p:data_.pools) {
        r.ice+=p.kg*phases(p).fractions[0];
        r.liquid+=p.kg;
        r.soil+=p.soil;
        r.energy+=p.j;
        r.energy+=p.soil_j;
    }
    r.liquid-=r.ice;
    for(const auto& cloud:data_.clouds) {r.cloud+=cloud.kg; r.energy+=cloud.j;}
    auto air=a.totals();
    r.vapor=air.kg[vapor];
    r.energy+=air.energy;
    const auto& l=ledger();
    const auto& b=a.ledger();
    r.error=r.natural()-l.initial-l.input-b.initial.kg[vapor]-b.external.kg[vapor];
    r.error_j=r.energy-l.initial_j-l.input_j-l.solar_j-l.skin_j-b.initial.energy-b.external.energy+b.contact_j-b.climate_j;
    if(t) {
        const auto& net=t->experiment();
        for(ReservoirId id=1;id<=net.size();++id) {
            const auto& s=net.get(id)->state;
            if(s.material==Material::water) r.experiments+=s.mass_kg;
        }
    }
    if(c && c->size()) r.experiments+=c->balance().current.mol[unsigned(Ion::water)]*molar_masses()[vapor];
    return r;
}
bool Hydrology::add(Node i,double kg,double k) {
    if(i>=data_.pools.size() || !(kg>0 && kg<=1e12 && k>=180 && k<=350)) return false;
    auto& p=data_.pools[i];
    if(p.kg+kg==p.kg) return false;
    const auto sample=thermal_state(Material::water,kg,k);
    if(!sample) return false;
    double j=sample->stored_j;
    p.kg+=kg; p.j+=j;
    wake(i);
    invalidate();
    data_.ledger.input+=kg; data_.ledger.input_j+=j;
    return true;
}
bool Hydrology::heat(Node i,double j) {
    if(i>=data_.pools.size()) return false;
    auto& p=data_.pools[i];
    if(!p.kg || !(p.j+j>=-90*W::ice_cp*p.kg && p.j+j<=liquid_h(350)*p.kg)) return false;
    p.j+=j;
    wake(i);
    invalidate();
    data_.ledger.input_j+=j;
    return true;
}
bool Hydrology::salt(Node i,double mol) {
    if(i>=data_.pools.size() || !(mol>0 && mol<=1e12) || read(i).liquid<=0) return false;
    wake(i);
    auto& t=data_.tracers[i];
    t.mol[unsigned(Ion::sodium)]+=mol;
    t.mol[unsigned(Ion::chloride)]+=mol;
    return true;
}
bool Hydrology::dissolve(Node i,chemistry::Network& c,chemistry::Id id,Ion type,double mol) {
    auto* s=chemistry::species(type);
    if(!s || !(s->phases&chemistry::aqueous) || !c.get(id) || i>=data_.pools.size() || read(i).liquid<=0) return false;
    const double before=c.get(id)->thermal_j;
    if(!c.withdraw(id,type,mol)) return false;
    const double j=before-c.get(id)->thermal_j;
    data_.tracers[i].mol[unsigned(type)]+=mol;
    data_.pools[i].j+=j;
    wake(i);
    invalidate();
    data_.ledger.input_j+=j;
    return true;
}
bool Hydrology::pour(Node i,ThermalNetwork& net,ReservoirId id,double kg) {
    if(i>=data_.pools.size() || !net.get(id)) return false;
    auto s=net.get(id)->state;
    if(s.material!=Material::water || phase_reading(s).fractions[2]>0 || !net.withdraw(id,kg)) return false;
    auto& p=data_.pools[i];
    const auto j=net.last_matter_transfer().carried_j;
    p.kg+=kg; p.j+=j;
    wake(i);
    invalidate();
    data_.ledger.input+=kg; data_.ledger.input_j+=j;
    return true;
}

// The water tail of a surface network samples the canonical pools. Solid contacts
// always precede it. Only net changes since projection enter the next water step.
void Hydrology::project(const World& w,ThermalRegion& r) const {
    auto& n=r.network;
    while(!n.reservoirs_.empty() && n.reservoirs_.back().state.material==Material::water) {
        const auto& s=n.reservoirs_.back().state;
        n.energy_.initial-=s.stored_j;
        n.mass_.initial-=s.mass_kg;
        n.reservoirs_.pop_back();
    }
    for(std::size_t i=0;i<r.cells.size();++i) {
        auto& layer=r.cells[i][2];
        auto pt=point(r,i);
        auto id=graph().index(pt);
        const auto& p=at(id);
        if(layer.id) r.remainder_j[i]=0;
        layer={};
        const auto s=*w.surface_at(pt);
        double level{};
        graph().flooded(id,p.kg,level);
        double depth=std::min(Thermodynamics::effective_layer_m,
            !ledger().updates && !graph().basins[id].channel && p.kg==graph().basins[id].initial_kg ? double(s.water_depth) : level-s.elevation);
        double m=depth*w.cell_area_m2()*graph().rho;
        if(p.kg && m>=thermal_mass_min_kg) {
            r.normals[i]={0,0,1};
            layer={n.insert({Material::water,m,m*(p.j/p.kg)},true),depth};
            if(!layer.id) throw std::logic_error("water skin");
        } else r.normals[i]=solar::terrain_normal(w,pt);
    }
}
void Hydrology::migrate(const World&,Thermodynamics::Regions& regions) {
    // Replace the initial specific enthalpy for the legacy skin, without adding its mass again.
    std::vector<double> correction(data_.pools.size());
    for(auto& [key,r]:regions) for(std::size_t i=0;i<r.cells.size();++i) {
        auto* res=r.network.get_mutable(r.cells[i][2].id);
        if(!res) continue;
        const Node id=graph().index(point(r,i));
        const auto& p=at(id);
        if(!(p.kg>0)) throw std::logic_error("legacy water without basin");
        correction[id]+=res->state.stored_j-res->state.mass_kg*(p.j/p.kg);
        res->added_j=res->removed_j=0;
    }
    for(Node i=0;i<correction.size();++i) {
        data_.pools[i].j+=correction[i];
        data_.ledger.initial_j+=correction[i];
    }
}

void Hydrology::transport(double dt) {
    const auto& g=graph();
    ranges(unsigned(data_.pools.size()),[&](Node first,Node last){
        for(Node i=first;i<last;++i) {
            auto& s=scratch_[i];
            auto& p=data_.pools[i];
            p.east=p.south=0;
            if(!p.kg) {s.level=g.basins[i].bottom; continue;}
            s.area=g.flooded(i,p.kg,s.level,&curves_[i]);
            const auto ph=phases(p);
            s.liquid=ph.fractions[1]*p.kg;
            s.h=liquid_h(ph.kelvin);
            if(s.liquid<=0) continue;
            const auto& b=g.basins[i];
            const auto free=std::max(0.,b.pore_kg-p.soil);
            const auto amount=std::min({free,.5*s.liquid,b.intake_kg_s*dt*(s.area/b.area)*free/std::max(b.pore_kg,1.e-16)});
            if(amount>0) {
                if(!data_.soil.stocks.empty()) {
                    auto& x=data_.soil.stocks[i];
                    for(unsigned k=0;k<x.mobile.size();++k) {
                        const double n=x.mobile[k]*(amount/s.liquid);
                        x.mobile[k]-=n; x.solution[k]+=n;
                    }
                }
                if(auto f=data_.tracers.find(i); f!=data_.tracers.end()) {
                    auto& t=f->second;
                    for(unsigned k=0;k<t.mol.size();++k) {
                        const auto m=t.mol[k]*(amount/s.liquid);
                        t.mol[k]-=m; t.soil[k]+=m;
                    }
                }
                p.kg-=amount; p.soil+=amount;
                p.j-=amount*s.h; p.soil_j+=amount*s.h;
                s.infiltration=amount;
                s.liquid-=amount;
                s.area=g.flooded(i,p.kg,s.level,&curves_[i]);
            }
        }
        // Translate each basin's bed and water together; surveyed internal
        // hypsometry is unchanged. The higher lip controls the shared pass.
        if(!data_.soil.stocks.empty()) for(Node i=first;i<last;++i) {
            auto& u=scratch_[i];
            // Only erosion or deposition changes this offset. Stagger a
            // defensive re-evaluation to avoid a periodic full-world rescan.
            static constexpr unsigned deadlines[]{36,6,2,1};
            if(dirty_[i] || (ledger().updates+i)%deadlines[unsigned(states_[i])]==0) {
                const auto& soil=data_.soil.stocks[i];
                double offset=0;
                for(unsigned k=0;k<grains.size();++k) {
                    const auto delta=soil.deposit[k]-soil.removed[k];
                    if(delta!=0) offset+=delta/(*find_material(grains[k])->properties.dry_bulk_density_kg_m3.value*g.basins[i].area);
                }
                shifts_[i]=offset; dirty_[i]=0;
            }
            u.shift=shifts_[i];
            u.level+=u.shift;
        }
        for(Node i=first;i<last;++i) scratch_[i].level-=g.basins[i].channel;
    });
    flowing_.clear();
    flux_.resize(g.links.size());
    proposals_.resize(g.links.size());
    ranges(unsigned(g.links.size()),[&](Node first,Node last) {
        for(Node n=first;n<last;++n) {
            auto& q=flux_[n]; q=0;
            const auto& l=g.links[n];
            if(!scratch_[l.a].liquid && !scratch_[l.b].liquid) continue;
            const bool forward=scratch_[l.a].level>scratch_[l.b].level;
            auto& u=scratch_[forward?l.a:l.b];
            auto& v=scratch_[forward?l.b:l.a];
            const double sill=l.sill+std::max(u.shift,v.shift);
            const double drop=u.level-std::max(sill,v.level);
            if(u.liquid<=0 || drop<=1.e-6) continue;
            const double aperture=std::min(u.level-sill,u.liquid/(g.rho*u.area));
            const double speed=std::sqrt(2*g.g*drop/(1+g.side/std::max(.01,aperture)));
            q=g.rho*std::min(.35*g.side*aperture*speed*dt,.25*drop*std::min(u.area,std::max(g.side*g.side,v.area)));
            // Reserve half the head gap at each end. Bound combined transfers
            // across *all* faces, including the receiving end of a confluence.
            const auto src=forward?l.a:l.b;
            const double floor=std::max(sill,u.level-.5*(u.level-v.level));
            const double available=data_.pools[src].kg-g.capacity(src,floor-u.shift+g.basins[src].channel);
            if(available<=0 || q<=0) {q=0; continue;}
            proposals_[n]={q/available,q/(.5*g.rho*(u.level-v.level)*std::max(g.side*g.side,v.area))};
            if(!forward) q=-q;
        }
    });
    for(Node n=0;n<g.links.size();++n) if(double q=flux_[n];q!=0) {
        const auto& l=g.links[n];
        auto& u=scratch_[q>0?l.a:l.b];
        auto& v=scratch_[q>0?l.b:l.a];
        flowing_.push_back(n);
        u.donor+=proposals_[n][0];
        v.receiver+=proposals_[n][1];
        u.out+=std::abs(q);
    }
    for(auto& u:scratch_) if(u.out>0) {
        u.donor=std::max({1.,u.donor,u.out/(.45*u.liquid)});
        u.out=0;
    }
    for(auto n:flowing_) {
        auto& q=flux_[n];
        const auto& l=g.links[n];
        auto& u=scratch_[q>0?l.a:l.b];
        q/=std::max(u.donor,scratch_[q>0?l.b:l.a].receiver);
        u.out+=std::abs(q);
        if(!data_.soil.stocks.empty()) {
            soil_move_[l.a]={}; soil_move_[l.b]={};
        }
    }
    if(!data_.soil.stocks.empty()) for(Node i=0;i<scratch_.size();++i) {
        const auto& u=scratch_[i];
        if(u.out>0 || data_.clouds[g.basins[i].column].rain>0) erode(i,dt,std::min(u.out,.45*u.liquid));
    }
    changes_.clear();
    for(auto n:flowing_) {
        const auto& l=g.links[n];
        const bool forward=flux_[n]>0;
        Node from=forward?l.a:l.b, to=forward?l.b:l.a;
        auto& u=scratch_[from]; auto& v=scratch_[to];
        const double q=std::abs(flux_[n]);
        u.mass-=q; v.mass+=q;
        u.heat-=q*u.h; v.heat+=q*u.h;
        data_.ledger.moved+=q;
        if(!data_.soil.stocks.empty()) {
            const auto& s=data_.soil.stocks[from];
            auto& f=soil_move_[from]; auto& t=soil_move_[to];
            for(unsigned k=0;k<s.mobile.size();++k) {
                const auto n=s.mobile[k]*(q/u.liquid);
                f.salt[k]-=n; t.salt[k]+=n;
                if(k>=5) continue;
                const auto m=s.suspended[k]*(q/u.liquid);
                f.sediment[k]-=m; t.sediment[k]+=m;
            }
        }
        if(auto f=data_.tracers.find(from); f!=data_.tracers.end()) {
            auto& src=changes_[from].mol; auto& dst=changes_[to].mol;
            for(unsigned k=0;k<src.size();++k) {
                double m=f->second.mol[k]*(q/u.liquid);
                src[k]-=m; dst[k]+=m;
            }
        }
        for(Node i:{from,to}) {
            data_.pools[i].east+=l.east*(forward?q:-q)/dt;
            data_.pools[i].south+=l.south*(forward?q:-q)/dt;
        }
    }
    for(const auto& [id,d]:changes_) {
        auto& t=data_.tracers[id];
        for(unsigned k=0;k<t.mol.size();++k) t.mol[k]+=d.mol[k];
    }
    counts_={};
    for(Node i=0;i<scratch_.size();++i) {
        auto& p=data_.pools[i];
        data_.ledger.infiltration+=scratch_[i].infiltration;
        if(!scratch_[i].out && !scratch_[i].receiver) {
            ++counts_[unsigned(states_[i]=classify(i))];
            continue;
        }
        if(!data_.soil.stocks.empty()) {
            auto& s=data_.soil.stocks[i];
            for(unsigned j=0;j<s.mobile.size();++j) {
                s.mobile[j]+=soil_move_[i].salt[j];
                if(j>=5) continue;
                s.suspended[j]+=soil_move_[i].sediment[j];
            }
        }
        p.kg+=scratch_[i].mass; p.j+=scratch_[i].heat;
        ++counts_[unsigned(states_[i]=classify(i))];
    }
}

void Hydrology::exchange(double dt,Atmosphere& a,Thermodynamics* t,double time) {
    const auto& g=graph();
    auto& b=data_.ledger;
    const auto sun=t ? solar::sky(t->planet(),time).incident() : 0;
    weather_.assign(a.size(),{});
    for(Node i=0;i<a.size();++i) {
        auto& cloud=data_.clouds[i];
        auto& w=weather_[i];
        auto& air=a.columns_[i];
        const auto r=a.read(i);
        // Only the previous suspended stock may fall in this step.
        const double rain=std::max(0.,cloud.kg-.1*air.area)*(-std::expm1(-dt/600));
        const double j=cloud.kg>0 ? cloud.j*(rain/cloud.kg) : 0;
        cloud.kg-=rain; cloud.j-=j; cloud.rain=rain/dt;
        b.rain+=rain;
        w.rain=rain/air.area; w.rain_j=j/air.area;
        if(r.relative>1) {
            const double hl=liquid_h(std::clamp(r.kelvin,base,333.15));
            const double latent=enthalpy(vapor,r.kelvin)-hl;
            const double m=std::min(air.kg[vapor]*(1-1/r.relative)*(-std::expm1(-dt/120)),
                std::max(0.,std::min(1.,400-r.kelvin))*air.capacity()/std::max(1.,latent));
            cloud.kg+=m; cloud.j+=m*hl;
            b.condensed+=m;
            w.vapor-=m; w.energy-=m*hl;
        }
        w.k=r.kelvin; w.partial=r.partial[vapor];
        w.wind=std::min(2.,std::hypot(air.east,air.south)*120/air.mass());
    }
    // The column owns its pools, its pending climate contribution and its
    // private budget. Only the fixed-order commit below modifies global sums.
    ranges(unsigned(a.size()),[&](Node first,Node last) {
        for(Node column=first;column<last;++column) {
            auto& w=weather_[column];
            w.column_area=a.at(column).area;
            const auto layer=t && t->climate_ ? t->climate_->layer(column,a,*this,t->planet().space_k) : SkyLayer{};
            const auto exchange_pool=[&](Node id) {
                const auto& basin=g.basins[id];

                auto& p=data_.pools[id];
                p.evaporated=0;
                if(states_[id]==Activity::sleeping && !w.rain && !p.kg && !p.soil) return;
                if(!data_.soil.stocks.empty()) pores(id,dt,w,a.at(basin.column));
                p.kg+=w.rain*basin.area;
                p.j+=w.rain_j*basin.area;
                if(!p.kg) return;
                // A shallow active skin can reach the thermal network's boiling plateau.
                // Remove the energy above saturated liquid along with the vapour it produces.
                if(p.j>p.kg*W::saturated_liquid_h) {
                    const double hv=enthalpy(vapor,W::boiling_k);
                    const double m=std::min(p.kg,(p.j-p.kg*W::saturated_liquid_h)/(hv-W::saturated_liquid_h));
                    const double j=(m==p.kg) ? p.j : m*hv;
                    p.kg-=m; p.j-=j;
                    w.vapor+=m; w.energy+=j;
                    w.evap+=m; p.evaporated=m/dt;
                    if(!p.kg) return;
                }
                double level{};
                const double area=g.flooded(id,p.kg,level,&curves_[id]);
                const double inactive=std::max(0.,area-scratch_[id].active);
                auto ph=phases(p);
                if(inactive>0) {
                    if(t) {
                        const auto o=solar::properties(Material::water,ph.fractions[0]);
                        const double ref=t->climate_ ? layer.sky_k() : t->planet().space_k;
                        const double emission=solar::emission(ph.kelvin,o.emissivity,ref)*inactive*dt;
                        const double net=sun*layer.transmission()*(1-o.albedo)*inactive*dt-emission;
                        // A thin film cannot exchange an arbitrary amount of energy in one explicit step.
                        const double q=std::clamp(net,-std::max(0.,.2*(p.j+p.kg*W::ice_cp*base)),
                            std::max(0.,.2*(p.kg*liquid_h(350)-p.j)));
                        if(t->climate_) {
                            const double span=inactive*dt*(net ? q/net:1.);
                            auto rad=split(layer,o,sun*span,span,emission*(net?q/net:1.));
                            t->climate_->record(basin.column,rad,inactive*dt,ph.kelvin);
                        }
                        p.j+=q; w.solar+=q;
                    }
                    const auto& air=a.at(basin.column);
                    double conductance=std::min({8*dt*inactive,.2*p.kg*W::ice_cp,.2*air.capacity()*(inactive/air.area)});
                    const double contact=std::clamp((w.k-phases(p).kelvin)*conductance,
                        -std::max(0.,p.j+p.kg*W::ice_cp*base),std::max(0.,p.kg*liquid_h(350)-p.j));
                    w.energy-=contact; p.j+=contact;
                    ph=phases(p);
                }
                const double deficit=saturation(ph.kelvin)-w.partial;
                if(deficit>0 && ph.fractions[1]>0) {
                    const double hv=enthalpy(vapor,ph.kelvin);
                    const double potential=1.5e-8*(1+w.wind)*area*dt*deficit;
                    const double m=std::min({potential,.25*p.kg*ph.fractions[1],std::max(0.,p.j)/hv});
                    p.kg-=m; p.j-=m*hv;
                    w.vapor+=m; w.energy+=m*hv;
                    w.evap+=m;
                    p.evaporated+=m/dt;
                }
            };
            if(!g.catchments.empty()) for(Node id:g.catchments[column]) exchange_pool(id);
            else for(Node id=0;id<g.basins.size();++id) if(g.basins[id].column==column) exchange_pool(id);
        }
    });
    for(Node i=0;i<a.size();++i) {
        const auto& w=weather_[i];
        auto& air=a.columns_[i];
        air.energy+=w.energy;
        air.kg[vapor]+=w.vapor;
        b.air_j+=w.energy;
        b.evap+=w.evap; b.solar_j+=w.solar;
        data_.soil.evap+=w.soil_evap; data_.soil.drained+=w.drained; data_.soil.leached+=w.leached;
    }
}
void Hydrology::step(double dt,Atmosphere& air,Thermodynamics* t,double time) {
    if(!graph_) return;
    if(!(dt>0 && dt<=water_period) || air.size()!=data_.clouds.size()) throw std::invalid_argument("hydrology interval");
    const auto start=std::chrono::steady_clock::now();
    scratch_.assign(data_.pools.size(),{});
    if(t) for(auto& [key,r]:t->regions_) for(std::size_t i=0;i<r.cells.size();++i) {
        const auto* layer=r.network.get(r.cells[i][2].id);
        if(!layer) continue;
        auto id=graph().index(point(r,i));
        const auto q=layer->added_j-layer->removed_j+r.remainder_j[i];
        data_.pools[id].j+=q;
        data_.ledger.skin_j+=q;
        scratch_[id].active+=t->world_->cell_area_m2();
    }
    auto begin_exchange=std::chrono::steady_clock::now();
    exchange(dt,air,t,time);
    const auto before=std::chrono::steady_clock::now();
    ground(dt);
    soil_ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
    auto start_flow=std::chrono::steady_clock::now();
    transport(dt);
    auto finish_flow=std::chrono::steady_clock::now();
    invalidate();
    ++data_.ledger.updates;
    if(t) for(auto& [key,r]:t->regions_) project(*t->world_,r);
    ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    profile_ms[0]+=std::chrono::duration<double,std::milli>(before-begin_exchange).count();
    profile_ms[1]+=soil_ms_;
    profile_ms[2]+=std::chrono::duration<double,std::milli>(finish_flow-start_flow).count();
    profile_ms[3]+=ms_;
}
void Hydrology::tick(std::uint64_t tick,unsigned hz,Atmosphere& air,Thermodynamics& t) {
    const double dt=std::min(double(water_period),double(tick-ledger().last_tick)/hz);
    // A storm yielding over 36 mm/h is resolved twice per climate window.
    // Integrate the rates read by climate over both halves.
    bool storm=false;
    for(Node i=0;i<data_.clouds.size();++i)
        if(data_.clouds[i].kg>6.1*air.at(i).area) {storm=true; break;}
    if(storm && dt>5) {
        step(dt*.5,air,&t,double(tick)/hz-dt*.75);
        previous_.resize(data_.pools.size()+data_.clouds.size());
        for(Node i=0;i<data_.pools.size();++i) previous_[i]=at(i).evaporated;
        for(Node i=0;i<data_.clouds.size();++i) previous_[i+data_.pools.size()]=data_.clouds[i].rain;
        step(dt*.5,air,&t,double(tick)/hz-dt*.25);
        for(Node i=0;i<data_.pools.size();++i) data_.pools[i].evaporated=.5*(at(i).evaporated+previous_[i]);
        for(Node i=0;i<data_.clouds.size();++i) data_.clouds[i].rain=.5*(data_.clouds[i].rain+previous_[i+data_.pools.size()]);
        // Ledger updates count scheduler windows, soil steps count substeps.
        --data_.ledger.updates;
    } else step(dt,air,&t,double(tick)/hz-dt*.5);
    data_.ledger.last_tick=tick;
}
bool Hydrology::valid(const DrainageGraph& g,const WaterState& s) {
    if(s.pools.size()!=g.basins.size()) return false;
    for(Node i=0;i<s.pools.size();++i) {
        const auto& p=s.pools[i];
        if(!(physical(p.kg,p.j) && physical(p.soil,p.soil_j) && p.soil<=g.basins[i].pore_kg*(1+1e-12)
            && std::isfinite(p.east) && std::isfinite(p.south) && p.evaporated>=0)) return false;
    }
    for(const auto& cloud:s.clouds) if(!physical(cloud.kg,cloud.j) || !(cloud.rain>=0)) return false;
    for(const auto& [id,t]:s.tracers) {
        if(id>=s.pools.size()) return false;
        for(unsigned k=0;k<t.mol.size();++k) {
            const auto* sp=chemistry::species(Ion(k));
            if(!(t.mol[k]>=0 && t.soil[k]>=0) ||
               ((t.mol[k] || t.soil[k]) && (!sp || !(sp->phases&chemistry::aqueous)))) return false;
        }
    }
    const auto& l=s.ledger;
    return l.initial>=0 && l.input>=0 && l.evap>=0 && l.condensed>=0 && l.rain>=0 && l.infiltration>=0 && l.moved>=0;
}
}
