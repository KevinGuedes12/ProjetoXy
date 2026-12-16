#pragma once

#include "engine/chemistry/catalog.hpp"
#include "engine/physics/thermal_state.hpp"
#include "engine/spatial/grid.hpp"

#include <vector>

namespace xy {
namespace persistence { struct SnapshotCodec; }
namespace chemistry {

inline constexpr std::uint32_t rules_version = 1;
inline constexpr std::size_t species_slots = static_cast<std::size_t>(SpeciesId::count);
inline constexpr double salt_saturation_mol_kg = 6.148;
using Id = std::uint32_t;

enum class ReactionId : std::uint8_t { water_synthesis, neutralization, dissolution, precipitation, count };
inline constexpr std::size_t reaction_count = static_cast<std::size_t>(ReactionId::count);
enum class RateModel { sparked, aqueous, undersaturated, supersaturated };
struct Term { SpeciesId id; std::uint8_t coefficient; };
struct Reaction {
    ReactionId id;
    std::string_view name;
    std::span<const Term> reactants, products;
    RateModel model;
    double rate_per_second, min_k, max_k;
    std::optional<ReactionId> reverse;
};

[[nodiscard]] std::span<const Reaction, reaction_count> reactions();
[[nodiscard]] bool balanced(std::span<const Term> reactants, std::span<const Term> products);
[[nodiscard]] std::optional<double> reaction_enthalpy(const Reaction& reaction);

struct Amount { SpeciesId id; double mol; bool operator==(const Amount&) const = default; };

struct Inventory {
    std::array<double, species_slots> mol{};
    double thermal_j{};
    [[nodiscard]] double total_mol() const;
    [[nodiscard]] double kg() const;
    [[nodiscard]] double charge_c() const;
    [[nodiscard]] double chemical_j() const;
    [[nodiscard]] std::array<double, element_count + 1> elemental_mol() const;
    bool operator==(const Inventory&) const = default;
};

struct Reservoir {
    // H2O is stored once. The thermal phase fractions are derived from the mixture's enthalpy.
    std::vector<Amount> solutes;
    double water_mol{}, thermal_j{}, empty_k{}, volume_m3{}, activation_j{};
    std::uint8_t enabled{};
    bool sparked{};
    ChunkCoord region{-1, -1};
    std::array<double, reaction_count> extent_mol{};
    [[nodiscard]] double amount(SpeciesId id) const;
    [[nodiscard]] Inventory inventory() const;
    bool operator==(const Reservoir&) const = default;
};

struct ThermalReading { double kelvin{}; std::array<double, 3> water_fractions{}; };
std::optional<double> aqueous_ph(double kelvin,double excess_molar,double ion_molar);
struct Reading {
    ThermalReading thermal;
    Inventory inventory;
    std::optional<double> volume_m3, ph, salt_saturation, dissolved_salt_mol_kg;
    double excess_acid_mol{};
};
struct Balances {
    Inventory current, incoming, outgoing, reacted, residual;
    double activation_j{}, reaction_heat_j{};
    [[nodiscard]] double energy_residual_j() const;
};

[[nodiscard]] double limiting_extent(const Reservoir& reservoir, const Reaction& reaction);

class Network {
public:
    static constexpr std::size_t reservoir_limit = 100000;
    [[nodiscard]] Id create(double kelvin = reference_k, double volume_m3 = 0);
    [[nodiscard]] bool add(Id id, SpeciesId substance, double mol);
    [[nodiscard]] bool withdraw(Id id, SpeciesId substance, double mol);
    [[nodiscard]] bool transfer(Id from, Id to, SpeciesId substance, double mol);
    [[nodiscard]] bool mix(Id from, Id to);
    [[nodiscard]] bool can_heat(Id id, double joules) const;
    [[nodiscard]] bool heat(Id id, double joules);
    [[nodiscard]] bool spark(Id id, double external_joules);
    [[nodiscard]] bool enable(Id id, ReactionId reaction, bool on);
    [[nodiscard]] bool locate(Id id, ChunkCoord region);
    void update(double seconds);

    [[nodiscard]] const Reservoir* get(Id id) const;
    [[nodiscard]] Reading read(Id id) const;
    [[nodiscard]] Balances balance() const;
    bool reacting() const { return !active_.empty(); }
    [[nodiscard]] std::size_t size() const { return reservoirs_.size(); }
    [[nodiscard]] std::size_t memory_bytes() const;
    [[nodiscard]] bool valid() const;

private:
    friend struct persistence::SnapshotCodec;
    static constexpr double max_mol = 1e12;
    [[nodiscard]] Reservoir* get_mutable(Id id);
    [[nodiscard]] static bool valid_reservoir(const Reservoir& reservoir);
    [[nodiscard]] bool active_before(Id first, Id second) const;
    void rebuild_active();
    void react(Reservoir& reservoir, const Reaction& reaction, double fraction);

    std::vector<Reservoir> reservoirs_;
    // Derived, grouped by chunk and ordered by ID inside each chunk.
    std::vector<Id> active_;
    Inventory incoming_, outgoing_;
};

}
}
