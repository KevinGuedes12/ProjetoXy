#include "engine/chemistry/cells.hpp"
#include "engine/materials/water_thermal.hpp"
#include <algorithm>
#include <numbers>
#include <set>
#include <cmath>

namespace xy::chemistry::cell {
namespace {
using namespace bio;
constexpr double R=8.31446261815324,F=faraday_c_mol,NA=6.02214076e23;
constexpr double area_mol=.64e-18*NA*.5,ka=.20,lysis=.010,base=WaterThermal::melting_k;
constexpr double cp=WaterThermal::liquid_cp,rho=1000,lp=2e-13,tau=2*std::numbers::pi;
const double mw=molecule(water)->molar_kg;
bool range(double x,double lo,double hi) {return x>=lo && x<=hi;}
bool position_ok(WorldMetres p) {return range(p.x,0,1e15) && range(p.y,0,1e15);}
void change(Inventory& stock,Code id,double n) {
    if(n==0) return;
    auto& s=stock_entry(stock,id);
    s.mol=std::max(0.,s.mol+n);
}
void supply(Solution& fluid,Inventory& ledger,Code id,double n) {
    change(fluid.stock,id,n);
    change(ledger,id,n);
}
void initialize(Solution& fluid,Medium& m,double volume,double k,double salt) {
    supply(fluid,m.added,water,volume*rho/mw);
    supply(fluid,m.added,sodium,salt*volume);
    supply(fluid,m.added,chloride,salt*volume);
    fluid.heat=rho*volume*cp*(k-base);
    m.input_j+=fluid.heat;
}
double radius(double volume) {return std::cbrt(volume*1.5/tau);}
double area(double r) {return 2*tau*r*r;}
double unit(double q) {return std::max(1e-12,q);}
double nernst(double k,double ci,double co) {return R*k/F*std::log(unit(co)/unit(ci));}
State geometry(const Cell& c) {
    State s;
    if(c.state==Structure::ruptured) return s;
    s.volume=c.cytoplasm.volume();
    s.radius=radius(s.volume);
    s.area=area(s.radius);
    s.rest=c.lipid*area_mol;
    double strain=std::max(0.,s.area/s.rest-1);
    s.thickness=4.e-9/(1+strain);
    s.tension=ka*strain;
    s.pressure=WaterThermal::pressure_pa+2*s.tension/s.radius;
    s.capacitance=.01*std::max(s.area,s.rest)*(1+strain);
    s.voltage=c.separated/s.capacitance;
    s.electric=.5*s.voltage*c.separated;
    s.elastic=.5*ka*s.rest*strain*strain;
    return s;
}
double pressure(double n,double volume,double k,double rest) {
    auto r=radius(volume);
    return R*k*n/volume-2*ka*std::max(0.,area(r)/rest-1)/r;
}
void transfer(Solution& in,Solution& out,Code id,double n) {
    change(in.stock,id,n);change(out.stock,id,-n);
}
bool tick_cell(Cell&,Medium&,double,bool,std::uint64_t);
}
double Solution::volume() const {return mw*mol(bio::water)/rho;}
double Solution::concentration(Code key) const {return volume()>0?mol(key)/volume():0;}
double Solution::kelvin() const {return volume()>0?base+heat/(volume()*rho*cp):0;}
double Solution::charge() const {
    long double q=0;
    for(auto& s:stock) q+=bio::molecule(s.id)->charge*static_cast<long double>(s.mol);
    return double(q*F);
}
double Solution::mass() const {
    double mass=0;
    for(auto& s:stock) mass+=s.mol*bio::molecule(s.id)->molar_kg;
    return mass;
}
double Solution::osmolarity() const {
    double total=0;
    for(auto& s:stock) if(s.id!=bio::water && s.id!=bio::dppc && s.id!=bio::dppe) total+=s.mol;
    return volume()>0?total/volume():0;
}
double Solution::ph(double hydrolyzed) const {
    if(volume()<=0) return -1;
    // Use the existing carbonate/phosphate solver. HPO4 has one more
    // equivalent of alkalinity than H2PO4. H+ here is an analytical excess.
    env::Salts salts{};
    salts[0]=mol(Code(SpeciesId::calcite));
    salts[3]=hydrolyzed+mol(bio::pi)+mol(bio::dhp)+mol(Code(SpeciesId::phosphate));
    salts[2]=mol(bio::sulfate);
    salts[env::aqueous_co2]=mol(bio::co2);
    salts[env::apatite]=mol(bio::apatite_unit);
    double acid=mol(bio::proton)-mol(Code(SpeciesId::hydroxide))-mol(bio::pi)-2*mol(Code(SpeciesId::phosphate));
    if(!salts[3] && !salts[0] && !salts[2] && !salts[env::aqueous_co2] && !salts[env::apatite]) {
        auto neutral=aqueous_ph(kelvin(),acid/(volume()*rho),0.);
        return neutral && range(*neutral,2,12)?*neutral:-1;
    }
    return env::speciate(kelvin(),volume()*rho,salts,acid,0,true).ph;
}
Id Lab::bath(WorldMetres p,double pl,double k,double salt) {
    if(media_.size()>=maximum || !position_ok(p) || !range(pl,.01,1e12) || !range(k,base,350) || !range(salt,0,500)) return 0;
    auto& m=media_.emplace_back();
    m.position=p;
    initialize(m.fluid,m,pl*1e-15,k,salt);
    return Id(media_.size());
}
Id Lab::sample(WorldMetres p,const Grid& grid,env::Hydrology& h,bool pores,double kg) {
    auto at=grid.cell_at(p);
    if(!at || media_.size()>=maximum) return 0;
    auto basin=h.graph().index(*at);
    env::Aliquot aliquot;
    env::Tracers small;
    if(!h.sample(basin,pores,kg,aliquot,small)) return 0;
    auto& m=media_.emplace_back();
    m.position=p;m.basin=basin;m.sample=aliquot;
    m.source=pores?Source::pore:Source::surface;
    auto& inv=m.fluid.stock;
    change(inv,bio::water,aliquot.kg/mw);
    m.input_j=m.fluid.heat=aliquot.j-aliquot.kg*WaterThermal::fusion;
    // Preserve the formula units of the parent hydrology inventory.
    static constexpr Code pairs[][2]={{12,0},{bio::potassium,18},{bio::magnesium,bio::sulfate},
        {bio::potassium,bio::dhp},{bio::ferrous,bio::sulfate},{22,0},{23,0},{bio::apatite_unit,0},
        {bio::calcium,bio::sulfate},{bio::goethite_unit,0},{bio::co2,0},{4,0}};
    for(unsigned j=0;j<aliquot.salts.size();++j) for(auto key:pairs[j]) if(key) change(inv,key,aliquot.salts[j]);
    for(Code id=1;id<small.mol.size();++id) change(inv,id==env::lactate_slot?bio::lactate:id,small.mol[id]);
    m.native=inv;
    return Id(media_.size());
}
Id Lab::create(Id id,double um,double salt,double k) {
    if(!medium(id) || size()>=maximum || !range(um,.2,100) || !range(salt,0,500) || !range(k,base,350)) return 0;
    auto& m=media_[id-1];
    auto& c=cells_.emplace_back();
    c.medium=id;c.id=Id(size());c.born=steps_;c.position=m.position;
    double r=um*1e-6;
    c.initial_volume=area(r)*r/3;
    initialize(c.cytoplasm,m,c.initial_volume,k,salt);
    c.lipid=1.02*area(r)/area_mol;
    change(m.added,bio::dppc,c.lipid);
    m.ids.push_back(c.id);wake(m);
    return c.id;
}
bool Lab::dose(Id id,bool outside,Code key,double n) {
    auto mol=bio::molecule(key);
    if(!get(id) || !mol || key==bio::water || !range(n,1e-31,1) || (!outside && get(id)->state==Structure::ruptured)) return false;
    auto& c=cells_[id-1];
    auto& m=media_[c.medium-1];
    auto& f=outside?m.fluid:c.cytoplasm;
    if(n/f.volume()>1000 || m.connected) return false;
    // A retained cofactor pool may be supplied to an experimental cell
    // before linking. None of these stocks can cross back into the basin.
    bool internal=!outside && (key==bio::adp || key==bio::amp || key==bio::nad || key==bio::pi || key==bio::dhp);
    if(m.source!=Source::synthetic && !internal) m.isolated=true;
    supply(f,m.added,key,n);
    if(mol->charge) supply(f,m.added,mol->charge>0?chloride:sodium,n*std::abs(mol->charge));
    wake(m);return true;
}
bool Lab::configure(Id id,unsigned mask,double abundance) {
    if(!get(id) || mask>31 || !range(abundance,0,100) || get(id)->state==Structure::ruptured) return false;
    auto& c=cells_[id-1];
    c.routes=mask;c.conductance=abundance;wake(media_[c.medium-1]);return true;
}
bool Lab::temperature(Id id,double k) {
    if(!medium(id) || !range(k,base,350)) return false;
    auto& m=media_[id-1];
    double heat=m.fluid.volume()*rho*cp*(k-base);
    m.external_j+=heat-m.fluid.heat;
    m.fluid.heat=heat;
    wake(m);return true;
}
bool Lab::incorporate(Id id,double n) {
    if(!get(id) || get(id)->state==Structure::ruptured || !range(n,1e-31,get(id)->cytoplasm.mol(bio::dppc))) return false;
    auto& c=cells_[id-1];
    double old=geometry(c).stored();
    change(c.cytoplasm.stock,bio::dppc,-n);
    c.lipid+=n;c.incorporated+=n;
    c.cytoplasm.heat+=old-geometry(c).stored();
    wake(media_[c.medium-1]);return true;
}
bool Lab::move(Id id,Id dest,WorldMetres p) {
    if(!get(id) || !medium(dest) || !position_ok(p) || get(id)->state==Structure::ruptured) return false;
    auto& c=cells_[id-1];auto& src=media_[c.medium-1];auto& dst=media_[dest-1];
    if(src.source!=Source::synthetic || dst.source!=Source::synthetic) {
        if(p!=dst.position) return false;
    }
    if(&src!=&dst && dst.source!=Source::synthetic) {
        if(dst.connected) return false;
        dst.isolated=true;
    }
    std::erase(src.ids,id);wake(src);
    dst.ids.push_back(id);wake(dst);
    c.position=p;c.medium=dest;
    return true;
}
State Lab::read(Id id) const {
    if(!get(id) || get(id)->state==Structure::ruptured) return {};
    const auto& c=*get(id);
    const auto& in=c.cytoplasm;const auto& out=medium(c.medium)->fluid;
    auto s=geometry(c);
    s.mass=in.mass()+c.lipid*bio::molecule(bio::dppc)->molar_kg;
    s.density=s.mass/s.volume;s.temperature=in.kelvin();s.ph=in.ph();
    s.nernst=nernst(s.temperature,in.concentration(sodium),out.concentration(sodium));
    s.osmotic=R*(s.temperature*in.osmolarity()-out.kelvin()*out.osmolarity());
    s.bulk_charge=in.charge()-c.separated;
    return s;
}

namespace {
using namespace bio;
double hydrolysis_g(const Solution& in,double n,double k,double ph) {
    if(ph<0 || k>323.15 || k<base || in.mol(atp)<=n) return 0;
    const double l=in.volume()*1000;
    // Endpoint acid loading is included in the coupled feasibility test.
    if(n>0) {
        ph=in.ph(n);
        if(ph<0) return 0;
    }
    double logq=std::log(unit((in.mol(adp)+n)/l)*unit((in.mol(pi)+n)/l)/unit((in.mol(atp)-n)/l))
        +(7-ph)*std::log(10.);
    return reaction_gibbs(*rule(hydrolysis),k,logq);
}
void exchange_ions(Cell& c,Solution& out,const State& s,double dt,double k,double factor,double ph) {
    auto& in=c.cytoplasm;
    double vi=in.volume(),vo=out.volume(),cap=s.capacitance,rt=R*k;
    // x is inward sodium, positive for symport and negative for export.
    auto run=[&](Route route,double proposal) {
        if(proposal==0) return;
        double ni=in.mol(sodium),no=out.mol(sodium);
        double gi=in.mol(glucose),go=out.mol(glucose);
        if(route==pump) proposal=-std::min({-proposal,ni,.999*in.mol(atp),.5*in.mol(water)});
        if(route==symport) proposal=std::min({proposal,no,go});
        double x=std::clamp(proposal,-ni,no);
        if(x==0) return;
        auto force=[&](double transfer_mol) {
            double d=rt*std::log(unit((ni+transfer_mol)/vi)/unit((no-transfer_mol)/vo))
                    +F*(c.separated+F*transfer_mol)/cap;
            if(route==symport) d+=rt*std::log(unit((gi+transfer_mol)/vi)/unit((go-transfer_mol)/vo));
            if(route==pump) {
                double g=hydrolysis_g(in,-transfer_mol,k,ph);
                if(g>=0) return 1.e12;
                return g-d;
            }
            return x>0?d:-d;
        };
        double start=force(0);
        if(start>=-1e-8) return;
        // Monotone endpoint limiter for electrochemical equilibrium. First
        // constrain the capacitive contribution to avoid a stiff RC overshoot.
        x=std::copysign(std::min(std::abs(x),-start*cap/(F*F)),x);
        double end=force(x);
        if(end>0) {
            double lo=0,hi=x;
            for(unsigned i=0;i<24;++i) {
                double mid=.5*(lo+hi);
                if(force(mid)<=0) lo=mid; else hi=mid;
            }
            x=lo;
            end=force(x);
        }
        if(x==0) return;
        c.flux.work+=(c.separated+.5*F*x)*F*x/cap;
        c.flux.dissipation+=std::max(0.,-.5*(start+end)*std::abs(x));
        c.separated+=F*x;
        transfer(in,out,sodium,x);
        if(route==pump) {
            const auto& r=*rule(hydrolysis);
            for(auto t:r.terms) change(in.stock,t.id,-x*t.coefficient);
            in.heat+=1000*r.h*x;
            c.atp_used-=x;c.flux.primary=-x;
        } else if(route==symport) {
            transfer(in,out,glucose,x);c.flux.secondary=x;
        } else c.flux.ion=x;
    };
    double supply=dt*s.area*factor*c.conductance;
    if(c.routes&channel) {
        double ci=in.concentration(sodium),co=out.concentration(sodium);
        double affinity=nernst(k,ci,co)-c.separated/cap;
        double n=supply*2e-6*std::tanh(F*affinity/rt);
        // The available population of carriers bounds even an extreme gradient.
        double relax=cap*affinity/F;
        if(relax!=0) run(channel,relax*(-std::expm1(-std::abs(n/relax))));
    }
    if(c.routes&pump) {
        double ci=in.concentration(sodium),ca=in.concentration(atp);
        run(pump,-supply*1e-7*ci/(ci+5)*ca/(ca+.1));
    }
    if(c.routes&symport) {
        double no=out.concentration(sodium),go=out.concentration(glucose);
        run(symport,supply*5e-8*no/(no+5)*go/(go+.1));
    }
}
bool tick_cell(Cell& c,Medium& m,double dt,bool slow,std::uint64_t step) {
    if(c.state==Structure::ruptured) return false;
    auto& in=c.cytoplasm;auto& out=m.fluid;c.flux={};
    const auto s=geometry(c);
    double k=in.kelvin(),ko=out.kelvin();
    double heat=(ko-k)*cp*rho*s.volume*out.volume()/(s.volume+out.volume())*(-std::expm1(-dt*2));
    if(std::abs(ko-k)<1.e-10) heat=0;
    in.heat+=heat;out.heat-=heat;
    c.flux.heat=heat;
    k=in.kelvin();ko=out.kelvin();
    double factor=std::exp(std::clamp(.025*(k-reference_k),-2.,2.));
    double ph=slow || ((c.routes&pump) && in.mol(atp)>0)?in.ph():7;
    double outside=slow?out.ph():7;
    double acid=std::max({0.,ph<0?0.:std::abs(ph-7.)-2.,outside<0?0.:std::abs(outside-7.)-2.});
    double stress=std::max(0.,k-314.)+std::max(0.,278.-k)+3*acid;
    bool aging=slow && stress>0;
    if(aging) {
        auto& r=*rule(lipase);
        double n=std::min(c.lipid*(-std::expm1(-.001*stress*dt*4)),in.mol(water)/6);
        c.lipid-=n;
        for(auto [id,nu]:r.terms) if(id!=dppc) change(in.stock,id,n*nu);
        c.degraded+=n;in.heat-=1000*r.h*n;
    }
    double vi=in.volume(),vo=out.volume();
    auto neutral=[&](Code id,double permeability,double maximum) {
        double ci=in.mol(id)/vi,co=out.mol(id)/vo;
        if(ci==co) return 0.;
        double n=(co-ci)*vi*vo/(vi+vo)*(-std::expm1(-dt*s.area*factor*permeability*(1/vi+1/vo)));
        n=std::clamp(n,-std::min(maximum,in.mol(id)),std::min(maximum,out.mol(id)));
        transfer(in,out,id,n);
        c.flux.dissipation+=std::max(0.,n*R*k*std::log(unit(co)/unit(ci)));
        return n;
    };
    if(c.routes&simple) c.flux.urea=neutral(urea,2.e-7,1.e12);
    if(c.routes&facilitated) c.flux.facilitated=neutral(glucose,1.e-6*c.conductance,
        dt*s.area*factor*2e-6*c.conductance);
    if(c.routes&(channel|pump|symport)) exchange_ions(c,out,s,dt,k,factor,aging?in.ph():ph);
    bool metabolic=!c.network.empty() && metabolize(c,out,s,dt);
    if(metabolic) k=in.kelvin();
    vi=in.volume();vo=out.volume();
    const double ni=in.osmolarity()*vi,no=out.osmolarity()*vo;
    const double rest=c.lipid*area_mol;
    auto dp=[&](double dv){return pressure(ni,vi+dv,k,rest)-R*ko*no/(vo-dv);};
    double driving=dp(0),dv=0;
    if(std::abs(driving)>1e-7) {
        dv=std::clamp(dt*lp*s.area*factor*driving,-.2*vi,std::min(.2*vi,.2*vo));
        if(dp(dv)*driving<0) {
            double lo=0,hi=dv;
            for(int i=0;i<30;++i) {
                auto mid=.5*(lo+hi);
                if(dp(mid)*driving>=0) lo=mid;else hi=mid;
            }
            dv=lo;
        }
        double carried=dv*rho*cp*((dv>0?out:in).kelvin()-base);
        in.heat+=carried;out.heat-=carried;
        transfer(in,out,water,dv*rho/mw);
        c.flux.water=dv;
        c.flux.dissipation+=std::max(0.,.5*dv*(driving+dp(dv)));
    }
    auto end=geometry(c);
    // The capacitor and stretched bilayer share one energy balance. The
    // free-energy dissipation diagnostic is never deposited a second time.
    in.heat+=s.stored()-end.stored();
    c.electric_work+=c.flux.work;c.dissipated+=c.flux.dissipation;
    if(end.tension>=.003 || c.degraded>.015*c.lipid || k>314 || k<278 || acid>0 || end.volume<.65*c.initial_volume)
        c.state=Structure::strained;
    else if(slow) c.state=Structure::intact;
    if(end.tension>=lysis) c.cause=1;
    else if(k>=333 || k<base) c.cause=2;
    else if(slow && ((ph>=0 && (ph<3 || ph>11)) || (outside>=0 && (outside<3 || outside>11)))) c.cause=3;
    else if(c.degraded>.5*(c.lipid+c.degraded)) c.cause=4;
    else if(end.volume<.02*c.initial_volume) c.cause=5;
    if(c.cause) {
        for(auto& item:in.stock) change(out.stock,item.id,item.mol);
        change(out.stock,dppc,c.lipid);
        out.heat+=in.heat+end.stored();
        in={};c.lipid=0;c.separated=0;c.state=Structure::ruptured;c.broken=step;
        return true;
    }
    auto& f=c.flux;
    return metabolic || aging || stress>0 || heat!=0 || dv!=0 || f.urea || f.facilitated || f.ion || f.primary || f.secondary;
}
}
void Lab::parallelism(unsigned n) {
    threads_=std::clamp(n,1u,4u);workers_.reset();
}
void Lab::adaptive(bool on) {
    adaptive_=on;
    for(auto& m:media_) wake(m);
}
void Lab::advance(Medium& m,double dt) {
    if(m.ids.empty() || (adaptive_ && m.asleep && steps_<m.next)) return;
    const bool slow=steps_%4==0;
    bool changed=false;
    // Rotating, deterministic first claim within one shared finite stock.
    auto start=steps_%m.ids.size();
    for(std::size_t j=0;j<m.ids.size();++j) {
        auto& c=cells_[m.ids[(j+start)%m.ids.size()]-1];
        changed|=tick_cell(c,m,dt,slow,steps_);
        if(!c.network.empty() && c.network.front().recording && c.state!=Structure::ruptured && (slow || c.network.front().history.empty())) {
            auto& n=c.network.front();
            Point p{elapsed_};
            unsigned i=0;
            for(Code key:{bio::atp,bio::adp,bio::amp,bio::nad,bio::nadh})
                p.mm[i++]=c.cytoplasm.concentration(key);
            if(n.history.size()<48) n.history.push_back(p);
            else {n.history[n.cursor]=p;n.cursor=(n.cursor+1)%48;}
        }
    }
    if(slow && !changed && adaptive_) {
        m.asleep=true;m.next=steps_+16;
    } else wake(m);
}
bool Lab::connect(Id id,bool on) {
    if(!medium(id) || medium(id)->source==Source::synthetic || medium(id)->isolated) return false;
    auto& m=media_[id-1];
    m.connected=on;wake(m);return true;
}
namespace {
constexpr Code keys[]{bio::dhp,bio::co2,bio::oxygen,bio::glucose,bio::lactate};
bool mix(Medium& m,env::Hydrology& h,bool pores,double kg,double dt) {
    const auto& w=h.state();
    auto i=m.basin;
    auto& f=m.fluid;
    double v=f.volume()*rho;
    double fraction=-std::expm1(-dt/120);
    bool changed=false;
    for(unsigned j=0;j<5;++j) {
        double pool=0;
        if(j<2) {
            if(w.soil.stocks.size()<=i) continue;
            auto& s=w.soil.stocks[i];
            pool=(pores?s.solution:s.mobile)[j?env::aqueous_co2:3];
        } else if(auto it=w.tracers.find(i);it!=w.tracers.end()) {
            auto& t=pores?it->second.soil:it->second.mol;
            pool=j==4?std::min(t[env::lactate_slot],t[sodium]):t[keys[j]];
        }
        Code counter=!j?bio::potassium:j==4?sodium:0;
        double sample=f.mol(keys[j]);
        if(counter) sample=std::min(sample,f.mol(counter));
        double x=(pool*v-sample*kg)/(kg+v)*fraction;
        // Degenerate large reservoirs may not represent a sub-ULP transfer.
        if((!j && x<0) || !x || sample+x==sample) continue;
        double n=h.exchange_sample(i,pores,j,x);
        if(!n) continue;
        for(Code key:{keys[j],counter}) if(key) {
            change(f.stock,key,n);
            change(n>0?m.received:m.returned,key,std::abs(n));
        }
        changed=true;
    }
    return changed;
}
}
void Lab::contact(env::Hydrology& water,double dt,env::Atmosphere* air) {
    if(!running_ || !range(dt,1.e-9,env::water_period)) return;
    std::set<env::Node> aerated;
    for(auto& m:media_) {
        if(m.source==Source::synthetic || m.ids.empty()) continue;
        const auto& p=water.at(m.basin);
        bool pore=m.source==Source::pore;
        double kg=pore?p.soil:p.kg;
        if(!(kg>0)) continue;
        auto phase=phase_reading({Material::water,kg,pore?p.soil_j:p.j});
        if(phase.fractions[1]<.999) continue;
        if(m.connected) {
            if(!pore && air && aerated.insert(m.basin).second) water.aerate(m.basin,*air,dt);
            if(mix(m,water,pore,kg,dt)) wake(m);
            phase=phase_reading({Material::water,kg,pore?p.soil_j:p.j});
        }
        double sample_kg=m.fluid.volume()*rho;
        double q=cp*sample_kg*kg/(sample_kg+kg)*(phase.kelvin-m.fluid.kelvin())*(-std::expm1(-dt/60));
        if(q==0) continue;
        auto moved=water.contact_sample(m.basin,pore,q);
        if(moved==0) continue;
        m.fluid.heat+=moved;
        m.external_j+=moved;
        wake(m);
    }
}
void Lab::update(double dt) {
    if(!scheduled() || !range(dt,1.e-9,1)) return;
    ++steps_;elapsed_+=dt;
    auto range_job=[&](unsigned begin,unsigned end) {
        for(unsigned i=begin;i<end;++i) advance(media_[i],dt);
    };
    if(threads_==1 || size()<512 || media_.size()<threads_) range_job(0,unsigned(media_.size()));
    else {
        if(!workers_ || !workers_.unique()) workers_=std::make_shared<Workers>(threads_);
        workers_->run(unsigned(media_.size()),range_job);
    }
}

Audit Lab::audit() const {
    Audit a;
    std::array<long double,256> net{},seen{};
    long double supplied=0,heat=0,stored=0,reaction=0,total=0;
    auto count=[&](const Inventory& inv,int sign) {
        for(auto& item:inv) {
            net[item.id]+=sign*static_cast<long double>(item.mol);
            seen[item.id]+=item.mol;
            if(sign>0) total+=item.mol*bio::molecule(item.id)->molar_kg;
        }
    };
    for(auto& m:media_) {
        count(m.received,-1);count(m.returned,1);
        for(auto& item:m.returned) total-=item.mol*bio::molecule(item.id)->molar_kg;
        count(m.native,-1);count(m.added,-1);count(m.fluid.stock,1);
        supplied+=m.input_j+m.external_j;
        heat+=m.fluid.heat;
    }
    for(auto& c:cells_) {
        count(c.cytoplasm.stock,1);
        net[bio::dppc]+=c.lipid;seen[bio::dppc]+=c.lipid;
        total+=c.lipid*bio::molecule(bio::dppc)->molar_kg;
        heat+=c.cytoplasm.heat;stored+=geometry(c).stored();
        auto reacted=[&](const bio::Rule& rule,double n) {
            if(n==0) return;

            reaction+=rule.h*1000*n;
            for(auto t:rule.terms) {
                net[t.id]-=t.coefficient*n;
                // Gross throughput matters when the final pool tends to zero.
                seen[t.id]+=std::abs(t.coefficient*n);
            }
        };
        reacted(*bio::rule(bio::hydrolysis),c.atp_used);reacted(*bio::rule(bio::lipase),c.degraded);
        if(!c.network.empty()) for(unsigned i=0;i<pathway_count;++i)
            if(auto r=pathway(i).rule) reacted(*r,c.network.front().flux[i].extent);
    }
    std::array<long double,element_count+1> atoms{};
    a.valid=true;
    long double charge=0,mass=0;
    for(auto& sp:bio::molecules()) {
        auto n=net[sp.id];
        if(std::abs(n)>1e-30L+1.e-8L*seen[sp.id]) a.valid=false;
        a.species_error=std::max(a.species_error,double(std::abs(n)));
        mass+=sp.molar_kg*n;charge+=sp.charge*n;
        for(auto atom:sp.atoms) atoms[atom.element]+=atom.count*n;
    }
    for(auto x:atoms) a.element_error=std::max(a.element_error,double(std::abs(x)));
    a.kg=double(total);a.mass_error=double(mass);a.charge_error=double(charge*F);
    a.energy_error=double(heat+stored+reaction-supplied);
    a.input_j=double(supplied);a.thermal=double(heat);a.stored=double(stored);a.reaction=double(reaction);
    a.valid=a.valid && std::abs(a.energy_error)<=1.e-22+1.e-8*(std::abs(a.input_j)+std::abs(a.reaction)+a.stored);
    return a;
}
bool Lab::valid(const Grid& grid,const env::Hydrology& h) const {
    if(!range(elapsed_,0,1e18) || media_.size()>maximum || size()>maximum || threads_<1 || threads_>4) return false;
    std::vector<bool> visited(size());
    auto clean=[](const Inventory& inventory) {
        Code prev=0;
        for(auto& item:inventory) {
            if(item.id<=prev || !bio::molecule(item.id) || !range(item.mol,0,1e15) || item.solid || item.adsorbed) return false;
            prev=item.id;
        }
        return true;
    };
    env::Aliquot sampled{};
    std::array<double,5> crossed{},gross{};
    double o2=0;
    for(Id i=1;i<=media_.size();++i) {
        auto& m=*medium(i);
        auto at=grid.cell_at(m.position);
        if(!at || m.source>Source::pore || !clean(m.native) || !clean(m.added) || !clean(m.fluid.stock) ||
           !std::isfinite(m.input_j+m.external_j) || !range(m.fluid.kelvin(),100,1e4) || m.next>steps_+16) return false;
        if(!clean(m.received) || !clean(m.returned) || (m.connected && m.isolated)) return false;
        if(m.source!=Source::synthetic) {
            o2+=bio::amount(m.native,bio::oxygen);
            for(unsigned j=0;j<5;++j) {
                double a=bio::amount(m.received,keys[j]),b=bio::amount(m.returned,keys[j]);
                crossed[j]+=a-b;gross[j]+=a+b;
            }
            if(h.graph().index(*at)!=m.basin || !range(m.sample.kg,1.e-9,1.01) ||
                m.native.empty() || std::abs(bio::amount(m.native,bio::water)*mw-m.sample.kg)>1.e-14) return false;
            sampled.kg+=m.sample.kg;sampled.j+=m.sample.j;
            for(unsigned j=0;j<sampled.salts.size();++j) sampled.salts[j]+=m.sample.salts[j];
        } else if(m.connected || !m.received.empty() || !m.returned.empty() || !m.native.empty() || m.sample!=env::Aliquot{}) return false;
        for(auto id:m.ids) {
            if(!get(id) || get(id)->medium!=i || visited[id-1]) return false;
            visited[id-1]=true;
        }
    }
    if(sampled!=h.state().sampled || o2!=h.state().sampled_o2) return false;
    for(unsigned j=0;j<5;++j) if(std::abs(crossed[j]-h.state().exchanged[j])>1.e-28+1.e-8*gross[j]) return false;
    for(Id id=1;id<=size();++id) {
        const auto& c=*get(id);
        const auto& f=c.flux;
        if(!valid_network(c,elapsed_) || !visited[id-1] || c.id!=id || !grid.cell_at(c.position) || !clean(c.cytoplasm.stock) ||
           c.born>steps_ || c.broken>steps_ || c.state>Structure::ruptured || c.cause>5 ||
           !range(c.initial_volume,1.e-21,1.e-10) || !range(c.conductance,0,100) || c.routes>31 ||
           !range(c.atp_used,0,1e12) || !range(c.incorporated,0,1e12) || !range(c.degraded,0,1e12) ||
           !std::isfinite(c.separated+c.dissipated+c.electric_work+f.water+f.urea+f.facilitated+f.ion+
                          f.primary+f.secondary+f.heat+f.work+f.dissipation)) return false;
        if(c.state==Structure::ruptured) {
            if(!c.cause || !c.broken || !c.cytoplasm.stock.empty() || c.lipid || c.separated || c.cytoplasm.heat) return false;
        } else if(c.cause || c.broken || !range(c.lipid,1.e-30,1e10) || !range(c.cytoplasm.kelvin(),100,1e4) ||
            std::abs(c.cytoplasm.charge()-c.separated)>1.e-22+c.cytoplasm.volume()*.1) return false;
    }
    return audit().valid;
}
}
