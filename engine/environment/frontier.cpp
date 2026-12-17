#include "engine/chemistry/biochemistry.hpp"
#include "engine/environment/water.hpp"
#include <algorithm>
#include <bit>
#include <numeric>

namespace xy::env {
// A donor can only cross faces below its own head relative to the bed.
// A raised receiving lip may still veto a candidate. Build the CSR index once.
void Hydrology::frontier() {
    auto& g=graph();
    if(full_scan_) {
        front_.resize(g.links.size());
        std::iota(front_.begin(),front_.end(),0u);
    } else {
        if(offset_.empty()) {
            offset_.assign(g.basins.size()+1,0);
            for(auto& e:g.links) {++offset_[e.a+1];++offset_[e.b+1];}
            std::partial_sum(offset_.begin(),offset_.end(),offset_.begin());
            auto cursor=offset_;
            incident_.resize(g.links.size()*2);
            for(Node n=0;n<g.links.size();++n) {
                auto& e=g.links[n];
                incident_[cursor[e.a]++]=n;
                incident_[cursor[e.b]++]=n;
            }
            for(Node i=0;i<g.basins.size();++i)
                std::sort(incident_.begin()+offset_[i],incident_.begin()+offset_[i+1],
                    [&](auto a,auto b){return g.links[a].sill<g.links[b].sill;});
            open_end_=offset_;
            open_.assign((g.links.size()+63)/64,{});
        }
        // A wet basin usually remains between the same two sills. Walk only
        // the changed part of its list. No minimum discharge or time cutoff.
        for(Node i=0;i<scratch_.size();++i) {
            auto& end=open_end_[i];
            const auto& s=scratch_[i];
            if(s.liquid<=0 && end==offset_[i]) continue;
            auto admits=[&](Node n) {return s.liquid>0 && g.links[n].sill+s.shift<s.level;};
            while(end>offset_[i] && !admits(incident_[end-1])) {
                const Node n=incident_[--end];
                open_[n/64][g.links[n].a!=i]&=~(std::uint64_t(1)<<(n%64));
            }
            while(end<offset_[i+1] && admits(incident_[end])) {
                const Node n=incident_[end++];
                open_[n/64][g.links[n].a!=i]|=std::uint64_t(1)<<(n%64);
            }
        }
        // The proposal pass tests the receiving lip and actual head once,
        // in parallel. A tied head never enters the transport queue.
        front_.clear();
        // Canonical edge order also fixes the reduction order across thread counts.
        for(Node k=0;k<open_.size();++k) {
            auto bits=open_[k][0]|open_[k][1];
            while(bits) {front_.push_back(k*64+std::countr_zero(bits)); bits&=bits-1;}
        }
    }
    processed_+=front_.size();
    considered_+=g.links.size();
}

// Fast barotropic limit for communicating, liquid marine pools. The target is
// derived from volume. Only a submerged spanning forest can convey water.
void Hydrology::balance_sea(chemistry::bio::Lab* lab) {
    const auto& g=graph();
    if(g.marine.empty()) return;
    const Node none=UINT32_MAX;
    sea_.resize(g.basins.size());
    for(auto i:g.ocean) {
        auto& u=sea_[i];
        u={};u.parent=i;u.next=none;u.threshold=-1.e30;
        auto& p=at(i);
        if(p.kg<=0 || p.j<p.kg*WaterThermal::fusion) continue;
        u.area=g.flooded(i,p.kg,u.level);
        u.level+=shifts_[i];
        u.upper=u.level;
    }
    auto root=[&](Node i) {
        while(sea_[i].parent!=i) {
            sea_[i].parent=sea_[sea_[i].parent].parent;
            i=sea_[i].parent;
        }
        return i;
    };
    marine_count_+=g.marine.size();
    for(auto n:g.marine) {
        auto& e=g.links[n];
        auto a=e.a,b=e.b;
        if(!sea_[a].area || !sea_[b].area) continue;
        double sill=e.sill+std::max(shifts_[a],shifts_[b]);
        if(sill>=std::min(sea_[a].level,sea_[b].level)) continue;
        a=root(a);b=root(b);
        if(a==b) continue;
        if(a>b) std::swap(a,b);
        auto& u=sea_[a]; auto& v=sea_[b];
        v.parent=a;
        u.threshold=std::max({u.threshold,v.threshold,sill});
        u.upper=std::max(u.upper,v.upper);
    }
    for(auto i:g.ocean) {
        auto r=root(i);
        if(i!=r) {sea_[i].next=sea_[r].next;sea_[r].next=i;}
    }
    for(auto id:g.ocean) {
        auto& c=sea_[id];
        if(c.parent!=id || c.next==none) continue;
        double volume=0,weight=0;
        for(Node i=id;i!=none;i=sea_[i].next) {
            volume+=sea_[i].area*sea_[i].level;
            weight+=sea_[i].area;
        }
        double stage=volume/weight;
        // Piecewise-linear volume inversion. Never connect across an exposed sill.
        for(int pass=0;pass<6;++pass) {
            double residual=0;
            weight=0;
            for(Node i=id;i!=none;i=sea_[i].next) {
                auto z=stage-shifts_[i];
                auto& b=g.basins[i];
                sea_[i].delta=g.capacity(i,z)-at(i).kg;
                residual+=sea_[i].delta;
                weight+=z>=b.top ? b.area : g.side*g.side*double(std::lower_bound(
                    g.beds.begin()+b.start,g.beds.begin()+b.start+b.cells,z)-(g.beds.begin()+b.start));
            }
            if(!weight || std::abs(residual)<1.e-10*weight*g.rho || pass==5) break;
            stage-=residual/(weight*g.rho);
        }
        if(stage<=c.threshold || stage>c.upper+1e-9) continue;
        donors_.clear(); receivers_.clear();
        for(Node i=id;i!=none;i=sea_[i].next) {
            if(sea_[i].delta<0) donors_.push_back(i);
            if(sea_[i].delta>0) receivers_.push_back(i);
        }
        while(!donors_.empty() && !receivers_.empty()) {
            auto u=donors_.back(),v=receivers_.back();
            auto& a=data_.pools[u];auto& b=data_.pools[v];
            const double m=std::min(-sea_[u].delta,sea_[v].delta);
            const double fraction=m/a.kg,energy=a.j*fraction;
            a.kg-=m;b.kg+=m;a.j-=energy;b.j+=energy;
            data_.ledger.moved+=m;
            if(lab) lab->carry(u,v,fraction,true);
            auto move=[&](auto& from,auto& to){
                for(unsigned j=0;j<from.size();++j) {
                    const double x=from[j]*fraction;from[j]-=x;to[j]+=x;
                }
            };
            if(!data_.soil.stocks.empty()) {
                auto& sa=data_.soil.stocks[u];auto& sb=data_.soil.stocks[v];
                move(sa.mobile,sb.mobile);move(sa.suspended,sb.suspended);
            }
            if(auto it=data_.tracers.find(u);it!=data_.tracers.end()) move(it->second.mol,data_.tracers[v].mol);
            sea_[u].delta+=m;sea_[v].delta-=m;
            if(sea_[u].delta>=0) donors_.pop_back();
            if(sea_[v].delta<=0) receivers_.pop_back();
        }
    }
}
}
