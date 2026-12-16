#include "engine/environment/air.hpp"
#include "engine/world/terrain/world.hpp"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <stdexcept>

namespace xy::env {
namespace {
int stride(const GridConfig& c) {
    // Retain chunk boundaries even for custom grids with very small chunks.
    int n = int(std::min<std::int64_t>(c.chunk_side,world_max_side));
    while ((1+(c.width-1)/n)*(1+(c.height-1)/n) > 65536) n*=2;
    return n;
}
double base_energy() { return vapor_h0 - cp[vapor]*WaterThermal::melting_k; }
}
const Mixture& molar_masses() {
    using S = chemistry::SpeciesId;
    static const Mixture masses{chemistry::species(S::nitrogen)->molar_kg,chemistry::species(S::oxygen)->molar_kg,
        chemistry::element(18)->model_g_mol/1000,chemistry::species(S::carbon_dioxide)->molar_kg,
        chemistry::species(S::water)->molar_kg};
    return masses;
}
double saturation(double k) {
    const double t = std::clamp(k-273.15,-45.,60.);
    return 611.2*std::exp(17.62*t/(243.12+t));
}
double dew_point(double pa) {
    if (!(pa>0)) return 0;
    const double a = std::log(pa/611.2);
    return 273.15+243.12*a/(17.62-a);
}
double enthalpy(Gas g, double k) { return cp[g]*k + (g==vapor ? base_energy() : 0); }
double AirColumn::mass() const { return std::accumulate(kg.begin(),kg.end(),0.); }
double AirColumn::capacity() const { return std::inner_product(kg.begin(),kg.end(),cp.begin(),0.); }
double AirColumn::kelvin() const { return (energy-kg[vapor]*base_energy())/capacity(); }
bool AirColumn::valid() const {
    return area>0 && equilibrium_pa>0 && std::isfinite(altitude) && std::isfinite(east) && std::isfinite(south) &&
        std::ranges::all_of(kg,[](double x){return x>=0 && x<1e30;}) && mass()>0 &&
        kelvin()>0 && kelvin()<=thermal_limit_k;
}

Atmosphere::Atmosphere(const World* w, double gravity, AirConfig cfg) {
    if (!w) return;
    const auto& c = w->grid().config();
    side_=stride(c);
    nx_=int(1+(c.width-1)/side_);
    ny_=int(1+(c.height-1)/side_);
    gravity_=gravity;
    if (!(gravity_>0 && cfg.humidity>=0 && cfg.humidity<=1 && cfg.temperature>=228.15 &&
        cfg.temperature<=333.15 && cfg.pressure>0 && cfg.dry[vapor]==0 &&
        std::ranges::all_of(cfg.dry,[](double f){return f>=0 && f<=1;})))
        throw std::invalid_argument("invalid atmosphere");
    double total = std::accumulate(cfg.dry.begin(),cfg.dry.end(),0.);
    const double x = cfg.humidity*saturation(cfg.temperature)/cfg.pressure;
    if (!(total>0 && x<1)) throw std::invalid_argument("invalid dry gas fractions");
    auto mol = cfg.dry;
    for (double& a : mol) a *= (1-x)/total;
    mol[vapor]=x;
    const auto& masses=molar_masses();
    const double mean = std::inner_product(mol.begin(),mol.end(),masses.begin(),0.);
    const double height=R*cfg.temperature/(gravity_*mean);
    columns_.resize(nx_*ny_);
    for(int y=0;y<ny_;++y) for(int i=0;i<nx_;++i) {
        const auto width=std::min<std::int64_t>(side_,c.width-i*side_);
        const auto depth=std::min<std::int64_t>(side_,c.height-y*side_);
        const auto site=*w->surface_at({i*side_+width/2,y*side_+depth/2});
        auto& a=columns_[y*nx_+i];
        a.area=width*depth*w->cell_area_m2();
        a.altitude=site.elevation+site.water_depth;
        a.equilibrium_pa=cfg.pressure*std::exp(-a.altitude/height);
        const double n=a.equilibrium_pa*a.area/(gravity_*mean);
        for (unsigned g=0;g<gas_count;++g) a.kg[g]=n*mol[g]*masses[g];
        a.energy=a.capacity()*cfg.temperature+a.kg[vapor]*base_energy();
        if(!a.valid()) throw std::invalid_argument("unrepresentable atmosphere");
    }
    ledger_.initial=totals();
}
AirReading Atmosphere::read(std::size_t i) const {
    const auto& a=at(i);
    AirReading r;
    const double m=a.mass();
    r.pa=gravity_*m/a.area;
    r.kelvin=a.kelvin();
    double n=0;
    for(unsigned g=0;g<gas_count;++g) n+=r.fractions[g]=a.kg[g]/molar_masses()[g];
    r.volume=n*R*r.kelvin/r.pa;
    r.scale_m=r.volume/a.area;
    r.density=m/r.volume;
    for(unsigned g=0;g<gas_count;++g) r.partial[g]=r.pa*(r.fractions[g]/=n);
    r.saturation_pa=saturation(r.kelvin);
    r.relative=r.partial[vapor]/r.saturation_pa;
    r.absolute=a.kg[vapor]/r.volume;
    r.specific=a.kg[vapor]/m;
    r.dew=dew_point(r.partial[vapor]);
    return r;
}
AirTotals Atmosphere::totals() const {
    AirTotals out;
    std::array<long double,gas_count> kg{};
    for (auto& a:columns_) {
        out.energy+=a.energy;
        for(unsigned g=0;g<gas_count;++g) kg[g]+=a.kg[g];
    }
    for(unsigned g=0;g<gas_count;++g) out.kg[g]=double(kg[g]);
    return out;
}
bool Atmosphere::edit(std::size_t i, AirColumn next) {
    if(!next.valid() || !(next.kelvin()>=150 && next.kelvin()<=450) ||
       !(next.mass()*gravity_/next.area>=100 && next.mass()*gravity_/next.area<=5e6)) return false;
    auto& a=columns_[i];
    for(unsigned g=0;g<gas_count;++g) ledger_.external.kg[g]+=next.kg[g]-a.kg[g];
    ledger_.external.energy+=next.energy-a.energy;
    a=next;
    return true;
}
bool Atmosphere::change(std::size_t i, Gas g, double kg) {
    if(i>=size() || g>=gas_count) return false;
    auto a=at(i);
    a.energy+=kg*enthalpy(g,a.kelvin());
    a.kg[g]+=kg;
    return edit(i,a);
}
bool Atmosphere::heat(std::size_t i, double j) {
    if(i>=size()) return false;
    auto a=at(i);
    a.energy+=j;
    return edit(i,a);
}
bool Atmosphere::pressure(std::size_t i, double pa) {
    if(i>=size()) return false;
    auto a=at(i);
    const double f=pa*a.area/(gravity_*a.mass());
    for (auto& kg:a.kg) kg*=f;
    a.energy*=f;
    return edit(i,a);
}
bool Atmosphere::transfer(std::size_t i,std::size_t j,double kg) {
    if(i>=size() || j>=size() || i==j || !(kg>0 && kg<at(i).mass())) return false;
    auto a=at(i),b=at(j);
    const double f=kg/a.mass();
    for(unsigned g=0;g<gas_count;++g) {
        const double amount=a.kg[g]*f;
        a.kg[g]-=amount;
        b.kg[g]+=amount;
    }
    const double energy=a.energy*f;
    a.energy-=energy;
    b.energy+=energy;
    if(!a.valid() || !b.valid() || a.mass()*gravity_/a.area<100 || b.mass()*gravity_/b.area>5e6) return false;
    columns_[i]=a;
    columns_[j]=b;
    ledger_.transported_kg+=kg;
    return true;
}

void Atmosphere::edge(std::size_t i,std::size_t j,bool horizontal,double dt) {
    const auto& a=columns_[i];
    const auto& b=columns_[j];
    auto& u=delta_[i];
    auto& v=delta_[j];
    const auto& x=cache_[i];
    const auto& y=cache_[j];
    // Equal mass counterflow diffuses concentration, not absolute inventory.
    const double common=std::min(x.mass,y.mass);
    const double diff=dt*common/1800;
    double grad=(x.head-y.head)/std::max(x.head,y.head);
    if(circulation_) {
        const double thermal=.15*(x.temperature-y.temperature)/std::max(x.temperature,y.temperature);
        const double drag=1+std::abs(a.altitude-b.altitude)/250.;
        grad=std::clamp((grad+thermal)/drag,-1.,1.);
    }
    const double flow=std::abs(grad)<1e-13 ? 0 : dt*common*grad/120;
    const double fa=(diff+std::max(flow,0.))/x.mass;
    const double fb=(diff+std::max(-flow,0.))/y.mass;
    double mixed=0;
    for(unsigned g=0;g<gas_count;++g) {
        const double q=a.kg[g]*fa-b.kg[g]*fb;
        u.kg[g]-=q;
        v.kg[g]+=q;
        mixed+=std::abs(q);
    }
    const double heat=dt/3600*std::min(x.capacity,y.capacity)*(x.temperature-y.temperature);
    const double h=a.energy*fa-b.energy*fb+heat;
    u.energy-=h;
    v.energy+=h;
    (horizontal?u.east:u.south)+=flow/dt;
    (horizontal?v.east:v.south)+=flow/dt;
    ledger_.transported_kg+=std::abs(flow);
    ledger_.mixed_kg+=std::max(0.,mixed-std::abs(flow))*.5;
}
void Atmosphere::mix(double dt) {
    delta_.assign(size(),{});
    cache_.resize(size());
    for (std::size_t i=0;i<size();++i) {
        const auto& a=at(i);
        cache_[i]={a.mass(),a.kelvin(),a.mass()*gravity_/(a.area*a.equilibrium_pa),a.capacity()};
    }
    for (int y=0;y<ny_;++y) for(int x=0;x<nx_;++x) {
        const int i=y*nx_+x;
        if (x+1<nx_) edge(i,i+1,true,dt);
        if (y+1<ny_) edge(i,i+nx_,false,dt);
    }
    for(std::size_t i=0;i<size();++i) {
        auto& a=columns_[i];
        auto& d=delta_[i];
        for(unsigned g=0;g<gas_count;++g) a.kg[g]+=d.kg[g];
        a.energy+=d.energy;
        a.east=d.east;
        a.south=d.south;
    }
}
void Atmosphere::update(double seconds,Thermodynamics* terrain,std::uint64_t tick,unsigned hz) {
    if(!(seconds>0 && seconds<=86400) || !hz) throw std::invalid_argument("atmospheric interval");
    const auto start=std::chrono::steady_clock::now();
    circulation_=terrain && terrain->climate_;
    // A large relative pressure anomaly or abrupt heating calls for a
    // shorter mixing step. Thermal contact still integrates the whole span.
    const bool shock=terrain && std::any_of(columns_.begin(),columns_.end(),[&](const AirColumn& c) {
        return std::abs(c.mass()*gravity_/(c.area*c.equilibrium_pa)-1)>.15 || c.kelvin()>340 || c.kelvin()<225;
    });
    const int steps=int(std::ceil(seconds/(shock ? air_period*.5 : double(air_period))));
    for(int j=0;j<steps;++j) mix(seconds/steps);
    if(terrain) {
        for(auto& [key,r]:terrain->regions_) {
            const auto dt=std::min(seconds,double(tick-r.air_tick)/hz);
            r.air_tick=tick;
            if(dt<=0) continue;
            auto& a=columns_[index(r.layout.origin)];
            const double k=a.kelvin();
            long double sum=0;
            for(std::size_t i=0;i<r.cells.size();++i) {
                const auto id=exposed(r.cells[i]);
                const auto& s=r.network.get(id)->state;
                const double capacity=s.mass_kg*minimum_specific_heat(s.material);
                const double q=(k-phase_reading(s).kelvin)*std::min(8*terrain->world_->cell_area_m2()*dt,
                    .2*std::min(capacity,a.capacity()/r.cells.size()));
                if(!r.network.apply_energy(id,q)) throw std::logic_error("surface heat exchange");
                sum+=q;
            }
            r.air_j+=sum;
            ledger_.contact_j+=sum;
            a.energy-=double(sum);
        }
    }
    ++ledger_.updates;
    ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
void Atmosphere::clear_scratch() { delta_={}; cache_={}; ms_=0; }
bool Atmosphere::valid(const World& w,double g) const {
    const auto& c=w.grid().config();
    return gravity_==g && g>0 && side_==stride(c) && nx_==1+(c.width-1)/side_ && ny_==1+(c.height-1)/side_ &&
        size()==std::size_t(nx_*ny_) && std::ranges::all_of(columns_,[](const auto& a){return a.valid();});
}
}
