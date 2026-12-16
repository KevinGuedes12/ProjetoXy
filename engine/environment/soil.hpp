#pragma once
#include "engine/chemistry/network.hpp"

namespace xy::env {
using Five=std::array<double,5>;
using Salts=std::array<double,7>; // five compatible pairs, feldspar and diopside equivalents
using Elements=std::array<double,10>;
inline constexpr std::array<unsigned,10> nutrients{6,1,8,7,15,16,19,20,12,26};
inline constexpr std::array<Material,5> grains{Material::sand,Material::clay,Material::sediment,Material::mineral_soil,Material::gravel};
enum class Salt : unsigned { calcite,nitrate,sulfate,phosphate,iron };
struct SoilProfile {
    std::array<double,10> rock_kg{};
    std::array<double,4> texture{}; // sand, silt, clay, gravel
    Five loose{};
    std::array<double,2> exposed{};
    double reserve(unsigned k) const {return k==0 ? reactive : k<5 ? 0 : exposed[k-5];}
    double slope{},resistance{},k{},compaction{},retention{},reactive{};
    void sample(Material cover,Material rock,double depth,double layer,double area,double angle);
    void finalize(double area);
};
struct SoilStore {
    Salts solid{},solution{},mobile{};
    Five removed{},suspended{},deposit{};
    bool operator==(const SoilStore&) const = default;
};
struct SoilState {
    std::vector<SoilStore> stocks;
    Five input{};
    double drained{},evap{},leached{},dissolved{},precipitated{};
    std::uint64_t steps{};
    bool operator==(const SoilState&) const = default;
};
struct SoilView {
    Elements fixed{},bound{},dissolved{},available{},water_atoms{};
    std::array<double,4> fractions{};
    double unknown{},solid_kg{},pore{},soil{},volume{},compaction{},k{},retention{},salt{},kelvin{};
    double erosion{},sediment{},deposit{},change{},fertility{},physical{},moisture{},saturation{};
    double ph{-1},molality{},liquid{};
    int texture{};
};
enum class Suitability { compatible, incompatible, unknown };
std::optional<double> pore_ph(double k,double acid,double ions,double carbonate,double phosphate,double sulfate);
struct Requirements {
    double low_k=273.15,high_k=323.15,low_ph=5,high_ph=8.5,salt_max=.01,min_saturation=.05;
    Elements min_mol_kg{};
    Suitability evaluate(const SoilView&) const;
    bool accepts(const SoilView& v) const {return evaluate(v)==Suitability::compatible;}
};
void mineral_equilibrium(SoilStore&,double litres,double k,double dt,SoilState&);
}
