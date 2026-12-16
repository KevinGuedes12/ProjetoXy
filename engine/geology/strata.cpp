#include "engine/geology/strata.hpp"
#include "engine/world/generation/fields.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace xy {
namespace {

constexpr std::size_t material_count = static_cast<std::size_t>(Material::count);
constexpr std::size_t water_id = static_cast<std::size_t>(Material::water);
constexpr std::uint64_t strata_stream = 0x5354524154415859ULL;
constexpr auto typical_cover = [] {
    std::array<float, material_count> values{};
    values[static_cast<std::size_t>(Material::clay)] = 1.65f;
    values[static_cast<std::size_t>(Material::gravel)] = .65f;
    values[static_cast<std::size_t>(Material::sand)] = 1.15f;
    values[static_cast<std::size_t>(Material::sediment)] = 2.45f;
    values[static_cast<std::size_t>(Material::mineral_soil)] = 1.25f;
    return values;
}();

bool solid_material(Material id) noexcept {
    const auto* material = find_material(id);
    return material && material->state == PhysicalState::solid;
}

auto solid_ids() noexcept {
    std::array<bool, material_count> ids{};
    for (const auto& material : material_catalog()) {
        ids[static_cast<std::size_t>(material.id)] = material.state == PhysicalState::solid;
    }
    return ids;
}

void add(SolidInventory& first, const SolidInventory& second) noexcept {
    first.bulk_m3 += second.bulk_m3;
    first.particle_m3 += second.particle_m3;
    first.pore_m3 += second.pore_m3;
    first.dry_mass_kg += second.dry_mass_kg;
}

CoverCentimetres quantize(double metres, double depth_m, double limit_cm) noexcept {
    const auto cm = static_cast<CoverCentimetres>(std::min(std::round(metres * 100.), limit_cm));
    return cover_metres(cm) > depth_m ? static_cast<CoverCentimetres>(cm - 1) : cm;
}

}

void RegionalGeology::build(const GridConfig& g, StrataConfig cfg, Seed seed) {
    nodes.clear();
    if(cfg.version==1) return;
    pitch=2+int((g.width-1)/stride);
    const int rows=2+int((g.height-1)/stride);
    generation::Noise fold(seed,0x464f4c445859ULL,1./4100.,3);
    generation::Noise rock(seed,0x444545505859ULL,1./6700.,2);
    nodes.reserve(pitch*rows);
    for(int y=0;y<rows;++y) for(int x=0;x<pitch;++x) {
        double u=(x*stride+.5)*g.metres_per_cell,v=(y*stride+.5)*g.metres_per_cell;
        nodes.push_back({fold(u,v),rock(u,v)});
    }
}

RegionalGeology::Node RegionalGeology::sample(CellCoord p) const {
    if(nodes.empty()) return {};
    auto i=(p.y/stride)*pitch+p.x/stride;
    auto tx=float(p.x%stride)/stride,ty=float(p.y%stride)/stride;
    auto mix=[](Node a,Node b,float t){
        return Node{a.folding+(b.folding-a.folding)*t,a.facies+(b.facies-a.facies)*t};
    };
    return mix(mix(nodes[i],nodes[i+1],tx),mix(nodes[i+pitch],nodes[i+pitch+1],tx),ty);
}

// Both the aggregate pass and individual probes use these same half-open intervals.
template<class Visit>
static void horizons(RegionalGeology::Node n, double altitude, double slope, Material rock,
                     double top, double depth, Visit visit) {
    const double f=std::clamp(n.folding+.00012*altitude-.004*slope,-1.,1.);
    const double r=std::clamp(double(n.facies),-1.,1.);
    const double cuts[]={39.+14.*f,81.+15.*r,240.+92.*f,630.+200.*r,
                         1370.+360.*f,2840.+760.*r,maximum_accounted_depth_m};
    using M=Material;
    const M sequence[]={rock, r>.05 ? M::limestone : M::sandstone,
        f<-.15 ? M::basalt : M::limestone, r<0 ? M::sandstone : M::granite,
        f>0 ? M::limestone : M::basalt, r<.12 ? M::granite : M::basalt,
        f<0 ? M::basalt : M::granite};
    M last=rock;
    for(unsigned i=0;top<depth && i<std::size(cuts);++i) {
        if(cuts[i]<=top) continue;
        auto m=sequence[i];
        if(i && m==last) m=last==M::granite ? M::basalt : M::granite;
        double bottom=std::min(cuts[i],depth);
        visit(m,top,bottom);
        top=bottom;
        last=m;
    }
}
void stratify(GeologicalColumn& c,const RegionalGeology& regions,CellCoord p,double slope) {
    if (regions.nodes.empty() || c.accounted_depth_m<=25.) return;
    auto rock=c.layers.back().material;
    const double cover=c.layers.front().thickness_m;
    if (cover>=c.accounted_depth_m) return;
    c.layers.resize(1);
    horizons(regions.sample(p),c.surface_m,slope,rock,cover,c.accounted_depth_m,
        [&](Material m,double a,double b){ c.layers.push_back({m,c.surface_m-a,c.surface_m-b,b-a}); });
}

bool valid_accounted_depth(double depth_m) noexcept {
    return depth_m >= .01 && depth_m <= maximum_accounted_depth_m;
}

GeologicalColumn make_column(double terrain_m, double depth_m, double cover_m, Material surface, Material substrate) {
    if (!valid_accounted_depth(depth_m) || !(cover_m >= 0. && cover_m <= depth_m) ||
        !std::isfinite(terrain_m) || !solid_material(surface) || !solid_material(substrate)) {
        throw std::invalid_argument("Coluna geologica invalida.");
    }
    const auto lower = terrain_m - depth_m;
    const auto interface_m = terrain_m - cover_m;
    if (!std::isfinite(lower) || !(lower < terrain_m) ||
        (cover_m > 0. && !(interface_m < terrain_m)) ||
        (cover_m < depth_m && !(lower < interface_m))) {
        throw std::overflow_error("Limites verticais fora da faixa numerica.");
    }
    return {{{{surface, terrain_m, interface_m, cover_m},
              {substrate, interface_m, lower, depth_m - cover_m}}},
            terrain_m, lower, depth_m};
}

ColumnMatter inventory_at(const GeologicalColumn& column, double area_m2, double water_depth_m) {
    ColumnMatter inventory{};
    inventory.geology = column;
    inventory.layers.resize(column.layers.size());
    for (std::size_t i = 0; i < column.layers.size(); ++i) {
        const auto& layer = column.layers[i];
        inventory.layers[i] = solid_inventory(layer_volume_m3(area_m2, layer.thickness_m), layer.material);
        add(inventory.solids, inventory.layers[i]);
    }
    inventory.water = water_inventory(area_m2, water_depth_m);
    inventory.total_mass_kg = inventory.solids.dry_mass_kg + inventory.water.mass_kg;
    if (!std::isfinite(inventory.solids.bulk_m3) || !std::isfinite(inventory.total_mass_kg)) {
        throw std::overflow_error("Inventario da coluna fora da faixa numerica.");
    }
    return inventory;
}

std::vector<CoverCentimetres> generate_cover(const StrataInputs& in, double depth_m, Seed seed,
                                            const StageProgress& progress) {
    const auto count = in.grid.cell_count();
    if (!valid_accounted_depth(depth_m) || in.terrain.size() != count || in.slopes.size() != count ||
        in.surface.size() != count || in.bedrock.size() != count || in.drainage.water.size() != count) {
        throw std::invalid_argument("Rasters ou profundidade de estratos invalidos.");
    }
    const auto& g = in.grid.config();
    const auto limit_cm = std::min(std::floor(depth_m * 100.),
                                  static_cast<double>(std::numeric_limits<CoverCentimetres>::max()));
    const generation::Noise sediment(seed, strata_stream, 1. / 1560., 3, .42f);
    generation::Field<3, 8> fields(static_cast<int>(g.width), static_cast<int>(g.height));
    for (int y = 0; y < fields.rows(); ++y) {
        for (int x = 0; x < fields.columns(); ++x) {
            const CellCoord cell{fields.cell_x(x), fields.cell_y(y)};
            const auto position = *in.grid.cell_center(cell);
            const auto distance = in.water_distance.sample(cell);
            const auto near_water = distance < 0.f ? 0.f : 1.f - generation::smooth(0.f, 850.f, distance);
            fields.node(x, y) = {sediment(position.x, position.y), in.macro.macro_at(cell).roughness, near_water};
        }
    }

    std::vector<CoverCentimetres> result(count);
    const auto is_solid = solid_ids();
    for (int y = 0; y < g.height; ++y) {
        if (progress && y % 16 == 0) { progress(static_cast<float>(y) / static_cast<float>(g.height)); }
        for (int x = 0; x < g.width; ++x) {
            const auto index = static_cast<std::size_t>(y * g.width + x);
            const auto material = in.surface[index];
            const auto substrate = in.bedrock[index];
            const auto material_id = static_cast<std::size_t>(material);
            const auto substrate_id = static_cast<std::size_t>(substrate);
            if (material_id >= material_count || substrate_id >= material_count ||
                !is_solid[material_id] || !is_solid[substrate_id]) {
                throw std::invalid_argument("Material nao solido em coluna geologica.");
            }
            const auto base = typical_cover[material_id];
            if (base == 0.f) { continue; }
            const auto [deposit, roughness, near_water] = fields.sample(x, y);
            const auto slope = in.slopes[index] * .5f;
            const auto height = in.terrain[in.grid.storage_index_unchecked({x, y})] - in.drainage.sea_level;
            const auto gradient = 1.f - .88f * generation::smooth(4.f, 39.f, slope);
            const auto altitude = 1.f - .30f * generation::smooth(650.f, 2350.f, height);
            const bool hard_rock = substrate == Material::basalt || substrate == Material::granite;
            const bool fine = material == Material::sediment || material == Material::clay || material == Material::sand;
            const auto wet = fine && in.drainage.water[index] != WaterKind::dry ? 1.33f : 1.f;
            const auto rough = 1.05f - .4f * std::clamp(roughness, 0.f, 1.f);
            const auto cover = base * (.35f + 1.3f * generation::smooth(-.58f, .62f, deposit)) *
                gradient * altitude * (hard_rock ? .87f : 1.08f) * wet * rough *
                (1.f + near_water * (fine ? .27f : .08f));
            result[index] = quantize(cover, depth_m, limit_cm);
        }
    }
    return result;
}

MatterStatistics summarize_matter(const Grid& grid, std::span<const CoverCentimetres> cover,
    std::span<const Material> surface, std::span<const Material> bedrock, std::span<const float> terrain,
    const Drainage& drainage, double depth_m, double area_m2, const StageProgress& progress,
    const RegionalGeology& regions, std::span<const std::uint8_t> slopes) {
    const bool detailed=depth_m>25. && !regions.nodes.empty();
    if(detailed && slopes.size()!=grid.cell_count()) throw std::invalid_argument("Relevo incompleto.");
    std::array<double,material_count> deep{}, compensation{};
    const auto count = grid.cell_count();
    if (!valid_accounted_depth(depth_m) || cover.size() != count || surface.size() != count ||
        bedrock.size() != count || terrain.size() != count || drainage.water.size() != count) {
        throw std::invalid_argument("Rasters inconsistentes no inventario fisico.");
    }
    const auto& g = grid.config();
    std::array<std::uint64_t, material_count> upper_cm{}, removed_cm{}, substrate_count{};
    auto low = std::numeric_limits<CoverCentimetres>::max();
    CoverCentimetres high{};
    std::uint64_t sum_cm{};
    double sum_water_depth{}, correction{};
    const auto is_solid = solid_ids();
    for (std::int64_t y = 0; y < g.height; ++y) {
        if (progress && y % 32 == 0) { progress(static_cast<float>(y) / static_cast<float>(g.height)); }
        for (std::int64_t x = 0; x < g.width; ++x) {
            const auto index = static_cast<std::size_t>(y * g.width + x);
            const auto top = static_cast<std::size_t>(surface[index]), rock = static_cast<std::size_t>(bedrock[index]);
            const auto cm = cover[index];
            if (top >= material_count || rock >= material_count ||
                !is_solid[top] || !is_solid[rock] || cover_metres(cm) > depth_m) {
                throw std::invalid_argument("Coluna inconsistente no inventario fisico.");
            }
            upper_cm[top] += cm;
            if (detailed) {
                horizons(regions.sample({x,y}),terrain[grid.storage_index_unchecked({x,y})],
                    slopes[index]*.5,bedrock[index],cover_metres(cm),depth_m,
                    [&](Material m,double a,double b) {
                        auto k=static_cast<std::size_t>(m);
                        const double inc=(b-a)-compensation[k],sum=deep[k]+inc;
                        compensation[k]=(sum-deep[k])-inc;
                        deep[k]=sum;
                    });
            } else {
                ++substrate_count[rock];
                removed_cm[rock] += cm;
            }
            low = std::min(low, cm);
            high = std::max(high, cm);
            sum_cm += cm;
            if (drainage.water[index] != WaterKind::dry) {
                const auto height = terrain[grid.storage_index_unchecked({x, y})];
                const auto increment = static_cast<double>(drainage.depth(index, height)) - correction;
                const auto sum = sum_water_depth + increment;
                correction = (sum - sum_water_depth) - increment;
                sum_water_depth = sum;
            }
        }
    }
    MatterStatistics stats;
    for (const auto& material : material_catalog()) {
        if (material.state != PhysicalState::solid) { continue; }
        const auto id = static_cast<std::size_t>(material.id);
        const auto upper = static_cast<double>(upper_cm[id]) / 100.;
        const auto substrate = std::max(0., static_cast<double>(substrate_count[id]) * depth_m -
            static_cast<double>(removed_cm[id]) / 100.);
        const auto amount = solid_inventory(layer_volume_m3(area_m2, upper + substrate + deep[id]), material.id);
        add(stats.solids, amount);
        stats.by_material[id] = {amount.bulk_m3, amount.dry_mass_kg};
    }
    stats.water = water_inventory(area_m2, sum_water_depth);
    stats.by_material[water_id] = {stats.water.volume_m3, stats.water.mass_kg};
    stats.total_mass_kg = stats.solids.dry_mass_kg + stats.water.mass_kg;
    if (!std::isfinite(stats.solids.bulk_m3) || !std::isfinite(stats.total_mass_kg)) {
        throw std::overflow_error("Inventario global fora da faixa numerica.");
    }
    stats.minimum_cover_m = cover_metres(low);
    stats.maximum_cover_m = cover_metres(high);
    stats.mean_cover_m = static_cast<double>(sum_cm) / (100. * static_cast<double>(count));
    return stats;
}

}
