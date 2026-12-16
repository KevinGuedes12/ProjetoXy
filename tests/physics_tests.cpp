#include "engine/simulation/realtime.hpp"
#include "engine/world/terrain/world.hpp"

#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace std::chrono_literals;

namespace xy {
namespace {

constexpr double dt = 1.0 / 60.0;

PhysicalTerrain plane(double incline = 0, bool water = false) {
    return PhysicalTerrain({1000, 1000}, [=](WorldMetres p) {
        return TerrainPoint{incline * p.x, {incline, 0}, Material::rock, water};
    });
}

BodySpec body_at(double height, Vec3 velocity = {}, double restitution = 0) {
    return {Material::granite, 10, {50, 50, height}, velocity, restitution};
}

TEST(FixedClock, ModesAndFixedDelta) {
    FixedClock clock;
    std::uint64_t last_tick = 0;
    const auto run = [&](std::uint64_t tick, double seconds) {
        EXPECT_DOUBLE_EQ(seconds, dt);
        EXPECT_EQ(tick, ++last_tick);
    };
    EXPECT_EQ(clock.state().mode, RunState::stopped);
    EXPECT_EQ(clock.advance(1s, run), 0);
    ASSERT_TRUE(clock.start());
    EXPECT_EQ(clock.advance(50ms, run), 3);
    ASSERT_TRUE(clock.pause());
    const auto paused = clock.state();
    EXPECT_EQ(clock.advance(5s, run), 0);
    EXPECT_EQ(clock.state(), paused);
    ASSERT_TRUE(clock.step(run));
    EXPECT_DOUBLE_EQ(clock.report().simulated_s, 4.0 / 60);
    ASSERT_TRUE(clock.resume());
    EXPECT_FALSE(clock.step(run));
    EXPECT_TRUE(clock.set_rate(2));
    EXPECT_EQ(clock.advance(50ms, run), 6);
    EXPECT_TRUE(clock.set_rate(0));
    EXPECT_EQ(clock.advance(1s, run), 0);
    EXPECT_FALSE(clock.set_rate(3));
    EXPECT_NEAR(clock.report().real_s, 7.1, 1e-12);
}

TEST(FixedClock, OverloadPreservesBacklogAndState) {
    const auto no_op = [](std::uint64_t, double) {};
    FixedClock first({60, 4});
    ASSERT_TRUE(first.start());
    EXPECT_EQ(first.advance(501ms, no_op), 4);
    EXPECT_EQ(first.state().pending, 26);
    EXPECT_TRUE(first.report().overloaded);
    EXPECT_DOUBLE_EQ(first.report().ticks_per_second, 4 / 0.501);
    const auto state = first.state();
    EXPECT_EQ(state.fraction, 60'000'000);
    FixedClock restored({60, 4}, state);
    for (int i = 0; i < 7; ++i) {
        EXPECT_EQ(first.advance(0ns, no_op), restored.advance(0ns, no_op));
    }
    EXPECT_EQ(first.state(), restored.state());
    EXPECT_EQ(first.state().ticks, 30);
    EXPECT_FALSE(first.report().overloaded);
    EXPECT_THROW(first.advance(-1ns, no_op), std::invalid_argument);
    EXPECT_THROW(FixedClock(ClockConfig{241, 16}), std::invalid_argument);
}

TEST(Scheduler, FrequencyDependenciesPriorityAndStableTies) {
    std::string order;
    auto run = [&](char name, double expected) {
        return [&, name, expected](std::uint64_t, double step) {
            EXPECT_DOUBLE_EQ(step, expected);
            order += name;
        };
    };
    const Scheduler scheduler({{"slow", 2, -5, {"physics"}, run('s', 2 * dt)},
                                {"physics", 1, 1, {}, run('p', dt)},
                                {"first", 1, 0, {}, run('f', dt)},
                                {"second", 1, 0, {}, run('t', dt)}});
    scheduler.run(1, dt);
    scheduler.run(2, dt);
    EXPECT_EQ(order, "ftpftps");
    EXPECT_THROW(Scheduler({{"a", 1, 0, {"b"}, run('a', dt)}}), std::invalid_argument);
    EXPECT_THROW(Scheduler({{"a", 1, 0, {"b"}, run('a', dt)}, {"b", 2, 0, {}, run('b', dt)}}),
                 std::invalid_argument);
    EXPECT_THROW(Scheduler({{"a", 1, 0, {"b"}, run('a', dt)}, {"b", 1, 0, {"a"}, run('b', dt)}}),
                 std::invalid_argument);
}

TEST(PhysicalMath, KnownResultsAndVectorDegeneracy) {
    const PhysicalConstants constants;
    EXPECT_EQ(force_from_acceleration(10, {5, 0, 0}), (Vec3{50, 0, 0}));
    EXPECT_DOUBLE_EQ(constants.weight(1), 9.81);
    EXPECT_DOUBLE_EQ(constants.weight(10), 98.1);
    EXPECT_DOUBLE_EQ(constants.weight(80), 784.8);
    EXPECT_DOUBLE_EQ(constants.weight(1000), 9810.0);
    EXPECT_DOUBLE_EQ(kinetic_energy(10, {3, 4, 0}), 125);
    EXPECT_DOUBLE_EQ(constants.potential(10, 20), 1962);
    EXPECT_DOUBLE_EQ(constants.potential(10, -20), -1962);
    EXPECT_DOUBLE_EQ(constants.potential_difference(10, -25, -5), 1962);
    EXPECT_DOUBLE_EQ(magnitude(linear_momentum(10, {3, 4, 0})), 50);
    EXPECT_DOUBLE_EQ(distance({1, 2, 3}, {4, 6, 3}), 5);
    EXPECT_EQ(normalized({}), Vec3{});
    EXPECT_EQ(normalized({0, 0, 7}), (Vec3{0, 0, 1}));
    EXPECT_EQ(projection({3, 4, 5}, {0, 0, 1}), (Vec3{0, 0, 5}));
    EXPECT_FALSE(finite({std::numeric_limits<double>::infinity(), 0, 0}));
}

TEST(PhysicalTerrain, InterpolatesAcrossChunksAndKeepsOriginalSurface) {
    WorldConfig config;
    config.grid = {64, 64, 32, 10};
    config.seed = 17;
    const World world(config);
    const PhysicalTerrain terrain(world);
    const auto cell = CellCoord{32, 32};
    const auto before = world.matter_at(cell);
    ASSERT_TRUE(before);
    const auto sample = terrain.query({320, 320});
    ASSERT_TRUE(sample);
    const double a = *world.altitude_at({31, 31}), b = *world.altitude_at({32, 31});
    const double c = *world.altitude_at({31, 32}), d = *world.altitude_at({32, 32});
    EXPECT_DOUBLE_EQ(sample->altitude, (a + b + c + d) * 0.25);
    EXPECT_NEAR(sample->gradient.x, (b - a + d - c) / 20, 1e-12);
    EXPECT_NEAR(sample->gradient.y, (c - a + d - b) / 20, 1e-12);
    EXPECT_NEAR(magnitude(sample->normal()), 1.0, 1e-12);
    EXPECT_DOUBLE_EQ(terrain.query({0, 0})->altitude, *world.altitude_at({0, 0}));
    EXPECT_DOUBLE_EQ(terrain.query(terrain.clamp({640, 640}))->altitude, *world.altitude_at({63, 63}));
    EXPECT_FALSE(terrain.query({640, 640}));
    EXPECT_FALSE(terrain.query({-1, 0}));
    EXPECT_EQ(sample->material, world.surface_at(cell)->material);
    EXPECT_EQ(sample->water, world.surface_at(cell)->water != WaterKind::dry);
    EXPECT_DOUBLE_EQ(world.matter_at(cell)->geology.surface_m, before->geology.surface_m);
}

TEST(Mechanics, FreeFallConvergenceAndEnergyError) {
    const auto fall = [](unsigned hz) {
        Simulation sim(plane(), {hz, 16});
        const auto id = *sim.spawn(body_at(100));
        for (unsigned i = 0; i < 2 * hz; ++i) sim.step();
        return *sim.mechanics().inspect(id);
    };
    const auto standard = fall(60);
    const auto fine = fall(120);
    EXPECT_NEAR(standard.body.state.velocity_m_s.z, -19.62, 1e-11);
    EXPECT_NEAR(standard.body.state.position_m.z, 80.2165, 1e-11);
    EXPECT_NEAR(fine.body.state.position_m.z, 80.29825, 1e-11);
    EXPECT_NEAR(std::abs(80.38 - standard.body.state.position_m.z),
                2 * std::abs(80.38 - fine.body.state.position_m.z), 1e-11);
    EXPECT_NEAR(9810 - standard.mechanical_j, 16.03935, 1e-8);
    EXPECT_NEAR(9810 - fine.mechanical_j, 8.019675, 1e-8);
    EXPECT_EQ(standard.body.contact, Contact::air);
    EXPECT_DOUBLE_EQ(standard.body.lost_j, 0);
}

TEST(Mechanics, InertiaAndForcePairAndAccumulator) {
    Mechanics mechanics(plane(), {0, 0});
    const auto a = *mechanics.spawn(body_at(100, {3, 4, 0}));
    const auto b = *mechanics.spawn(body_at(100));
    mechanics.update(1);
    EXPECT_EQ(mechanics.inspect(a)->body.state.position_m, (Vec3{53, 54, 100}));
    EXPECT_TRUE(mechanics.apply_pair(a, b, {40, 0, 0}));
    EXPECT_TRUE(mechanics.apply_force(a, {10, 0, 0}));
    EXPECT_EQ(mechanics.inspect(a)->body.pending_force, (Vec3{50, 0, 0}));
    mechanics.update(1);
    EXPECT_EQ(mechanics.inspect(a)->body.acceleration, (Vec3{5, 0, 0}));
    EXPECT_EQ(mechanics.inspect(b)->body.net_force, (Vec3{-40, 0, 0}));
    EXPECT_EQ(mechanics.inspect(a)->body.pending_force, Vec3{});
    mechanics.update(1);
    EXPECT_EQ(mechanics.inspect(a)->body.state.velocity_m_s, (Vec3{8, 4, 0}));
    EXPECT_EQ(mechanics.inspect(a)->body.acceleration, Vec3{});
    EXPECT_FALSE(mechanics.apply_pair(a, b + 1, {1, 0, 0}));
}

TEST(Mechanics, StaticAndKineticFrictionAndContactOnSlope) {
    Mechanics gentle(plane(0.4));
    const auto stable = *gentle.spawn(body_at(20));
    for (int i = 0; i < 120; ++i) gentle.update(dt);
    EXPECT_EQ(gentle.inspect(stable)->body.contact, Contact::resting);
    EXPECT_EQ(gentle.inspect(stable)->body.state.position_m, (Vec3{50, 50, 20}));

    Mechanics steep(plane(0.8));
    const auto slider = *steep.spawn(body_at(40));
    for (int i = 0; i < 120; ++i) steep.update(dt);
    const auto sliding = *steep.inspect(slider);
    EXPECT_EQ(sliding.body.contact, Contact::sliding);
    EXPECT_LT(sliding.body.state.velocity_m_s.x, 0);
    EXPECT_NEAR(sliding.body.state.position_m.z, sliding.terrain.altitude, 1e-9);
    EXPECT_GT(sliding.body.lost_j, 0);
    EXPECT_LT(sliding.mechanical_j, 3924);

    Mechanics flat(plane());
    const auto stopping = *flat.spawn(body_at(0, {1, 0, 0}));
    for (int i = 0; i < 100; ++i) {
        flat.update(dt);
        const auto state = *flat.inspect(stopping);
        EXPECT_GE(state.body.state.velocity_m_s.x, 0);
        EXPECT_DOUBLE_EQ(state.body.state.position_m.z, 0);
    }
    EXPECT_DOUBLE_EQ(flat.inspect(stopping)->body.lost_j, 5);
    EXPECT_EQ(flat.inspect(stopping)->body.contact, Contact::resting);
}

TEST(Mechanics, RestitutionWaterAndClosedBoundaries) {
    Mechanics mechanics(plane(0, true));
    const auto bounce = *mechanics.spawn(body_at(0.08, {0, 0, -6}, 0.5));
    const auto initial = mechanics.inspect(bounce)->mechanical_j;
    mechanics.update(dt);
    auto result = *mechanics.inspect(bounce);
    EXPECT_TRUE(result.terrain.water);
    EXPECT_EQ(result.body.contact, Contact::impact);
    EXPECT_DOUBLE_EQ(result.body.state.position_m.z, 0);
    EXPECT_NEAR(result.body.state.velocity_m_s.z, 3.08175, 1e-10);
    EXPECT_LT(result.mechanical_j, initial);
    EXPECT_GT(result.body.lost_j, 0);
    for (int i = 0; i < 240; ++i) mechanics.update(dt);
    result = *mechanics.inspect(bounce);
    EXPECT_EQ(result.body.contact, Contact::resting);
    EXPECT_DOUBLE_EQ(result.body.state.position_m.z, 0);

    auto spec = body_at(5, {-100, 100, 0});
    spec.position_m = {0.1, 999.9, 5};
    const auto wall = *mechanics.spawn(spec);
    mechanics.update(dt);
    result = *mechanics.inspect(wall);
    EXPECT_TRUE(result.body.wall);
    EXPECT_DOUBLE_EQ(result.body.state.position_m.x, 0);
    EXPECT_LT(result.body.state.position_m.y, 1000);
    EXPECT_DOUBLE_EQ(result.body.state.velocity_m_s.x, 0);
    EXPECT_DOUBLE_EQ(result.body.state.velocity_m_s.y, 0);
    EXPECT_GT(result.body.lost_j, 0);
}

TEST(Mechanics, InvalidValuesKeepStateFinite) {
    Mechanics mechanics(plane());
    const auto inf = std::numeric_limits<double>::infinity();
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    auto spec = body_at(100);
    for (const double invalid : {0.0, -1.0, inf, nan}) {
        spec.mass_kg = invalid;
        EXPECT_FALSE(mechanics.spawn(spec));
    }
    spec.mass_kg = 10;
    spec.material = Material::water;
    EXPECT_FALSE(mechanics.spawn(spec));
    const auto id = *mechanics.spawn(body_at(100));
    EXPECT_FALSE(mechanics.apply_force(id, {inf, 0, 0}));
    ASSERT_TRUE(mechanics.apply_force(id, {1e308, 0, 0}));
    mechanics.update(dt);
    const auto retained = *mechanics.inspect(id);
    EXPECT_FALSE(retained.body.active);
    EXPECT_EQ(retained.body.state.position_m, (Vec3{50, 50, 100}));
    EXPECT_EQ(retained.body.pending_force, Vec3{});
}

TEST(Simulation, WallScaleIsAppliedOnlyOnce) {
    for(auto rate:{1u,2u,4u,10u,50u,100u}) {
        FixedClock c({60,600});
        ASSERT_TRUE(c.set_rate(rate));
        ASSERT_TRUE(c.start());
        for(int i=0;i<1000;++i) {
            c.accumulate_realtime(1ms);
            c.process_due([](auto,double step){ASSERT_DOUBLE_EQ(step,1./60);},UINT64_MAX);
        }
        EXPECT_EQ(c.state().ticks,3600*rate);
        EXPECT_EQ(c.state().fraction,0);
        EXPECT_NEAR(c.report().effective_rate,60*rate,.02);
        c.pause();
        EXPECT_FALSE(c.set_base(0));
        EXPECT_TRUE(c.set_base(2));
        c.accumulate_realtime(10ms);
        EXPECT_EQ(c.state().pending,0);
    }
}
TEST(Simulation, BackpressurePreservesDebtAndPause) {
    FixedClock c({60,64});
    ASSERT_TRUE(c.set_base(1));
    ASSERT_TRUE(c.pause());
    ASSERT_TRUE(c.set_rate(100));
    c.accumulate_realtime(90s);
    EXPECT_EQ(c.state().pending,0);
    ASSERT_TRUE(c.resume());
    c.accumulate_realtime(15s);
    EXPECT_EQ(c.state().pending,600);
    EXPECT_NEAR(c.throttled_seconds(),14.9,1e-8);
    c.accumulate_realtime(15s);
    ASSERT_TRUE(c.pause());
    ASSERT_TRUE(c.set_rate(4));
    c.accumulate_realtime(3s);
    EXPECT_EQ(c.state().pending,600);
    std::uint64_t n=0;
    c.resume();
    while(c.state().pending) c.process_due([&](std::uint64_t i,double dt){
        EXPECT_EQ(i,++n); EXPECT_DOUBLE_EQ(dt,1./60);
    },UINT64_MAX);
    EXPECT_EQ(n,600);
}

TEST(Simulation, SameTicksAcrossRenderCadencesAndSpeeds) {
    const auto play = [](int frames_per_second, unsigned speed) {
        Simulation sim(plane());
        const auto body = *sim.spawn(body_at(100, {2, 1, 0}));
        EXPECT_TRUE(sim.apply_force(body, {10, 0, 0}));
        EXPECT_TRUE(sim.clock().set_rate(speed));
        EXPECT_TRUE(sim.clock().start());
        if (frames_per_second == 0) {
            sim.advance(2s, 120);
            while (sim.clock().state().ticks < 120) sim.advance(0ns, 120);
        } else {
            auto previous = 0ns;
            for (std::int64_t i = 1; sim.clock().state().ticks < 120; ++i) {
                const auto total = std::chrono::nanoseconds(i * 1'000'000'000 / frames_per_second);
                sim.advance(total - previous, 120);
                previous = total;
            }
        }
        EXPECT_EQ(sim.clock().state().ticks, 120);
        EXPECT_EQ(sim.clock().state().mode, RunState::paused);
        return *sim.mechanics().inspect(body);
    };
    const auto reference = play(0, 1);
    for (int fps : {30, 60, 144}) {
        for (unsigned speed : {1, 2, 4, 5, 10, 50, 100}) {
            const auto test = play(fps, speed);
            EXPECT_EQ(test.body.state.position_m, reference.body.state.position_m);
            EXPECT_EQ(test.body.state.velocity_m_s, reference.body.state.velocity_m_s);
            EXPECT_EQ(test.mechanical_j, reference.mechanical_j);
        }
    }
}

TEST(Simulation, RecordsMatterAndDoesNotReuseIdentifiers) {
    Simulation sim(plane());
    const auto first = *sim.spawn(body_at(2));
    sim.step();
    ASSERT_TRUE(sim.remove(first));
    const auto next = *sim.spawn(body_at(2));
    EXPECT_GT(next, first);
    sim.reset_experiment();
    ASSERT_EQ(sim.events().size(), 4);
    EXPECT_EQ(sim.events()[0].operation, MatterOperation::introduced);
    EXPECT_EQ(sim.events()[0].tick, 0);
    EXPECT_EQ(sim.events()[1].operation, MatterOperation::removed);
    EXPECT_EQ(sim.events()[1].tick, 1);
    EXPECT_TRUE(sim.mechanics().bodies().empty());
    EXPECT_EQ(sim.clock().state().ticks, 1);
}

TEST(Simulation, MonotonicDriverRunsWithoutRenderingOrPolling) {
    RealtimeSimulation session(plane());
    ASSERT_TRUE(session.run_until(12, 10));
    std::this_thread::sleep_for(150ms);
    const auto state = session.read([](const Simulation& sim) { return sim.clock().state(); });
    EXPECT_EQ(state.ticks, 12);
    EXPECT_EQ(state.mode, RunState::paused);
    EXPECT_TRUE(session.error().empty());
}

}
}
