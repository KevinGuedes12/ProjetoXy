#pragma once
#include "engine/chemistry/network.hpp"
#include <map>
#include <string>
#include <limits>

namespace xy::env { class Hydrology; }
namespace xy::chemistry::bio {
using Code=std::uint16_t;
using SiteId=std::uint32_t;
inline constexpr Code water=Code(SpeciesId::water), oxygen=Code(SpeciesId::oxygen),
    glucose=Code(SpeciesId::glucose), co2=Code(SpeciesId::carbon_dioxide), proton=Code(SpeciesId::proton);
#define XY_MOLECULE(key,id,name,formula,z,group) inline constexpr Code key=id;
#include "engine/chemistry/bio_molecules.inc"
#undef XY_MOLECULE
struct Molecule {
    Code id;
    std::string_view name,formula,group;
    int charge;
    std::array<Atom,6> atoms{};
    double molar_kg{};
    std::optional<double> formation; // J/mol, reference phase only
    double solubility{}; // positive values are test-model estimates in mol/L
    std::string_view reference_phase{},source{};
};
std::span<const Molecule> molecules();
const Molecule* molecule(Code);
struct Part { Code id; int coefficient; };
enum Path : Code { hydrolysis=1, synthesis, glycolysis, fermentation, respiration, oxidative,
    substrate, phosphorylation, isomerization, transhydrogenase, lipid, lipase,
    condensation, peptide, peptidase, polymerize, depolymerize, pyrophosphatase,
    maltase, adpase, oxidase };
struct Rule {
    Path id;
    std::string_view name,catalyst;
    double g7,h,activation,turnover,optimal_ph; // kJ/mol, kJ/mol, kJ/mol, 1/s, pH
    int electrons;
    std::vector<Part> terms;
    bool requires_coupling=false;
};
std::span<const Rule> rules();
const Rule* rule(Code);
bool balanced(const Rule&);
// Descriptors are shared by all moles of a chain. Residue IDs carry
// chemical identity only, with no interpretation or sequence execution.
enum class Bond : std::uint8_t { peptide, phosphodiester };
struct Polymer {
    Code product;
    Bond bond;
    std::span<const Code> residues;
    Path assembly,cleavage;
};
std::span<const Polymer> polymers();
struct Stock {
    Code id{};
    double mol{},solid{},adsorbed{};
    bool operator==(const Stock&) const=default;
};
using Inventory=std::vector<Stock>;
double amount(const Inventory&,Code);
Stock& stock_entry(Inventory&,Code);
double reaction_gibbs(const Rule&,double kelvin,double logq);
struct Channel {
    Code path{};
    double catalyst{},extent{},last_rate{}; // mol of sites, mol, mol/s
    bool enabled{};
    bool operator==(const Channel&) const=default;
};
struct Vessel {
    double litres{},initial_k{},initial_ph{},thermal_j{},external_j{};
    Inventory stock;
    std::vector<Channel> network;
    double temperature() const;
    double ph() const;
    double concentration(Code id) const {return amount(stock,id)/litres;}
    const Channel* find(Code) const;
    bool operator==(const Vessel&) const=default;
};
struct Membrane {
    Id a{},b{};
    Code species{};
    double conductance{},volts{},transferred{}; // L/s, potential of b minus a, net mol
    bool operator==(const Membrane&) const=default;
};
struct Reading {
    std::string_view reason;
    Code limiting{};
    double gibbs{},rate{},limit{};
    bool defined{};
};
struct Analysis {
    std::array<double,element_count+1> errors{};
    double kg{},mass_error{},charge_c{},charge_error_c{},energy_error_j{},heat{},atp_in{},atp_out{},max_error{};
    double species_error{};
    bool valid{};
};
class Lab {
public:
    static constexpr Id maximum=100000;
    Id create(double litres,double kelvin,double ph);
    bool add(Id,Code,double mol);
    bool import_solute(Network&,Id source,Id target,Code,double mol);
    bool configure(Id,Code path,double catalyst,bool enabled);
    bool can_heat(Id,double joules) const;
    bool heat(Id,double joules);
    bool connect(Id,Id,Code,double litres_s,double volts);
    bool deposit(Id,SiteId,Code,double mol,const env::Hydrology&);
    const Vessel* get(Id) const;
    const auto& sites() const {return sites_;}
    const auto& membranes() const {return links_;}
    double gradient(const Membrane&) const;
    std::size_t size() const {return vessels_.size();}
    std::size_t active() const {return active_.size();}
    bool running() const {return running_;}
    bool scheduled() const {return running_ && (!active_.empty() || !links_.empty() || !sites_.empty());}
    void run(bool on) {running_=on;}
    double elapsed() const {return elapsed_;}
    Reading inspect(Id,Code) const;
    bool step(Id,Code,double dt);
    void update(double seconds);
    Analysis audit() const;
    bool valid(std::size_t basins) const;
    // Hydraulic tracer callbacks operate only on isolated laboratory aliquots.
    void carry(SiteId from,SiteId to,double fraction,bool immediate=false);
    void settle();
    void environment(const env::Hydrology&,double dt);
    double field_work() const {return field_j_;}
    double degraded() const {return degraded_;}
private:
    friend struct xy::persistence::SnapshotCodec;
    std::vector<Vessel> vessels_;
    Inventory added_;
    std::vector<Membrane> links_;
    std::map<SiteId,Inventory> sites_,pending_;
    std::vector<Id> active_;
    bool running_{};
    double elapsed_{},degraded_{},bath_j_{},field_j_{};
    bool can_add(Id,Code,double mol) const;
    void index(Id);
    void rebuild();
    bool react(Vessel&,Channel&,double seconds);
};
}
