#pragma once
#include "engine/environment/air.hpp"
#include "engine/simulation/workers.hpp"
#include "engine/environment/soil.hpp"
#include "engine/chemistry/network.hpp"
#include "engine/world/terrain/world.hpp"

namespace xy::chemistry::bio {class Lab;}
namespace xy::env {
using Node = std::uint32_t;
using Ion = chemistry::SpeciesId;
inline constexpr unsigned water_period = 10;
struct Basin {
    Node column{}, start{}, cells{}, sink{};
    double area{}, bottom{}, top{}, mean{}, pore_kg{}, intake_kg_s{}, initial_kg{}, bulk_m3{};
    WaterKind kind{};
    double channel{}; // inset of the unresolved river cross-section below the terrain datum
};
struct Pass {
    Node a{}, b{};
    double sill{}, east{}, south{};
};
// A storage segment stays valid only between the same two shoreline
// elevations. No tolerance is used for crossing an elevation break.
struct StorageSegment {
    double lower{},upper{},sum{};
    Node cells{};
};
struct DrainageGraph {
    int width{};
    double rho{}, side{}, g{};
    std::vector<Node> owner;
    std::vector<Basin> basins;
    std::vector<SoilProfile> profiles;
    std::vector<std::vector<Node>> catchments;
    std::vector<Pass> links;
    std::vector<Node> ocean,marine;
    std::vector<std::array<PorousLayer,2>> layers;
    std::vector<float> beds;
    std::vector<double> prefix;
    std::array<unsigned,5> river_receivers{};
    Node index(CellCoord p) const { return owner.at(p.y*width+p.x); }
    double capacity(Node id,double stage) const;
    double flooded(Node id, double kg, double& level, StorageSegment* hint=nullptr) const;
};
struct Pool {
    double kg{}, j{}, soil{}, soil_j{}, east{}, south{}, evaporated{};
    bool operator==(const Pool&) const = default;
};
struct Cloud {
    double kg{}, j{}, rain{};
    bool operator==(const Cloud&) const = default;
};
inline constexpr unsigned lactate_slot=chemistry::species_slots;
struct Tracers {
    std::array<double,lactate_slot+1> mol{}, soil{};
    bool operator==(const Tracers&) const = default;
};
struct WaterReading {
    double level{}, area{}, depth{}, liquid{}, ice{}, k{}, saturation{}, mol{};
};
struct WaterBudget {
    long double initial{}, initial_j{}, input{}, input_j{}, solar_j{}, skin_j{}, air_j{};
    long double evap{}, condensed{}, rain{}, infiltration{}, moved{};
    std::uint64_t updates{}, last_tick{};
    bool operator==(const WaterBudget&) const = default;
};
struct WaterTotals {
    long double liquid{}, ice{}, vapor{}, cloud{}, soil{}, deep{}, experiments{}, energy{}, error{}, error_j{};
    long double natural() const {return liquid+ice+soil+deep+vapor+cloud;}
};
struct Aliquot {
    double kg{},j{};
    Salts salts{};
    bool operator==(const Aliquot&) const=default;
};
struct WaterState {
    Aliquot sampled;
    // Net mol from the basin into open samples, excluding initial sampling.
    // KH2PO4, CO2, O2, glucose and sodium lactate.
    std::array<double,5> exchanged{};
    double sampled_o2{};
    std::vector<Pool> pools;
    std::vector<Cloud> clouds;
    std::map<Node,Tracers> tracers;
    WaterBudget ledger;
    SoilState soil;
    bool operator==(const WaterState&) const = default;
};
// Immutable, derived from the canonical basin inventory for one render revision.
struct SurfaceWater {
    struct Stage {double level; bool initial,ice;};
    std::shared_ptr<const DrainageGraph> graph;
    std::vector<Stage> stages;
    SurfaceSample sample(CellCoord,SurfaceSample) const;
    bool frozen(CellCoord p) const {return stages[graph->index(p)].ice;}
};
enum class Activity : std::uint8_t { sleeping,stable,active,critical };
using Census=std::array<Node,4>;
class Hydrology {
public:
    Hydrology()=default;
    Hydrology(const World* w, const Atmosphere& a, double g);
    Hydrology(std::shared_ptr<const DrainageGraph> graph, WaterState state);
    const DrainageGraph& graph() const {return *graph_;}
    std::shared_ptr<const SurfaceWater> surface() const;
    std::uint64_t visual_revision() const {return visual_revision_;}
    const WaterState& state() const {return data_;}
    const Pool& at(Node i) const {return data_.pools.at(i);}
    const WaterBudget& ledger() const {return data_.ledger;}
    WaterReading read(Node i) const;
    WaterTotals totals(const Atmosphere&,const Thermodynamics* = nullptr,const chemistry::Network* = nullptr) const;
    bool add(Node i, double kg, double k);
    void aerate(Node,Atmosphere&,double dt);
    double exchange_sample(Node,bool pores,unsigned species,double mol);
    double contact_sample(Node,bool pores,double joules);
    bool sample(Node,bool pores,double kg,Aliquot&,Tracers&);
    bool heat(Node i, double j);
    bool salt(Node i, double mol);
    bool dissolve(Node i, chemistry::Network&, chemistry::Id, Ion, double mol);
    bool pour(Node i, ThermalNetwork&, ReservoirId, double kg);
    void step(double dt,Atmosphere& air,Thermodynamics* terrain=nullptr,double time_s=0,chemistry::bio::Lab* lab=nullptr);
    void tick(std::uint64_t tick,unsigned hz, Atmosphere&,Thermodynamics&,chemistry::bio::Lab* lab=nullptr);
    void project(const World&, ThermalRegion&) const;
    void migrate(const World&,Thermodynamics::Regions&);
    bool add_salt(Node i,Salt salt,double mol);
    SoilView soil(Node i) const;
    SoilView regional_soil(Node column) const;
    static bool valid_soil(const DrainageGraph&,const WaterState&);
    std::array<double,4> profile_ms{};
    Activity activity(Node i) const {return states_.at(i);}
    const Census& census() const {return counts_;}
    void rebuild_activity();
    void wake(Node);
    void parallelism(unsigned n) {workers_.reset(); threads_=std::clamp(n,1u,4u);}
    void full_scan(bool value) {full_scan_=value;}
    std::uint64_t processed_links() const {return processed_;}
    std::uint64_t considered_links() const {return considered_;}
    std::uint64_t marine_links() const {return marine_count_;}
    void geochemistry(double seconds,Atmosphere&);
    Mixture dissolved_gases() const;
    void balance_sea(chemistry::bio::Lab* lab=nullptr);
    double soil_ms() const {return soil_ms_;}
    double ms() const {return ms_;}
    static bool valid(const DrainageGraph&,const WaterState&);
private:
    friend struct xy::persistence::SnapshotCodec;
    std::shared_ptr<const DrainageGraph> graph_;
    WaterState data_;
    std::uint64_t visual_revision_{};
    mutable std::shared_ptr<const SurfaceWater> surface_;
    void invalidate() {surface_.reset(); ++visual_revision_;}
    Activity classify(Node i) const;
    std::vector<Activity> states_;
    Census counts_{};
    std::vector<double> shifts_;
    std::vector<StorageSegment> curves_;
    std::vector<std::uint8_t> dirty_;
    unsigned threads_=4;
    std::shared_ptr<Workers> workers_;
    template<class F> void ranges(unsigned count,F&& job) {
        if(threads_==1 || count<1024) return job(0,count);
        if(!workers_ || !workers_.unique()) workers_=std::make_shared<Workers>(threads_);
        workers_->run(count,job);
    }
    struct Local {
        double level{},area{},liquid{},h{},out{},mass{},heat{},active{},shift{},donor{},receiver{},infiltration{};
    };
    struct Weather {
        double rain{},rain_j{},partial{},k{},energy{},vapor{},wind{};
        double evap{},soil_evap{},drained{},leached{},solar{},column_area{};
    };
    std::vector<Local> scratch_;
    std::vector<double> flux_,previous_;
    std::vector<Node> flowing_,front_,offset_,incident_,open_end_;
    // Two directed masks. A bit changes only on liquid appearance/loss or
    // when the head crosses the next lip in that basin's sorted index.
    std::vector<std::array<std::uint64_t,2>> open_;
    bool full_scan_{};
    std::uint64_t processed_{},considered_{},marine_count_{};
    void frontier();
    struct Sea {Node parent{},next{};double level{},area{},delta{},threshold{},upper{};};
    std::vector<Sea> sea_;
    std::vector<Node> donors_,receivers_;
    std::vector<std::array<double,2>> proposals_;
    std::vector<Weather> weather_;
    std::map<Node,Tracers> changes_;
    double ms_{},soil_ms_{};
    struct SoilMove {Salts salt{}; Five sediment{};};
    std::vector<SoilMove> soil_move_;
    void pores(Node i,double dt,Weather&,const AirColumn&);
    void ground(double dt);
    void erode(Node,double dt,double out);
    SoilView combined(std::span<const Node>) const;
    void transport(double dt,chemistry::bio::Lab* lab);
    void exchange(double dt,Atmosphere&,Thermodynamics*,double);
};
}
