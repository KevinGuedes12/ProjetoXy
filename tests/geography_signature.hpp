#pragma once

#include "engine/world/terrain/world.hpp"

#include <bit>
#include <cstdint>

namespace xy::testing {

// Fingerprints exclusively the layers that existed before the matter model.
inline std::uint64_t geography_signature(const World& world, std::int64_t step = 1) {
    std::uint64_t hash = 14695981039346656037ULL;
    auto mix = [&](std::uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            hash ^= (value >> shift) & 255u;
            hash *= 1099511628211ULL;
        }
    };
    auto floating = [&](float value) { mix(std::bit_cast<std::uint32_t>(value)); };
    const auto& grid = world.grid().config();
    for (std::int64_t y = 0; y < grid.height; y += step) {
        for (std::int64_t x = 0; x < grid.width; x += step) {
            const auto data = *world.inspect({x, y});
            floating(data.surface.elevation);
            floating(data.surface.slope_degrees);
            mix(static_cast<std::uint32_t>(data.surface.geology));
            mix(static_cast<std::uint32_t>(data.surface.material));
            mix(static_cast<std::uint32_t>(data.surface.water));
            floating(data.surface.water_depth);
            floating(data.water_surface);
            floating(data.drainage_elevation);
            mix(static_cast<std::uint32_t>(data.drainage_direction));
            mix(data.surface.drainage_strength);
            floating(data.macro.continentality);
            floating(data.macro.mountain);
            floating(data.macro.roughness);
            floating(data.environment.temperature_kelvin);
            floating(data.environment.moisture);
            floating(data.environment.light);
            floating(data.environment.water_distance_metres);
        }
    }
    return hash;
}

}
