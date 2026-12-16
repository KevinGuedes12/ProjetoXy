#pragma once

#include "engine/simulation/simulation.hpp"

#include <mutex>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace xy {

namespace persistence { struct SimulationSnapshot; }

// Owns the wall-clock driver. Commands and reads see a single tick boundary.
struct Presentation {
    ClockReport clock;
    std::uint64_t bodies{},mutation{},water_epoch{},layer_epoch{};
    double limited{};
    env::Census counts{};
    std::uint64_t target{};
    unsigned hz{};
    solar::Planet planet;
    solar::Budget light;
    env::Biomes biomes;
    std::shared_ptr<const env::SurfaceWater> layer;
    std::string error;
};

class RealtimeSimulation {
public:
    explicit RealtimeSimulation(PhysicalTerrain terrain, ClockConfig config = {60, 64});
    explicit RealtimeSimulation(const World& world, ClockConfig config = {60, 64});
    RealtimeSimulation(const World& world, persistence::SimulationSnapshot snapshot);

    template<class Read> auto read(Read reader) const {
        auto lock=foreground();
        return reader(std::as_const(*simulation_));
    }

    template<class Command> auto command(Command execute) {
        auto lock=foreground();
        accumulate();
        ++mutation_;
        if constexpr(std::is_void_v<decltype(execute(*simulation_))>) {
            execute(*simulation_);
            publish();
        } else {
            auto result=execute(*simulation_);
            publish();
            return result;
        }
    }

    Presentation presentation() const;
    Presentation landscape();
    bool turbo(bool enabled,std::uint64_t until=0);
    bool run_until(std::uint64_t tick, unsigned rate);
    [[nodiscard]] std::string error() const;
    [[nodiscard]] std::pair<std::uint64_t, std::uint64_t> revision_token() const;
    [[nodiscard]] persistence::SimulationSnapshot capture(std::pair<std::uint64_t, std::uint64_t>& token);

private:
    RealtimeSimulation(std::unique_ptr<Simulation> simulation, std::uint64_t stop_at);
    using Clock = std::chrono::steady_clock;
    void accumulate();
    void fail(const std::exception& error);
    std::unique_lock<std::mutex> foreground() const {
        ++waiting_;
        std::unique_lock guard(mutex_);
        --waiting_;
        return guard;
    }
    void publish();
    mutable std::atomic<unsigned> waiting_{};
    std::atomic<bool> need_layer_{};
    mutable std::mutex display_mutex_;
    Presentation display_;
    mutable std::mutex mutex_;
    std::unique_ptr<Simulation> simulation_;
    Clock::time_point last_ = Clock::now();
    std::uint64_t stop_at_ = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t mutation_{};
    std::string error_;
    std::jthread worker_;
};

}
