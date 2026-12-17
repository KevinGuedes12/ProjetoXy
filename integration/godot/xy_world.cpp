#include <numeric>
#include "process.hpp"
#include "engine/resources/estimator.hpp"
#include "engine/environment/habitat.hpp"
#include "engine/world/terrain/world.hpp"
#include "engine/physics/units.hpp"
#include "engine/simulation/realtime.hpp"
#include "engine/persistence/repository.hpp"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <memory>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>

namespace godot {
namespace {

namespace store = xy::persistence;
namespace res = xy::resources;
namespace chem = xy::chemistry;
namespace bio = xy::chemistry::bio;
namespace cellular = xy::chemistry::cell;
namespace solar = xy::solar;

struct StorageJob {
    std::atomic<double> progress{};
    std::atomic<bool> done{};
    std::string error;
    std::string operation;
    store::Revision revision;
    std::optional<store::OpenedWorld> loaded;
    std::pair<std::uint64_t, std::uint64_t> token{};
};

std::string text_utf8(const String& text) {
    const auto bytes = text.utf8();
    return {bytes.get_data(), static_cast<std::size_t>(bytes.length())};
}

enum class MapMode { natural, altitude, slope, continentality, mountains, geology, surface, depth, drainage, chunks,
                     cover, bulk_density, porosity, dry_mass, water_volume, estimated_temperature, active_temperature,
                     conductivity, specific_heat, thermal_capacity, incident, absorbed, albedo, emission };

struct GenerationJob {
    std::atomic<int> progress{0};
    std::mutex mutex;
    std::unique_ptr<xy::World> completed;
    std::string error;
    bool finished{};
};

struct GenerationStopped {};

std::uint8_t unit_byte(double value) noexcept {
    return static_cast<std::uint8_t>(std::clamp(value, 0.0, 1.0) * 255.0 + .5);
}

constexpr std::array<std::uint8_t, 4> inactive_thermal{28, 35, 38, 255};

std::array<std::uint8_t, 4> thermal_color(double fraction) {
    const double t = std::clamp(fraction, 0.0, 1.0);
    constexpr double cold[]{0.15, 0.28, 0.60};
    constexpr double middle[]{0.25, 0.72, 0.68};
    constexpr double hot[]{1.00, 0.61, 0.26};
    const auto* first = t <= 0.5 ? cold : middle;
    const auto* second = t <= 0.5 ? middle : hot;
    const auto f = t <= 0.5 ? t * 2 : (t - 0.5) * 2;
    return {unit_byte(std::lerp(first[0], second[0], f)), unit_byte(std::lerp(first[1], second[1], f)),
        unit_byte(std::lerp(first[2], second[2], f)), 255};
}

std::array<std::uint8_t, 4> temperature_color(double kelvin) { return thermal_color((kelvin - 250) / 70); }

double depth_tone(float depth) noexcept { return std::log1p(depth * .17) / 5.2; }

String label(std::string_view text) {
    return String::utf8(text.data(), static_cast<std::int64_t>(text.size()));
}

chem::Id chemical_id(std::int64_t id) {
    return id > 0 && id <= static_cast<std::int64_t>(chem::Network::reservoir_limit) ? static_cast<chem::Id>(id) : 0;
}

chem::SpeciesId chemical_species(std::int64_t id) {
    return static_cast<chem::SpeciesId>(id > 0 && id < static_cast<int>(chem::SpeciesId::count) ? id : 0);
}

Dictionary describe_composition(xy::Material material) {
    const auto composition = chem::material_composition(material);
    Array fractions;
    for (const auto& x : composition.known) {
        Dictionary fraction;
        fraction["species"] = static_cast<int>(x.species);
        fraction["formula"] = label(chem::species(x.species)->formula);
        fraction["fraction"] = x.by_mass;
        fractions.push_back(fraction);
    }
    Dictionary result;
    result["fractions"] = fractions;
    result["unknown"] = composition.unknown;
    return result;
}

Dictionary describe_inventory(const chem::Inventory& stock) {
    Dictionary result;
    Dictionary elements;
    const auto atoms = stock.elemental_mol();
    for (const auto& e : chem::elements())
        if (atoms[e.number] != 0) elements[label(e.symbol)] = atoms[e.number];
    result["elements"] = elements;
    result["mol"] = stock.total_mol();
    result["kg"] = stock.kg();
    result["charge_c"] = stock.charge_c();
    result["thermal_j"] = stock.thermal_j;
    result["chemical_j"] = stock.chemical_j();
    Dictionary substances;
    for (const auto& s : chem::species_catalog())
        if (const auto mol = stock.mol[static_cast<unsigned>(s.id)]; mol != 0) substances[static_cast<int>(s.id)] = mol;
    result["substances"] = substances;
    return result;
}

Dictionary revision_values(const store::Revision& r) {
    Dictionary result;
    result["id"] = r.id;
    result["world"] = r.world;
    result["number"] = r.number;
    result["kind"] = static_cast<int>(r.kind);
    result["status"] = label(r.status);
    result["created"] = label(r.created);
    result["ticks"] = label(r.ticks);
    result["seconds"] = r.seconds;
    result["bytes"] = r.bytes;
    result["raw_bytes"] = r.raw_bytes;
    result["duration_ms"] = r.duration_ms;
    result["codec_ms"] = r.codec_ms;
    result["io_ms"] = r.io_ms;
    result["verify_ms"] = r.verify_ms;
    result["version"] = r.version;
    return result;
}

xy::Vec3 physical(Vector3 vector) { return {vector.x, vector.y, vector.z}; }
Vector3 graphical(xy::Vec3 vector) { return {static_cast<real_t>(vector.x), static_cast<real_t>(vector.y),
                                             static_cast<real_t>(vector.z)}; }

Dictionary describe_solid(const xy::SolidInventory& inventory) {
    Dictionary result;
    result["bulk_m3"] = inventory.bulk_m3;
    result["particle_m3"] = inventory.particle_m3;
    result["pore_m3"] = inventory.pore_m3;
    result["dry_mass_kg"] = inventory.dry_mass_kg;
    result["dry_mass_t"] = xy::si::kilograms_to_tonnes(inventory.dry_mass_kg);
    return result;
}

Dictionary describe_water(const xy::WaterInventory& inventory) {
    Dictionary result;
    result["volume_m3"] = inventory.volume_m3;
    result["mass_kg"] = inventory.mass_kg;
    result["mass_t"] = xy::si::kilograms_to_tonnes(inventory.mass_kg);
    return result;
}

Dictionary describe_property(const xy::Property& property) {
    constexpr std::array statuses{"known", "approximate", "unknown", "not_applicable"};
    Dictionary result;
    result["status"] = statuses[static_cast<std::size_t>(property.status)];
    result["value"] = property.value ? Variant(*property.value) : Variant();
    return result;
}

Dictionary describe_reservoir(const xy::Reservoir& r) {
    const auto& state = r.state;
    if (state.mass_kg == 0) return {};
    const auto p = xy::phase_reading(state);
    Dictionary out;
    out["material"] = label(xy::material_name(state.material));
    out["water"] = state.material == xy::Material::water;
    out["kelvin"] = p.kelvin;
    out["celsius"] = xy::celsius_from_kelvin(p.kelvin);
    out["initial_c"] = xy::celsius_from_kelvin(r.initial_k);
    out["initial_k"] = r.initial_k;
    out["mass"] = state.mass_kg;
    out["stored"] = state.stored_j;
    out["latent"] = p.latent_j;
    out["cp"] = p.specific_heat ? Variant(*p.specific_heat) : Variant();
    out["capacity"] = p.specific_heat ? Variant(xy::thermal_capacity(state.mass_kg, *p.specific_heat)) : Variant();
    out["conductivity"] = p.conductivity;
    out["solid"] = state.mass_kg * p.fractions[0];
    out["liquid"] = state.mass_kg * p.fractions[1];
    out["gas"] = state.mass_kg * p.fractions[2];
    out["added"] = r.added_j;
    out["removed"] = r.removed_j;
    out["power"] = r.power_w;
    return out;
}

Dictionary describe_balance(const xy::Balance& budget, long double actual) {
    Dictionary out;
    out["initial"] = static_cast<double>(budget.initial);
    out["incoming"] = static_cast<double>(budget.incoming);
    out["outgoing"] = static_cast<double>(budget.outgoing);
    out["internal"] = static_cast<double>(budget.internal);
    out["final"] = static_cast<double>(actual);
    out["residual"] = static_cast<double>(budget.residual(actual));
    out["abs_error"] = static_cast<double>(std::abs(budget.residual(actual)));
    out["relative"] = static_cast<double>(budget.relative_error(actual));
    return out;
}

Dictionary describe_thermal_totals(const xy::ThermalTotals& totals) {
    Dictionary out;
    out["reservoirs"] = totals.reservoirs;
    out["min_k"] = totals.min_k;
    out["max_k"] = totals.max_k;
    out["mass"] = static_cast<double>(totals.mass_kg);
    out["sensible"] = static_cast<double>(totals.sensible_j);
    out["enthalpy"] = static_cast<double>(totals.enthalpy_j);
    out["solid"] = static_cast<double>(totals.phases_kg[0]);
    out["liquid"] = static_cast<double>(totals.phases_kg[1]);
    out["gas"] = static_cast<double>(totals.phases_kg[2]);
    return out;
}

std::uint64_t visual_hash(xy::CellCoord cell, std::uint64_t seed) noexcept {
    auto value = seed ^ static_cast<std::uint64_t>(cell.x) * 0x9e3779b97f4a7c15ULL ^
        static_cast<std::uint64_t>(cell.y) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    return (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
}

std::array<std::uint8_t, 4> optical_sample(xy::Vec3 n, double albedo) {
    return {unit_byte(.5 + n.x * .5), unit_byte(.5 + n.y * .5), unit_byte(n.z), unit_byte(albedo)};
}

xy::Material surface_material(const xy::World& world, xy::CellCoord cell) {
    auto surface=*world.surface_at(cell);
    if (surface.water_depth > 0) return xy::Material::water;
    return *world.cover_at(cell)>0 ? surface.material : surface.geology;
}

Dictionary describe_sky(const solar::Planet& planet, const solar::Sky& sky) {
    Dictionary r;
    r["latitude"] = planet.latitude_deg;
    r["epoch"] = planet.epoch_s;
    r["day"] = sky.day;
    r["ordinal"] = sky.ordinal;
    r["year"] = sky.year;
    r["local_s"] = sky.local_s;
    r["season"] = int(sky.season);
    r["height"] = sky.height_deg;
    r["azimuth"] = sky.azimuth_deg;
    r["declination"] = sky.declination_deg;
    r["longitude"] = sky.longitude_deg;
    r["rotation"] = sky.rotation_deg;
    r["angle"] = sky.hour_angle_deg;
    r["sunrise"] = sky.sunrise_s;
    r["sunset"] = sky.sunset_s;
    r["daylight"] = sky.daylight_s;
    r["polar"] = int(sky.daylight);
    r["irradiance"] = sky.incident();
    r["beam"] = sky.beam;
    r["sun"] = Vector3(sky.direction.x, sky.direction.y, sky.direction.z);
    return r;
}

void add_radiation(Dictionary& d, const solar::Budget& b) {
    d["incident_j"] = double(b.incident);
    d["reflected_j"] = double(b.reflected);
    d["absorbed_j"] = double(b.absorbed);
    d["emitted_j"] = double(b.emitted);
    d["partition_error"] = double(b.incident - b.absorbed - b.reflected);
}

std::array<std::uint8_t, 4> map_sample(const xy::World& world, xy::CellCoord cell,
                                      MapMode mode, const xy::SurfaceSample& data) {
    const auto water = static_cast<std::uint8_t>(data.water);
    const auto depth = unit_byte(depth_tone(data.water_depth));
    switch (mode) {
        case MapMode::incident:
        case MapMode::absorbed:
        case MapMode::albedo: {
            const auto m = surface_material(world, cell);
            const auto normal = m == xy::Material::water ? xy::Vec3{0,0,1} : solar::terrain_normal(world, cell);
            return optical_sample(normal, solar::properties(m).albedo);
        }
        case MapMode::emission: return inactive_thermal;
        case MapMode::estimated_temperature: return temperature_color(world.environment_at(cell).temperature_kelvin);
        case MapMode::active_temperature:
        case MapMode::thermal_capacity: return inactive_thermal;
        case MapMode::conductivity:
        case MapMode::specific_heat: {
            const auto material = *world.cover_at(cell)>0 ? data.material : data.geology;
            const auto& props = xy::find_material(material)->properties;
            const auto value = mode == MapMode::conductivity ? props.thermal_conductivity_w_m_k.value :
                props.specific_heat_j_kg_k.value;
            return value ? thermal_color(*value / (mode == MapMode::conductivity ? 3.0 : 1000.0)) : inactive_thermal;
        }
        case MapMode::altitude: {
            const auto& c = world.config();
            const auto sea = c.hydrology.sea_level;
            const auto range = data.elevation < sea ? sea - c.terrain.minimum_metres : c.terrain.maximum_metres - sea;
            const auto value = .5 + .5 * (data.elevation - sea) / std::max(1.f, range);
            return {unit_byte(value), water, 0, 255};
        }
        case MapMode::slope: return {unit_byte(data.slope_degrees / 65.f), water, 0, 255};
        case MapMode::continentality: return {unit_byte(.5 + world.macro_at(cell).continentality * .5), water, 0, 255};
        case MapMode::mountains: return {unit_byte(world.macro_at(cell).mountain), water, 0, 255};
        case MapMode::geology: return {static_cast<std::uint8_t>(data.geology), water, 0, 255};
        case MapMode::surface: return {static_cast<std::uint8_t>(data.material), water, 0, 255};
        case MapMode::depth: return {depth, water, 0, 255};
        case MapMode::drainage: return {data.drainage_strength, water, 0, 255};
        case MapMode::cover: {
            return {unit_byte(*world.cover_at(cell) / 4.0), water, 0, 255};
        }
        case MapMode::bulk_density:
        case MapMode::porosity: {
            const auto& properties = xy::find_material(*world.cover_at(cell)>0 ? data.material : data.geology)->properties;
            const auto value = mode == MapMode::porosity ? *properties.porosity.value / .65 :
                (*properties.dry_bulk_density_kg_m3.value - 1200.0) / 1900.0;
            return {unit_byte(value), water, 0, 255};
        }
        case MapMode::dry_mass: {
            const auto matter = world.matter_at(cell);
            const auto inventory_density = matter->solids.dry_mass_kg / matter->solids.bulk_m3;
            return {unit_byte((inventory_density - 1200.0) / 1900.0), water, 0, 255};
        }
        case MapMode::water_volume: {
            const auto volume = xy::layer_volume_m3(world.cell_area_m2(), data.water_depth);
            return {unit_byte(std::log1p(volume / 180.0) / std::log1p(40000.0 / 180.0)), water, 0, 255};
        }
        default: {
            const auto slope = world.gradient_at(cell);
            const auto lit = (slope.dx + slope.dy) * .44 / std::sqrt(1. + slope.dx * slope.dx + slope.dy * slope.dy);
            const auto large = static_cast<double>(visual_hash({cell.x / 3, cell.y / 3}, world.visual_seed()) >> 56) / 255.;
            const auto grain = static_cast<std::uint8_t>(visual_hash(cell, world.visual_seed()) >> 56);
            return {static_cast<std::uint8_t>(data.material), water, water == 0 ? grain : depth,
                    unit_byte(.57 + lit * .43 + (large - .5) * .16)};
        }
    }
}

}

class XYWorld final : public RefCounted {
    GDCLASS(XYWorld, RefCounted)

public:
    String create_world(const String& seed) { return generate(seed, {}); }

    String create_configured_world(const String& seed, Vector2i size, std::int64_t chunk_side, double metres, double depth_m) {
        if (chunk_side > 256) {
            return "O visualizador aceita chunks de até 256 células por lado.";
        }
        return generate(seed, {size.x, size.y, chunk_side, metres}, depth_m);
    }

    Dictionary creation_limits() const {
        const xy::WorldConfig c;
        Dictionary d;
        d["axis"]=xy::creation_max_side;
        d["depth"]=xy::maximum_accounted_depth_m;
        d["default_size"]=Vector2i(c.grid.width,c.grid.height);
        d["default_depth"]=c.strata.accounted_depth_m;
        d["chunk"]=c.grid.chunk_side;
        d["scale"]=c.grid.metres_per_cell;
        d["base"]=c.initial_base;
        return d;
    }
    String random_seed() const {return label(std::to_string(xy::automatic_seed()));}
    void enable_history(bool enabled) {
        history_.reset();
        samples_.clear();
        if(enabled && storage_) {
            hardware();
            history_.emplace(storage_->directory(),*machine_);
            samples_=history_->recent();
        }
    }
    Dictionary memory_usage() const {
        Dictionary d;
        d["ram"]=res::working_set(); d["peak"]=res::working_set(true);
        return d;
    }
    Dictionary estimate_world(const String& seed,Vector2i size,double depth,int base) {
        Dictionary d;
        try {
            const auto c=creation_config(seed,size,depth,base,"");
            const auto& h=hardware();
            const auto e=forecast(c);
            d["possible"]=e.possible; d["risk"]=e.risk;
            d["width"]=e.width_km; d["length"]=e.length_km; d["area"]=e.area; d["volume"]=e.volume;
            d["cells"]=e.cells; d["chunks"]=e.chunks; d["basins"]=e.basins; d["links"]=e.links; d["air"]=e.columns;
            d["base"]=e.base; d["dynamic"]=e.dynamic; d["ram"]=e.ram; d["peak"]=e.peak;
            d["gpu"]=e.gpu; d["save"]=e.save; d["raw"]=e.raw; d["copies"]=e.copies; d["temporary"]=e.temporary;
            d["seconds"]=e.seconds; d["tps"]=e.tps; d["margin"]=e.margin;
            d["samples"]=e.samples; d["pressure"]=e.pressure; d["disk_pressure"]=e.disk_pressure;
            d["cpu"]=label(h.cpu); d["adapter"]=label(h.gpu); d["cores"]=h.cores; d["threads"]=h.threads;
            d["total"]=h.total; d["available"]=h.available; d["free"]=h.free_disk; d["disk_known"]=h.disk_known;
            d["vram"]=h.vram; d["shared"]=h.shared; d["integrated"]=h.integrated;
        } catch(const std::exception& error) {d["error"]=label(error.what());}
        return d;
    }
    String start_world(const String& seed, double depth_m) {
        return start_configured(seed,Vector2i(xy::creation_max_side,xy::creation_max_side),depth_m,60,"");
    }
    String start_configured(const String& seed,Vector2i size,double depth_m,int base,const String& name) {
        if (job_ || storage_job_) { return "Há uma operação em andamento."; }
        try {
            const auto config=creation_config(seed,size,depth_m,base,name);
            hardware();
            if(!forecast(config).possible) return "Sem espaço disponível no disco de destino.";
            start_measurement();
            job_ = std::make_unique<GenerationJob>();
            worker_ = std::jthread([config, job = job_.get()](std::stop_token stop) {
                std::unique_ptr<xy::World> replacement;
                std::string error;
                try {
                    replacement = std::make_unique<xy::World>(config, [&](xy::GenerationStage stage, float value) {
                        if (stop.stop_requested()) { throw GenerationStopped{}; }
                        job->progress.store(static_cast<int>(stage) * 1024 + static_cast<int>(value * 1000.f),
                                            std::memory_order_relaxed);
                    });
                } catch (const GenerationStopped&) {
                    error = "Geração cancelada.";
                } catch (const std::bad_alloc&) {
                    error = "Memória insuficiente para gerar o mundo.";
                } catch (const std::exception& problem) {
                    error = problem.what();
                }
                std::lock_guard lock(job->mutex);
                job->completed = std::move(replacement);
                job->error = std::move(error);
                job->finished = true;
            });
            return {};
        } catch (const std::exception& error) {
            job_.reset();
            return String::utf8(error.what());
        }
    }

    Dictionary poll_generation() {
        Dictionary result;
        if (!job_) {
            result["state"] = "idle";
            return result;
        }
        {
            measure();
            std::lock_guard lock(job_->mutex);
            if (!job_->finished) {
                const auto report = job_->progress.load(std::memory_order_relaxed);
                result["state"] = "running";
                result["stage"] = report / 1024;
                result["fraction"] = (report % 1024) / 1000.0;
                return result;
            }
            if (job_->completed) {
                try {
                    publish(job_->completed);
                    finish_measurement("generation",nullptr);
                    result["state"] = "ready";
                } catch (const std::exception& error) {
                    result["state"] = "error";
                    result["error"] = String::utf8(error.what());
                }
            } else {
                result["state"] = "error";
                result["error"] = String::utf8(job_->error.c_str());
            }
        }
        worker_.join();
        job_.reset();
        return result;
    }

    Dictionary world_info() const {
        if (!world_) {
            return {};
        }
        const auto& grid = world_->grid();
        const auto& config = world_->config();
        const auto bounds = grid.extent();
        const auto dimensions = grid.chunk_dimensions();
        const auto performance = world_->metrics();
        Dictionary result;
        result["seed"] = String(std::to_string(config.seed).c_str());
        result["size_cells"] = Vector2i(config.grid.width, config.grid.height);
        result["width_metres"] = bounds.x;
        result["height_metres"] = bounds.y;
        result["metres_per_cell"] = config.grid.metres_per_cell;
        result["chunk_side"] = config.grid.chunk_side;
        result["size_chunks"] = Vector2i(dimensions.x, dimensions.y);
        result["total_chunks"] = static_cast<std::int64_t>(grid.chunk_count());
        result["generation_ms"] = performance.generation_ms;
        result["estimated_terrain_bytes"] = static_cast<std::int64_t>(performance.estimated_terrain_bytes);
        result["minimum_altitude"] = config.terrain.minimum_metres;
        result["maximum_altitude"] = config.terrain.maximum_metres;
        result["sea_level"] = config.hydrology.sea_level;
        result["format_version"] = xy::world_config_version;
        result["generator_version"] = config.generator_version;
        result["name"]=label(config.name);
        result["strata_version"] = config.strata.version;
        result["accounted_depth_m"] = config.strata.accounted_depth_m;
        result["cell_area_m2"] = world_->cell_area_m2();
        result["strata_bytes"] = static_cast<std::int64_t>(performance.strata_bytes);
        return result;
    }

    Dictionary world_statistics() const {
        if (!world_) { return {}; }
        const auto& stats = world_->statistics();
        Dictionary result;
        result["minimum"] = stats.minimum_elevation;
        result["maximum"] = stats.maximum_elevation;
        result["mean"] = stats.mean_elevation;
        result["maximum_depth"] = stats.maximum_water_depth;
        result["land_percent"] = 100.0 * stats.water_cells[0] / world_->grid().cell_count();
        result["land_regions"] = stats.connected_regions[0];
        result["oceans"] = stats.connected_regions[1];
        result["lakes"] = stats.connected_regions[2];
        result["river_regions"] = stats.connected_regions[3];
        Array slopes;
        for (const auto count : stats.slope_cells) { slopes.push_back(count); }
        result["slope_cells"] = slopes;
        Dictionary surface;
        for (std::size_t i = 0; i < stats.material_cells.size(); ++i) {
            if (stats.material_cells[i] == 0) { continue; }
            surface[label(xy::material_name(static_cast<xy::Material>(i)))] =
                stats.material_cells[i] * world_->cell_area_m2() / 1.e6;
        }
        result["surface_km2"] = surface;
        return result;
    }

    Dictionary inspect_cell(Vector2i cell) const {
        if (!world_) { return {}; }
        const xy::CellCoord coord{cell.x, cell.y};
        const auto data = world_->inspect(coord);
        if (!data) { return {}; }
        const auto physical = *world_->grid().cell_center(coord);
        const auto chunk = *world_->grid().chunk_at(coord);
        Dictionary result;
        result["cell"] = cell;
        result["chunk"] = Vector2i(chunk.x, chunk.y);
        result["x_metres"] = physical.x;
        result["y_metres"] = physical.y;
        result["elevation"] = data->surface.elevation;
        result["slope"] = data->surface.slope_degrees;
        result["material"] = label(xy::material_name(data->surface.material));
        result["geology"] = label(xy::material_name(data->surface.geology));
        result["water"] = label(xy::water_name(data->surface.water));
        result["wet"] = data->surface.water != xy::WaterKind::dry;
        result["depth"] = data->surface.water_depth;
        if (data->surface.water != xy::WaterKind::dry) { result["water_surface"] = data->water_surface; }
        if (const auto out = xy::receiver(coord, data->drainage_direction, world_->grid())) {
            result["drains_to"] = Vector2i(out->x, out->y);
        }
        result["form"] = label(xy::landform_name(data->landform));
        result["temperature_kelvin"] = data->environment.temperature_kelvin;
        result["moisture"] = data->environment.moisture;
        result["light"] = data->environment.light;
        result["water_distance"] = data->environment.water_distance_metres;
        return result;
    }

    Dictionary geological_probe(Vector2i cell,double depth) const {
        Dictionary d;
        if(world_) if(auto r=world_->stratum_at({cell.x,cell.y},depth)) {
            d["temperature"]=r->temperature_k-273.15;
            d["pressure"]=r->pressure_pa;
        }
        return d;
    }
    Dictionary inspect_matter(Vector2i cell) const {
        if (!world_) { return {}; }
        const xy::CellCoord coordinate{cell.x, cell.y};
        const auto column = world_->matter_at(coordinate);
        if (!column) { return {}; }
        Dictionary result;
        result["cell"] = cell;
        result["surface_m"] = column->geology.surface_m;
        result["lower_boundary_m"] = column->geology.lower_boundary_m;
        result["accounted_depth_m"] = column->geology.accounted_depth_m;
        result["cell_area_m2"] = world_->cell_area_m2();
        Array layers;
        for (std::size_t i = 0; i < column->layers.size(); ++i) {
            const auto& layer = column->geology.layers[i];
            const auto& material = *xy::find_material(layer.material);
            Dictionary item = describe_solid(column->layers[i]);
            item["id"] = static_cast<int>(layer.material);
            item["material"] = label(material.name);
            item["top_m"] = layer.top_m;
            item["bottom_m"] = layer.bottom_m;
            item["thickness_m"] = layer.thickness_m;
            const double mid=column->geology.surface_m-layer.top_m+layer.thickness_m*.5;
            if (const auto r=world_->stratum_at(coordinate,mid)) {
                item["temperature"]=r->temperature_k-273.15;
                item["pressure"]=r->pressure_pa;
                item["permeability"]=r->permeability_m2;
                item["capacity"]=r->pore_capacity_m3;
                item["heat"]=r->heat_capacity_j_kg_k;
                item["conductivity"]=r->conductivity_w_m_k;
            }
            item["dry_bulk_density"] = *material.properties.dry_bulk_density_kg_m3.value;
            item["particle_density"] = *material.properties.particle_density_kg_m3.value;
            item["porosity"] = *material.properties.porosity.value;
            layers.push_back(item);
        }
        result["layers"] = layers;
        result["solids"] = describe_solid(column->solids);
        result["water"] = describe_water(column->water);
        const auto surface = *world_->surface_at(coordinate);
        result["water_depth_m"] = surface.water_depth;
        if (surface.water != xy::WaterKind::dry) {
            result["water_surface_m"] = world_->inspect(coordinate)->water_surface;
        }
        result["total_mass_t"] = xy::si::kilograms_to_tonnes(column->total_mass_kg);
        return result;
    }

    Dictionary world_matter_statistics() const {
        if (!world_) { return {}; }
        const auto& stats = world_->matter_statistics();
        Array materials;
        for (const auto& material : xy::material_catalog()) {
            const auto amount = stats.by_material[static_cast<std::size_t>(material.id)];
            Dictionary item;
            item["id"] = static_cast<int>(material.id);
            item["material"] = label(material.name);
            item["volume_km3"] = xy::si::cubic_metres_to_cubic_kilometres(amount.volume_m3);
            item["mass_mt"] = xy::si::kilograms_to_tonnes(amount.mass_kg) / 1.e6;
            materials.push_back(item);
        }
        Dictionary result;
        result["accounted_depth_m"] = world_->config().strata.accounted_depth_m;
        result["solid_bulk_km3"] = xy::si::cubic_metres_to_cubic_kilometres(stats.solids.bulk_m3);
        result["particle_km3"] = xy::si::cubic_metres_to_cubic_kilometres(stats.solids.particle_m3);
        result["pore_km3"] = xy::si::cubic_metres_to_cubic_kilometres(stats.solids.pore_m3);
        result["water_km3"] = xy::si::cubic_metres_to_cubic_kilometres(stats.water.volume_m3);
        result["dry_mass_mt"] = xy::si::kilograms_to_tonnes(stats.solids.dry_mass_kg) / 1.e6;
        result["water_mass_mt"] = xy::si::kilograms_to_tonnes(stats.water.mass_kg) / 1.e6;
        result["total_mass_mt"] = xy::si::kilograms_to_tonnes(stats.total_mass_kg) / 1.e6;
        result["minimum_cover_m"] = stats.minimum_cover_m;
        result["maximum_cover_m"] = stats.maximum_cover_m;
        result["mean_cover_m"] = stats.mean_cover_m;
        result["materials"] = materials;
        return result;
    }

    Dictionary material_properties(std::int64_t identifier) const {
        if (identifier < 0 || identifier >= static_cast<std::int64_t>(xy::Material::count)) { return {}; }
        const auto& material = *xy::find_material(static_cast<xy::Material>(identifier));
        using P = xy::MaterialProperties;
        constexpr std::array fields{
            std::pair{"reference_density_kg_m3", &P::reference_density_kg_m3},
            std::pair{"particle_density_kg_m3", &P::particle_density_kg_m3},
            std::pair{"dry_bulk_density_kg_m3", &P::dry_bulk_density_kg_m3},
            std::pair{"porosity", &P::porosity}, std::pair{"intrinsic_permeability_m2", &P::intrinsic_permeability_m2},
            std::pair{"specific_heat_j_kg_k", &P::specific_heat_j_kg_k},
            std::pair{"thermal_conductivity_w_m_k", &P::thermal_conductivity_w_m_k},
            std::pair{"thermal_reference_temperature_k", &P::thermal_reference_temperature_k},
            std::pair{"compressive_strength_pa", &P::compressive_strength_pa},
            std::pair{"tensile_strength_pa", &P::tensile_strength_pa}, std::pair{"cohesion_pa", &P::cohesion_pa},
            std::pair{"internal_friction_degrees", &P::internal_friction_degrees},
            std::pair{"friction_coefficient", &P::friction_coefficient}, std::pair{"hardness", &P::hardness},
        };
        Dictionary result;
        result["id"] = identifier;
        result["material"] = label(material.name);
        result["state"] = material.state == xy::PhysicalState::solid ? "solid" : "liquid";
        result["category"] = static_cast<int>(material.category);
        for (const auto& [key, property] : fields) {
            result[key] = describe_property(material.properties.*property);
        }
        if (material.properties.hardness_scale == xy::HardnessScale::mohs) { result["hardness_scale"] = "Mohs"; }
        result["albedo"] = material.properties.radiation.albedo;
        result["emissivity"] = material.properties.radiation.emissivity;
        result["ice_albedo"] = xy::ice_radiation.albedo;
        result["ice_emissivity"] = xy::ice_radiation.emissivity;
        result["chemistry"] = describe_composition(material.id);
        return result;
    }

    PackedByteArray map_pixels(Vector2i origin, Vector2i extent, Vector2i resolution, std::int64_t selected) const {
        if (!world_ || selected < 0 || selected > static_cast<int>(MapMode::emission) ||
            origin.x < 0 || origin.y < 0 || extent.x < 1 || extent.y < 1 ||
            resolution.x < 1 || resolution.y < 1 || resolution.x > 512 || resolution.y > 512) { return {}; }
        const auto& grid = world_->grid().config();
        if (static_cast<std::int64_t>(origin.x) + extent.x > grid.width ||
            static_cast<std::int64_t>(origin.y) + extent.y > grid.height) { return {}; }
        const auto mode = static_cast<MapMode>(selected);
        const auto water = selected==0 && simulation_ ?
            simulation_->landscape().layer : nullptr;
        PackedByteArray pixels;
        if (pixels.resize(resolution.x * resolution.y * 4) != 0) { return {}; }
        auto* output = pixels.ptrw();
        for (int y = 0; y < resolution.y; ++y) {
            const auto y0 = y * extent.y / resolution.y;
            const auto y1 = std::max(y0, (y + 1) * extent.y / resolution.y - 1);
            for (int x = 0; x < resolution.x; ++x) {
                const auto x0 = x * extent.x / resolution.x;
                const auto x1 = std::max(x0, (x + 1) * extent.x / resolution.x - 1);
                const xy::CellCoord center{origin.x + (x0 + x1 + 1) / 2, origin.y + (y0 + y1 + 1) / 2};
                auto data = selected >= static_cast<int>(MapMode::estimated_temperature) ? xy::SurfaceSample{} :
                    *world_->surface_at(center);
                // Include large channels in the technical map even at a reduced resolution.
                const bool water_map = mode == MapMode::depth || mode == MapMode::water_volume;
                if ((mode == MapMode::drainage || water_map) && (x1 > x0 || y1 > y0)) {
                    const std::array<xy::CellCoord, 4> corners{{
                        {origin.x + x0, origin.y + y0}, {origin.x + x1, origin.y + y0},
                        {origin.x + x0, origin.y + y1}, {origin.x + x1, origin.y + y1}}};
                    for (auto corner : corners) {
                        const auto candidate = *world_->surface_at(corner);
                        if ((mode == MapMode::drainage && candidate.drainage_strength > data.drainage_strength) ||
                            (water_map && candidate.water_depth > data.water_depth)) { data = candidate; }
                    }
                }
                if(water) data=water->sample(center,data);
                const auto pixel = map_sample(*world_, center, mode, data);
                output = std::copy(pixel.begin(), pixel.end(), output);
            }
        }
        return pixels;
    }

    Variant altitude_at(Vector2i cell) const {
        if (world_) {
            if (const auto height = world_->altitude_at({cell.x, cell.y})) {
                return *height;
            }
        }
        return {};
    }

    Dictionary chunk_data(Vector2i coordinate) const {
        if (!world_) {
            return {};
        }
        const auto chunk = world_->chunk({coordinate.x, coordinate.y});
        if (!chunk) {
            return {};
        }
        PackedFloat32Array altitudes;
        if (altitudes.resize(static_cast<std::int64_t>(chunk->altitudes.size())) != 0) {
            return {};
        }
        std::copy(chunk->altitudes.begin(), chunk->altitudes.end(), altitudes.ptrw());
        Dictionary result;
        result["id"] = static_cast<std::int64_t>(chunk->layout.id);
        result["origin"] = Vector2i(chunk->layout.origin.x, chunk->layout.origin.y);
        result["size"] = Vector2i(chunk->layout.width, chunk->layout.height);
        result["altitudes"] = altitudes;
        return result;
    }

    PackedFloat32Array overview(Vector2i size) const {
        PackedFloat32Array result;
        if (!world_ || size.x < 1 || size.y < 1 || size.x > 512 || size.y > 512) {
            return result;
        }
        if (result.resize(size.x * size.y) != 0) {
            return {};
        }
        const auto& grid = world_->grid().config();
        auto* values = result.ptrw();
        for (std::int64_t y = 0; y < size.y; ++y) {
            const auto cell_y = (2 * y + 1) * grid.height / (2 * size.y);
            for (std::int64_t x = 0; x < size.x; ++x) {
                const auto cell_x = (2 * x + 1) * grid.width / (2 * size.x);
                *values++ = *world_->altitude_at({cell_x, cell_y});
            }
        }
        return result;
    }

    Dictionary lab_clock() const {
        if (!simulation_) return {};
        const auto status=simulation_->presentation();
        const auto& clock=status.clock;
        const auto count=status.bodies;
        const auto throttled=status.limited;
        const auto mode = clock.state.mode;
        if(history_ && mode==xy::RunState::running && clock.ticks_per_second>0) {
            recent_clock_.ticks=clock.ticks_per_second;
            recent_clock_.speed=clock.effective_rate;
            recent_clock_.base=clock.state.base*clock.state.rate;
            recent_clock_.turbo=clock.state.turbo;
        }
        Dictionary result;
        result["state"] = mode == xy::RunState::running ? "running" : mode == xy::RunState::paused ? "paused" : "stopped";
        result["tick"] = clock.state.ticks;
        result["pending"] = clock.state.pending;
        result["throttled_s"]=throttled;
        result["simulated_s"] = clock.simulated_s;
        result["real_s"] = clock.real_s;
        result["ticks_per_s"] = clock.ticks_per_second;
        result["effective"] = clock.effective_rate;
        result["requested"] = mode == xy::RunState::running ? clock.state.rate*clock.state.base : 0;
        result["base"] = clock.state.base;
        result["turbo"] = clock.state.turbo;
        result["target"] = status.target;
        result["hz"] = status.hz;
        result["sleeping"]=status.counts[0];
        result["stable"]=status.counts[1];
        result["active"]=status.counts[2];
        result["critical"]=status.counts[3];
        if(clock.state.turbo) {
            const auto [cpu,mib]=process_usage();
            result["cpu"]=cpu;
            result["mib"]=mib;
            result["requested"]=0;
        }
        result["epoch"] = status.planet.epoch_s;
        result["year_days"] = status.planet.year_days;
        result["rate"] = clock.state.rate;
        result["tick_ms"] = clock.processing_ms_per_tick;
        result["overloaded"] = clock.overloaded;
        result["bodies"] = count;
        result["error"] = label(status.error);
        return result;
    }

    bool lab_control(const String& action) {
        return simulation_ && simulation_->command([&](xy::Simulation& sim) {
            if (action == "start") return sim.clock().start() || sim.clock().resume();
            if (action == "pause") return sim.clock().pause();
            if (action == "resume") return sim.clock().resume();
            if (action == "step") return sim.step();
            if (action == "reset") {
                sim.clock().pause();
                sim.reset_experiment();
                return true;
            }
            return false;
        });
    }

    bool turbo(bool enabled,std::int64_t until) {
        return simulation_ && until>=0 && simulation_->turbo(enabled,std::uint64_t(until));
    }
    bool time_base(std::int64_t factor) {
        return simulation_ && factor>0 && factor<=3600 && simulation_->command([&](xy::Simulation& s){
            return s.clock().set_base(unsigned(factor));
        });
    }

    bool lab_speed(std::int64_t rate) {
        return simulation_ && rate >= 0 && rate <= 100 && simulation_->command([&](xy::Simulation& sim) {
            return sim.clock().set_rate(static_cast<unsigned>(rate));
        });
    }

    bool lab_run_until(std::int64_t tick, std::int64_t rate) {
        return simulation_ && tick > 0 && rate > 0 && rate <= 100 &&
            simulation_->run_until(static_cast<std::uint64_t>(tick), static_cast<unsigned>(rate));
    }

    std::int64_t lab_spawn(std::int64_t material, double mass, Vector2 position, double above_ground,
                           Vector3 velocity, double restitution) {
        if (!simulation_ || material < 0 || material >= static_cast<std::int64_t>(xy::Material::count) ||
            !std::isfinite(above_ground) || above_ground < 0) return 0;
        return simulation_->command([&](xy::Simulation& sim) -> std::int64_t {
            const auto ground = sim.mechanics().terrain().query({position.x, position.y});
            if (!ground) return 0;
            return sim.spawn({static_cast<xy::Material>(material), mass,
                {position.x, position.y, ground->altitude + above_ground}, physical(velocity), restitution}).value_or(0);
        });
    }

    bool lab_force(std::int64_t id, Vector3 force) {
        return simulation_ && id > 0 && simulation_->command([&](xy::Simulation& sim) {
            return sim.apply_force(static_cast<xy::BodyId>(id), physical(force));
        });
    }

    bool lab_remove(std::int64_t id) {
        return simulation_ && id > 0 && simulation_->command([&](xy::Simulation& sim) {
            return sim.remove(static_cast<xy::BodyId>(id));
        });
    }

    Dictionary lab_body(std::int64_t id) const {
        if (!simulation_ || id <= 0) return {};
        const auto reading = simulation_->read([&](const xy::Simulation& sim) {
            return sim.mechanics().inspect(static_cast<xy::BodyId>(id));
        });
        if (!reading) return {};
        const auto& r = *reading;
        const auto& b = r.body;
        constexpr const char* contacts[]{"air", "resting", "sliding", "impact"};
        Dictionary result;
        result["id"] = b.id;
        result["material"] = label(xy::material_name(b.state.material));
        result["position"] = graphical(b.state.position_m);
        result["x"] = b.state.position_m.x;
        result["y"] = b.state.position_m.y;
        result["z"] = b.state.position_m.z;
        result["vx"] = b.state.velocity_m_s.x;
        result["vy"] = b.state.velocity_m_s.y;
        result["vz"] = b.state.velocity_m_s.z;
        result["velocity"] = graphical(b.state.velocity_m_s);
        result["acceleration"] = graphical(b.acceleration);
        result["force"] = graphical(b.net_force);
        result["pending_force"] = graphical(b.pending_force);
        result["momentum"] = graphical(r.momentum);
        result["ground"] = r.terrain.altitude;
        result["height"] = b.state.position_m.z - r.terrain.altitude;
        result["slope_deg"] = r.terrain.slope_radians() * (180.0 / std::numbers::pi);
        result["wet"] = r.terrain.water;
        result["mass"] = b.state.mass_kg;
        result["volume"] = b.volume_m3;
        result["weight"] = r.weight_n;
        result["kinetic"] = r.kinetic_j;
        result["potential"] = r.potential_j;
        result["mechanical"] = r.mechanical_j;
        result["loss"] = b.lost_j;
        result["work"] = b.work_j;
        result["contact"] = contacts[static_cast<std::size_t>(b.contact)];
        result["wall"] = b.wall;
        result["active"] = b.active;
        result["static_friction"] = b.friction.static_coefficient;
        result["kinetic_friction"] = b.friction.kinetic_coefficient;
        result["restitution"] = b.state.restitution;
        return result;
    }

    Array lab_markers(Rect2 bounds) const {
        if (!simulation_) return {};
        struct Marker { xy::BodyId id; Vector3 position; };
        const auto visible = simulation_->read([&](const xy::Simulation& sim) {
            std::vector<Marker> result;
            for (const auto& body : sim.mechanics().bodies()) {
                const auto pos = graphical(body.state.position_m);
                if (bounds.has_point({pos.x, pos.y})) result.push_back({body.id, pos});
            }
            return result;
        });
        Array markers;
        for (const auto& marker : visible) {
            Array entry;
            entry.push_back(marker.id);
            entry.push_back(marker.position);
            markers.push_back(entry);
        }
        return markers;
    }

    Array lab_events() const {
        if (!simulation_) return {};
        const auto events = simulation_->read([](const xy::Simulation& sim) { return sim.events(); });
        Array result;
        for (const auto& event : events) {
            Dictionary item;
            item["tick"] = event.tick;
            item["id"] = event.body;
            item["mass"] = event.mass_kg;
            item["material"] = label(xy::material_name(event.material));
            item["operation"] = event.operation == xy::MatterOperation::introduced ? "introduced" : "removed";
            result.push_back(item);
        }
        return result;
    }

#include "integration/godot/biochemistry.inc"
#include "integration/godot/cells.inc"

    Array chemistry_elements() const {
        Array result;
        for (const auto& e : chem::elements()) {
            Dictionary row;
            row["number"] = e.number;
            row["symbol"] = label(e.symbol);
            row["name"] = label(e.name);
            row["group"] = e.group;
            row["period"] = e.period;
            row["classification"] = label(e.classification);
            row["radioactive"] = e.entirely_radioactive;
            row["kind"] = static_cast<int>(e.weight.kind);
            row["low"] = e.weight.low;
            row["high"] = e.weight.high;
            row["uncertainty"] = e.weight.uncertainty;
            row["isotope"] = e.weight.isotope_number;
            row["estimated"] = e.weight.estimated;
            row["g_mol"] = e.model_g_mol;
            row["oxidation"] = label(e.oxidation_states);
            result.push_back(row);
        }
        return result;
    }

    Array chemistry_species() const {
        Array result;
        for (const auto& s : chem::species_catalog()) {
            Dictionary row;
            row["id"] = static_cast<int>(s.id);
            row["name"] = label(s.name);
            row["formula"] = label(s.formula);
            row["kg_mol"] = s.molar_kg;
            row["charge"] = s.charge;
            row["phases"] = s.phases;
            row["simulated"] = s.simulated;
            row["source"] = label(s.reference);
            if (s.formation_j_mol) row["formation_j_mol"] = *s.formation_j_mol;
            if (s.model_cp_j_mol_k > 0) row["cp"] = s.model_cp_j_mol_k;
            Dictionary atoms;
            for (const auto a : s.atoms) if (a.count) atoms[label(chem::element(a.element)->symbol)] = a.count;
            row["atoms"] = atoms;
            result.push_back(row);
        }
        return result;
    }

    Array chemistry_reactions() const {
        Array result;
        const auto formula = [](std::span<const chem::Term> terms) {
            String side;
            for (const auto& t : terms) {
                if (!side.is_empty()) side += " + ";
                if (t.coefficient > 1) side += String::num_int64(t.coefficient);
                side += label(chem::species(t.id)->formula);
            }
            return side;
        };
        for (const auto& r : chem::reactions()) {
            Dictionary row;
            row["id"] = static_cast<int>(r.id);
            row["name"] = label(r.name);
            row["equation"] = formula(r.reactants) + label(" → ") + formula(r.products);
            row["delta_j_mol"] = *chem::reaction_enthalpy(r);
            row["rate"] = r.rate_per_second;
            row["lower_k"] = r.min_k;
            row["upper_k"] = r.max_k;
            row["reverse"] = r.reverse ? static_cast<int>(*r.reverse) : -1;
            row["model"] = static_cast<int>(r.model);
            result.push_back(row);
        }
        return result;
    }

    Array chemistry_ids() const {
        Array result;
        if (!simulation_) return result;
        const auto count = simulation_->read([](const xy::Simulation& sim) { return sim.chemistry().size(); });
        result.resize(static_cast<std::int64_t>(count));
        for (std::size_t i = 0; i < count; ++i) result[static_cast<std::int64_t>(i)] = static_cast<std::int64_t>(i + 1);
        return result;
    }

    std::int64_t chemistry_create(double kelvin, double volume) {
        return simulation_ ? simulation_->command([&](xy::Simulation& sim) { return sim.chemistry().create(kelvin, volume); }) : 0;
    }

    bool chemistry_add(std::int64_t id, std::int64_t type, double amount, bool kg) {
        const auto s = chemical_species(type);
        const auto mol = kg ? chem::mol_from_kg(s, amount) : std::optional(amount);
        return simulation_ && mol && simulation_->command([&](xy::Simulation& sim) {
            return sim.chemistry().add(chemical_id(id), s, *mol);
        });
    }

    bool chemistry_move(const String& action, std::int64_t from, std::int64_t to, std::int64_t type, double amount, bool kg) {
        if (!simulation_) return false;
        const auto a = chemical_id(from);
        const auto b = chemical_id(to);
        const auto s = chemical_species(type);
        const auto mol = kg ? chem::mol_from_kg(s, amount) : std::optional(amount);
        return simulation_->command([&](xy::Simulation& sim) {
            auto& c = sim.chemistry();
            if (action == "mix") return c.mix(a, b);
            if (action == "transfer") return mol && c.transfer(a, b, s, *mol);
            return action == "withdraw" && mol && c.withdraw(a, s, *mol);
        });
    }

    bool chemistry_heat(std::int64_t id, double joules) {
        return simulation_ && simulation_->command([&](xy::Simulation& sim) { return sim.chemistry().heat(chemical_id(id), joules); });
    }

    bool chemistry_exchange(std::int64_t id, std::int64_t thermal_id, double joules) {
        if (thermal_id <= 0 || thermal_id > static_cast<std::int64_t>(xy::ThermalNetwork::reservoir_limit)) return false;
        return simulation_ && simulation_->command([&](xy::Simulation& sim) {
            return sim.transfer_chemical_heat(chemical_id(id), static_cast<xy::ReservoirId>(thermal_id), joules);
        });
    }

    bool chemistry_spark(std::int64_t id, double joules) {
        return simulation_ && simulation_->command([&](xy::Simulation& sim) { return sim.chemistry().spark(chemical_id(id), joules); });
    }

    bool chemistry_enable(std::int64_t id, std::int64_t reaction, bool enabled) {
        if (reaction < 0 || reaction >= static_cast<std::int64_t>(chem::reaction_count)) return false;
        return simulation_ && simulation_->command([&](xy::Simulation& sim) {
            return sim.chemistry().enable(chemical_id(id), static_cast<chem::ReactionId>(reaction), enabled);
        });
    }

    bool chemistry_locate(std::int64_t id, Vector2i point) {
        if (!simulation_ || !world_) return false;
        const auto region = world_->grid().chunk_at({point.x, point.y});
        return region && simulation_->command([&](xy::Simulation& sim) { return sim.chemistry().locate(chemical_id(id), *region); });
    }

    Dictionary chemistry_report(std::int64_t id) const {
        if (!simulation_ || !chemical_id(id)) return {};
        struct Data { chem::Reading read; std::array<double, chem::reaction_count> extent, limit; double activation;
            std::uint8_t reactions; bool sparked; xy::ChunkCoord region; };
        const auto data = simulation_->read([&](const xy::Simulation& sim) -> std::optional<Data> {
            const auto* r = sim.chemistry().get(chemical_id(id));
            if (!r) return std::nullopt;
            std::array<double, chem::reaction_count> limits{};
            for (const auto& reaction : chem::reactions())
                limits[static_cast<unsigned>(reaction.id)] = chem::limiting_extent(*r, reaction);
            return Data{sim.chemistry().read(chemical_id(id)), r->extent_mol, limits, r->activation_j, r->enabled, r->sparked, r->region};
        });
        if (!data) return {};
        const auto& r = data->read;
        auto out = describe_inventory(r.inventory);
        out["kelvin"] = r.thermal.kelvin;
        out["solid"] = r.thermal.water_fractions[0];
        out["liquid"] = r.thermal.water_fractions[1];
        out["vapor"] = r.thermal.water_fractions[2];
        out["enabled"] = data->reactions;
        out["activation_j"] = data->activation;
        out["sparked"] = data->sparked;
        out["region"] = Vector2i(static_cast<int>(data->region.x), static_cast<int>(data->region.y));
        out["excess_acid_mol"] = r.excess_acid_mol;
        if (r.volume_m3) out["volume_m3"] = *r.volume_m3;
        if (r.ph) out["ph"] = *r.ph;
        if (r.salt_saturation) out["salt_saturation"] = *r.salt_saturation;
        if (r.dissolved_salt_mol_kg) out["salt_mol_kg"] = *r.dissolved_salt_mol_kg;
        out["salt_limit_mol_kg"] = chem::salt_saturation_mol_kg;
        Dictionary concentrations;
        if (r.volume_m3) {
            for (const auto& s : chem::species_catalog())
                if (const auto m = r.inventory.mol[static_cast<unsigned>(s.id)]; m > 0)
                    concentrations[static_cast<int>(s.id)] = m / *r.volume_m3;
        }
        out["concentrations"] = concentrations;
        Array extents;
        for (const auto extent : data->extent) extents.push_back(extent);
        Array limits;
        for (const auto limit : data->limit) limits.push_back(limit);
        out["extents"] = extents;
        out["limits"] = limits;
        return out;
    }

    Dictionary chemistry_balance() const {
        if (!simulation_) return {};
        const auto b = simulation_->read([](const xy::Simulation& sim) { return sim.chemistry().balance(); });
        Dictionary out;
        out["current"] = describe_inventory(b.current);
        out["incoming"] = describe_inventory(b.incoming);
        out["outgoing"] = describe_inventory(b.outgoing);
        out["reacted"] = describe_inventory(b.reacted);
        out["residual"] = describe_inventory(b.residual);
        out["reaction_heat_j"] = b.reaction_heat_j;
        out["activation_j"] = b.activation_j;
        out["energy_residual_j"] = b.energy_residual_j();
        return out;
    }

    std::int64_t thermal_create(std::int64_t material, double mass, double celsius, std::int64_t phase) {
        if (!simulation_ || material < 0 || material >= static_cast<std::int64_t>(xy::Material::count) ||
            phase < 0 || phase > 3) return 0;
        const auto kelvin = xy::kelvin_from_celsius(celsius);
        if (!kelvin) return 0;
        const auto state = xy::thermal_state(static_cast<xy::Material>(material), mass, *kelvin,
                                             static_cast<xy::PhaseChoice>(phase));
        if (!state) return 0;
        return simulation_->command([&](xy::Simulation& sim) { return sim.thermal().experiment().add(*state); });
    }

    bool thermal_heat(std::int64_t id, double value, bool power) {
        if (!simulation_ || !valid_reservoir_id(id)) return false;
        return simulation_->command([&](xy::Simulation& sim) {
            auto& lab = sim.thermal().experiment();
            return power ? lab.set_power(id, value) : lab.apply_energy(id, value);
        });
    }

    bool thermal_boundary(std::int64_t boundary) {
        if (!simulation_ || boundary < 0 || boundary > 2) return false;
        return simulation_->command([&](xy::Simulation& sim) {
            sim.thermal().experiment().set_boundary(static_cast<xy::ThermalBoundary>(boundary));
            return true;
        });
    }

    bool thermal_contact(std::int64_t first, std::int64_t second, double area, double d1, double d2, bool connected) {
        if (!simulation_ || !valid_reservoir_id(first) || !valid_reservoir_id(second)) return false;
        return simulation_->command([&](xy::Simulation& sim) {
            auto& lab = sim.thermal().experiment();
            return connected ? lab.connect(first, second, area, d1, d2) : lab.disconnect(first, second);
        });
    }

    bool thermal_matter(std::int64_t from, std::int64_t to, double mass) {
        if (!simulation_ || !valid_reservoir_id(from) || (to != 0 && !valid_reservoir_id(to))) return false;
        return simulation_->command([&](xy::Simulation& sim) {
            auto& lab = sim.thermal().experiment();
            return to == 0 ? lab.withdraw(from, mass) : lab.transfer(from, to, mass);
        });
    }

    void thermal_reset() {
        if (simulation_) simulation_->command([](xy::Simulation& sim) { sim.thermal().reset_experiment(); });
    }

    void profile(bool enabled) {
        if(simulation_) simulation_->command([&](xy::Simulation& s){s.profile(enabled);});
    }
    Dictionary module_times() const {
        if(!simulation_) return {};
        return simulation_->read([](const xy::Simulation& s){
            Dictionary d;
            s.scheduler().report([&](const auto& name,auto t){
                d[label(name)]=t.ms;
                d[label(name+"_calls")]=t.calls;
            });
            d["processed_links"]=s.water().processed_links();
            d["considered_links"]=s.water().considered_links();
            d["marine_links"]=s.water().marine_links();
            d["last_soil_ms"]=s.water().soil_ms();
            return d;
        });
    }
    static xy::env::Evidence evidence(const xy::Simulation& s,xy::env::Node i) {
        return xy::env::observe(i,s.air(),s.water(),s.climate(),s.thermal().planet(),
                               s.clock().state().ticks*s.clock().delta());
    }
    Dictionary habitat_info(Vector2i point,bool strict) const {
        if(!simulation_ || !world_->grid().contains({point.x,point.y})) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto id=s.water().graph().index({point.x,point.y});
            auto e=xy::env::observe_site(id,s.air(),s.water(),s.climate(),s.thermal().planet(),
                                        s.clock().state().ticks*s.clock().delta());
            auto r=xy::env::evaluate(e,strict ? xy::env::Profile::soil() : xy::env::Profile{});
            Dictionary d;
            d["basin"]=id; d["chem_seconds"]=e.chemical_seconds;d["chem_swing"]=e.chemical_swing;
            d["region"]=s.water().graph().basins[id].column; d["status"]=int(r.status()); d["water"]=e.water; d["kelvin"]=e.kelvin;
            d["pa"]=e.pa; d["sun"]=e.sun; d["net"]=e.net; d["ph"]=e.ph; d["salt"]=e.molality;
            d["humidity"]=e.rh; d["seconds"]=e.seconds; d["swing"]=e.swing;
            Array failed,unknown,gas,available;
            for(unsigned j=0;j<xy::env::factors.size();++j) {
                if(r.failed&(1u<<j)) failed.push_back(String::utf8(xy::env::factors[j]));
                if(r.unknown&(1u<<j)) unknown.push_back(String::utf8(xy::env::factors[j]));
            }
            for(auto v:e.partial) gas.push_back(v);
            for(auto v:e.accessible) available.push_back(v);
            d["failed"]=failed; d["unknown"]=unknown; d["gas"]=gas; d["available"]=available;
            return d;
        });
    }
    Dictionary habitat_totals(bool strict) const {
        if(!simulation_) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto profile=strict ? xy::env::Profile::soil() : xy::env::Profile{};
            std::array<unsigned,3> counts{};
            std::array<unsigned,xy::env::factors.size()> bad{},missing{};
            for(xy::env::Node i=0;i<s.air().size();++i) {
                auto r=xy::env::evaluate(evidence(s,i),profile);
                ++counts[unsigned(r.status())];
                for(unsigned j=0;j<bad.size();++j) {
                    bad[j]+=(r.failed>>j)&1u; missing[j]+=(r.unknown>>j)&1u;
                }
            }
            Dictionary d,limits,unknown;
            for(unsigned j=0;j<bad.size();++j) {
                auto key=String::utf8(xy::env::factors[j]);
                if(bad[j]) limits[key]=bad[j];
                if(missing[j]) unknown[key]=missing[j];
            }
            d["compatible"]=counts[0]; d["incompatible"]=counts[1]; d["unknown"]=counts[2];
            d["limits"]=limits; d["missing"]=unknown;
            return d;
        });
    }
    int64_t water_revision() const {
        if(!simulation_) return 0;
        return int64_t(simulation_->landscape().layer_epoch);
    }
    int64_t biome_revision() const {
        if(!simulation_) return 0;
        return int64_t(simulation_->presentation().biomes.state().revision);
    }
    Dictionary biome_info(Vector2i point) const {
        xy::CellCoord p{point.x,point.y};
        if(!simulation_ || !world_->grid().contains(p)) return {};
        const auto sample=*world_->surface_at(p);
        return simulation_->read([&](const xy::Simulation& s){
            const auto& b=s.biomes();
            const auto site=b.site(*world_,p,sample,s.water().graph().index(p));
            Dictionary d;
            d["kind"]=int(site.kind); d["name"]=String::utf8(xy::env::names[unsigned(site.kind)]);
            d["potential"]=true; d["cover"]=site.cover; d["canopy"]=site.canopy;
            d["water"]=site.local.water; d["celsius"]=site.local.celsius; d["annual_mm"]=site.local.annual_mm;
            d["swing"]=site.local.swing; d["humidity"]=site.local.humidity; d["soil"]=site.local.soil;
            d["fertility"]=site.local.fertility; d["updates"]=b.state().updates; d["revision"]=b.state().revision;
            d["elapsed"]=s.climate().state().elapsed; d["consolidated"]=s.climate().consolidated();
            return d;
        });
    }
    PackedByteArray landscape_pixels(Vector2i origin,Vector2i extent,Vector2i size,bool classified) const {
        if(!simulation_ || size.x<=0 || size.y<=0 || size.x>512 || size.y>512 ||
           extent.x<=0 || extent.y<=0 || origin.x<0 || origin.y<0 ||
           !world_->grid().contains({int64_t(origin.x)+extent.x-1,int64_t(origin.y)+extent.y-1})) return {};
        const auto snapshot=simulation_->landscape();
        PackedByteArray pixels;
        pixels.resize(size.x*size.y*4);
        xy::env::paint(*world_,snapshot.biomes,{origin.x,origin.y},extent.x,extent.y,size.x,size.y,classified,
                       std::span<std::uint8_t>(pixels.ptrw(),pixels.size()),snapshot.layer.get());
        return pixels;
    }
    Dictionary soil_info(Vector2i point) const {
        if(!simulation_ || !world_->grid().contains({point.x,point.y})) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& h=s.water();
            auto id=h.graph().index({point.x,point.y});
            const auto v=h.soil(id);
            const auto& b=h.state().soil;
            Dictionary d;
            d["id"]=id; d["type"]=v.texture; d["unknown"]=v.unknown; d["dry_reference"]=v.solid_kg;
            d["compaction"]=v.compaction; d["porosity"]=v.pore/(h.graph().rho*v.volume);
            d["retention"]=v.retention; d["moisture"]=v.moisture; d["saturation"]=v.saturation;
            const auto& basin=h.graph().basins[id];
            d["area"]=basin.area;d["deep"]=v.groundwater;d["capacity"]=v.capacity;
            d["infiltrated"]=v.infiltrated;d["weathered"]=v.weathered;d["history"]=v.observed;
            d["cycles"]=v.cycles; d["swing"]=v.swing; d["elapsed"]=b.elapsed;
            d["alk"]=v.chemistry.alk;d["buffer"]=v.chemistry.buffer;d["dic"]=v.chemistry.dic;
            d["hco3"]=v.chemistry.hco3;d["co3"]=v.chemistry.co3;
            d["quality"]=int(v.chemistry.quality);d["n2"]=v.n2;
            // Original column inventory for this cell is a separate reference,
            // not an additional supply for the basin.
            xy::env::Elements geology{},gas{};
            if(const auto column=world_->matter_at({point.x,point.y})) {
                for(unsigned j=0;j<column->layers.size();++j) {
                    const auto comp=chem::material_composition(column->geology.layers[j].material);
                    for(auto part:comp.known) {
                        const auto& sp=*chem::species(part.species);
                        const double n=column->layers[j].dry_mass_kg*part.by_mass/sp.molar_kg;
                        for(auto atom:sp.atoms) if(atom.count) for(unsigned k=0;k<geology.size();++k)
                            if(xy::env::nutrients[k]==atom.element) geology[k]+=n*atom.count;
                    }
                }
            }
            const auto& air=s.air().at(basin.column);
            auto mol=[&](auto j){return air.kg[j]/xy::env::molar_masses()[j];};
            gas[0]=mol(xy::env::co2);
            gas[1]=2*mol(xy::env::vapor);
            gas[2]=mol(xy::env::vapor)+2*(gas[0]+mol(xy::env::oxygen));
            gas[3]=2*mol(xy::env::nitrogen);
            d["permeability"]=v.k; d["ph"]=v.ph; d["salinity"]=v.molality;
            d["fertility"]=v.fertility; d["physical"]=v.physical;
            d["runoff"]=b.drained; d["evap"]=b.evap; d["leached"]=b.leached;
            d["dissolved"]=b.dissolved; d["precipitated"]=b.precipitated;
            d["removed"]=v.erosion; d["moving"]=v.sediment; d["deposited"]=v.deposit;
            d["change"]=v.change; d["steps"]=b.steps; d["soil_kg"]=v.soil;
            d["modified"]=*world_->altitude_at({point.x,point.y})+v.change;
            Array texture,elements,inputs;
            for(auto f:v.fractions) texture.push_back(f);
            for(unsigned i=0;i<10;++i)
                elements.push_back(Array::make(v.fixed[i],v.bound[i],v.dissolved[i],v.available[i],v.water_atoms[i],
                    v.sorbed[i],v.sedimentary[i]+v.grains_in_transit[i],v.ground_atoms[i],v.surface_atoms[i],gas[i],geology[i]));
            for(auto m:b.input) inputs.push_back(m);
            d["texture"]=texture; d["elements"]=elements; d["inputs"]=inputs;
            return d;
        });
    }
    bool soil_add(Vector2i point,int salt,double mol) {
        if(!simulation_ || !world_->grid().contains({point.x,point.y}) || salt<1 || salt>4) return false;
        return simulation_->command([&](xy::Simulation& s) {
            auto& h=s.water();
            return h.add_salt(h.graph().index({point.x,point.y}),xy::env::Salt(salt),mol);
        });
    }
    Dictionary climate_info(Vector2i point) const {
        if(!simulation_ || !world_->grid().contains({point.x,point.y})) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& c=s.climate();
            const auto& air=s.air();
            const auto i=xy::env::Node(air.index({point.x,point.y}));
            const auto& col=air.at(i);
            const auto layer=c.layer(i,air,s.water(),s.thermal().planet().space_k);
            const auto r=air.read(i);
            const auto& d=c.at(i);
            const auto h=c.history(i);
            const auto& b=c.state().integral;
            Dictionary out;
            out["region"]=i; out["steps"]=c.state().updates; out["seconds"]=h.seconds;
            out["aridity"]=h.aridity().value_or(-1.);
            out["observed"]=h.seconds>0;
            out["mature"]=c.consolidated(); out["initial"]=d.initial_k;
            out["air"]=r.kelvin; out["ground"]=d.skin_k; out["pa"]=r.pa;
            out["rh"]=r.relative; out["east"]=col.east; out["south"]=col.south;
            out["cloud"]=layer.cloud; out["ir"]=layer.ir; out["solar"]=d.solar;
            out["net"]=d.net; out["air_net"]=d.air_net;
            out["rain"]=d.rain*3600; out["evap"]=d.evap*3600; out["supply"]=d.supply;
            out["error"]=b.residual(); out["incident"]=b.incoming;
            if(h.seconds>0) {
                out["mean"]=h.temperature/h.seconds; out["min"]=h.min_k; out["max"]=h.max_k;
                out["rain_mm"]=h.rain; out["evap_mm"]=h.evap; out["rh_mean"]=h.humidity/h.seconds;
                out["frost"]=h.frozen/h.seconds; out["water_mean"]=h.supply/h.seconds;
            }
            return out;
        });
    }
    Dictionary water_info(Vector2i point, bool totals) const {
        if(!simulation_ || !world_->grid().contains({point.x,point.y})) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& h=s.water();
            const auto& g=h.graph();
            const auto i=g.index({point.x,point.y});
            const auto& p=h.at(i);
            const auto& b=g.basins[i];
            const auto& l=h.ledger();
            const auto& cloud=h.state().clouds[b.column];
            auto r=h.read(i);
            Dictionary d;
            d["id"]=i;
            d["basins"]=g.basins.size();
            d["links"]=g.links.size();
            d["kind"]=int(b.kind);
            const auto shift=h.soil(i).change;
            d["terrain"]=*world_->altitude_at({point.x,point.y})+shift-b.channel;
            d["level"]=r.level+shift-b.channel;
            d["channel"]=b.channel;
            d["activity"]=int(h.activity(i));
            d["depth"]=r.depth;
            d["local_depth"]=!l.updates && !b.channel && p.kg==b.initial_kg ? double(world_->surface_at({point.x,point.y})->water_depth) :
                (p.kg ? std::max(0.,r.level-*world_->altitude_at({point.x,point.y})) : 0.);
            d["area"]=r.area;
            d["volume"]=p.kg/g.rho;
            d["liquid"]=r.liquid;
            d["ice"]=r.ice;
            d["kelvin"]=r.k;
            d["j"]=p.j;
            d["east"]=p.east;
            d["south"]=p.south;
            d["soil"]=p.soil;
            d["cap"]=b.pore_kg;
            d["saturation"]=r.saturation;
            d["evap"]=p.evaporated;
            d["rain"]=cloud.rain;
            d["cloud"]=cloud.kg;
            d["vapor"]=s.air().at(b.column).kg[xy::env::vapor];
            d["mol"]=r.mol;
            d["steps"]=l.updates;
            if(totals) {
                const auto t=h.totals(s.air(),&s.thermal(),&s.chemistry());
                d["ms"]=h.ms();
                d["mass"]=double(t.natural()+t.experiments);
                d["deep_kg"]=double(t.deep);
                d["recharge_kg"]=h.state().soil.percolated;
                d["springs_kg"]=h.state().soil.springs;
                d["experiments"]=double(t.experiments);
                d["initial"]=double(l.initial);
                d["map_water"]=world_->matter_statistics().water.mass_kg;
                d["energy"]=double(t.energy);
                d["mass_error"]=double(t.error);
                d["energy_error"]=double(t.error_j);
                d["moved"]=double(l.moved);
                d["evaporated"]=double(l.evap);
                d["condensed"]=double(l.condensed);
                d["infiltrated"]=double(l.infiltration);
                d["rained"]=double(l.rain);
                d["input"]=double(l.input);
                d["input_j"]=double(l.input_j);
                d["solar_j"]=double(l.solar_j);
                d["skin_j"]=double(l.skin_j);
            }
            return d;
        });
    }
    bool water_command(Vector2i point,const String& action,double amount,int id,int species) {
        if(!simulation_ || !world_->grid().contains({point.x,point.y}) || !std::isfinite(amount)) return false;
        return simulation_->command([&](xy::Simulation& s) {
            auto& h=s.water();
            const auto i=h.graph().index({point.x,point.y});
            if(action=="water") return h.add(i,amount,293.15);
            if(action=="heat") return h.heat(i,amount);
            if(action=="salt") return h.salt(i,amount);
            if(action=="pour" && id>0) return h.pour(i,s.thermal().experiment(),id,amount);
            if(action=="dissolve" && id>0 && species>0 && species<int(xy::env::Ion::count))
                return h.dissolve(i,s.chemistry(),id,xy::env::Ion(species),amount);
            return false;
        });
    }

    Dictionary air_info(Vector2i point, bool totals) const {
        if (!simulation_ || !world_->grid().contains({point.x,point.y})) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& air=s.air();
            const auto i=air.index({point.x,point.y});
            const auto& a=air.at(i);
            const auto r=air.read(i);
            Dictionary d;
            d["region"]=i;
            d["side"]=air.side();
            d["altitude"]=a.altitude;
            d["area"]=a.area;
            d["scale"]=r.scale_m;
            d["volume"]=r.volume;
            d["mass"]=a.mass();
            d["kelvin"]=r.kelvin;
            d["energy"]=a.energy;
            d["pressure"]=r.pa;
            d["density"]=r.density;
            d["relative"]=r.relative;
            d["absolute"]=r.absolute;
            d["specific"]=r.specific;
            d["sat_pa"]=r.saturation_pa;
            d["dew"]=r.dew;
            d["east"]=a.east;
            d["south"]=a.south;
            d["steps"]=air.ledger().updates;
            Array gas;
            for (unsigned g=0;g<xy::env::gas_count;++g)
                gas.push_back(Array::make(a.kg[g],r.fractions[g],r.partial[g]));
            d["gases"]=gas;
            if (totals) {
                const auto t=air.totals();
                const auto& b=air.ledger();
                double mass_error=0;
                for (unsigned g=0;g<xy::env::gas_count;++g)
                    mass_error+=std::abs(t.kg[g]-b.initial.kg[g]-b.external.kg[g]-
                        (g==xy::env::vapor ? double(s.water().ledger().evap-s.water().ledger().condensed) : 0.));
                d["mass_error"]=mass_error;
                d["energy_error"]=double(t.energy-b.initial.energy-b.external.energy+b.contact_j-b.climate_j-s.water().ledger().air_j);
                d["contact"]=double(b.contact_j);
                d["transported"]=double(b.transported_kg);
                d["mixed"]=double(b.mixed_kg);
                d["ms"]=air.ms();
            }
            return d;
        });
    }
    bool air_command(Vector2i point, const String& operation, int gas, double amount, Vector2i other) {
        if (!simulation_ || !world_->grid().contains({point.x,point.y}) || !std::isfinite(amount)) return false;
        return simulation_->command([&](xy::Simulation& s) {
            auto& air=s.air();
            auto i=air.index({point.x,point.y});
            if(operation=="gas" && gas>=0 && gas<int(xy::env::gas_count))
                return air.change(i,xy::env::Gas(gas),amount);
            if(operation=="heat") return air.heat(i,amount);
            if(operation=="pressure") return air.pressure(i,amount);
            if(operation=="transfer" && world_->grid().contains({other.x,other.y}))
                return air.transfer(i,air.index({other.x,other.y}),amount);
            return false;
        });
    }

    Dictionary environment_map(int mode) const {
        if(!simulation_ || mode<24 || mode==55 || mode>74) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& air=s.air();
            PackedByteArray pixels;
            pixels.resize(air.size()*4);
            auto* out=pixels.ptrw();
            if(mode>=58) {
                const auto& h=s.water();
                const auto& g=h.graph();
                std::vector<xy::env::Pixel> colors;
                colors.reserve(g.basins.size());
                for(xy::env::Node id=0;id<g.basins.size();++id) {
                    const auto v=h.soil(id);
                    const double area=g.basins[id].area;
                    double f=0;bool missing=false;
                    switch(mode) {
                        case 58: f=std::log1p(v.groundwater/area)/std::log(1001.);missing=!v.capacity;break;
                        case 59: f=v.capacity?v.groundwater/v.capacity:0;missing=!v.capacity;break;
                        case 60: f=std::log1p(v.infiltrated/area)/std::log(1001.);break;
                        case 61: f=std::log1p(1.e9*v.weathered/area)/std::log(1.e7);break;
                        case 62: f=.5+.5*std::asinh(1e6*v.chemistry.alk)/std::asinh(1000.);missing=v.ph<0;break;
                        case 73: f=std::log1p(v.chemistry.dic*1e6)/std::log(1001.);missing=!v.liquid;break;
                        case 74: f=std::log1p(v.chemistry.buffer*1e6)/std::log(1001.);missing=v.ph<0;break;
                        default: {
                            const auto mol=v.available[mode-63]/area;
                            if(mode==63) f=std::log1p(1e9*mol)/std::log1p(1e9);
                            else if(mode<=65) f=std::log1p(mol)/std::log1p(1e5);
                            else f=std::log1p(1e12*mol)/std::log1p(1e7);
                            break;
                        }
                    }
                    colors.push_back(missing ? inactive_thermal : thermal_color(f));
                }
                // One basin per sample, bounded atlas for large universes.
                const int height=int(g.owner.size()/g.width),side=std::max(1,(std::max(g.width,height)+1023)/1024);
                const int nx=(g.width+side-1)/side,ny=(height+side-1)/side;
                pixels.resize(nx*ny*4);out=pixels.ptrw();
                for(int y=0;y<height;y+=side) for(int x=0;x<g.width;x+=side) {
                    const auto& color=colors[g.owner[std::min(y+side/2,height-1)*g.width+std::min(x+side/2,g.width-1)]];
                    out=std::copy(color.begin(),color.end(),out);
                }
                Dictionary result;
                result["side"]=side;result["size"]=Vector2i(nx,ny);result["pixels"]=pixels;
                return result;
            } else if(mode>=56) {
                const auto requirements=mode==57 ? xy::env::Profile::soil() : xy::env::Profile{};
                constexpr xy::env::Pixel colors[]{{65,193,160,255},{196,95,74,255},{105,124,150,255}};
                for(xy::env::Node i=0;i<air.size();++i) {
                    const auto r=xy::env::evaluate(evidence(s,i),requirements);
                    const auto& c=colors[unsigned(r.status())];
                    out=std::copy(c.begin(),c.end(),out);
                }
            } else if(mode>=47) {
                for(xy::env::Node i=0;i<air.size();++i) {
                    auto d=s.water().regional_soil(i);
                    const double n=std::accumulate(d.available.begin()+3,d.available.end(),0.);
                    const double v[]{d.texture/3.,d.moisture*2,d.fertility,std::log1p(n)/std::log(1001.),
                        (d.ph-3)/8.,(std::log10(std::max(d.k,1e-20))+20)/12.,d.saturation,std::log1p(d.erosion)/std::log(10001.)};
                    const auto color=mode==51 && d.ph<0 ? inactive_thermal : thermal_color(v[mode-47]);
                    out=std::copy(color.begin(),color.end(),out);
                }
            } else if(mode>=40) {
                const auto& c=s.climate();
                for(xy::env::Node i=0;i<air.size();++i) {
                    const auto& d=c.at(i);
                    const auto h=c.history(i);
                    const auto r=air.read(i);
                    const auto& col=air.at(i);
                    const double v[]{((h.seconds ? h.temperature/h.seconds : d.initial_k)-250)/70,
                        std::log1p(h.rain)/std::log(201.),h.seconds ? h.humidity/h.seconds : r.relative,0,
                        c.layer(i,air,s.water(),s.thermal().planet().space_k).cloud,
                        h.aridity().value_or(0.),(d.net+450)/1500};
                    const bool missing=(mode==45 && !h.aridity()) || (!h.seconds && (mode==41 || mode==46));
                    auto color=missing ? inactive_thermal : mode==43 ? flow_pixel(col.east,col.south,1e6) : thermal_color(v[mode-40]);
                    out=std::copy(color.begin(),color.end(),out);
                }
            } else if(mode>=31) {
                struct Tile {
                    double kg{},area{},east{},south{},evap{},soil{},capacity{},bulk{},ice{},mol{};
                };
                std::vector<Tile> tiles(air.size());
                const auto& h=s.water();
                const auto& g=h.graph();
                for(xy::env::Node i=0;i<g.basins.size();++i) {
                    const auto& b=g.basins[i];
                    const auto& p=h.at(i);
                    const auto r=h.read(i);
                    auto& t=tiles[b.column];
                    t.kg+=p.kg; t.area+=r.area; t.east+=p.east; t.south+=p.south;
                    t.evap+=p.evaporated; t.soil+=p.soil; t.capacity+=b.pore_kg; t.bulk+=b.bulk_m3;
                    t.ice+=r.ice; t.mol+=r.mol;
                }
                for(std::size_t i=0;i<tiles.size();++i) {
                    const auto& t=tiles[i];
                    const auto area=air.at(i).area;
                    const double v[]{std::log1p(t.kg/g.rho/std::max(.001,t.area))/std::log(101.),
                        std::log1p(std::hypot(t.east,t.south))/std::log(100001.),0,
                        t.evap/area*3600,h.state().clouds[i].rain/area*360,
                        t.soil/g.rho/std::max(.001,t.bulk)*2,t.soil/std::max(.001,t.capacity),
                        t.ice/std::max(.001,t.kg),t.mol/std::max(.001,t.kg-t.ice)};
                    auto color=mode==33 ? flow_pixel(t.east,t.south,1e5) : thermal_color(v[mode-31]);
                    out=std::copy(color.begin(),color.end(),out);
                }
            } else for(std::size_t i=0;i<air.size();++i) {
                const auto& col=air.at(i);
                const auto r=air.read(i);
                const double values[]{(r.kelvin-260)/60,(r.pa-70000)/45000,r.density/1.6,r.relative,
                    (r.fractions[xy::env::oxygen]-.18)/.06,r.fractions[xy::env::co2]/.001};
                auto color=mode==30 ? flow_pixel(col.east,col.south,1e6) : thermal_color(values[mode-24]);
                out=std::copy(color.begin(),color.end(),out);
            }
            Dictionary d;
            d["size"]=Vector2i(air.width(),air.height());
            d["pixels"]=pixels;
            d["side"]=air.side();
            return d;
        });
    }

    static std::array<std::uint8_t,4> flow_pixel(double x,double y,double scale) {
        const double magnitude=std::hypot(x,y);
        if (magnitude<1e-9) return {128,128,0,255};
        return {unit_byte(.5+.5*x/magnitude),unit_byte(.5+.5*y/magnitude),
            unit_byte(std::log1p(magnitude)/std::log1p(scale)),255};
    }

    Dictionary solar_info() const {
        if (!simulation_) return {};
        const auto status=simulation_->presentation();
        auto out=describe_sky(status.planet,solar::sky(status.planet,status.clock.simulated_s));
        add_radiation(out,status.light);
        return out;
    }

    Dictionary solar_cell(Vector2i pos) const {
        const xy::CellCoord pt{pos.x,pos.y};
        if (!simulation_ || !world_->grid().contains(pt)) return {};
        auto [p, time, c,sky] = simulation_->read([&](const xy::Simulation& sim) {
            const auto layer=sim.climate().layer(sim.air().index(pt),sim.air(),sim.water(),sim.thermal().planet().space_k);
            return std::tuple{sim.thermal().planet(), sim.clock().report().simulated_s, *sim.thermal().cell(pt),layer};
        });
        const auto m = c.active ? c.reservoirs[c.layers[2].id ? 2 : c.layers[0].id ? 0 : 1].state.material
                                : surface_material(*world_, pt);
        const auto normal = m == xy::Material::water ? xy::Vec3{0,0,1} : solar::terrain_normal(*world_, pt);
        const auto flux = solar::sky(p, time).incident(normal);
        const auto& top = c.reservoirs[c.layers[2].id ? 2 : c.layers[0].id ? 0 : 1];
        const auto reading = xy::phase_reading(top.state);
        const auto optical = solar::properties(m, reading.fractions[0]);
        Dictionary d;
        d["active"] = c.active;
        d["material"] = label(xy::material_name(m));
        d["albedo"] = optical.albedo;
        d["emissivity"] = optical.emissivity;
        d["area"] = world_->cell_area_m2() / normal.z;
        d["flux"] = flux;
        d["absorbed"] = flux * sky.transmission() * (1 - optical.albedo);
        if (c.active) {
            d["kelvin"] = reading.kelvin;
            d["emission"] = solar::emission(reading.kelvin, optical.emissivity, sky.sky_k());
        }
        return d;
    }

    bool solar_configure(double latitude, double epoch) {
        return simulation_ && simulation_->command([&](xy::Simulation& sim) {
            auto p = sim.thermal().planet();
            p.latitude_deg = latitude;
            p.epoch_s = epoch;
            return sim.thermal().configure_sun(p, sim.clock().config().hz);
        });
    }

    Dictionary solar_preview(double latitude, double day, double hour, double slope, double aspect) const {
        if (!simulation_ || !(day >= 1 && day <= 366 && hour >= 0 && hour < 24 &&
            slope >= 0 && slope <= 90 && aspect >= 0 && aspect <= 360)) return {};
        auto p = simulation_->read([](const xy::Simulation& sim) { return sim.thermal().planet(); });
        p.latitude_deg = latitude;
        p.epoch_s = 0;
        if (!p.valid()) return {};
        const auto preview = solar::sky(p, (day - 1) * p.day_s + hour * 3600);
        auto d = describe_sky(p, preview);
        d["tilted"] = preview.incident(solar::oriented_normal(slope, aspect));
        return d;
    }

    Array solar_series(const Dictionary& config, const Dictionary& sample) const {
        if (!simulation_) return {};
        auto p = simulation_->read([](const xy::Simulation& sim) { return sim.thermal().planet(); });
        const double slope = config.get("slope", 0.), aspect = config.get("aspect", 0.);
        p.latitude_deg = config.get("latitude", 0.);
        p.epoch_s = (double(config.get("day", 1.)) - 1) * p.day_s;
        const int id = sample.get("id", -1);
        if (!p.valid() || !(slope >= 0 && slope <= 90 && aspect >= 0 && aspect <= 360) ||
            id < 0 || id >= int(xy::Material::count)) return {};
        const auto m = static_cast<xy::Material>(id);
        const auto state = xy::thermal_state(m, sample.get("mass", 100.), sample.get("kelvin", 293.15));
        const xy::RadiativeProperties optical{sample.get("albedo", -1.),sample.get("emissivity", -1.)};
        if (!state || !optical.valid() || state->mass_kg < 1 || state->mass_kg > 1e6) return {};
        Array output;
        for (auto& point : solar::preview(p, {*state, optical, bool(sample.get("automatic", false))},
                solar::oriented_normal(slope, aspect), config.get("annual", false))) {
            output.push_back(Array::make(point.elapsed_s,point.flux,point.kelvin,point.absorbed_j,
                point.emitted_j,point.change_j,point.residual_j,point.incident_j));
        }
        return output;
    }

    bool thermal_activate(Vector2i point) {
        if (!world_ || !simulation_) return false;
        const auto coord = world_->grid().chunk_at({point.x, point.y});
        if (!coord) return false;
        return simulation_->command([&](xy::Simulation& sim) { return sim.thermal().activate(*coord); });
    }

    Dictionary thermal_cell(Vector2i point) const {
        if (!simulation_) return {};
        const auto cell = simulation_->read([&](const xy::Simulation& sim) {
            return sim.thermal().cell({point.x, point.y});
        });
        if (!cell) return {};
        Array layers;
        for (std::size_t i = 0; i < cell->layers.size(); ++i) {
            if (!cell->layers[i].id) continue;
            auto layer = describe_reservoir(cell->reservoirs[i]);
            layer["depth"] = cell->layers[i].depth_m;
            layer["layer"] = i == 0 ? "Cobertura" : i == 1 ? "Substrato" : "Água superficial";
            layers.push_back(layer);
        }
        Dictionary out;
        out["estimated"] = cell->estimated_k;
        out["active"] = cell->active;
        out["layers"] = layers;
        return out;
    }

    Dictionary thermal_report(std::int64_t first, std::int64_t second) const {
        if (!simulation_) return {};
        struct Snapshot {
            xy::Reservoir first, second;
            xy::ThermalTotals totals;
            xy::Balance energy, mass;
            xy::MatterTransfer transfer;
            std::optional<xy::HeatContact> contact;
            std::optional<double> equilibrium;
            double seconds{};
            long double transformed{};
            std::uint64_t steps{};
            int boundary{};
        };
        const auto s = simulation_->read([&](const xy::Simulation& sim) {
            const auto& thermal = sim.thermal();
            const auto& lab = thermal.experiment();
            const auto a = valid_reservoir_id(first) ? static_cast<xy::ReservoirId>(first) : 0;
            const auto b = valid_reservoir_id(second) ? static_cast<xy::ReservoirId>(second) : 0;
            const auto* ra = lab.get(a);
            const auto* rb = lab.get(b);
            return Snapshot{ra ? *ra : xy::Reservoir{}, rb ? *rb : xy::Reservoir{}, lab.totals(),
                lab.energy_balance(), lab.mass_balance(), lab.last_matter_transfer(), lab.contact(a, b),
                lab.equilibrium(a, b), lab.elapsed_s(), lab.transformed_kg(), thermal.steps(),
                static_cast<int>(lab.boundary())};
        });
        Dictionary out;
        out["a"] = describe_reservoir(s.first);
        out["b"] = describe_reservoir(s.second);
        out["totals"] = describe_thermal_totals(s.totals);
        out["matter"] = describe_balance(s.mass, s.totals.mass_kg);
        out["energy"] = describe_balance(s.energy, s.totals.total_j());
        out["seconds"] = s.seconds;
        out["steps"] = s.steps;
        out["boundary"] = s.boundary;
        out["transformed"] = static_cast<double>(s.transformed);
        out["connected"] = s.contact.has_value();
        out["conducted"] = s.contact ? s.contact->transferred_j : 0;
        out["last_w"] = s.contact ? s.contact->last_w : 0;
        out["flux_w_m2"] = s.contact ? s.contact->last_w / s.contact->area_m2 : 0;
        out["equilibrium_k"] = s.equilibrium ? Variant(*s.equilibrium) : Variant();
        out["transfer_from"] = s.transfer.from;
        out["transfer_to"] = s.transfer.to;
        out["transfer_mass"] = s.transfer.mass_kg;
        out["transfer_j"] = s.transfer.carried_j;
        return out;
    }

    Array thermal_reservoirs() const {
        if (!simulation_) return {};
        const auto live = simulation_->read([](const xy::Simulation& sim) {
            const auto& lab = sim.thermal().experiment();
            std::vector<std::pair<xy::ReservoirId, xy::Material>> ids;
            for (xy::ReservoirId id = 1; id <= lab.size(); ++id) {
                const auto* r = lab.get(id);
                if (r->state.mass_kg > 0) ids.emplace_back(id, r->state.material);
            }
            return ids;
        });
        Array out;
        for (const auto& [id, material] : live) {
            Dictionary entry;
            entry["id"] = id;
            entry["material"] = label(xy::material_name(material));
            out.push_back(entry);
        }
        return out;
    }

    Dictionary thermal_statistics() const {
        if (!simulation_) return {};
        struct Snapshot {
            xy::RegionalThermalTotals regions;
            xy::MechanicalBalance mechanical;
            double ms;
            std::uint64_t steps;
            std::size_t lab_bytes;
        };
        const auto s = simulation_->read([](const xy::Simulation& sim) {
            const auto& th = sim.thermal();
            return Snapshot{th.regional_totals(), sim.mechanical_balance(), th.processing_ms(), th.steps(),
                th.experiment().memory_bytes()};
        });
        auto out = describe_thermal_totals(s.regions.totals);
        add_radiation(out, s.regions.sunlight);
        out["stored_j"] = double(s.regions.totals.total_j());
        out["regions"] = s.regions.regions;
        out["region_bytes"] = s.regions.memory_bytes;
        out["lab_bytes"] = s.lab_bytes;
        out["conducted"] = static_cast<double>(s.regions.internal_j);
        out["energy_residual"] = static_cast<double>(s.regions.energy_residual);
        out["mass_residual"] = static_cast<double>(s.regions.mass_residual);
        out["ms"] = s.ms;
        out["steps"] = s.steps;
        out["kinetic"] = static_cast<double>(s.mechanical.kinetic_j);
        out["potential"] = static_cast<double>(s.mechanical.potential_j);
        out["mechanical_in"] = static_cast<double>(s.mechanical.introduced_j);
        out["mechanical_out"] = static_cast<double>(s.mechanical.removed_j);
        out["work"] = static_cast<double>(s.mechanical.work_j);
        out["dissipation"] = static_cast<double>(s.mechanical.dissipated_j);
        out["mechanical_residual"] = static_cast<double>(s.mechanical.residual());
        return out;
    }

    Array thermal_tiles(bool capacity_map) const { return regional_tiles(capacity_map ? 19 : 16); }

    Array regional_tiles(int mode) const {
        if (!simulation_) return {};
        struct Tile {
            Vector2i origin, size;
            std::vector<std::uint8_t> pixels;
        };
        const auto tiles = simulation_->read([&](const xy::Simulation& sim) {
            std::vector<Tile> result;
            for (const auto& [key, region] : sim.thermal().regions()) {
                (void)key;
                const auto& layout = region.layout;
                Tile tile{{static_cast<int>(layout.origin.x), static_cast<int>(layout.origin.y)},
                    {static_cast<int>(layout.width), static_cast<int>(layout.height)}, {}};
                tile.pixels.reserve(region.cells.size() * 4);
                for (std::size_t i = 0; i < region.cells.size(); ++i) {
                    const auto& cell = region.cells[i];
                    const auto* cover = region.network.get(cell[0].id);
                    const auto* base = region.network.get(cell[1].id);
                    const auto* water = region.network.get(cell[2].id);
                    const auto* top = water ? water : (cover ? cover : base);
                    auto rgba = inactive_thermal;
                    if (top) {
                        if (mode >= 20) {
                            const auto r = xy::phase_reading(top->state);
                            const auto optical = solar::properties(top->state.material, r.fractions[0]);
                            rgba = mode == 23 ? thermal_color(solar::emission(r.kelvin, optical.emissivity,
                                sim.thermal().planet().space_k) / 600) : optical_sample(region.normals[i], optical.albedo);
                        } else if (mode == 19) {
                            double capacity = 0;
                            for (const auto* r : {cover, base, water}) {
                                if (r) capacity += xy::thermal_capacity(r->state.mass_kg,
                                    xy::phase_reading(r->state).specific_heat.value_or(0.));
                            }
                            rgba = thermal_color(capacity / (2.5e6 * world_->cell_area_m2()));
                        } else {
                            rgba = temperature_color(xy::phase_reading(top->state).kelvin);
                        }
                    }
                    tile.pixels.insert(tile.pixels.end(), rgba.begin(), rgba.end());
                }
                result.push_back(std::move(tile));
            }
            return result;
        });
        Array out;
        for (const auto& tile : tiles) {
            PackedByteArray pixels;
            if (pixels.resize(static_cast<std::int64_t>(tile.pixels.size())) != 0) continue;
            std::copy(tile.pixels.begin(), tile.pixels.end(), pixels.ptrw());
            Dictionary entry;
            entry["origin"] = tile.origin;
            entry["size"] = tile.size;
            entry["pixels"] = pixels;
            out.push_back(entry);
        }
        return out;
    }

    String storage_open(const String& directory) {
        if (storage_job_ || job_) return "Há uma operação em andamento.";
        try {
            const auto path = text_utf8(directory);
            if (path.empty()) return "Diretório do repositório ausente.";
            storage_ = std::make_shared<store::WorldRepository>(
                std::filesystem::path(std::u8string(path.begin(), path.end())));
            storage_settings_ = storage_->settings();
            enable_history(false);
            return {};
        } catch (const std::exception& error) { return label(error.what()); }
    }

    Dictionary storage_catalog() const {
        Dictionary result;
        if (!storage_) { result["error"] = "Repositório indisponível."; return result; }
        try {
            Array entries;
            for (const auto& w : storage_->worlds()) {
                Dictionary row;
                row["id"] = w.id;
                row["revision"] = w.current;
                row["name"] = label(w.name);
                row["description"] = label(w.description);
                row["seed"] = label(w.seed);
                row["created"] = label(w.created);
                row["updated"] = label(w.updated);
                row["played"] = label(w.played);
                row["bytes"] = w.bytes;
                row["seconds"] = w.seconds;
                row["ticks"] = label(w.ticks);
                row["version"] = w.version;
                row["integrity"] = label(w.integrity);
                row["map_mode"] = w.map_mode;
                if (!w.thumbnail.empty()) {
                    const auto p = (storage_->directory() / w.thumbnail).u8string();
                    row["thumbnail"] = String::utf8(reinterpret_cast<const char*>(p.data()), p.size());
                } else {
                    row["thumbnail"] = "";
                }
                entries.push_back(row);
            }
            const auto s = storage_->settings();
            result["worlds"] = entries;
            result["last_world"] = s.last_world;
            result["autosave"] = s.autosave;
            result["interval"] = s.interval_seconds;
            result["retention"] = s.automatic_revisions;
            result["compression"] = s.compression;
            const auto [sqlite, zstd] = store::WorldRepository::library_versions();
            result["sqlite"] = label(sqlite);
            result["zstd"] = label(zstd);
        } catch (const std::exception& error) { result["error"] = label(error.what()); }
        return result;
    }

    Dictionary storage_revisions(std::int64_t id) const {
        Dictionary out;
        if (!storage_) return out;
        try {
            Array entries;
            for (const auto& revision : storage_->revisions(id)) entries.push_back(revision_values(revision));
            out["rows"] = entries;
        } catch (const std::exception& error) { out["error"] = label(error.what()); }
        return out;
    }

    String storage_settings(bool autosave, int interval, int retention, int compression) {
        if (!storage_ || storage_job_) return "Repositório ocupado ou indisponível.";
        try {
            const store::Settings s{autosave, static_cast<unsigned>(interval), static_cast<unsigned>(retention), compression, 0};
            storage_->configure(s);
            storage_settings_ = s;
            return {};
        } catch (const std::exception& error) { return label(error.what()); }
    }

    String storage_admin(const String& action, std::int64_t id, const String& name, const String& description) {
        if (!storage_ || storage_job_) return "Repositório ocupado ou indisponível.";
        try {
            if (action == "rename") storage_->rename(id,text_utf8(name),text_utf8(description));
            else if (action == "archive") storage_->archive(id);
            else if (action == "map") {
                storage_->map_preference(id, name.to_int());
            } else return "Operação desconhecida.";
            return {};
        } catch (const std::exception& error) { return label(error.what()); }
    }

    String storage_begin(const String& operation, std::int64_t id, std::int64_t revision,
                         const String& name, const String& description, const PackedByteArray& thumbnail) {
        if (!storage_ || storage_job_ || job_) return "Repositório ocupado ou indisponível.";
        try {
            auto action = text_utf8(operation);
            if (action != "load" && action != "duplicate" && action != "initial" && action != "manual" &&
                action != "automatic" && action != "backup") return "Operação desconhecida.";
            const bool save = action != "load" && action != "duplicate";
            if (save && (!world_ || !simulation_ || (action != "initial" && (id <= 0 || id != stored_world_))))
                return "Universo ativo indisponível para salvamento.";
            start_measurement();
            auto job = std::make_unique<StorageJob>();
            job->operation = action;
            auto state = save ? std::optional(simulation_->capture(job->token)) : std::nullopt;
            std::vector<std::byte> preview;
            if (thumbnail.size() > 0 && thumbnail.size() <= 512 * 1024) {
                const auto* bytes = reinterpret_cast<const std::byte*>(thumbnail.ptr());
                preview.assign(bytes, bytes + thumbnail.size());
            }
            auto* result = job.get();
            storage_worker_ = std::jthread([result, repo = storage_, world = world_, state = std::move(state),
                id, revision, name = text_utf8(name), description = text_utf8(description), preview = std::move(preview)] {
                const auto update = [result](double p) { result->progress.store(p, std::memory_order_relaxed); };
                try {
                    if (result->operation == "load") {
                        result->loaded = repo->load(id,revision,update);
                        result->revision = result->loaded->revision;
                    } else if (result->operation == "duplicate") {
                        result->revision = repo->duplicate(id,name,update);
                    } else if (result->operation == "initial") {
                        result->revision = repo->create(name,description,*world,*state,preview,update);
                    } else {
                        const auto kind = result->operation == "manual" ? store::SaveKind::manual :
                            result->operation == "automatic" ? store::SaveKind::automatic : store::SaveKind::backup;
                        result->revision = repo->save(id,kind,*world,*state,update);
                    }
                } catch (const std::exception& error) {
                    result->error = error.what();
                }
                result->done.store(true,std::memory_order_release);
            });
            storage_job_ = std::move(job);
            return {};
        } catch (const std::exception& error) { return label(error.what()); }
    }

    Dictionary storage_poll() {
        Dictionary out;
        if (!storage_job_) { out["state"] = "idle"; return out; }
        out["operation"] = label(storage_job_->operation);
        measure();
        if (!storage_job_->done.load(std::memory_order_acquire)) {
            out["state"] = "running";
            out["progress"] = storage_job_->progress.load(std::memory_order_relaxed);
            return out;
        }
        storage_worker_.join();
        auto job = std::move(storage_job_);
        if (job->operation == "automatic") autosave_.reset();
        if (job->error.empty()) {
            try {
                if (job->loaded) {
                    auto next_world = std::shared_ptr<xy::World>(std::move(job->loaded->snapshot.world));
                    auto next_sim = std::make_unique<xy::RealtimeSimulation>(*next_world,
                        std::move(job->loaded->snapshot.simulation));
                    simulation_.reset();
                    world_ = std::move(next_world);
                    simulation_ = std::move(next_sim);
                    job->token = simulation_->revision_token();
                }
                if (job->operation != "duplicate") {
                    finish_measurement(job->operation,&job->revision);
                    stored_world_ = job->revision.world;
                    saved_token_ = job->token;
                    autosave_.reset();
                }
                out["state"] = "ready";
                out["revision"] = revision_values(job->revision);
                return out;
            } catch (const std::exception& error) { job->error = error.what(); }
        }
        out["state"] = "error";
        out["error"] = label(job->error);
        return out;
    }

    bool storage_dirty() const {
        return stored_world_ && simulation_ && simulation_->revision_token() != saved_token_;
    }

    bool storage_autosave() const {
        return autosave_.due(storage_settings_, stored_world_ > 0, storage_job_ || job_, storage_dirty());
    }

protected:
    static void _bind_methods() {
        ClassDB::bind_method(D_METHOD("create_world", "seed"), &XYWorld::create_world);
        ClassDB::bind_method(D_METHOD("create_configured_world", "seed", "size", "chunk_side", "metres_per_cell", "depth_m"),
                             &XYWorld::create_configured_world, DEFVAL(xy::StrataConfig{}.accounted_depth_m));
        ClassDB::bind_method(D_METHOD("world_info"), &XYWorld::world_info);
        ClassDB::bind_method(D_METHOD("start_world", "seed", "depth_m"), &XYWorld::start_world,
                             DEFVAL(xy::StrataConfig{}.accounted_depth_m));
        ClassDB::bind_method(D_METHOD("creation_limits"), &XYWorld::creation_limits);
        ClassDB::bind_method(D_METHOD("random_seed"), &XYWorld::random_seed);
        ClassDB::bind_method(D_METHOD("enable_history","enabled"), &XYWorld::enable_history);
        ClassDB::bind_method(D_METHOD("memory_usage"), &XYWorld::memory_usage);
        ClassDB::bind_method(D_METHOD("estimate_world","seed","size","depth","base"), &XYWorld::estimate_world);
        ClassDB::bind_method(D_METHOD("start_configured","seed","size","depth","base","name"), &XYWorld::start_configured);
        ClassDB::bind_method(D_METHOD("poll_generation"), &XYWorld::poll_generation);
        ClassDB::bind_method(D_METHOD("world_statistics"), &XYWorld::world_statistics);
        ClassDB::bind_method(D_METHOD("inspect_cell", "cell"), &XYWorld::inspect_cell);
        ClassDB::bind_method(D_METHOD("geological_probe","cell","depth"), &XYWorld::geological_probe);
        ClassDB::bind_method(D_METHOD("inspect_matter", "cell"), &XYWorld::inspect_matter);
        ClassDB::bind_method(D_METHOD("world_matter_statistics"), &XYWorld::world_matter_statistics);
        ClassDB::bind_method(D_METHOD("material_properties", "id"), &XYWorld::material_properties);
        ClassDB::bind_method(D_METHOD("map_pixels", "origin", "extent", "resolution", "mode"), &XYWorld::map_pixels);
        ClassDB::bind_method(D_METHOD("altitude_at", "cell"), &XYWorld::altitude_at);
        ClassDB::bind_method(D_METHOD("chunk_data", "coordinate"), &XYWorld::chunk_data);
        ClassDB::bind_method(D_METHOD("overview", "size"), &XYWorld::overview);
        ClassDB::bind_method(D_METHOD("lab_clock"), &XYWorld::lab_clock);
        ClassDB::bind_method(D_METHOD("lab_control", "action"), &XYWorld::lab_control);
        ClassDB::bind_method(D_METHOD("turbo","enabled","until"), &XYWorld::turbo);
        ClassDB::bind_method(D_METHOD("time_base","factor"), &XYWorld::time_base);
        ClassDB::bind_method(D_METHOD("lab_speed", "rate"), &XYWorld::lab_speed);
        ClassDB::bind_method(D_METHOD("lab_run_until", "tick", "rate"), &XYWorld::lab_run_until);
        ClassDB::bind_method(D_METHOD("lab_spawn", "material", "mass", "position", "height", "velocity", "restitution"),
                             &XYWorld::lab_spawn);
        ClassDB::bind_method(D_METHOD("lab_force", "id", "force"), &XYWorld::lab_force);
        ClassDB::bind_method(D_METHOD("lab_remove", "id"), &XYWorld::lab_remove);
        ClassDB::bind_method(D_METHOD("lab_body", "id"), &XYWorld::lab_body);
        ClassDB::bind_method(D_METHOD("lab_markers", "bounds"), &XYWorld::lab_markers);
        ClassDB::bind_method(D_METHOD("lab_events"), &XYWorld::lab_events);
        ClassDB::bind_method(D_METHOD("cell_command","action","parameters"),&XYWorld::cell_command);
        ClassDB::bind_method(D_METHOD("cell_report","id","medium","audit"),&XYWorld::cell_report);
        ClassDB::bind_method(D_METHOD("cell_markers","bounds"),&XYWorld::cell_markers);
        ClassDB::bind_method(D_METHOD("bio_species"),&XYWorld::bio_species);
        ClassDB::bind_method(D_METHOD("bio_rules"),&XYWorld::bio_rules);
        ClassDB::bind_method(D_METHOD("bio_create","litres","kelvin","ph"),&XYWorld::bio_create);
        ClassDB::bind_method(D_METHOD("bio_command","action","id","key","amount","aux","other","point"),&XYWorld::bio_command);
        ClassDB::bind_method(D_METHOD("bio_report","id","path","point","balance"),&XYWorld::bio_report);
        ClassDB::bind_method(D_METHOD("chemistry_elements"), &XYWorld::chemistry_elements);
        ClassDB::bind_method(D_METHOD("chemistry_species"), &XYWorld::chemistry_species);
        ClassDB::bind_method(D_METHOD("chemistry_reactions"), &XYWorld::chemistry_reactions);
        ClassDB::bind_method(D_METHOD("chemistry_ids"), &XYWorld::chemistry_ids);
        ClassDB::bind_method(D_METHOD("chemistry_create", "kelvin", "volume"), &XYWorld::chemistry_create);
        ClassDB::bind_method(D_METHOD("chemistry_add", "id", "species", "amount", "kg"), &XYWorld::chemistry_add);
        ClassDB::bind_method(D_METHOD("chemistry_move", "action", "from", "to", "species", "amount", "kg"), &XYWorld::chemistry_move);
        ClassDB::bind_method(D_METHOD("chemistry_heat", "id", "joules"), &XYWorld::chemistry_heat);
        ClassDB::bind_method(D_METHOD("chemistry_exchange", "id", "thermal_id", "joules_to_chemistry"), &XYWorld::chemistry_exchange);
        ClassDB::bind_method(D_METHOD("chemistry_spark", "id", "joules"), &XYWorld::chemistry_spark);
        ClassDB::bind_method(D_METHOD("chemistry_enable", "id", "reaction", "on"), &XYWorld::chemistry_enable);
        ClassDB::bind_method(D_METHOD("chemistry_locate", "id", "cell"), &XYWorld::chemistry_locate);
        ClassDB::bind_method(D_METHOD("chemistry_report", "id"), &XYWorld::chemistry_report);
        ClassDB::bind_method(D_METHOD("chemistry_balance"), &XYWorld::chemistry_balance);
        ClassDB::bind_method(D_METHOD("thermal_create", "material", "mass", "celsius", "phase"), &XYWorld::thermal_create);
        ClassDB::bind_method(D_METHOD("thermal_heat", "id", "value", "power"), &XYWorld::thermal_heat);
        ClassDB::bind_method(D_METHOD("thermal_boundary", "mode"), &XYWorld::thermal_boundary);
        ClassDB::bind_method(D_METHOD("thermal_contact", "first", "second", "area", "d1", "d2", "connected"), &XYWorld::thermal_contact);
        ClassDB::bind_method(D_METHOD("thermal_matter", "from", "to", "mass"), &XYWorld::thermal_matter);
        ClassDB::bind_method(D_METHOD("thermal_reset"), &XYWorld::thermal_reset);
        ClassDB::bind_method(D_METHOD("profile","enabled"), &XYWorld::profile);
        ClassDB::bind_method(D_METHOD("module_times"), &XYWorld::module_times);
        ClassDB::bind_method(D_METHOD("habitat_info","point","strict"), &XYWorld::habitat_info);
        ClassDB::bind_method(D_METHOD("habitat_totals","strict"), &XYWorld::habitat_totals);
        ClassDB::bind_method(D_METHOD("water_revision"), &XYWorld::water_revision);
        ClassDB::bind_method(D_METHOD("biome_info","point"), &XYWorld::biome_info);
        ClassDB::bind_method(D_METHOD("biome_revision"), &XYWorld::biome_revision);
        ClassDB::bind_method(D_METHOD("landscape_pixels","origin","extent","size","classified"), &XYWorld::landscape_pixels);
        ClassDB::bind_method(D_METHOD("soil_info","point"), &XYWorld::soil_info);
        ClassDB::bind_method(D_METHOD("soil_add","point","salt","mol"), &XYWorld::soil_add);
        ClassDB::bind_method(D_METHOD("climate_info","point"), &XYWorld::climate_info);
        ClassDB::bind_method(D_METHOD("water_info","point","totals"), &XYWorld::water_info);
        ClassDB::bind_method(D_METHOD("water_command","point","action","amount","id","species"), &XYWorld::water_command);
        ClassDB::bind_method(D_METHOD("air_info","point","totals"), &XYWorld::air_info);
        ClassDB::bind_method(D_METHOD("air_command","point","operation","gas","amount","other"), &XYWorld::air_command);
        ClassDB::bind_method(D_METHOD("environment_map","mode"), &XYWorld::environment_map);
        ClassDB::bind_method(D_METHOD("solar_info"), &XYWorld::solar_info);
        ClassDB::bind_method(D_METHOD("solar_cell", "point"), &XYWorld::solar_cell);
        ClassDB::bind_method(D_METHOD("solar_configure", "latitude", "epoch"), &XYWorld::solar_configure);
        ClassDB::bind_method(D_METHOD("solar_preview", "latitude","day","hour","slope","aspect"), &XYWorld::solar_preview);
        ClassDB::bind_method(D_METHOD("solar_series", "config","sample"), &XYWorld::solar_series);
        ClassDB::bind_method(D_METHOD("regional_tiles", "mode"), &XYWorld::regional_tiles);
        ClassDB::bind_method(D_METHOD("thermal_activate", "cell"), &XYWorld::thermal_activate);
        ClassDB::bind_method(D_METHOD("thermal_cell", "cell"), &XYWorld::thermal_cell);
        ClassDB::bind_method(D_METHOD("thermal_report", "first", "second"), &XYWorld::thermal_report);
        ClassDB::bind_method(D_METHOD("thermal_reservoirs"), &XYWorld::thermal_reservoirs);
        ClassDB::bind_method(D_METHOD("thermal_statistics"), &XYWorld::thermal_statistics);
        ClassDB::bind_method(D_METHOD("thermal_tiles", "capacity"), &XYWorld::thermal_tiles);
        ClassDB::bind_method(D_METHOD("storage_open", "directory"), &XYWorld::storage_open);
        ClassDB::bind_method(D_METHOD("storage_catalog"), &XYWorld::storage_catalog);
        ClassDB::bind_method(D_METHOD("storage_revisions", "world"), &XYWorld::storage_revisions);
        ClassDB::bind_method(D_METHOD("storage_settings", "enabled", "interval", "retention", "compression"), &XYWorld::storage_settings);
        ClassDB::bind_method(D_METHOD("storage_admin", "action", "world", "name", "description"), &XYWorld::storage_admin);
        ClassDB::bind_method(D_METHOD("storage_begin", "operation", "world", "revision", "name", "description", "thumbnail"),
            &XYWorld::storage_begin);
        ClassDB::bind_method(D_METHOD("storage_poll"), &XYWorld::storage_poll);
        ClassDB::bind_method(D_METHOD("storage_dirty"), &XYWorld::storage_dirty);
        ClassDB::bind_method(D_METHOD("storage_autosave"), &XYWorld::storage_autosave);
    }

private:
    mutable res::Sample recent_clock_;
    std::optional<res::Machine> machine_;
    std::optional<res::History> history_;
    std::vector<res::Sample> samples_;
    using Timer=std::chrono::steady_clock;
    Timer::time_point started_;
    double ram_sum_{},ram_max_{};
    unsigned readings_{};
    bool replacing_{};
    const res::Machine& hardware() {
        auto path=storage_ ? storage_->directory() : std::filesystem::current_path();
        if(!machine_) machine_=res::probe(path);
        else res::refresh(*machine_,path);
        return *machine_;
    }
    static xy::WorldConfig creation_config(const String& seed,Vector2i size,double depth,int base,const String& name) {
        if(size.x>xy::creation_max_side || size.y>xy::creation_max_side)
            throw std::invalid_argument("Dimensões acima do limite de criação.");
        xy::GridConfig grid;
        grid.width=size.x; grid.height=size.y;
        auto c=configuration(seed,grid,depth);
        c.name=text_utf8(name);
        c.initial_base=base;
        c.validate();
        return c;
    }
    res::Estimate forecast(const xy::WorldConfig& c) const {
        res::Options o;
        o.compression=storage_settings_.compression;
        o.autosaves=storage_settings_.autosave ? int(storage_settings_.automatic_revisions) : 0;
        if(world_) o.resident=res::ResourceEstimator::predict(world_->config(),*machine_).dynamic;
        return res::ResourceEstimator::predict(c,*machine_,o,samples_);
    }
    void start_measurement() {
        replacing_=world_!=nullptr;
        started_=Timer::now();
        ram_sum_=ram_max_=0;
        readings_=0;
        measure();
    }
    void measure() {
        if(!history_) return;
        const double mib=res::working_set();
        ram_sum_+=mib;
        ram_max_=std::max(mib,ram_max_);
        ++readings_;
    }
    void finish_measurement(const std::string& action,const store::Revision* revision) noexcept {
        if(!history_) return;
        try {
            measure();
            const double elapsed=std::chrono::duration<double>(Timer::now()-started_).count();
            const auto& c=world_->config();
            res::Sample m;
            m.replacing=replacing_ && (action=="load" || action=="generation");
            m.action=action; m.width=c.grid.width; m.height=c.grid.height;
            m.seed=c.seed; m.depth=c.strata.accounted_depth_m;
            if(!revision) m.generation=elapsed;
            else {
                m.raw=double(revision->raw_bytes); m.compressed=double(revision->bytes);
                if(action=="load") m.load=elapsed;
                else m.save=elapsed;
            }
            m.compression=storage_settings_.compression;
            m.mean_ram=ram_sum_/std::max(1u,readings_);
            m.max_ram=ram_max_; m.steady=res::working_set();
            const auto p=simulation_->presentation();
            m.active=p.counts[2]+p.counts[3];
            m.basins=std::accumulate(p.counts.begin(),p.counts.end(),0u);
            m.ticks=p.clock.ticks_per_second;
            m.speed=p.clock.effective_rate;
            m.base=p.clock.state.base*p.clock.state.rate;
            m.turbo=p.clock.state.turbo;
            if(revision && action!="load" && !m.ticks && recent_clock_.ticks>0) {
                m.ticks=recent_clock_.ticks; m.speed=recent_clock_.speed;
                m.base=recent_clock_.base; m.turbo=recent_clock_.turbo;
            }
            if(!revision || action=="load") recent_clock_={};
            if(history_->record(m)) samples_=history_->recent();
        } catch(...) { /* Optional history must never invalidate a successful save. */ }
    }
    static bool valid_reservoir_id(std::int64_t id) {
        return id > 0 && id <= static_cast<std::int64_t>(xy::ThermalNetwork::reservoir_limit);
    }

    void publish(std::unique_ptr<xy::World>& replacement) {
        auto simulation = std::make_unique<xy::RealtimeSimulation>(*replacement,replacement->config().clock);
        simulation_.reset();
        world_ = std::move(replacement);
        simulation_ = std::move(simulation);
        simulation_->command([this](xy::Simulation& s){s.clock().pause();s.clock().set_base(world_->config().initial_base);});
        stored_world_ = 0;
    }

    static xy::WorldConfig configuration(const String& seed, xy::GridConfig grid, double depth_m) {
        xy::WorldConfig config;
        config.grid = grid;
        if (!xy::valid_accounted_depth(depth_m)) {
            throw std::invalid_argument("Informe uma profundidade entre 0,01 e 5000 m.");
        }
        config.strata.accounted_depth_m = depth_m;
        const auto text = seed.strip_edges().utf8();
        if (text.is_empty()) {
            config.seed = xy::automatic_seed();
        } else {
            const auto value = xy::parse_seed({text.get_data(), static_cast<std::size_t>(text.length())});
            if (!value) { throw std::invalid_argument("Informe uma seed decimal entre 0 e 18446744073709551615."); }
            config.seed = *value;
        }
        return config;
    }

    String generate(const String& seed, xy::GridConfig grid, double depth_m = xy::StrataConfig{}.accounted_depth_m) {
        if (job_ || storage_job_) { return "Há uma operação em andamento."; }
        try {
            auto replacement = std::make_unique<xy::World>(configuration(seed, grid, depth_m));
            publish(replacement);
            return {};
        } catch (const std::bad_alloc&) {
            return "Memória insuficiente para gerar o terreno.";
        } catch (const std::exception& error) {
            return String::utf8(error.what());
        }
    }

    std::shared_ptr<xy::World> world_;
    std::unique_ptr<xy::RealtimeSimulation> simulation_;
    std::unique_ptr<GenerationJob> job_;
    std::jthread worker_;
    std::shared_ptr<store::WorldRepository> storage_;
    store::Settings storage_settings_;
    store::AutosaveTimer autosave_;
    std::pair<std::uint64_t, std::uint64_t> saved_token_{};
    std::int64_t stored_world_{};
    std::unique_ptr<StorageJob> storage_job_;
    std::jthread storage_worker_;
};

static void initialize_xy(ModuleInitializationLevel level) {
    if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(XYWorld);
    }
}

static void terminate_xy(ModuleInitializationLevel) {}

}

extern "C" GDExtensionBool GDE_EXPORT xy_library_init(GDExtensionInterfaceGetProcAddress get_proc,
                                                     GDExtensionClassLibraryPtr library,
                                                     GDExtensionInitialization* initialization) {
    godot::GDExtensionBinding::InitObject init(get_proc, library, initialization);
    init.register_initializer(godot::initialize_xy);
    init.register_terminator(godot::terminate_xy);
    init.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
