#include "engine/environment/water.hpp"
#include <algorithm>
#include <cmath>

namespace xy::env {
// Neutral formula units are the conserved quantities. Ions are diagnostics,
// never additional inventories. Concentrations in mol/kg of liquid water.
Speciation speciate(double k,double liquid,const Salts& n,double acid,double extra,bool fast_phosphate) {
    Speciation r;
    if(!(liquid>0 && std::isfinite(liquid) && extra>=0 && std::isfinite(acid))) return r;
    double ions=extra;
    for(unsigned j=0;j<n.size();++j) {
        if(!(n[j]>=0 && std::isfinite(n[j]))) return r;
        if(j<mineral_count) ions+=n[j]*(j==apatite?9:2);
    }
    r.dic=(n[0]+n[aqueous_co2])/liquid;
    auto neutral=chemistry::aqueous_ph(k,0,ions/liquid);
    if(!neutral || r.dic>.01 || std::abs(acid)>.01*liquid) {r.quality=Quality::outside;return r;}
    const double kw=std::pow(10.,-2*(*neutral));
    const double alk=(2*n[0]+n[3]+10*n[apatite]-acid)/liquid;
    const double pt=(n[3]+3*n[apatite])/liquid,st=(n[2]+n[4]+n[8])/liquid;
    // PHREEQC dilute constants at 25 C. The water product follows temperature.
    constexpr double c1=4.4463e-7,c2=4.6881e-11,p1=.006792,p2=6.209e-8,p3=4.508e-13;
    const auto charge=[&](double h) {
        const double x=r.dic*c1/(h*h+c1*(h+c2));
        const double y=pt*p1/(h*h*h+p1*(h*h+p2*(h+p3)));
        return h-kw/h+alk-x*(h+2*c2)-y*(h*h+p2*(2*h+3*p3))+st*h/(h+.01028);
    };
    double lo=1.e-14,hi=1;
    if(!(charge(lo)<=0 && charge(hi)>=0)) {r.quality=Quality::outside;return r;}
    // In the cell solver, repeatedly solve the same phosphate/carbonate charge
    // equation. Safeguard Newton with the original bracket and fallback.
    if(fast_phosphate && !st && pt>0) {
        double h=alk>pt && alk<2*pt?p2*(2*pt-alk)/(alk-pt):std::sqrt(kw);
        for(unsigned i=0;i<10 && h>=lo && h<=hi;++i) {
            double den=h*h*h+p1*(h*h+p2*(h+p3));
            double num=p1*(h*h+p2*(2*h+3*p3));
            double dden=3*h*h+p1*(2*h+p2);
            double dnum=p1*(2*h+2*p2);
            double df=1+kw/(h*h)+pt*(num*dden-dnum*den)/(den*den);
            if(r.dic) {
                const double carbon=h*h+c1*(h+c2);
                df+=r.dic*c1*((h+2*c2)*(2*h+c1)-carbon)/(carbon*carbon);
            }
            double dh=charge(h)/df;
            if(std::abs(dh)<1.e-12*h && std::abs(charge(h))<1.e-14) {
                lo=hi=h;
                break;
            }
            h-=dh;
        }
    }
    for(int it=0;it<46 && lo!=hi;++it) {
        const double mid=std::sqrt(lo*hi);
        if(charge(mid)<0) lo=mid; else hi=mid;
    }
    const auto h=hi;
    r.residual=charge(h);
    if(!(std::abs(r.residual)<1.e-11)) return r;
    double ph=-std::log10(h);
    if(ph<2 || ph>12) {r.quality=Quality::outside;return r;}
    r.ph=ph;
    r.quality=(n[4]+n[5]+n[6]+n[9]>0 || ((r.dic+pt+st)>0 && std::abs(k-298.15)>1)) ?
        Quality::estimated : Quality::calculated;
    r.hco3=r.dic*c1*h/(h*h+c1*(h+c2)); r.co3=r.hco3*c2/h;
    r.alk=alk-pt;
    const double f=1.0023052380778996;
    r.buffer=(charge(h*f)-charge(h/f))/.002;
    return r;
}

Mixture Hydrology::dissolved_gases() const {
    Mixture result{};
    for(auto& [id,t]:data_.tracers)
        result[oxygen]+=(t.mol[unsigned(Ion::oxygen)]+t.soil[unsigned(Ion::oxygen)])*molar_masses()[oxygen];
    auto count=[&](const Salts& x) {
        result[co2]+=x[aqueous_co2]*molar_masses()[co2];
        result[nitrogen]+=x[aqueous_n2]*molar_masses()[nitrogen];
    };
    for(auto& s:data_.soil.stocks) {count(s.mobile);count(s.solution);}
    for(auto& [id,l]:data_.soil.deep) for(auto& a:l) count(a.solution);
    return result;
}

namespace {
void gas_contact(AirColumn& a,const AirReading& air,Salts& x,double kg,double& j,double dt) {
    if(kg<=0) return;
    const auto ph=phase_reading({Material::water,kg,j});
    double liquid=kg*ph.fractions[1],k=ph.kelvin;
    if(!(liquid>0 && k>=273.15 && k<=323.15)) return;
    auto spec=speciate(k,liquid,x);
    for(Gas gas:{co2,nitrogen}) {
        const bool carbon=gas==co2;
        const auto id=carbon?aqueous_co2:aqueous_n2;
        const double m=molar_masses()[gas];
        const double kh=(carbon?.034:.00060)*std::exp((carbon?2400.:1300.)*(1/k-1/298.15));
        const auto free=carbon && spec.ph>=0 ? std::max(0.,liquid*(spec.dic-spec.hco3-spec.co3)) : x[id];
        double mol=(kh*air.partial[gas]*1e-5*liquid-free)*(-std::expm1(-dt/86400));
        mol=std::clamp(mol,-std::min(x[id],.01*liquid),.01*a.kg[gas]/m);
        const double heat=mol*m*enthalpy(gas,mol>=0?air.kelvin:k);
        if(j+heat<0 || j+heat>kg*WaterThermal::saturated_liquid_h) continue;
        a.kg[gas]-=mol*m; a.energy-=heat; j+=heat; x[id]+=mol;
    }
}
void carry(Salts& src,Salts& dest,double fraction) {
    for(unsigned j=0;j<src.size();++j) {
        const double n=src[j]*fraction;
        src[j]-=n; dest[j]+=n;
    }
}
}

void Hydrology::geochemistry(double dt,Atmosphere& air) {
    if(!(dt>0 && dt<=3600) || data_.soil.stocks.empty()) return;
    auto& soil=data_.soil;
    soil.elapsed+=dt;
    auto& g=graph();
    for(Node i=0;i<soil.stocks.size();++i) {
        auto& s=soil.stocks[i]; auto& p=data_.pools[i];
        auto& b=g.basins[i]; auto& profile=g.profiles[i];
        auto& a=air.columns_[b.column];
        const auto air_state=air.read(b.column);
        gas_contact(a,air_state,s.mobile,p.kg,p.j,dt);
        const double wet=std::clamp(p.soil/std::max(1e-12,b.pore_kg),0.,1.);
        gas_contact(a,air_state,s.solution,p.soil,p.soil_j,dt*(1-wet));
        const auto phase=phase_reading({Material::water,p.soil,p.soil_j});
        const double k=p.soil>0?phase.kelvin:air_state.kelvin;
        double liquid=p.soil*phase.fractions[1];
        const bool frost=s.last_k>0 && ((s.last_k>273.15)!=(k>273.15)) && wet>0;
        const double amplitude=s.last_k>0 ? std::abs(k-s.last_k):0;
        s.last_k=k; s.cycles+=frost;
        const auto before=speciate(k,liquid,s.solution);
        const double acidity=before.ph>=0?std::clamp(std::pow(10.,.35*(7-before.ph)),.1,30.):1;
        const double surface=(1+2*(1-profile.compaction))/profile.resistance;
        const double detach=std::min(.05,surface*(amplitude*2e-6+double(frost)*.002*wet));
        constexpr double limit[]{1e-6,2e-4,1e-9};
        for(unsigned j=0;j<3;++j) {
            auto& rock=s.solid[7+j]; auto& sed=s.fragments[j]; auto& n=s.solution[7+j];
            const double debris=rock*detach;
            rock-=debris; sed+=debris; s.weathered_kg+=debris*trace_molar_kg[j];
            if(liquid && before.ph<0) continue;
            const double cap=liquid*limit[j]*(j==1?1:acidity);
            if(n>cap) {sed+=n-cap;soil.precipitated+=n-cap;n=cap;}
            if(!liquid) continue;
            const double rate=surface*std::exp(.04*(k-298.15))*std::sqrt(wet)*dt/86400;
            const double extent=std::min(cap-n,(rock+8*sed)*(-std::expm1(-rate*(j==1?.02:1e-4)*acidity)));
            const auto loose=std::min(sed,extent);
            const auto fresh=std::min(rock,extent-loose);
            sed-=loose;rock-=fresh;n+=loose+fresh;
            soil.dissolved+=loose+fresh;s.weathered_kg+=fresh*trace_molar_kg[j];
        }
        if(before.ph>=0) {
            // Finite sites, retained as electroneutral phosphate equivalents.
            const double bound=profile.texture[2]*b.area*.001;
            // Solve Langmuir plus finite inventory simultaneously. The
            // rationalized root avoids subtraction near complete retention.
            const double total=s.adsorbed+s.solution[apatite];
            const double K=1e-6*liquid;
            const double sum=total+bound+K;
            const double root=std::hypot(total-bound+K,2*std::sqrt(K*bound));
            const double equilibrium=sum>0 ? total*(2*bound/(sum+root)):0;
            const double change=(equilibrium-s.adsorbed)*(-std::expm1(-dt/21600));
            const double n=std::clamp(change,-s.adsorbed,s.solution[apatite]);
            s.adsorbed+=n;s.solution[apatite]-=n;
        }
        if(i<g.layers.size() && g.layers[i][0].capacity>0) {
            auto& layers=g.layers[i];
            // Unsaturated conductivity tends continuously to zero (no dry cutoff).
            const double relative=std::min(1.,wet/profile.retention);
            const double supply=liquid*wet;
            if((supply>0 && b.intake_kg_s>0 && layers[0].conductivity>0) || soil.deep.contains(i)) {
                auto& deep=soil.deep[i];
                for(unsigned l=0;l<2;++l) {
                    auto& dest=deep[l];auto& bed=layers[l];
                    if(!bed.capacity) continue;
                    double& src=l?deep[0].kg:p.soil;
                    double& heat=l?deep[0].j:p.soil_j;
                    auto& sol=l?deep[0].solution:s.solution;
                    const double water=l?src:liquid;
                    if(!water) continue;
                    const double cond=l?std::min(layers[0].conductivity,bed.conductivity):
                        std::min(b.intake_kg_s/(g.rho*b.area),bed.conductivity);
                    const double rate=cond*g.rho*b.area*(1-dest.kg/bed.capacity)*(l?1.:relative*relative*relative);
                    const double amount=std::min({l?std::max(0.,src-.15*layers[0].capacity):supply,
                        rate*dt,bed.capacity-dest.kg});
                    if(amount<=0) continue;
                    const double q=amount*(l?heat/src:WaterThermal::fusion+WaterThermal::liquid_cp*(k-273.15));
                    carry(sol,dest.solution,amount/water);
                    heat-=q;dest.j+=q;src-=amount;dest.kg+=amount;
                    if(!l) soil.percolated+=amount;
                }
                for(unsigned l=0;l<2;++l) {
                    auto& bed=layers[l];auto& src=deep[l];
                    if(!src.kg) continue;
                    double stage; g.flooded(i,p.kg,stage);
                    const double head=b.mean-bed.bottom+(bed.bottom-bed.top)*src.kg/bed.capacity;
                    const double gradient=(head-stage+b.channel)/bed.bottom;
                    if(gradient<=0) continue;
                    const double m=std::min(src.kg*.1,dt*gradient*bed.conductivity*g.rho*b.area);
                    carry(src.solution,s.mobile,m/src.kg);
                    const double q=src.j*(m/src.kg);
                    src.kg-=m;src.j-=q;p.kg+=m;p.j+=q;soil.springs+=m;
                    if(m>0) wake(i);
                }
            }
        }
        const auto end=phase_reading({Material::water,p.soil,p.soil_j});
        auto now=speciate(end.kelvin,p.soil*end.fractions[1],s.solution);
        if(now.ph<0 || data_.tracers.contains(i)) {s.ph_min=s.ph_max=-1;s.observed=0;}
        else {
            if(!s.observed) s.ph_min=s.ph_max=now.ph;
            s.ph_min=std::min(s.ph_min,now.ph);s.ph_max=std::max(s.ph_max,now.ph);
            s.observed+=dt;
        }
    }
    invalidate();
}
}
