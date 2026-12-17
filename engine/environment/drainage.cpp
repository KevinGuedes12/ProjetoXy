#include "engine/environment/water.hpp"
#include <algorithm>
#include <numeric>

namespace xy::env {
// Solve V(z) = A sum(max(0,z-bed)) in a connected local catchment.
// Prefix elevations are sampled every 16 cells to keep the immutable index small.
double DrainageGraph::flooded(Node id,double kg,double& level,StorageSegment* hint) const {
    const auto& b=basins[id];
    if(kg<=0) { level=b.bottom; return 0; }
    const double column=kg/(rho*side*side);
    level=b.mean+kg/(rho*b.area);
    if(level>=b.top) return b.area;
    if(hint && column>hint->lower && column<=hint->upper) {
        level=(column+hint->sum)/hint->cells;
        return hint->cells*side*side;
    }
    const auto subtotal=[&](Node n) {
        const Node end=b.start+n;
        double sum=prefix[end/16];
        for(Node j=(end/16)*16;j<end;++j) sum+=beds[j];
        return sum;
    };
    const double offset=subtotal(0);
    Node lo=1,hi=b.cells;
    while(lo<hi) {
        Node n=(lo+hi)/2;
        if(beds[b.start+n]*double(n)-(subtotal(n)-offset)<column) lo=n+1;
        else hi=n;
    }
    const double sum=subtotal(lo)-offset;
    if(hint && lo<b.cells) {
        hint->lower=lo==1 ? 0 : beds[b.start+lo-1]*double(lo-1)-(subtotal(lo-1)-offset);
        hint->upper=beds[b.start+lo]*double(lo)-sum;
        hint->sum=sum;
        hint->cells=lo;
    }
    level=(column+sum)/lo;
    return lo*side*side;
}

double DrainageGraph::capacity(Node id,double stage) const {
    const auto& b=basins[id];
    if(stage<=b.bottom) return 0;
    if(stage>=b.top) return rho*b.area*(stage-b.mean);
    const auto first=beds.begin()+b.start;
    const Node n=Node(std::lower_bound(first,first+b.cells,stage)-first);
    auto sum=[&](Node end) {
        double x=prefix[end/16];
        for(Node j=end/16*16;j<end;++j) x+=beds[j];
        return x;
    };
    return rho*side*side*std::max(0.,stage*n-(sum(b.start+n)-sum(b.start)));
}

Hydrology::Hydrology(std::shared_ptr<const DrainageGraph> graph,WaterState state)
    : graph_(std::move(graph)),data_(std::move(state)) {rebuild_activity();}

Hydrology::Hydrology(const World* w,const Atmosphere& a,double gravity) {
    if(!w) return;
    auto graph=std::make_shared<DrainageGraph>();
    graph_=graph;
    auto& g=*graph;
    const auto& cfg=w->config();
    const int width=int(cfg.grid.width), height=int(cfg.grid.height);
    g.width=width;
    g.side=cfg.grid.metres_per_cell;
    g.g=gravity;
    g.rho=*find_material(Material::water)->properties.reference_density_kg_m3.value;
    const auto area=w->cell_area_m2();
    const Node count=Node(width*height);
    auto& owner=g.owner;
    owner.resize(count);
    std::vector<float> z(count);
    for(std::int64_t y=0;y<height;y+=cfg.grid.chunk_side)
        for(std::int64_t x=0;x<width;x+=cfg.grid.chunk_side) {
            const auto view=*w->chunk({x/cfg.grid.chunk_side,y/cfg.grid.chunk_side});
            for(int row=0;row<view.layout.height;++row)
                std::copy_n(view.altitudes.begin()+row*view.layout.width,view.layout.width,z.begin()+(y+row)*width+x);
        }
    const auto& raster=w->drainage_;
    // Do not collapse separate minima inside a chunk. Along a river, retain
    // shorter reaches so a downhill channel does not become a single lake.
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        const Node i=Node(y*width+x);
        const auto kind=raster.water[i];
        Node best=i;
        const auto check=[&](Node j) {
            if(kind==raster.water[j] && (z[j]<z[best] || (z[j]==z[best] && j<best))) best=j;
        };
        const auto cut=[&](int u) {return u%a.side()==0 || (kind==WaterKind::river && u%4==0);};
        if(x>0 && !cut(x)) check(i-1);
        if(x+1<width && !cut(x+1)) check(i+1);
        if(y>0 && !cut(y)) check(i-width);
        if(y+1<height && !cut(y+1)) check(i+width);
        owner[i]=best;
        if(kind==WaterKind::river) {
            const auto p=receiver({x,y},raster.directions[i],w->grid());
            ++g.river_receivers[p ? unsigned(raster.water[p->y*width+p->x]) : 4];
        }
    }
    for(Node i=0;i<count;++i) {
        Node j=i;
        while(owner[j]!=j) j=owner[j];
        for(Node k=i;k!=j;) { const Node next=owner[k]; owner[k]=j; k=next; }
    }
    constexpr Node flag=1u<<31;
    for(Node i=0;i<count;++i) if(owner[i]==i) {
        owner[i]=flag | Node(g.basins.size());
        auto& b=g.basins.emplace_back();
        b.sink=i;
        b.kind=raster.water[i];
        b.column=Node(a.index({i%width,i/width}));
    }
    for(auto& i:owner) if(!(i&flag)) i=owner[i];
    for(auto& i:owner) {i&=~flag; ++g.basins[i].cells;}
    Node pos=0;
    for(auto& b:g.basins) {
        b.start=pos;
        pos+=b.cells;
        b.area=area*b.cells;
        b.cells=0;
    }
    g.beds.resize(count);
    g.profiles.resize(g.basins.size());
    g.catchments.resize(a.size());
    data_.soil.stocks.resize(g.basins.size());
    for(Node i=0;i<count;++i) {
        auto& b=g.basins[owner[i]];
        g.beds[b.start+b.cells++]=z[i];
        b.mean+=z[i];
        b.initial_kg+=double(raster.depth(i,z[i]))*area*g.rho;
        const auto& cover=find_material(w->surface_[i])->properties;
        const auto& rock=find_material(w->geology_[i])->properties;
        const double d=cfg.strata.active_depth();
        const double h=std::min(d,cover_metres(w->cover_[i]));
        g.profiles[owner[i]].sample(w->surface_[i],w->geology_[i],d,h,area,w->slopes_[i]*.5);
        const double v=area*(h*cover.porosity.value.value_or(0)+(d-h)*rock.porosity.value.value_or(0));
        b.pore_kg+=v*g.rho;
        b.bulk_m3+=area*d;
        const double k=(h>0 ? cover : rock).intrinsic_permeability_m2.value.value_or(0);
        b.intake_kg_s+=g.rho*area*k*g.rho*gravity/.001;
    }
    data_.clouds.resize(a.size());
    data_.pools.resize(g.basins.size());
    for(Node i=0;i<g.basins.size();++i) {
        auto& b=g.basins[i];
        g.profiles[i].finalize(b.area);
        for(unsigned k=0;k<mineral_count;++k) data_.soil.stocks[i].solid[k]=g.profiles[i].reserve(k);
        if(b.kind==WaterKind::ocean) g.ocean.push_back(i);
        g.catchments[b.column].push_back(i);
        auto first=g.beds.begin()+b.start;
        std::sort(first,first+b.cells);
        b.bottom=*first;
        b.top=first[b.cells-1];
        b.mean/=b.cells;
        auto& p=data_.pools[i];
        p.kg=b.initial_kg;
        // The generator specifies channel depth, not water perched above
        // both banks. Retain the volume curve and the legacy basin IDs.
        if(b.kind==WaterKind::river) b.channel=b.initial_kg/(g.rho*b.area);
        const auto k=std::clamp(double(w->environment_at({b.sink%width,b.sink/width}).temperature_kelvin),200.,333.15);
        p.j=p.kg*thermal_state(Material::water,1,k)->stored_j;
        data_.ledger.initial+=p.kg;
        data_.ledger.initial_j+=p.j;
    }
    double sum=0;
    g.prefix.reserve(count/16+1);
    for(Node i=0;i<count;++i) {
        if(i%16==0) g.prefix.push_back(sum);
        sum+=g.beds[i];
    }
    if(count%16==0) g.prefix.push_back(sum);
    // A river's survey depth is relative to its incised bed. Fit the
    // reach to its lowest actual dry bank without changing its volume.
    std::vector<double> bank(g.basins.size(),1e30);
    auto face=[&](Node i,Node j) {
        auto k=owner[i];
        if(g.basins[k].kind==WaterKind::river && raster.water[j]==WaterKind::dry)
            bank[k]=std::min(bank[k],double(z[j]));
    };
    for(Node i=0;i<count;++i) if(raster.water[i]==WaterKind::river) {
        if(i%width) face(i,i-1);
        if((i+1)%width) face(i,i+1);
        if(i>=Node(width)) face(i,i-width);
        if(i+width<count) face(i,i+width);
    }
    g.layers.resize(g.basins.size());
    for(Node id=0;id<g.basins.size();++id) {
        auto& b=g.basins[id];
        if(b.kind==WaterKind::river) {
            double level;
            g.flooded(id,b.initial_kg,level);
            b.channel=std::max(b.channel,level-bank[id]);
        }
        if(cfg.strata.accounted_depth_m<=20 || cfg.strata.version<2) continue;
        const CellCoord site{b.sink%width,b.sink/width};
        const auto column=*w->column_at(site);
        unsigned slot=0;
        for(auto& l:column.layers) {
            const double top=std::max(20.,column.surface_m-l.top_m);
            const double end=std::min(100.,column.surface_m-l.bottom_m);
            if(end<=top) continue;
            const auto r=*w->stratum_at(site,(top+end)*.5);
            const auto porosity=*find_material(l.material)->properties.porosity.value;
            g.layers[id][slot++]={top,end,(end-top)*b.area*porosity*g.rho,
                r.permeability_m2*g.rho*g.g/.001};
            if(slot==2) break;
        }
    }
    // A link is an actual shared face. Retain the lowest saddle, never a diagonal.
    auto connect=[&](Node i,Node j,bool horizontal) {
        Node m=owner[i],n=owner[j];
        if(m==n) return;
        const double sign=m<n ? 1 : -1;
        g.links.push_back({std::min(m,n),std::max(m,n),std::max(z[i]-g.basins[m].channel,z[j]-g.basins[n].channel),horizontal?sign:0,horizontal?0:sign});
    };
    for(Node i=0;i<count;++i) {
        if(i%width) connect(i-1,i,true);
        if(i>=Node(width)) connect(i-width,i,false);
    }
    std::sort(g.links.begin(),g.links.end(),[](const Pass& l,const Pass& r) {
        return std::tie(l.a,l.b,l.sill,l.east,l.south)<std::tie(r.a,r.b,r.sill,r.east,r.south);
    });
    // Tied saddles have no preferred compass direction.
    std::size_t out=0;
    for(std::size_t i=0;i<g.links.size();) {
        auto edge=g.links[i++];
        unsigned faces=1;
        while(i<g.links.size() && g.links[i].a==edge.a && g.links[i].b==edge.b) {
            const auto& e=g.links[i++];
            if(e.sill==edge.sill) {edge.east+=e.east; edge.south+=e.south; ++faces;}
        }
        edge.east/=faces; edge.south/=faces;
        g.links[out++]=edge;
    }
    g.links.resize(out);
    g.links.shrink_to_fit();
    for(Node n=0;n<g.links.size();++n) {
        const auto& e=g.links[n];
        if(g.basins[e.a].kind==WaterKind::ocean && g.basins[e.b].kind==WaterKind::ocean)
            g.marine.push_back(n);
    }
    rebuild_activity();
}
}
