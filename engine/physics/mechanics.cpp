#include "engine/physics/mechanics.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace xy {
namespace {
constexpr double contact_tolerance_m = 1e-6;
constexpr double resting_speed_m_s = 1e-7;
constexpr double rebound_threshold_m_s = 0.25;

enum class SurfaceGroup { consolidated, loose, cohesive };

SurfaceGroup group(Material material) {
    const auto* record = find_material(material);
    if (record && record->category == MaterialCategory::consolidated) return SurfaceGroup::consolidated;
    if (material == Material::sand || material == Material::gravel) return SurfaceGroup::loose;
    return SurfaceGroup::cohesive;
}

Vec3 oppose_sliding(Vec3 tangent, double speed, double reduction) {
    if (speed <= reduction) return {};
    return tangent * (1.0 - reduction / speed);
}

WorldMetres horizontal(Vec3 v) { return {v.x, v.y}; }

bool stop_at_wall(Vec3& position, Vec3& velocity, const PhysicalTerrain& terrain) {
    const auto boundary = terrain.clamp(horizontal(position));
    const bool hit_x = position.x != boundary.x;
    const bool hit_y = position.y != boundary.y;
    if (hit_x) velocity.x = 0;
    if (hit_y) velocity.y = 0;
    position.x = boundary.x;
    position.y = boundary.y;
    return hit_x || hit_y;
}
}

Friction reference_friction(Material body, Material surface) {
    using S = SurfaceGroup;
    const auto a = group(body);
    const auto b = group(surface);
    if (a == S::consolidated && b == S::consolidated) return {0.60, 0.45};
    if (a == S::loose || b == S::loose) return {0.50, 0.35};
    return {0.42, 0.30};
}

Mechanics::Mechanics(PhysicalTerrain terrain, PhysicalConstants constants)
    : terrain_(std::move(terrain)), constants_(constants) {
    if (!std::isfinite(constants.gravity_m_s2) || constants.gravity_m_s2 < 0 ||
        !std::isfinite(constants.potential_reference_m)) throw std::invalid_argument("invalid physical constants");
}

std::optional<BodyId> Mechanics::spawn(BodySpec spec) {
    const auto* material = find_material(spec.material);
    if (bodies_.size() >= body_limit || next_id_ == std::numeric_limits<BodyId>::max() ||
        !material || material->state != PhysicalState::solid ||
        !material->properties.dry_bulk_density_kg_m3.value || !std::isfinite(spec.mass_kg) ||
        spec.mass_kg <= 0 || !finite(spec.position_m) || !finite(spec.velocity_m_s) ||
        !(spec.restitution >= 0 && spec.restitution <= 1)) return std::nullopt;
    const auto ground = terrain_.query(horizontal(spec.position_m));
    const double volume = spec.mass_kg / *material->properties.dry_bulk_density_kg_m3.value;
    if (!ground || spec.position_m.z < ground->altitude || volume <= 0 || !std::isfinite(volume) ||
        !std::isfinite(constants_.weight(spec.mass_kg)) || !finite(linear_momentum(spec.mass_kg, spec.velocity_m_s)) ||
        !std::isfinite(kinetic_energy(spec.mass_kg, spec.velocity_m_s) +
                       constants_.potential(spec.mass_kg, spec.position_m.z))) return std::nullopt;
    bodies_.push_back(Body{next_id_, spec, volume, {}, {}, {}, 0, 0, Contact::air, {}, false, true});
    return next_id_++;
}

const Body* Mechanics::find(BodyId id) const {
    const auto found = std::lower_bound(bodies_.begin(), bodies_.end(), id,
                                       [](const Body& body, BodyId key) { return body.id < key; });
    return found != bodies_.end() && found->id == id ? &*found : nullptr;
}

Body* Mechanics::find(BodyId id) { return const_cast<Body*>(std::as_const(*this).find(id)); }

bool Mechanics::remove(BodyId id) {
    const auto* body = find(id);
    if (!body) return false;
    bodies_.erase(bodies_.begin() + (body - bodies_.data()));
    return true;
}

bool Mechanics::apply_force(BodyId id, Vec3 force) {
    auto* body = find(id);
    if (!body || !body->active || !finite(body->pending_force + force)) return false;
    body->pending_force = body->pending_force + force;
    return true;
}

bool Mechanics::apply_pair(BodyId first, BodyId second, Vec3 force_on_first) {
    auto* a = find(first);
    auto* b = find(second);
    if (!a || !b || a == b || !a->active || !b->active) return false;
    const auto force_a = a->pending_force + force_on_first;
    const auto force_b = b->pending_force - force_on_first;
    if (!finite(force_a) || !finite(force_b)) return false;
    a->pending_force = force_a;
    b->pending_force = force_b;
    return true;
}

void Mechanics::update(double dt) {
    if (!std::isfinite(dt) || dt <= 0) throw std::invalid_argument("invalid mechanics timestep");
    for (auto& body : bodies_) {
        if (body.active && !advance(body, dt)) {
            body.active = false;
            body.pending_force = {};
        }
    }
}

bool Mechanics::advance(Body& body, double dt) const {
    const auto& state = body.state;
    const auto old_pos = state.position_m;
    const auto old_velocity = state.velocity_m_s;
    const double mass = state.mass_kg;
    const auto external = body.pending_force;
    const Vec3 applied_acceleration = constants_.gravity() +
        Vec3{external.x / mass, external.y / mass, external.z / mass};
    Vec3 velocity = old_velocity + applied_acceleration * dt;
    if (!finite(velocity)) return false;

    auto contact = Contact::air;
    Friction friction{};
    double loss = 0;
    const auto energy = [&](Vec3 vector) { return kinetic_energy(mass, vector); };

    const auto initial_ground = terrain_.query(horizontal(old_pos));
    if (!initial_ground) return false;
    const auto initial_normal = initial_ground->normal();
    const double approach = dot(velocity, initial_normal);
    const bool supported = old_pos.z <= initial_ground->altitude + contact_tolerance_m &&
                           dot(old_velocity, initial_normal) >= -resting_speed_m_s &&
                           dot(old_velocity, initial_normal) <= resting_speed_m_s && approach <= 0;
    if (supported) {
        friction = reference_friction(state.material, initial_ground->material);
        const Vec3 tangent = velocity - initial_normal * approach;
        const double speed = magnitude(tangent);
        const bool fixed = magnitude(old_velocity) <= resting_speed_m_s &&
                           speed <= friction.static_coefficient * -approach;
        velocity = fixed ? Vec3{} : oppose_sliding(tangent, speed, friction.kinetic_coefficient * -approach);
        if (!fixed) loss += std::max(0.0, energy(tangent) - energy(velocity));
        contact = magnitude(velocity) <= resting_speed_m_s ? Contact::resting : Contact::sliding;
    }

    // Semi-implicit Euler: predict the position using the updated velocity.
    Vec3 position = old_pos + velocity * dt;
    if (!finite(position)) return false;
    auto unconstrained_velocity = velocity;
    const bool wall = stop_at_wall(position, velocity, terrain_);
    if (wall) loss += std::max(0.0, energy(unconstrained_velocity) - energy(velocity));

    const auto ground = horizontal(position) == horizontal(old_pos)
        ? initial_ground : terrain_.query(horizontal(position));
    if (!ground) return false;
    if (position.z <= ground->altitude + (supported ? contact_tolerance_m : 0.0)) {
        const auto normal = ground->normal();
        const double incoming = dot(velocity, normal);
        unconstrained_velocity = velocity;
        const bool impact = incoming < -resting_speed_m_s && (!supported || -incoming > rebound_threshold_m_s);
        position.z = ground->altitude;
        friction = reference_friction(state.material, ground->material);
        if (incoming < 0) {
            const double bounce = impact && -incoming >= rebound_threshold_m_s ? -incoming * state.restitution : 0;
            const auto tangent = velocity - normal * incoming;
            const auto slowed = oppose_sliding(tangent, magnitude(tangent),
                                                friction.kinetic_coefficient * (bounce - incoming));
            velocity = slowed + normal * bounce;
        }
        loss += std::max(0.0, energy(unconstrained_velocity) - energy(velocity));
        const double work = dot(external, position - old_pos);
        // Raising an endpoint to the surface may increase its potential energy.
        // Bound impact energy by the available pre-step energy at the corrected altitude.
        if (impact) {
            const double available = std::max(0.0, energy(old_velocity) +
                constants_.potential_difference(mass, position.z, old_pos.z) + work);
            const double post_impact = energy(velocity);
            if (post_impact > available) velocity = velocity * std::sqrt(available / post_impact);
        }
        // A terrain impulse must respect walls hit during this step.
        unconstrained_velocity = velocity;
        if ((position.x == 0 && velocity.x < 0) ||
            (position.x == terrain_.clamp({terrain_.extent().x, 0}).x && velocity.x > 0)) velocity.x = 0;
        if ((position.y == 0 && velocity.y < 0) ||
            (position.y == terrain_.clamp({0, terrain_.extent().y}).y && velocity.y > 0)) velocity.y = 0;
        loss += std::max(0.0, energy(unconstrained_velocity) - energy(velocity));
        contact = impact ? Contact::impact : (magnitude(velocity) <= resting_speed_m_s ? Contact::resting : Contact::sliding);
    } else {
        contact = Contact::air;
        friction = {};
    }

    const auto acceleration = (velocity - old_velocity) * (1.0 / dt);
    const auto force = force_from_acceleration(mass, acceleration);
    const double work = body.work_j + dot(external, position - old_pos);
    loss += body.lost_j;
    if (!finite(position) || !finite(velocity) || !finite(acceleration) || !finite(force) ||
        !finite(linear_momentum(mass, velocity)) || !std::isfinite(work) || !std::isfinite(loss) ||
        !std::isfinite(energy(velocity) + constants_.potential(mass, position.z))) return false;
    body.state.position_m = position;
    body.state.velocity_m_s = velocity;
    body.acceleration = acceleration;
    body.net_force = force;
    body.pending_force = {};
    body.contact = contact;
    body.friction = friction;
    body.lost_j = loss;
    body.work_j = work;
    body.wall = wall;
    return true;
}

std::optional<BodyReading> Mechanics::inspect(BodyId id) const {
    const auto* body = find(id);
    if (!body) return std::nullopt;
    const auto& state = body->state;
    const auto ground = terrain_.query(horizontal(state.position_m));
    if (!ground) return std::nullopt;
    const double kinetic = kinetic_energy(state.mass_kg, state.velocity_m_s);
    const double potential = constants_.potential(state.mass_kg, state.position_m.z);
    return BodyReading{*body, *ground, linear_momentum(state.mass_kg, state.velocity_m_s),
                       constants_.weight(state.mass_kg), kinetic, potential, kinetic + potential};
}

}
