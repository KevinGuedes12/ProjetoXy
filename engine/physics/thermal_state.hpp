#pragma once

#include "engine/materials/material_catalog.hpp"
#include "engine/materials/water_thermal.hpp"

#include <array>
#include <cmath>

namespace xy {

inline constexpr double thermal_reference_k = 273.15;
inline constexpr double thermal_limit_k = 2000.0;
inline constexpr double thermal_mass_limit_kg = 1e15;
inline constexpr double thermal_mass_min_kg = 1e-9;

enum class PhaseChoice { equilibrium, solid, liquid, gas };

[[nodiscard]] inline bool valid_kelvin(double k) { return std::isfinite(k) && k >= 0; }
[[nodiscard]] inline std::optional<double> kelvin_from_celsius(double c) {
    const double k = c + thermal_reference_k;
    return valid_kelvin(k) ? std::optional(k) : std::nullopt;
}
[[nodiscard]] inline double celsius_from_kelvin(double k) { return k - thermal_reference_k; }
[[nodiscard]] inline double thermal_capacity(double mass, double specific_heat) { return mass * specific_heat; }
[[nodiscard]] inline double sensible_heat(double mass, double specific_heat, double delta_k) {
    return thermal_capacity(mass, specific_heat) * delta_k;
}
[[nodiscard]] inline double latent_heat(double transformed_mass, double latent_j_kg) {
    return transformed_mass * latent_j_kg;
}

struct ThermalState {
    static constexpr unsigned version = 1;
    Material material{};
    double mass_kg{};
    // Sensible energy for dry solids, or constant-pressure enthalpy for water.
    double stored_j{};
};

struct PhaseReading {
    double kelvin{};
    std::array<double, 3> fractions{};
    std::optional<double> specific_heat;
    double conductivity{};
    double latent_j{};
};

[[nodiscard]] std::optional<ThermalState> thermal_state(Material material, double mass,
    double kelvin, PhaseChoice phase = PhaseChoice::equilibrium);
[[nodiscard]] PhaseReading phase_reading(const ThermalState& state);
[[nodiscard]] double lower_stored_j(const ThermalState& state);
[[nodiscard]] double upper_stored_j(const ThermalState& state);
[[nodiscard]] double minimum_specific_heat(Material material);

}
