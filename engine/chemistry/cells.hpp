#pragma once
#include "engine/chemistry/biochemistry.hpp"
#include "engine/environment/water.hpp"
#include <memory>

namespace xy::chemistry::cell {
using bio::Code;
using bio::Inventory;
inline constexpr Code sodium=Code(SpeciesId::sodium),chloride=Code(SpeciesId::chloride);
enum Route : unsigned { simple=1,facilitated=2,channel=4,pump=8,symport=16 };
enum class Source : unsigned char { synthetic,surface,pore };
enum class Structure : unsigned char { intact,strained,ruptured };
struct Solution {
    Inventory stock;
    double heat{}; // sensible J, relative to liquid water at melting
    double mol(Code key) const {return bio::amount(stock,key);}
    double volume() const; // m^3
    double concentration(Code key) const; // mol/m^3, numerically mM
    double kelvin() const;
    double charge() const;
    double mass() const;
    double osmolarity() const;
    double ph(double hydrolyzed=0) const;
    bool operator==(const Solution&) const=default;
};
struct Flux {
    double water{},urea{},facilitated{},ion{},primary{},secondary{},heat{},work{},dissipation{};
    bool operator==(const Flux&) const=default;
};
// Index order is part of the snapshot format. Rules are shared.
enum Pathway : unsigned { sugar, lactate_path, carbon, chain, synthase, leak,
    kinase, salvage, hexose, transaminate, amination, dipeptide, nucleotide,
    phospholipid, insert, exchange, demand, pathway_count };
constexpr unsigned bit(Pathway path) {return 1u<<path;}
constexpr unsigned energy_net=bit(sugar)|bit(lactate_path)|bit(carbon)|bit(chain)|bit(synthase)|
    bit(leak)|bit(kinase)|bit(salvage)|bit(exchange)|bit(demand);
constexpr unsigned all_paths=(1u<<pathway_count)-1;
struct PathInfo {
    std::string_view name;
    const bio::Rule* rule;
    double sites; // µmol/L of supplied sites at the initial volume
};
const PathInfo& pathway(unsigned);
enum class Stop : unsigned char { off, flowing, missing, equilibrium, conditions, gradient, catalyst };
struct Activity {
    double extent{},rate{},gibbs{};
    Code limiting{};
    Stop stop{};
    bool operator==(const Activity&) const=default;
};
struct Point {
    double time{};
    std::array<double,5> mm{};
    bool operator==(const Point&) const=default;
};
struct Metabolism {
    unsigned mask{};
    double capacity{},proton_in{},gas_in{},carbon_out{},lactate_out{},phosphate_in{},heat{},produced{},used{};
    std::array<Activity,pathway_count> flux{};
    bool recording{};
    unsigned cursor{};
    std::vector<Point> history;
    bool operator==(const Metabolism&) const=default;
};
struct Cell {
    Id id{},medium{};
    WorldMetres position{};
    std::uint64_t born{},broken{};
    Solution cytoplasm;
    double initial_volume{},lipid{},separated{},atp_used{},incorporated{},degraded{},electric_work{},dissipated{};
    unsigned routes{};
    double conductance=1; // dimensionless abundance of supplied transporters
    Structure state{};
    Flux flux;
    std::vector<Metabolism> network; // zero or one, absent for legacy cells
    unsigned cause{}; // 1 tension, 2 thermal, 3 acid/base, 4 material loss
};
struct Medium {
    WorldMetres position{};
    Source source{};
    env::Node basin{};
    env::Aliquot sample;
    Solution fluid;
    Inventory native,added,received,returned;
    bool connected{},isolated{};
    std::vector<Id> ids;
    double input_j{},external_j{};
    std::uint64_t next{};
    bool asleep{};
};
struct State {
    double radius{},area{},rest{},thickness{},pressure{},volume{},tension{},mass{},density{};
    double voltage{},nernst{},capacitance{},electric{},elastic{},osmotic{},ph{},temperature{},bulk_charge{};
    double stored() const {return electric+elastic;}
};
double proton_force(double voltage,double ph,double outside,double kelvin);
bool metabolize(Cell&,Solution& outside,const State&,double dt);
bool valid_network(const Cell&,double elapsed);
struct Audit {
    double kg{},mass_error{},element_error{},charge_error{},energy_error{},species_error{},input_j{},stored{},reaction{},thermal{};
    bool valid{};
};
class Lab {
public:
    static constexpr unsigned maximum=100000;
    Id bath(WorldMetres,double volume_pl,double kelvin,double salt_mm);
    Id sample(WorldMetres,const Grid&,env::Hydrology&,bool pores,double kg);
    Id create(Id medium,double radius_um,double salt_mm,double kelvin);
    // External additions are counterbalanced with Na+ or Cl- and logged.
    bool dose(Id cell,bool outside,Code,double mol);
    bool temperature(Id medium,double kelvin);
    bool configure(Id id,unsigned routes,double abundance);
    bool equip(Id);
    bool program(Id,unsigned mask,double capacity,bool record=false);
    Id experiment(WorldMetres,unsigned mode,Id share=0,bool record=true);
    bool connect(Id,bool);
    bool incorporate(Id id,double mol);
    bool move(Id id,Id destination,WorldMetres position);
    void parallelism(unsigned n);
    void adaptive(bool on);
    void run(bool value) {running_=value;}
    bool running() const {return running_;}
    bool scheduled() const {return running_ && !cells_.empty();}
    void update(double dt);
    void contact(env::Hydrology&,double dt,env::Atmosphere* air=nullptr);
    std::uint64_t steps() const {return steps_;}
    double elapsed() const {return elapsed_;}
    std::size_t size() const {return cells_.size();}
    const auto& cells() const {return cells_;}
    const auto& media() const {return media_;}
    const Cell* get(Id id) const {return id && id<=size()?&cells_[id-1]:nullptr;}
    const Medium* medium(Id id) const {return id && id<=media_.size()?&media_[id-1]:nullptr;}
    State read(Id) const;
    Audit audit() const;
    bool valid(const Grid&,const env::Hydrology&) const;
private:
    friend struct xy::persistence::SnapshotCodec;
    std::vector<Cell> cells_;
    std::vector<Medium> media_;
    std::uint64_t steps_{};
    double elapsed_{};
    bool running_{},adaptive_=true;
    unsigned threads_=4;
    std::shared_ptr<Workers> workers_;
    void advance(Medium&,double dt);
    void wake(Medium& m) {m.asleep=false;m.next=steps_;}
};
}
