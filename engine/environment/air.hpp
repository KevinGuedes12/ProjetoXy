#pragma once
#include "engine/physics/thermodynamics.hpp"
#include "engine/chemistry/catalog.hpp"

namespace xy::env {
enum Gas : unsigned { nitrogen, oxygen, argon, co2, vapor, gas_count };
using Mixture = std::array<double,gas_count>;
inline constexpr double R = 8.31446261815324;
inline constexpr double vapor_h0 = WaterThermal::fusion + 2501000;
inline constexpr Mixture cp{1040,918,520,844,1860};
inline constexpr unsigned air_period = 5;
const Mixture& molar_masses();
double saturation(double kelvin);
double dew_point(double vapor_pa);
double enthalpy(Gas gas, double k);
struct AirConfig {
    Mixture dry{.78084,.20946,.00934,.00042,0};
    double humidity=.5, temperature=288.15, pressure=101325;
};
struct AirColumn {
    Mixture kg{};
    double energy{};
    double area{}, altitude{}, equilibrium_pa{};
    double east{}, south{}; // net directional mass flow in kg/s, +y south
    double mass() const;
    double capacity() const;
    double kelvin() const;
    bool valid() const;
};
struct AirReading {
    double pa{}, density{}, volume{}, scale_m{}, kelvin{}, saturation_pa{}, relative{}, absolute{}, specific{}, dew{};
    Mixture fractions{}, partial{};
};
struct AirTotals {
    Mixture kg{};
    long double energy{};
};
struct AirLedger {
    AirTotals initial{}, external{};
    long double contact_j{}, transported_kg{}, mixed_kg{}, climate_j{};
    std::uint64_t updates{};
};
struct AirBoundary {
    // Transparent shortwave boundary. Only the transmitted fraction may reach the ground.
    static constexpr double transmission = 1;
    static constexpr double longwave_absorption = 0;
};
class Atmosphere {
public:
    Atmosphere() = default;
    explicit Atmosphere(const World* world, double gravity, AirConfig cfg = {});
    AirReading read(std::size_t i) const;
    AirTotals totals() const;
    const AirColumn& at(std::size_t i) const { return columns_.at(i); }
    const AirLedger& ledger() const { return ledger_; }
    std::size_t size() const { return columns_.size(); }
    std::size_t index(CellCoord cell) const { return cell.y / side_ * nx_ + cell.x / side_; }
    int width() const { return nx_; }
    int height() const { return ny_; }
    int side() const { return side_; }
    bool change(std::size_t i, Gas gas, double delta_kg);
    bool heat(std::size_t i, double joules);
    bool pressure(std::size_t i, double pa);
    bool transfer(std::size_t from, std::size_t to, double kg);
    void update(double seconds, Thermodynamics* terrain = nullptr, std::uint64_t tick = 0, unsigned hz = 60);
    double ms() const { return ms_; }
    bool valid(const World& world, double gravity) const;
    void clear_scratch();
private:
    friend struct xy::persistence::SnapshotCodec;
    friend class Hydrology;
    friend class Climate;
    bool circulation_{};
    struct Delta { Mixture kg{}; double energy{}, east{}, south{}; };
    struct Cached { double mass{}, temperature{}, head{}, capacity{}; };
    std::vector<AirColumn> columns_;
    std::vector<Delta> delta_;
    std::vector<Cached> cache_;
    double gravity_{}, ms_{};
    int nx_{}, ny_{}, side_{};
    AirLedger ledger_{};
    void edge(std::size_t a, std::size_t b, bool horizontal, double dt);
    void mix(double dt);
    bool edit(std::size_t i, AirColumn next);
};
}
