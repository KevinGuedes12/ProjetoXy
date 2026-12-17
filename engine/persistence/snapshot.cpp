#include "engine/persistence/snapshot.hpp"

#include <algorithm>
#include <chrono>

namespace xy::persistence {
namespace {
enum Block : std::uint16_t { identity_block = 1, geography, temporal, mechanical, thermal, ledgers, chemical, solar_block, air_block, water_block, climate_block, soil_block, biome_block, biochemical_block, cellular_block };
constexpr std::uint32_t legacy_engine_version = 700;
using Timer = std::chrono::steady_clock;

void require(bool valid, const char* message) { if (!valid) throw PersistenceError(message); }
void notify(const SnapshotProgress& progress, double fraction) { if (progress) progress(fraction); }

template<class IO, class Config> void config_fields(IO& io, Config& c) {
    io(c.seed, c.grid.width, c.grid.height, c.grid.chunk_side, c.grid.metres_per_cell);
    auto& t = c.terrain;
    io(t.frequency, t.octaves, t.lacunarity, t.gain, t.amplitude_metres,
       t.spatial_scale_metres, t.minimum_metres, t.maximum_metres);
    auto& h = c.hydrology;
    io(h.sea_level, h.minimum_lake_cells, h.minimum_lake_depth, h.minimum_lake_supply, h.river_runoff,
       c.strata.accounted_depth_m);
    auto budget = static_cast<std::uint64_t>(c.max_terrain_bytes);
    io(budget);
    if constexpr (IO::reading) {
        require(budget <= archive_limit, "Orçamento geográfico inválido.");
        c.max_terrain_bytes = static_cast<std::size_t>(budget);
    }
}

template<class IO> void versions(IO& io, std::uint32_t source = engine_version) {
    const std::array<std::uint32_t, 7> expected{source<1403 ? 3u : world_config_version, terrain_generator_version,
        source<1403 ? 1u : strata_generator_version, catalog_version, physics_version, ThermalState::version, 1};
    auto received = expected;
    for (auto& version : received) io(version);
    if (received != expected) throw IncompatibleSave("Gerador, catálogo ou regras físicas incompatíveis.");
}

template<class IO, class S> void clock_fields(IO& io, S& s) {
    io(s.clock_config.hz, s.clock_config.max_ticks_per_update, s.clock.ticks, s.clock.pending,
        s.clock.fraction, s.clock.mode, s.clock.rate, s.thermal_period, s.stop_at,
        s.constants.gravity_m_s2, s.constants.potential_reference_m);
}

template<class IO,class S> void extensions(IO& io,S& s) {
    io(s.clock.base,s.clock.turbo,s.pending.next_id);
    io.list(s.pending.signals,Agenda::limit,[](auto& f,auto& e){
        f(e.id,e.tick,e.subject,e.region,e.topic,e.priority);
    });
}

template<class IO, class V> void vector_fields(IO& io, V& v) { io(v.x, v.y, v.z); }

template<class IO, class S> void body_fields(IO& io, S& s) {
    io(s.next_body);
    io.list(s.bodies, Mechanics::body_limit, [](auto& f, auto& b) {
        f(b.id, b.state.material, b.state.mass_kg, b.volume_m3);
        vector_fields(f, b.state.position_m);
        vector_fields(f, b.state.velocity_m_s);
        vector_fields(f, b.acceleration);
        vector_fields(f, b.net_force);
        vector_fields(f, b.pending_force);
        f(b.state.restitution, b.lost_j, b.work_j, b.contact, b.friction.static_coefficient,
            b.friction.kinetic_coefficient, b.wall, b.active);
    });
}

template<class IO, class S> void ledger_fields(IO& io, S& s) {
    auto& a = s.archived_mechanics;
    io(a.kinetic_j, a.potential_j, a.introduced_j, a.removed_j, a.work_j, a.dissipated_j);
    io.list(s.events, 256, [](auto& f, auto& e) { f(e.tick, e.body, e.material, e.mass_kg, e.operation); });
}

template<class IO, class V> void budget_fields(IO& io, V& budget) {
    io(budget.initial, budget.incoming, budget.outgoing, budget.internal);
}
}

ThermalNetwork SnapshotCodec::copy_network(const ThermalNetwork& input) {
    ThermalNetwork copy;
    copy.reservoirs_ = input.reservoirs_;
    copy.contacts_ = input.contacts_;
    copy.mass_ = input.mass_;
    copy.energy_ = input.energy_;
    copy.boundary_ = input.boundary_;
    copy.last_transfer_ = input.last_transfer_;
    copy.transformed_kg_ = input.transformed_kg_;
    copy.elapsed_s_ = input.elapsed_s_;
    copy.powered_ = input.powered_;
    return copy;
}

SimulationSnapshot SnapshotCodec::capture(const Simulation& sim) {
    SimulationSnapshot s;
    s.clock_config = sim.clock_.config();
    s.clock = sim.clock_.state();
    s.pending=sim.pending_signals();
    s.thermal_period = sim.thermal_period_;
    s.constants = sim.constants_;
    s.next_body = sim.mechanics_.next_id_;
    s.bodies = sim.mechanics_.bodies_;
    s.events = sim.events_;
    s.air = sim.air_;
    s.air.clear_scratch();
    s.water=env::Hydrology(sim.water_.graph_,sim.water_.data_);
    s.biomes=sim.biomes_;
    s.climate=sim.climate_;
    s.climate.water_={}; s.climate.ms_=0;
    s.planet = sim.thermal_.planet_;
    s.thermal_steps = sim.thermal_.steps_;
    s.laboratory = copy_network(sim.thermal_.experiment_);
    for (const auto& [key, r] : sim.thermal_.regions_)
        s.regions.emplace(key, ThermalRegion{r.layout, r.cells, copy_network(r.network), r.radiated_tick, r.sunlight, r.normals, r.remainder_j, r.air_tick, r.air_j,r.short_air_j});
    s.archived_mechanics = sim.archived_;
    s.chemistry = sim.chemistry_;
    s.biochemistry = sim.biochemistry_;
    s.cells=sim.cells_;
    s.cells.workers_.reset();
    return s;
}

std::unique_ptr<Simulation> SnapshotCodec::restore(const World& world, SimulationSnapshot s, bool paused) {
    validate(world, s);
    auto sim = std::make_unique<Simulation>(PhysicalTerrain(world), s.clock_config, s.constants, &world, s.thermal_period, std::move(s.water));
    if (paused) s.clock.mode = RunState::paused;
    sim->clock_ = FixedClock(s.clock_config, s.clock);
    sim->agenda_.load(s.pending,s.clock.ticks,sim->water_.state().pools.size());
    sim->mechanics_.next_id_ = s.next_body;
    sim->mechanics_.bodies_ = std::move(s.bodies);
    sim->events_ = std::move(s.events);
    sim->air_ = std::move(s.air);
    sim->biomes_=std::move(s.biomes);
    sim->climate_=std::move(s.climate);
    sim->thermal_.tick_ = s.clock.ticks;
    sim->thermal_.planet_ = s.planet;
    sim->thermal_.steps_ = s.thermal_steps;
    sim->thermal_.experiment_ = std::move(s.laboratory);
    sim->thermal_.regions_ = std::move(s.regions);
    sim->archived_ = s.archived_mechanics;
    sim->chemistry_ = std::move(s.chemistry);
    sim->biochemistry_ = std::move(s.biochemistry);
    sim->cells_=std::move(s.cells);
    return sim;
}

template<class IO, class W> void SnapshotCodec::terrain(IO& io, W& w, const SnapshotProgress& progress) {
    const auto n = w.grid_.cell_count();
    const auto stride = EnvironmentMap::stride;
    const auto samples = ((w.config_.grid.width + stride - 1) / stride) * ((w.config_.grid.height + stride - 1) / stride);
    const auto total = static_cast<double>(14 * n + 4 + 16 * samples);
    std::size_t transferred = 0;
    const auto raster = [&](auto& vector) {
        if constexpr (IO::reading) vector.resize(n);
        io.bulk(std::span(vector));
        transferred += n * sizeof(typename std::remove_cvref_t<decltype(vector)>::value_type);
        notify(progress, .7 * transferred / total);
    };
    raster(w.terrain_);
    raster(w.slopes_);
    raster(w.geology_);
    raster(w.surface_);
    raster(w.cover_);
    io(w.drainage_.sea_level);
    raster(w.drainage_.spill);
    raster(w.drainage_.directions);
    raster(w.drainage_.strength);
    raster(w.drainage_.water);
    auto& env = w.environment_;
    if constexpr (IO::reading) {
        env.columns = static_cast<int>((w.config_.grid.width + stride - 1) / stride);
        env.rows = static_cast<int>((w.config_.grid.height + stride - 1) / stride);
        env.samples.resize(static_cast<std::size_t>(env.columns) * env.rows);
    }
    for (auto& e : env.samples) io(e.temperature_kelvin, e.moisture, e.light, e.water_distance_metres);
    if constexpr (IO::reading) {
        const auto& c = w.config_;
        require(w.drainage_.sea_level == c.hydrology.sea_level, "Nível do mar divergente.");
        const double max_cover = std::ceil(c.strata.active_depth() * 100);
        for (std::size_t i = 0; i < n; ++i) {
            require(w.terrain_[i] >= c.terrain.minimum_metres && w.terrain_[i] <= c.terrain.maximum_metres &&
                w.slopes_[i] <= 180 && w.geology_[i] < Material::water && w.surface_[i] < Material::water &&
                w.cover_[i] <= max_cover && cover_metres(w.cover_[i]) <= c.strata.active_depth() && w.drainage_.water[i] <= WaterKind::river &&
                w.drainage_.directions[i] <= FlowDir::outlet, "Dados geográficos fora da faixa.");
        }
        for (const auto& e : env.samples)
            require(e.temperature_kelvin >= 0 && e.moisture >= 0 && e.moisture <= 1 &&
                e.light >= 0 && e.light <= 1 && e.water_distance_metres >= -1, "Amostra ambiental inválida.");
    }
}

template<class IO, class N> void SnapshotCodec::network(IO& io, N& n, bool regional) {
    io(n.boundary_, n.transformed_kg_, n.elapsed_s_);
    budget_fields(io, n.mass_);
    budget_fields(io, n.energy_);
    auto& t = n.last_transfer_;
    io(t.from, t.to, t.mass_kg, t.carried_j);
    io.list(n.reservoirs_, regional ? 3072 : ThermalNetwork::reservoir_limit, [](auto& f, auto& r) {
        f(r.state.material, r.state.mass_kg, r.state.stored_j, r.initial_k, r.power_w, r.added_j, r.removed_j);
    });
    io.list(n.contacts_, regional ? 6000 : ThermalNetwork::contact_limit, [](auto& f, auto& c) {
        f(c.first, c.second, c.area_m2, c.first_distance_m, c.second_distance_m, c.transferred_j, c.last_w);
    });
    if constexpr (IO::reading) {
        require(n.boundary_ <= ThermalBoundary::isolated && (!regional || n.boundary_ != ThermalBoundary::open) &&
            n.transformed_kg_ >= 0 && n.elapsed_s_ >= 0 && t.from <= n.size() && t.to <= n.size() &&
            t.mass_kg >= 0 && n.mass_.initial >= 0 && n.mass_.incoming >= 0 && n.mass_.outgoing >= 0 &&
            n.mass_.internal >= 0 && n.energy_.internal >= 0, "Balanço térmico inválido.");
        for (const auto& r : n.reservoirs_) {
            const auto& s = r.state;
            const auto* m = find_material(s.material);
            require(m && m->properties.specific_heat_j_kg_k.value &&
                r.initial_k >= 0 && r.initial_k <= thermal_limit_k && std::abs(r.power_w) <= 1e12 &&
                r.added_j >= 0 && r.removed_j >= 0 && s.mass_kg <= thermal_mass_limit_kg, "Reservatório inválido.");
            require((s.mass_kg == 0 && s.stored_j == 0 && !regional) ||
                (s.mass_kg >= thermal_mass_min_kg && s.stored_j >= lower_stored_j(s) &&
                    s.stored_j <= upper_stored_j(s)), "Energia fora do domínio.");
            n.powered_ += r.power_w != 0;
        }
        std::pair<ReservoirId, ReservoirId> last{};
        for (const auto& c : n.contacts_) {
            const auto key = std::pair(c.first, c.second);
            const auto length = c.first_distance_m + c.second_distance_m;
            require(c.first > 0 && c.second > c.first && c.second <= n.size() && last < key &&
                c.area_m2 >= 1e-12 && c.first_distance_m >= 1e-9 && c.second_distance_m >= 1e-9 &&
                std::isfinite(length) && c.area_m2 / length <= 1e9, "Conexão térmica inválida.");
            last = key;
        }
    }
}

template<class IO, class S> void SnapshotCodec::regions(IO& io, S& s, const Grid& grid, bool legacy) {
    network(io, s.laboratory, false);
    io(s.thermal_steps);
    auto count = static_cast<std::uint32_t>(s.regions.size());
    io(count);
    require(count <= Thermodynamics::region_limit, "Regiões térmicas acima do limite.");
    const auto fields = [&](auto& region) {
        network(io, region.network, true);
        for (auto& cell : region.cells)
            for (unsigned i = 0; i < (legacy ? 2u : 3u); ++i) io(cell[i].id, cell[i].depth_m);
    };
    if constexpr (IO::reading) {
        for (std::uint32_t i = 0; i < count; ++i) {
            ChunkCoord c{};
            io(c.x, c.y);
            const auto chunk = grid.chunk(c);
            require(chunk && chunk->size() <= 1024, "Referência a chunk inválida.");
            ThermalRegion region{*chunk, std::vector<Layers>(chunk->size()), {}};
            fields(region);
            std::vector<bool> used(region.network.size());
            for (const auto& cell : region.cells) {
                for (const auto& layer : cell) {
                    if (!layer.id) {
                        require(layer.depth_m == 0, "Camada térmica inválida.");
                        continue;
                    }
                    require(layer.id <= used.size() && !used[layer.id - 1] && layer.depth_m > 0 &&
                        layer.depth_m <= Thermodynamics::effective_layer_m, "Referência térmica inválida.");
                    const auto* r = region.network.get(layer.id);
                    require((r->state.material == Material::water) == (&layer == &cell[2]) && r->power_w == 0,
                        "Fase regional inválida.");
                    used[layer.id - 1] = true;
                }
            }
            require(std::ranges::all_of(used, [](bool value) { return value; }) &&
                s.regions.emplace(std::pair(c.x, c.y), std::move(region)).second, "Região térmica duplicada ou incompleta.");
        }
    } else {
        for (const auto& [key, region] : s.regions) {
            io(key.first, key.second);
            fields(region);
        }
    }
}

template<class IO,class C> void SnapshotCodec::cellular_state(IO& io,C& state) {
    std::uint32_t version=2;
    io(version);
    if(version<1 || version>2) throw IncompatibleSave("Versão celular incompatível.");
    io(state.running_,state.adaptive_,state.steps_,state.elapsed_,state.threads_);
    constexpr auto limit=chemistry::cell::Lab::maximum;
    auto stock=[](auto& f,auto& items){
        f.list(items,256,[](auto& g,auto& x){g(x.id,x.mol);});
    };
    std::size_t assigned=0;
    io.list(state.media_,limit,[&](auto& f,auto& m) {
        f(m.position.x,m.position.y,m.source,m.basin,m.sample.kg,m.sample.j);
        for(auto& n:m.sample.salts) f(n);
        f(m.input_j,m.external_j,m.next,m.asleep,m.fluid.heat);
        stock(f,m.fluid.stock);stock(f,m.native);stock(f,m.added);
        if(version>=2) {f(m.connected,m.isolated);stock(f,m.received);stock(f,m.returned);}
        else if constexpr(IO::reading) m.isolated=m.source!=chemistry::cell::Source::synthetic;
        f.list(m.ids,std::uint32_t(limit-assigned),[](auto& g,auto& id){g(id);});
        assigned+=m.ids.size();
    });
    io.list(state.cells_,limit,[&](auto& f,auto& c) {
        f(c.id,c.medium,c.position.x,c.position.y,c.born,c.broken,c.initial_volume,c.lipid,
          c.separated,c.atp_used,c.incorporated,c.degraded,c.electric_work,c.dissipated,
          c.routes,c.conductance,c.state,c.cause,c.cytoplasm.heat);
        stock(f,c.cytoplasm.stock);
        auto& v=c.flux;
        f(v.water,v.urea,v.facilitated,v.ion,v.primary,v.secondary,v.heat,v.work,v.dissipation);
        if(version>=2) f.list(c.network,1,[](auto& g,auto& n) {
            g(n.mask,n.capacity,n.proton_in,n.gas_in,n.carbon_out,n.lactate_out,n.phosphate_in,n.heat,n.produced,n.used,
              n.recording,n.cursor);
            for(auto& r:n.flux) g(r.extent,r.rate,r.gibbs,r.limiting,r.stop);
            g.list(n.history,48,[](auto& h,auto& p) {h(p.time);for(auto& x:p.mm) h(x);});
        });
    });
    require(assigned==state.cells_.size(),"Vínculos celulares incompletos.");
}

template<class IO, class C> void SnapshotCodec::biochemical_state(IO& io,C& state,std::size_t basins) {
    using chemistry::bio::Lab;
    std::uint32_t version=2;
    io(version);
    if(version<1 || version>2) throw IncompatibleSave("Versão bioquímica incompatível.");
    if(version>=2) io(state.field_j_);
    auto stock=[](auto& f,auto& inv) {
        f.list(inv,256,[](auto& g,auto& a){g(a.id,a.mol,a.solid,a.adsorbed);});
    };
    io(state.running_,state.elapsed_,state.degraded_,state.bath_j_);
    stock(io,state.added_);
    io.list(state.vessels_,Lab::maximum,[&](auto& f,auto& v) {
        f(v.litres,v.initial_k,v.initial_ph,v.thermal_j,v.external_j);
        stock(f,v.stock);
        f.list(v.network,128,[](auto& g,auto& c){g(c.path,c.catalyst,c.extent,c.last_rate,c.enabled);});
    });
    io.list(state.links_,Lab::maximum,[](auto& f,auto& m){f(m.a,m.b,m.species,m.conductance,m.volts,m.transferred);});
    auto n=std::uint32_t(state.sites_.size());
    io(n);
    require(n<=basins,"Excesso de amostras.");
    if constexpr(IO::reading) {
        for(std::uint32_t i=0;i<n;++i) {
            std::uint32_t id{};
            io(id);
            require(id<basins && !state.sites_.contains(id),"Amostra inválida.");
            stock(io,state.sites_[id]);
        }
        state.rebuild();
    } else for(auto& [id,inv]:state.sites_) {io(id);stock(io,inv);}
}

template<class IO, class C> void SnapshotCodec::chemical_state(IO& io, C& state) {
    auto catalog = chemistry::catalog_version;
    auto rules = chemistry::rules_version;
    io(catalog, rules);
    if (catalog != chemistry::catalog_version || rules != chemistry::rules_version)
        throw IncompatibleSave("Catálogo ou regras químicas incompatíveis.");
    io.list(state.reservoirs_, chemistry::Network::reservoir_limit, [](auto& f, auto& r) {
        f(r.water_mol, r.thermal_j, r.empty_k, r.volume_m3, r.activation_j, r.enabled, r.sparked, r.region.x, r.region.y);
        for (auto& extent : r.extent_mol) f(extent);
        f.list(r.solutes, chemistry::species_slots - 2, [](auto& field, auto& amount) { field(amount.id, amount.mol); });
    });
    for (auto* ledger : {&state.incoming_, &state.outgoing_}) {
        io(ledger->thermal_j);
        for (auto& amount : ledger->mol) io(amount);
    }
    if constexpr (IO::reading) state.rebuild_active();
}

template<class IO, class S> void solar_fields(IO& io, S& s) {
    auto version = solar::version;
    io(version);
    if (version != solar::version) throw IncompatibleSave("Modelo solar incompatível.");
    auto& p = s.planet;
    io(p.day_s, p.year_days, p.tilt_deg, p.irradiance, p.latitude_deg, p.epoch_s, p.space_k);
    for (auto& [key, r] : s.regions) {
        auto& b = r.sunlight;
        io(r.radiated_tick, b.incident, b.reflected, b.absorbed, b.emitted);
        if constexpr (IO::reading) r.remainder_j.resize(r.cells.size());
        io.bulk(std::span(r.remainder_j));
    }
}

template<class IO, class S> void SnapshotCodec::air_fields(IO& io,S& s) {
    auto& air=s.air;
    std::uint32_t version=1;
    io(version);
    if (version!=1) throw IncompatibleSave("Versão atmosférica inválida.");
    io(air.nx_,air.ny_,air.side_,air.gravity_);
    auto& b=air.ledger_;
    for (auto* amount:{&b.initial,&b.external}) {
        for(auto& m:amount->kg) io(m);
        io(amount->energy);
    }
    io(b.contact_j,b.transported_kg,b.mixed_kg,b.updates);
    io.list(air.columns_,65536,[](auto& f,auto& a) {
        for(auto& m:a.kg) f(m);
        f(a.energy,a.area,a.altitude,a.equilibrium_pa,a.east,a.south);
    });
    for(auto& [key,r]:s.regions) io(r.air_tick,r.air_j);
}

template<class IO,class S> void SnapshotCodec::water_fields(IO& io,S& s) {
    auto& d=s.water.data_;
    std::uint32_t version=3;
    io(version);
    if(version<1 || version>3) throw IncompatibleSave("Versão hídrica inválida.");
    if(version>=3) {
        io(d.sampled_o2);
        for(auto& x:d.exchanged) io(x);
    }
    if(version>=2) {
        io(d.sampled.kg,d.sampled.j);
        for(auto& n:d.sampled.salts) io(n);
    }
    auto& b=d.ledger;
    io(b.initial,b.initial_j,b.input,b.input_j,b.solar_j,b.skin_j,b.air_j,b.evap,b.condensed,
        b.rain,b.infiltration,b.moved,b.updates,b.last_tick);
    io.list(d.pools,std::uint32_t(s.water.graph().basins.size()),[](auto& f,auto& p) {
        f(p.kg,p.j,p.soil,p.soil_j,p.east,p.south,p.evaporated);
    });
    io.list(d.clouds,65536,[](auto& f,auto& c){f(c.kg,c.j,c.rain);});
    auto count=std::uint32_t(d.tracers.size());
    io(count);
    require(count<=d.pools.size(),"Registros de solutos inválidos.");
    const auto record=[&](auto& t) {
        auto len=version>=3?t.mol.size():chemistry::species_slots;
        for(unsigned i=0;i<len;++i) io(t.mol[i]);
        for(unsigned i=0;i<len;++i) io(t.soil[i]);
    };
    if constexpr(IO::reading) {
        for(std::uint32_t n=0;n<count;++n) {
            env::Node id{};
            io(id);
            require(id<d.pools.size() && !d.tracers.contains(id),"Solutos duplicados.");
            record(d.tracers[id]);
        }
    } else for(auto& [id,t]:d.tracers) {io(id); record(t);}
}

template<class IO,class S> void SnapshotCodec::climate_fields(IO& io,S& s) {
    auto& d=s.climate.data_;
    std::uint32_t version=1;
    io(version);
    if(version!=1) throw IncompatibleSave("Versão climática incompatível.");
    io(d.last_tick,d.updates,d.elapsed,d.month_s,s.air.ledger_.climate_j);
    for(auto& [key,r]:s.regions) io(r.short_air_j);
    const auto rad=[&](auto& r){io(r.incoming,r.reflected,r.short_air,r.long_air,r.outgoing,r.ground,r.air);};
    rad(d.integral);
    io.list(d.cells,65536,[&](auto& f,auto& a){
        f(a.dry_k,a.skin_k,a.capacity,a.initial_k,a.initial_wet,a.material,a.cloud,a.rain,a.evap,a.supply,
          a.solar,a.net,a.air_net,a.covered,a.weighted_k);
        rad(a.pending);
    });
    io.list(d.months,13,[](auto& f,auto& m){
        f.list(m,65536,[](auto& x,auto& r) {
            x(r.seconds,r.temperature,r.humidity,r.min_k,r.max_k,r.rain,r.evap,r.frozen,r.supply);
        });
    });
}

template<class IO,class S> void SnapshotCodec::soil_fields(IO& io,S& s) {
    auto& d=s.water.data_.soil;
    std::uint32_t version=3;
    io(version);
    if(version<1 || version>3) throw IncompatibleSave("Versão do solo incompatível.");
    io(d.drained,d.evap,d.leached,d.dissolved,d.precipitated,d.steps);
    for(auto& n:d.input) io(n);
    io.list(d.stocks,std::uint32_t(s.water.graph().profiles.size()),[&](auto& f,auto& b) {
        for(unsigned j=0;j<5;++j) f(b.solid[j],b.solution[j],b.mobile[j],b.removed[j],b.suspended[j],b.deposit[j]);
        if(version>=2) for(unsigned j=5;j<7;++j) f(b.solid[j],b.solution[j],b.mobile[j]);
        if(version==3) {
            for(unsigned j=7;j<12;++j) f(b.solid[j],b.solution[j],b.mobile[j]);
            for(auto& n:b.fragments) f(n);
            f(b.adsorbed,b.weathered_kg,b.infiltrated,b.last_k,b.ph_min,b.ph_max,b.observed,b.cycles);
        }
    });
    if(version<3) {
        if constexpr(IO::reading) for(env::Node i=0;i<d.stocks.size();++i)
            for(unsigned j=version==1 ? 5 : 7;j<env::mineral_count;++j)
                d.stocks[i].solid[j]=s.water.graph().profiles[i].reserve(j);
        return;
    }
    std::uint32_t count=std::uint32_t(d.deep.size());
    io(d.percolated,d.springs,d.elapsed,count);
    require(count<=d.stocks.size() && d.percolated>=0 && d.springs>=0 && d.elapsed>=0,"Subsolo inválido.");
    auto layers=[&](auto& pair) {
        for(auto& a:pair) {
            io(a.kg,a.j);
            for(auto& n:a.solution) io(n);
        }
    };
    if constexpr(IO::reading) {
        for(std::uint32_t j=0;j<count;++j) {
            env::Node id{};
            io(id);
            require(id<d.stocks.size() && !d.deep.contains(id),"Aquífero duplicado ou desconhecido.");
            layers(d.deep[id]);
        }
    } else for(auto& [id,pair]:d.deep) {io(id);layers(pair);}
}
template<class IO,class S> void SnapshotCodec::biome_fields(IO& io,S& s) {
    auto& system=s.biomes;
    auto& d=*system.data_;
    std::uint32_t version=2;
    io(version);
    if(version!=1 && version!=2) throw IncompatibleSave("Versão de bioma incompatível.");
    io(system.side_,system.width_,system.height_,d.updates,d.revision,d.last_tick);
    io.list(d.patches,65536,[](auto& f,auto& b) {
        auto& h=b.held;
        f(h.celsius,h.annual_mm,h.humidity,h.water,h.swing,h.soil,h.fertility,h.elevation,
            b.current,b.candidate,b.votes,b.age);
    });
    if(version==2) io.list(d.levels,std::uint32_t(s.water.graph().basins.size()),[](auto& f,auto& l){
        f(l.lowest,l.highest,l.held,l.samples,l.confirmed);
    });
}
void SnapshotCodec::validate(const World& world, const SimulationSnapshot& s) {
    (void) FixedClock(s.clock_config, s.clock);
    require(Agenda{}.load(s.pending,s.clock.ticks,s.water.state().pools.size()),"Agenda de eventos inválida.");
    require(s.clock_config.max_ticks_per_update <= 1024 && s.thermal_period > 0 &&
        s.thermal_period <= 240000 && s.thermal_steps == s.clock.ticks / s.thermal_period &&
        s.constants.gravity_m_s2 >= 0 && std::isfinite(s.constants.gravity_m_s2) &&
        std::isfinite(s.constants.potential_reference_m) && s.next_body != 0 &&
        (s.stop_at == std::numeric_limits<std::uint64_t>::max() || s.stop_at > s.clock.ticks),
        "Configuração temporal ou física inválida.");
    require(s.air.valid(world,s.constants.gravity_m_s2), "Atmosfera inválida.");
    require(s.water.graph_ && s.water.data_.clouds.size()==s.air.size() &&
        s.water.ledger().last_tick<=s.clock.ticks && env::Hydrology::valid(s.water.graph(),s.water.data_),
        "Inventário hídrico inválido.");
    const auto gases=s.air.totals();
    auto dissolved=s.water.dissolved_gases();
    const auto& sampled=s.water.state().sampled;
    dissolved[env::co2]+=sampled.salts[env::aqueous_co2]*env::molar_masses()[env::co2];
    dissolved[env::nitrogen]+=sampled.salts[env::aqueous_n2]*env::molar_masses()[env::nitrogen];
    const auto& w=s.water.state();
    dissolved[env::co2]+=w.exchanged[1]*env::molar_masses()[env::co2];
    dissolved[env::oxygen]+=(w.sampled_o2+w.exchanged[2])*env::molar_masses()[env::oxygen];
    const auto& air=s.air.ledger();
    const auto& h=s.water.ledger();
    for(unsigned i=0;i<env::gas_count;++i) {
        const auto phase=i==env::vapor ? h.evap-h.condensed : -static_cast<long double>(dissolved[i]);
        require(std::abs(gases.kg[i]-air.initial.kg[i]-air.external.kg[i]-phase)<=
            1.e-8L*(1+air.initial.kg[i]+std::abs(air.external.kg[i])+std::abs(phase)), "Massa de gás divergente.");
    }
    const auto water=s.water.totals(s.air);
    require(std::abs(water.error)<=1.e-8L*(1+water.natural()+std::abs(s.air.ledger().external.kg[env::vapor])) &&
        std::abs(water.error_j)<=1.e-8L*(1+std::abs(water.energy)+std::abs(s.water.ledger().initial_j)+
        std::abs(s.air.ledger().initial.energy)), "Balanço de água ou energia inconsistente.");
    require(env::Hydrology::valid_soil(s.water.graph(),s.water.data_),"Balanço de solo inválido.");
    require((s.biomes.state().levels.empty() || s.biomes.state().levels.size()==s.water.graph().basins.size())
        && s.biomes.valid(s.air,s.clock.ticks),"Biomas inválidos.");
    require(s.climate.valid(s.air,s.clock.ticks),"Estado climático inválido.");
    require(s.planet.valid(), "Configuração solar inválida.");
    for (const auto& [key, r] : s.regions) {
        const auto& b = r.sunlight;
        const auto& balance = r.network.energy_balance();
        require(r.remainder_j.size() == r.cells.size(), "Precisão regional inválida.");
        for (std::size_t i = 0; i < r.cells.size(); ++i) {
            const auto* top = r.network.get(exposed(r.cells[i]));
            require(top && std::abs(r.remainder_j[i]) <= 1e-8 + 1e-12 * upper_stored_j(top->state),
                "Correção térmica inválida.");
        }
        require(r.air_tick <= s.clock.ticks && r.radiated_tick <= s.clock.ticks && r.radiated_tick >= s.clock.ticks - s.clock.ticks % s.clock_config.hz &&
            b.incident >= 0 && b.reflected >= 0 && b.absorbed >= 0 &&
            std::abs(b.incident - b.reflected - b.absorbed - r.short_air_j) <= 1e-10L * (1 + b.incident) &&
            std::abs(b.net() + r.air_j - (balance.incoming - balance.outgoing)) <=
                1e-10L * (1 + b.incident + std::abs(b.emitted) + std::abs(r.air_j)), "Balanço radiativo inválido.");
    }
    require(s.cells.valid(world.grid(),s.water),"Inventário ou vínculo celular inválido.");
    require(s.biochemistry.valid(s.water.graph().basins.size()),"Experimento bioquímico inválido.");
    require(s.chemistry.valid(), "Inventário ou estado químico inválido.");
    for (chemistry::Id id = 1; id <= s.chemistry.size(); ++id) {
        const auto region = s.chemistry.get(id)->region;
        require(region == ChunkCoord{-1, -1} || world.grid().chunk(region).has_value(), "Região química inválida.");
    }
    BodyId previous = 0;
    for (const auto& b : s.bodies) {
        const auto& state = b.state;
        const auto* m = find_material(state.material);
        require(m && m->state == PhysicalState::solid && b.id > previous && b.id < s.next_body &&
            state.mass_kg > 0 && b.volume_m3 > 0 && state.restitution >= 0 && state.restitution <= 1 &&
            b.lost_j >= 0 && b.contact <= Contact::impact && b.friction.static_coefficient >= 0 &&
            b.friction.kinetic_coefficient >= 0 && world.grid().cell_at({state.position_m.x, state.position_m.y}),
            "Corpo físico inválido.");
        previous = b.id;
    }
    for (const auto& e : s.events)
        require(e.tick <= s.clock.ticks && e.body > 0 && e.body < s.next_body &&
            e.operation <= MatterOperation::removed && e.mass_kg > 0 && e.material < Material::water, "Evento inválido.");
}

ArchiveInfo SnapshotCodec::write(const std::filesystem::path& path, SnapshotIdentity id, const World& world,
                               const SimulationSnapshot& state, int level, const SnapshotProgress& progress) {
    const auto start = Timer::now();
    validate(world, state);
    ArchiveWriter output(path, level);
    Fields<false> io(output);
    output.begin(identity_block);
    const double seconds = state.clock.ticks / static_cast<double>(state.clock_config.hz);
    io(id.world, id.revision, engine_version, seconds, world.visual_seed_);
    versions(io);
    config_fields(io, world.config_);
    const auto& c=world.config_;
    io(c.strata.version,c.generator_version,c.clock.hz,c.clock.max_ticks_per_update,c.initial_base);
    io.list(c.name,320,[](auto& f,auto& ch){ f(ch); });
    io.list(world.edits_,World::max_subsurface_edits,[](auto& f,auto& e){ f(e.cell,e.layer,e.permeability_m2); });
    output.end();
    output.begin(geography); terrain(io, world, progress); output.end();
    notify(progress, .72);
    output.begin(temporal); clock_fields(io, state); extensions(io,state); output.end();
    output.begin(mechanical); body_fields(io, state); output.end();
    output.begin(thermal); regions(io, state, world.grid(), false); output.end();
    output.begin(ledgers); ledger_fields(io, state); output.end();
    output.begin(chemical); chemical_state(io, state.chemistry); output.end();
    output.begin(solar_block); solar_fields(io, state); output.end();
    output.begin(air_block); air_fields(io,state); output.end();
    output.begin(water_block); water_fields(io,state); output.end();
    output.begin(climate_block); climate_fields(io,state); output.end();
    output.begin(soil_block); soil_fields(io,state); output.end();
    output.begin(biome_block); biome_fields(io,state); output.end();
    output.begin(biochemical_block); biochemical_state(io,state.biochemistry,state.water.graph().basins.size()); output.end();
    output.begin(cellular_block); cellular_state(io,state.cells);output.end();
    notify(progress, .92);
    auto info = output.finish();
    const auto duration = std::chrono::duration<double, std::milli>(Timer::now() - start).count();
    info.fields_ms = duration - info.codec_ms - info.io_ms;
    return info;
}

std::uint32_t SnapshotCodec::saved_engine(const std::filesystem::path& path) {
    ArchiveReader input(path);
    input.begin(identity_block);
    Fields<true> io(input);
    SnapshotIdentity id;
    std::uint32_t engine{};
    io(id.world, id.revision, engine);
    return engine;
}

LoadedSnapshot SnapshotCodec::read(const std::filesystem::path& path, const SnapshotProgress& progress) {
    const auto start = Timer::now();
    LoadedSnapshot result;
    ArchiveReader input(path);
    Fields<true> io(input);
    input.begin(identity_block);
    std::uint32_t source_engine{};
    double seconds{};
    Seed visual{};
    io(result.identity.world, result.identity.revision, source_engine, seconds, visual);
    if (source_engine != legacy_engine_version && source_engine != 800 && source_engine != 900 && source_engine != 1000 && source_engine != 1100 && source_engine != 1200 && source_engine != 1300 && source_engine != 1400 && source_engine != 1401 && source_engine != 1402 && source_engine != 1403 && source_engine != 1404 && source_engine != 1501 && source_engine != 1502 && source_engine != engine_version)
        throw IncompatibleSave("Versão do estado do motor incompatível.");
    versions(io,source_engine);
    WorldConfig config;
    config_fields(io, config);
    std::vector<SubsurfaceEdit> edits;
    if(source_engine>=1403) {
        io(config.strata.version,config.generator_version,config.clock.hz,config.clock.max_ticks_per_update,config.initial_base);
        io.list(config.name,320,[](auto& f,auto& ch){ f(ch); });
        io.list(edits,World::max_subsurface_edits,[](auto& f,auto& e){ f(e.cell,e.layer,e.permeability_m2); });
    } else config.strata.version=1;
    input.end();
    auto world = std::unique_ptr<World>(new World(config, World::RestoreTag{}));
    require(visual == world->visual_seed_, "Seed visual divergente.");
    world->generator_ = make_terrain_generator(world->grid_, config.terrain, config.seed);
    input.begin(geography); terrain(io, *world, progress); input.end();
    for(const auto& e:edits) {
        if(!world->edits_.empty()) {
            auto prev=world->edits_.back();
            require(std::pair(prev.cell,prev.layer)<std::pair(e.cell,e.layer),"Estratos duplicados ou fora de ordem.");
        }
        require(world->set_permeability({e.cell%config.grid.width,e.cell/config.grid.width},
            e.layer,e.permeability_m2),"Alteração subterrânea inválida.");
    }
    notify(progress, .72);
    auto& s = result.simulation;
    input.begin(temporal); clock_fields(io, s);
    if(source_engine>=1402) extensions(io,s);
    input.end();
    require(s.clock_config.hz > 0 && seconds == s.clock.ticks / static_cast<double>(s.clock_config.hz), "Tempo divergente.");
    input.begin(mechanical); body_fields(io, s); input.end();
    input.begin(thermal); regions(io, s, world->grid(), source_engine < 900); input.end();
    input.begin(ledgers); ledger_fields(io, s); input.end();
    if (source_engine >= 800) {
        input.begin(chemical); chemical_state(io, s.chemistry); input.end();
    }
    if (source_engine >= 900) {
        input.begin(solar_block); solar_fields(io, s); input.end();
    }
    for (auto& [key, r] : s.regions) {
        if (source_engine < 1000) r.air_tick=s.clock.ticks;
        if (source_engine < 900) r.radiated_tick = s.clock.ticks;
        Thermodynamics::prepare_surfaces(*world, r, source_engine < 900,source_engine>=1100);
    }
    if (source_engine >= 1000) {
        input.begin(air_block); air_fields(io,s); input.end();
    } else s.air=env::Atmosphere(world.get(),s.constants.gravity_m_s2);
    require(s.air.valid(*world,s.constants.gravity_m_s2),"Atmosfera inválida.");
    s.water=env::Hydrology(world.get(),s.air,s.constants.gravity_m_s2);
    if(source_engine>=1100) {
        input.begin(water_block); water_fields(io,s); input.end();
    } else {
        s.water.data_.ledger.last_tick=s.clock.ticks;
        s.water.migrate(*world,s.regions);
    }
    if(source_engine>=1200) {
        input.begin(climate_block); climate_fields(io,s); input.end();
    } else {
        s.climate=env::Climate(world.get(),s.air);
        s.climate.data_.last_tick=s.clock.ticks;
    }
    if(source_engine>=1300) {
        input.begin(soil_block); soil_fields(io,s); input.end();
    }
    if(source_engine>=1400) {
        input.begin(biome_block); biome_fields(io,s); input.end();
    } else {
        require(env::Hydrology::valid_soil(s.water.graph(),s.water.data_) && s.climate.valid(s.air,s.clock.ticks)
            && s.water.data_.pools.size()==s.water.graph().basins.size(),"Inventários regionais incompatíveis.");
        s.biomes=env::Biomes(s.air,s.water,s.climate,s.planet);
        s.biomes.data_->last_tick=s.clock.ticks;
    }
    if(source_engine>=1501) {
        input.begin(biochemical_block); biochemical_state(io,s.biochemistry,s.water.graph().basins.size()); input.end();
    }
    if(source_engine>=1502) {
        input.begin(cellular_block); cellular_state(io,s.cells); input.end();
    }
    result.archive = input.finish();
    s.water.rebuild_activity();
    validate(*world, s);
    const auto materialization = std::chrono::duration<double, std::milli>(Timer::now() - start).count();
    result.archive.fields_ms = materialization - result.archive.codec_ms - result.archive.io_ms;
    notify(progress, .84);
    world->summarize({});
    world->matter_statistics_ = summarize_matter(world->grid_, world->cover_, world->surface_, world->geology_,
        world->terrain_, world->drainage_, config.strata.accounted_depth_m, world->cell_area_m2_, {}, world->regions_,world->slopes_);
    world->measure_storage();
    world->metrics_.generation_ms = std::chrono::duration<double, std::milli>(Timer::now() - start).count();
    result.world = std::move(world);
    notify(progress, 1);
    return result;
}
}
