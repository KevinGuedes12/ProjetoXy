#pragma once
#include "engine/environment/climate.hpp"

namespace xy::env {
struct Profile {
    double water_kg_m2=.01, min_k=273.15,max_k=323.15,min_pa=50000,max_pa=150000;
    double min_rh=.05,max_rh=1.2, min_sun=0,max_sun=1500;
    Mixture minimum_pa{1000,1000,0,1,1};
    Elements min_available_mol_m2{};
    bool chemistry=false;
    double low_ph=5,high_ph=8.5,max_molality=.01,history_seconds=0,max_swing=40;
    static Profile soil();
};
struct Evidence {
    double water{},kelvin{},pa{},rh{},sun{},net{},molality{},ph{-1},seconds{},swing{};
    double chemical_seconds{},chemical_swing{};
    bool measured{},local{};
    Mixture partial{};
    Elements accessible{};
};
inline constexpr std::array factors{"água líquida","temperatura","pressão","umidade","radiação","pH",
    "salinidade","estabilidade","N₂","O₂","Ar","CO₂","vapor","C","H","O","N","P","S","K","Ca","Mg","Fe","estabilidade química"};
struct Verdict {
    unsigned failed{},unknown{};
    Suitability status() const {return failed ? Suitability::incompatible :
                                     unknown ? Suitability::unknown : Suitability::compatible;}
};
Verdict evaluate(const Evidence&,const Profile&);
Evidence observe_site(Node,const Atmosphere&,const Hydrology&,const Climate&,const solar::Planet&,double seconds);
Evidence observe(Node,const Atmosphere&,const Hydrology&,const Climate&,const solar::Planet&,double seconds);
}
