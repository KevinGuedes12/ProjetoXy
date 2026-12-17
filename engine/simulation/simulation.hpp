#pragma once

#include "engine/chemistry/cells.hpp"
#include "engine/physics/mechanics.hpp"
#include "engine/environment/biomes.hpp"
#include "engine/simulation/scheduler.hpp"
#include "engine/simulation/events.hpp"

#include <deque>

namespace xy {

namespace persistence { struct SnapshotCodec; }

enum class MatterOperation { introduced, removed };
struct MatterEvent {
    std::uint64_t tick;
    BodyId body;
    Material material;
    double mass_kg;
    MatterOperation operation;
};

struct MechanicalBalance {
    long double kinetic_j{}, potential_j{}, introduced_j{}, removed_j{}, work_j{}, dissipated_j{};
    [[nodiscard]] long double residual() const {
        return kinetic_j + potential_j - (introduced_j - removed_j + work_j - dissipated_j);
    }
};

class Simulation {
public:
    explicit Simulation(PhysicalTerrain terrain, ClockConfig clock = {}, PhysicalConstants constants = {},
                        const World* world = nullptr, std::uint32_t thermal_period_ticks = 0,
                        env::Hydrology restored = {});
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    std::uint64_t schedule(std::uint64_t tick,env::Node region,unsigned priority=0,
                           unsigned topic=0,std::uint64_t subject=0) {
        return tick>clock_.state().ticks && region<water_.state().pools.size() ?
            agenda_.add(tick,region,priority,topic,subject) : 0;
    }
    bool cancel(std::uint64_t id) {return agenda_.cancel(id);}
    bool reschedule(std::uint64_t id,std::uint64_t tick,unsigned priority) {
        return tick>clock_.state().ticks && agenda_.move(id,tick,priority);
    }
    Pending pending_signals() const {return agenda_.snapshot();}
    void listen(std::function<void(std::span<const Signal>)> hook) {listen_=std::move(hook);}
    void profile(bool on){scheduler_.profile(on);}
    const Scheduler& scheduler() const {return scheduler_;}
    bool step() { return clock_.step(update_); }
    std::uint32_t advance(FixedClock::Interval elapsed,
                          std::uint64_t stop_at = std::numeric_limits<std::uint64_t>::max()) {
        clock_.accumulate(elapsed);
        return process_due(stop_at);
    }
    std::uint32_t process_due(std::uint64_t stop_at) { return clock_.process_due(update_, stop_at, next_); }
    [[nodiscard]] FixedClock& clock() { return clock_; }
    [[nodiscard]] const FixedClock& clock() const { return clock_; }
    [[nodiscard]] const Mechanics& mechanics() const { return mechanics_; }
    const env::Biomes& biomes() const {return biomes_;}
    const env::Climate& climate() const {return climate_;}
    env::Hydrology& water() {return water_;}
    const env::Hydrology& water() const {return water_;}
    env::Atmosphere& air() { return air_; }
    const env::Atmosphere& air() const { return air_; }
    [[nodiscard]] Thermodynamics& thermal() { return thermal_; }
    [[nodiscard]] const Thermodynamics& thermal() const { return thermal_; }
    [[nodiscard]] chemistry::Network& chemistry() { return chemistry_; }
    [[nodiscard]] const chemistry::Network& chemistry() const { return chemistry_; }
    chemistry::bio::Lab& biochemistry() { return biochemistry_; }
    const chemistry::bio::Lab& biochemistry() const { return biochemistry_; }
    chemistry::cell::Lab& cells() {return cells_;}
    const chemistry::cell::Lab& cells() const {return cells_;}
    bool transfer_bio_heat(chemistry::Id, ReservoirId, double);
    bool transfer_chemical_heat(chemistry::Id vessel, ReservoirId thermal_vessel, double joules_to_chemistry);
    [[nodiscard]] MechanicalBalance mechanical_balance() const;
    [[nodiscard]] const std::deque<MatterEvent>& events() const { return events_; }
    [[nodiscard]] std::optional<BodyId> spawn(BodySpec spec);
    bool remove(BodyId id);
    bool apply_force(BodyId id, Vec3 force) { return mechanics_.apply_force(id, force); }
    void reset_experiment();

private:
    friend struct persistence::SnapshotCodec;
    void record(BodyId id, Material material, double mass, MatterOperation operation);
    Mechanics mechanics_;
    PhysicalConstants constants_;
    Thermodynamics thermal_;
    env::Atmosphere air_;
    env::Hydrology water_;
    env::Climate climate_;
    env::Biomes biomes_;
    chemistry::Network chemistry_;
    chemistry::bio::Lab biochemistry_;
    chemistry::cell::Lab cells_;
    MechanicalBalance archived_;
    std::uint32_t thermal_period_;
    FixedClock clock_;
    Scheduler scheduler_;
    Agenda agenda_;
    std::vector<Signal> due_;
    std::function<void(std::span<const Signal>)> listen_;
    FixedClock::Callback update_;
    FixedClock::Next next_;
    std::deque<MatterEvent> events_;
};

}
