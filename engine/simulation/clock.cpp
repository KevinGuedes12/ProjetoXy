#include "engine/simulation/clock.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace xy {
namespace {
bool supported_rate(unsigned rate) { return rate == 1 || rate == 2 || rate == 4 || rate == 5 || rate == 10 || rate == 50 || rate == 100; }
}

FixedClock::FixedClock(ClockConfig config, ClockState state) : config_(config), state_(state) {
    if (config.hz < 1 || config.hz > 240 || config.max_ticks_per_update == 0 ||
        !state.base || state.base>3600 || !supported_rate(state.rate) || state.fraction >= units_per_tick ||
        (state.mode != RunState::stopped && state.mode != RunState::paused && state.mode != RunState::running))
        throw std::invalid_argument("invalid fixed clock configuration or state");
}

void FixedClock::reset_rate_sample() {
    sample_s_ = 0;
    sample_ticks_ = 0;
    ticks_per_second_ = 0;
}

bool FixedClock::start() {
    if (state_.mode != RunState::stopped) return false;
    state_.mode = RunState::running;
    reset_rate_sample();
    return true;
}

bool FixedClock::pause() {
    if (state_.mode == RunState::paused) return false;
    state_.mode = RunState::paused;
    reset_rate_sample();
    return true;
}

bool FixedClock::resume() {
    if (state_.mode != RunState::paused) return false;
    state_.mode = RunState::running;
    reset_rate_sample();
    return true;
}

bool FixedClock::set_base(unsigned scale) {
    if(!scale || scale>3600) return false;
    if(state_.base!=scale) {state_.base=scale; reset_rate_sample();}
    return true;
}

bool FixedClock::set_rate(unsigned rate) {
    if (rate == 0) { pause(); return true; }
    if (!supported_rate(rate)) return false;
    if (state_.rate != rate) {
        state_.rate = rate;
        reset_rate_sample();
    }
    return true;
}

void FixedClock::tick(const Callback& run) {
    if (state_.ticks == std::numeric_limits<std::uint64_t>::max())
        throw std::overflow_error("tick counter exhausted");
    run(state_.ticks + 1, delta());
    ++state_.ticks;
}

bool FixedClock::step(const Callback& run) {
    if (state_.mode == RunState::running) return false;
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    tick(run);
    tick_ms_ = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    state_.mode = RunState::paused;
    return true;
}

std::uint32_t FixedClock::advance(Interval elapsed, const Callback& run, std::uint64_t stop_at) {
    accumulate(elapsed);
    return process_due(run, stop_at);
}

void FixedClock::accumulate_realtime(Interval elapsed,std::uint64_t target) {
    if(state_.turbo && state_.mode==RunState::running) {
        if(elapsed<Interval::zero()) throw std::invalid_argument("negative clock interval");
        const double dt=std::chrono::duration<double>(elapsed).count();
        real_s_+=dt; sample_s_+=dt;
        return;
    }
    if (state_.mode == RunState::running && elapsed.count()>0) {
        // Bound the lead to one water interval. Preserve prior debt and the
        // sub-tick fraction even after a stall, a rate change or a restore.
        const auto limit=std::min(std::uint64_t(config_.hz)*10,target>state_.ticks ? target-state_.ticks : 0);
        const auto room=limit-std::min(limit,state_.pending);
        const auto factor=std::uint64_t(config_.hz)*state_.rate*state_.base;
        const auto ns=room ? (room*units_per_tick-state_.fraction+factor-1)/factor : 0;
        const auto admitted=std::min(elapsed,Interval(ns));
        const double blocked=std::chrono::duration<double>(elapsed-admitted).count();
        throttled_s_+=blocked;
        real_s_+=blocked;
        sample_s_+=blocked;
        elapsed=admitted;
    }
    admit(elapsed,state_.base);
}

void FixedClock::admit(Interval elapsed,unsigned scale) {
    if (elapsed < Interval::zero()) throw std::invalid_argument("negative clock interval");
    const double seconds = std::chrono::duration<double>(elapsed).count();
    real_s_ += seconds;
    if (state_.mode != RunState::running) return;

    const auto ns = static_cast<std::uint64_t>(elapsed.count());
    const auto factor = static_cast<std::uint64_t>(config_.hz) * state_.rate * scale;
    const auto fraction = (ns % units_per_tick) * factor + state_.fraction;
    const auto added = (ns / units_per_tick) * factor + fraction / units_per_tick;
    if (added > std::numeric_limits<std::uint64_t>::max() - state_.pending)
        throw std::overflow_error("pending ticks exhausted");
    state_.pending += added;
    state_.fraction = fraction % units_per_tick;
    sample_s_ += seconds;
}

std::uint32_t FixedClock::process_due(const Callback& run, std::uint64_t stop_at,const Next& next) {
    if (state_.mode != RunState::running) return 0;
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto budget = stop_at > state_.ticks ? stop_at - state_.ticks : 0;
    // Turbo admits only the work this batch will finish. A pre-existing
    // real-time backlog is consumed first, never erased on mode switches.
    const auto count = static_cast<std::uint32_t>(state_.turbo ?
        std::min(budget,std::uint64_t(config_.max_ticks_per_update)) :
        std::min({state_.pending, std::uint64_t{config_.max_ticks_per_update}, budget}));
    const auto end=state_.ticks+count;
    while(state_.ticks<end) {
        const auto target=next ? next(state_.ticks,end) : state_.ticks+1;
        if(target<=state_.ticks || target>end) throw std::logic_error("invalid schedule");
        run(target,delta());
        state_.pending-=std::min(state_.pending,target-state_.ticks);
        state_.ticks=target;
    }
    if (count != 0) tick_ms_ = std::chrono::duration<double, std::milli>(Clock::now() - start).count() / count;
    sample_ticks_ += count;
    if (sample_s_ >= 0.5) {
        ticks_per_second_ = sample_ticks_ / sample_s_;
        sample_s_ = 0;
        sample_ticks_ = 0;
    }
    if (state_.ticks >= stop_at) pause();
    return count;
}

ClockReport FixedClock::report() const {
    return {state_, state_.ticks * delta(), real_s_, ticks_per_second_, ticks_per_second_ / config_.hz,
            tick_ms_, state_.mode == RunState::running && state_.pending > 0};
}

}
