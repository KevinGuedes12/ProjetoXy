#pragma once

#include "engine/materials/material_catalog.hpp"
#include "engine/mathematics/vector3.hpp"
#include "engine/spatial/grid.hpp"

#include <functional>

namespace xy {

class World;

struct TerrainPoint {
    double altitude{};
    WorldMetres gradient{};
    Material material = Material::rock;
    bool water{};

    [[nodiscard]] Vec3 normal() const;
    [[nodiscard]] double slope_radians() const;
};

class PhysicalTerrain {
public:
    using Sample = std::function<TerrainPoint(WorldMetres)>;
    explicit PhysicalTerrain(const World& world);
    PhysicalTerrain(WorldMetres extent, Sample sample);
    [[nodiscard]] std::optional<TerrainPoint> query(WorldMetres point) const;
    const World* source() const { return world_; }
    [[nodiscard]] WorldMetres extent() const { return extent_; }
    [[nodiscard]] WorldMetres clamp(WorldMetres point) const;

private:
    const World* world_{};
    WorldMetres extent_;
    WorldMetres upper_;
    Sample sample_;
};

}
