#include "engine/physics/solar.hpp"
#include "engine/world/terrain/world.hpp"

#include <algorithm>
#include <numbers>
#include <stdexcept>

namespace xy::solar {
namespace {
constexpr double rad = std::numbers::pi / 180;
constexpr double turn = 2 * std::numbers::pi;
constexpr double horizon = 1e-13;
double fourth(double t) { const double sq = t*t; return sq*sq; }
}

bool Planet::valid() const {
    return day_s == 86400 && year_days >= 2 && year_days <= 10000 && tilt_deg >= 0 && tilt_deg <= 90 &&
        irradiance >= 0 && irradiance <= 2000 && std::abs(latitude_deg) <= 90 && epoch_s >= 0 &&
        epoch_s < day_s * year_days && space_k >= 0 && space_k <= 300;
}

Sky sky(const Planet& p, double elapsed) {
    if (!p.valid() || !(elapsed >= 0 && elapsed <= 2e19)) throw std::invalid_argument("invalid solar epoch");
    Sky s;
    const double t = p.epoch_s + elapsed;
    const double year = p.year_days * p.day_s;
    const double in_year = std::fmod(t, year);
    s.year = 1 + static_cast<std::uint64_t>(t / year);
    s.day = 1 + static_cast<std::uint64_t>(t / p.day_s);
    s.ordinal = 1 + static_cast<std::uint64_t>(in_year / p.day_s);
    s.local_s = std::fmod(t, p.day_s);
    s.longitude_deg = 360 * (in_year / year);
    s.rotation_deg = std::fmod(360 * s.local_s / p.day_s + s.longitude_deg, 360.);
    s.hour_angle_deg = 360 * s.local_s / p.day_s - 180;
    const auto quadrant = static_cast<int>(s.longitude_deg / 90);
    s.season = static_cast<Season>((quadrant + (p.latitude_deg < 0 ? 2 : 0)) % 4);

    const double lat = p.latitude_deg * rad;
    const double hour = s.hour_angle_deg * rad;
    const double sd = std::sin(p.tilt_deg * rad) * std::sin(s.longitude_deg * rad);
    const double cd = std::sqrt(std::max(0., 1 - sd*sd));
    s.declination_deg = std::asin(sd) / rad;
    const double sl = std::sin(lat), cl = std::cos(lat);
    const double a = sl * sd, b = cl * cd;
    s.direction = {-cd * std::sin(hour), cl * sd - sl * cd * std::cos(hour), a + b * std::cos(hour)};
    if (std::abs(s.direction.z) < horizon) s.direction.z = 0;
    s.height_deg = std::asin(std::clamp(s.direction.z, -1., 1.)) / rad;
    s.azimuth_deg = std::hypot(s.direction.x, s.direction.y) < horizon ? 0 :
        std::fmod(360 + std::atan2(s.direction.x, s.direction.y) / rad, 360.);
    s.beam = s.direction.z > 0 ? p.irradiance : 0;
    if (std::abs(a) < horizon && b < horizon) {
        s.daylight = Daylight::horizon;
    } else if (a - b >= -horizon) {
        s.daylight = Daylight::polar_day;
        s.daylight_s = p.day_s;
    } else if (a + b <= horizon) {
        s.daylight = Daylight::polar_night;
    } else {
        const double half = std::acos(std::clamp(-a / b, -1., 1.)) * p.day_s / turn;
        s.sunrise_s = p.day_s / 2 - half;
        s.sunset_s = p.day_s / 2 + half;
        s.daylight_s = 2 * half;
    }
    return s;
}

double Sky::incident(Vec3 normal) const {
    return beam * std::clamp(dot(normal, direction), 0., 1.);
}

Vec3 oriented_normal(double slope, double aspect) {
    return {std::sin(aspect * rad) * std::sin(slope * rad),
            std::cos(aspect * rad) * std::sin(slope * rad), std::cos(slope * rad)};
}

Vec3 terrain_normal(const World& world, CellCoord cell) {
    const auto g = world.gradient_at(cell);
    return normalized({-g.dx, g.dy, 1}); // Y of the map grows southwards
}

RadiativeProperties properties(Material material, double ice) {
    auto result = find_material(material)->properties.radiation;
    if (material == Material::water) {
        result.albedo = std::lerp(result.albedo, ice_radiation.albedo, ice);
        result.emissivity = std::lerp(result.emissivity, ice_radiation.emissivity, ice);
    }
    return result;
}

double emission(double t, double e, double ref) {
    return e * sigma * (fourth(t) - fourth(ref));
}

Budget& Budget::operator+=(const Budget& o) {
    incident += o.incident;
    reflected += o.reflected;
    absorbed += o.absorbed;
    emitted += o.emitted;
    return *this;
}

Budget partition(double flux, double area, double seconds, double albedo) {
    const long double incoming = static_cast<long double>(flux) * area * seconds;
    return {incoming, incoming * albedo, incoming * (1 - albedo), 0};
}

Exchange exchange(ThermalState state, RadiativeProperties optics, double flux, double area,
                  double seconds, double ref) {
    if (!(flux >= 0 && flux <= 2000 && area > 0 && area <= 1e15 && seconds > 0 && seconds <= 1e6 &&
          ref >= 0 && ref <= thermal_limit_k && optics.valid() && state.mass_kg >= thermal_mass_min_kg))
        throw std::invalid_argument("invalid radiation exchange");
    auto q = partition(flux, area, seconds, optics.albedo);
    const auto before = state.stored_j;
    const auto target = before + q.absorbed;
    double lo = lower_stored_j(state), hi = upper_stored_j(state);
    if (target > hi + emission(thermal_limit_k, optics.emissivity, ref) * area * seconds)
        return {q, before, false};
    // F(H) = H + dt A epsilon sigma (T(H)^4 - Tref^4) - target is strictly increasing,
    // including the latent-heat plateaus. Bracketing keeps Newton within the physical domain.
    for (int i = 0; i < 80; ++i) {
        const auto r = phase_reading(state);
        const double t = r.kelvin;
        q.emitted = emission(t, optics.emissivity, ref) * area * seconds;
        const long double f = (state.stored_j - before) + q.emitted - q.absorbed;
        if (f == 0) break;
        if (f < 0) lo = state.stored_j;
        else hi = state.stored_j;
        const double derivative = r.specific_heat ?
            4 * t*t*t * optics.emissivity * sigma * area * seconds / (state.mass_kg * *r.specific_heat) : 0;
        double next = static_cast<double>(state.stored_j - f / (1 + derivative));
        if (next == state.stored_j) break;
        if (next <= lo || next >= hi) {
            // Neighbouring doubles can straddle the root. Avoid alternating forever.
            next = (lo + hi) * .5;
            if (next == lo || next == hi) break;
        }
        if (next == state.stored_j) break;
        state.stored_j = next;
    }
    q.emitted = emission(phase_reading(state).kelvin, optics.emissivity, ref) * area * seconds;
    return {q, state.stored_j, true};
}

std::vector<Reading> preview(Planet p, Sample sample, Vec3 normal, bool annual) {
    // One square metre. Annual points average the flux over a bin, avoiding noon-only aliasing.
    const int bins = annual ? 366 : 144;
    const double bin_s = (annual ? p.year_days : 1) * p.day_s / bins;
    const int steps = annual ? 144 : 10;
    const auto dt = bin_s / steps;
    const auto initial = sample.state.stored_j;
    Budget total;
    std::vector<Reading> out;
    out.reserve(bins + 1);
    out.push_back({0, sky(p, 0).incident(normal), phase_reading(sample.state).kelvin});
    for (int bin = 0; bin < bins; ++bin) {
        double integrated{};
        for (int j = 0; j < steps; ++j) {
            const double flux = sky(p, bin_s * bin + dt * (j + .5)).incident(normal);
            const auto optical = sample.phase_optics ?
                properties(sample.state.material, phase_reading(sample.state).fractions[0]) : sample.optics;
            const auto x = exchange(sample.state, optical, flux, 1, dt, p.space_k);
            if (!x.in_range) return {};
            total += x.budget;
            sample.state.stored_j = x.stored_j;
            integrated += flux * dt;
        }
        const double elapsed = (bin + 1) * bin_s;
        const double change = sample.state.stored_j - initial;
        out.push_back({elapsed, annual ? integrated / bin_s : sky(p, elapsed).incident(normal),
            phase_reading(sample.state).kelvin, double(total.incident), double(total.absorbed),
            double(total.emitted), change, double(change - total.net())});
    }
    if (annual) out.front().flux = out[1].flux;
    return out;
}
}
