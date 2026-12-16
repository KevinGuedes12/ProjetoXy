#include "engine/persistence/snapshot.hpp"

#include <gtest/gtest.h>
#include <algorithm>
#include <limits>
#include <set>

namespace xy::chemistry {
namespace {
using S = SpeciesId;
using R = ReactionId;
namespace fs = std::filesystem;

struct TestFiles {
    fs::path path = fs::temp_directory_path() / ("xy-chemistry-test-" + std::to_string(automatic_seed()));
    TestFiles() { if (!fs::create_directory(path)) throw std::runtime_error("test path already exists"); }
    ~TestFiles() { std::error_code ignored; fs::remove_all(path, ignored); }
};

WorldConfig small_world() {
    WorldConfig config;
    config.seed = 425729344589;
    config.grid.width = 32;
    config.grid.height = 32;
    return config;
}

void iterate(Network& network, unsigned count) {
    for (unsigned i = 0; i < count; ++i) network.update(.25);
}

void advance_ticks(Simulation& simulation, unsigned ticks) {
    for (unsigned i = 0; i < ticks; ++i) ASSERT_TRUE(simulation.step());
}

TEST(ChemicalCatalog, AllAtomicNumbersWeightsAndSymbolsAreValid) {
    ASSERT_EQ(elements().size(), 118);
    std::set<std::string_view> symbols;
    unsigned intervals = 0, isotopes = 0;
    for (unsigned n = 1; n <= elements().size(); ++n) {
        const auto* e = element(n);
        ASSERT_NE(e, nullptr);
        EXPECT_EQ(e->number, n);
        EXPECT_TRUE(symbols.insert(e->symbol).second);
        EXPECT_FALSE(e->name.empty());
        EXPECT_FALSE(e->classification.empty());
        EXPECT_GE(e->period, 1);
        EXPECT_LE(e->period, 7);
        EXPECT_LE(e->group, 18);
        // CIAAW rounds O and Tl abridged centers outside their narrow full intervals.
        const double rounding = n == 8 ? .0005 : n == 81 ? .005 : 0.;
        EXPECT_GE(e->model_g_mol + rounding, e->weight.low);
        EXPECT_LE(e->model_g_mol - rounding, e->weight.high);
        intervals += e->weight.kind == WeightKind::interval;
        isotopes += e->weight.kind == WeightKind::isotope;
        if (e->weight.kind == WeightKind::isotope) {
            EXPECT_TRUE(e->entirely_radioactive);
            EXPECT_GT(e->weight.isotope_number, 0);
        }
    }
    EXPECT_EQ(intervals, 14);
    EXPECT_EQ(isotopes, 34);
    EXPECT_EQ(element(8)->symbol, "O");
    EXPECT_DOUBLE_EQ(element(8)->model_g_mol, 15.999);
    EXPECT_DOUBLE_EQ(element(81)->model_g_mol, 204.38);
    EXPECT_EQ(element(118)->symbol, "Og");
    EXPECT_EQ(element(118)->weight.isotope_number, 295);
    EXPECT_EQ(element(79)->group, 11);
    EXPECT_TRUE(element(83)->entirely_radioactive);
    EXPECT_EQ(element(92)->weight.kind, WeightKind::standard);
    EXPECT_EQ(element(119), nullptr);
    EXPECT_EQ(element(0), nullptr);
}

TEST(ChemicalCatalog, FormulaMassConversionsAndGeologicalFractions) {
    double model_mass = .018015;
    ASSERT_TRUE(mol_from_kg(S::water, model_mass));
    EXPECT_NEAR(*mol_from_kg(S::water, model_mass), 1, 1e-12);
    EXPECT_NEAR(*kg_from_mol(S::water, 1), model_mass, 1e-15);
    EXPECT_NEAR(*kg_from_mol(S::salt, 1), .05843976928, 1e-13);
    EXPECT_FALSE(kg_from_mol(S::water, -1));
    EXPECT_FALSE(mol_from_kg(S::water, std::numeric_limits<double>::infinity()));
    EXPECT_FALSE(kg_from_mol(static_cast<S>(255), 1));
    for (const auto& s : species_catalog()) {
        EXPECT_GT(s.molar_kg, 0);
        EXPECT_FALSE(s.reference.empty());
        EXPECT_EQ(species(s.id), &s);
    }
    EXPECT_FALSE(species(S::glucose)->simulated);
    EXPECT_EQ(species(S::phosphate)->charge, -3);
    const auto water = material_composition(Material::water);
    ASSERT_EQ(water.known.size(), 1);
    EXPECT_EQ(water.known.front().species, S::water);
    EXPECT_DOUBLE_EQ(water.known.front().by_mass, 1);
    for (const auto& material : material_catalog()) {
        const auto composition = material_composition(material.id);
        double sum = composition.unknown;
        for (const auto& part : composition.known) {
            EXPECT_NE(species(part.species), nullptr);
            EXPECT_GT(part.by_mass, 0);
            sum += part.by_mass;
        }
        EXPECT_NEAR(sum, 1, 1e-15);
    }
    EXPECT_EQ(material_composition(Material::granite).known.size(), 4);
    EXPECT_EQ(material_composition(Material::basalt).known.size(), 3);
}

TEST(ChemicalReactions, RejectsElementOrChargeImbalanceAndDuplicates) {
    for (const auto& rule : reactions()) EXPECT_TRUE(balanced(rule.reactants, rule.products));
    const std::array wrong{Term{S::water,1}};
    EXPECT_FALSE(balanced(reactions()[0].reactants, wrong));
    const std::array charged{Term{S::proton,2}};
    const std::array neutral{Term{S::hydrogen,1}};
    EXPECT_FALSE(balanced(charged, neutral));
    const std::array duplicate{Term{S::water,1}, Term{S::water,1}};
    EXPECT_FALSE(balanced(duplicate, reactions()[0].products));
    const std::array unavailable{Term{S::glucose,1}};
    const Reaction unknown{R::water_synthesis, "missing heat", wrong, unavailable, RateModel::aqueous, 1, 0, 1, {}};
    EXPECT_FALSE(reaction_enthalpy(unknown));
}

TEST(ChemicalReactions, StoichiometricAndExcessHydrogenWithThermalBuffer) {
    for (const double hydrogen : {2., 3.}) {
        Network network;
        const auto vessel = network.create();
        constexpr double solvent_mol = 1200;
        ASSERT_TRUE(network.add(vessel, S::water, solvent_mol));
        ASSERT_TRUE(network.add(vessel, S::hydrogen, hydrogen));
        ASSERT_TRUE(network.add(vessel, S::oxygen, 1));
        EXPECT_DOUBLE_EQ(limiting_extent(*network.get(vessel), reactions()[0]), 1);
        ASSERT_TRUE(network.enable(vessel, R::water_synthesis, true));
        iterate(network, 10);
        EXPECT_DOUBLE_EQ(network.get(vessel)->amount(S::oxygen), 1); // activation required
        ASSERT_TRUE(network.spark(vessel, 1));
        iterate(network, 1);
        EXPECT_GT(network.get(vessel)->amount(S::oxygen), 0);
        EXPECT_LT(network.get(vessel)->amount(S::oxygen), 1);
        iterate(network, 400);
        EXPECT_NEAR(network.get(vessel)->amount(S::water) - solvent_mol, 2, 2e-10);
        EXPECT_NEAR(network.get(vessel)->amount(S::hydrogen), hydrogen - 2, 2e-10);
        EXPECT_NEAR(network.get(vessel)->amount(S::oxygen), 0, 1e-10);
        EXPECT_GT(network.read(vessel).thermal.kelvin, reference_k);
        const auto balance = network.balance();
        EXPECT_NEAR(balance.reaction_heat_j, 571660, 1e-4);
        EXPECT_NEAR(balance.current.thermal_j, 571661, 1e-4);
        EXPECT_DOUBLE_EQ(balance.activation_j, 1);
        EXPECT_NEAR(balance.energy_residual_j(), 0, 5e-6);
        EXPECT_NEAR(balance.current.kg(), balance.incoming.kg(), 1e-12);
        for (auto residual : balance.residual.elemental_mol()) EXPECT_NEAR(residual, 0, 1e-10);
    }
}

TEST(ChemicalNetwork, TransfersAndInvalidOperationsAreAtomic) {
    Network network;
    EXPECT_EQ(network.create(std::numeric_limits<double>::quiet_NaN()), 0);
    EXPECT_EQ(network.create(reference_k, -1), 0);
    const auto a = network.create(298.15, .001);
    const auto b = network.create(305);
    ASSERT_TRUE(network.add(a, S::water, 100));
    ASSERT_TRUE(network.add(a, S::chloride, .01));
    ASSERT_TRUE(network.add(b, S::hydrogen, 2));
    const auto old_a = *network.get(a);
    const auto old_b = *network.get(b);
    const auto old_total = network.balance();
    EXPECT_FALSE(network.transfer(a, b, S::water, 101));
    EXPECT_FALSE(network.transfer(a, b, S::water, 100)); // solvent would disappear around ions
    EXPECT_FALSE(network.transfer(a, b, S::chloride, .01)); // destination has no solvent
    EXPECT_FALSE(network.transfer(a, b, S::water, std::numeric_limits<double>::infinity()));
    EXPECT_FALSE(network.add(a, S::water, -1));
    EXPECT_FALSE(network.add(a, static_cast<S>(139), 1));
    EXPECT_FALSE(network.add(a, S::glucose, 1));
    EXPECT_FALSE(network.withdraw(999, S::water, 1));
    EXPECT_FALSE(network.heat(a, -1e14));
    EXPECT_EQ(*network.get(a), old_a);
    EXPECT_EQ(*network.get(b), old_b);
    EXPECT_EQ(network.balance().incoming, old_total.incoming);
    EXPECT_EQ(network.balance().outgoing, old_total.outgoing);
    ASSERT_TRUE(network.transfer(a, b, S::water, 1));
    ASSERT_TRUE(network.mix(a, b));
    EXPECT_DOUBLE_EQ(network.get(a)->water_mol, 0);
    EXPECT_DOUBLE_EQ(network.get(b)->water_mol, 100);
    EXPECT_EQ(network.balance().current.mol, old_total.current.mol);
    EXPECT_NEAR(network.balance().current.thermal_j, old_total.current.thermal_j, 1e-12);
    ASSERT_TRUE(network.withdraw(b, S::chloride, .005));
    EXPECT_NEAR(network.balance().outgoing.charge_c(), -.005 * faraday_c_mol, 1e-9);
    EXPECT_NEAR(network.balance().residual.charge_c(), 0, 1e-9);
}

TEST(ChemicalSolutions, DilutePHAndNeutralizationConserveChargeAndElements) {
    Network network;
    const auto id = network.create(reference_k, .001);
    ASSERT_TRUE(network.add(id, S::water, *mol_from_kg(S::water, 1)));
    EXPECT_NEAR(network.read(id).ph.value(),7.,1.e-10);
    ASSERT_TRUE(network.add(id, S::proton, .001));
    ASSERT_NE(network.read(id).ph, std::nullopt);
    EXPECT_NEAR(*network.read(id).ph, 3, 1e-8);
    ASSERT_TRUE(network.add(id, S::hydroxide, .0005));
    ASSERT_TRUE(network.enable(id, R::neutralization, true));
    const auto before = network.balance();
    iterate(network, 160);
    EXPECT_NEAR(network.get(id)->amount(S::proton), .0005, 1e-13);
    EXPECT_NEAR(network.get(id)->amount(S::hydroxide), 0, 1e-13);
    const auto after = network.balance();
    EXPECT_GT(after.reaction_heat_j, 0);
    EXPECT_NEAR(after.current.charge_c(), before.current.charge_c(), 1e-9);
    for (auto residue : after.residual.elemental_mol()) EXPECT_NEAR(residue, 0, 1e-10);
    EXPECT_NEAR(after.energy_residual_j(), 0, 1e-7);
    ASSERT_TRUE(network.add(id, S::chloride, .3));
    EXPECT_FALSE(network.read(id).ph);
}

TEST(ChemicalSolutions, ReversibleSaltReachesReferenceSaturation) {
    Network network;
    const auto dissolve = network.create();
    const auto precipitate = network.create();
    for (const auto id : {dissolve, precipitate})
        ASSERT_TRUE(network.add(id, S::water, *mol_from_kg(S::water, 1)));
    ASSERT_TRUE(network.add(dissolve, S::salt, 8));
    ASSERT_TRUE(network.add(precipitate, S::sodium, 8));
    ASSERT_TRUE(network.add(precipitate, S::chloride, 7));
    ASSERT_TRUE(network.enable(dissolve, R::dissolution, true));
    ASSERT_TRUE(network.enable(precipitate, R::precipitation, true));
    iterate(network, 320);
    ASSERT_TRUE(network.read(dissolve).salt_saturation);
    EXPECT_NEAR(*network.read(dissolve).salt_saturation, 1, 1e-11);
    ASSERT_TRUE(network.read(precipitate).salt_saturation);
    EXPECT_NEAR(*network.read(precipitate).salt_saturation, 1, 1e-11);
    EXPECT_GT(network.get(precipitate)->amount(S::salt), 1.3);
    EXPECT_NEAR(network.get(precipitate)->amount(S::sodium) - network.get(precipitate)->amount(S::chloride), 1, 1e-12);
    EXPECT_LT(network.read(dissolve).thermal.kelvin, reference_k);
    EXPECT_GT(network.read(precipitate).thermal.kelvin, reference_k);
    EXPECT_NEAR(network.balance().energy_residual_j(), 0, 1e-7);

    const auto droplet = network.create();
    ASSERT_TRUE(network.add(droplet, S::water, *mol_from_kg(S::water, 1e-9)));
    ASSERT_TRUE(network.add(droplet, S::salt, 8e-9));
    ASSERT_TRUE(network.enable(droplet, R::dissolution, true));
    iterate(network, 320);
    ASSERT_TRUE(network.read(droplet).salt_saturation);
    EXPECT_NEAR(*network.read(droplet).salt_saturation, 1, 1e-11);
}

TEST(ChemicalSolutions, EndothermicStepStopsAtEnergyBoundaryAndResumesWithHeat) {
    Network network;
    const auto vessel = network.create(288.15);
    ASSERT_TRUE(network.add(vessel, S::water, *mol_from_kg(S::water, 1)));
    ASSERT_TRUE(network.add(vessel, S::salt, 1));
    ASSERT_TRUE(network.enable(vessel, R::dissolution, true));
    iterate(network, 10);
    EXPECT_NEAR(network.get(vessel)->amount(S::salt), 1, 1e-12);
    ASSERT_TRUE(network.heat(vessel, 1000));
    iterate(network, 10);
    EXPECT_LT(network.get(vessel)->amount(S::salt), 1);
    EXPECT_GT(network.get(vessel)->amount(S::salt), .70);
    EXPECT_GE(network.read(vessel).thermal.kelvin, 288.15 - 1e-10);
    EXPECT_LT(network.balance().reaction_heat_j, 0);
}

TEST(ChemicalThermal, SingleWaterIdentitySpansIceLiquidAndVapor) {
    Network network;
    const auto r = network.create(263.15);
    ASSERT_TRUE(network.add(r, S::water, *mol_from_kg(S::water, 1)));
    const double initial = network.read(r).inventory.chemical_j();
    ASSERT_TRUE(network.heat(r, 21000 + 166750));
    const auto half = network.read(r);
    EXPECT_NEAR(half.thermal.kelvin, 273.15, 1e-13);
    EXPECT_NEAR(half.thermal.water_fractions[0], .5, 1e-12);
    EXPECT_NEAR(half.thermal.water_fractions[1], .5, 1e-12);
    EXPECT_NEAR(half.inventory.kg(), 1, 1e-12);
    EXPECT_DOUBLE_EQ(half.inventory.chemical_j(), initial);
    ASSERT_TRUE(network.heat(r, 166750 + 418000 + 2257000));
    EXPECT_NEAR(network.read(r).thermal.water_fractions[2], 1, 1e-12);
    EXPECT_NEAR(network.read(r).inventory.kg(), 1, 1e-12);
    EXPECT_NEAR(network.balance().energy_residual_j(), 0, 1e-8);
}

TEST(ChemicalThermal, EnergyExchangeWithExistingThermalExperimentIsAtomic) {
    const World world(small_world());
    Simulation sim(PhysicalTerrain(world), {}, {}, &world);
    const auto c = sim.chemistry().create();
    ASSERT_TRUE(sim.chemistry().add(c, S::water, *mol_from_kg(S::water, 1)));
    auto& lab = sim.thermal().experiment();
    const auto t = lab.add(*thermal_state(Material::water, 1.0, 310.0));
    const double before = lab.get(t)->state.stored_j;
    EXPECT_FALSE(sim.transfer_chemical_heat(c, t, 1e10));
    EXPECT_DOUBLE_EQ(lab.get(t)->state.stored_j, before);
    EXPECT_DOUBLE_EQ(sim.chemistry().read(c).inventory.thermal_j, 0);
    ASSERT_TRUE(sim.transfer_chemical_heat(c, t, 418));
    EXPECT_NEAR(lab.get(t)->state.stored_j, before - 418, 1e-8);
    EXPECT_NEAR(sim.chemistry().read(c).thermal.kelvin, reference_k + .1, 1e-12);
}

TEST(ChemicalSave, ContinuesAnArmedRegionalReactionExactlyFromSavedTick) {
    const World world(small_world());
    const auto prepare = [&](Simulation& s) {
        auto& net = s.chemistry();
        const auto a = net.create(reference_k, 0.005);
        ASSERT_TRUE(net.add(a, S::water, 300));
        ASSERT_TRUE(net.add(a, S::salt, 10));
        ASSERT_TRUE(net.enable(a, R::dissolution, true));
        ASSERT_TRUE(net.locate(a, {0, 0}));
        const auto b = net.create(reference_k, .02);
        ASSERT_TRUE(net.add(b, S::water, 1200));
        ASSERT_TRUE(net.add(b, S::hydrogen, 3));
        ASSERT_TRUE(net.add(b, S::oxygen, 1));
        ASSERT_TRUE(net.enable(b, R::water_synthesis, true));
        ASSERT_TRUE(net.spark(b, 1.5));
    };
    Simulation continuous(PhysicalTerrain(world), {}, {}, &world);
    Simulation interrupted(PhysicalTerrain(world), {}, {}, &world);
    prepare(continuous);
    prepare(interrupted);
    advance_ticks(continuous, 1500);
    advance_ticks(interrupted, 455);
    ASSERT_GT(interrupted.chemistry().get(2)->amount(S::hydrogen), 1);
    using persistence::SnapshotCodec;
    TestFiles files;
    const auto mid = files.path / "mid.xyworld";
    SnapshotCodec::write(mid, {1,2}, world, SnapshotCodec::capture(interrupted));
    auto saved = SnapshotCodec::read(mid);
    auto restored = SnapshotCodec::restore(*saved.world, std::move(saved.simulation));
    ASSERT_EQ(restored->clock().state().mode, RunState::paused);
    ASSERT_EQ(*restored->chemistry().get(2), *interrupted.chemistry().get(2));
    advance_ticks(*restored, 1045);
    EXPECT_EQ(*continuous.chemistry().get(1), *restored->chemistry().get(1));
    EXPECT_EQ(*continuous.chemistry().get(2), *restored->chemistry().get(2));
    const auto full = SnapshotCodec::write(files.path / "full.xyworld", {1,3}, world, SnapshotCodec::capture(continuous));
    const auto resumed = SnapshotCodec::write(files.path / "resumed.xyworld", {1,3}, *saved.world, SnapshotCodec::capture(*restored));
    EXPECT_EQ(full.checksum, resumed.checksum);
}

TEST(ChemicalSave, VersionZeroSevenFixtureLoadsWithExistingWaterAndNoNewMatter) {
    using namespace persistence;
    const auto path = fs::path(__FILE__).parent_path() / "fixtures/universe-0.7.bin";
    auto saved = SnapshotCodec::read(path);
    EXPECT_EQ(saved.world->config().seed, std::numeric_limits<Seed>::max());
    EXPECT_EQ(saved.simulation.clock.ticks, 1);
    EXPECT_EQ(saved.simulation.chemistry.size(), 0);
    ASSERT_NE(saved.simulation.laboratory.get(1), nullptr);
    EXPECT_DOUBLE_EQ(saved.simulation.laboratory.get(1)->state.mass_kg, 1);
    EXPECT_DOUBLE_EQ(phase_reading(saved.simulation.laboratory.get(1)->state).fractions[1], .5);
    TestFiles files;
    const auto next = files.path / "migrated.xyworld";
    SnapshotCodec::write(next, {1,2}, *saved.world, saved.simulation);
    auto migrated = SnapshotCodec::read(next);
    EXPECT_EQ(migrated.simulation.chemistry.size(), 0);
    EXPECT_EQ(migrated.simulation.laboratory.get(1)->state.stored_j, saved.simulation.laboratory.get(1)->state.stored_j);
    EXPECT_EQ(ArchiveReader(path).verify().checksum, saved.archive.checksum);
}
}
}
