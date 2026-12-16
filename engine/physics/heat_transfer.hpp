#pragma once

#include "engine/physics/thermal_state.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace xy {

namespace env { class Hydrology; }
namespace persistence { struct SnapshotCodec; }

using ReservoirId = std::uint32_t;
enum class ThermalBoundary { open, closed, isolated };

struct Balance {
    long double initial{}, incoming{}, outgoing{}, internal{};
    [[nodiscard]] long double expected() const { return initial + incoming - outgoing; }
    [[nodiscard]] long double residual(long double actual) const { return actual - expected(); }
    [[nodiscard]] long double relative_error(long double actual) const;
};

struct HeatContact {
    ReservoirId first{}, second{};
    double area_m2{}, first_distance_m{}, second_distance_m{};
    double transferred_j{}, last_w{};
};

struct Reservoir {
    ThermalState state;
    double initial_k{}, power_w{}, added_j{}, removed_j{};
};

struct ThermalTotals {
    std::size_t reservoirs{};
    double min_k{}, max_k{};
    std::array<long double, 3> phases_kg{};
    long double mass_kg{}, sensible_j{}, enthalpy_j{};
    [[nodiscard]] long double total_j() const { return sensible_j + enthalpy_j; }
};

struct MatterTransfer {
    ReservoirId from{}, to{};
    double mass_kg{}, carried_j{};
};

class ThermalNetwork {
public:
    static constexpr std::size_t reservoir_limit = 100000;
    static constexpr std::size_t contact_limit = 300000;

    [[nodiscard]] ReservoirId add(ThermalState inventory);
    [[nodiscard]] ReservoirId add_initial(ThermalState inventory);
    bool withdraw(ReservoirId id, double mass);
    bool transfer(ReservoirId from, ReservoirId to, double mass);
    bool apply_energy(ReservoirId id, double joules);
    bool set_power(ReservoirId id, double watts);
    bool connect(ReservoirId first, ReservoirId second, double area, double first_distance, double second_distance);
    bool disconnect(ReservoirId first, ReservoirId second);
    void set_boundary(ThermalBoundary boundary) { boundary_ = boundary; }
    void update(double seconds);

    [[nodiscard]] const Reservoir* get(ReservoirId id) const;
    [[nodiscard]] std::optional<HeatContact> contact(ReservoirId first, ReservoirId second) const;
    [[nodiscard]] std::optional<double> equilibrium(ReservoirId first, ReservoirId second) const;
    [[nodiscard]] ThermalTotals totals() const;
    [[nodiscard]] std::size_t size() const { return reservoirs_.size(); }
    [[nodiscard]] std::size_t memory_bytes() const;
    [[nodiscard]] double elapsed_s() const { return elapsed_s_; }
    [[nodiscard]] ThermalBoundary boundary() const { return boundary_; }
    [[nodiscard]] const Balance& mass_balance() const { return mass_; }
    [[nodiscard]] const Balance& energy_balance() const { return energy_; }
    [[nodiscard]] long double transformed_kg() const { return transformed_kg_; }
    [[nodiscard]] MatterTransfer last_matter_transfer() const { return last_transfer_; }

private:
    friend struct persistence::SnapshotCodec;
    friend class Thermodynamics;
    friend class env::Hydrology;
    struct Scratch {
        double temperature{}, conductivity{}, rate{};
        long double energy_delta{};
    };

    [[nodiscard]] ReservoirId insert(ThermalState inventory, bool initial);
    [[nodiscard]] Reservoir* get_mutable(ReservoirId id);
    void set_energy(Reservoir& reservoir, double energy);
    void apply_power(double seconds);
    void prepare_contacts();
    void exchange(double seconds, double full_step);

    std::vector<Reservoir> reservoirs_;
    std::vector<HeatContact> contacts_;
    std::vector<Scratch> scratch_;
    std::vector<double> conductances_;
    Balance mass_, energy_;
    ThermalBoundary boundary_ = ThermalBoundary::open;
    MatterTransfer last_transfer_{};
    long double transformed_kg_{};
    double elapsed_s_{};
    std::size_t powered_{};
};

}
