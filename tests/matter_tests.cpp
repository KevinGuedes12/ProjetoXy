#include "engine/physics/units.hpp"
#include "tests/geography_signature.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {

xy::WorldConfig test_world() {
    xy::WorldConfig config;
    config.grid = {87, 73, 17, 10.};
    config.seed = 425729344589ULL;
    return config;
}

TEST(MaterialCatalog, KeepsLegacyIdsAndRegistersWater) {
    const auto catalog = xy::material_catalog();
    ASSERT_EQ(catalog.size(), 11u);
    constexpr std::array existing{xy::Material::rock, xy::Material::granite, xy::Material::basalt,
        xy::Material::limestone, xy::Material::sandstone, xy::Material::clay, xy::Material::gravel,
        xy::Material::sand, xy::Material::sediment, xy::Material::mineral_soil, xy::Material::water};
    for (std::size_t id = 0; id < catalog.size(); ++id) {
        EXPECT_EQ(static_cast<std::size_t>(existing[id]), id);
        EXPECT_EQ(xy::find_material(existing[id]), &catalog[id]);
        EXPECT_FALSE(catalog[id].name.empty());
        EXPECT_TRUE(xy::valid_material_properties(catalog[id])) << catalog[id].name;
    }
    EXPECT_EQ(catalog[10].state, xy::PhysicalState::liquid);
    EXPECT_EQ(xy::find_material(static_cast<xy::Material>(255)), nullptr);
    EXPECT_EQ(xy::material_name(xy::Material::granite), "Granito");
}

TEST(MaterialCatalog, DistinguishesMissingInapplicableAndApproximateValues) {
    const auto& granite = xy::find_material(xy::Material::granite)->properties;
    const auto& water = xy::find_material(xy::Material::water)->properties;
    EXPECT_EQ(granite.hardness.status, xy::PropertyStatus::unknown);
    EXPECT_FALSE(granite.hardness.value);
    EXPECT_EQ(water.porosity.status, xy::PropertyStatus::not_applicable);
    EXPECT_FALSE(water.porosity.value);
    EXPECT_EQ(water.reference_density_kg_m3.status, xy::PropertyStatus::known);
    EXPECT_EQ(granite.dry_bulk_density_kg_m3.status, xy::PropertyStatus::approximate);
    EXPECT_GT(*granite.compressive_strength_pa.value, *granite.tensile_strength_pa.value);
}

TEST(MaterialCatalog, RejectsInvalidPorosityMissingScalesAndConflictingDensities) {
    const auto sand = *xy::find_material(xy::Material::sand);
    auto altered = sand;
    altered.properties.porosity.value = 1.2;
    EXPECT_FALSE(xy::valid_material_properties(altered));
    altered = sand;
    altered.properties.dry_bulk_density_kg_m3.value = 2'650.;
    EXPECT_FALSE(xy::valid_material_properties(altered));
    altered = sand;
    altered.properties.hardness = {xy::PropertyStatus::approximate, 6.};
    EXPECT_FALSE(xy::valid_material_properties(altered));
    altered.properties.hardness_scale = xy::HardnessScale::mohs;
    EXPECT_TRUE(xy::valid_material_properties(altered));
    altered.properties.internal_friction_degrees.value = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(xy::valid_material_properties(altered));
    altered = sand;
    altered.properties.specific_heat_j_kg_k = {xy::PropertyStatus::unknown, 0.};
    EXPECT_FALSE(xy::valid_material_properties(altered));
}

TEST(MatterMath, AreaConversionsAndCaseA) {
    EXPECT_DOUBLE_EQ(xy::horizontal_area_m2(10.), 100.);
    EXPECT_DOUBLE_EQ(xy::horizontal_area_m2(2.5), 6.25);
    EXPECT_DOUBLE_EQ(xy::si::kilograms_to_tonnes(120000.), 120.);
    EXPECT_DOUBLE_EQ(xy::si::cubic_metres_to_cubic_kilometres(1.e9), 1.);
    const auto volume = xy::layer_volume_m3(100., .8);
    EXPECT_DOUBLE_EQ(volume, 80.);
    EXPECT_DOUBLE_EQ(xy::mass_kg(1500., volume), 120000.);
}

TEST(MatterMath, CaseBAndBulkDensityAreEquivalent) {
    const auto solid = xy::solid_inventory(100., 2500., .40);
    EXPECT_DOUBLE_EQ(solid.bulk_m3, 100.);
    EXPECT_DOUBLE_EQ(solid.pore_m3, 40.);
    EXPECT_DOUBLE_EQ(solid.particle_m3, 60.);
    EXPECT_DOUBLE_EQ(solid.dry_mass_kg, 150000.);
    EXPECT_DOUBLE_EQ(xy::mass_kg(1500., 100.), solid.dry_mass_kg);
    const auto actual = xy::solid_inventory(100., xy::Material::sand);
    const auto& sand = xy::find_material(xy::Material::sand)->properties;
    EXPECT_DOUBLE_EQ(xy::mass_kg(*sand.dry_bulk_density_kg_m3.value, 100.), actual.dry_mass_kg);
}

TEST(MatterMath, CaseCAndCatalogWaterInventory) {
    const auto volume = xy::layer_volume_m3(100., 2.);
    EXPECT_DOUBLE_EQ(volume, 200.);
    EXPECT_DOUBLE_EQ(xy::mass_kg(1000., volume), 200000.);
    const auto water = xy::water_inventory(100., 2.);
    EXPECT_DOUBLE_EQ(water.volume_m3, 200.);
    EXPECT_NEAR(water.mass_kg, 199640., 1.e-8);
    EXPECT_DOUBLE_EQ(xy::water_inventory(100., 0.).mass_kg, 0.);
}

TEST(MatterMath, RejectsNonFiniteNegativeAndOverflowingQuantities) {
    const auto infinity = std::numeric_limits<double>::infinity();
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    const auto huge = std::numeric_limits<double>::max();
    EXPECT_THROW((void)xy::horizontal_area_m2(0.), std::invalid_argument);
    EXPECT_THROW((void)xy::horizontal_area_m2(huge), std::overflow_error);
    EXPECT_THROW((void)xy::layer_volume_m3(100., -1.), std::invalid_argument);
    EXPECT_THROW((void)xy::layer_volume_m3(100., infinity), std::invalid_argument);
    EXPECT_THROW((void)xy::mass_kg(0., 100.), std::invalid_argument);
    EXPECT_THROW((void)xy::mass_kg(huge, 2.), std::overflow_error);
    EXPECT_THROW((void)xy::partition_volume(100., nan), std::invalid_argument);
    EXPECT_THROW((void)xy::partition_volume(100., -.1), std::invalid_argument);
    EXPECT_THROW((void)xy::solid_inventory(100., xy::Material::water), std::invalid_argument);
}

TEST(Strata, CaseDAndAContinuousColumnKeepAltitudeSeparate) {
    const auto c = xy::make_column(450., 20., .8, xy::Material::gravel, xy::Material::granite);
    EXPECT_DOUBLE_EQ(c.surface_m, 450.);
    EXPECT_DOUBLE_EQ(c.lower_boundary_m, 430.);
    EXPECT_DOUBLE_EQ(c.layers[0].thickness_m, .8);
    EXPECT_DOUBLE_EQ(c.layers[1].thickness_m, 19.2);
    EXPECT_DOUBLE_EQ(c.layers[0].bottom_m, c.layers[1].top_m);
    EXPECT_DOUBLE_EQ(c.layers[0].thickness_m + c.layers[1].thickness_m, 20.);
    EXPECT_DOUBLE_EQ(c.layers[1].bottom_m, c.lower_boundary_m);
    const auto exposed = xy::make_column(-36., 20., 0., xy::Material::basalt, xy::Material::basalt);
    EXPECT_DOUBLE_EQ(exposed.layers[0].top_m, exposed.layers[0].bottom_m);
    EXPECT_DOUBLE_EQ(exposed.layers[1].bottom_m, -56.);
    EXPECT_THROW((void)xy::make_column(450., 20., 21., xy::Material::clay, xy::Material::granite), std::invalid_argument);
    EXPECT_THROW((void)xy::make_column(450., 20., -.1, xy::Material::clay, xy::Material::granite), std::invalid_argument);
    EXPECT_THROW((void)xy::make_column(450., 0., 0., xy::Material::clay, xy::Material::granite), std::invalid_argument);
}

TEST(Strata, WorldInventoryMatchesIndividualColumnsAndWaterIsSeparate) {
    auto config = test_world();
    config.seed = 17;
    config.strata.accounted_depth_m = 23.125;
    const xy::World world(config);
    xy::SolidInventory sum;
    xy::WaterInventory water;
    double total{};
    std::size_t wet{};
    std::array<double, static_cast<std::size_t>(xy::Material::count)> masses{}, volumes{};
    for (std::int64_t y = 0; y < config.grid.height; ++y) {
        for (std::int64_t x = 0; x < config.grid.width; ++x) {
            const auto physical = *world.matter_at({x, y});
            const auto surface = *world.surface_at({x, y});
            const auto& layers = physical.geology.layers;
            EXPECT_EQ(layers[0].material, surface.material);
            EXPECT_EQ(layers[1].material, surface.geology);
            EXPECT_GE(layers[0].thickness_m, 0.);
            EXPECT_GE(layers[1].thickness_m, 0.);
            EXPECT_DOUBLE_EQ(layers[0].thickness_m + layers[1].thickness_m, config.strata.accounted_depth_m);
            EXPECT_DOUBLE_EQ(physical.geology.surface_m, surface.elevation);
            EXPECT_NEAR(physical.solids.bulk_m3, 2312.5, 1.e-8);
            EXPECT_DOUBLE_EQ(physical.water.volume_m3, world.cell_area_m2() * surface.water_depth);
            EXPECT_NEAR(physical.total_mass_kg, physical.solids.dry_mass_kg + physical.water.mass_kg, 1.e-8);
            wet += surface.water_depth > 0.f ? 1u : 0u;
            for (std::size_t i = 0; i < layers.size(); ++i) {
                const auto id = static_cast<std::size_t>(layers[i].material);
                masses[id] += physical.layers[i].dry_mass_kg;
                volumes[id] += physical.layers[i].bulk_m3;
            }
            sum.bulk_m3 += physical.solids.bulk_m3;
            sum.particle_m3 += physical.solids.particle_m3;
            sum.pore_m3 += physical.solids.pore_m3;
            sum.dry_mass_kg += physical.solids.dry_mass_kg;
            water.volume_m3 += physical.water.volume_m3;
            water.mass_kg += physical.water.mass_kg;
            total += physical.total_mass_kg;
        }
    }
    EXPECT_GT(wet, 0u);
    const auto& global = world.matter_statistics();
    EXPECT_NEAR(global.solids.bulk_m3, sum.bulk_m3, 1.e-5);
    EXPECT_NEAR(global.solids.particle_m3, sum.particle_m3, 1.e-5);
    EXPECT_NEAR(global.solids.pore_m3, sum.pore_m3, 1.e-5);
    EXPECT_NEAR(global.solids.dry_mass_kg, sum.dry_mass_kg, .01);
    EXPECT_NEAR(global.water.volume_m3, water.volume_m3, 1.e-5);
    EXPECT_NEAR(global.water.mass_kg, water.mass_kg, .01);
    EXPECT_NEAR(global.total_mass_kg, total, .01);
    const auto water_id = static_cast<std::size_t>(xy::Material::water);
    masses[water_id] = water.mass_kg;
    volumes[water_id] = water.volume_m3;
    for (std::size_t i = 0; i < masses.size(); ++i) {
        EXPECT_NEAR(global.by_material[i].mass_kg, masses[i], .01);
        EXPECT_NEAR(global.by_material[i].volume_m3, volumes[i], 1.e-5);
    }
    EXPECT_EQ(world.metrics().strata_bytes, world.grid().cell_count() * 2 + 9*sizeof(xy::RegionalGeology::Node));
    EXPECT_FALSE(world.matter_at({-1, 0}));
    EXPECT_FALSE(world.column_at({config.grid.width, 0}));
}

TEST(Strata, SeedAndCellThicknessAreStableAcrossChunkOrdersAndRegeneration) {
    auto config = test_world();
    const xy::World first(config);
    config.grid.chunk_side = 32;
    auto second = std::make_unique<xy::World>(config);
    std::size_t varied{};
    config.seed ^= 1ULL << 63;
    const xy::World distinct(config);
    for (auto y = config.grid.height; y-- > 0;) {
        for (auto x = config.grid.width; x-- > 0;) {
            const xy::CellCoord cell{x, y};
            const auto original = first.column_at(cell)->layers[0].thickness_m;
            EXPECT_EQ(original, second->column_at(cell)->layers[0].thickness_m);
            varied += original != distinct.column_at(cell)->layers[0].thickness_m ? 1u : 0u;
        }
    }
    EXPECT_GT(varied, 500u);
    second = std::make_unique<xy::World>(config);
    EXPECT_EQ(second->matter_statistics().total_mass_kg, distinct.matter_statistics().total_mass_kg);
    config.strata.accounted_depth_m = .017;
    const xy::World shallow(config);
    EXPECT_LE(shallow.matter_statistics().maximum_cover_m, .017);
    config.strata.accounted_depth_m = std::numeric_limits<double>::infinity();
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
}

TEST(Strata, PreservesVersionTwoGeographyForBaselineSeeds) {
    constexpr std::array seeds{17ULL, 425729344589ULL, 18446744073709551615ULL};
    constexpr std::array fingerprints{0x846f8110ed7d2988ULL, 0x815669dd4809245aULL, 0x83e214bf19b71ca5ULL};
    xy::WorldConfig config;
    config.grid.width = config.grid.height = 96;
    EXPECT_EQ(xy::terrain_generator_version, 2u);
    for (std::size_t i = 0; i < seeds.size(); ++i) {
        config.seed = seeds[i];
        const xy::World world(config);
        EXPECT_EQ(xy::testing::geography_signature(world), fingerprints[i]) << seeds[i];
    }
}

}
