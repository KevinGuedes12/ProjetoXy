#include "engine/world/terrain/world.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>

namespace {

xy::WorldConfig small_world() {
    xy::WorldConfig config;
    config.grid = {70, 45, 16, 10.0};
    config.seed = 425729344589ULL;
    return config;
}

TEST(Configuration, DefaultWorldExtent) {
    const xy::Grid grid;
    EXPECT_EQ(grid.config().width, 4096);
    EXPECT_EQ(grid.config().height, 4096);
    EXPECT_EQ(grid.cell_count(), 16'777'216u);
    EXPECT_EQ(grid.chunk_count(), 16'384u);
    EXPECT_DOUBLE_EQ(grid.extent().x, 40'960.0);
    EXPECT_DOUBLE_EQ(grid.extent().y, 40'960.0);
    EXPECT_EQ(grid.chunk({0, 0})->size(), 1024u);
}

TEST(Configuration, RejectsInvalidDimensionsScaleAndStorage) {
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(xy::Grid({0, 32, 16, 10.0}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({32, -1, 16, 10.0}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({32, 32, 0, 10.0}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({32, 32, 16, -1.0}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({32, 32, 16, nan}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({32, 32, 16, 1e308}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({INT64_MAX, 32, 16, 10.0}), std::invalid_argument);
    EXPECT_THROW(xy::Grid({INT32_MAX, INT32_MAX, 16, 10.0}), std::length_error);
    auto config = small_world();
    config.max_terrain_bytes = 1;
    EXPECT_THROW((void)xy::World(config), std::length_error);
}

TEST(Configuration, RejectsInvalidNoiseParameters) {
    auto config = small_world();
    config.terrain.octaves = 0;
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
    config.terrain.octaves = 12;
    config.terrain.lacunarity = 8.0f;
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
    config = small_world();
    config.terrain.minimum_metres = config.terrain.maximum_metres;
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
}

TEST(Spatial, ConvertsContinuousMetresAndCells) {
    const xy::Grid grid(small_world().grid);
    EXPECT_EQ(grid.cell_at({327.5, 164.2}), (xy::CellCoord{32, 16}));
    EXPECT_EQ(grid.cell_center({32, 16}), (xy::WorldMetres{325.0, 165.0}));
    EXPECT_EQ(grid.cell_at(*grid.cell_center({69, 44})), (xy::CellCoord{69, 44}));
    EXPECT_EQ(grid.chunk_at({32, 17}), (xy::ChunkCoord{2, 1}));
    EXPECT_EQ(grid.local_at({32, 17}), (xy::LocalCell{0, 1}));
    EXPECT_EQ(grid.global_cell({2, 1}, {0, 1}), (xy::CellCoord{32, 17}));
}

TEST(Spatial, ChunkIdentityAndPartialChunkPacking) {
    const xy::Grid grid(small_world().grid);
    EXPECT_EQ(grid.chunk_dimensions(), (xy::ChunkCoord{5, 3}));
    EXPECT_EQ(grid.chunk({4, 2})->id, 14u);
    EXPECT_EQ(grid.chunk({4, 2})->origin, (xy::CellCoord{64, 32}));
    EXPECT_EQ(grid.chunk({4, 2})->size(), 78u);
    std::vector<bool> occupied(grid.cell_count());
    for (std::int64_t y = 0; y < 45; ++y) {
        for (std::int64_t x = 0; x < 70; ++x) {
            const auto index = grid.storage_index({x, y});
            ASSERT_TRUE(index);
            ASSERT_LT(*index, occupied.size());
            ASSERT_FALSE(occupied[*index]);
            occupied[*index] = true;
        }
    }
    EXPECT_TRUE(std::all_of(occupied.begin(), occupied.end(), [](bool value) { return value; }));
}

TEST(Spatial, HandlesExclusiveWorldAndChunkBoundaries) {
    const xy::Grid grid(small_world().grid);
    EXPECT_EQ(grid.cell_at({0.0, 0.0}), (xy::CellCoord{0, 0}));
    EXPECT_EQ(grid.cell_at({std::nextafter(700.0, 0.0), 449.99}), (xy::CellCoord{69, 44}));
    EXPECT_FALSE(grid.cell_at({700.0, 450.0}));
    EXPECT_FALSE(grid.cell_at({-0.001, 0.0}));
    EXPECT_FALSE(grid.cell_at({0.0, std::numeric_limits<double>::quiet_NaN()}));
    EXPECT_FALSE(grid.cell_center({70, 0}));
    EXPECT_FALSE(grid.global_cell({4, 2}, {6, 0}));
    EXPECT_FALSE(grid.global_cell({4, 2}, {0, 13}));
    EXPECT_FALSE(grid.chunk({5, 0}));
}

TEST(World, InvalidQueriesAreEmpty) {
    const xy::World world(small_world());
    EXPECT_FALSE(world.altitude_at({-1, 0}));
    EXPECT_FALSE(world.altitude_at({70, 44}));
    EXPECT_FALSE(world.chunk({-1, 1}));
    EXPECT_FALSE(world.chunk({4, 3}));
}

TEST(Seed, UsesTheEntireUnsigned64BitRange) {
    EXPECT_EQ(xy::parse_seed("0"), 0u);
    EXPECT_EQ(xy::parse_seed("18446744073709551615"), UINT64_MAX);
    EXPECT_FALSE(xy::parse_seed("18446744073709551616"));
    EXPECT_FALSE(xy::parse_seed("-1"));
    EXPECT_FALSE(xy::parse_seed("123x"));
    EXPECT_FALSE(xy::parse_seed(""));
}

TEST(Seed, StableIndependentStreams) {
    xy::RandomStream stream(0);
    EXPECT_EQ(stream.next(), 0xe220a8397b1dcdafULL);
    EXPECT_EQ(stream.next(), 0x6e789e6aa1b965f4ULL);
    const auto first = xy::derive_seed(123, 1, 1);
    EXPECT_EQ(first, xy::derive_seed(123, 1, 1));
    EXPECT_NE(first, xy::derive_seed(123, 2, 1));
    EXPECT_NE(first, xy::derive_seed(123, 1, 2));
}

TEST(Terrain, SameSeedAndConfigurationGiveIdenticalCells) {
    const auto config = small_world();
    const xy::World first(config);
    const xy::World again(config);
    for (std::int64_t y = 0; y < 45; ++y) {
        for (std::int64_t x = 0; x < 70; ++x) {
            EXPECT_EQ(again.altitude_at({x, y}), first.altitude_at({x, y}));
        }
    }
}

TEST(Terrain, DifferentHighSeedBitsChangeTerrain) {
    auto config = small_world();
    const xy::World first(config);
    config.seed ^= 1ULL << 63;
    const xy::World different(config);
    EXPECT_FALSE(std::ranges::equal(first.chunk({2, 1})->altitudes, different.chunk({2, 1})->altitudes));
}

TEST(Terrain, ChunkGenerationOrderIsIndependent) {
    const auto config = small_world();
    const xy::World world(config);
    const auto generator = xy::make_terrain_generator(world.grid(), config.terrain, config.seed);
    const auto dimensions = world.grid().chunk_dimensions();
    for (auto y = dimensions.y; y-- > 0;) {
        for (auto x = dimensions.x; x-- > 0;) {
            const auto expected = *world.chunk({x, y});
            std::vector<float> values(expected.layout.size());
            generator->generate(expected.layout, values);
            EXPECT_TRUE(std::ranges::equal(values, expected.altitudes));
        }
    }
}

TEST(Terrain, DirectAndStoredGenerationAgreeAcrossChunkEdges) {
    auto config = small_world();
    const xy::World tiled(config);
    const auto generator = xy::make_terrain_generator(tiled.grid(), config.terrain, config.seed);
    config.grid.chunk_side = 31;
    const xy::World alternate(config);
    for (std::int64_t y = 0; y < config.grid.height; ++y) {
        for (std::int64_t x = 0; x < config.grid.width; ++x) {
            const xy::CellCoord cell{x, y};
            EXPECT_EQ(tiled.altitude_at(cell), generator->sample(cell));
            EXPECT_EQ(tiled.altitude_at(cell), alternate.altitude_at(cell));
        }
    }
}

TEST(Terrain, HeightsStayInsideConfiguredLimits) {
    auto config = small_world();
    config.terrain.minimum_metres = -20.0f;
    config.terrain.maximum_metres = 30.0f;
    const xy::World world(config);
    const auto values = world.chunk({1, 1})->altitudes;
    for (const auto height : values) {
        EXPECT_GE(height, -20.0f);
        EXPECT_LE(height, 30.0f);
    }
}

TEST(World, SafelyRegeneratesAndReleasesStorage) {
    auto config = small_world();
    std::unique_ptr<xy::World> world;
    for (int pass = 0; pass < 20; ++pass) {
        config.seed = static_cast<xy::Seed>(pass);
        world = std::make_unique<xy::World>(config);
        EXPECT_EQ(world->config().seed, config.seed);
        EXPECT_EQ(world->metrics().elevation_bytes, 70u * 45u * sizeof(float));
        EXPECT_GT(world->metrics().estimated_terrain_bytes, world->metrics().elevation_bytes);
        EXPECT_GE(world->metrics().generation_ms, 0.0);
    }
    world.reset();
    EXPECT_FALSE(world);
}

TEST(Configuration, FiniteWorldRefusesExpansion) {
    auto config = small_world();
    config.grid.width = xy::world_max_side + 1;
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
    config.grid.width = 15;
    config.grid.height = xy::world_max_side + 1;
    EXPECT_THROW((void)xy::World(config), std::invalid_argument);
}

TEST(Geography, CalculatesSlopeOnInclinedPlaneAndAtEdges) {
    const xy::Grid grid({5, 4, 2, 10.0});
    std::vector<float> heights(grid.cell_count());
    for (std::int64_t y = 0; y < 4; ++y) {
        for (std::int64_t x = 0; x < 5; ++x) {
            heights[*grid.storage_index({x, y})] = static_cast<float>(3 * x + 4 * y);
        }
    }
    for (const auto cell : {xy::CellCoord{0, 0}, xy::CellCoord{2, 2}, xy::CellCoord{4, 3}}) {
        const auto gradient = xy::terrain_gradient(grid, heights, cell);
        EXPECT_DOUBLE_EQ(gradient.dx, .3);
        EXPECT_DOUBLE_EQ(gradient.dy, .4);
        EXPECT_NEAR(gradient.degrees(), 26.565051, 1.e-4);
    }
}

TEST(Hydrology, OceanFollowsBordersAndBasinRequiresSupply) {
    const xy::Grid grid({9, 8, 3, 10.0});
    std::vector<float> heights(grid.cell_count(), 10.f);
    auto put = [&](xy::CellCoord cell, float value) { heights[*grid.storage_index(cell)] = value; };
    put({0, 3}, -5.f);
    put({1, 3}, -3.f);
    put({2, 3}, -1.f);
    for (int y = 4; y < 6; ++y) {
        for (int x = 5; x < 7; ++x) { put({x, y}, -4.f); }
    }
    const auto original = heights;
    xy::HydrologyConfig parameters;
    parameters.minimum_lake_cells = 4;
    parameters.minimum_lake_depth = 3.f;
    parameters.minimum_lake_supply = 1;
    const std::array<std::uint8_t, 1> rain{10}, drought{0};
    const auto flood = xy::generate_drainage(grid, heights, rain, parameters);
    const auto dry = xy::generate_drainage(grid, heights, drought, parameters);
    EXPECT_EQ(heights, original);
    EXPECT_EQ(flood.water[3 * 9 + 2], xy::WaterKind::ocean);
    EXPECT_EQ(flood.depth(3 * 9 + 2, -1.f), 1.f);
    EXPECT_EQ(flood.water[4 * 9 + 5], xy::WaterKind::lake);
    EXPECT_EQ(flood.surface(4 * 9 + 5, -4.f), 10.f);
    EXPECT_EQ(flood.depth(4 * 9 + 5, -4.f), 14.f);
    EXPECT_EQ(dry.water[4 * 9 + 5], xy::WaterKind::dry);
    EXPECT_EQ(dry.depth(4 * 9 + 5, -4.f), 0.f);
    const auto counts = xy::connected_regions(grid, flood.water);
    EXPECT_EQ(counts[static_cast<unsigned>(xy::WaterKind::ocean)], 1u);
    EXPECT_EQ(counts[static_cast<unsigned>(xy::WaterKind::lake)], 1u);
}

TEST(Hydrology, RoutesReachOutletsWithoutCyclesAndDryRoutesStayDry) {
    const xy::Grid grid({12, 9, 4, 10.0});
    std::vector<float> heights(grid.cell_count());
    for (std::int64_t y = 0; y < 9; ++y) {
        for (std::int64_t x = 0; x < 12; ++x) {
            heights[*grid.storage_index({x, y})] = static_cast<float>(10 + 2 * x + std::abs(y - 4));
        }
    }
    xy::HydrologyConfig config;
    config.river_runoff = 28;
    const std::array<std::uint8_t, 1> available{8}, none{0};
    const auto flow = xy::generate_drainage(grid, heights, available, config);
    const auto drought = xy::generate_drainage(grid, heights, none, config);
    EXPECT_GT(std::ranges::count(flow.water, xy::WaterKind::river), 0);
    EXPECT_EQ(std::ranges::count(drought.water, xy::WaterKind::river), 0);
    for (std::size_t i = 0; i < heights.size(); ++i) {
        auto current = i;
        for (std::size_t passes = 0; ; ++passes) {
            ASSERT_LT(passes, heights.size());
            const xy::CellCoord cell{static_cast<std::int64_t>(current % 12), static_cast<std::int64_t>(current / 12)};
            const auto downstream = xy::receiver(cell, flow.directions[current], grid);
            EXPECT_EQ(flow.directions[current], drought.directions[current]);
            if (!downstream) { break; }
            const auto next = static_cast<std::size_t>(downstream->y * 12 + downstream->x);
            EXPECT_LE(flow.spill_height(next), flow.spill_height(current));
            current = next;
        }
    }
}

TEST(Geography, CoordinatesAndAllSurfaceLayersAreIndependentOfChunkTiling) {
    auto config = small_world();
    const xy::World first(config);
    config.grid.chunk_side = 32;
    const xy::World second(config);
    for (std::int64_t y = 0; y < config.grid.height; ++y) {
        for (std::int64_t x = 0; x < config.grid.width; ++x) {
            const auto a = *first.inspect({x, y}), b = *second.inspect({x, y});
            EXPECT_EQ(a.surface.elevation, b.surface.elevation);
            EXPECT_EQ(a.surface.slope_degrees, b.surface.slope_degrees);
            EXPECT_EQ(a.surface.geology, b.surface.geology);
            EXPECT_EQ(a.surface.material, b.surface.material);
            EXPECT_EQ(a.surface.water, b.surface.water);
            EXPECT_EQ(a.drainage_direction, b.drainage_direction);
            EXPECT_EQ(a.water_surface, b.water_surface);
            EXPECT_EQ(a.macro.mountain, b.macro.mountain);
        }
    }
    EXPECT_FALSE(first.inspect({70, 0}));
    EXPECT_FALSE(first.inspect({0, -1}));
}

TEST(Geography, TwentySeedsKeepAllLayersValidAndProduceDifferentWorlds) {
    xy::WorldConfig config;
    config.grid = {128, 96, 32, 10.0};
    const auto area = static_cast<std::uint32_t>(config.grid.width * config.grid.height);
    std::set<double> means;
    std::set<std::uint32_t> land_areas;
    for (xy::Seed seed = 0; seed < 20; ++seed) {
        config.seed = seed;
        const xy::World world(config);
        const auto& stats = world.statistics();
        means.insert(stats.mean_elevation);
        land_areas.insert(stats.water_cells[0]);
        EXPECT_EQ(std::accumulate(stats.material_cells.begin(), stats.material_cells.end(), 0u), area);
        EXPECT_EQ(std::accumulate(stats.water_cells.begin(), stats.water_cells.end(), 0u), area);
        EXPECT_EQ(std::accumulate(stats.slope_cells.begin(), stats.slope_cells.end(), 0u), area);
        for (std::int64_t y = 0; y < config.grid.height; ++y) {
            for (std::int64_t x = 0; x < config.grid.width; ++x) {
                const auto cell = *world.inspect({x, y});
                const auto& ground = cell.surface;
                ASSERT_TRUE(std::isfinite(ground.elevation));
                ASSERT_TRUE(std::isfinite(ground.slope_degrees));
                ASSERT_TRUE(std::isfinite(cell.environment.temperature_kelvin));
                ASSERT_GE(cell.environment.moisture, 0.f);
                ASSERT_LE(cell.environment.moisture, 1.f);
                ASSERT_LT(ground.geology, xy::Material::clay);
                ASSERT_LT(ground.material, xy::Material::count);
                if (ground.material < xy::Material::clay) { ASSERT_EQ(ground.material, ground.geology); }
                ASSERT_GE(ground.water_depth, 0.f);
                ASSERT_EQ(ground.water_depth > 0.f, ground.water != xy::WaterKind::dry);
            }
        }
    }
    EXPECT_EQ(means.size(), 20u);
    EXPECT_GT(land_areas.size(), 3u);
}

}
