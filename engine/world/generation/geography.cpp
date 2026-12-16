#include "engine/world/generation/geography.hpp"
#include "engine/world/generation/fields.hpp"

#include <limits>
#include <numbers>

namespace xy {
namespace {

using generation::Noise;
using generation::smooth;

constexpr std::uint64_t hydrology_seed = 0x485944524f4c4f47ULL;
constexpr std::uint64_t geology_seed = 0x47454f4c4f475958ULL;
constexpr std::uint64_t material_seed = 0x4d4154455249414cULL;
constexpr std::uint64_t environment_seed = 0x454e5649524f4e4dULL;
constexpr auto unknown_distance = std::numeric_limits<std::uint16_t>::max();

float ground(const Grid& grid, std::span<const float> values, CellCoord cell) noexcept {
    return values[grid.storage_index_unchecked(cell)];
}

WorldMetres metres(CellCoord cell, double scale) noexcept {
    return {(static_cast<double>(cell.x) + .5) * scale, (static_cast<double>(cell.y) + .5) * scale};
}

}

std::string_view water_name(WaterKind kind) noexcept {
    constexpr std::array<std::string_view, 4> names{"Seco", "Oceano", "Lago", "Rio inicial"};
    return names[static_cast<std::size_t>(kind)];
}

std::string_view landform_name(Landform landform) noexcept {
    constexpr std::array<std::string_view, 7> names{
        "Superfície plana", "Inclinação suave", "Encosta moderada", "Encosta íngreme",
        "Crista", "Depressão", "Vale"};
    return names[static_cast<std::size_t>(landform)];
}

float TerrainGradient::degrees() const noexcept {
    return static_cast<float>(std::atan(std::sqrt(dx * dx + dy * dy)) * (180.0 / std::numbers::pi));
}

TerrainGradient terrain_gradient(const Grid& grid, std::span<const float> values, CellCoord cell) noexcept {
    const auto& g = grid.config();
    const auto left = std::max<std::int64_t>(0, cell.x - 1);
    const auto right = std::min(g.width - 1, cell.x + 1);
    const auto top = std::max<std::int64_t>(0, cell.y - 1);
    const auto bottom = std::min(g.height - 1, cell.y + 1);
    return {
        left == right ? 0.0 : (ground(grid, values, {right, cell.y}) - ground(grid, values, {left, cell.y})) /
                              ((right - left) * g.metres_per_cell),
        top == bottom ? 0.0 : (ground(grid, values, {cell.x, bottom}) - ground(grid, values, {cell.x, top})) /
                              ((bottom - top) * g.metres_per_cell)};
}

std::vector<std::uint8_t> runoff_field(const Grid& grid, Seed seed) {
    constexpr int step = Drainage::runoff_stride;
    const auto& g = grid.config();
    const int columns = (static_cast<int>(g.width) + step - 1) / step;
    const int rows = (static_cast<int>(g.height) + step - 1) / step;
    const Noise moisture(seed, hydrology_seed, 1.0 / 18300.0, 3, .43f);
    RandomStream climate(derive_seed(seed, hydrology_seed + 1, 1));
    const auto bias = static_cast<float>(climate.next() >> 40) / 16777216.f * .62f - .30f;
    std::vector<std::uint8_t> result(static_cast<std::size_t>(columns * rows));
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const auto p = metres({std::min<std::int64_t>(g.width - 1, x * step + step / 2),
                                   std::min<std::int64_t>(g.height - 1, y * step + step / 2)}, g.metres_per_cell);
            const auto contribution = smooth(-.55f, .56f, moisture(p.x, p.y) + bias);
            result[y * columns + x] = static_cast<std::uint8_t>(std::round(14.f * contribution));
        }
    }
    return result;
}

std::vector<Material> generate_geology(const Grid& grid, Seed seed, const StageProgress& progress) {
    const auto& g = grid.config();
    const Noise body(seed, geology_seed, 1.0 / 10300.0, 3, .38f);
    const Noise facies(seed, geology_seed + 1, 1.0 / 7300.0, 3, .40f);
    const Noise deformation(seed, geology_seed + 2, 1.0 / 12100.0);
    generation::Field<2, 16> rock_fields(static_cast<int>(g.width), static_cast<int>(g.height));
    for (int y = 0; y < rock_fields.rows(); ++y) {
        for (int x = 0; x < rock_fields.columns(); ++x) {
            const auto p = metres({rock_fields.cell_x(x), rock_fields.cell_y(y)}, g.metres_per_cell);
            const auto warp = deformation(p.x, p.y) * 1700.f;
            rock_fields.node(x, y) = {body(p.x + warp, p.y), facies(p.x, p.y - warp)};
        }
    }

    std::vector<Material> ids(grid.cell_count());
    for (int y = 0; y < g.height; ++y) {
        if (progress && y % 32 == 0) { progress(static_cast<float>(y) / static_cast<float>(g.height)); }
        for (int x = 0; x < g.width; ++x) {
            const auto [rock, spread] = rock_fields.sample(x, y);
            auto material = Material::rock;
            if (rock > .14f) {
                material = spread > .05f + rock * .21f ? Material::basalt : Material::granite;
            } else if (rock < -.11f) {
                material = spread > -.08f + rock * .17f ? Material::limestone : Material::sandstone;
            }
            ids[static_cast<std::size_t>(y * g.width + x)] = material;
        }
    }
    return ids;
}

float WaterDistance::sample(CellCoord cell) const noexcept {
    if (distance.front() == unknown_distance) { return -1.f; }
    const auto x = std::max(0, static_cast<int>(cell.x) - stride / 2);
    const auto y = std::max(0, static_cast<int>(cell.y) - stride / 2);
    const auto left = x / stride, top = y / stride;
    const auto right = std::min(left + 1, columns - 1), bottom = std::min(top + 1, rows - 1);
    const auto tx = static_cast<float>(x % stride) / stride, ty = static_cast<float>(y % stride) / stride;
    const auto above = std::lerp(static_cast<float>(distance[top * columns + left]),
                                 static_cast<float>(distance[top * columns + right]), tx);
    const auto below = std::lerp(static_cast<float>(distance[bottom * columns + left]),
                                 static_cast<float>(distance[bottom * columns + right]), tx);
    return std::lerp(above, below, ty) * stride * metres_per_cell;
}

WaterDistance distance_to_water(const Grid& grid, std::span<const WaterKind> water) {
    const auto& g = grid.config();
    constexpr auto step = WaterDistance::stride;
    WaterDistance result;
    result.columns = (static_cast<int>(g.width) + step - 1) / step;
    result.rows = (static_cast<int>(g.height) + step - 1) / step;
    result.metres_per_cell = static_cast<float>(g.metres_per_cell);
    result.distance.assign(static_cast<std::size_t>(result.columns * result.rows), unknown_distance);
    for (int row = 0; row < result.rows; ++row) {
        for (int col = 0; col < result.columns; ++col) {
            const auto last_y = std::min<std::int64_t>(g.height, (row + 1) * step);
            const auto last_x = std::min<std::int64_t>(g.width, (col + 1) * step);
            auto& target = result.distance[row * result.columns + col];
            for (auto y = static_cast<std::int64_t>(row * step); y < last_y && target != 0; ++y) {
                const auto first = water.begin() + y * g.width + col * step;
                const auto last = water.begin() + y * g.width + last_x;
                if (std::any_of(first, last, [](WaterKind kind) { return kind != WaterKind::dry; })) { target = 0; }
            }
        }
    }
    auto& d = result.distance;
    const auto width = result.columns;
    auto propagate = [&](int index, int other) {
        if (d[other] != unknown_distance) { d[index] = std::min(d[index], static_cast<std::uint16_t>(d[other] + 1)); }
    };
    for (int y = 0; y < result.rows; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto index = y * width + x;
            if (x > 0) { propagate(index, index - 1); }
            if (y > 0) { propagate(index, index - width); }
        }
    }
    for (int y = result.rows - 1; y >= 0; --y) {
        for (int x = width - 1; x >= 0; --x) {
            const auto index = y * width + x;
            if (x + 1 < width) { propagate(index, index + 1); }
            if (y + 1 < result.rows) { propagate(index, index + width); }
        }
    }
    return result;
}

std::vector<Material> generate_surface(const Grid& grid, Seed seed, std::span<const float> terrain,
    std::span<const std::uint8_t> slopes, std::span<const Material> geology, const Drainage& drainage,
    const WaterDistance& distance, const StageProgress& progress) {
    const auto& g = grid.config();
    const Noise cover(seed, material_seed, 1.0 / 1800.0, 3, .43f);
    const Noise grain(seed, material_seed + 1, 1.0 / 820.0, 2, .42f);
    generation::Field<2, 8> fields(static_cast<int>(g.width), static_cast<int>(g.height));
    for (int y = 0; y < fields.rows(); ++y) {
        for (int x = 0; x < fields.columns(); ++x) {
            const auto p = metres({fields.cell_x(x), fields.cell_y(y)}, g.metres_per_cell);
            fields.node(x, y) = {cover(p.x, p.y), grain(p.x, p.y)};
        }
    }
    std::vector<Material> result(grid.cell_count());
    for (int y = 0; y < g.height; ++y) {
        if (progress && y % 32 == 0) { progress(static_cast<float>(y) / static_cast<float>(g.height)); }
        for (int x = 0; x < g.width; ++x) {
            const auto i = static_cast<std::size_t>(y * g.width + x);
            const auto [cover_value, coarse] = fields.sample(x, y);
            const auto height = ground(grid, terrain, {x, y});
            const auto near_water = distance.sample({x, y});
            const auto wet = drainage.water[i] != WaterKind::dry;
            const auto grade = slopes[i] * .5f;
            const auto water_depth = wet ? drainage.depth(i, height) : 0.f;
            const auto damp = near_water < 0.f ? 0.f : 1.f - smooth(0.f, 900.f, near_water);
            const auto hard = geology[i] == Material::granite || geology[i] == Material::basalt;
            const auto sedimentary = geology[i] == Material::sandstone || geology[i] == Material::limestone;
            const auto soil_depth = std::max(0.f, .65f + cover_value * .8f + damp * .25f -
                grade * .027f - smooth(750.f, 2000.f, height) * .28f - (hard ? .15f : .0f));
            if ((grade > 14.f && soil_depth < .25f + coarse * .16f) ||
                (soil_depth < .20f && cover_value < -.22f)) {
                result[i] = geology[i];
            } else if (wet && (water_depth > 7.f + coarse * 7.f || drainage.water[i] == WaterKind::lake)) {
                result[i] = cover_value < -.12f && grade < 9.f ? Material::clay : Material::sediment;
            } else if (grade < 10.f + coarse * 5.f && ((damp > .70f && height < drainage.sea_level + 17.f) ||
                      (sedimentary && coarse > .48f)) && coarse + (hard ? -.20f : .14f) > .02f) {
                result[i] = Material::sand;
            } else if (grade > 9.f + cover_value * 10.f || coarse > .40f ||
                       (drainage.water[i] == WaterKind::river && coarse > -.15f)) {
                result[i] = Material::gravel;
            } else if (grade < 15.f && cover_value + damp * .27f > .38f) {
                result[i] = Material::clay;
            } else {
                result[i] = wet || (damp > .68f && coarse < -.20f) ? Material::sediment : Material::mineral_soil;
            }
        }
    }
    return result;
}

EnvironmentMap generate_environment(const Grid& grid, Seed seed, std::span<const float> terrain,
                                    const WaterDistance& distance, std::span<const std::uint8_t> runoff) {
    constexpr int step = EnvironmentMap::stride;
    const auto& g = grid.config();
    EnvironmentMap result;
    result.columns = (static_cast<int>(g.width) + step - 1) / step;
    result.rows = (static_cast<int>(g.height) + step - 1) / step;
    result.samples.resize(static_cast<std::size_t>(result.columns * result.rows));
    const Noise climate(seed, environment_seed, 1.0 / 19700.0, 2, .45f);
    const Noise light(seed, environment_seed + 1, 1.0 / 13600.0, 2, .45f);
    for (int y = 0; y < result.rows; ++y) {
        for (int x = 0; x < result.columns; ++x) {
            const CellCoord cell{std::min<std::int64_t>(g.width - 1, x * step + step / 2),
                                 std::min<std::int64_t>(g.height - 1, y * step + step / 2)};
            const auto p = metres(cell, g.metres_per_cell);
            const auto height = ground(grid, terrain, cell);
            const auto to_water = distance.sample(cell);
            const auto proximity = to_water < 0.f ? 0.f : 1.f - smooth(0.f, 4100.f, to_water);
            const auto index = static_cast<std::size_t>(y * result.columns + x);
            const auto latitude = static_cast<float>(cell.y) / static_cast<float>(g.height);
            const auto moisture = std::clamp(.04f + runoff[index] * .044f + proximity * .30f, 0.f, 1.f);
            const auto sun = std::clamp(.68f + light(p.x, p.y) * .18f - moisture * .15f, 0.f, 1.f);
            const auto temperature = 291.f - latitude * 4.f - std::max(0.f, height) * .0065f + climate(p.x, p.y) * 4.f;
            result.samples[index] = {temperature, moisture, sun, to_water};
        }
    }
    return result;
}

EnvironmentSample EnvironmentMap::sample(CellCoord cell) const noexcept {
    return samples[static_cast<std::size_t>(cell.y / stride * columns + cell.x / stride)];
}

}
