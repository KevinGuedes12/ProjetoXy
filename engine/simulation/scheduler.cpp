#include "engine/simulation/scheduler.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_map>

namespace xy {

Scheduler::Scheduler(std::vector<SystemRegistration> systems) {
    std::unordered_map<std::string, std::size_t> indices;
    for (std::size_t i = 0; i < systems.size(); ++i) {
        const auto& system = systems[i];
        if (system.name.empty() || system.period == 0 || !system.update || !indices.emplace(system.name, i).second)
            throw std::invalid_argument("invalid or duplicate simulation system");
    }
    std::vector<std::vector<std::size_t>> dependencies(systems.size());
    for (std::size_t i = 0; i < systems.size(); ++i) {
        for (const auto& name : systems[i].dependencies) {
            const auto dependency = indices.find(name);
            if (dependency == indices.end() || systems[i].period % systems[dependency->second].period != 0)
                throw std::invalid_argument("missing or incompatible simulation dependency");
            dependencies[i].push_back(dependency->second);
        }
    }
    std::vector<bool> done(systems.size(), false);
    ordered_.reserve(systems.size());
    while (ordered_.size() < systems.size()) {
        auto next = systems.size();
        for (std::size_t i = 0; i < systems.size(); ++i) {
            if (done[i] || !std::all_of(dependencies[i].begin(), dependencies[i].end(),
                    [&](std::size_t dependency) { return done[dependency]; })) continue;
            if (next == systems.size() || systems[i].priority < systems[next].priority) next = i;
        }
        if (next == systems.size()) throw std::invalid_argument("cyclic simulation dependency");
        ordered_.push_back(std::move(systems[next]));
        done[next] = true;
    }
}

void Scheduler::run(std::uint64_t tick, double step_seconds) const {
    for (const auto& system : ordered_) {
        if(tick%system.period) continue;
        if(!profiling_) {
            system.update(tick,step_seconds*system.period);
            continue;
        }
        const auto start=std::chrono::steady_clock::now();
        system.update(tick,step_seconds*system.period);
        auto& costs=timings_[&system-ordered_.data()];
        costs.ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        ++costs.calls;
    }
}

}
