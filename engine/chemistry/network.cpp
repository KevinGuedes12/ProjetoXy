#include "engine/chemistry/network.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace xy::chemistry {
namespace {
using S = SpeciesId;
using R = ReactionId;
using W = WaterThermal;
constexpr double water_ref_j_kg = W::fusion + W::liquid_cp * (reference_k - W::melting_k);
constexpr double water_density = 997.0;
constexpr double integration_step_s = .25;
constexpr auto index(auto id) { return static_cast<std::size_t>(id); }

constexpr std::array gases{Term{S::hydrogen,2}, Term{S::oxygen,1}};
constexpr std::array water_pair{Term{S::water,2}};
constexpr std::array acid_base{Term{S::proton,1}, Term{S::hydroxide,1}};
constexpr std::array water_one{Term{S::water,1}};
constexpr std::array salt{Term{S::salt,1}};
constexpr std::array salt_ions{Term{S::sodium,1}, Term{S::chloride,1}};

auto lookup(const Reservoir& r, S id) {
    return std::lower_bound(r.solutes.begin(), r.solutes.end(), id,
        [](const Amount& a, S target) { return a.id < target; });
}

bool change(Reservoir& r, S id, double delta) {
    if (id == S::water) {
        const double next = r.water_mol + delta;
        if (next < 0 || next == r.water_mol) return false;
        r.water_mol = next;
        return true;
    }
    auto it = lookup(r, id);
    const bool found = it != r.solutes.end() && it->id == id;
    const double before = found ? it->mol : 0;
    const double next = before + delta;
    if (next < 0 || next == before) return false;
    if (!found) r.solutes.insert(it, {id, next});
    else if (next == 0) r.solutes.erase(it);
    else r.solutes[static_cast<std::size_t>(it - r.solutes.begin())].mol = next;
    return true;
}

double dry_cp(const Reservoir& r) {
    double cp = 0;
    for (const auto& a : r.solutes) cp += a.mol * species(a.id)->model_cp_j_mol_k;
    return cp;
}

double water_molar_kg() { return species(S::water)->molar_kg; }

double species_thermal(S id, double k) {
    if (id == S::water) return water_molar_kg() * (thermal_state(Material::water, 1, k)->stored_j - water_ref_j_kg);
    return species(id)->model_cp_j_mol_k * (k - reference_k);
}

double energy_at(const Reservoir& r, double k) {
    return r.water_mol * species_thermal(S::water, k) + dry_cp(r) * (k - reference_k);
}

double tolerance(double a, double b) {
    return 32 * std::numeric_limits<double>::epsilon() * std::max({1., std::abs(a), std::abs(b)});
}

bool energy_fits(const Reservoir& r, double joules) {
    const double minimum = energy_at(r, 0);
    const double maximum = energy_at(r, thermal_limit_k);
    return std::isfinite(joules) && joules >= minimum - tolerance(joules, minimum) &&
        joules <= maximum + tolerance(joules, maximum);
}

ThermalReading mixture(const Reservoir& r) {
    const double dry = dry_cp(r);
    const double water_kg = r.water_mol * water_molar_kg();
    if (water_kg == 0)
        return {dry > 0 ? std::clamp(reference_k + r.thermal_j / dry, 0., thermal_limit_k) : r.empty_k, {}};

    const double melt0 = dry * (W::melting_k - reference_k) - water_kg * water_ref_j_kg;
    const double melt1 = melt0 + water_kg * W::fusion;
    const double boil0 = dry * (W::boiling_k - reference_k) + water_kg * (W::saturated_liquid_h - water_ref_j_kg);
    const double boil1 = boil0 + water_kg * W::vaporization;
    double k;
    if (r.thermal_j < melt0) k = W::melting_k + (r.thermal_j - melt0) / (dry + water_kg * W::ice_cp);
    else if (r.thermal_j <= melt1) k = W::melting_k;
    else if (r.thermal_j < boil0) k = W::melting_k + (r.thermal_j - melt1) / (dry + water_kg * W::liquid_cp);
    else if (r.thermal_j <= boil1) k = W::boiling_k;
    else k = W::boiling_k + (r.thermal_j - boil1) / (dry + water_kg * W::vapour_cp);
    k = std::clamp(k, 0., thermal_limit_k);
    if (k < W::melting_k) return {k, {1,0,0}};
    if (k > W::melting_k && k < W::boiling_k) return {k, {0,1,0}};
    if (k > W::boiling_k) return {k, {0,0,1}};
    const auto fractions = phase_reading({Material::water, water_kg,
        r.thermal_j - dry * (k - reference_k) + water_kg * water_ref_j_kg}).fractions;
    return {k, fractions};
}

double liquid_kg(const Reservoir& r, const ThermalReading& reading) {
    return r.water_mol * water_molar_kg() * reading.water_fractions[1];
}

double carried_heat(const Reservoir& r, S id, double mol, const ThermalReading& reading) {
    if (id == S::water)
        return (r.thermal_j - dry_cp(r) * (reading.kelvin - reference_k)) * (mol / r.water_mol);
    return mol * species_thermal(id, reading.kelvin);
}

bool thermal_empty(const Reservoir& r) { return r.water_mol == 0 && r.solutes.empty(); }

double salt_extent(const Reservoir& r, double liquid_mass) {
    const double capacity = salt_saturation_mol_kg * liquid_mass;
    const double sodium = r.amount(S::sodium);
    const double chloride = r.amount(S::chloride);
    const double ionic_pair = std::sqrt(sodium) * std::sqrt(chloride);
    const double difference = capacity - ionic_pair;
    if (std::abs(difference) <= 32 * std::numeric_limits<double>::epsilon() * std::max(capacity, ionic_pair)) return 0;
    const double denominator = std::hypot(sodium - chloride, 2 * capacity) + sodium + chloride;
    return 2 * difference * ((capacity + ionic_pair) / denominator);
}

double reaction_sensible_per_mol(const Reaction& rule, double k) {
    double sum = 0;
    for (const auto& t : rule.products) sum += t.coefficient * species_thermal(t.id, k);
    for (const auto& t : rule.reactants) sum -= t.coefficient * species_thermal(t.id, k);
    return sum;
}
}

std::span<const Reaction, reaction_count> reactions() {
    static const std::array table = [] {
        std::array entries{
            Reaction{R::water_synthesis, "Formação de água", gases, water_pair, RateModel::sparked, .60, 0, thermal_limit_k, {}},
            Reaction{R::neutralization, "Neutralização", acid_base, water_one, RateModel::aqueous, 2, 278.15, 323.15, {}},
            Reaction{R::dissolution, "Dissolução de NaCl", salt, salt_ions, RateModel::undersaturated, .75, 288.15, 308.15, R::precipitation},
            Reaction{R::precipitation, "Precipitação de NaCl", salt_ions, salt, RateModel::supersaturated, .75, 288.15, 308.15, R::dissolution},
        };
        for (const auto& r : entries)
            if (!balanced(r.reactants, r.products) || !reaction_enthalpy(r))
                throw std::logic_error("Catálogo de reações inválido");
        return entries;
    }();
    return table;
}

bool balanced(std::span<const Term> reactants, std::span<const Term> products) {
    if (reactants.empty() || products.empty()) return false;
    std::array<int, element_count + 1> atoms{};
    int charge = 0;
    const auto count = [&](std::span<const Term> side, int sign) {
        std::array<bool, species_slots> seen{};
        for (const auto& t : side) {
            const auto* s = species(t.id);
            if (!s || !t.coefficient || seen[index(t.id)]) return false;
            seen[index(t.id)] = true;
            const auto factor = sign * t.coefficient;
            for (auto atom : s->atoms) atoms[atom.element] += factor * atom.count;
            charge += factor * s->charge;
        }
        return true;
    };
    return count(reactants, -1) && count(products, 1) && charge == 0 &&
        std::ranges::all_of(atoms, [](int n) { return n == 0; });
}

std::optional<double> reaction_enthalpy(const Reaction& reaction) {
    double sum = 0;
    const auto add = [&](std::span<const Term> side, int sign) {
        for (const auto& t : side) {
            const auto* s = species(t.id);
            if (!s || !s->formation_j_mol) return false;
            sum += sign * t.coefficient * *s->formation_j_mol;
        }
        return true;
    };
    return add(reaction.reactants, -1) && add(reaction.products, 1) ? std::optional(sum) : std::nullopt;
}

double Reservoir::amount(S id) const {
    if (id == S::water) return water_mol;
    const auto it = lookup(*this, id);
    return it != solutes.end() && it->id == id ? it->mol : 0;
}

Inventory Reservoir::inventory() const {
    Inventory out;
    out.thermal_j = thermal_j;
    out.mol[index(S::water)] = water_mol;
    for (const auto& x : solutes) out.mol[index(x.id)] = x.mol;
    return out;
}

double Inventory::total_mol() const { return std::accumulate(mol.begin(), mol.end(), 0.); }

double Inventory::kg() const {
    double total = 0;
    for (const auto& s : species_catalog()) total += s.molar_kg * mol[index(s.id)];
    return total;
}

double Inventory::charge_c() const {
    double equivalents = 0;
    for (const auto& s : species_catalog()) equivalents += s.charge * mol[index(s.id)];
    return equivalents * faraday_c_mol;
}

double Inventory::chemical_j() const {
    double total = 0;
    for (const auto& s : species_catalog())
        if (s.formation_j_mol) total += *s.formation_j_mol * mol[index(s.id)];
    return total;
}

std::array<double, element_count + 1> Inventory::elemental_mol() const {
    std::array<double, element_count + 1> total{};
    for (const auto& s : species_catalog())
        if (const double n = mol[index(s.id)]; n != 0)
            for (auto atom : s.atoms) total[atom.element] += n * atom.count;
    return total;
}

double Balances::energy_residual_j() const { return residual.thermal_j + residual.chemical_j(); }

double limiting_extent(const Reservoir& reservoir, const Reaction& reaction) {
    if (reaction.reactants.empty()) return 0;
    double extent = std::numeric_limits<double>::max();
    for (const auto& t : reaction.reactants) {
        if (!t.coefficient || !species(t.id)) return 0;
        extent = std::min(extent, reservoir.amount(t.id) / t.coefficient);
    }
    return extent;
}

Id Network::create(double kelvin, double volume) {
    if (!valid_kelvin(kelvin) || kelvin > thermal_limit_k || !std::isfinite(volume) || volume < 0 ||
        (volume != 0 && volume < 1e-15) || volume > 1e12 || reservoirs_.size() >= reservoir_limit) return 0;
    Reservoir r;
    r.empty_k = kelvin;
    r.volume_m3 = volume;
    reservoirs_.push_back(std::move(r));
    return static_cast<Id>(reservoirs_.size());
}

const Reservoir* Network::get(Id id) const {
    return id && id <= reservoirs_.size() ? &reservoirs_[id - 1] : nullptr;
}

Reservoir* Network::get_mutable(Id id) { return id && id <= reservoirs_.size() ? &reservoirs_[id - 1] : nullptr; }

bool Network::valid_reservoir(const Reservoir& r) {
    if (!(r.water_mol >= 0 && r.water_mol <= max_mol) || !valid_kelvin(r.empty_k) || r.empty_k > thermal_limit_k ||
        !(r.volume_m3 == 0 || (r.volume_m3 >= 1e-15 && r.volume_m3 <= 1e12)) ||
        !std::isfinite(r.activation_j) || r.activation_j < 0 || (r.sparked && r.activation_j == 0) ||
        r.enabled >= (1U << reaction_count) ||
        (r.region != ChunkCoord{-1, -1} && (r.region.x < 0 || r.region.y < 0))) return false;
    S previous = S::water;
    for (const auto& a : r.solutes) {
        const auto* s = species(a.id);
        if (!s || !s->simulated || a.id <= previous || !(a.mol > 0 && a.mol <= max_mol) ||
            (s->phases == aqueous && r.water_mol == 0)) return false;
        previous = a.id;
    }
    return energy_fits(r, r.thermal_j) && std::ranges::all_of(r.extent_mol,
        [](double extent) { return std::isfinite(extent) && extent >= 0; });
}

bool Network::valid() const {
    const auto ledger_valid = [](const Inventory& ledger) {
        if (!std::isfinite(ledger.thermal_j) || ledger.mol[0] != 0) return false;
        for (const auto& s : species_catalog()) {
            const double n = ledger.mol[index(s.id)];
            if (!std::isfinite(n) || n < 0 || (!s.simulated && n != 0)) return false;
        }
        return true;
    };
    return reservoirs_.size() <= reservoir_limit && ledger_valid(incoming_) && ledger_valid(outgoing_) &&
        std::ranges::all_of(reservoirs_, valid_reservoir);
}

bool Network::add(Id id, S type, double mol) {
    auto* r = get_mutable(id);
    const auto* s = species(type);
    if (!r || !s || !s->simulated || !(mol > 0 && mol <= max_mol)) return false;
    const auto reading = mixture(*r);
    if (s->phases == aqueous && liquid_kg(*r, reading) <= 0) return false;
    const double carried = mol * species_thermal(type, reading.kelvin);
    auto next = *r;
    next.thermal_j += carried;
    if (!change(next, type, mol) || !valid_reservoir(next)) return false;
    if (!std::isfinite(incoming_.mol[index(type)] + mol) || !std::isfinite(incoming_.thermal_j + carried)) return false;
    *r = std::move(next);
    incoming_.mol[index(type)] += mol;
    incoming_.thermal_j += carried;
    return true;
}

bool Network::withdraw(Id id, S type, double mol) {
    auto* r = get_mutable(id);
    const auto* s = species(type);
    if (!r || !s || !(mol > 0 && mol <= r->amount(type))) return false;
    const auto temperature = mixture(*r);
    if (s->phases == aqueous && liquid_kg(*r, temperature) <= 0) return false;
    const double carried = carried_heat(*r, type, mol, temperature);
    auto next = *r;
    next.thermal_j -= carried;
    if (!change(next, type, -mol) || !valid_reservoir(next)) return false;
    if (!std::isfinite(outgoing_.mol[index(type)] + mol) || !std::isfinite(outgoing_.thermal_j + carried)) return false;
    if (thermal_empty(next)) { next.empty_k = temperature.kelvin; next.thermal_j = 0; }
    *r = std::move(next);
    outgoing_.mol[index(type)] += mol;
    outgoing_.thermal_j += carried;
    return true;
}

bool Network::transfer(Id from, Id to, S type, double mol) {
    auto* a = get_mutable(from);
    auto* b = get_mutable(to);
    const auto* s = species(type);
    if (!a || !b || a == b || !s || !(mol > 0 && mol <= a->amount(type))) return false;
    const auto temperature = mixture(*a);
    if (s->phases == aqueous && (liquid_kg(*a, temperature) <= 0 || liquid_kg(*b, mixture(*b)) <= 0)) return false;
    const double carried = carried_heat(*a, type, mol, temperature);
    auto source = *a;
    auto destination = *b;
    source.thermal_j -= carried;
    destination.thermal_j += carried;
    if (!change(source, type, -mol) || !change(destination, type, mol) ||
        !valid_reservoir(source) || !valid_reservoir(destination)) return false;
    if (thermal_empty(source)) { source.empty_k = temperature.kelvin; source.thermal_j = 0; }
    *a = std::move(source);
    *b = std::move(destination);
    return true;
}

bool Network::mix(Id from, Id to) {
    auto* a = get_mutable(from);
    auto* b = get_mutable(to);
    if (!a || !b || a == b || thermal_empty(*a)) return false;
    auto destination = *b;
    destination.thermal_j += a->thermal_j;
    if (a->water_mol > 0 && !change(destination, S::water, a->water_mol)) return false;
    for (const auto& x : a->solutes) if (!change(destination, x.id, x.mol)) return false;
    if (!valid_reservoir(destination)) return false;
    a->empty_k = mixture(*a).kelvin;
    a->solutes.clear();
    a->water_mol = 0;
    a->thermal_j = 0;
    *b = std::move(destination);
    return true;
}

bool Network::can_heat(Id id, double joules) const {
    const auto* r = get(id);
    if (!r || thermal_empty(*r) || !std::isfinite(joules) || r->thermal_j + joules == r->thermal_j) return false;
    const auto& ledger = joules > 0 ? incoming_ : outgoing_;
    return energy_fits(*r, r->thermal_j + joules) && std::isfinite(ledger.thermal_j + std::abs(joules));
}

bool Network::heat(Id id, double joules) {
    if (!can_heat(id, joules)) return false;
    get_mutable(id)->thermal_j += joules;
    (joules > 0 ? incoming_ : outgoing_).thermal_j += std::abs(joules);
    return true;
}

bool Network::spark(Id id, double joules) {
    auto* r = get_mutable(id);
    if (!r || !(joules > 0) || r->amount(S::hydrogen) <= 0 || r->amount(S::oxygen) <= 0 ||
        !std::isfinite(r->activation_j + joules) || !heat(id, joules)) return false;
    r->sparked = true;
    r->activation_j += joules;
    return true;
}

bool Network::enable(Id id, R reaction, bool on) {
    auto* r = get_mutable(id);
    if (!r || index(reaction) >= reaction_count) return false;
    const auto bits = static_cast<std::uint8_t>(1U << index(reaction));
    const auto updated = static_cast<std::uint8_t>(on ? r->enabled | bits : r->enabled & ~bits);
    if (updated == r->enabled) return true;
    const auto position = std::lower_bound(active_.begin(), active_.end(), id,
        [this](Id a, Id b) { return active_before(a, b); });
    if (!r->enabled) active_.insert(position, id);
    else if (!updated) active_.erase(position);
    r->enabled = updated;
    if (!on && reaction == R::water_synthesis) r->sparked = false;
    return true;
}

bool Network::locate(Id id, ChunkCoord region) {
    auto* r = get_mutable(id);
    if (!r || (region != ChunkCoord{-1, -1} && (region.x < 0 || region.y < 0))) return false;
    const auto before = [this](Id a, Id b) { return active_before(a, b); };
    if (r->enabled) active_.erase(std::lower_bound(active_.begin(), active_.end(), id, before));
    r->region = region;
    if (r->enabled) active_.insert(std::lower_bound(active_.begin(), active_.end(), id, before), id);
    return true;
}

bool Network::active_before(Id first, Id second) const {
    const auto& a = get(first)->region;
    const auto& b = get(second)->region;
    return std::tie(a.y, a.x, first) < std::tie(b.y, b.x, second);
}

void Network::rebuild_active() {
    active_.clear();
    for (Id id = 1; id <= size(); ++id)
        if (get(id)->enabled) active_.push_back(id);
    std::ranges::sort(active_, [this](Id a, Id b) { return active_before(a, b); });
}

void Network::react(Reservoir& r, const Reaction& rule, double fraction) {
    double maximum = limiting_extent(r, rule);
    if (maximum <= 0) {
        if (rule.model == RateModel::sparked) r.sparked = false;
        return;
    }
    if (rule.model == RateModel::sparked && !r.sparked) return;
    const auto reading = mixture(r);
    if (reading.kelvin < rule.min_k || reading.kelvin > rule.max_k) return;
    if (rule.model != RateModel::sparked) {
        const double solvent = liquid_kg(r, reading);
        if (solvent <= 0) return;
        if (rule.model == RateModel::undersaturated) maximum = std::min(maximum, salt_extent(r, solvent));
        if (rule.model == RateModel::supersaturated) maximum = std::min(maximum, -salt_extent(r, solvent));
    }
    if (maximum <= 0) return;
    const double delta_h = *reaction_enthalpy(rule);
    double extent = maximum * fraction;
    // Limit a step by the energy required to keep its products inside the thermal envelope.
    const double boundary = delta_h > 0 ? rule.min_k : rule.max_k;
    const double boundary_energy = energy_at(r, boundary);
    const double sign = delta_h > 0 ? 1 : -1;
    const double demand = sign * (delta_h + reaction_sensible_per_mol(rule, boundary));
    if (demand > 0) extent = std::min(extent, sign * (r.thermal_j - boundary_energy) / demand);
    if (!(extent > 0) || !std::isfinite(r.extent_mol[index(rule.id)] + extent)) return;
    auto candidate = r;
    for (const auto& t : rule.reactants) if (!change(candidate, t.id, -t.coefficient * extent)) return;
    for (const auto& t : rule.products) if (!change(candidate, t.id, t.coefficient * extent)) return;
    candidate.thermal_j -= delta_h * extent;
    if (!valid_reservoir(candidate)) return;
    candidate.extent_mol[index(rule.id)] += extent;
    r = std::move(candidate);
}

void Network::update(double seconds) {
    if (active_.empty() || !(seconds > 0 && seconds <= 60)) return;
    const auto substeps = static_cast<unsigned>(std::ceil(seconds / integration_step_s));
    const auto rules = reactions();
    std::array<double, reaction_count> fractions;
    for (const auto& rule : rules)
        fractions[index(rule.id)] = -std::expm1(-rule.rate_per_second * seconds / substeps);
    for (unsigned step = 0; step < substeps; ++step) {
        for (Id id : active_) {
            auto& r = *get_mutable(id);
            for (const auto& rule : rules)
                if (r.enabled & (1U << index(rule.id))) react(r, rule, fractions[index(rule.id)]);
        }
    }
}

std::optional<double> aqueous_ph(double kelvin,double excess,double ions) {
    if(!(kelvin>=273.15 && kelvin<=323.15 && ions>=0 && ions<=.01 && std::abs(excess)<=.01)) return {};
    const double c=kelvin-273.15;
    const double pkw=c<=25 ? std::lerp(14.95,14.,c/25) : std::lerp(14.,13.26,(c-25)/25);
    const auto kw=std::pow(10.,-pkw);
    const double root=std::hypot(excess,2*std::sqrt(kw));
    return -std::log10(excess>=0 ? .5*(root+excess) : 2*kw/(root-excess));
}

Reading Network::read(Id id) const {
    Reading out;
    const auto* r = get(id);
    if (!r) return out;
    out.thermal = mixture(*r);
    out.inventory = r->inventory();
    const double solvent = liquid_kg(*r, out.thermal);
    if (r->volume_m3 > 0) out.volume_m3 = r->volume_m3;
    else if (const double estimated = solvent / water_density; estimated > 0) out.volume_m3 = estimated;
    const double protons = r->amount(S::proton);
    out.excess_acid_mol = protons - r->amount(S::hydroxide);
    if (solvent <= 0) return out;
    const double pair = std::sqrt(r->amount(S::sodium)) * std::sqrt(r->amount(S::chloride));
    out.dissolved_salt_mol_kg = pair / solvent;
    if (out.thermal.kelvin >= 288.15 && out.thermal.kelvin <= 308.15)
        out.salt_saturation = *out.dissolved_salt_mol_kg / salt_saturation_mol_kg;
    double ion_mol = 0;
    for (const auto& x : r->solutes) if (species(x.id)->phases == aqueous) ion_mol += x.mol;
    if (!out.volume_m3) return out;
    const double litres = *out.volume_m3 * 1000;
    if(ion_mol/solvent<=.01)
        out.ph=aqueous_ph(out.thermal.kelvin,out.excess_acid_mol/litres,ion_mol/litres);
    return out;
}

Balances Network::balance() const {
    Balances out;
    out.incoming = incoming_;
    out.outgoing = outgoing_;
    std::array<double, reaction_count> extents{};
    for (const auto& r : reservoirs_) {
        out.current.thermal_j += r.thermal_j;
        out.current.mol[index(S::water)] += r.water_mol;
        for (const auto& x : r.solutes) out.current.mol[index(x.id)] += x.mol;
        out.activation_j += r.activation_j;
        for (std::size_t i = 0; i < extents.size(); ++i) extents[i] += r.extent_mol[i];
    }
    for (const auto& rule : reactions()) {
        const double extent = extents[index(rule.id)];
        for (const auto& t : rule.reactants) out.reacted.mol[index(t.id)] -= t.coefficient * extent;
        for (const auto& t : rule.products) out.reacted.mol[index(t.id)] += t.coefficient * extent;
        out.reaction_heat_j -= *reaction_enthalpy(rule) * extent;
    }
    for (std::size_t i = 0; i < species_slots; ++i)
        out.residual.mol[i] = out.current.mol[i] - out.incoming.mol[i] + out.outgoing.mol[i] - out.reacted.mol[i];
    out.residual.thermal_j = out.current.thermal_j - out.incoming.thermal_j + out.outgoing.thermal_j - out.reaction_heat_j;
    return out;
}

std::size_t Network::memory_bytes() const {
    std::size_t bytes = sizeof(*this) + reservoirs_.capacity() * sizeof(Reservoir) + active_.capacity() * sizeof(Id);
    for (const auto& r : reservoirs_) bytes += r.solutes.capacity() * sizeof(Amount);
    return bytes;
}
}
