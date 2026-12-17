#include "engine/simulation/simulation.hpp"

#include <algorithm>
#include <utility>

namespace xy {

Simulation::Simulation(PhysicalTerrain terrain, ClockConfig clock, PhysicalConstants constants,
                       const World* world, std::uint32_t thermal_period_ticks, env::Hydrology restored)
    : mechanics_(std::move(terrain), constants), constants_(constants), thermal_(world ? world : mechanics_.terrain().source()),
      air_(world ? world : mechanics_.terrain().source(),constants.gravity_m_s2),
      water_(restored.state().pools.empty() ? env::Hydrology(world ? world : mechanics_.terrain().source(),air_,constants.gravity_m_s2) : std::move(restored)),
      climate_(world ? world : mechanics_.terrain().source(),air_),
      biomes_(air_,water_,climate_,thermal_.planet()),
      thermal_period_(thermal_period_ticks ? thermal_period_ticks : clock.hz), clock_(clock),
      scheduler_({{"mechanics", 1, 0, {}, [this](std::uint64_t, double dt) { mechanics_.update(dt); }},
                  {"radiation", 1, 1, {"mechanics"}, [this](std::uint64_t tick, double) {
                      thermal_.solar_tick(tick, clock_.config().hz);
                  }},
                  {"thermal", thermal_period_, 2, {"radiation"},
                    [this](std::uint64_t, double dt) { thermal_.update(dt); }},
                  {"atmosphere", env::air_period * clock.hz, 3, {"radiation"},
                    [this](std::uint64_t tick, double dt) {
                        air_.update(dt,&thermal_,tick,clock_.config().hz);
                    }},
                  {"hydrology", env::water_period * clock.hz, 4, {"atmosphere"},
                    [this](std::uint64_t tick, double) {
                        water_.tick(tick,clock_.config().hz,air_,thermal_,
                            biochemistry_.running() && !biochemistry_.sites().empty()?&biochemistry_:nullptr);
                        if(cells_.scheduled()) cells_.contact(water_,env::water_period,&air_);
                    }},
                  {"climate",env::water_period*clock.hz,5,{"hydrology"},
                    [this](std::uint64_t tick,double) {
                        climate_.tick(tick,clock_.config().hz,air_,water_,thermal_);
                    }},
                  {"geochemistry",3600*clock.hz,6,{"climate"},
                    [this](std::uint64_t,double dt) {water_.geochemistry(dt,air_);}},
                  {"biomes",env::Biomes::period*clock.hz,7,{"climate"},
                    [this](std::uint64_t tick,double) {
                        biomes_.update(tick,air_,water_,climate_,thermal_.planet());
                    }},
                  {"chemistry", std::max(1u, clock.hz / 4), 2, {"mechanics"},
                    [this](std::uint64_t, double dt) { chemistry_.update(dt); if(biochemistry_.scheduled()) biochemistry_.update(dt);
                        if(cells_.scheduled()) cells_.update(dt); }}}),
      update_([this](std::uint64_t tick, double dt) {
          if(agenda_.first()<=tick) {
              agenda_.take(tick,due_);
              for(const auto& s:due_) water_.wake(s.region);
              if(listen_) listen_(due_);
          }
          scheduler_.run(tick, dt);
      }),
      next_([this](std::uint64_t now,std::uint64_t end) {
          if(!mechanics_.bodies().empty()) return now+1;
          // Radiation, contact, air, water, climate and vegetation are all
          // aligned on whole seconds. Never cross a custom thermal deadline.
          const auto hz=clock_.config().hz;
          auto delta=std::min({end-now,hz-now%hz,thermal_period_-now%thermal_period_});
          if(chemistry_.reacting() || biochemistry_.scheduled() || cells_.scheduled()) {
              const auto q=std::max(1u,hz/4);
              delta=std::min(delta,q-now%q);
          }
          return std::min(now+delta,agenda_.first());
      }) { thermal_.water_=&water_; thermal_.climate_=&climate_; thermal_.air_=&air_; }

bool Simulation::transfer_bio_heat(chemistry::Id id,ReservoirId reservoir,double q) {
    if(!biochemistry_.can_heat(id,q) || !thermal_.experiment().apply_energy(reservoir,-q)) return false;
    return biochemistry_.heat(id,q);
}

bool Simulation::transfer_chemical_heat(chemistry::Id vessel, ReservoirId thermal_vessel, double joules) {
    if (!chemistry_.can_heat(vessel, joules) || !thermal_.experiment().apply_energy(thermal_vessel, -joules))
        return false;
    return chemistry_.heat(vessel, joules);
}

void Simulation::record(BodyId id, Material material, double mass, MatterOperation operation) {
    constexpr std::size_t event_limit = 256;
    events_.push_back({clock_.state().ticks, id, material, mass, operation});
    if (events_.size() > event_limit) events_.pop_front();
}

std::optional<BodyId> Simulation::spawn(BodySpec spec) {
    const auto id = mechanics_.spawn(spec);
    if (id) {
        archived_.introduced_j += kinetic_energy(spec.mass_kg, spec.velocity_m_s) +
            constants_.potential(spec.mass_kg, spec.position_m.z);
        record(*id, spec.material, spec.mass_kg, MatterOperation::introduced);
    }
    return id;
}

bool Simulation::remove(BodyId id) {
    const auto* body = mechanics_.body(id);
    if (!body) return false;
    const auto snapshot = *body;
    if (!mechanics_.remove(id)) return false;
    const auto& state = snapshot.state;
    archived_.removed_j += kinetic_energy(state.mass_kg, state.velocity_m_s) +
        constants_.potential(state.mass_kg, state.position_m.z);
    archived_.work_j += snapshot.work_j;
    archived_.dissipated_j += snapshot.lost_j;
    record(id, state.material, state.mass_kg, MatterOperation::removed);
    return true;
}

void Simulation::reset_experiment() {
    while (!mechanics_.bodies().empty()) {
        remove(mechanics_.bodies().back().id);
    }
}

MechanicalBalance Simulation::mechanical_balance() const {
    auto result = archived_;
    for (const auto& body : mechanics_.bodies()) {
        const auto& state = body.state;
        result.kinetic_j += kinetic_energy(state.mass_kg, state.velocity_m_s);
        result.potential_j += constants_.potential(state.mass_kg, state.position_m.z);
        result.work_j += body.work_j;
        result.dissipated_j += body.lost_j;
    }
    return result;
}

}
