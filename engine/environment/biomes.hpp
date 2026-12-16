#pragma once
#include "engine/environment/climate.hpp"

namespace xy::env {
enum class Biome : std::uint8_t {
    tropical,temperate,boreal,savanna,prairie,steppe,hot_desert,cold_desert,
    tundra,marsh,mangrove,alpine,coast,aquatic,rock,count
};
inline constexpr std::array names{"Floresta tropical","Floresta temperada","Floresta boreal","Savana",
    "Pradaria","Estepe","Deserto quente","Deserto frio","Tundra","Pântano","Manguezal",
    "Alpino","Costa","Aquático","Rochoso"};
struct Habitat {
    double celsius{},annual_mm{},humidity{},water{},swing{},soil{},fertility{},elevation{};
    bool operator==(const Habitat&) const = default;
};
struct Patch {
    Habitat held;
    Biome current{},candidate{};
    unsigned votes{},age{};
    bool operator==(const Patch&) const = default;
};
struct WaterWindow {
    double lowest{1e9},highest{-1e9},held{-1e9};
    unsigned samples{};
    bool confirmed{};
    bool observe(double level);
    bool operator==(const WaterWindow&) const = default;
};
struct BiomeState {
    std::vector<WaterWindow> levels;
    std::vector<Patch> patches;
    std::uint64_t updates{},revision{},last_tick{};
    bool operator==(const BiomeState&) const = default;
};
struct Site {
    Biome kind{};
    Habitat local;
    double cover{},canopy{},stones{},proximity{},shade{},marshiness{};
    bool operator==(const Site&) const = default;
};
class Biomes {
public:
    static constexpr unsigned period=21600;
    Biomes()=default;
    Biomes(const Atmosphere&,const Hydrology&,const Climate&,const solar::Planet&);
    void update(std::uint64_t,const Atmosphere&,const Hydrology&,const Climate&,const solar::Planet&);
    static Biome classify(const Habitat&,bool underwater=false,bool coast=false,double slope=0);
    static bool consider(Patch&,const Habitat&);
    const BiomeState& state() const {return *data_;}
    double ms() const {return ms_;}
    Site site(const World&,CellCoord,const SurfaceSample&,Node basin=UINT32_MAX) const;
    bool valid(const Atmosphere&,std::uint64_t) const;
private:
    friend struct xy::persistence::SnapshotCodec;
    std::shared_ptr<BiomeState> data_=std::make_shared<BiomeState>();
    int side_{},width_{},height_{};
    double ms_{};
};
double mosaic(Seed,int x,int y,int span);
using Pixel=std::array<std::uint8_t,4>;
Pixel biome_color(Biome);
void paint(const World&,const Biomes&, CellCoord origin,int cells_x,int cells_y,
           int width,int height,bool classified,std::span<std::uint8_t> target,const SurfaceWater* water=nullptr);
}
