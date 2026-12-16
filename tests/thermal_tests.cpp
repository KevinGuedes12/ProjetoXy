#include "engine/simulation/simulation.hpp"
#include "engine/world/terrain/world.hpp"
#include "tests/geography_signature.hpp"

#include <gtest/gtest.h>

#include <limits>

using namespace std::chrono_literals;

namespace xy {
namespace {

ThermalState state(Material material, double mass, double celsius, PhaseChoice phase = PhaseChoice::equilibrium) {
    return *thermal_state(material, mass, *kelvin_from_celsius(celsius), phase);
}

double temperature(const ThermalNetwork& lab, ReservoirId id) {
    return celsius_from_kelvin(phase_reading(lab.get(id)->state).kelvin);
}

TEST(ThermalUnits, ValidatesAbsoluteTemperatureAndCatalog) {
    EXPECT_DOUBLE_EQ(*kelvin_from_celsius(0), 273.15);
    EXPECT_DOUBLE_EQ(*kelvin_from_celsius(-273.15), 0);
    EXPECT_NEAR(celsius_from_kelvin(373.15), 100, 1e-12);
    EXPECT_FALSE(kelvin_from_celsius(-273.151));
    EXPECT_FALSE(kelvin_from_celsius(std::numeric_limits<double>::infinity()));
    EXPECT_FALSE(thermal_state(Material::water, 1, -1));
    EXPECT_FALSE(thermal_state(Material::water, 1, 280, PhaseChoice::gas));
    EXPECT_FALSE(thermal_state(Material::water, 0, 280));
    EXPECT_FALSE(thermal_state(Material::granite, 1, 1e300));
    for (const auto& material : material_catalog()) {
        EXPECT_TRUE(valid_material_properties(material));
        EXPECT_TRUE(material.properties.thermal_reference_temperature_k.value);
        EXPECT_GT(*material.properties.specific_heat_j_kg_k.value, 0);
        EXPECT_GT(*material.properties.thermal_conductivity_w_m_k.value, 0);
    }
}

TEST(ThermalWater, SensibleHeatAndCapacityCaseA) {
    ThermalNetwork lab;
    const auto id = lab.add_initial(state(Material::water, 1, 20));
    EXPECT_DOUBLE_EQ(thermal_capacity(1, WaterThermal::liquid_cp), 4180);
    EXPECT_DOUBLE_EQ(sensible_heat(1, WaterThermal::liquid_cp, 10), 41800);
    ASSERT_TRUE(lab.apply_energy(id, 41800));
    EXPECT_NEAR(temperature(lab, id), 30, 1e-12);
    EXPECT_NEAR(lab.energy_balance().residual(lab.totals().total_j()), 0, 1e-9);
}

TEST(ThermalWater, PartialAndCompleteMeltingAndFreezingCasesBC) {
    ThermalNetwork lab;
    const auto id = lab.add_initial(state(Material::water, 1, 0, PhaseChoice::solid));
    ASSERT_TRUE(lab.apply_energy(id, latent_heat(0.5, WaterThermal::fusion)));
    auto reading = phase_reading(lab.get(id)->state);
    EXPECT_DOUBLE_EQ(reading.kelvin, 273.15);
    EXPECT_EQ(reading.fractions, (std::array<double, 3>{0.5, 0.5, 0}));
    EXPECT_FALSE(reading.specific_heat);
    ASSERT_TRUE(lab.apply_energy(id, 166750));
    reading = phase_reading(lab.get(id)->state);
    EXPECT_EQ(reading.fractions, (std::array<double, 3>{0, 1, 0}));
    EXPECT_DOUBLE_EQ(reading.kelvin, 273.15);
    ASSERT_TRUE(lab.apply_energy(id, -333500));
    EXPECT_EQ(phase_reading(lab.get(id)->state).fractions, (std::array<double, 3>{1, 0, 0}));
    EXPECT_DOUBLE_EQ(lab.totals().mass_kg, 1);
    EXPECT_DOUBLE_EQ(lab.transformed_kg(), 2);
}

TEST(ThermalWater, BoilingCondensationAndCompleteCycleCaseD) {
    ThermalNetwork lab;
    const auto id = lab.add_initial(state(Material::water, 1, -10, PhaseChoice::solid));
    const auto initial = lab.get(id)->state.stored_j;
    ASSERT_TRUE(lab.apply_energy(id, 21000 + 333500 + 418000));
    EXPECT_DOUBLE_EQ(temperature(lab, id), 100);
    ASSERT_TRUE(lab.apply_energy(id, 2257000));
    EXPECT_EQ(phase_reading(lab.get(id)->state).fractions, (std::array<double, 3>{0, 0, 1}));
    EXPECT_DOUBLE_EQ(temperature(lab, id), 100);
    ASSERT_TRUE(lab.apply_energy(id, 20000));
    EXPECT_DOUBLE_EQ(temperature(lab, id), 110);
    ASSERT_TRUE(lab.apply_energy(id, -(21000 + 333500 + 418000 + 2257000 + 20000)));
    EXPECT_DOUBLE_EQ(lab.get(id)->state.stored_j, initial);
    EXPECT_DOUBLE_EQ(lab.totals().mass_kg, 1);
    EXPECT_DOUBLE_EQ(lab.energy_balance().residual(lab.totals().total_j()), 0);

    ThermalNetwork partial;
    const auto ten = partial.add_initial(state(Material::water, 10, 100, PhaseChoice::liquid));
    ASSERT_TRUE(partial.apply_energy(ten, 3 * WaterThermal::vaporization));
    const auto masses = partial.totals().phases_kg;
    EXPECT_NEAR(masses[1], 7, 1e-12);
    EXPECT_NEAR(masses[2], 3, 1e-12);
    EXPECT_NEAR(masses[0] + masses[1] + masses[2], 10, 1e-12);
}

TEST(HeatTransfer, IsolatedPairApproachesFiftyCelsiusCaseE) {
    ThermalNetwork lab;
    const auto a = lab.add_initial(state(Material::water, 1, 80));
    const auto b = lab.add_initial(state(Material::water, 1, 20));
    lab.set_boundary(ThermalBoundary::isolated);
    EXPECT_FALSE(lab.apply_energy(a, 10));
    EXPECT_FALSE(lab.set_power(a, 10));
    EXPECT_FALSE(lab.add(state(Material::water, 1, 20)));
    EXPECT_FALSE(lab.withdraw(a, 0.5));
    lab.update(1);
    EXPECT_NEAR(temperature(lab, a), 80, 1e-12);
    ASSERT_TRUE(lab.connect(a, b, 0.1, 0.001, 0.001));
    ASSERT_TRUE(lab.equilibrium(a, b));
    EXPECT_NEAR(celsius_from_kelvin(*lab.equilibrium(a, b)), 50, 1e-12);
    lab.update(1);
    EXPECT_LT(temperature(lab, a), 80);
    EXPECT_GT(temperature(lab, b), 20);
    EXPECT_GT(temperature(lab, a), temperature(lab, b));
    EXPECT_GT(lab.contact(a, b)->last_w, 0);
    for (int i = 0; i < 2200; ++i) lab.update(1);
    EXPECT_NEAR(temperature(lab, a), 50, 1e-8);
    EXPECT_NEAR(temperature(lab, b), 50, 1e-8);
    EXPECT_NEAR(lab.energy_balance().residual(lab.totals().total_j()), 0, 1e-8);
}

TEST(HeatTransfer, FourierSeriesResistanceAndTimeRefinement) {
    const auto run = [](double dt, int steps) {
        ThermalNetwork lab;
        const auto a = lab.add_initial(state(Material::granite, 1, 80));
        const auto b = lab.add_initial(state(Material::sand, 1, 20));
        EXPECT_TRUE(lab.connect(a, b, .2, .05, .10));
        for (int i = 0; i < steps; ++i) lab.update(dt);
        return std::pair{temperature(lab, a), lab.contact(a, b)->transferred_j};
    };
    const double c1 = 840, c2 = 830;
    const double g = .2 / (.05 / 3.0 + .10 / .30);
    const auto [actual, q] = run(1, 10);
    const auto [refined, finer_q] = run(.25, 40);
    const double expected = 60 * -std::expm1(-10 * g * (1 / c1 + 1 / c2)) / (1 / c1 + 1 / c2);
    EXPECT_NEAR(q, expected, 1e-8);
    EXPECT_NEAR(actual, refined, 1e-11);
    EXPECT_NEAR(finer_q, q, 1e-8);
}

TEST(HeatTransfer, StiffNetworkStaysBoundedWithStableEdgeOrder) {
    const auto run = [](bool reverse) {
        ThermalNetwork lab;
        const auto a = lab.add_initial(state(Material::water, 0.01, 110));
        const auto b = lab.add_initial(state(Material::water, 0.01, -10));
        const auto c = lab.add_initial(state(Material::granite, 0.01, 10));
        if (reverse) {
            EXPECT_TRUE(lab.connect(c, a, 1, 0.007, 0.002));
            EXPECT_TRUE(lab.connect(b, a, 1, .003, .001));
        } else {
            EXPECT_TRUE(lab.connect(a, b, 1, .001, .003));
            EXPECT_TRUE(lab.connect(a, c, 1, .002, .007));
        }
        for (int i = 0; i < 20; ++i) lab.update(600);
        const auto totals = lab.totals();
        EXPECT_NEAR(lab.energy_balance().residual(totals.total_j()), 0, 1e-8);
        EXPECT_GE(totals.min_k, 263.15 - 1e-10);
        EXPECT_LE(totals.max_k, 383.15 + 1e-10);
        EXPECT_TRUE(std::isfinite(totals.max_k));
        return std::array{lab.get(a)->state.stored_j, lab.get(b)->state.stored_j, lab.get(c)->state.stored_j};
    };
    EXPECT_EQ(run(false), run(true));
}

TEST(ThermalAccounting, MatterTransfersAndOpenBoundaryCaseF) {
    ThermalNetwork lab;
    const auto a = lab.add_initial(state(Material::water, 80, 20));
    const auto b = lab.add_initial(state(Material::water, 20, 50));
    const auto before = lab.totals().total_j();
    ASSERT_TRUE(lab.transfer(a, b, 30));
    EXPECT_FALSE(lab.transfer(a, b, 51));
    EXPECT_FALSE(lab.transfer(a, a, 10));
    EXPECT_NEAR(lab.totals().total_j(), before, 1e-8);
    EXPECT_DOUBLE_EQ(lab.get(a)->state.mass_kg, 50);
    EXPECT_DOUBLE_EQ(lab.get(b)->state.mass_kg, 50);
    EXPECT_DOUBLE_EQ(lab.mass_balance().internal, 30);
    EXPECT_DOUBLE_EQ(lab.last_matter_transfer().mass_kg, 30);
    ASSERT_GT(lab.add(state(Material::granite, 5, 10)), 0);
    ASSERT_TRUE(lab.withdraw(b, 2));
    EXPECT_FALSE(lab.transfer(b, 3, 1));
    EXPECT_DOUBLE_EQ(lab.totals().mass_kg, 103);
    EXPECT_DOUBLE_EQ(lab.mass_balance().residual(103), 0);

    ThermalNetwork limits;
    const auto tiny = limits.add_initial(state(Material::water, 1e-9, 20));
    const auto huge = limits.add_initial(state(Material::water, 1e15, 20));
    EXPECT_FALSE(limits.transfer(tiny, huge, 1e-9));
    EXPECT_FALSE(limits.withdraw(huge, 1e-9));
    EXPECT_DOUBLE_EQ(limits.get(tiny)->state.mass_kg, 1e-9);
}

TEST(ThermalAccounting, EnergyBoundaryPowerAndNoDoubleCountingCaseG) {
    ThermalNetwork lab;
    const auto a = lab.add_initial({Material::granite, 1, 8000});
    const auto b = lab.add_initial({Material::granite, 1, 2000});
    lab.set_boundary(ThermalBoundary::closed);
    EXPECT_FALSE(lab.add(state(Material::water, 1, 20)));
    EXPECT_FALSE(lab.withdraw(a, 0.5));
    ASSERT_TRUE(lab.apply_energy(a, 2000));
    ASSERT_TRUE(lab.set_power(b, -500));
    ASSERT_TRUE(lab.connect(a, b, 0.1, 0.001, 0.001));
    lab.update(1);
    EXPECT_NEAR(lab.totals().total_j(), 11500, 1e-9);
    EXPECT_NEAR(lab.energy_balance().residual(lab.totals().total_j()), 0, 1e-9);
    EXPECT_DOUBLE_EQ(lab.totals().enthalpy_j, 0);
    EXPECT_GT(lab.energy_balance().internal, 0);
    EXPECT_FALSE(lab.apply_energy(a, -1e12));
    EXPECT_FALSE(lab.apply_energy(a, std::numeric_limits<double>::quiet_NaN()));
    EXPECT_FALSE(lab.connect(a, b, 1, 0, 1));
    lab.set_boundary(ThermalBoundary::isolated);
    lab.update(1);
    EXPECT_DOUBLE_EQ(lab.energy_balance().outgoing, 500);
}

TEST(ThermalAccounting, PhaseEnthalpyAndMechanicalResidualStaySeparate) {
    Simulation sim(PhysicalTerrain({100, 100}, [](WorldMetres) { return TerrainPoint{}; }));
    auto& lab = sim.thermal().experiment();
    ASSERT_GT(lab.add_initial(state(Material::water, 1, 20)), 0);
    const auto energy = lab.totals().total_j();
    const auto body = sim.spawn({Material::granite, 10, {50, 50, 100}, {}, 0});
    ASSERT_TRUE(body);
    for (int i = 0; i < 120; ++i) sim.step();
    EXPECT_DOUBLE_EQ(lab.totals().total_j(), energy);
    EXPECT_DOUBLE_EQ(lab.totals().total_j(), lab.totals().enthalpy_j);
    EXPECT_NEAR(sim.mechanical_balance().residual(), -16.03935, 1e-8);
    EXPECT_DOUBLE_EQ(sim.mechanical_balance().dissipated_j, 0);
    ASSERT_TRUE(sim.remove(*body));
    EXPECT_NEAR(sim.mechanical_balance().residual(), -16.03935, 1e-8);
}

TEST(ThermalScheduler, SameTicksAcrossCadencesAndSpeedWithoutGodot) {
    const auto run = [](unsigned fps, unsigned speed) {
        Simulation sim(PhysicalTerrain({100, 100}, [](WorldMetres) { return TerrainPoint{}; }));
        auto& lab = sim.thermal().experiment();
        const auto id = lab.add_initial(state(Material::water, 1, 20));
        EXPECT_TRUE(lab.set_power(id, 4180));
        EXPECT_TRUE(sim.clock().set_rate(speed));
        EXPECT_TRUE(sim.clock().start());
        std::int64_t previous = 0;
        for (std::int64_t frames = 1; sim.clock().state().ticks < 600; ++frames) {
            const auto now = (1'000'000'000LL * frames) / fps;
            sim.advance(std::chrono::nanoseconds(now - previous), 600);
            previous = now;
        }
        EXPECT_EQ(sim.thermal().steps(), 10);
        EXPECT_DOUBLE_EQ(lab.elapsed_s(), 10);
        sim.advance(10s);
        EXPECT_DOUBLE_EQ(lab.elapsed_s(), 10);
        return temperature(lab, id);
    };
    for (auto fps : {30, 60, 144})
        for (auto rate : {1, 2, 5, 10}) EXPECT_NEAR(run(fps, rate), 30, 1e-12);
}

TEST(ThermalTerrain, SparseActivationUsesAmbientAndPreservesGeologyAndHydrology) {
    WorldConfig config;
    config.grid = {66, 35, 32, 10};
    config.seed = 17;
    const World world(config);
    const auto signature = testing::geography_signature(world, 1);
    const auto mass_before = world.matter_statistics().total_mass_kg;
    Simulation sim(PhysicalTerrain(world), {60, 16}, {}, &world);
    const CellCoord point{65, 34};
    ASSERT_TRUE(sim.thermal().cell(point));
    EXPECT_FALSE(sim.thermal().cell(point)->active);
    ASSERT_TRUE(sim.thermal().activate({2, 1}));
    EXPECT_FALSE(sim.thermal().activate({2, 1}));
    EXPECT_FALSE(sim.thermal().activate({-1, 1}));
    EXPECT_TRUE(sim.thermal().cell(point)->active);
    EXPECT_FALSE(sim.thermal().cell({0, 0})->active);
    const auto cell = *sim.thermal().cell(point);
    for (std::size_t i = 0; i < cell.layers.size(); ++i) {
        if (!cell.layers[i].id) continue;
        EXPECT_LE(cell.layers[i].depth_m, 0.5);
        EXPECT_NEAR(phase_reading(cell.reservoirs[i].state).kelvin, cell.estimated_k, 1e-12);
    }
    ASSERT_TRUE(sim.thermal().activate({0, 0}));
    const CellCoord gradient_point{31, 31};
    const auto initial = sim.thermal().cell(gradient_point)->reservoirs[1];
    EXPECT_NE(initial.initial_k, world.environment_at(gradient_point).temperature_kelvin);
    for (int i = 0; i < 60; ++i) sim.step();
    const auto totals = sim.thermal().regional_totals();
    EXPECT_EQ(totals.regions, 2);
    EXPECT_GT(totals.internal_j, 0);
    EXPECT_NE(sim.thermal().cell(gradient_point)->reservoirs[1].state.stored_j, initial.state.stored_j);
    EXPECT_NEAR(totals.energy_residual, 0, 1e-4);
    EXPECT_DOUBLE_EQ(world.matter_statistics().total_mass_kg, mass_before);
    EXPECT_EQ(testing::geography_signature(world, 1), signature);
    const World replacement(config);
    Simulation regenerated(PhysicalTerrain(replacement), {}, {}, &replacement);
    EXPECT_TRUE(regenerated.thermal().regions().empty());
    EXPECT_EQ(testing::geography_signature(replacement, 1), signature);
}

}
}
