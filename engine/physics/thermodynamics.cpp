#include "engine/physics/thermodynamics.hpp"

#include "engine/world/terrain/world.hpp"
#include "engine/environment/climate.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace xy {
namespace {

struct AmbientAxis {
    std::int64_t lower, upper;
    double fraction;
};

AmbientAxis ambient_axis(std::int64_t cell, std::int64_t size) {
    constexpr auto stride = EnvironmentMap::stride;
    constexpr auto midpoint = stride / 2;
    const auto last = (size - 1) / stride;
    const auto index = std::clamp((cell - midpoint) / stride, std::int64_t{0}, last);
    const auto lower = std::min(size - 1, index * stride + midpoint);
    const auto upper = std::min(size - 1, std::min(index + 1, last) * stride + midpoint);
    const double fraction = upper > lower ? std::clamp(double(cell - lower) / double(upper - lower), 0.0, 1.0) : 0.0;
    return {lower, upper, fraction};
}

double initial_temperature(const World& world, CellCoord cell) {
    const auto& grid = world.grid().config();
    const auto x = ambient_axis(cell.x, grid.width);
    const auto y = ambient_axis(cell.y, grid.height);
    const double nw = world.environment_at({x.lower, y.lower}).temperature_kelvin;
    const double ne = world.environment_at({x.upper, y.lower}).temperature_kelvin;
    const double sw = world.environment_at({x.lower, y.upper}).temperature_kelvin;
    const double se = world.environment_at({x.upper, y.upper}).temperature_kelvin;
    return std::lerp(std::lerp(nw, ne, x.fraction), std::lerp(sw, se, x.fraction), y.fraction);
}

}

bool Thermodynamics::activate(ChunkCoord coord) {
    if (!world_ || regions_.size() >= region_limit || regions_.contains({coord.x, coord.y})) return false;
    const auto layout = world_->grid().chunk(coord);
    // Keep regional costs bounded even for custom worlds with larger spatial chunks.
    if (!layout || layout->size() > 32 * 32) return false;
    ThermalRegion region{*layout, std::vector<Layers>(layout->size()), {}};
    std::vector<double> cover_thickness(layout->size());
    const auto cell_area = world_->cell_area_m2();
    const auto side = world_->grid().config().metres_per_cell;
    for (std::int64_t y = 0; y < layout->height; ++y) {
        for (std::int64_t x = 0; x < layout->width; ++x) {
            const CellCoord point{layout->origin.x + x, layout->origin.y + y};
            const auto index = *layout->index({x, y});
            const auto surface = *world_->surface_at(point);
            const double cover = *world_->cover_at(point);
            cover_thickness[index] = cover;
            const auto depth_m=world_->config().strata.active_depth();
            const auto initial = initial_temperature(*world_, point);
            // Slot 2 is reserved for water. Deep horizons are thermally inactive.
            for (std::size_t i = 0; i < 2; ++i) {
                const auto material = i==0 ? surface.material : surface.geology;
                const double depth = std::min(i==0 ? cover : depth_m-cover, effective_layer_m);
                if (depth <= 0) continue;
                const auto& props = find_material(material)->properties;
                const double mass = cell_area * depth * *props.dry_bulk_density_kg_m3.value;
                const auto state = thermal_state(material, mass, initial);
                if (!state) return false;
                const auto id = region.network.add_initial(*state);
                if (!id) return false;
                region.cells[index][i] = {id, depth};
            }
        }
    }
    for (std::int64_t y = 0; y < layout->height; ++y) {
        for (std::int64_t x = 0; x < layout->width; ++x) {
            const auto index = *layout->index({x, y});
            const auto& cell = region.cells[index];
            if (cell[0].id && cell[1].id &&
                !region.network.connect(cell[0].id, cell[1].id, cell_area,
                    cover_thickness[index] - cell[0].depth_m / 2, cell[1].depth_m / 2)) return false;
            for (auto adjacent : {LocalCell{x + 1, y}, LocalCell{x, y + 1}}) {
                const auto next = layout->index(adjacent);
                if (!next) continue;
                for (std::size_t i = 0; i < 2; ++i) {
                    const auto& peer = region.cells[*next][i];
                    if (cell[i].id && peer.id &&
                        !region.network.connect(cell[i].id, peer.id,
                            side * std::min(cell[i].depth_m, peer.depth_m), side / 2, side / 2)) return false;
                }
            }
        }
    }
    region.radiated_tick = region.air_tick = tick_;
    prepare_surfaces(*world_, region, true);
    if (water_) water_->project(*world_,region);
    regions_.emplace(std::pair(coord.x, coord.y), std::move(region));
    return true;
}

std::optional<ThermalCell> Thermodynamics::cell(CellCoord coord) const {
    if (!world_) return std::nullopt;
    const auto chunk = world_->grid().chunk_at(coord);
    if (!chunk) return std::nullopt;
    ThermalCell result;
    result.estimated_k = world_->environment_at(coord).temperature_kelvin;
    const auto found = regions_.find({chunk->x, chunk->y});
    if (found == regions_.end()) return result;
    const auto& region = found->second;
    const auto local = *world_->grid().local_at(coord);
    result.active = true;
    result.layers = region.cells[*region.layout.index(local)];
    for (std::size_t i = 0; i < result.layers.size(); ++i) {
        if (const auto* r = region.network.get(result.layers[i].id)) result.reservoirs[i] = *r;
    }
    return result;
}

void Thermodynamics::prepare_surfaces(const World& world, ThermalRegion& region, bool add_water, bool dynamic) {
    const auto initial_solid = region.network.energy_.initial;
    region.network.set_boundary(ThermalBoundary::closed);
    region.remainder_j.resize(region.cells.size());
    region.normals.resize(region.cells.size());
    const auto& layout = region.layout;
    for (std::size_t i = 0; i < region.cells.size(); ++i) {
        CellCoord pt{layout.origin.x + static_cast<std::int64_t>(i) % layout.width,
                     layout.origin.y + static_cast<std::int64_t>(i) / layout.width};
        auto& cell = region.cells[i];
        const auto surface = *world.surface_at(pt);
        const double depth = dynamic ? cell[2].depth_m : std::min<double>(surface.water_depth, effective_layer_m);
        const bool wet = depth > 0;
        region.normals[i] = wet ? Vec3{0,0,1} : solar::terrain_normal(world, pt);
        if (wet && add_water) {
            const double mass = depth * world.cell_area_m2() *
                *find_material(Material::water)->properties.reference_density_kg_m3.value;
            const auto state = thermal_state(Material::water, mass, initial_temperature(world, pt));
            if (!state) throw std::invalid_argument("invalid water surface");
            cell[2] = {region.network.insert(*state, true), depth};
        }
        if (!exposed(cell) || wet != bool(cell[2].id) || (wet && cell[2].depth_m != depth))
            throw std::invalid_argument("invalid thermal surface");
    }
    if (add_water)
        region.network.energy_.initial = initial_solid + region.network.totals().enthalpy_j;
}

solar::Budget Thermodynamics::sunlight() const {
    solar::Budget result;
    for (const auto& [key, r] : regions_) result += r.sunlight;
    return result;
}

bool Thermodynamics::configure_sun(solar::Planet settings, std::uint32_t hz) {
    if (!settings.valid() || !hz || (tick_ && settings.epoch_s != planet_.epoch_s)) return false;
    if (planet_ == settings) return true;
    radiate(hz);
    planet_ = settings;
    return true;
}

void Thermodynamics::solar_tick(std::uint64_t tick, std::uint32_t hz) {
    tick_ = tick;
    if (tick % hz == 0 && !regions_.empty()) radiate(hz);
}

void Thermodynamics::radiate(std::uint32_t hz) {
    solar::Sky sky;
    std::uint64_t previous = tick_;
    for (auto& [key, r] : regions_) {
        const auto start = r.radiated_tick;
        if (start == tick_) continue;
        const double interval = double(tick_ - start) / hz;
        if (previous != start) {
            sky = solar::sky(planet_, double(start) / hz + interval / 2);
            previous = start;
        }
        auto& net = r.network;
        solar::Budget step;
        const auto id=climate_ ? env::Node(air_->index(r.layout.origin)) : 0;
        const auto layer=climate_ ? climate_->layer(id,*air_,*water_,planet_.space_k) : env::SkyLayer{};
        const double ref=climate_ ? layer.sky_k():planet_.space_k;
        for (std::size_t i = 0; i < r.cells.size(); ++i) {
            const auto normal = r.normals[i];
            auto& reservoir = *net.get_mutable(exposed(r.cells[i]));
            const auto& state = reservoir.state;
            const auto optics = solar::properties(state.material, state.material == Material::water ?
                phase_reading(state).fractions[0] : 0.);
            const double area=world_->cell_area_m2()/normal.z;
            const double flux=sky.incident(normal);
            auto x = solar::exchange(state,optics,flux*layer.transmission(),area,interval,ref);
            if(climate_) {
                const auto rad=env::split(layer,optics,flux*area*interval,area*interval,double(x.budget.emitted));
                climate_->record(id,rad,world_->cell_area_m2()*interval,phase_reading(state).kelvin);
                x.budget.incident=rad.incoming;
                x.budget.reflected=rad.reflected;
                r.short_air_j+=rad.short_air;
            }
            if (!x.in_range) throw std::logic_error("thermal domain exceeded");
            // Store the low bits of the energy separately for this surface only.
            const auto exact = state.stored_j + (x.budget.net() + r.remainder_j[i]);
            const auto rounded = std::clamp(double(exact), lower_stored_j(state), upper_stored_j(state));
            r.remainder_j[i] = static_cast<double>(exact - rounded);
            net.set_energy(reservoir, rounded);
            reservoir.added_j += static_cast<double>(x.budget.absorbed + std::max(0.L, -x.budget.emitted));
            reservoir.removed_j += static_cast<double>(std::max(0.L, x.budget.emitted));
            step += x.budget;
        }
        net.energy_.incoming += step.absorbed + std::max(0.L, -step.emitted);
        net.energy_.outgoing += std::max(0.L, step.emitted);
        r.sunlight += step;
        r.radiated_tick = tick_;
    }
}

RegionalThermalTotals Thermodynamics::regional_totals() const {
    RegionalThermalTotals result;
    result.regions = regions_.size();
    for (const auto& [key, region] : regions_) {
        (void)key;
        auto values = region.network.totals();
        long double water_bits{}, solid_bits{};
        for (std::size_t i = 0; i < region.cells.size(); ++i)
            (region.cells[i][2].id ? water_bits : solid_bits) += region.remainder_j[i];
        values.enthalpy_j += water_bits;
        values.sensible_j += solid_bits;
        result.memory_bytes += region.remainder_j.capacity() * sizeof(double);
        auto& total = result.totals;
        total.min_k = total.reservoirs == 0 ? values.min_k : std::min(total.min_k, values.min_k);
        total.max_k = std::max(total.max_k, values.max_k);
        total.reservoirs += values.reservoirs;
        total.mass_kg += values.mass_kg;
        total.sensible_j += values.sensible_j;
        total.enthalpy_j += values.enthalpy_j;
        for (std::size_t i = 0; i < total.phases_kg.size(); ++i) total.phases_kg[i] += values.phases_kg[i];
        result.sunlight += region.sunlight;
        result.memory_bytes += region.normals.capacity() * sizeof(Vec3);
        result.internal_j += region.network.energy_balance().internal;
        result.energy_residual += region.network.energy_balance().residual(values.total_j());
        result.mass_residual += region.network.mass_balance().residual(values.mass_kg);
        result.memory_bytes += region.network.memory_bytes() + region.cells.capacity() * sizeof(region.cells.front());
    }
    return result;
}

void Thermodynamics::update(double seconds) {
    const auto start = std::chrono::steady_clock::now();
    if (experiment_.size() > 0) experiment_.update(seconds);
    for (auto& [key, region] : regions_) {
        (void)key;
        region.network.update(seconds);
    }
    ++steps_;
    processing_ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}
