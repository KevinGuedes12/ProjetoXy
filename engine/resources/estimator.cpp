#include "estimator.hpp"
#include "engine/persistence/snapshot.hpp"
#include <cmath>
#include <algorithm>

namespace xy::resources {
Estimate ResourceEstimator::predict(const WorldConfig& c,const Machine& h,Options o,std::span<const Sample> history) {
    using namespace env;
    c.validate();
    if(o.autosaves<0 || o.resident<0 || !std::isfinite(o.resident))
        throw std::invalid_argument("Parâmetros de previsão inválidos.");
    Grid grid(c.grid);
    Estimate e;
    e.width_km=grid.extent().x/1000;
    e.length_km=grid.extent().y/1000;
    e.area=e.width_km*e.length_km;
    e.volume=e.area*c.strata.accounted_depth_m/1000;
    if(!std::isfinite(e.volume)) throw std::overflow_error("Volume inválido.");
    const auto& g=c.grid;
    const double n=e.cells=double(grid.cell_count());
    e.chunks=double(grid.chunk_count());
    auto tiles=[&](std::int64_t k){return (1+(g.width-1)/k)*(1+(g.height-1)/k);};
    auto stride=std::min(g.chunk_side,world_max_side);
    while(tiles(stride)>65536) stride*=2;
    e.columns=double(tiles(stride));
    const auto regional=(2+(g.width-1)/RegionalGeology::stride)*(2+(g.height-1)/RegionalGeology::stride);
    // Seed-dependent coefficients based on 0.14.2 runs (32-cell chunks).
    e.basins=std::min(n,std::max(e.columns,n*.0079));
    e.links=2.75*e.basins;
    const double raster=n*(sizeof(float)+2*sizeof(std::uint8_t)+2*sizeof(Material)+sizeof(std::uint16_t)+
        sizeof(FlowDir)+sizeof(WaterKind)+sizeof(CoverCentimetres));
    const double fields=regional*sizeof(RegionalGeology::Node)+tiles(16)*sizeof(EnvironmentSample);
    const double graph=n*(sizeof(Node)+sizeof(float)+sizeof(double))+e.links*(sizeof(Pass)+2*sizeof(Node))
        +e.basins*(sizeof(Basin)+2*sizeof(PorousLayer)+sizeof(SoilProfile)+sizeof(StorageSegment)+sizeof(SurfaceWater::Stage));
    const double state=e.columns*(sizeof(AirColumn)+sizeof(Weather)+sizeof(Cloud)+sizeof(Patch)+4*sizeof(Period))
        +e.basins*(sizeof(SoilStore)+sizeof(Pool)+sizeof(WaterWindow));
    const double active=std::min(4.,e.chunks)*std::min(n,double(g.chunk_side)*g.chunk_side)*2*sizeof(Reservoir)
        +32*sizeof(chemistry::Reservoir)+e.chunks*(sizeof(ChunkLayout)+sizeof(Signal));
    const double texture=4*std::min(n,1024.*1024.)+4*std::min(n,256.*g.chunk_side*g.chunk_side);
    e.gpu=texture/MiB;
    e.base=260.;
    // Allocator, physics/flow working sets, materialized overview and copies.
    // Resident working set differs from committed bytes. Empirical occupancy in the overview.
    e.dynamic=(.87*(raster+fields+graph+state+active)+texture)/MiB;
    if(h.integrated) e.dynamic+=e.gpu;
    e.raw=(raster+state+1200)/MiB;
    const double ratio=(o.compression<=1 ? .37 : o.compression>=8 ? .32 : .355);
    e.save=e.raw*ratio;
    e.seconds=.012+n*5.4e-7;
    double ram=e.base+e.dynamic;
    double peak=ram+std::max(10*n,2*state)/MiB+20.;
    double rw=0,sw=0,gw=0,tw=0,pw=0;
    double rm=0,sm=0,gm=0,tm=0,pm=0;
    for(const auto& s:history) {
        if(s.width<=0 || s.height<=0 || s.depth<=0) continue;
        double scale=n/(double(s.width)*s.height);
        const double diff=std::abs(std::log2(double(g.width)/s.width))+std::abs(std::log2(double(g.height)/s.height));
        if(diff>2.05) continue;
        double weight=(s.seed==c.seed ? 1.4 : 1.)/(1+diff+.12*std::abs(std::log2(c.strata.accounted_depth_m/s.depth)));
        if(s.steady>0 && !s.replacing) {rm+=weight*(e.base+(s.steady-e.base)*scale); rw+=weight;}
        if(s.max_ram>0 && s.action=="generation" && !s.replacing) {pm+=weight*(e.base+(s.max_ram-e.base)*scale); pw+=weight;}
        if(s.compressed>0 && s.action!="load" && s.compression==o.compression) {sm+=weight*s.compressed*scale/MiB; sw+=weight;}
        if(s.generation>0) {gm+=weight*s.generation*scale; gw+=weight;}
        if(!s.turbo && s.ticks>0 && s.base==c.initial_base && diff<=1) {tm+=weight*s.ticks; tw+=weight;}
        ++e.samples;
    }
    auto blend=[](double prior,double sum,double w) {return std::clamp((prior+sum)/(1+w),prior*.4,prior*3);};
    e.ram=std::max(e.base,blend(ram,rm,rw));
    e.dynamic=e.ram-e.base;
    e.peak=std::max(e.ram,blend(peak,pm,pw))+o.resident;
    e.save=blend(e.save,sm,sw);
    e.seconds=blend(e.seconds,gm,gw);
    if(tw>=1.5) e.tps=tm/tw;
    e.margin=e.samples>=4 ? .22 : .35;
    e.copies=e.save*(1.+o.autosaves);
    e.temporary=e.save*(1+e.margin)+1.;
    // Current resources already exclude the old world. Only add incremental pressure.
    e.pressure=(e.peak-o.resident)*(1+e.margin)/std::max(1.,h.available);
    e.disk_pressure=((e.save+e.copies)*(1+e.margin)+e.temporary)/std::max(.001,h.free_disk);
    const double use=std::max({e.pressure,e.disk_pressure,!h.integrated && h.vram>0 ? e.gpu/h.vram : 0.});
    if(h.total>0 && h.disk_known) e.risk=use<.35?0:use<.6?1:use<.85?2:3;
    // Low available physical RAM alone is not proof of failure (paging, reclaimable caches).
    if(h.disk_known && h.free_disk<=0) {e.possible=false;e.risk=3;}
    return e;
}
}
