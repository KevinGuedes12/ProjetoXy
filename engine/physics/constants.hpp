#pragma once

#include "engine/mathematics/vector3.hpp"

namespace xy {

struct PhysicalConstants {
    static constexpr unsigned version = 1;
    double gravity_m_s2 = 9.81;
    double potential_reference_m = 0.0;

    [[nodiscard]] constexpr Vec3 gravity() const { return {0, 0, -gravity_m_s2}; }
    [[nodiscard]] constexpr double weight(double mass) const { return mass * gravity_m_s2; }
    [[nodiscard]] constexpr double potential_difference(double mass, double from_z, double to_z) const {
        return weight(mass) * (to_z - from_z);
    }
    [[nodiscard]] constexpr double potential(double mass, double z) const {
        return potential_difference(mass, potential_reference_m, z);
    }
};

}
