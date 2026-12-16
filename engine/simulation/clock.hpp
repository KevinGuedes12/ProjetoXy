#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>

namespace xy {

enum class RunState { stopped, paused, running };

struct ClockConfig {
    std::uint32_t hz = 60;
    std::uint32_t max_ticks_per_update = 16;
};

struct ClockState {
    static constexpr unsigned version = 1;
    std::uint64_t ticks{}, pending{}, fraction{};
    RunState mode = RunState::stopped;
    unsigned rate = 1;
    unsigned base = 60;
    bool turbo{};
    bool operator==(const ClockState&) const = default;
};

struct ClockReport {
    ClockState state;
    double simulated_s{}, real_s{}, ticks_per_second{}, effective_rate{}, processing_ms_per_tick{};
    bool overloaded{};
};

class FixedClock {
public:
    using Interval = std::chrono::nanoseconds;
    using Callback = std::function<void(std::uint64_t, double)>;
    static constexpr std::uint64_t units_per_tick = 1'000'000'000;

    explicit FixedClock(ClockConfig config = {}, ClockState state = {});
    bool start();
    bool pause();
    bool resume();
    bool set_rate(unsigned rate);
    void turbo(bool value) { if(value!=state_.turbo) {state_.turbo=value; reset_rate_sample();} }
    bool set_base(unsigned scale);
    bool step(const Callback& run);
    void accumulate(Interval elapsed) { admit(elapsed,1); }
    // Real-time only. Regulate the input rate before scheduling any ticks.
    void accumulate_realtime(Interval elapsed,std::uint64_t target=UINT64_MAX);
    double throttled_seconds() const {return throttled_s_;}
    using Next=std::function<std::uint64_t(std::uint64_t,std::uint64_t)>;
    std::uint32_t process_due(const Callback& run, std::uint64_t stop_at,const Next& next={});
    std::uint32_t advance(Interval elapsed, const Callback& run,
                          std::uint64_t stop_at = std::numeric_limits<std::uint64_t>::max());
    [[nodiscard]] ClockReport report() const;
    [[nodiscard]] double delta() const { return 1.0 / config_.hz; }
    [[nodiscard]] const ClockState& state() const { return state_; }
    [[nodiscard]] ClockConfig config() const { return config_; }

private:
    void tick(const Callback& run);
    void reset_rate_sample();
    void admit(Interval elapsed,unsigned scale);
    ClockConfig config_;
    ClockState state_;
    double throttled_s_{}, real_s_{}, sample_s_{}, ticks_per_second_{}, tick_ms_{};
    std::uint64_t sample_ticks_{};
};

}
