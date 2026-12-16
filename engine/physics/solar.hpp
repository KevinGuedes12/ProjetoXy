#pragma once

#include "engine/mathematics/vector3.hpp"
#include "engine/physics/thermal_state.hpp"
#include "engine/spatial/grid.hpp"
#include <vector>

namespace xy {
class World;

namespace solar {
inline constexpr unsigned version = 1;
inline constexpr double sigma = 5.670374419e-8;
struct Planet {
    double day_s = 86400, year_days = 365.2422, tilt_deg = 23.44, irradiance = 1361;
    double latitude_deg = -23.5, epoch_s = 43200, space_k = 3;
    bool valid() const;
    bool operator==(const Planet&) const = default;
};
enum class Season { spring, summer, autumn, winter };
enum class Daylight { normal, polar_day, polar_night, horizon };

struct Sky {
    std::uint64_t year{}, day{}, ordinal{};
    double local_s{}, longitude_deg{}, rotation_deg{}, declination_deg{}, hour_angle_deg{};
    double height_deg{}, azimuth_deg{}, sunrise_s{-1}, sunset_s{-1}, daylight_s{};
    Season season{};
    Daylight daylight{};
    Vec3 direction; // east, north, up
    double beam{};
    double incident(Vec3 normal = {0,0,1}) const;
};

Sky sky(const Planet& planet, double elapsed_s);
Vec3 oriented_normal(double inclination_deg, double azimuth_deg);
Vec3 terrain_normal(const World& world, CellCoord cell);
RadiativeProperties properties(Material material, double frozen_fraction = 0);
double emission(double kelvin, double emissivity, double reference_k);

struct Budget {
    long double incident{}, reflected{}, absorbed{}, emitted{};
    long double net() const { return absorbed - emitted; }
    Budget& operator+=(const Budget& other);
    bool operator==(const Budget&) const = default;
};
Budget partition(double flux, double area, double seconds, double albedo);
struct Exchange {
    Budget budget;
    double stored_j{};
    bool in_range{true};
};
// Implicit emission. Optical coefficients are held fixed throughout one step.
Exchange exchange(ThermalState state, RadiativeProperties optics, double flux, double area,
                  double seconds, double reference_k);

struct Sample {
    ThermalState state;
    RadiativeProperties optics;
    bool phase_optics{};
};
struct Reading {
    double elapsed_s{}, flux{}, kelvin{}, incident_j{}, absorbed_j{}, emitted_j{}, change_j{}, residual_j{};
};
std::vector<Reading> preview(Planet planet, Sample sample, Vec3 normal, bool annual);

}
}
