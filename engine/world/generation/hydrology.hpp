#pragma once

#include "engine/spatial/grid.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace xy {

enum class WaterKind : std::uint8_t { dry, ocean, lake, river };
enum class FlowDir : std::uint8_t { north, east, south, west, outlet };

struct HydrologyConfig {
    float sea_level = 0.f;
    std::uint32_t minimum_lake_cells = 80;
    float minimum_lake_depth = 3.f;
    std::uint32_t minimum_lake_supply = 7;
    std::uint32_t river_runoff = 18500;
};

struct Drainage {
    static constexpr std::uint16_t sea_bin = 32768;
    static constexpr float step_metres = .25f;
    static constexpr int runoff_stride = 32;

    float sea_level{};
    std::vector<std::uint16_t> spill;
    std::vector<FlowDir> directions;
    std::vector<std::uint8_t> strength;
    std::vector<WaterKind> water;

    [[nodiscard]] float spill_height(std::size_t index) const noexcept;
    [[nodiscard]] float depth(std::size_t index, float terrain) const noexcept;
    [[nodiscard]] float surface(std::size_t index, float terrain) const noexcept;
    [[nodiscard]] std::size_t bytes() const noexcept;
};

using StageProgress = std::function<void(float)>;

// Raw terrain uses the Grid chunk storage order. Hydrology rasters use row-major order.
[[nodiscard]] Drainage generate_drainage(const Grid& grid, std::span<const float> terrain,
    std::span<const std::uint8_t> runoff, const HydrologyConfig& config, const StageProgress& progress = {});
[[nodiscard]] std::array<std::uint32_t, 4> connected_regions(const Grid& grid,
    std::span<const WaterKind> water, const StageProgress& progress = {});
[[nodiscard]] std::optional<CellCoord> receiver(CellCoord cell, FlowDir direction, const Grid& grid) noexcept;

}
