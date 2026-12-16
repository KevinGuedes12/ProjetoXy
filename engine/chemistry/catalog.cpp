#include "engine/chemistry/catalog.hpp"

#include <cmath>

namespace xy::chemistry {
namespace {
constexpr std::array<Element, element_count> periodic{{
#include "engine/chemistry/elements.inc"
}};

constexpr auto nbs = "https://srd.nist.gov/JPCRD/jpcrdS2Vol11.pdf";
constexpr auto minerals = "https://pubs.usgs.gov/of/1981/0470/report.pdf";
constexpr auto usgs = "https://pubs.usgs.gov/gip/acidrain/glossary.html";
constexpr auto no_data = std::nullopt;

constexpr Species entry(SpeciesId id, std::string_view name, std::string_view formula,
    std::array<Atom, 4> atoms, int charge, unsigned phases, bool simulated,
    std::optional<double> formation, double cp, std::string_view reference) {
    double g_per_mol = 0;
    for (auto atom : atoms)
        if (atom.element) g_per_mol += periodic[atom.element - 1].model_g_mol * atom.count;
    return {id, name, formula, atoms, g_per_mol * .001, charge, phases, simulated, formation, cp, reference};
}

using S = SpeciesId;
constexpr std::array species_table{
    entry(S::water, "Água", "H₂O", {{{1,2},{8,1}}}, 0, solid|liquid|gas, true, -285830, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C7732185&Mask=2"),
    entry(S::hydrogen, "Hidrogênio molecular", "H₂", {{{1,2}}}, 0, gas, true, 0, 28.84,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C1333740&Mask=1"),
    entry(S::oxygen, "Oxigênio molecular", "O₂", {{{8,2}}}, 0, gas, true, 0, 29.38,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C7782447&Mask=1"),
    entry(S::nitrogen, "Nitrogênio molecular", "N₂", {{{7,2}}}, 0, gas, false, 0, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C7727379&Mask=1"),
    entry(S::salt, "Cloreto de sódio", "NaCl", {{{11,1},{17,1}}}, 0, solid, true, -411120, 50.5,
        "https://janaf.nist.gov/tables/Cl-053.html"),
    entry(S::carbon_dioxide, "Dióxido de carbono", "CO₂", {{{6,1},{8,2}}}, 0, solid|gas|aqueous, false, -393510, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C124389&Mask=1"),
    entry(S::carbon_monoxide, "Monóxido de carbono", "CO", {{{6,1},{8,1}}}, 0, gas, false, -110530, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C630080&Mask=1"),
    entry(S::methane, "Metano", "CH₄", {{{6,1},{1,4}}}, 0, gas, false, -74870, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C74828&Mask=1"),
    entry(S::ammonia, "Amônia", "NH₃", {{{7,1},{1,3}}}, 0, liquid|gas|aqueous, false, -45940, 0,
        "https://webbook.nist.gov/cgi/cbook.cgi?ID=C7664417&Mask=1"),
    entry(S::glucose, "Glicose", "C₆H₁₂O₆", {{{6,6},{1,12},{8,6}}}, 0, solid|aqueous, false, no_data, 0,
        "https://pubchem.ncbi.nlm.nih.gov/compound/5793"),
    entry(S::quartz, "Quartzo", "SiO₂", {{{14,1},{8,2}}}, 0, solid, false, no_data, 0, minerals),
    entry(S::calcite, "Calcita", "CaCO₃", {{{20,1},{6,1},{8,3}}}, 0, solid, false, no_data, 0, usgs),
    entry(S::proton, "Hidrogênio aquoso", "H⁺", {{{1,1}}}, 1, aqueous, true, 0, 0, nbs),
    entry(S::hydroxide, "Hidróxido", "OH⁻", {{{8,1},{1,1}}}, -1, aqueous, true, -230015, 0, nbs),
    entry(S::sodium, "Sódio aquoso", "Na⁺", {{{11,1}}}, 1, aqueous, true, -240120, 0, nbs),
    entry(S::chloride, "Cloreto", "Cl⁻", {{{17,1}}}, -1, aqueous, true, -167159, 0, nbs),
    entry(S::ammonium, "Amônio", "NH₄⁺", {{{7,1},{1,4}}}, 1, aqueous, false, no_data, 0, nbs),
    entry(S::nitrate, "Nitrato", "NO₃⁻", {{{7,1},{8,3}}}, -1, aqueous, false, no_data, 0, nbs),
    entry(S::phosphate, "Fosfato", "PO₄³⁻", {{{15,1},{8,4}}}, -3, aqueous, false, no_data, 0, nbs),
    entry(S::albite, "Albita", "NaAlSi₃O₈", {{{11,1},{13,1},{14,3},{8,8}}}, 0, solid, false, no_data, 0, minerals),
    entry(S::anorthite, "Anortita", "CaAl₂Si₂O₈", {{{20,1},{13,2},{14,2},{8,8}}}, 0, solid, false, no_data, 0, minerals),
    entry(S::k_feldspar, "Feldspato potássico", "KAlSi₃O₈", {{{19,1},{13,1},{14,3},{8,8}}}, 0, solid, false, no_data, 0, minerals),
    entry(S::diopside, "Diopsídio", "CaMgSi₂O₆", {{{20,1},{12,1},{14,2},{8,6}}}, 0, solid, false, no_data, 0, usgs),
};
static_assert(species_table.size() + 1 == static_cast<unsigned>(S::count));

constexpr std::array pure_water{Fraction{S::water, 1}};
constexpr std::array granite{Fraction{S::quartz, .25}, Fraction{S::k_feldspar, .35},
    Fraction{S::albite, .20}, Fraction{S::anorthite, .05}};
constexpr std::array basalt{Fraction{S::albite, .15}, Fraction{S::anorthite, .35}, Fraction{S::diopside, .30}};
constexpr std::array limestone{Fraction{S::calcite, .90}};
constexpr std::array sandstone{Fraction{S::quartz, .75}};
constexpr std::array sand{Fraction{S::quartz, .70}};
}

std::span<const Element, element_count> elements() { return periodic; }
const Element* element(unsigned number) { return number && number <= periodic.size() ? &periodic[number - 1] : nullptr; }
std::span<const Species> species_catalog() { return species_table; }
const Species* species(SpeciesId id) {
    const auto n = static_cast<unsigned>(id);
    return n && n < static_cast<unsigned>(SpeciesId::count) ? &species_table[n - 1] : nullptr;
}

std::optional<double> kg_from_mol(SpeciesId id, double mol) {
    const auto* s = species(id);
    return s && std::isfinite(mol) && mol >= 0 ? std::optional(mol * s->molar_kg) : std::nullopt;
}

std::optional<double> mol_from_kg(SpeciesId id, double kg) {
    const auto* s = species(id);
    if (!s || !std::isfinite(kg) || kg < 0) return std::nullopt;
    const double mol = kg / s->molar_kg;
    return std::isfinite(mol) ? std::optional(mol) : std::nullopt;
}

Composition material_composition(Material id) {
    switch (id) {
        case Material::water: return {pure_water, 0};
        case Material::granite: return {granite, .15};
        case Material::basalt: return {basalt, .20};
        case Material::limestone: return {limestone, .10};
        case Material::sandstone: return {sandstone, .25};
        case Material::sand: return {sand, .30};
        default: return {{}, 1};
    }
}
}
