#pragma once
#include <map>
#include "engine/chemistry/network.hpp"

namespace xy::env {
using Five=std::array<double,5>;
inline constexpr unsigned mineral_count=10;
struct PorousLayer { double top{},bottom{},capacity{},conductivity{}; };
// Legacy pairs 0..6, hydroxylapatite, anhydrite, goethite, CO2 and N2.
using Salts=std::array<double,12>;
inline constexpr unsigned apatite=7,anhydrite=8,goethite=9,aqueous_co2=10,aqueous_n2=11;
inline constexpr std::array<double,3> trace_molar_kg{.50231,.13614,.08885};
enum class Quality { unknown, calculated, estimated, outside };
struct Speciation {
    Quality quality{};
    double ph{-1},dic{},hco3{},co3{},alk{},buffer{},residual{};
};
Speciation speciate(double kelvin,double liquid,const Salts&,double acid=0,double extra=0,bool fast_phosphate=false);
struct Aquifer {
    double kg{},j{};
    Salts solution{};
    bool operator==(const Aquifer&) const=default;
};
using Elements=std::array<double,10>;
inline constexpr std::array<unsigned,10> nutrients{6,1,8,7,15,16,19,20,12,26};
inline constexpr std::array<Material,5> grains{Material::sand,Material::clay,Material::sediment,Material::mineral_soil,Material::gravel};
enum class Salt : unsigned { calcite,nitrate,sulfate,phosphate,iron };
struct SoilProfile {
    std::array<double,10> rock_kg{};
    std::array<double,4> texture{}; // sand, silt, clay, gravel
    Five loose{};
    std::array<double,2> exposed{};
    std::array<double,3> accessory{};
    double reserve(unsigned k) const {
        if(k==0) return reactive;
        if(k==5 || k==6) return exposed[k-5];
        return k>=7 && k<10 ? accessory[k-7] : 0;
    }
    double slope{},resistance{},k{},compaction{},retention{},reactive{};
    void sample(Material cover,Material rock,double depth,double layer,double area,double angle);
    void finalize(double area);
};
struct SoilStore {
    Salts solid{},solution{},mobile{};
    std::array<double,3> fragments{};
    double adsorbed{},weathered_kg{},infiltrated{},last_k{},ph_min{-1},ph_max{-1},observed{},cycles{};
    Five removed{},suspended{},deposit{};
    bool operator==(const SoilStore&) const = default;
};
struct SoilState {
    std::vector<SoilStore> stocks;
    std::map<std::uint32_t,std::array<Aquifer,2>> deep;
    double percolated{},springs{},elapsed{};
    Five input{};
    double drained{},evap{},leached{},dissolved{},precipitated{};
    std::uint64_t steps{};
    bool operator==(const SoilState&) const = default;
};
struct SoilView {
    Elements sorbed{},sedimentary{},grains_in_transit{},ground_atoms{},surface_atoms{};
    double groundwater{},capacity{},infiltrated{},weathered{},observed{},swing{},cycles{},n2{};
    Speciation chemistry;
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
