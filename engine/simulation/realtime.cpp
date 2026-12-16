#include "engine/simulation/realtime.hpp"
#include "engine/persistence/snapshot.hpp"

#include <exception>
#include <utility>

namespace xy {

RealtimeSimulation::RealtimeSimulation(PhysicalTerrain terrain, ClockConfig config)
    : RealtimeSimulation(std::make_unique<Simulation>(std::move(terrain), config),
                         std::numeric_limits<std::uint64_t>::max()) {}

RealtimeSimulation::RealtimeSimulation(const World& world, ClockConfig config)
    : RealtimeSimulation(std::make_unique<Simulation>(PhysicalTerrain(world), config, PhysicalConstants{}, &world),
                         std::numeric_limits<std::uint64_t>::max()) {}

RealtimeSimulation::RealtimeSimulation(const World& world, persistence::SimulationSnapshot snapshot)
    : RealtimeSimulation(persistence::SnapshotCodec::restore(world, std::move(snapshot)), snapshot.stop_at) {}

RealtimeSimulation::RealtimeSimulation(std::unique_ptr<Simulation> simulation, std::uint64_t stop_at)
    : simulation_(std::move(simulation)), stop_at_(stop_at) {
    publish();
    worker_=std::jthread([this](std::stop_token stop) {
        bool backlog = false;
        while (!stop.stop_requested()) {
            // Windows may round a 2 ms sleep to a full timer quantum. Yield between
            // bounded batches while simulated time is due, releasing the UI lock.
            if (backlog) std::this_thread::yield();
            else std::this_thread::sleep_for(std::chrono::milliseconds(2));
            backlog = false;
            if(waiting_) {backlog=true; continue;}
            std::lock_guard lock(mutex_);
            accumulate();
            if (!error_.empty()) continue;
            try {
                const auto processed=simulation_->process_due(stop_at_);
                const auto& time=simulation_->clock().state();
                backlog = time.mode==RunState::running && (time.turbo || time.pending>0);
                if (simulation_->clock().state().ticks >= stop_at_)
                    stop_at_ = std::numeric_limits<std::uint64_t>::max();
                if(processed || need_layer_) publish();
            } catch (const std::exception& error) {
                fail(error);
                publish();
            }
        }
    });
}

// Publish only completed tick boundaries. HUD and terrain never wait on a
// hydrology pass. A new immutable shoreline is requested only by the renderer.
void RealtimeSimulation::publish() {
    auto& s=*simulation_;
    auto& h=s.water();
    const auto layer=need_layer_.exchange(false) ? h.surface() : nullptr;
    const auto light=s.thermal().sunlight();
    std::lock_guard lock(display_mutex_);
    display_.clock=s.clock().report();
    display_.hz=s.clock().config().hz;
    display_.counts=h.census();
    display_.target=stop_at_==UINT64_MAX ? 0 : stop_at_;
    display_.bodies=s.mechanics().bodies().size();
    display_.mutation=mutation_;
    display_.limited=s.clock().throttled_seconds();
    display_.planet=s.thermal().planet();
    display_.light=light;
    display_.error=error_;
    display_.biomes=s.biomes();
    display_.water_epoch=h.visual_revision();
    if(layer) {
        display_.layer=layer;
        display_.layer_epoch=display_.water_epoch;
    }
}

Presentation RealtimeSimulation::presentation() const {
    std::lock_guard lock(display_mutex_);
    return display_;
}

Presentation RealtimeSimulation::landscape() {
    auto data=presentation();
    if(data.layer && data.layer_epoch==data.water_epoch) return data;
    need_layer_=true;
    if(!data.layer || data.clock.state.mode!=RunState::running) {
        auto lock=foreground();
        publish();
        return presentation();
    }
    return data;
}

void RealtimeSimulation::accumulate() {
    const auto now = Clock::now();
    if (error_.empty()) {
        try {
            simulation_->clock().accumulate_realtime(std::chrono::duration_cast<FixedClock::Interval>(now - last_),stop_at_);
        } catch (const std::exception& error) {
            fail(error);
        }
    }
    last_ = now;
}

void RealtimeSimulation::fail(const std::exception& error) {
    error_ = error.what();
    simulation_->clock().pause();
}

bool RealtimeSimulation::turbo(bool enabled,std::uint64_t until) {
    auto lock=foreground();
    accumulate();
    auto& c=simulation_->clock();
    if(!error_.empty() || (enabled && until && until<=c.state().ticks)) return false;
    stop_at_=enabled && until ? until : UINT64_MAX;
    c.turbo(enabled);
    ++mutation_;
    publish();
    return true;
}

bool RealtimeSimulation::run_until(std::uint64_t tick, unsigned rate) {
    auto lock=foreground();
    accumulate();
    auto& clock = simulation_->clock();
    if (!error_.empty() || tick <= clock.state().ticks || rate == 0 || !clock.set_rate(rate)) return false;
    clock.turbo(false);
    stop_at_ = tick;
    ++mutation_;
    clock.start();
    clock.resume();
    publish();
    return true;
}

std::pair<std::uint64_t, std::uint64_t> RealtimeSimulation::revision_token() const {
    auto visible=presentation();
    return {visible.clock.state.ticks,visible.mutation};
}

persistence::SimulationSnapshot RealtimeSimulation::capture(std::pair<std::uint64_t, std::uint64_t>& token) {
    auto lock=foreground();
    accumulate();
    auto snapshot = persistence::SnapshotCodec::capture(*simulation_);
    token = {snapshot.clock.ticks, mutation_};
    snapshot.stop_at = stop_at_;
    return snapshot;
}

std::string RealtimeSimulation::error() const {
    std::lock_guard lock(mutex_);
    return error_;
}

}
