#include "engine/physics/terrain.hpp"

#include "engine/world/terrain/world.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace xy {
namespace {
struct Axis {
    std::int64_t lower, upper;
    double fraction, derivative;
};

Axis interpolate_axis(double metres, double scale, std::int64_t count) {
    const double coordinate = metres / scale - 0.5;
    const double index = std::clamp(coordinate, 0.0, static_cast<double>(count - 1));
    const auto lower = static_cast<std::int64_t>(index);
    const auto upper = std::min(lower + 1, count - 1);
    return {lower, upper, index - lower, coordinate >= 0 && upper > lower ? 1.0 / scale : 0.0};
}

TerrainPoint from_world(const World& world, WorldMetres point) {
    const auto& grid = world.grid();
    const auto& config = grid.config();
    const auto x = interpolate_axis(point.x, config.metres_per_cell, config.width);
    const auto y = interpolate_axis(point.y, config.metres_per_cell, config.height);
    const auto surface = *world.surface_at(*grid.cell_at(point));
    const double nw = *world.altitude_at({x.lower, y.lower});
    const double ne = *world.altitude_at({x.upper, y.lower});
    const double sw = *world.altitude_at({x.lower, y.upper});
    const double se = *world.altitude_at({x.upper, y.upper});
    const double north = std::lerp(nw, ne, x.fraction);
    const double south = std::lerp(sw, se, x.fraction);
    return {std::lerp(north, south, y.fraction),
            {std::lerp(ne - nw, se - sw, y.fraction) * x.derivative, (south - north) * y.derivative},
            surface.material, surface.water != WaterKind::dry};
}
}

Vec3 TerrainPoint::normal() const {
    return normalized({-gradient.x, -gradient.y, 1.0});
}

double TerrainPoint::slope_radians() const {
    return std::atan(std::hypot(gradient.x, gradient.y));
}

PhysicalTerrain::PhysicalTerrain(const World& world)
    : PhysicalTerrain(world.grid().extent(), [&world](WorldMetres point) { return from_world(world, point); }) { world_=&world; }

PhysicalTerrain::PhysicalTerrain(WorldMetres extent, Sample sample)
    : extent_(extent), upper_{std::nextafter(extent.x, 0.0), std::nextafter(extent.y, 0.0)},
      sample_(std::move(sample)) {
    if (!std::isfinite(extent.x) || !std::isfinite(extent.y) || extent.x <= 0 || extent.y <= 0 || !sample_)
        throw std::invalid_argument("invalid physical terrain");
}

std::optional<TerrainPoint> PhysicalTerrain::query(WorldMetres point) const {
    if (!(point.x >= 0 && point.y >= 0 && point.x < extent_.x && point.y < extent_.y)) return std::nullopt;
    auto result = sample_(point);
    if (!std::isfinite(result.altitude) || !std::isfinite(result.gradient.x) || !std::isfinite(result.gradient.y))
        return std::nullopt;
    return result;
}

WorldMetres PhysicalTerrain::clamp(WorldMetres p) const {
    return {std::clamp(p.x, 0.0, upper_.x), std::clamp(p.y, 0.0, upper_.y)};
}

}
