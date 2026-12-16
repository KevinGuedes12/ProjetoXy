#pragma once

#include "engine/simulation/clock.hpp"

#include <string>
#include <vector>

namespace xy {

struct SystemRegistration {
    std::string name;
    std::uint32_t period;
    int priority;
    std::vector<std::string> dependencies;
    FixedClock::Callback update;
};

struct Timings {
    std::uint64_t calls{};
    double ms{};
};
class Scheduler {
public:
    explicit Scheduler(std::vector<SystemRegistration> systems);
    void profile(bool enabled) {profiling_=enabled; timings_.assign(ordered_.size(),{});}
    template<class F> void report(F visit) const {
        for(unsigned i=0;i<timings_.size();++i) visit(ordered_[i].name,timings_[i]);
    }
    void run(std::uint64_t tick, double step_seconds) const;

private:
    bool profiling_{};
    mutable std::vector<Timings> timings_;
    std::vector<SystemRegistration> ordered_;
};

}
