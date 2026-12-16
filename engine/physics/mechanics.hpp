#pragma once

#include "engine/physics/constants.hpp"
#include "engine/physics/terrain.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace xy {

namespace persistence { struct SnapshotCodec; }

using BodyId = std::uint64_t;

struct BodySpec {
    Material material = Material::granite;
    double mass_kg = 10;
    Vec3 position_m{}, velocity_m_s{};
    double restitution = 0;
};

struct Friction {
    double static_coefficient{}, kinetic_coefficient{};
};

enum class Contact { air, resting, sliding, impact };

struct Body {
    static constexpr unsigned version = 1;
    BodyId id;
    BodySpec state;
    double volume_m3;
    Vec3 acceleration{}, net_force{}, pending_force{};
    double lost_j{}, work_j{};
    Contact contact = Contact::air;
    Friction friction;
    bool wall{}, active = true;
};

struct BodyReading {
    Body body;
    TerrainPoint terrain;
    Vec3 momentum;
    double weight_n, kinetic_j, potential_j, mechanical_j;
};

[[nodiscard]] constexpr Vec3 force_from_acceleration(double mass, Vec3 acceleration) { return acceleration * mass; }
[[nodiscard]] constexpr Vec3 linear_momentum(double mass, Vec3 velocity) { return velocity * mass; }
[[nodiscard]] constexpr double kinetic_energy(double mass, Vec3 velocity) {
    return 0.5 * mass * dot(velocity, velocity);
}
[[nodiscard]] Friction reference_friction(Material body, Material surface);

class Mechanics {
public:
    static constexpr std::size_t body_limit = 10000;
    explicit Mechanics(PhysicalTerrain terrain, PhysicalConstants constants = {});
    [[nodiscard]] std::optional<BodyId> spawn(BodySpec spec);
    bool remove(BodyId id);
    bool apply_force(BodyId id, Vec3 force);
    bool apply_pair(BodyId first, BodyId second, Vec3 force_on_first);
    void update(double step_seconds);
    [[nodiscard]] std::optional<BodyReading> inspect(BodyId id) const;
    [[nodiscard]] const Body* body(BodyId id) const { return find(id); }
    [[nodiscard]] std::span<const Body> bodies() const { return bodies_; }
    [[nodiscard]] const PhysicalTerrain& terrain() const { return terrain_; }

private:
    friend struct persistence::SnapshotCodec;
    [[nodiscard]] Body* find(BodyId id);
    [[nodiscard]] const Body* find(BodyId id) const;
    bool advance(Body& body, double dt) const;
    PhysicalTerrain terrain_;
    PhysicalConstants constants_;
    std::vector<Body> bodies_;
    BodyId next_id_ = 1;
};

}
