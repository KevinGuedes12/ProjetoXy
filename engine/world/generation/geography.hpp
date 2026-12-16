#pragma once

#include "engine/core/seed.hpp"
#include "engine/materials/material_catalog.hpp"
#include "engine/world/generation/hydrology.hpp"

#include <string_view>

namespace xy {

enum class Landform : std::uint8_t { plain, gentle, slope, steep, ridge, depression, valley };

[[nodiscard]] std::string_view water_name(WaterKind kind) noexcept;
[[nodiscard]] std::string_view landform_name(Landform landform) noexcept;

struct TerrainGradient {
    double dx, dy;
    [[nodiscard]] float degrees() const noexcept;
};

[[nodiscard]] TerrainGradient terrain_gradient(const Grid& grid, std::span<const float> packed,
                                                CellCoord cell) noexcept;

struct EnvironmentSample {
    float temperature_kelvin;
    float moisture;
    float light;
    float water_distance_metres; // -1 when the world has no surface water.
};

struct WaterDistance {
    static constexpr int stride = 16;
    int columns{}, rows{};
    float metres_per_cell{};
    std::vector<std::uint16_t> distance;
    [[nodiscard]] float sample(CellCoord cell) const noexcept;
};

struct EnvironmentMap {
    static constexpr int stride = 32;
    int columns{}, rows{};
    std::vector<EnvironmentSample> samples;
    [[nodiscard]] EnvironmentSample sample(CellCoord cell) const noexcept;
};

[[nodiscard]] std::vector<std::uint8_t> runoff_field(const Grid& grid, Seed seed);
[[nodiscard]] std::vector<Material> generate_geology(const Grid& grid, Seed seed, const StageProgress& progress);
[[nodiscard]] WaterDistance distance_to_water(const Grid& grid, std::span<const WaterKind> water);
[[nodiscard]] std::vector<Material> generate_surface(const Grid& grid, Seed seed, std::span<const float> terrain,
    std::span<const std::uint8_t> slopes, std::span<const Material> geology, const Drainage& drainage,
    const WaterDistance& distance, const StageProgress& progress);
[[nodiscard]] EnvironmentMap generate_environment(const Grid& grid, Seed seed, std::span<const float> terrain,
    const WaterDistance& distance, std::span<const std::uint8_t> runoff);

}
