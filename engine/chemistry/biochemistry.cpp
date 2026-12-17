#include "engine/chemistry/biochemistry.hpp"
#include "engine/environment/water.hpp"
#include "engine/materials/water_thermal.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace xy::chemistry::bio {
namespace {
constexpr double R=8.31446261815324, reference=reference_k, buffer=.30, capacity=.04;
constexpr double trace=1e-12;
bool between(double x,double lo,double hi) {return x>=lo && x<=hi;}
bool usable(double k,double ph) {return between(k,273.15,323.15) && between(ph,3,11);}
auto locate(auto& stock,Code id) {
    return std::lower_bound(stock.begin(),stock.end(),id,[](auto& item,Code code){return item.id<code;});
}
Stock& entry(Inventory& stock,Code id) {
    auto it=locate(stock,id);
    if(it==stock.end() || it->id!=id) it=stock.insert(it,{id});
    return *it;
}
double buffered_ph(const Vessel& v,double proton_mol) {
    // Subtract the initial amount before normalizing. Computing the two
    // concentrations separately can push an untouched boundary pH out of range.
    return v.initial_ph-(proton_mol-buffer*v.litres)/(capacity*v.litres);
}
double activity(Code id,double c,double ph) {
    if(id==water) return 1;
    if(id==proton) return std::exp((7-ph)*std::log(10.));
    return std::max(trace,c);
}
double gibbs(const Rule& r,double k,double logq) {
    return 1000*(r.h-k*(r.h-r.g7)/reference)+R*k*logq;
}
// Trial endpoint includes buffer depletion and the sensible heat of reaction.
bool downhill(const Vessel& v,const Rule& r,double extent) {
    double k=v.initial_k+(v.thermal_j-1000*r.h*extent)/(WaterThermal::liquid_cp*v.litres);
    double ph=v.ph(),logq=0;
    for(auto [id,n]:r.terms) if(id==proton) ph=buffered_ph(v,amount(v.stock,proton)+n*extent);
    if(!usable(k,ph)) return false;
    for(auto [id,n]:r.terms)
        logq+=n*std::log(activity(id,(amount(v.stock,id)+extent*n)/v.litres,ph));
    return gibbs(r,k,logq)<=0;
}
Reading evaluate(const Vessel& v,const Rule& r,double catalyst) {
    Reading out{};
    const double k=v.temperature(),ph=v.ph();
    double logq=0,saturation=1;
    out.limit=std::numeric_limits<double>::max();
    for(auto [id,n]:r.terms) {
        const double mol=amount(v.stock,id),c=mol/v.litres;
        logq+=n*std::log(activity(id,c,ph));
        if(n>=0) continue;
        if(mol/(-n)<out.limit) {out.limit=mol/(-n);out.limiting=id;}
        if(id!=water && id!=proton) saturation=std::min(saturation,c/(.0005+c));
    }
    out.gibbs=gibbs(r,k,logq);
    out.defined=out.limit>0;
    if(!out.defined) out.reason="Falta reagente";
    else if(r.requires_coupling) out.reason="Exige uma via acoplada";
    else if(out.gibbs>=0) out.reason="ΔG desfavorável ou equilíbrio";
    else if(catalyst<=0) out.reason="Falta catalisador";
    else {
        const double offset=(ph-r.optimal_ph)/1.5;
        out.rate=r.turnover*catalyst*saturation*(-std::expm1(out.gibbs/(R*k)))
            *std::exp(r.activation*1000/R*(1/reference-1/k)-.5*offset*offset);
        if((k<273.150001 || k>323.149999 || ph<3.000001 || ph>10.999999) &&
           !downhill(v,r,std::min(1e-14*v.litres,out.limit))) {
            out.rate=0;
            out.reason="Equilíbrio ou limite térmico/pH";
        }
    }
    return out;
}
}
Stock& stock_entry(Inventory& inv,Code id) {return entry(inv,id);}
double reaction_gibbs(const Rule& r,double k,double logq) {return gibbs(r,k,logq);}
double amount(const Inventory& stock,Code id) {
    auto it=locate(stock,id);
    return it!=stock.end() && it->id==id ? it->mol : 0;
}
double Vessel::temperature() const {return initial_k+thermal_j/(WaterThermal::liquid_cp*litres);}
double Vessel::ph() const {return buffered_ph(*this,amount(stock,proton));}
const Channel* Vessel::find(Code path) const {
    auto it=std::ranges::find(network,path,&Channel::path);
    return it==network.end()?nullptr:&*it;
}
const Vessel* Lab::get(Id id) const {return id && id<=size()?&vessels_[id-1]:nullptr;}
Id Lab::create(double l,double k,double ph) {
    if(!between(l,1e-6,1e5) || !usable(k,ph) || size()>=maximum) return 0;
    vessels_.push_back({l,k,ph,0,0,{},{}});
    auto id=Id(size());
    add(id,water,55.5*l);
    add(id,proton,buffer*l);
    return id;
}
bool Lab::can_add(Id id,Code code,double mol) const {
    auto v=get(id);
    if(!v || !molecule(code) || !between(mol,1e-18,1e8) ||
       amount(v->stock,code)+mol>1e9 || (code==proton && !usable(v->temperature(),buffered_ph(*v,amount(v->stock,proton)+mol)))) return false;
    return true;
}
bool Lab::import_solute(Network& net,Id source,Id target,Code code,double mol) {
    if(code==water || code>=species_slots || !net.get(source) || !can_add(target,code,mol)) return false;
    auto id=SpeciesId(code);
    double q=mol*species(id)->model_cp_j_mol_k*(net.read(source).thermal.kelvin-reference_k);
    if(!can_heat(target,q) || !net.withdraw(source,id,mol)) return false;
    // Both destination operations were preflighted under the simulation lock.
    return add(target,code,mol) && heat(target,q);
}
bool Lab::add(Id id,Code code,double mol) {
    if(!can_add(id,code,mol)) return false;
    entry(vessels_[id-1].stock,code).mol+=mol;
    entry(added_,code).mol+=mol;
    return true;
}
bool Lab::can_heat(Id id,double q) const {
    auto v=get(id);
    return v && usable(v->initial_k+(v->thermal_j+q)/(WaterThermal::liquid_cp*v->litres),v->ph());
}
bool Lab::heat(Id id,double q) {
    if(!can_heat(id,q)) return false;
    auto& v=vessels_[id-1];
    v.external_j+=q;
    v.thermal_j+=q;
    return true;
}
void Lab::index(Id id) {
    auto it=std::lower_bound(active_.begin(),active_.end(),id);
    const bool was=it!=active_.end() && *it==id;
    const bool now=std::ranges::any_of(get(id)->network,[](auto& c){return c.enabled && c.catalyst>0;});
    if(now && !was) active_.insert(it,id);
    if(!now && was) active_.erase(it);
}
void Lab::rebuild() {
    active_.clear();
    for(Id i=1;i<=size();++i) index(i);
}
bool Lab::configure(Id id,Code path,double catalyst,bool enabled) {
    auto r=rule(path);
    if(!get(id) || !r || !balanced(*r) || !between(catalyst,0,1e5)) return false;
    auto& net=vessels_[id-1].network;
    auto it=std::ranges::lower_bound(net,path,{},&Channel::path);
    if(it==net.end() || it->path!=path) it=net.insert(it,Channel{path});
    it->enabled=enabled;
    it->catalyst=catalyst;
    it->last_rate=0;
    index(id);
    return true;
}
Reading Lab::inspect(Id id,Code path) const {
    auto v=get(id);
    auto r=rule(path);
    if(!v || !r) return {"Seleção inválida"};
    auto c=v->find(path);
    return evaluate(*v,*r,c?c->catalyst:0);
}
bool Lab::react(Vessel& v,Channel& c,double seconds) {
    const auto& r=*rule(c.path);
    const auto state=evaluate(v,r,c.catalyst);
    c.last_rate=0;
    if(!state.reason.empty()) return false;
    double x=std::min(state.limit,seconds*state.rate);
    if(!downhill(v,r,x)) {
        double lo=0,hi=x;
        for(int i=0;i<44;++i) {
            double mid=(lo+hi)*.5;
            if(downhill(v,r,mid)) lo=mid; else hi=mid;
        }
        x=lo;
    }
    if(!(x>0)) return false;
    for(auto [id,n]:r.terms) {
        auto& mol=entry(v.stock,id).mol;
        mol=std::max(0.,mol+n*x);
    }
    c.extent+=x;
    c.last_rate=x/seconds;
    v.thermal_j-=1000*r.h*x;
    return true;
}
bool Lab::step(Id id,Code path,double dt) {
    if(!get(id) || !between(dt,1e-9,1)) return false;
    auto& v=vessels_[id-1];
    for(auto& c:v.network) if(c.path==path) {
        bool done=react(v,c,dt);
        if(done) elapsed_+=dt;
        return done;
    }
    return false;
}
bool Lab::connect(Id a,Id b,Code species,double flow,double volts) {
    if(!get(a) || !get(b) || a==b || !molecule(species) || species==water || species==proton ||
        (flow!=0 && !between(flow,1e-15,1e5)) || !between(volts,-.25,.25)) return false;
    for(auto it=links_.begin();it!=links_.end();++it) {
        if(it->species!=species || !((it->a==a && it->b==b)||(it->a==b && it->b==a))) continue;
        if(flow==0) links_.erase(it);
        else {it->conductance=flow;it->volts=it->a==a?volts:-volts;}
        return true;
    }
    if(!flow || links_.size()>=maximum) return false;
    links_.push_back({a,b,species,flow,volts,0});
    return true;
}
double Lab::gradient(const Membrane& l) const {
    auto a=get(l.a),b=get(l.b);
    auto m=molecule(l.species);
    if(!a || !b || !m) return 0;
    return R*(a->temperature()+b->temperature())*.5*std::log(std::max(trace,b->concentration(l.species))/
        std::max(trace,a->concentration(l.species)))+m->charge*faraday_c_mol*l.volts;
}
void Lab::update(double dt) {
    if(!scheduled() || !between(dt,1e-9,1)) return;
    for(auto id:active_) {
        auto& v=vessels_[id-1];
        for(auto& c:v.network) if(c.enabled) react(v,c,dt);
    }
    for(auto& l:links_) {
        auto& a=vessels_[l.a-1];auto& b=vessels_[l.b-1];
        auto code=l.species;
        double na=amount(a.stock,code),nb=amount(b.stock,code);
        if(!(na+nb>0)) continue;
        const double ratio=std::exp(-molecule(code)->charge*faraday_c_mol*l.volts/(R*.5*(a.temperature()+b.temperature())));
        double target=(na+nb)*b.litres*ratio/(a.litres+b.litres*ratio);
        double f=-std::expm1(-dt*l.conductance*(1/a.litres+1/b.litres));
        double moved=std::clamp((target-nb)*f,-nb,na);
        entry(a.stock,code).mol=na-moved;
        entry(b.stock,code).mol=nb+moved;
        field_j_+=molecule(code)->charge*faraday_c_mol*l.volts*moved;
        l.transferred+=moved;
    }
    elapsed_+=dt;
}

bool Lab::deposit(Id id,SiteId basin,Code code,double n,const env::Hydrology& h) {
    auto v=get(id);
    if(!v || !molecule(code) || basin>=h.state().pools.size() || !between(n,1e-18,amount(v->stock,code)) ||
       (code!=glucose && code<100) || (code==maltose && amount(v->stock,water)<n)) return false;
    auto& stock=vessels_[id-1].stock;
    // Reserve stoichiometric water from the same experiment, never from the world.
    if(code==maltose) {
        entry(stock,water).mol-=n;
        entry(sites_[basin],water).mol+=n;
    }
    entry(stock,code).mol-=n;
    entry(sites_[basin],code).solid+=n;
    return true;
}
void Lab::carry(SiteId a,SiteId b,double fraction,bool immediate) {
    auto it=sites_.find(a);
    if(it==sites_.end() || a==b || !between(fraction,0,1)) return;
    for(auto& item:it->second) if(item.mol>0) {
        double moved=item.mol*fraction;
        if(immediate) {
            item.mol-=moved;
            entry(sites_[b],item.id).mol+=moved;
        } else {
            entry(pending_[a],item.id).mol-=moved;
            entry(pending_[b],item.id).mol+=moved;
        }
    }
}
void Lab::settle() {
    for(auto& [site,deltas]:pending_) for(auto& delta:deltas) {
        auto& item=entry(sites_[site],delta.id);
        item.mol=std::max(0.,item.mol+delta.mol);
    }
    pending_.clear();
}
void Lab::environment(const env::Hydrology& h,double dt) {
    if(!running_ || !between(dt,1e-9,env::water_period)) return;
    for(auto& [site,inv]:sites_) {
        auto w=h.read(site);
        auto soil=h.state().soil.stocks.empty()?env::SoilView{}:h.soil(site);
        double ph=soil.ph<0?7:soil.ph;
        double temp=std::clamp(w.k,250.,350.);
        double scale=std::exp(.025*(temp-reference));
        for(auto& s:inv) {
            if(s.id==water) continue;
            double total=s.mol+s.solid+s.adsorbed;
            if(w.liquid<=0) {s.solid+=s.mol;s.mol=0;continue;}
            auto m=molecule(s.id);
            double bound=std::clamp((.02+.4*soil.fractions[2])*(1+.03*std::abs(ph-7)),0.,.8);
            s.adsorbed+=(bound*total-s.adsorbed)*(-std::expm1(-.01*dt*scale));
            double free=std::max(0.,total-s.adsorbed);
            double limit=m->solubility>0?w.liquid*m->solubility*scale:free;
            s.mol=std::min({limit,free,s.mol+std::max(0.,free-s.mol)*(-std::expm1(-.15*dt*scale))});
            s.solid=std::max(0.,free-s.mol);
        }
        auto available=std::min(amount(inv,maltose),amount(inv,water));
        if(w.liquid>0 && available>0 && temp>=273.15 && temp<=323.15) {
            // Acid/base-sensitive test rate. No decomposition past the model equilibrium.
            const auto& r=*rule(maltase);
            auto x=available*(-std::expm1(-1e-6*dt*scale*(1+std::abs(ph-7))));
            double q=2*std::log(std::max(trace,(amount(inv,glucose)+2*x)/w.liquid))-
                std::log(std::max(trace,(amount(inv,maltose)-x)/w.liquid));
            if(gibbs(r,temp,q)<0) {
                for(auto [id,n]:r.terms) entry(inv,id).mol+=n*x;
                degraded_+=x;
                bath_j_-=1000*r.h*x;
            }
        }
    }
}
Analysis Lab::audit() const {
    Analysis a;
    std::array<long double,256> net{};
    double initial=0,charge=0,scale=0,energy_scale=0;
    auto count=[&](const Inventory& stock,double sign) {
        for(auto& s:stock) {
            auto m=molecule(s.id);
            double n=sign*(s.mol+s.solid+s.adsorbed);
            net[s.id]+=n;
            if(sign<0) {initial-=n*m->molar_kg;charge-=n*m->charge;}
            else {a.kg+=n*m->molar_kg;a.charge_c+=n*m->charge;}
            for(auto atom:m->atoms) if(atom.element) {
                a.errors[atom.element]+=atom.count*n;
                scale+=std::abs(atom.count*n);
            }
        }
    };
    count(added_,-1);
    for(auto& v:vessels_) {
        count(v.stock,1);
        double heat=v.thermal_j-v.external_j;
        a.heat+=heat;
        a.energy_error_j+=heat;
        energy_scale+=std::abs(v.thermal_j)+std::abs(v.external_j);
        for(auto& c:v.network) {
            auto r=rule(c.path);
            a.energy_error_j+=1000*r->h*c.extent;
            energy_scale+=std::abs(1000*r->h*c.extent);
            for(auto [id,n]:r->terms) {
                net[id]-=n*c.extent;
                if(id==atp) (n>0?a.atp_out:a.atp_in)+=std::abs(n)*c.extent;
            }
        }
    }
    for(auto& [id,inv]:sites_) count(inv,1);
    for(auto [id,n]:rule(maltase)->terms) net[id]-=n*degraded_;
    for(auto x:net) a.species_error=std::max(a.species_error,double(std::abs(x)));
    a.heat+=bath_j_;
    a.energy_error_j+=bath_j_+1000*rule(maltase)->h*degraded_;
    a.charge_error_c=(a.charge_c-charge)*faraday_c_mol;
    a.charge_c*=faraday_c_mol;
    a.mass_error=a.kg-initial;
    for(auto e:a.errors) a.max_error=std::max(a.max_error,std::abs(e));
    double tolerance=1e-9*(1+scale);
    a.valid=a.species_error<=tolerance && a.max_error<=tolerance && std::abs(a.mass_error)<=1e-9*(1+initial) &&
        std::abs(a.charge_error_c)<=tolerance*faraday_c_mol &&
        std::abs(a.energy_error_j)<=1e-8*(1+energy_scale+std::abs(bath_j_));
    return a;
}
bool Lab::valid(std::size_t basins) const {
    auto clean=[](const Inventory& inv,bool phases) {
        Code prev=0;
        for(auto& s:inv) {
            if(!molecule(s.id) || s.id<=prev || !between(s.mol,0,1e16) ||
                !between(s.solid,0,phases?1e16:0) || !between(s.adsorbed,0,phases?1e16:0)) return false;
            prev=s.id;
        }
        return true;
    };
    if(!std::isfinite(field_j_) || size()>maximum || links_.size()>maximum || !pending_.empty() || !clean(added_,false) ||
        !between(elapsed_,0,1e18) || !between(degraded_,0,1e16) || !between(bath_j_,0,1e20)) return false;
    for(auto& v:vessels_) {
        if(!between(v.litres,1e-6,1e5) || !usable(v.initial_k,v.initial_ph) ||
           !clean(v.stock,false) || !usable(v.temperature(),v.ph()) || !std::isfinite(v.external_j)) return false;
        Code prev=0;
        for(auto& c:v.network) {
            if(c.path<=prev || !rule(c.path) || !between(c.extent,0,1e22) || !between(c.catalyst,0,1e5) ||
               !between(c.last_rate,0,1e20) || (rule(c.path)->requires_coupling && c.extent!=0)) return false;
            prev=c.path;
        }
    }
    for(auto& l:links_) if(!get(l.a) || !get(l.b) || l.a==l.b || !molecule(l.species) ||
        l.species==proton || l.species==water || !between(l.volts,-.25,.25) ||
        !between(l.conductance,1e-15,1e5) || !std::isfinite(l.transferred)) return false;
    for(auto& [id,inv]:sites_) if(id>=basins || !clean(inv,true)) return false;
    return audit().valid;
}
}
