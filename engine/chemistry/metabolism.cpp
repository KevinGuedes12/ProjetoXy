#include "engine/chemistry/cells.hpp"
#include <algorithm>
#include <cmath>

namespace xy::chemistry::cell {
namespace {
using namespace bio;
constexpr double R=8.31446261815324,F=faraday_c_mol,ln10=2.302585092994046;
constexpr Code ammonia_ion=Code(SpeciesId::ammonium);
constexpr int out_per_pair=8,in_per_atp=4;
using Table=std::array<double,256>;
// Remove 5 oxidases and 20 ATP syntheses from the original two-pyruvate
// aggregate, including their reference energies (Hess' law).
const auto& definitions() {
    static const Rule oxidation{Path(101),"Oxidação de piruvato","Oxidação global",-45,79.5,50,3,7.2,10,
        {{pyruvate,-1},{water,-3},{nad,-5},{co2,3},{nadh,5},{proton,4}}};
    static const Rule ak{Path(102),"Adenilato quinase","AK",0,0,38,8,7.1,0,
        {{adp,-2},{atp,1},{amp,1}}};
    static const Rule back{Path(103),"Reciclagem de AMP","AK",0,0,38,8,7.1,0,
        {{atp,-1},{amp,-1},{adp,2}}};
    static const Rule alt{Path(104),"Transaminação","Transaminase",0,0,42,4,7,0,
        {{asp,-1},{pyruvate,-1},{ala,1},{oxaloacetate,1}}};
    static const Rule aspdh{Path(105),"Aminação","Desidrogenase",-18,-24,46,3,7,2,
        {{oxaloacetate,-1},{ammonia_ion,-1},{nadh,-1},{proton,-1},{asp,1},{water,1},{nad,1}}};
    static const Rule urk{Path(106),"Salvamento de uridina","Quinase",-15,-10,42,5,7,0,
        {{uridine,-1},{atp,-1},{ump,1},{adp,1},{proton,1}}};
    static const std::array<PathInfo,pathway_count> paths{{
        {"Glicólise",rule(glycolysis),1.4},{"Fermentação",rule(fermentation),1.1},
        {"Piruvato → CO₂",&oxidation,.55},{"Cadeia · bomba H⁺",rule(oxidase),2},
        {"ATP sintase",rule(synthesis),1},{"Fuga de H⁺",nullptr,.02},
        {"2 ADP → ATP + AMP",&ak,.35},{"Reciclagem de AMP",&back,.35},
        {"Glicose → G6P",rule(phosphorylation),.08},{"Alanina",&alt,.4},
        {"Aspartato",&aspdh,.4},{"Glicilglicina",rule(peptide),.3},
        {"Uridina → UMP",&urk,.3},{"Síntese de DPPC",rule(lipid),.6},
        {"Inserção de DPPC",nullptr,2},{"Gases, lactato e Pi",nullptr,1},
        {"ATPase de carga",rule(hydrolysis),.38}
    }};
    return paths;
}
double positive(double x) {return std::max(x,1.e-12);}
void add(Solution& s,Code id,double n) {
    if(!n) return;
    auto& q=stock_entry(s.stock,id).mol;
    q=std::max(0.,q+n);
}
double saturation(double mm) {return mm/(mm+.1);}
bool usable(double k,double ph) {return ph>=3 && ph<=11 && k>=273.15 && k<=323.15;}
struct Activities {
    Table mol{},logs{};
    double v,k,ph;
    explicit Activities(const Solution& in):v(in.volume()),k(in.kelvin()),ph(in.ph()){
        for(auto& x:in.stock) mol[x.id]=x.mol;
    }
    double g(const Rule& r) {
        double q=0;
        for(auto [key,n]:r.terms) {
            if(key==water) continue;
            if(key==proton) q+=n*(7-ph)*ln10;
            else {
                if(!logs[key]) logs[key]=std::log(positive(mol[key]/(v*1000)));
                q+=n*logs[key];
            }
        }
        return reaction_gibbs(r,k,q);
    }
};
double proposal(unsigned i,Metabolism& net,Activities& a,double dt,double sites) {
    auto& f=net.flux[i];
    auto& info=definitions()[i];
    auto& r=*info.rule;
    if(!usable(a.k,a.ph)) {f.stop=Stop::conditions;return 0;}
    double limiting=1e100,sat=1,products=0;
    for(auto [key,n]:r.terms) {
        if(key==water || key==proton) {
            if(i==synthase && key==proton) continue;
        } else if(n<0) sat=std::min(sat,saturation(a.mol[key]/a.v));
        else products+=a.mol[key]/a.v;
        if(n<0 && a.mol[key]/-n<limiting) {
            limiting=a.mol[key]/-n;
            f.limiting=key;
        }
    }
    if(limiting<=0) {f.stop=Stop::missing;return 0;}
    f.gibbs=a.g(r);
    if(i!=chain && i!=synthase && f.gibbs>=0) {f.stop=Stop::equilibrium;return 0;}
    double factor=1/(1+products/4);
    if(i==sugar) {
        auto& m=a.mol;
        double ec=(m[atp]+.5*m[adp])/(m[atp]+m[adp]+m[amp]);
        factor*=(1-.85*ec)/(1+.25*m[atp]/m[adp]);
    }
    if(i!=chain && i!=synthase) factor*=-std::expm1(f.gibbs/(R*a.k));
    double offset=(a.ph-r.optimal_ph)/1.5;
    factor*=std::exp(r.activation*1000/R*(1/reference_k-1/a.k)-.5*offset*offset);
    return std::min(limiting*.96,sites*info.sites*dt*r.turnover*sat*factor);
}
void book(Cell& c,unsigned i,double n,double dt) {
    auto& net=c.network.front();
    auto& f=net.flux[i];
    f.stop=Stop::flowing;f.rate=n/dt;f.extent+=n;
    if(auto r=definitions()[i].rule) {
        for(auto [id,nu]:r->terms) if(id==atp) (nu>0?net.produced:net.used)+=n*std::abs(nu);
        net.heat-=1000*r->h*n;
    }
}
// One snapshot, proportional claims on each substrate, one commit.
bool soluble(Cell& c,double dt,double sites) {
    auto& in=c.cytoplasm;
    auto& net=c.network.front();
    Activities a(in);
    std::array<double,pathway_count> x{};
    Table claim{};
    bool active=false;
    for(unsigned i=0;i<pathway_count;++i) {
        auto r=definitions()[i].rule;
        if(!(net.mask&(1u<<i)) || !r || i==chain || i==synthase) continue;
        x[i]=proposal(i,net,a,dt,sites);
        if(!x[i]) continue;
        active=true;
        for(auto [key,nu]:r->terms) if(nu<0) claim[key]-=nu*x[i];
    }
    if(!active) return false;
    for(unsigned i=0;i<pathway_count;++i) if(x[i]) {
        double scale=1;
        for(auto [key,nu]:definitions()[i].rule->terms)
            if(nu<0) scale=std::min(scale,.96*a.mol[key]/claim[key]);
        x[i]*=scale;
    }
    // Retry overshoots at the common endpoint. No reuse of new products.
    thread_local Solution trial;
    for(int round=0;round<14;++round) {
        trial=in;
        for(unsigned i=0;i<pathway_count;++i) if(x[i]) {
            auto& r=*definitions()[i].rule;
            for(auto [key,nu]:r.terms) add(trial,key,nu*x[i]);
            trial.heat-=1000*r.h*x[i];
        }
        Activities end(trial);
        bool ok=true,any=false;
        for(unsigned i=0;i<pathway_count;++i) if(x[i]) {
            if(!usable(end.k,end.ph) || end.g(*definitions()[i].rule)>0) {
                ok=false;x[i]*=.5;
                net.flux[i].stop=Stop::equilibrium;
                if(round>=10) x[i]=0;
            } else any=true;
        }
        if(ok) {
            if(!any) return false;
            for(unsigned i=0;i<pathway_count;++i) if(x[i]) book(c,i,x[i],dt);
            std::swap(trial,in);
            return true;
        }
    }
    return false;
}
// Signed proton count inward. Positive work increases capacitor energy.
// Solve the stiff RC limit before testing the final pH and reaction quotient.
bool electric(Cell& c,Solution& out,const State& s,Pathway path,double dt,double sites) {
    auto& in=c.cytoplasm;
    auto& net=c.network.front();
    auto& f=net.flux[path];
    auto& info=definitions()[path];
    if(path==leak && !in.mol(proton) && !out.mol(proton)) {f.stop=Stop::missing;f.limiting=proton;return false;}
    if(path==chain && !in.mol(oxygen)) {f.stop=Stop::missing;f.limiting=oxygen;return false;}
    if(path==synthase && !out.mol(proton)) {f.stop=Stop::missing;f.limiting=proton;return false;}
    Activities a(in);
    double x=info.rule?proposal(path,net,a,dt,sites):dt*sites*info.sites;
    if(!x) return false;
    double po=out.ph();
    if(!usable(a.k,a.ph) || !usable(out.kelvin(),po)) {f.stop=Stop::conditions;return false;}
    double force=proton_force(c.separated/s.capacitance,a.ph,po,a.k);
    double count=path==chain?-out_per_pair:path==synthase?in_per_atp:force<0?1:-1;
    f.gibbs+=F*count*force;
    f.stop=Stop::gradient;
    if((path!=chain && count*force>=-1.e-10) || f.gibbs>=-1.e-6) return false;
    if(path==chain) x=std::min(x,a.mol[proton]/(2-count));
    else x=std::min(x,count>0?out.mol(proton)/count:a.mol[proton]);
    double bound=-f.gibbs;
    if(path!=chain) bound=std::min(bound,-F*count*force);
    x=std::min(x,.92*bound*s.capacitance/(F*F*count*count));
    thread_local Solution ti,to;
    for(int j=0;j<14 && x>0;++j,x*=.5) {
        ti=in;to=out;
        double amount=count*x;
        add(ti,proton,amount);add(to,proton,-amount);
        if(info.rule) {
            for(auto [key,n]:info.rule->terms) add(ti,key,n*x);
            ti.heat-=1000*info.rule->h*x;
        }
        Activities end(ti);
        double pe=to.ph();
        if(!usable(end.k,end.ph) || !usable(to.kelvin(),pe)) continue;
        double voltage=(c.separated+F*amount)/s.capacitance;
        double work=F*count*proton_force(voltage,end.ph,pe,end.k);
        if(path!=chain && work>=0) continue;
        double dg=work+(info.rule?end.g(*info.rule):0);
        if(dg>0) continue;
        c.flux.work+=(c.separated+.5*F*amount)*F*amount/s.capacitance;
        c.flux.dissipation-=.5*(f.gibbs+dg)*x;
        c.separated+=F*amount;net.proton_in+=amount;
        std::swap(ti,in);std::swap(to,out);
        book(c,path,x,dt);
        return true;
    }
    return false;
}
bool diffuse(Cell& c,Solution& out,const State& s,double dt) {
    auto& net=c.network.front();
    auto& in=c.cytoplasm;
    double vi=in.volume(),vo=out.volume(),v=vi*vo/(vi+vo);
    double f=-std::expm1(-dt*s.area*1.e-6*net.capacity/v);
    auto move=[&](Code id,double n){add(in,id,n);add(out,id,-n);};
    auto gas=[&](Code id) {
        double n=(out.mol(id)/vo-in.mol(id)/vi)*v*f;
        move(id,n);return n;
    };
    // Electroneutral carrier. The product of both activities must fall
    // on the donor side and cannot cross its equilibrium in one update.
    auto pair=[&](Code id,Code counter) {
        double a=out.mol(id),b=out.mol(counter),d=in.mol(id),e=in.mol(counter);
        if((!a || !b) && (!d || !e)) return 0.;
        auto force=[&](double n){return (a-n)*(b-n)/(vo*vo)-(d+n)*(e+n)/(vi*vi);};
        auto start=force(0);
        if(!start) return 0.;
        double n=std::copysign(std::min({.2*f*v*std::abs(start)/(1+(a+b)/vo+(d+e)/vi),
            start>0?std::min(a,b):std::min(d,e),dt*s.area*1.e-7*net.capacity}),start);
        while(n && force(n)*start<0) n*=.5;
        move(id,n);move(counter,n);return n;
    };
    double o=gas(oxygen),co=gas(co2),la=pair(lactate,sodium),p=pair(dhp,potassium);
    net.gas_in+=o;net.carbon_out-=co;net.lactate_out-=la;net.phosphate_in+=p;
    double moved=std::abs(o)+std::abs(co)+std::abs(la)+std::abs(p);
    if(moved) book(c,exchange,moved,dt);
    else net.flux[exchange].stop=Stop::equilibrium;
    return moved!=0;
}
}
const PathInfo& pathway(unsigned i) {return definitions().at(i);}
double proton_force(double voltage,double ph,double outside,double kelvin) {
    return voltage+R*kelvin/F*ln10*(outside-ph);
}
bool metabolize(Cell& c,Solution& out,const State& s,double dt) {
    auto& net=c.network.front();
    for(unsigned i=0;i<pathway_count;++i) {
        auto& f=net.flux[i];
        f.rate=f.gibbs=0;f.limiting=0;f.stop=net.mask&(1u<<i)?Stop::catalyst:Stop::off;
    }
    if(!net.capacity || !net.mask) return false;
    double sites=c.initial_volume*.001*net.capacity;
    bool changed=(net.mask&bit(exchange)) && diffuse(c,out,s,dt);
    changed|=soluble(c,dt,sites);
    for(auto path:{chain,synthase,leak}) if(net.mask&bit(path))
        changed|=electric(c,out,s,path,dt,sites);
    if(net.mask&bit(insert)) {
        auto& f=net.flux[insert];
        double x=std::min(c.cytoplasm.mol(dppc),sites*definitions()[insert].sites*dt);
        if(x) {
            add(c.cytoplasm,dppc,-x);c.lipid+=x;c.incorporated+=x;changed=true;
            book(c,insert,x,dt);
        } else {f.stop=Stop::missing;f.limiting=dppc;}
    }
    return changed;
}
bool Lab::program(Id id,unsigned mask,double strength,bool record) {
    if(!get(id) || get(id)->state==Structure::ruptured || mask>all_paths || !(strength>=0 && strength<=100)) return false;
    auto& c=cells_[id-1];
    if(c.network.empty()) c.network.emplace_back();
    auto& n=c.network.front();
    n.mask=mask;n.capacity=strength;n.recording=record;
    for(unsigned i=0;i<pathway_count;++i) if(!(mask&(1u<<i)) || !strength) {
        n.flux[i].rate=0;n.flux[i].stop=mask&(1u<<i)?Stop::catalyst:Stop::off;
    }
    wake(media_[c.medium-1]);return true;
}
bool Lab::equip(Id id) {
    auto c=get(id);
    if(!c || c->state==Structure::ruptured || medium(c->medium)->connected ||
        c->cytoplasm.mol(adp) || c->cytoplasm.mol(atp) || c->cytoplasm.mol(amp) ||
        c->cytoplasm.mol(nad) || c->cytoplasm.mol(nadh)) return false;
    double v=c->cytoplasm.volume();
    return dose(id,false,adp,.75*v) && dose(id,false,amp,.08*v) && dose(id,false,nad,.6*v) &&
        dose(id,false,pi,1.2*v) && dose(id,false,dhp,1.6*v);
}
Id Lab::experiment(WorldMetres p,unsigned mode,Id share,bool record) {
    if(mode>3 || size()>=maximum || (share && (!medium(share) || medium(share)->source!=Source::synthetic))) return 0;
    auto m=share?share:bath(p,6,298.15,56);
    if(!m) return 0;
    auto id=create(m,5,mode==2?48:50,298.15);
    if(!id) return 0;
    double v=get(id)->initial_volume;
    auto reagent=[&](Code key,double mm){dose(id,false,key,mm*v);};
    equip(id);
    if(mode==2) {
        reagent(glycerol,.3);reagent(palmitate,.6);reagent(pcho,.3);
        reagent(gly,.5);reagent(uridine,.3);reagent(asp,.3);reagent(ammonia_ion,.2);
    }
    if(!share && mode!=3) {
        auto volume=medium(m)->fluid.volume();
        dose(id,true,glucose,volume*.65);
        if(mode!=1) {
            dose(id,true,oxygen,volume*.25);
            dose(id,true,pi,volume*.18);dose(id,true,dhp,volume*.24);
        }
    }
    configure(id,facilitated|channel|pump,.12);
    program(id,mode==2?all_paths:energy_net,1,record);
    return id;
}
bool valid_network(const Cell& c,double elapsed) {
    if(c.network.empty()) return true;
    const auto& n=c.network.front();
    if(c.network.size()!=1 || n.mask>all_paths || !(n.capacity>=0 && n.capacity<=100) ||
       n.history.size()>48 || n.cursor>=48 || (n.history.size()<48 && n.cursor) ||
       !std::isfinite(n.proton_in+n.gas_in+n.carbon_out+n.lactate_out+n.phosphate_in+n.heat+n.produced+n.used)) return false;
    double prod=0,used=0,heat=0;
    for(unsigned i=0;i<pathway_count;++i) {
        auto& f=n.flux[i];
        if(f.stop>Stop::catalyst || (f.limiting && !molecule(f.limiting)) || !(f.rate>=0 && f.extent>=0) ||
            !std::isfinite(f.extent+f.gibbs+f.rate)) return false;
        if(auto r=pathway(i).rule) {
            heat-=1000*r->h*f.extent;
            for(auto [key,nu]:r->terms) if(key==atp) (nu>0?prod:used)+=std::abs(nu)*f.extent;
        }
    }
    for(auto& p:n.history) {
        if(!(p.time>=0 && p.time<=elapsed)) return false;
        for(auto x:p.mm) if(!(x>=0 && std::isfinite(x))) return false;
    }
    return std::abs(prod-n.produced)+std::abs(used-n.used)<=1e-29+1.e-8*(prod+used) &&
        std::abs(heat-n.heat)<=1.e-24+1e-8*(std::abs(heat)+1e5*(prod+used));
}
}
