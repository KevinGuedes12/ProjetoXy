#pragma once

#include "engine/materials/material_catalog.hpp"

#include <array>
#include <cstddef>

namespace xy::chemistry {

inline constexpr std::uint32_t catalog_version = 1;
inline constexpr std::size_t element_count = 118;
inline constexpr double reference_k = 298.15;
inline constexpr double faraday_c_mol = 96485.33212331002;

enum class WeightKind { standard, interval, isotope };
struct AtomicWeight {
    WeightKind kind;
    double low, high, uncertainty;
    unsigned isotope_number;
    bool estimated;
};

struct Element {
    std::uint8_t number;
    std::string_view symbol, name;
    std::uint8_t group, period;
    std::string_view classification;
    bool entirely_radioactive;
    AtomicWeight weight;
    double model_g_mol;
    std::string_view oxidation_states;
};

enum class SpeciesId : std::uint8_t {
    water = 1, hydrogen = 2, oxygen = 3, nitrogen = 4, salt = 5, carbon_dioxide = 6,
    carbon_monoxide = 7, methane = 8, ammonia = 9, glucose = 10, quartz = 11, calcite = 12,
    proton = 13, hydroxide = 14, sodium = 15, chloride = 16, ammonium = 17, nitrate = 18,
    phosphate = 19, albite = 20, anorthite = 21, k_feldspar = 22, diopside = 23, count
};
enum Phase : std::uint8_t { solid = 1, liquid = 2, gas = 4, aqueous = 8 };
struct Atom { std::uint8_t element, count; };
struct Species {
    SpeciesId id;
    std::string_view name, formula;
    std::array<Atom, 4> atoms;
    double molar_kg;
    int charge;
    unsigned phases;
    bool simulated;
    std::optional<double> formation_j_mol;
    double model_cp_j_mol_k;
    std::string_view reference;
};

struct Fraction { SpeciesId species; double by_mass; };
struct Composition { std::span<const Fraction> known; double unknown; };

[[nodiscard]] std::span<const Element, element_count> elements();
[[nodiscard]] const Element* element(unsigned number);
[[nodiscard]] std::span<const Species> species_catalog();
[[nodiscard]] const Species* species(SpeciesId id);
[[nodiscard]] std::optional<double> kg_from_mol(SpeciesId id, double mol);
[[nodiscard]] std::optional<double> mol_from_kg(SpeciesId id, double kg);
[[nodiscard]] Composition material_composition(Material id);

}
