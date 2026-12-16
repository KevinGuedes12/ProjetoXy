#include "engine/environment/biomes.hpp"
#include <chrono>
#include <algorithm>
#include <cmath>

namespace xy::env {
namespace {
double unit(double x){return std::clamp(x,0.,1.);}
double cubic(double x){return x*x*(3-2*x);}
Habitat interpolate(const Habitat& a,const Habitat& b,double f) {
    return {std::lerp(a.celsius,b.celsius,f),std::lerp(a.annual_mm,b.annual_mm,f),
        std::lerp(a.humidity,b.humidity,f),std::lerp(a.water,b.water,f),std::lerp(a.swing,b.swing,f),
        std::lerp(a.soil,b.soil,f),std::lerp(a.fertility,b.fertility,f),std::lerp(a.elevation,b.elevation,f)};
}
Habitat estimate(Node i,const Atmosphere& a,const Hydrology& water,const Climate& c,const solar::Planet& planet) {
    const auto& r=c.at(i);
    const auto h=c.history(i);
    const auto soil=water.regional_soil(i);
    const double latitude=std::abs(planet.latitude_deg);
    const double monthly=std::sin(latitude*.01745329252)*planet.tilt_deg*.7;
    const double moisture=r.initial_wet;
    const double altitude=a.at(i).altitude;
    Habitat prior{r.initial_k-273.15,2100*moisture*std::sqrt(moisture),.3+.64*moisture,moisture,
        monthly,soil.physical,soil.fertility,altitude};
    if(h.seconds<=0) return prior;
    double cold=2000,warm=0;
    for(auto& bucket:c.state().months) {
        const auto& m=bucket[i]; if(m.seconds<86400) continue;
        cold=std::min(cold,m.temperature/m.seconds);
        warm=std::max(warm,m.temperature/m.seconds);
    }
    Habitat observed{h.temperature/h.seconds-273.15,std::min(6000.,h.rain*31536000/h.seconds),
        unit(h.humidity/h.seconds),unit(.7*h.supply/h.seconds+.3*soil.saturation),
        warm>=cold ? warm-cold:monthly,soil.physical,soil.fertility,altitude};
    return interpolate(prior,observed,unit(h.seconds/(360*86400.)));
}
}
double mosaic(Seed seed,int x,int y,int span) {
    const auto hash=[&](int u,int v) {
        std::uint64_t h=seed^(std::uint64_t(u)*0x9e3779b97f4a7c15ull)^(std::uint64_t(v)*0xc2b2ae3d27d4eb4full);
        h=(h^(h>>30))*0xbf58476d1ce4e5b9ull;
        h=(h^(h>>27))*0x94d049bb133111ebull;
        return double((h^(h>>31))&0xffffff)/16777215.;
    };
    const int i=x/span,j=y/span;
    double p=cubic(double(x%span)/span),q=cubic(double(y%span)/span);
    return std::lerp(std::lerp(hash(i,j),hash(i+1,j),p),std::lerp(hash(i,j+1),hash(i+1,j+1),p),q);
}
Biome Biomes::classify(const Habitat& h,bool submerged,bool shore,double slope) {
    using enum Biome;
    const double t=h.celsius;
    if(submerged) return aquatic;
    if(shore) return t>=20 && t-.5*h.swing>=15 && h.water>.7 && slope<=4 ? mangrove:coast;
    if(h.elevation>1700 && t<8) return alpine;
    if(slope>38 || (h.soil<.09 && slope>14)) return rock;
    if(t<1 || t+.5*h.swing<7) return tundra;
    if(h.water>.86 && h.humidity>.77 && slope<=3) return marsh;
    const auto effective=h.annual_mm*(.64+.20*h.humidity+.16*h.water)*(.88+.17*h.soil+.10*h.fertility);
    const double arid=std::max(220.,20*t+140.);
    if(effective<.5*arid) return t>=18 ? hot_desert:cold_desert;
    if(effective<arid) return steppe;
    if(t>=19 && t-.5*h.swing>14) return effective>1400 ? tropical:savanna;
    if(effective<750+8*h.swing) return prairie;
    if(t<8 || t-.5*h.swing<-3) return boreal;
    return temperate;
}
bool Biomes::consider(Patch& p,const Habitat& next) {
    const auto kind=classify(next);
    if(kind!=p.candidate){p.candidate=kind;p.votes=0;}
    ++p.age; ++p.votes;
    if(p.votes<28 || p.age<28) return false;
    p.current=kind;p.held=next;p.age=0;p.votes=0;
    return true;
}
Biomes::Biomes(const Atmosphere& a,const Hydrology& h,const Climate& c,const solar::Planet& p)
    :side_(a.side()),width_(a.width()),height_(a.height()) {
    data_->patches.resize(a.size());
    for(Node i=0;i<a.size();++i) {
        auto& b=data_->patches[i];
        b.held=estimate(i,a,h,c,p);
        b.current=b.candidate=classify(b.held);
    }
}
bool WaterWindow::observe(double level) {
    lowest=std::min(lowest,level);
    highest=std::max(highest,level);
    if(++samples<28) return false;
    // Only move a shoreline through elevations that remained on the
    // other side throughout the entire interval.
    const auto next=std::clamp(held,lowest,highest);
    const bool changed=!confirmed || next!=held;
    held=next; confirmed=true; samples=0; lowest=1e9; highest=-1e9;
    return changed;
}
void Biomes::update(std::uint64_t tick,const Atmosphere& a,const Hydrology& h,const Climate& c,const solar::Planet& p) {
    const auto start=std::chrono::steady_clock::now();
    if(!data_.unique()) data_=std::make_shared<BiomeState>(*data_);
    bool changed=false;
    for(Node i=0;i<a.size();++i)
        changed|=consider(data_->patches[i],estimate(i,a,h,c,p));
    if(data_->levels.empty()) {
        data_->levels.resize(h.state().pools.size());
        for(Node i=0;i<data_->levels.size();++i) {
            const auto original=h.graph().basins[i].initial_kg;
            if(original>0) h.graph().flooded(i,original,data_->levels[i].held);
        }
    }
    for(Node i=0;i<data_->levels.size();++i) {
        double level=-1e9;
        if(h.at(i).kg>0) h.graph().flooded(i,h.at(i).kg,level);
        changed|=data_->levels[i].observe(level);
    }
    if(changed) ++data_->revision;
    data_->last_tick=tick; ++data_->updates;
    ms_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
bool Biomes::valid(const Atmosphere& a,std::uint64_t tick) const {
    if(data_->last_tick>tick || data_->patches.size()!=a.size() || side_!=a.side() ||
        width_!=a.width() || height_!=a.height()) return false;
    for(const auto& l:data_->levels)
        if(!std::isfinite(l.lowest+l.highest+l.held) || l.samples>=28 || (l.samples && l.lowest>l.highest)) return false;
    if(data_->revision>data_->updates || data_->updates>tick) return false;
    for(const auto& b:data_->patches) {
        const auto& h=b.held;
        if(!std::isfinite(h.celsius+h.annual_mm+h.humidity+h.water+h.swing+h.soil+h.fertility+h.elevation)
            || b.candidate>=Biome::count || b.current!=classify(h) || b.votes>=28 ||
            b.votes>b.age || b.age>data_->updates || h.soil<0 || h.soil>1 || h.annual_mm<0 || h.annual_mm>6001 ||
            h.fertility<0 || h.fertility>1 || h.humidity<0 || h.humidity>1 || h.water<0 || h.water>1 || h.swing<0)
            return false;
    }
    return true;
}
Site Biomes::site(const World& w,CellCoord p,const SurfaceSample& s,Node basin) const {
    const auto& cfg=w.grid().config();
    auto axis=[&](int pos,int n,int length) {
        const int lo=std::clamp((pos-side_/2)/side_,0,n-1);
        const int mid=lo*side_+side_/2;
        return std::pair{lo,cubic(unit(double(pos-mid)/std::max(1,std::min(side_,length-1-mid))))};
    };
    auto [x,fx]=axis(int(p.x),width_,int(cfg.width));
    auto [y,fy]=axis(int(p.y),height_,int(cfg.height));
    const auto row=[&](int j) {
        const auto& b=data_->patches;
        return interpolate(b[j*width_+x].held,b[j*width_+std::min(x+1,width_-1)].held,fx);
    };
    Site r;
    auto& h=r.local;
    h=interpolate(row(y),row(std::min(y+1,height_-1)),fy);
    h.celsius-=.0065*(s.elevation-h.elevation);
    h.elevation=s.elevation;
    const auto seed=w.visual_seed();
    const int u=int(p.x),v=int(p.y);
    const double patch=mosaic(seed,u,v,13),fine=mosaic(seed^17,u,v,5);
    const double relief=unit(s.slope_degrees/45.);
    bool shore=false;
    if(s.water==WaterKind::dry && std::abs(s.elevation-w.config().hydrology.sea_level)<12) {
        for(auto d:std::array<CellCoord,4>{{{1,0},{-1,0},{0,1},{0,-1}}}) {
            const auto near=w.surface_at({p.x+d.x,p.y+d.y});
            if(near && near->water==WaterKind::ocean){shore=true;break;}
        }
    }
    r.proximity=std::max(unit((h.water-.54)*2.1),double(s.drainage_strength)/255.);
    h.water=unit(h.water+.1*r.proximity-.13*relief);
    r.stones=unit(relief*.92+(s.material<=Material::sandstone?.29:0)+
        (s.material==Material::gravel?.29:0)+.14*(fine-.5));
    h.soil=unit(h.soil-.22*r.stones);
    bool wet_site=s.water!=WaterKind::dry;
    double depth=s.water_depth;
    if(basin<data_->levels.size() && data_->levels[basin].confirmed) {
        depth=std::max(0.,data_->levels[basin].held-s.elevation);
        wet_site=depth>0;
    }
    r.kind=classify(h,wet_site,shore,s.slope_degrees);
    const double thermal=unit((h.celsius+6)/16)*unit((46-h.celsius)/15);
    const double wet=unit(.42*h.water+.3*h.humidity+.28*unit(h.annual_mm/1400));
    const double substrate=.63+.34*h.soil+.11*h.fertility;
    r.cover=unit((wet*1.5-.21)*thermal*substrate*(1-.83*r.stones)*(.78+.38*patch+.18*fine));
    r.canopy=unit((wet-.42)*2.7)*r.cover*unit(1.55*patch+.77*fine-.34);
    r.shade=.62*patch+.38*fine;
    // Smooth the visual ecotone independently of the nominal habitat boundary.
    r.marshiness=cubic(unit((h.water-.78)/.16))*cubic(unit((h.humidity-.69)/.16))*
        cubic(unit((7.-s.slope_degrees)/7.));
    r.canopy*=1-.88*r.marshiness;
    switch(r.kind) {
        case Biome::aquatic:r.cover=unit(1-depth/1.8)*.62;r.canopy=0;break;
        case Biome::savanna:r.canopy*=.32;break;
        case Biome::prairie:r.canopy*=.12;break;
        case Biome::steppe:r.canopy*=.025;r.cover*=.71;break;
        case Biome::marsh:break;
        case Biome::hot_desert:case Biome::cold_desert:r.cover*=.16;r.canopy=0;break;
        case Biome::tundra:case Biome::alpine:case Biome::rock:r.cover*=.38;r.canopy=0;break;
        case Biome::coast:r.cover*=.6;r.canopy*=.35;break;
        default:break;
    }
    return r;
}
}
