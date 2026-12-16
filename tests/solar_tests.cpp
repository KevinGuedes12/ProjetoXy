#include "engine/persistence/snapshot.hpp"

#include <gtest/gtest.h>
#include <chrono>
#include <numbers>
#include <filesystem>

namespace xy::solar {
namespace {
namespace fs = std::filesystem;
using persistence::SnapshotCodec;
using namespace std::chrono_literals;

WorldConfig small() {
    WorldConfig c;
    c.seed = 17;
    c.grid = {66, 35, 32, 10};
    return c;
}
struct Files {
    fs::path path = fs::temp_directory_path() / ("xy-solar-test-" + std::to_string(automatic_seed()));
    Files() { if (!fs::create_directory(path)) throw std::runtime_error("test directory already exists"); }
    ~Files() { std::error_code ignored; fs::remove_all(path, ignored); }
};
void run(Simulation& sim, int n) {
    for (int i = 0; i < n; ++i) ASSERT_TRUE(sim.step());
}

TEST(Astronomy, CalendarAndInertialRotationAfterOneDayAndOneYear) {
    Planet p;
    p.epoch_s = 0;
    const auto day = sky(p, 86400);
    EXPECT_EQ(day.day, 2);
    EXPECT_EQ(day.ordinal, 2);
    EXPECT_EQ(day.local_s, 0);
    EXPECT_NEAR(day.rotation_deg, 360 / 365.2422, 1e-11);
    EXPECT_DOUBLE_EQ(day.longitude_deg, day.rotation_deg);
    EXPECT_EQ(sky(p, 86399).day, 1);
    EXPECT_DOUBLE_EQ(sky(p, 86399).local_s, 86399);
    EXPECT_EQ(sky(p, 90061).local_s, 3661);
    const auto year = sky(p, 365.2422 * 86400);
    EXPECT_EQ(year.ordinal, 1);
    EXPECT_EQ(year.year, 2);
    EXPECT_NEAR(year.longitude_deg, 0, 1e-9);
    EXPECT_NEAR(year.local_s, 86400 * .2422, 1e-8);
}

TEST(Astronomy, EquinoxNoonAndNightHorizonOcclusion) {
    Planet p;
    p.epoch_s = 0;
    p.latitude_deg = 0;
    const auto noon = sky(p, 43200);
    EXPECT_NEAR(noon.incident(), 1361, .01);
    EXPECT_EQ(noon.hour_angle_deg, 0);
    EXPECT_DOUBLE_EQ(noon.daylight_s, 43200);
    EXPECT_DOUBLE_EQ(noon.sunrise_s, 21600);
    EXPECT_DOUBLE_EQ(noon.sunset_s, 64800);
    EXPECT_EQ(sky(p, 21600).incident(), 0);
    EXPECT_EQ(sky(p, 64800).incident(), 0);
    const auto night = sky(p, 75600);
    EXPECT_LT(night.height_deg, 0);
    EXPECT_EQ(night.incident(), 0);
    EXPECT_EQ(night.incident(oriented_normal(90,270)), 0);
    p.tilt_deg = 0;
    EXPECT_NEAR(sky(p, 43200).height_deg, 90, 1e-9);
    EXPECT_DOUBLE_EQ(sky(p, 43200).incident(), 1361);
}

TEST(Astronomy, SolsticesLatitudeAndHemispheres) {
    Planet p;
    p.latitude_deg = 50;
    p.epoch_s = 0;
    double q = p.day_s * p.year_days / 4;
    EXPECT_EQ(sky(p, 0).season, Season::spring);
    EXPECT_NEAR(sky(p, q).declination_deg, 23.44, 1e-9);
    EXPECT_NEAR(sky(p, 2*q).declination_deg, 0, 1e-9);
    EXPECT_NEAR(sky(p, 3*q).declination_deg, -23.44, 1e-9);
    EXPECT_GT(sky(p,q).daylight_s, 43200);
    EXPECT_LT(sky(p,3*q).daylight_s, 43200);
    EXPECT_EQ(sky(p,q).season, Season::summer);
    p.latitude_deg = -50;
    EXPECT_LT(sky(p,q).daylight_s, 43200);
    EXPECT_EQ(sky(p,q).season, Season::winter);
    EXPECT_GT(sky(p,3*q).daylight_s, 43200);
}

TEST(Astronomy, PolarDayNightAndDegenerateHorizon) {
    Planet p;
    p.epoch_s = 0;
    const double q = p.year_days * p.day_s / 4;
    for (double latitude : {67., 80., 90.}) {
        p.latitude_deg = latitude;
        EXPECT_EQ(sky(p,q).daylight, Daylight::polar_day);
        EXPECT_EQ(sky(p,q).daylight_s, 86400);
        EXPECT_EQ(sky(p,q).sunset_s, -1);
        EXPECT_EQ(sky(p,3*q).daylight, Daylight::polar_night);
        EXPECT_EQ(sky(p,3*q).sunrise_s, -1);
        EXPECT_EQ(sky(p,3*q).incident(), 0);
        p.latitude_deg = -latitude;
        EXPECT_EQ(sky(p,q).daylight, Daylight::polar_night);
    }
    EXPECT_EQ(sky(p,0).daylight, Daylight::horizon);
    EXPECT_EQ(sky(p,0).incident(), 0);
}

TEST(Astronomy, AspectAzimuthAndSlope) {
    Planet p;
    p.epoch_s = p.tilt_deg = p.latitude_deg = 0;
    const auto am = sky(p, 32400);
    EXPECT_NEAR(am.azimuth_deg, 90, 1e-9);
    EXPECT_NEAR(am.height_deg, 45, 1e-9);
    EXPECT_NEAR(am.incident(oriented_normal(45,90)), 1361, 1e-9);
    EXPECT_NEAR(am.incident(oriented_normal(45,270)), 0, 1e-9);
    EXPECT_NEAR(sky(p,54000).azimuth_deg, 270, 1e-9);
}

TEST(Radiation, PartitionAndGreyBodyFlux) {
    const auto budget = partition(1000, 1, 10, .2);
    EXPECT_DOUBLE_EQ(budget.incident, 10000);
    EXPECT_DOUBLE_EQ(budget.absorbed, 8000);
    EXPECT_DOUBLE_EQ(budget.reflected, 2000);
    const auto a = *thermal_state(Material::rock, 300, 300);
    const auto b = *thermal_state(Material::sand, 50, 300);
    const auto f = emission(phase_reading(a).kelvin, .92, 3);
    EXPECT_DOUBLE_EQ(f, emission(phase_reading(b).kelvin, .92, 3));
    EXPECT_NEAR(f, 422.56, .01);
    EXPECT_EQ(emission(3,.7,3), 0);
    EXPECT_LT(emission(2,.7,3), 0);
    EXPECT_EQ(properties(Material::water, 1).albedo, ice_radiation.albedo);
    for (const auto& m : material_catalog()) EXPECT_TRUE(m.properties.radiation.valid());
}

TEST(Radiation, ExtremeLowCapacityCannotCrossThermalEquilibrium) {
    auto hot = *thermal_state(Material::basalt, 1e-9, 2000);
    for (int i = 0; i < 40; ++i) {
        auto x = exchange(hot, {.2,1}, 0, 10, 3600, 3);
        EXPECT_TRUE(x.in_range);
        EXPECT_LE(x.stored_j, hot.stored_j + 1e-15);
        hot.stored_j = x.stored_j;
        EXPECT_GE(phase_reading(hot).kelvin, 3 - 1e-10);
        EXPECT_TRUE(std::isfinite(hot.stored_j));
    }
    EXPECT_NEAR(phase_reading(hot).kelvin, 3, 1e-7);
    auto cold = *thermal_state(Material::water, 1e-7, 0);
    const auto original = cold.stored_j;
    const auto result = exchange(cold, {.2,.95}, 1000, 1, 600, 3);
    cold.stored_j = result.stored_j;
    const double output = emission(phase_reading(cold).kelvin,.95,3);
    EXPECT_LT(output, 800);
    EXPECT_NEAR(output + (cold.stored_j - original) / 600, 800, 1e-9);
    EXPECT_FALSE(exchange(hot,{0,0},1361,1,100,3).in_range);
    EXPECT_THROW(exchange(hot,{1.1,0},1361,1,100,3), std::invalid_argument);
}

TEST(Radiation, DailyComparisonWaterAndSandMassAndAlbedo) {
    Planet p;
    p.epoch_s = p.latitude_deg = 0;
    const auto series = [&](Material m, double mass, double albedo) {
        return preview(p, {*thermal_state(m, mass, 295), {albedo,.93}}, {0,0,1}, false);
    };
    const auto sand = series(Material::sand,150,.4);
    const auto water = series(Material::water,150,.4);
    ASSERT_EQ(sand.size(), 145u);
    ASSERT_EQ(water.size(), sand.size());
    EXPECT_GT(sand[90].kelvin, sand[36].kelvin);
    EXPECT_LT(sand.back().kelvin, sand[108].kelvin);
    EXPECT_LT(sand[36].kelvin, water[36].kelvin);
    EXPECT_LT(sand[36].kelvin, series(Material::sand,300,.4)[36].kelvin);
    EXPECT_GT(sand[90].kelvin, series(Material::sand,150,.8)[90].kelvin);
    EXPECT_DOUBLE_EQ(sand.back().absorbed_j, water.back().absorbed_j);
    for (auto& r : sand) EXPECT_NEAR(r.residual_j,0,1e-5);
    EXPECT_NEAR(sand.back().incident_j, 1361 * 86400. / std::numbers::pi, 500);
}

TEST(Radiation, PartialActivationOneFacePerCellAndNoRetrospectiveHeating) {
    World world(small());
    Simulation s(PhysicalTerrain(world), {}, {}, &world);
    run(s, 90);
    ASSERT_TRUE(s.thermal().activate({0,0}));
    EXPECT_EQ(s.thermal().sunlight().incident, 0);
    auto expected = [&](double duration, double midpoint) {
        const auto sun = sky(s.thermal().planet(),midpoint);
        double sum{};
        for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) {
            const auto normal = world.surface_at({x,y})->water_depth > 0 ?
                Vec3{0,0,1} : terrain_normal(world,{x,y});
            sum += duration * world.cell_area_m2() * sun.incident(normal) / normal.z;
        }
        return sum;
    };
    run(s,30);
    const auto& r = s.thermal().regions().begin()->second;
    EXPECT_NEAR(r.sunlight.incident, expected(.5,1.75), 1e-5);
    for (auto& cell : r.cells) for (auto layer : cell) if (layer.id && layer.id != exposed(cell)) {
        EXPECT_EQ(r.network.get(layer.id)->added_j, 0);
        EXPECT_EQ(r.network.get(layer.id)->removed_j, 0);
    }
    auto p = s.thermal().planet();
    p.latitude_deg = 45;
    run(s, 15);
    const double old = expected(.5,1.75) + expected(.25,2.125);
    ASSERT_TRUE(s.thermal().configure_sun(p,60));
    EXPECT_NEAR(r.sunlight.incident, old, 1e-5);
    run(s, 45);
    EXPECT_NEAR(r.sunlight.incident, old + expected(.75,2.625), 1e-5);
    EXPECT_NEAR(s.thermal().regional_totals().energy_residual, 0, .001);
    EXPECT_FALSE(s.thermal().cell({32,0})->active);
}

TEST(Radiation, WorldNightCoolsWithoutIncidentOrLaboratoryHeating) {
    World world(small());
    Simulation s(PhysicalTerrain(world), {}, {}, &world);
    Planet p;
    p.epoch_s = 0;
    ASSERT_TRUE(s.thermal().configure_sun(p,60));
    ASSERT_TRUE(s.thermal().activate({0,0}));
    auto& lab = s.thermal().experiment();
    auto id = lab.add(*thermal_state(Material::sand,1,300));
    const auto before = s.thermal().regional_totals().totals.total_j();
    run(s, 60);
    const auto after = s.thermal().regional_totals();
    EXPECT_EQ(after.sunlight.incident,0);
    EXPECT_GT(after.sunlight.emitted,0);
    EXPECT_NEAR(before - after.totals.total_j(), after.sunlight.emitted, .001);
    EXPECT_DOUBLE_EQ(phase_reading(lab.get(id)->state).kelvin,300);
}

TEST(Radiation, ExactClockAcrossFPSRateAndPause) {
    World world(small());
    auto trial = [&](int fps, int rate) {
        Simulation s(PhysicalTerrain(world), {60,128}, {}, &world);
        EXPECT_TRUE(s.thermal().activate({2,1}));
        s.clock().set_rate(rate);
        s.clock().start();
        std::chrono::nanoseconds previous{};
        for (int i = 1; i <= fps*10/rate; ++i) {
            auto now = 1000000000ns*i/fps;
            s.advance(now - previous);
            previous = now;
        }
        s.clock().pause();
        auto budget = s.thermal().sunlight();
        s.advance(10s);
        EXPECT_EQ(s.clock().state().ticks,600);
        EXPECT_EQ(budget, s.thermal().sunlight());
        EXPECT_DOUBLE_EQ(sky(s.thermal().planet(),s.clock().report().simulated_s).local_s,43210);
        return budget;
    };
    auto reference = trial(60,1);
    for (int fps : {30,60,120,144}) for (int rate : {1,2,5,10}) EXPECT_EQ(trial(fps,rate),reference);
}

TEST(SolarSave, MidIntervalRestoresExactlyAndRejectsInvalidConfig) {
    Files files;
    World world(small());
    Simulation s(PhysicalTerrain(world), {}, {}, &world);
    Planet p;
    p.epoch_s = 12345;
    p.latitude_deg = 68;
    ASSERT_TRUE(s.thermal().configure_sun(p,60));
    run(s, 41);
    ASSERT_TRUE(s.thermal().activate({0,0}));
    run(s, 92);
    SnapshotCodec::write(files.path/"mid", {1,1}, world, SnapshotCodec::capture(s));
    auto loaded = SnapshotCodec::read(files.path/"mid");
    auto resumed = SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    EXPECT_EQ(resumed->thermal().planet(), p);
    run(s, 1327);
    run(*resumed, 1327);
    EXPECT_EQ(resumed->thermal().sunlight(),s.thermal().sunlight());
    auto uninterrupted = SnapshotCodec::write(files.path/"a",{1,2},world,SnapshotCodec::capture(s));
    auto continued = SnapshotCodec::write(files.path/"b",{1,2},*loaded.world,SnapshotCodec::capture(*resumed));
    EXPECT_EQ(uninterrupted.checksum,continued.checksum);
    auto invalid = SnapshotCodec::capture(s);
    invalid.planet.latitude_deg = -91;
    EXPECT_THROW(SnapshotCodec::write(files.path/"bad",{1,3},world,invalid),persistence::PersistenceError);
}

TEST(SolarSave, MigratesActualZeroEightWithChemistryActiveTerrainAndIce) {
    const auto path = fs::path(__FILE__).parent_path()/"fixtures/universe-0.8.bin";
    EXPECT_EQ(SnapshotCodec::saved_engine(path), 800);
    auto file = SnapshotCodec::read(path);
    EXPECT_EQ(file.simulation.clock.ticks,73);
    EXPECT_EQ(file.simulation.chemistry.size(),1);
    EXPECT_DOUBLE_EQ(phase_reading(file.simulation.laboratory.get(1)->state).fractions[1],.5);
    ASSERT_EQ(file.simulation.regions.size(),1);
    EXPECT_EQ(file.simulation.regions.begin()->second.radiated_tick,73);
    EXPECT_EQ(file.simulation.regions.begin()->second.sunlight.incident,0);
    auto sim = SnapshotCodec::restore(*file.world,std::move(file.simulation));
    run(*sim,47);
    EXPECT_GT(sim->thermal().sunlight().incident,0);
    Files files;
    SnapshotCodec::write(files.path/"migrated",{1,2},*file.world,SnapshotCodec::capture(*sim));
    EXPECT_EQ(SnapshotCodec::saved_engine(files.path/"migrated"), persistence::engine_version);
    auto again = SnapshotCodec::read(files.path/"migrated");
    EXPECT_EQ(again.simulation.regions.begin()->second.sunlight,sim->thermal().sunlight());
    EXPECT_EQ(persistence::ArchiveReader(path).verify().checksum,file.archive.checksum);
}
}
}
