#include "engine/environment/water.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace xy::env {
namespace {
const auto& props(Material m) {return find_material(m)->properties;}
double density(Material m) {return *props(m).dry_bulk_density_kg_m3.value;}
constexpr std::array<std::array<double,4>,10> texture_table{{
    {.14,.10,.06,.70},{.30,.10,.04,.56},{.13,.19,.26,.42},{.15,.24,.20,.41},{.60,.10,.04,.26},
    {.12,.24,.61,.03},{.22,.05,.03,.70},{.88,.07,.03,.02},{.31,.52,.14,.03},{.39,.37,.21,.03}
}};
constexpr std::array<Elements,12> atoms{{
    {1,0,3,0,0,0,0,1,0,0}, // CaCO3
    {0,0,3,1,0,0,1,0,0,0}, // KNO3
    {0,0,4,0,0,1,0,0,1,0}, // MgSO4
    {0,2,4,0,1,0,1,0,0,0}, // KH2PO4
    {0,0,4,0,0,1,0,0,0,1}, // FeSO4
    {0,0,8,0,0,0,1,0,0,0}, // KAlSi3O8
    {0,0,6,0,0,0,0,1,1,0}, // CaMgSi2O6
    {0,1,13,0,3,0,0,5,0,0}, {0,0,4,0,0,1,0,1,0,0}, {0,1,2,0,0,0,0,0,0,1},
    {1,0,2,0,0,0,0,0,0,0}, {0,0,0,2,0,0,0,0,0,0}
}};
void count_elements(Elements& dest,const chemistry::Species& sp,double mol) {
    for(auto a:sp.atoms) if(a.count) for(unsigned j=0;j<nutrients.size();++j)
        if(a.element==nutrients[j]) dest[j]+=mol*a.count;
}
double sum(const auto& m) {return std::accumulate(m.begin(),m.end(),0.);}
}
void SoilProfile::sample(Material cover,Material rock,double depth,double layer,double area,double angle) {
    const auto m=layer>0 ? cover:rock;
    const auto& p=props(m);
    const double cover_mass=density(cover)*layer*area;
    rock_kg[unsigned(cover)]+=cover_mass;
    rock_kg[unsigned(rock)]+=density(rock)*(depth-layer)*area;
    for(unsigned k=0;k<4;++k) texture[k]+=area*texture_table[unsigned(m)][k];
    slope+=area*angle;
    k+=area*p.intrinsic_permeability_m2.value.value_or(0);
    compaction+=area*(1-p.porosity.value.value_or(0));
    resistance+=area*(1+p.cohesion_pa.value.value_or(0)/20000.);
    for(unsigned i=0;i<5;++i) if(cover==grains[i])
        loose[i]+=area*density(cover)*std::min(.02,layer);
    // Subdivide only the unclassified mass of an exposed rind (1 mm).
    if(m==Material::granite || m==Material::basalt || m==Material::limestone) {
        const double kg=area*density(m)*std::min(.001,layer>0?layer:depth);
        const double fractions[]{m==Material::limestone ? .0001:.001,
            m==Material::limestone ? .0005:0.,m==Material::basalt ? .005:.0004};
        for(unsigned j=0;j<3;++j) accessory[j]+=kg*fractions[j]/trace_molar_kg[j];
    }
    if(m==Material::granite || m==Material::basalt) {
        const auto kg=area*density(m)*std::min(.001,layer>0?layer:depth);
        for(auto f:chemistry::material_composition(m).known)
            if(f.species==Ion::k_feldspar || f.species==Ion::diopside)
                exposed[f.species==Ion::diopside]+=kg*f.by_mass/chemistry::species(f.species)->molar_kg;
    }
    if(m==Material::limestone) reactive+=area*density(m)*std::min(.005,layer>0?layer:depth)
        *chemistry::material_composition(m).known[0].by_mass/chemistry::species(Ion::calcite)->molar_kg;
}
void SoilProfile::finalize(double area) {
    for(auto& f:texture) f/=area;
    slope/=area; k/=area; compaction/=area; resistance/=area;
    retention=std::clamp(.13+.67*texture[2]+.42*texture[1]-.07*texture[3],.08,.83);
}
Suitability Requirements::evaluate(const SoilView& v) const {
    if(v.liquid<=0 || v.kelvin<low_k || v.kelvin>high_k || v.molality>salt_max ||
       v.saturation<min_saturation) return Suitability::incompatible;
    for(unsigned k=0;k<nutrients.size();++k)
        if(v.available[k]<min_mol_kg[k]*v.liquid) return Suitability::incompatible;
    if(v.ph<0) return Suitability::unknown;
    return v.ph<low_ph || v.ph>high_ph ? Suitability::incompatible : Suitability::compatible;
}
// Closed, dilute solution. Balance free charge against bound protons relative
// to the neutral salt inventory (CO3, H2PO4 and SO4 as reference forms).
std::optional<double> pore_ph(double k,double acid,double ions,double carbonate,double phosphate,double sulfate) {
    auto neutral=chemistry::aqueous_ph(k,0,ions);
    if(!neutral || !(carbonate>=0 && phosphate>=0 && sulfate>=0 && std::abs(acid)<=.01)) return {};
    if(!(carbonate+phosphate+sulfate)) return chemistry::aqueous_ph(k,acid,ions);
    if(k<288.15 || k>308.15) return {};
    const double kw=std::pow(10.,-2*(*neutral));
    const double c1=std::pow(10.,10.329),c2=std::pow(10.,16.681),s1=std::pow(10.,1.988);
    const double p1=std::pow(10.,12.346),p2=std::pow(10.,19.553),p3=std::pow(10.,21.721);
    const auto balance=[&](double h) {
        const double a=c1*h,b=c2*h*h,x=p1*h,y=p2*h*h,z=p3*h*h*h;
        return h-kw/h-acid+carbonate*(a+2*b)/(1+a+b)+phosphate*(z-x-2)/(1+x+y+z)
            +sulfate*s1*h/(1+s1*h);
    };
    double lo=1e-14,hi=1;
    for(unsigned step=0;step<54;++step) {
        const auto h=std::sqrt(lo*hi);
        if(balance(h)<0) lo=h; else hi=h;
    }
    double ph=-std::log10(hi);
    if(ph<2 || ph>12) return {};
    return ph;
}
void mineral_equilibrium(SoilStore& s,double litres,double k,double dt,SoilState& totals) {
    if(litres>0 && (k<273.15 || k>323.15)) return;
    for(unsigned j=0;j<7;++j) {
        if(!s.solid[j] && !s.solution[j]) continue;
        // Stoichiometric calcite ion pair. Other formal salts use a conservative
        // mobility ceiling, without extrapolating it as a measured solubility.
        // One further calcite per dissolved CO2 equivalent can form
        // bicarbonate. This bound is kinetic, not a saturation index.
        const double max_mol=j==0 ? litres*std::sqrt(std::pow(10.,-8.48))+
            std::min(.001*litres,s.solution[aqueous_co2]) : litres*(j>=5 ? 1.e-5 : .01);
        const double tau=j>=5 ? 86400.*(j==5 ? 90:30) : j ? 120.:3600.;
        const double delta=max_mol-s.solution[j];
        const double n=delta<0 ? delta : std::min(s.solid[j],delta*(-std::expm1(-dt/tau)));
        s.solid[j]-=n; s.solution[j]+=n;
        if(n>0) totals.dissolved+=n; else totals.precipitated-=n;
    }
}
bool Hydrology::add_salt(Node i,Salt type,double mol) {
    const auto j=unsigned(type);
    if(i>=data_.soil.stocks.size() || !j || j>=5 || !(mol>0 && mol<=1e9)) return false;
    wake(i);
    data_.soil.stocks[i].solid[j]+=mol;
    data_.soil.input[j]+=mol;
    return true;
}

void Hydrology::pores(Node i,double dt,Weather& w,const AirColumn& a) {
    auto& p=data_.pools[i];
    if(p.soil<=0) return;
    const auto& b=graph().basins[i];
    const auto& profile=graph().profiles[i];
    auto& store=data_.soil.stocks[i];
    const auto phase=phase_reading({Material::water,p.soil,p.soil_j});
    const double wet=p.soil/std::max(b.pore_kg,1.e-10);
    double level{};
    const auto area=std::max(0.,b.area-graph().flooded(i,p.kg,level,&curves_[i]));
    const double conduct=std::min({3*dt*area*wet,.1*p.soil*WaterThermal::ice_cp,.1*a.capacity()*area/a.area});
    const double q=std::clamp((w.k-phase.kelvin)*conduct,-std::max(0.,p.soil_j+p.soil*2100*273.15),
        std::max(0.,p.soil*WaterThermal::saturated_liquid_h-p.soil_j));
    w.energy-=q; p.soil_j+=q;
    auto r=phase_reading({Material::water,p.soil,p.soil_j});
    if(!r.fractions[1]) return;
    const double hv=enthalpy(vapor,r.kelvin);
    const double m=std::min({.1*p.soil*r.fractions[1],std::max(0.,p.soil_j/hv),
        6e-9*dt*area*std::min(1.,wet/profile.retention)*std::max(0.,saturation(r.kelvin)-w.partial)});
    if(m>0) {
        p.soil-=m; p.soil_j-=m*hv; w.energy+=m*hv; w.vapor+=m;
        p.evaporated+=m/dt; w.evap+=m; w.soil_evap+=m;
    }
    r=phase_reading({Material::water,p.soil,p.soil_j});
    const double liquid=p.soil*r.fractions[1];
    const double drain=std::min({.2*liquid,b.intake_kg_s*dt,
        std::max(0.,p.soil-profile.retention*b.pore_kg)*(-std::expm1(-dt/3600))});
    if(drain>0) {
        const double carried=drain*(WaterThermal::fusion+WaterThermal::liquid_cp*(r.kelvin-273.15));
        p.soil-=drain; p.soil_j-=carried; p.kg+=drain; p.j+=carried;
        w.drained+=drain;
        const auto move=[&](auto& src,auto& dst,bool pair) {
            for(unsigned j=0;j<src.size();++j) {
                // Retard the whole formula unit to avoid charge separation.
                const double mobility=pair && j!=1 ? 1/(1+3*profile.texture[2]) : 1;
                const double n=src[j]*(drain/liquid)*mobility;
                dst[j]+=n; src[j]-=n; w.leached+=n;
            }
        };
        move(store.solution,store.mobile,true);
        if(auto f=data_.tracers.find(i);f!=data_.tracers.end()) move(f->second.soil,f->second.mol,false);
    }
}
void Hydrology::ground(double dt) {
    if(data_.soil.stocks.empty()) return;
    soil_move_.resize(data_.soil.stocks.size());
    const auto settled=-std::expm1(-dt/300);
    for(Node i=0;i<data_.pools.size();++i) {
        const auto& p=data_.pools[i];
        if(states_[i]==Activity::sleeping && !p.kg && !p.soil && (ledger().updates+i)%36) continue;
        auto& s=data_.soil.stocks[i];
        // Only the original seven pairs have ten-second kinetics. Gas,
        // phosphate sorption and accessory minerals use the hourly pass.
        bool reactive=false;
        for(unsigned j=0;j<7;++j) reactive|=s.solid[j]>0 || s.solution[j]>0;
        if(reactive && (p.soil>0 || sum(s.solution)>0)) {
            const auto phase=phase_reading({Material::water,p.soil,p.soil_j});
            mineral_equilibrium(s,phase.fractions[1]*p.soil*1000/graph().rho,phase.kelvin,dt,data_.soil);
        }
        for(unsigned j=0;j<5;++j) if(s.suspended[j]>0) {
            const double n=s.suspended[j]*(p.kg>0 && s.suspended[j]>1.e-80 ? settled:1.);
            s.suspended[j]-=n; s.deposit[j]+=n;
            dirty_[i]=1;
        }
    }
    ++data_.soil.steps;
}
void Hydrology::erode(Node i,double dt,double out) {
    const auto& b=graph().basins[i];
    auto& s=data_.soil.stocks[i];
    const auto& a=graph().profiles[i];
    const double rainfall=data_.clouds[b.column].rain;
    const double area=weather_[b.column].column_area;
    const double rain=rainfall*dt*b.area/area;
    const double energy=(.0002*out+.002*rain)*std::sin(a.slope*.0174532925199433)/a.resistance;
    const double supply=sum(a.loose)-sum(s.removed);
    if(!(supply>0 && energy>0)) return;
    dirty_[i]=1;
    for(unsigned j=0;j<5;++j) {
        const double n=std::max(0.,a.loose[j]-s.removed[j])*std::min(1.,energy/supply);
        s.removed[j]+=n; s.suspended[j]+=n;
    }
}

SoilView Hydrology::soil(Node i) const {return combined({&i,1});}
SoilView Hydrology::regional_soil(Node column) const {return combined(graph().catchments.at(column));}
SoilView Hydrology::combined(std::span<const Node> ids) const {
    SoilView v;
    double area=0,liquid=0,acid=0,ions=0,extra=0;
    bool chemistry_supported=true;
    const auto& g=graph();
    std::array<double,10> rocks{};
    Salts reserve{},dissolved{};
    for(auto i:ids) {
        const auto& p=at(i); const auto& s=data_.soil.stocks[i]; const auto& b=g.basins[i];
        const auto& a=g.profiles[i];
        const auto phase=phase_reading({Material::water,p.soil,p.soil_j});
        const auto kg=phase.fractions[1]*p.soil;
        liquid+=kg; v.kelvin+=phase.kelvin*kg;
        v.infiltrated+=s.infiltrated; v.weathered+=s.weathered_kg; v.cycles+=s.cycles;
        v.observed+=s.observed*b.area; v.swing=std::max(v.swing,s.ph_max-s.ph_min);
        v.n2+=s.solution[aqueous_n2];
        if(i<g.layers.size()) for(auto& layer:g.layers[i]) v.capacity+=layer.capacity;
        if(auto it=data_.soil.deep.find(i);it!=data_.soil.deep.end()) for(auto& layer:it->second) {
            v.groundwater+=layer.kg;
            for(unsigned j=0;j<atoms.size();++j) for(unsigned k=0;k<10;++k)
                v.ground_atoms[k]+=layer.solution[j]*atoms[j][k];
        }
        for(unsigned j=0;j<3;++j) {
            const double held=j==0?s.adsorbed:0;
            v.unknown-=a.accessory[j]*trace_molar_kg[j];
            v.solid_kg+=(s.solid[j+7]+held+s.fragments[j]-a.accessory[j])*trace_molar_kg[j];
            for(unsigned k=0;k<10;++k) {
                v.sorbed[k]+=atoms[j+7][k]*held;
                v.sedimentary[k]+=atoms[j+7][k]*s.fragments[j];
            }
        }
        for(unsigned j:{0u,5u,6u}) v.solid_kg+=(s.solid[j]-a.reserve(j))*
            chemistry::species(j==0?Ion::calcite:j==5?Ion::k_feldspar:Ion::diopside)->molar_kg;
        v.pore+=b.pore_kg; v.volume+=b.bulk_m3; v.soil+=p.soil;
        v.retention+=a.retention*b.pore_kg;
        v.k+=b.area*a.k; v.compaction+=b.area*a.compaction;
        area+=b.area;
        for(unsigned j=0;j<4;++j) v.fractions[j]+=a.texture[j]*b.area;
        for(unsigned j=0;j<10;++j) rocks[j]+=a.rock_kg[j];
        for(unsigned j=0;j<reserve.size();++j) reserve[j]+=a.reserve(j);
        v.erosion+=sum(s.removed); v.sediment+=sum(s.suspended); v.deposit+=sum(s.deposit);
        for(unsigned j=0;j<5;++j) {
            // Bank and transported grains are disjoint elemental stores.
            // v.solid_kg and unknown below still include the deposited mass.
            const auto comp=chemistry::material_composition(grains[j]);
            rocks[unsigned(grains[j])]-=s.removed[j];
            v.solid_kg+=s.deposit[j];
            v.unknown+=s.deposit[j]*comp.unknown;
            for(auto part:comp.known) {
                const auto& sp=*chemistry::species(part.species);
                count_elements(v.grains_in_transit,sp,(s.deposit[j]+s.suspended[j])*part.by_mass/sp.molar_kg);
            }
            v.change+=(s.deposit[j]-s.removed[j])/density(grains[j]);
        }
        for(unsigned j=0;j<reserve.size();++j) {
            dissolved[j]+=s.solution[j];
            for(unsigned k=0;k<10;++k) {
                v.surface_atoms[k]+=atoms[j][k]*s.mobile[j];
                v.bound[k]+=atoms[j][k]*s.solid[j];
                v.dissolved[k]+=atoms[j][k]*s.solution[j];
            }
            if(j<mineral_count) ions+=(j==apatite?9.:2.)*s.solution[j];
        }
        if(auto f=data_.tracers.find(i);f!=data_.tracers.end()) {
            const auto& tr=f->second.soil;
            for(unsigned j=1;j<tr.size();++j) if(tr[j]>0) {
                if(j==lactate_slot) {
                    v.dissolved[0]+=3*tr[j];v.dissolved[1]+=5*tr[j];v.dissolved[2]+=3*tr[j];
                    ions+=tr[j];extra+=tr[j];chemistry_supported=false;continue;
                }
                const auto& sp=*chemistry::species(Ion(j));
                count_elements(v.dissolved,sp,tr[j]); ions+=tr[j]; extra+=tr[j];
                if(j>=17 || j<13) chemistry_supported=false;
            }
            acid+=tr[unsigned(Ion::proton)]-tr[unsigned(Ion::hydroxide)];
            v.salt+=std::min(tr[15],tr[16]);
        }
    }
    for(unsigned j=0;j<10;++j) {
        const auto comp=chemistry::material_composition(Material(j));
        v.unknown+=rocks[j]*comp.unknown;
        v.solid_kg+=rocks[j];
        for(auto part:comp.known) {
            const auto& sp=*chemistry::species(part.species);
            count_elements(v.fixed,sp,std::max(0.,part.by_mass*rocks[j]/sp.molar_kg-(part.species==Ion::calcite ? reserve[0] : part.species==Ion::k_feldspar ? reserve[5] : part.species==Ion::diopside ? reserve[6] : 0.)));
        }
    }
    count_elements(v.water_atoms,*chemistry::species(Ion::water),v.soil/molar_masses()[vapor]);
    for(auto& f:v.fractions) f/=area;
    v.texture=int(std::max_element(v.fractions.begin(),v.fractions.end())-v.fractions.begin());
    v.observed/=area;
    v.change/=area; v.compaction/=area; v.k/=area;
    v.saturation=v.soil/std::max(1.e-15,v.pore); v.moisture=v.soil/(g.rho*v.volume);
    v.retention/=std::max(1.e-15,v.pore);
    v.physical=std::clamp((1-v.fractions[3])*(1-v.compaction)*2.5,0.,1.);
    if(liquid<=0) return v;
    v.kelvin/=liquid; v.molality=ions/liquid;
    v.liquid=liquid;
    if(chemistry_supported) v.chemistry=speciate(v.kelvin,liquid,dissolved,acid,extra);
    v.ph=v.chemistry.ph;
    const auto temp=std::clamp(1-std::abs(v.kelvin-293.15)/25,0.,1.);
    const auto dilution=1/(1+v.molality*100);
    const double acidity=v.ph<0 ? .5:std::clamp(1-std::abs(v.ph-6.5)/4,0.,1.);
    const double factor=std::min(1.,v.saturation/std::max(.01,v.retention))*dilution*acidity*temp;
    double score=0;
    for(unsigned j=0;j<10;++j) {
        const double solvent=j==1 || j==2 ? (j==1?2:1)*liquid/molar_masses()[vapor] : 0;
        v.available[j]=std::max(0.,v.dissolved[j]-(j==3?2*v.n2:0.)+solvent)*factor;
        if(j>=3) score+=std::min(1.,v.available[j]/(.0001*liquid))/7;
    }
    v.fertility=v.physical*score;
    return v;
}
bool Hydrology::valid_soil(const DrainageGraph& g,const WaterState& d) {
    if(d.soil.stocks.size()!=g.profiles.size() || !(d.soil.percolated>=0 && d.soil.springs>=0 &&
        d.soil.elapsed>=0 && std::isfinite(d.soil.elapsed))) return false;
    long double water=0;
    std::array<long double,mineral_count> salts{},sediments{},scale{},moved{};
    for(auto& [i,layers]:d.soil.deep) {
        if(i>=g.layers.size()) return false;
        for(unsigned j=0;j<2;++j) {
            auto& a=layers[j];
            if(!(a.kg>=0 && a.kg<=g.layers[i][j].capacity*(1+1e-12) && a.j>=0 &&
                    a.j<=a.kg*WaterThermal::saturated_liquid_h*(1+1e-10))) return false;
            water+=a.kg;
            for(unsigned k=0;k<a.solution.size();++k) {
                if(!(a.solution[k]>=0 && std::isfinite(a.solution[k]))) return false;
                if(k<mineral_count) salts[k]+=a.solution[k];
            }
        }
    }
    for(Node i=0;i<d.soil.stocks.size();++i) {
        auto& s=d.soil.stocks[i];
        if(!(s.adsorbed>=0 && s.observed>=0 && s.observed<=d.soil.elapsed+1e-8 &&
             s.ph_max>=s.ph_min && s.ph_min>=-1 && s.ph_max<=12 && s.weathered_kg>=0 &&
             s.infiltrated>=0 && s.last_k>=0 && s.cycles>=0 &&
             std::isfinite(s.cycles+s.weathered_kg+s.infiltrated+s.last_k))) return false;
        salts[apatite]+=s.adsorbed;
        for(unsigned k=7;k<10;++k) {
            if(!(s.fragments[k-7]>=0)) return false;
            salts[k]+=s.fragments[k-7];
        }
        for(unsigned k=10;k<12;++k) if(!(s.mobile[k]>=0 && s.solution[k]>=0 && s.solid[k]==0)) return false;
        for(unsigned k=0;k<salts.size();++k) {
            if(!(s.solid[k]>=0 && s.solution[k]>=0 && s.mobile[k]>=0)) return false;
            const double initial=g.profiles[i].reserve(k);
            salts[k]+=s.solid[k]-initial; salts[k]+=s.solution[k]; salts[k]+=s.mobile[k]; scale[k]+=initial;
            if(k>=5) continue;
            if(!(s.suspended[k]>=0 && s.deposit[k]>=0 && s.removed[k]>=0 &&
                 s.removed[k]<=g.profiles[i].loose[k]*(1+1e-12))) return false;
            sediments[k]+=s.suspended[k]+s.deposit[k]-s.removed[k]; moved[k]+=s.removed[k];
        }
    }
    if(!(std::abs(water+d.soil.springs-d.soil.percolated)<1e-8*(1+d.soil.percolated))) return false;
    for(unsigned k=0;k<mineral_count;++k) salts[k]+=d.sampled.salts[k];
    salts[3]+=d.exchanged[0];
    for(unsigned k=5;k<mineral_count;++k) if(!(std::abs(salts[k])<1e-9*(1+scale[k]))) return false;
    for(unsigned k=0;k<5;++k) if(!(d.soil.input[k]>=0 && std::abs(salts[k]-d.soil.input[k])<1e-9*(1+scale[k]+d.soil.input[k])
        && std::abs(sediments[k])<1e-9*(1+moved[k]))) return false;
    return true;
}
}
