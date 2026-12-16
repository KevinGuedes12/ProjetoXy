#include "engine/environment/biomes.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace xy::env {
namespace {
using Ink=std::uint32_t;
using enum Biome;
constexpr Ink palette[]{0x237855,0x558351,0x376564,0xb7a95a,0x90b963,0xc59f63,0xe5b277,0xb99d91,
    0x9ab5ac,0x508d79,0x2a6653,0xd4d6d4,0xecd09a,0x317b9c,0x807470};
constexpr Ink mineral[]{0x847e72,0xb29685,0x66616a,0xc2b49a,0xae765b,0x996146,0x9c8776,
    0xe1bd83,0xa58c6b,0xa48252};
inline double unit(double x){return std::clamp(x,0.,1.);}
Pixel rgba(Ink c){return {std::uint8_t(c>>16),std::uint8_t(c>>8),std::uint8_t(c),255};}
Ink mix(Ink a,Ink b,double f) {
    const int t=int(unit(f)*256),s=256-t;
    return (((a&0xff00ff)*s+(b&0xff00ff)*t)&0xff00ff00)>>8 |
           (((a&0xff00)*s+(b&0xff00)*t)&0xff0000)>>8;
}
Ink tint(Ink a,double f) {return f<0 ? mix(a,0x142837,-f) : mix(a,0xffefac,f);}
struct Dice {
    std::uint32_t h;
    Dice(Seed seed,int x,int y) {
        h=std::uint32_t(seed)^std::uint32_t(seed>>32)^std::uint32_t(x)*0x3d20adeau^std::uint32_t(y)*0xb4b82e39u;
        h=(h^(h>>16))*0x7feb352du; h=(h^(h>>15))*0x846ca68bu; h=(h^(h>>16))|1u;
    }
    unsigned next(){h^=h<<13;h^=h>>17;h^=h<<5;return h;}
    int n(int max){return int(next()%max);}
    double u(){return (next()&65535u)/65536.;}
};
struct Tile {
    int w,h;
    std::span<std::uint8_t> data;
    void dot(int x,int y,Ink ink) {
        if(unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)) return;
        auto* p=data.data()+(y*w+x)*4;
        p[0]=std::uint8_t(ink>>16); p[1]=std::uint8_t(ink>>8); p[2]=std::uint8_t(ink);p[3]=255;
    }
    void line(int x,int y,int n,Ink c){for(int i=0;i<n;++i) dot(x+i,y,c);}
    void oval(int x,int y,int rx,int ry,Ink c) {
        for(int j=-ry;j<=ry;++j) {
            int a=int(rx*std::sqrt(std::max(0.,1.-double(j*j)/((ry+.25)*(ry+.25)))));
            line(x-a,y+j,2*a+1,c);
        }
    }
    void shadow(int x,int y,int r) {
        for(int j=-r/2;j<=r/2;++j) for(int i=-r;i<=r;++i) {
            int u=x+i,v=y+j;
            if(unsigned(u)>=unsigned(w)||unsigned(v)>=unsigned(h) || i*i+4*j*j>r*r) continue;
            auto* p=data.data()+(v*w+u)*4;
            p[0]=std::uint8_t((2*p[0]+24)/3);p[1]=std::uint8_t((2*p[1]+44)/3);p[2]=std::uint8_t((2*p[2]+40)/3);
        }
    }
};
struct Swatch {Ink edge,deep,mid,lit,sun;};
constexpr Swatch oak{0x203f36,0x27563b,0x3f783e,0x72a344,0xacca56};
constexpr Swatch lime{0x2b4935,0x406936,0x72953a,0x9dbd4d,0xd7da68};
constexpr Swatch pine{0x193737,0x1f4d42,0x2b6852,0x4f8761,0x8eb675};
constexpr Swatch jungle{0x163e33,0x146147,0x228956,0x48a954,0x98dc64};
constexpr Swatch gold{0x6f4930,0x915323,0xc47b27,0xe4a333,0xf6ce60};
constexpr Swatch scrub{0x534c30,0x69702e,0x969538,0xb7b955,0xd8d265};
void crown(Tile& t,int x,int y,int r,const Swatch& c,Dice& dice,bool flat=false) {
    const int height=flat ? std::max(2,r/2) : r;
    t.oval(x,y,r+1,height,c.edge);
    t.oval(x,y-1,r,height-1,c.deep);
    for(int k=0;k<9;++k) {
        const int a=x+dice.n(2*r-1)-r+1;
        const int b=y+(k<3 ? height/3 : k<6 ? -1:-height/2)+dice.n(3)-1;
        const int rx=2+dice.n(r/3+1),ry=flat?2:rx;
        t.oval(a,b,rx,ry,k<3?c.deep:c.mid);
        t.oval(a-1,b-1,rx-1,ry-1,k<3?c.mid:c.lit);
        if(k>=3) t.line(a-1,b-ry,1+dice.n(3),c.sun);
    }
    for(int i=0;i<r*2;++i) {
        const int a=x+dice.n(2*r)-r,b=y+dice.n(height)-height;
        t.line(a,b,1+dice.n(2),dice.n(3)?c.lit:c.sun);
    }
}
void tree(Tile& t,int x,int y,const Site& s,Dice& d) {
    const bool conifer=s.kind==boreal || d.u()<unit((17.-s.local.celsius)/8.);
    const bool palm=(s.kind==tropical && d.u()<.4) || s.kind==mangrove || (s.kind==coast && s.local.celsius>17);
    const int height=9+d.n(6);
    const bool flat=s.kind==savanna;
    const int r=5+d.n(4);
    t.shadow(x+4,y+2,r+2);
    for(int i=0;i<height;++i) {
        const int bend=palm ? (i*i)/54:0;
        t.line(x+bend-1,y-i,3,0x50372c);
        t.dot(x+bend-1,y-i,i%3?0xac7143:0x784e32);
    }
    if(palm) {
        x+=(height*height)/54;
        y-=height;
        for(int j=0;j<9;++j) {
            const double angle=.698*j+d.u()*.3;
            const int n=7+d.n(5);
            for(int i=0;i<n;++i) {
                const int a=x+int(std::round(i*std::cos(angle)));
                const int b=y+int(std::round(i*std::sin(angle)*.76-i*(n-i)*.09));
                t.line(a-1,b+1,3,jungle.deep);
                t.line(a-1,b,3,i%3?jungle.mid:jungle.lit);
                if(i%2==0)t.dot(a,b-1,jungle.sun);
            }
        }
        t.oval(x,y,2,1,0xd2b258);
    } else if(conifer) {
        for(int layer=0;layer<3;++layer) {
            int bottom=y-3-layer*5, radius=r-layer;
            for(int i=0;i<=radius+2;++i) {
                const int n=std::max(0,radius-i+d.n(2));
                t.line(x-n,bottom-i,2*n+1,i==0 ? pine.edge:pine.deep);
                if(i>0) t.line(x-n,bottom-i,n+1,i%3?pine.mid:pine.lit);
                if(i && n>0) t.line(x-n,bottom-i,d.n(2)+1,layer==2?pine.sun:pine.lit);
            }
        }
    } else {
        const auto& c=flat ? scrub : d.n(16)==0 ? gold : d.n(3)==0 ? lime : s.local.humidity>.81 ? jungle:oak;
        crown(t,x,y-height+3,r,c,d,flat);
    }
}
void pebble(Tile& t,int x,int y,int r,Dice& d) {
    t.shadow(x+1,y+1,r+1);
    t.oval(x,y,r,std::max(1,r-1),0x5c5750);
    t.oval(x-1,y-1,std::max(1,r-1),std::max(1,r-2),0x9e9986);
    t.line(x-r+1,y-r+1,r,0xd8c9a4);
    if(r>2 && d.n(2)) t.line(x-1,y-1,2,0xb6bd70); // lichen
}
void undergrowth(Tile& t,int x,int y,const Site& s,Dice& d) {
    const bool arid=s.kind==hot_desert || s.kind==cold_desert;
    if(s.kind!=aquatic && d.u()<s.stones*.39) pebble(t,x,y,1+d.n(4),d);
    if(d.u()>s.cover) return;
    if(s.kind==aquatic) {
        for(int i=0;i<3;++i) {
            const int a=x+d.n(9)-4, b=y+d.n(7)-3;
            t.oval(a,b,2,1,0x285948); t.line(a-1,b-1,3,0x86af58);
            if(d.n(5)==0)t.dot(a,b-2,0xf9c5d8);
        }
    } else if(arid && s.local.celsius>16 && d.u()<.34) {
        t.shadow(x+2,y,4);
        for(int i=0;i<9;++i) {
            t.line(x-1,y-i,3,0x346348); t.dot(x-1,y-i,0x85a655);
        }
        for(int j:{-1,1}) {
            const int z=y-3-d.n(3);
            t.line(x+(j<0?-3:0),z,4,0x386447);
            for(int i=1;i<4;++i)t.dot(x+3*j,z-i,0x719652);
        }
        t.dot(x,y-9,0xf48359);
    } else if(d.u()<.19) {
        t.shadow(x+1,y+1,5); crown(t,x,y-2,3,s.local.water<.5 ? scrub:oak,d,true);
    } else if(s.local.water>.56 && d.u()<.5) {
        for(int j=0;j<6;++j) {
            t.dot(x,y-j,0x376549);
            int n=1+(5-j)/2;
            for(int i=1;i<=n;++i) for(int k:{-1,1}) t.dot(x+k*i,y-j-i/2,j%2?0x7eb954:0x528947);
        }
    } else {
        const Ink flower=d.n(3)==0?0xff996c:d.n(2)?0xf2e397:0xede5d3;
        for(int j=0;j<5;++j) {
            int a=x+d.n(9)-4,b=y+d.n(5)-2;
            for(int k=0;k<3;++k)t.dot(a,b-k,0x49703e);
            t.dot(a+1,b-1,0x85a347);
            if(d.n(2)==0)t.line(a,b-3,1+d.n(2),flower);
        }
    }
}
Ink ground(const Site& r,const SurfaceSample& s,double fine) {
    if(s.water!=WaterKind::dry) {
        const double depth=s.water_depth;
        auto c=mix(0x65c8b8,0x2a859b,depth/7);
        return tint(mix(c,0x164769,depth/80),.04*(fine-.5)+.05*(r.shade-.5));
    }
    const auto vegetation=mix(0xdab867,0x80ab4b,(r.local.water-.25)*2.);
    Ink lawn=mix(vegetation,0x558944,.46*r.shade+.35*r.canopy);
    lawn=mix(lawn,0x438965,r.kind==mangrove?.62:.62*r.marshiness);
    if(r.kind==tundra || r.kind==alpine) lawn=mix(lawn,0xaab4a0,.75);
    if(r.kind==boreal) lawn=mix(lawn,0x3b755c,.48);
    const Ink dirt=r.kind==coast ? 0xf4d692:mix(mineral[unsigned(s.material)],0xdbb075,.35);
    auto base=mix(dirt,lawn,unit(1.6*r.cover+.07));
    base=mix(base,0x817462,r.stones*r.stones*.7);
    return tint(base,.26*(r.shade-.48)+.1*(fine-.5)-.08*r.stones);
}
}
Pixel biome_color(Biome b){return rgba(palette[unsigned(b)]);}

void paint(const World& w,const Biomes& biomes,CellCoord origin,int sx,int sy,int width,int height,
           bool classified,std::span<std::uint8_t> target,const SurfaceWater* water) {
    if(target.size()!=std::size_t(width)*height*4 || width<=0 || height<=0 || sx<=0 || sy<=0)
        throw std::invalid_argument("landscape extent");
    Tile tile{width,height,target};
    auto local=[&](CellCoord pt,const SurfaceSample& original) {
        auto s=water ? water->sample(pt,original) : original;
        auto site=biomes.site(w,pt,original,water ? water->graph->index(pt) : UINT32_MAX);
        if(!classified && water) {
            if(s.water!=WaterKind::dry) {
                site.kind=aquatic; site.canopy=0;
                site.cover=water->frozen(pt) ? 0 : unit(1-s.water_depth/1.8)*.62;
            } else if(site.kind==aquatic) site.cover=site.canopy=0;
        }
        return std::pair{s,site};
    };
    auto color=[&](CellCoord pt,const Site& a,const SurfaceSample& s,double z) {
        auto ink=ground(a,s,z);
        return water && s.water!=WaterKind::dry && water->frozen(pt) ? mix(ink,0xe8f7fe,.87):ink;
    };
    const auto seed=w.visual_seed();
    const bool detail=width==sx*16 && height==sy*16 && !classified;
    if(!detail) {
        for(int j=0;j<height;++j)for(int i=0;i<width;++i) {
            CellCoord pt{origin.x+(2*i+1)*sx/(2*width),origin.y+(2*j+1)*sy/(2*height)};
            const auto [s,site]=local(pt,*w.surface_at(pt));
            Dice dice(seed,pt.x,pt.y);
            const auto z=dice.u();
            auto ink=color(pt,site,s,z);
            if(classified) ink=mix(palette[unsigned(site.kind)],ink,.18);
            else if(site.canopy>0) ink=mix(ink,site.kind==boreal?0x224941:0x22533a,.73*site.canopy);
            tile.dot(i,j,ink);
        }
        return;
    }
    struct Item {int x,y; Site site; std::uint32_t code; bool tree;};
    std::vector<Item> details;
    details.reserve((sx+4)*(sy+4));
    for(int j=-2;j<sy+3;++j)for(int i=-2;i<sx+2;++i) {
        CellCoord pt{origin.x+i,origin.y+j};
        const auto sample=w.surface_at(pt);
        if(!sample) continue;
        const auto [s,site]=local(pt,*sample);
        Dice d(seed,int(pt.x),int(pt.y));
        details.push_back({i*16+3+d.n(11),j*16+5+d.n(10),site,d.h,d.u()<site.canopy*.89});
        if(i<0||j<0||i>=sx||j>=sy) continue;
        int x=i*16,y=j*16;
        auto ink=color(pt,site,s,d.u());
        for(int row=0;row<16;++row)tile.line(x,y+row,16,ink);
        if(s.water!=WaterKind::dry) {
            for(int k=0;k<6;++k)tile.line(x+d.n(12),y+d.n(16),1+d.n(5),tint(ink,d.u()*.13));
            for(int side=0;side<4;++side) {
                const CellCoord next{pt.x+(side==0)-(side==1),pt.y+(side==2)-(side==3)};
                const auto near=w.surface_at(next);
                if(!near || (water ? water->sample(next,*near) : *near).water!=WaterKind::dry) continue;
                // Each rippled bank stays inside the source water cell.
                const Ink beach[]{0x957249,0xe7c888,0xbedca9,0x94e0c8,0x65bbab};
                for(int k=0;k<16;++k) {
                    int margin=int(3*mosaic(seed^59,int(pt.x)*16+(side<2?0:k),
                                            int(pt.y)*16+(side<2?k:0),5));
                    for(int m=0;m<margin+4;++m) {
                        int e=side%2?m:15-m;
                        int band=std::max(0,m-margin+1);
                        auto ink2=band==3 && d.n(4)==0?0xe5f6d5:beach[band];
                        if(m<=margin && site.proximity>.4 && d.n(6)==0) ink2=0x7d9e45;
                        tile.dot(x+(side<2?e:k),y+(side<2?k:e),ink2);
                    }
                }
            }
        } else {
            for(int k=0;k<22;++k) {
                int a=x+d.n(13),b=y+d.n(16);
                tile.line(a,b,1+d.n(4),tint(ink,(d.u()-.5)*.25));
            }
            const int count=int(site.cover*12);
            for(int k=0;k<count;++k) {
                int a=x+1+d.n(14),b=y+2+d.n(14);
                tile.line(a-1,b,3,tint(ink,-.23));
                tile.dot(a,b-2,tint(ink,.3));
                tile.dot(a+1,b-1,tint(ink,.19));
                if(d.n(4)==0) tile.dot(a-1,b-1,tint(ink,.31));
            }
            if(site.proximity>.5 && d.n(3)==0) for(int k=0;k<8;++k)
                tile.oval(x+2+d.n(12),y+1+d.n(14),2,1,tint(0x629649,d.u()*.21)); // moss
        }
    }
    for(const auto& q:details) {
        Dice d(q.code,q.x&15,q.y&15);
        undergrowth(tile,q.x,q.y,q.site,d);
    }
    for(const auto& q:details) if(q.tree) {
        Dice d(q.code^11,q.x&15,q.y&15);
        tree(tile,q.x,q.y,q.site,d);
    }
}
}
