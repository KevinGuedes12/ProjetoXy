#include "engine/world/generation/terrain_generator.hpp"
#include "engine/world/generation/fields.hpp"

#include <limits>
#include <stdexcept>

namespace xy {
namespace {

using generation::Noise;
using generation::smooth;

constexpr std::uint64_t continental = 0x434f4e54494e454eULL;
constexpr std::uint64_t regional = 0x524547494f4e414cULL;
constexpr std::uint64_t mountains = 0x4d4f554e5441494eULL;
constexpr std::uint64_t relief = 0x524f5547484e4553ULL;

double validate(const Grid& grid, const TerrainConfig& c) {
    const auto& size = grid.config();
    const auto metres = grid.extent();
    if (size.width > world_max_side || size.height > world_max_side || std::max(metres.x, metres.y) > 1.e8 ||
        !std::isnormal(c.frequency) || c.frequency <= 0 ||
        !std::isnormal(c.spatial_scale_metres) || c.spatial_scale_metres <= 0 ||
        c.octaves < 1 || c.octaves > 12 || !std::isfinite(c.lacunarity) || c.lacunarity < 1 || c.lacunarity > 8 ||
        !std::isfinite(c.gain) || c.gain < 0 || c.gain > 1 ||
        !std::isfinite(c.amplitude_metres) || c.amplitude_metres < 0 ||
        !std::isfinite(c.minimum_metres) || !std::isfinite(c.maximum_metres) || c.minimum_metres >= c.maximum_metres) {
        throw std::invalid_argument("Parametros topograficos invalidos.");
    }
    const auto frequency = c.frequency / c.spatial_scale_metres;
    const auto radius = std::max(metres.x, metres.y) * frequency + 256.0;
    if (!std::isnormal(frequency) || radius * std::pow(c.lacunarity, c.octaves - 1) > 1.e8) {
        throw std::invalid_argument("A escala do ruido excede a faixa espacial suportada.");
    }
    return frequency;
}

class GeographicTerrain final : public TerrainGenerator {
public:
    GeographicTerrain(const Grid& grid, const TerrainConfig& config, Seed seed, double frequency)
        : config_(config), metres_(grid.config().metres_per_cell),
          macro_(static_cast<int>(grid.config().width), static_cast<int>(grid.config().height)),
          detail_(seed, relief, frequency, config.octaves, config.gain, config.lacunarity) {
        const Noise masses(seed, continental, 1.0 / 25500.0, 3, .44f);
        const Noise warp_x(seed, continental + 1, 1.0 / 17800.0);
        const Noise warp_y(seed, continental + 2, 1.0 / 17800.0);
        const Noise elevation(seed, regional, 1.0 / 7900.0, 3, .44f);
        const Noise plains(seed, regional + 1, 1.0 / 11500.0, 2);
        const Noise valleys(seed, regional + 2, 1.0 / 5100.0, 2);
        const Noise mountain_regions(seed, mountains, 1.0 / 16300.0, 2, .4f);
        const Noise ridge(seed, mountains + 1, 1.0 / 6500.0, 4, .48f, 2.1f, true);
        RandomStream variation(derive_seed(seed, continental + 3, 1));
        const auto bias = static_cast<float>(variation.next() >> 40) / 16777216.f * .80f - .39f;
        RandomStream direction(derive_seed(seed, mountains + 2, 1));
        const auto angle = static_cast<double>(direction.next() >> 40) / 16777216.0 * 6.283185307179586;
        const auto sine = std::sin(angle), cosine = std::cos(angle);
        for (int row = 0; row < macro_.rows(); ++row) {
            const auto y = (macro_.cell_y(row) + .5) * metres_;
            for (int column = 0; column < macro_.columns(); ++column) {
                const auto x = (macro_.cell_x(column) + .5) * metres_;
                const auto u = x + 5400.0 * warp_x(x, y), v = y + 5400.0 * warp_y(x, y);
                const float land = std::clamp(.94f * masses(u, v) + bias, -1.f, 1.f);
                const auto dry = smooth(-.07f, .22f, land);
                const auto inland = smooth(-.32f, .08f, land);
                const auto flat = smooth(-.52f, .24f, plains(x, y));
                const auto belt = smooth(.02f, .60f, mountain_regions(u, v)) * smooth(.04f, .46f, land);
                const auto ridge_axis = ridge((u * cosine - v * sine) * .50, (u * sine + v * cosine) * 1.55);
                const auto peaks = belt * smooth(-.20f, .84f, ridge_axis);
                const auto incision = 1.f - smooth(.015f, .24f, std::abs(valleys(u, v)));
                const auto macro_height = land * (land < 0.f ? 1080.f : 570.f);
                const auto hills = elevation(x, y) * (45.f + 230.f * flat) * (.40f + .60f * inland);
                const auto base = macro_height + hills + peaks * 1970.f - incision * (20.f + 90.f * belt) * dry;
                const auto rough = std::clamp(.17f + flat * .33f + peaks * .50f, 0.f, 1.f);
                macro_.node(column, row) = {base, land, peaks, rough};
            }
        }
    }

    float sample(CellCoord cell) const noexcept override {
        const auto shape = shape_at(cell);
        const auto metres = detail_((static_cast<double>(cell.x) + .5) * metres_,
                                    (static_cast<double>(cell.y) + .5) * metres_);
        return std::clamp(shape[0] + metres * shape[3] * config_.amplitude_metres,
                          config_.minimum_metres, config_.maximum_metres);
    }

    MacroSample macro_at(CellCoord cell) const noexcept override {
        const auto shape = shape_at(cell);
        return {shape[1], shape[2], shape[3]};
    }

    std::size_t estimated_bytes() const noexcept override { return macro_.bytes(); }

    void generate(const ChunkLayout& layout, std::span<float> output) const override {
        if (output.size() != layout.size()) {
            throw std::invalid_argument("O buffer do chunk nao corresponde as suas dimensoes.");
        }
        auto it = output.begin();
        for (std::int64_t y = 0; y < layout.height; ++y) {
            for (std::int64_t x = 0; x < layout.width; ++x) {
                *it++ = sample({layout.origin.x + x, layout.origin.y + y});
            }
        }
    }

private:
    std::array<float, 4> shape_at(CellCoord cell) const noexcept {
        return macro_.sample(static_cast<int>(cell.x), static_cast<int>(cell.y));
    }

    TerrainConfig config_;
    double metres_;
    generation::Field<4, 8> macro_;
    Noise detail_;
};

}

std::unique_ptr<TerrainGenerator> make_terrain_generator(const Grid& grid, const TerrainConfig& config, Seed seed) {
    const auto frequency = validate(grid, config);
    return std::make_unique<GeographicTerrain>(grid, config, seed, frequency);
}

}
