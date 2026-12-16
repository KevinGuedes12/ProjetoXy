#pragma once

#include "engine/core/seed.hpp"
#include "engine/spatial/grid.hpp"

#include <memory>
#include <span>

namespace xy {

inline constexpr std::uint32_t terrain_generator_version = 2;

struct TerrainConfig {
    double frequency = 0.009;
    int octaves = 3;
    float lacunarity = 2.0f;
    float gain = 0.5f;
    float amplitude_metres = 46.0f;
    double spatial_scale_metres = 10.0;
    float minimum_metres = -1600.0f;
    float maximum_metres = 2650.0f;
};

struct MacroSample {
    float continentality;
    float mountain;
    float roughness;
};

class TerrainGenerator {
public:
    virtual ~TerrainGenerator() = default;

    // Coordinates and layout come from the Grid used to construct this generator.
    [[nodiscard]] virtual float sample(CellCoord cell) const noexcept = 0;
    [[nodiscard]] virtual MacroSample macro_at(CellCoord cell) const noexcept = 0;
    [[nodiscard]] virtual std::size_t estimated_bytes() const noexcept = 0;
    virtual void generate(const ChunkLayout& layout, std::span<float> output) const = 0;
};

[[nodiscard]] std::unique_ptr<TerrainGenerator> make_terrain_generator(
    const Grid& grid, const TerrainConfig& config, Seed seed);

}
