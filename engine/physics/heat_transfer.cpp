#include "engine/physics/heat_transfer.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace xy {
namespace {

auto endpoints(const HeatContact& link) { return std::pair(link.first, link.second); }

bool valid(const ThermalState& state) {
    return thermal_state(state.material, state.mass_kg, thermal_reference_k).has_value() &&
        state.stored_j >= lower_stored_j(state) && state.stored_j <= upper_stored_j(state);
}

// Small roundoff at a physical bound can arise after proportional mass splits.
bool inside(ThermalState& state) {
    if (state.mass_kg == 0) return state.stored_j == 0;
    const auto low = lower_stored_j(state);
    const auto high = upper_stored_j(state);
    const double tolerance = 8 * std::numeric_limits<double>::epsilon() * std::max(std::abs(low), high);
    if (!(state.stored_j >= low - tolerance && state.stored_j <= high + tolerance)) return false;
    state.stored_j = std::clamp(state.stored_j, low, high);
    return true;
}

double mass_in_new_phase(const PhaseReading& before, const PhaseReading& after, double mass) {
    return 0.5 * mass * (std::abs(before.fractions[0] - after.fractions[0]) +
        std::abs(before.fractions[1] - after.fractions[1]) + std::abs(before.fractions[2] - after.fractions[2]));
}

double conductance(const HeatContact& link, double first_k, double second_k) {
    if (first_k <= 0 || second_k <= 0) return 0;
    return link.area_m2 / (link.first_distance_m / first_k + link.second_distance_m / second_k);
}

}

long double Balance::relative_error(long double actual) const {
    const auto scale = std::max(1.L, std::abs(initial) + std::abs(incoming) + std::abs(outgoing));
    return std::abs(residual(actual)) / scale;
}

ReservoirId ThermalNetwork::insert(ThermalState inventory, bool initial) {
    if (reservoirs_.size() >= reservoir_limit || !valid(inventory)) return 0;
    reservoirs_.push_back({inventory, phase_reading(inventory).kelvin, 0, 0, 0});
    (initial ? mass_.initial : mass_.incoming) += inventory.mass_kg;
    (initial ? energy_.initial : energy_.incoming) += inventory.stored_j;
    return static_cast<ReservoirId>(reservoirs_.size());
}

ReservoirId ThermalNetwork::add_initial(ThermalState inventory) {
    if (boundary_ != ThermalBoundary::open || elapsed_s_ != 0 || mass_.incoming != 0 || mass_.outgoing != 0 ||
        energy_.incoming != 0 || energy_.outgoing != 0 || mass_.internal != 0) return 0;
    return insert(inventory, true);
}

ReservoirId ThermalNetwork::add(ThermalState inventory) {
    return boundary_ == ThermalBoundary::open ? insert(inventory, false) : 0;
}

const Reservoir* ThermalNetwork::get(ReservoirId id) const {
    return id > 0 && id <= reservoirs_.size() ? &reservoirs_[id - 1] : nullptr;
}

Reservoir* ThermalNetwork::get_mutable(ReservoirId id) {
    return const_cast<Reservoir*>(std::as_const(*this).get(id));
}

bool ThermalNetwork::withdraw(ReservoirId id, double mass) {
    if (boundary_ != ThermalBoundary::open) return false;
    auto* reservoir = get_mutable(id);
    if (!reservoir || !(mass >= thermal_mass_min_kg && mass <= reservoir->state.mass_kg)) return false;
    const auto& original = reservoir->state;
    const double remaining = original.mass_kg - mass;
    if (remaining == original.mass_kg || (remaining > 0 && remaining < thermal_mass_min_kg)) return false;
    const double taken = original.stored_j * (mass / original.mass_kg);
    ThermalState next{original.material, remaining, remaining == 0 ? 0.0 : original.stored_j - taken};
    if (!inside(next)) return false;
    reservoir->state = next;
    mass_.outgoing += mass;
    energy_.outgoing += taken;
    last_transfer_ = {id, 0, mass, taken};
    return true;
}

bool ThermalNetwork::transfer(ReservoirId from, ReservoirId to, double mass) {
    auto* source = get_mutable(from);
    auto* target = get_mutable(to);
    if (!source || !target || source == target || source->state.material != target->state.material ||
        !(mass >= thermal_mass_min_kg && mass <= source->state.mass_kg)) return false;
    const auto a = source->state;
    const auto b = target->state;
    const double remaining = a.mass_kg - mass;
    const double combined = b.mass_kg + mass;
    if (remaining == a.mass_kg || combined == b.mass_kg || combined > thermal_mass_limit_kg ||
        (remaining > 0 && remaining < thermal_mass_min_kg)) return false;
    const double carried = a.stored_j * (mass / a.mass_kg);
    ThermalState next_source{a.material, remaining, remaining == 0 ? 0.0 : a.stored_j - carried};
    ThermalState next_target{b.material, combined, b.stored_j + carried};
    if (!inside(next_source) || !inside(next_target)) return false;
    if (a.material == Material::water) {
        const auto incoming = phase_reading(a);
        const auto old = phase_reading(b);
        PhaseReading before;
        for (std::size_t i = 0; i < 3; ++i)
            before.fractions[i] = (incoming.fractions[i] * mass + old.fractions[i] * b.mass_kg) / combined;
        transformed_kg_ += mass_in_new_phase(before, phase_reading(next_target), combined);
    }
    source->state = next_source;
    target->state = next_target;
    mass_.internal += mass;
    last_transfer_ = {from, to, mass, carried};
    return true;
}

void ThermalNetwork::set_energy(Reservoir& reservoir, double energy) {
    auto& state = reservoir.state;
    if (state.material == Material::water) {
        const auto previous = phase_reading(state);
        state.stored_j = energy;
        transformed_kg_ += mass_in_new_phase(previous, phase_reading(state), state.mass_kg);
    } else {
        state.stored_j = energy;
    }
}

bool ThermalNetwork::apply_energy(ReservoirId id, double joules) {
    auto* reservoir = get_mutable(id);
    if (boundary_ == ThermalBoundary::isolated || !reservoir || reservoir->state.mass_kg == 0 ||
        !std::isfinite(joules)) return false;
    const auto& state = reservoir->state;
    ThermalState next{state.material, state.mass_kg, state.stored_j + joules};
    if (!inside(next)) return false;
    set_energy(*reservoir, next.stored_j);
    if (joules >= 0) {
        energy_.incoming += joules;
        reservoir->added_j += joules;
    } else {
        energy_.outgoing -= joules;
        reservoir->removed_j -= joules;
    }
    return true;
}

bool ThermalNetwork::set_power(ReservoirId id, double watts) {
    auto* reservoir = get_mutable(id);
    if (!reservoir || !(std::abs(watts) <= 1e12) ||
        (watts != 0 && (boundary_ == ThermalBoundary::isolated || reservoir->state.mass_kg == 0))) return false;
    powered_ -= reservoir->power_w != 0;
    reservoir->power_w = watts;
    powered_ += watts != 0;
    return true;
}

bool ThermalNetwork::connect(ReservoirId first, ReservoirId second, double area, double d1, double d2) {
    if (!get(first) || !get(second) || first == second || !std::isfinite(area) || !std::isfinite(d1) ||
        !std::isfinite(d2) || area < 1e-12 || d1 < 1e-9 || d2 < 1e-9 ||
        !(area / (d1 + d2) <= 1e9) || !std::isfinite(d1 + d2)) return false;
    if (first > second) {
        std::swap(first, second);
        std::swap(d1, d2);
    }
    const auto key = std::pair(first, second);
    auto it = std::lower_bound(contacts_.begin(), contacts_.end(), key,
        [](const HeatContact& link, auto pair) { return endpoints(link) < pair; });
    if (it != contacts_.end() && endpoints(*it) == key) {
        it->area_m2 = area;
        it->first_distance_m = d1;
        it->second_distance_m = d2;
        return true;
    }
    if (contacts_.size() >= contact_limit) return false;
    contacts_.insert(it, {first, second, area, d1, d2, 0, 0});
    return true;
}

bool ThermalNetwork::disconnect(ReservoirId first, ReservoirId second) {
    const auto key = std::minmax(first, second);
    const auto pair = std::pair(key.first, key.second);
    const auto it = std::lower_bound(contacts_.begin(), contacts_.end(), pair,
        [](const HeatContact& link, auto target) { return endpoints(link) < target; });
    if (it == contacts_.end() || endpoints(*it) != pair) return false;
    contacts_.erase(it);
    return true;
}

std::optional<HeatContact> ThermalNetwork::contact(ReservoirId first, ReservoirId second) const {
    const auto key = std::minmax(first, second);
    const auto pair = std::pair(key.first, key.second);
    const auto it = std::lower_bound(contacts_.begin(), contacts_.end(), pair,
        [](const HeatContact& link, auto target) { return endpoints(link) < target; });
    if (it == contacts_.end() || endpoints(*it) != pair) return std::nullopt;
    if (first < second) return *it;
    return HeatContact{first, second, it->area_m2, it->second_distance_m, it->first_distance_m,
        -it->transferred_j, -it->last_w};
}

std::optional<double> ThermalNetwork::equilibrium(ReservoirId first, ReservoirId second) const {
    const auto* a = get(first);
    const auto* b = get(second);
    if (!a || !b || a == b || a->state.mass_kg == 0 || b->state.mass_kg == 0) return std::nullopt;
    const auto p = phase_reading(a->state);
    const auto q = phase_reading(b->state);
    if (!p.specific_heat || !q.specific_heat) return std::nullopt;
    const double c1 = thermal_capacity(a->state.mass_kg, *p.specific_heat);
    const double c2 = thermal_capacity(b->state.mass_kg, *q.specific_heat);
    const double equilibrium = (c1 * p.kelvin + c2 * q.kelvin) / (c1 + c2);
    const auto same_phase = [equilibrium](const ThermalState& state, const PhaseReading& reading) {
        if (state.material != Material::water) return true;
        if (reading.fractions[0] == 1) return equilibrium <= WaterThermal::melting_k;
        if (reading.fractions[2] == 1) return equilibrium >= WaterThermal::boiling_k;
        return equilibrium >= WaterThermal::melting_k && equilibrium <= WaterThermal::boiling_k;
    };
    return same_phase(a->state, p) && same_phase(b->state, q) ? std::optional(equilibrium) : std::nullopt;
}

void ThermalNetwork::apply_power(double seconds) {
    if (powered_ == 0 || boundary_ == ThermalBoundary::isolated) return;
    for (std::size_t i = 0; i < reservoirs_.size(); ++i) {
        const auto& r = reservoirs_[i];
        if (r.power_w == 0 || r.state.mass_kg == 0) continue;
        const auto& s = r.state;
        const double change = std::clamp(r.power_w * seconds, lower_stored_j(s) - s.stored_j,
                                         upper_stored_j(s) - s.stored_j);
        apply_energy(static_cast<ReservoirId>(i + 1), change);
    }
}

void ThermalNetwork::prepare_contacts() {
    // Snapshot all temperatures before calculating any pair transfer.
    for (std::size_t i = 0; i < reservoirs_.size(); ++i) {
        const auto phase = phase_reading(reservoirs_[i].state);
        scratch_[i] = {phase.kelvin, phase.conductivity, 0, 0};
    }
    for (std::size_t i = 0; i < contacts_.size(); ++i) {
        const auto& link = contacts_[i];
        auto& a = scratch_[link.first - 1];
        auto& b = scratch_[link.second - 1];
        auto& g = conductances_[i];
        g = conductance(link, a.conductivity, b.conductivity);
        a.rate += g;
        b.rate += g;
    }
    for (std::size_t i = 0; i < reservoirs_.size(); ++i) {
        const auto& state = reservoirs_[i].state;
        if (state.mass_kg > 0)
            scratch_[i].rate /= thermal_capacity(state.mass_kg, minimum_specific_heat(state.material));
    }
}

void ThermalNetwork::exchange(double seconds, double full_step) {
    for (std::size_t i = 0; i < contacts_.size(); ++i) {
        auto& link = contacts_[i];
        auto& a = scratch_[link.first - 1];
        auto& b = scratch_[link.second - 1];
        const double g = conductances_[i];
        if (g == 0 || a.temperature == b.temperature) continue;
        const double stiffness = seconds * (a.rate + b.rate);
        const double attenuation = stiffness < 1e-6 ? 1.0 - stiffness * 0.5 : -std::expm1(-stiffness) / stiffness;
        const double q = g * seconds * (a.temperature - b.temperature) * attenuation;
        a.energy_delta -= q;
        b.energy_delta += q;
        link.transferred_j += q;
        link.last_w += q / full_step;
        energy_.internal += std::abs(q);
    }
    for (std::size_t i = 0; i < reservoirs_.size(); ++i) {
        if (scratch_[i].energy_delta == 0) continue;
        auto& r = reservoirs_[i];
        auto next = r.state;
        next.stored_j = static_cast<double>(next.stored_j + scratch_[i].energy_delta);
        if (!inside(next)) throw std::logic_error("thermal integration exceeded the admissible energy interval");
        set_energy(r, next.stored_j);
    }
}

void ThermalNetwork::update(double seconds) {
    if (!(seconds > 0 && seconds <= 1e6)) throw std::invalid_argument("invalid thermal interval");
    apply_power(seconds);
    if (!contacts_.empty()) {
        scratch_.resize(reservoirs_.size());
        conductances_.resize(contacts_.size());
        for (auto& link : contacts_) link.last_w = 0;
        prepare_contacts();
        const auto stiffest = std::ranges::max_element(scratch_, {}, &Scratch::rate)->rate;
        // Near a latent plateau re-evaluate conductivity before spending the
        // full interval. The reference is still the scheduler's thermal step.
        int minimum=1;
        for(const auto& link:contacts_) {
            const auto a=link.first-1, b=link.second-1;
            const double gap=std::abs(scratch_[a].temperature-scratch_[b].temperature);
            if(gap>30) minimum=2;
            if(gap>0) for(auto i:{a,b}) {
                const auto& s=reservoirs_[i].state;
                if(s.material!=Material::water || !s.mass_kg) continue;
                const auto h=s.stored_j/s.mass_kg;
                if((h>=0 && h<=WaterThermal::fusion) ||
                   (h>=WaterThermal::saturated_liquid_h && h<=WaterThermal::saturated_vapour_h))
                    minimum=2;
            }
            if(minimum>1) break;
        }
        const int steps=static_cast<int>(std::clamp(std::ceil(2*seconds*stiffest),double(minimum),16.0));
        const double substep = seconds / steps;
        for (int i = 0; i < steps; ++i) {
            if (i != 0) prepare_contacts();
            exchange(substep, seconds);
        }
    }
    elapsed_s_ += seconds;
}

ThermalTotals ThermalNetwork::totals() const {
    ThermalTotals result;
    long double water_error{}, solid_error{};
    double min = std::numeric_limits<double>::infinity();
    for (const auto& r : reservoirs_) {
        const auto& s = r.state;
        if (s.mass_kg == 0) continue;
        const auto p = phase_reading(s);
        ++result.reservoirs;
        min = std::min(min, p.kelvin);
        result.max_k = std::max(result.max_k, p.kelvin);
        result.mass_kg += s.mass_kg;
        for (std::size_t phase = 0; phase < p.fractions.size(); ++phase)
            result.phases_kg[phase] += static_cast<long double>(p.fractions[phase]) * s.mass_kg;
        auto& sum = s.material == Material::water ? result.enthalpy_j : result.sensible_j;
        auto& error = s.material == Material::water ? water_error : solid_error;
        const auto delta = s.stored_j - error;
        const auto next = sum + delta;
        error = (next - sum) - delta;
        sum = next;
    }
    if (result.reservoirs) result.min_k = min;
    return result;
}

std::size_t ThermalNetwork::memory_bytes() const {
    return reservoirs_.capacity() * sizeof(Reservoir) + contacts_.capacity() * sizeof(HeatContact) +
        scratch_.capacity() * sizeof(Scratch) + conductances_.capacity() * sizeof(double);
}

}
