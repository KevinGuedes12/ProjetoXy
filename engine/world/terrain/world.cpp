#include "engine/world/terrain/world.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace xy {
namespace {

using Clock = std::chrono::steady_clock;
double milliseconds(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

constexpr std::size_t bytes_per_cell = sizeof(float) + sizeof(std::uint8_t) + 2 * sizeof(Material) +
    sizeof(std::uint16_t) + sizeof(FlowDir) + sizeof(std::uint8_t) + sizeof(WaterKind) + sizeof(CoverCentimetres);

}

void WorldConfig::validate() const {
    Grid checked(grid);
    if (name.size()>320 || generator_version!=terrain_generator_version ||
        (strata.version!=1 && strata.version!=strata_generator_version) ||
        (strata.version==1 && strata.accounted_depth_m>655.35) ||
        !initial_base || initial_base>3600) throw std::invalid_argument("Configuracao de mundo invalida.");
    (void)FixedClock(clock);
    const auto& g = grid;
    if (g.width > world_max_side || g.height > world_max_side) {
        throw std::invalid_argument("Dimensão acima do limite do gerador.");
    }
    if (!valid_accounted_depth(strata.accounted_depth_m)) {
        throw std::invalid_argument("A profundidade contabilizada aceita valores de 0,01 a 5000 metros.");
    }
    (void)horizontal_area_m2(g.metres_per_cell);
    if(std::max(checked.extent().x,checked.extent().y)>1.e8)
        throw std::invalid_argument("Extensão física fora da faixa do gerador.");
    if (checked.cell_count() > max_terrain_bytes / bytes_per_cell) {
        throw std::length_error("As camadas excedem o orcamento de memoria da configuracao.");
    }
    if (!std::isfinite(hydrology.sea_level) ||
        terrain.minimum_metres - hydrology.sea_level < -8192.f ||
        terrain.maximum_metres - hydrology.sea_level >= 8192.f) {
        throw std::invalid_argument("Limites topograficos fora da faixa da drenagem.");
    }
}

World::World(WorldConfig config, RestoreTag) : config_(config), grid_(config.grid) {
    config.validate();
    cell_area_m2_ = horizontal_area_m2(config.grid.metres_per_cell);
    regions_.build(config.grid,config.strata,config.seed);
    visual_seed_ = derive_seed(config_.seed, 0x56495355414c5859ULL, 1);
}

World::World(WorldConfig config, const GenerationProgress& progress) : World(config, RestoreTag{}) {
    const auto start = Clock::now();
    const auto& g = config_.grid;
    auto stage = [&](GenerationStage id, auto operation) {
        StageProgress report;
        if (progress) {
            report = [&, id](float fraction) { progress(id, fraction); };
            report(0.f);
        }
        const auto begin = Clock::now();
        operation(report);
        metrics_.stage_ms[static_cast<std::size_t>(id)] = milliseconds(begin);
        if (report) { report(1.f); }
    };

    stage(GenerationStage::macro, [&](const StageProgress&) {
        generator_ = make_terrain_generator(grid_, config_.terrain, config_.seed);
    });
    const auto env_cells = ((g.width + 31) / 32) * ((g.height + 31) / 32);
    if (grid_.cell_count() * bytes_per_cell + generator_->estimated_bytes() +
            env_cells * sizeof(EnvironmentSample) > config_.max_terrain_bytes) {
        throw std::length_error("As camadas e as grades auxiliares excedem o orcamento de memoria.");
    }
    stage(GenerationStage::elevation, [&](const StageProgress& report) {
        terrain_.resize(grid_.cell_count());
        std::span<float> values(terrain_);
        const auto dimensions = grid_.chunk_dimensions();
        for (std::int64_t y = 0; y < dimensions.y; ++y) {
            if (report) { report(static_cast<float>(y) / static_cast<float>(dimensions.y)); }
            for (std::int64_t x = 0; x < dimensions.x; ++x) {
                const auto layout = *grid_.chunk({x, y});
                generator_->generate(layout, values.subspan(layout.offset, layout.size()));
            }
        }
    });
    stage(GenerationStage::slope, [&](const StageProgress& report) {
        slopes_.resize(grid_.cell_count());
        for (std::int64_t y = 0; y < g.height; ++y) {
            if (report && y % 16 == 0) { report(static_cast<float>(y) / static_cast<float>(g.height)); }
            for (std::int64_t x = 0; x < g.width; ++x) {
                const auto degrees = terrain_gradient(grid_, terrain_, {x, y}).degrees();
                slopes_[row_index({x, y})] = static_cast<std::uint8_t>(degrees * 2.f + .5f);
            }
        }
    });
    const auto runoff = runoff_field(grid_, config_.seed);
    stage(GenerationStage::hydrology, [&](const StageProgress& report) {
        drainage_ = generate_drainage(grid_, terrain_, runoff, config_.hydrology, report);
    });
    stage(GenerationStage::geology, [&](const StageProgress& report) {
        geology_ = generate_geology(grid_, config_.seed, report);
    });
    WaterDistance distance;
    stage(GenerationStage::surface, [&](const StageProgress& report) {
        distance = distance_to_water(grid_, drainage_.water);
        surface_ = generate_surface(grid_, config_.seed, terrain_, slopes_, geology_, drainage_, distance, report);
    });
    stage(GenerationStage::environment, [&](const StageProgress&) {
        environment_ = generate_environment(grid_, config_.seed, terrain_, distance, runoff);
    });
    stage(GenerationStage::statistics, [&](const StageProgress& report) { summarize(report); });
    stage(GenerationStage::strata, [&](const StageProgress& report) {
        cover_ = generate_cover({grid_, *generator_, terrain_, slopes_, surface_, geology_, drainage_, distance},
                               config_.strata.active_depth(), config_.seed, report);
    });
    stage(GenerationStage::matter_statistics, [&](const StageProgress& report) {
        matter_statistics_ = summarize_matter(grid_, cover_, surface_, geology_, terrain_, drainage_,
                                             config_.strata.accounted_depth_m, cell_area_m2_, report, regions_, slopes_);
    });
    measure_storage();
    metrics_.generation_ms = milliseconds(start);
}

void World::measure_storage() {
    metrics_.elevation_bytes = terrain_.capacity() * sizeof(float);
    metrics_.slope_bytes = slopes_.capacity();
    metrics_.hydrology_bytes = drainage_.bytes();
    metrics_.geology_bytes = geology_.capacity() * sizeof(Material);
    metrics_.surface_bytes = surface_.capacity() * sizeof(Material);
    metrics_.macro_bytes = generator_->estimated_bytes();
    metrics_.environment_bytes = environment_.samples.capacity() * sizeof(EnvironmentSample);
    metrics_.strata_bytes = cover_.capacity() * sizeof(CoverCentimetres) +
        regions_.nodes.capacity()*sizeof(RegionalGeology::Node) + edits_.capacity()*sizeof(SubsurfaceEdit);
    metrics_.estimated_terrain_bytes = metrics_.elevation_bytes + metrics_.slope_bytes + metrics_.hydrology_bytes +
        metrics_.geology_bytes + metrics_.surface_bytes + metrics_.macro_bytes + metrics_.environment_bytes +
        metrics_.strata_bytes;
    // Original bins, linked queue reused as runoff, and topological traversal reused as lake frontier.
    metrics_.estimated_hydrology_scratch_bytes = grid_.cell_count() * 10 + 65536u * 8u;
}

std::size_t World::row_index(CellCoord cell) const noexcept {
    return static_cast<std::size_t>(cell.y * config_.grid.width + cell.x);
}

void World::summarize(const StageProgress& progress) {
    const auto& g = config_.grid;
    statistics_.minimum_elevation = std::numeric_limits<float>::infinity();
    statistics_.maximum_elevation = -std::numeric_limits<float>::infinity();
    double sum = 0.0;
    for (std::int64_t y = 0; y < g.height; ++y) {
        if (progress && y % 32 == 0) { progress(.35f * static_cast<float>(y) / static_cast<float>(g.height)); }
        for (std::int64_t x = 0; x < g.width; ++x) {
            const auto index = row_index({x, y});
            const auto altitude = terrain_[grid_.storage_index_unchecked({x, y})];
            sum += altitude;
            statistics_.minimum_elevation = std::min(statistics_.minimum_elevation, altitude);
            statistics_.maximum_elevation = std::max(statistics_.maximum_elevation, altitude);
            statistics_.maximum_water_depth = std::max(statistics_.maximum_water_depth, drainage_.depth(index, altitude));
            ++statistics_.water_cells[static_cast<std::size_t>(drainage_.water[index])];
            ++statistics_.material_cells[static_cast<std::size_t>(surface_[index])];
            const auto half_degrees = slopes_[index];
            const auto bin = static_cast<std::size_t>((half_degrees >= 6) + (half_degrees >= 24) + (half_degrees >= 56));
            ++statistics_.slope_cells[bin];
        }
    }
    statistics_.mean_elevation = sum / static_cast<double>(grid_.cell_count());
    statistics_.connected_regions = connected_regions(grid_, drainage_.water, [&](float fraction) {
        if (progress) { progress(.35f + .65f * fraction); }
    });
}

std::optional<float> World::altitude_at(CellCoord cell) const noexcept {
    const auto index = grid_.storage_index(cell);
    return index ? std::optional<float>{terrain_[*index]} : std::nullopt;
}

std::optional<SurfaceSample> World::surface_at(CellCoord cell) const noexcept {
    const auto height = altitude_at(cell);
    if (!height) { return std::nullopt; }
    const auto index = row_index(cell);
    return SurfaceSample{*height, slopes_[index] * .5f, drainage_.depth(index, *height), geology_[index],
        surface_[index], drainage_.water[index], drainage_.strength[index]};
}

TerrainGradient World::gradient_at(CellCoord cell) const noexcept {
    return grid_.contains(cell) ? terrain_gradient(grid_, terrain_, cell) : TerrainGradient{0., 0.};
}

Landform World::landform_at(CellCoord cell, const SurfaceSample& sample, float spill) const noexcept {
    if (sample.water != WaterKind::ocean && spill - sample.elevation > 1.5f) { return Landform::depression; }
    constexpr std::array<CellCoord, 4> offsets{{{-2, 0}, {2, 0}, {0, -2}, {0, 2}}};
    auto sum = 0.f;
    auto count = 0;
    for (const auto offset : offsets) {
        if (const auto neighbor = altitude_at({cell.x + offset.x, cell.y + offset.y})) {
            sum += *neighbor;
            ++count;
        }
    }
    const auto curvature = count > 1 ? sample.elevation - sum / count : 0.f;
    if (curvature > .42f && sample.slope_degrees >= 6.f) { return Landform::ridge; }
    if (curvature < -.38f && sample.slope_degrees >= 5.f) { return Landform::valley; }
    if (sample.slope_degrees < 3.f) { return Landform::plain; }
    if (sample.slope_degrees < 12.f) { return Landform::gentle; }
    return sample.slope_degrees < 28.f ? Landform::slope : Landform::steep;
}

std::optional<CellInspection> World::inspect(CellCoord cell) const noexcept {
    const auto sample = surface_at(cell);
    if (!sample) { return std::nullopt; }
    const auto index = row_index(cell);
    const auto spill = drainage_.spill_height(index);
    return CellInspection{*sample, drainage_.surface(index, sample->elevation), spill,
        drainage_.directions[index], landform_at(cell, *sample, spill), macro_at(cell), environment_.sample(cell)};
}

std::optional<GeologicalColumn> World::column_at(CellCoord cell) const {
    const auto height = altitude_at(cell);
    if (!height) { return std::nullopt; }
    const auto index = row_index(cell);
    auto result = make_column(*height, config_.strata.accounted_depth_m, cover_metres(cover_[index]),
                       surface_[index], geology_[index]);
    stratify(result, regions_, cell, slopes_[index]*.5);
    return result;
}

bool World::set_permeability(CellCoord p, unsigned layer, double m2) {
    if (!std::isfinite(m2) || m2<0. || m2>1. || layer<2) return false;
    auto column=column_at(p);
    if (!column || layer>=column->layers.size()) return false;
    SubsurfaceEdit e{static_cast<std::uint32_t>(row_index(p)),static_cast<std::uint8_t>(layer),m2};
    auto i=std::lower_bound(edits_.begin(),edits_.end(),e,[](auto a,auto b) {
        return std::pair(a.cell,a.layer)<std::pair(b.cell,b.layer);
    });
    if(i!=edits_.end() && i->cell==e.cell && i->layer==layer) i->permeability_m2=m2;
    else if(edits_.size()<max_subsurface_edits) { edits_.insert(i,e); measure_storage(); }
    else return false;
    return true;
}

std::optional<StratumReading> World::stratum_at(CellCoord p, double depth) const {
    if (!(depth>=0. && depth<=config_.strata.accounted_depth_m)) return {};
    auto col=column_at(p);
    if (!col) return {};
    double load=0.;
    for (unsigned i=0;i<col->layers.size();++i) {
        const auto& l=col->layers[i];
        const auto& m=find_material(l.material)->properties;
        const double rho=*m.dry_bulk_density_kg_m3.value;
        const double top=col->surface_m-l.top_m;
        if (depth<col->surface_m-l.bottom_m || i+1==col->layers.size()) {
            double k=m.intrinsic_permeability_m2.value.value_or(0.);
            const auto cell=row_index(p);
            auto it=std::lower_bound(edits_.begin(),edits_.end(),cell,[](auto e,auto id){return e.cell<id;});
            for (;it!=edits_.end() && it->cell==cell;++it) if(it->layer==i) k=it->permeability_m2;
            const double gradient=.025+.006*regions_.sample(p).folding;
            return StratumReading{k,m.specific_heat_j_kg_k.value.value_or(0.),
                m.thermal_conductivity_w_m_k.value.value_or(0.),
                environment_at(p).temperature_kelvin+depth*gradient,
                9.80665*(load+rho*std::max(0.,depth-top)),
                l.thickness_m*cell_area_m2_*m.porosity.value.value_or(0.)};
        }
        load+=rho*l.thickness_m;
    }
    return {};
}

std::optional<ColumnMatter> World::matter_at(CellCoord cell) const {
    const auto column = column_at(cell);
    if (!column) { return std::nullopt; }
    const auto depth = drainage_.depth(row_index(cell), static_cast<float>(column->surface_m));
    return inventory_at(*column, cell_area_m2_, depth);
}

std::optional<ChunkView> World::chunk(ChunkCoord coord) const noexcept {
    const auto layout = grid_.chunk(coord);
    if (!layout) { return std::nullopt; }
    return ChunkView{*layout, std::span<const float>(terrain_).subspan(layout->offset, layout->size())};
}

}
