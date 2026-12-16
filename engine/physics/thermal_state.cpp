#include "engine/physics/thermal_state.hpp"

#include <algorithm>

namespace xy {
namespace {

using W = WaterThermal;

double water_enthalpy(double k, PhaseChoice phase) {
    if (k < W::melting_k || (k == W::melting_k && phase == PhaseChoice::solid))
        return W::ice_cp * (k - W::melting_k);
    if (k < W::boiling_k || (k == W::boiling_k && phase != PhaseChoice::gas))
        return W::fusion + W::liquid_cp * (k - W::melting_k);
    return W::saturated_vapour_h + W::vapour_cp * (k - W::boiling_k);
}

bool compatible_phase(double k, PhaseChoice phase) {
    switch (phase) {
        case PhaseChoice::equilibrium: return true;
        case PhaseChoice::solid: return k <= W::melting_k;
        case PhaseChoice::liquid: return k >= W::melting_k && k <= W::boiling_k;
        case PhaseChoice::gas: return k >= W::boiling_k;
    }
    return false;
}
}

std::optional<ThermalState> thermal_state(Material material, double mass, double k, PhaseChoice phase) {
    const auto* record = find_material(material);
    if (!record || !(mass >= thermal_mass_min_kg && mass <= thermal_mass_limit_kg) ||
        !valid_kelvin(k) || k > thermal_limit_k) return std::nullopt;
    const auto& props = record->properties;
    if (!props.specific_heat_j_kg_k.value || !props.thermal_conductivity_w_m_k.value) return std::nullopt;
    if (material == Material::water) {
        if (!compatible_phase(k, phase)) return std::nullopt;
        return ThermalState{material, mass, mass * water_enthalpy(k, phase)};
    }
    if (phase != PhaseChoice::solid && phase != PhaseChoice::equilibrium) return std::nullopt;
    return ThermalState{material, mass, sensible_heat(mass, *props.specific_heat_j_kg_k.value, k - thermal_reference_k)};
}

PhaseReading phase_reading(const ThermalState& state) {
    if (state.mass_kg == 0) return {};
    const auto h = state.stored_j / state.mass_kg;
    if (state.material != Material::water) {
        const auto& p = find_material(state.material)->properties;
        const auto cp = *p.specific_heat_j_kg_k.value;
        return {std::max(0.0, thermal_reference_k + h / cp), {1, 0, 0}, cp,
            *p.thermal_conductivity_w_m_k.value, 0};
    }
    if (h <= 0)
        return {std::max(0.0, W::melting_k + h / W::ice_cp), {1, 0, 0}, W::ice_cp, W::ice_k, 0};
    if (h < W::fusion) {
        const auto liquid = h / W::fusion;
        return {W::melting_k, {1 - liquid, liquid, 0}, {},
            1 / ((1 - liquid) / W::ice_k + liquid / W::liquid_k), state.stored_j};
    }
    if (h <= W::saturated_liquid_h)
        return {W::melting_k + (h - W::fusion) / W::liquid_cp, {0, 1, 0}, W::liquid_cp,
            W::liquid_k, latent_heat(state.mass_kg, W::fusion)};
    if (h < W::saturated_vapour_h) {
        const auto gas = (h - W::saturated_liquid_h) / W::vaporization;
        return {W::boiling_k, {0, 1 - gas, gas}, {},
            1 / ((1 - gas) / W::liquid_k + gas / W::vapour_k),
            latent_heat(state.mass_kg, W::fusion + gas * W::vaporization)};
    }
    return {W::boiling_k + (h - W::saturated_vapour_h) / W::vapour_cp, {0, 0, 1},
        W::vapour_cp, W::vapour_k, latent_heat(state.mass_kg, W::fusion + W::vaporization)};
}

double lower_stored_j(const ThermalState& state) {
    const auto cp = state.material == Material::water ? W::ice_cp : minimum_specific_heat(state.material);
    return -sensible_heat(state.mass_kg, cp, thermal_reference_k);
}

double upper_stored_j(const ThermalState& state) {
    if (state.material == Material::water) return state.mass_kg * water_enthalpy(thermal_limit_k, PhaseChoice::gas);
    return sensible_heat(state.mass_kg, minimum_specific_heat(state.material), thermal_limit_k - thermal_reference_k);
}

double minimum_specific_heat(Material material) {
    if (material == Material::water) return W::vapour_cp;
    return *find_material(material)->properties.specific_heat_j_kg_k.value;
}

}
