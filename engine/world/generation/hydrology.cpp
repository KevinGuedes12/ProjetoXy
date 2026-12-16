#include "engine/world/generation/hydrology.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <deque>
#include <limits>
#include <stdexcept>

namespace xy {
namespace {

constexpr auto empty = std::numeric_limits<std::uint32_t>::max();
constexpr auto unseen = static_cast<FlowDir>(255);
constexpr auto candidate = static_cast<WaterKind>(4);
constexpr auto rejected_lake = static_cast<WaterKind>(5);
constexpr auto levels = 65536u;
constexpr auto checkpoint_mask = (1u << 17) - 1;
constexpr std::array<FlowDir, 4> opposite{{FlowDir::south, FlowDir::west, FlowDir::north, FlowDir::east}};

class Raster {
public:
    explicit Raster(const Grid& grid)
        : width(static_cast<std::uint32_t>(grid.config().width)),
          height(static_cast<std::uint32_t>(grid.config().height)), size(width * height) {}

    template <typename F>
    void adjacent(std::uint32_t index, F visit) const {
        const auto x = index % width;
        if (index >= width)       visit(index - width, FlowDir::north);
        if (x + 1 < width)        visit(index + 1, FlowDir::east);
        if (index < size - width) visit(index + width, FlowDir::south);
        if (x != 0)               visit(index - 1, FlowDir::west);
    }

    std::uint32_t downstream(std::uint32_t index, FlowDir direction) const noexcept {
        switch (direction) {
            case FlowDir::north: return index - width;
            case FlowDir::east: return index + 1;
            case FlowDir::south: return index + width;
            case FlowDir::west: return index - 1;
            default: return empty;
        }
    }

    std::uint32_t width, height, size;
};

class HeightQueue {
public:
    explicit HeightQueue(std::span<std::uint32_t> next)
        : next_(next), heads_(levels, empty), tails_(levels, empty) {}

    void push(std::uint32_t cell, std::uint16_t elevation) noexcept {
        if (tails_[elevation] == empty) {
            heads_[elevation] = cell;
        } else {
            next_[tails_[elevation]] = cell;
        }
        next_[cell] = empty;
        tails_[elevation] = cell;
    }

    std::uint32_t pop() noexcept {
        while (level_ < levels && heads_[level_] == empty) { ++level_; }
        if (level_ == levels) { return empty; }
        const auto head = heads_[level_];
        heads_[level_] = next_[head];
        if (heads_[level_] == empty) { tails_[level_] = empty; }
        return head;
    }

private:
    std::span<std::uint32_t> next_;
    std::vector<std::uint32_t> heads_, tails_;
    std::uint32_t level_ = 0;
};

void checkpoint(const StageProgress& report, std::uint32_t position, std::uint32_t size, float begin, float end) {
    if (report && (position & checkpoint_mask) == 0) {
        report(begin + (end - begin) * (static_cast<float>(position) / static_cast<float>(size)));
    }
}

std::uint8_t encode_runoff(std::uint32_t amount) noexcept {
    const auto bits = std::bit_width(amount);
    if (bits <= 3) { return static_cast<std::uint8_t>(amount); }
    return static_cast<std::uint8_t>((bits - 1u) * 8u + ((amount >> (bits - 4u)) & 7u));
}

void label_lakes(Drainage& result, const Raster& raster, std::span<const std::uint16_t> original,
                 std::span<const std::uint32_t> supply, std::vector<std::uint32_t>& queue,
                 const HydrologyConfig& config, const StageProgress& progress) {
    std::uint32_t surveyed = 0;
    for (std::uint32_t start = 0; start < raster.size; ++start) {
        checkpoint(progress, start, raster.size, .74f, .92f);
        if (result.water[start] != WaterKind::dry || result.spill[start] == original[start]) { continue; }
        const auto level = result.spill[start];
        auto belongs = [&](std::uint32_t cell) {
            return result.water[cell] != WaterKind::ocean && result.spill[cell] == level && original[cell] < level;
        };
        queue.clear();
        queue.push_back(start);
        result.water[start] = candidate;
        auto bottom = original[start];
        std::uint32_t upstream = 0;
        bool outlet = false;
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const auto cell = queue[i];
            bottom = std::min(bottom, original[cell]);
            upstream = std::max(upstream, supply[cell]);
            const auto exit = raster.downstream(cell, result.directions[cell]);
            outlet = outlet || (exit != empty && !belongs(exit));
            raster.adjacent(cell, [&](std::uint32_t neighbour, FlowDir) {
                if (result.water[neighbour] == WaterKind::dry && belongs(neighbour)) {
                    result.water[neighbour] = candidate;
                    queue.push_back(neighbour);
                }
            });
            if (progress && (++surveyed & checkpoint_mask) == 0) {
                progress(.74f + .18f * static_cast<float>(start) / static_cast<float>(raster.size));
            }
        }
        const bool allowed = outlet && queue.size() >= config.minimum_lake_cells &&
            (level - bottom) * Drainage::step_metres >= config.minimum_lake_depth &&
            upstream >= queue.size() * static_cast<std::uint64_t>(config.minimum_lake_supply);
        for (const auto cell : queue) { result.water[cell] = allowed ? WaterKind::lake : rejected_lake; }
    }
}

}

float Drainage::spill_height(std::size_t index) const noexcept {
    return sea_level + (static_cast<int>(spill[index]) - sea_bin) * step_metres;
}

float Drainage::depth(std::size_t index, float terrain) const noexcept {
    switch (water[index]) {
        case WaterKind::ocean: return std::max(0.f, sea_level - terrain);
        case WaterKind::lake: return std::max(0.f, spill_height(index) - terrain);
        case WaterKind::river: return std::clamp(.25f + (static_cast<float>(strength[index]) - 85.f) * .037f, .15f, 3.4f);
        default: return 0.f;
    }
}

float Drainage::surface(std::size_t index, float terrain) const noexcept {
    if (water[index] == WaterKind::ocean) { return sea_level; }
    if (water[index] == WaterKind::lake) { return spill_height(index); }
    return terrain + depth(index, terrain);
}

std::size_t Drainage::bytes() const noexcept {
    return spill.capacity() * sizeof(spill[0]) + directions.capacity() * sizeof(directions[0]) +
           strength.capacity() + water.capacity() * sizeof(water[0]);
}

std::optional<CellCoord> receiver(CellCoord cell, FlowDir direction, const Grid& grid) noexcept {
    if (!grid.contains(cell)) { return std::nullopt; }
    switch (direction) {
        case FlowDir::north: --cell.y; break;
        case FlowDir::east:  ++cell.x; break;
        case FlowDir::south: ++cell.y; break;
        case FlowDir::west:  --cell.x; break;
        default: return std::nullopt;
    }
    return grid.contains(cell) ? std::optional{cell} : std::nullopt;
}

Drainage generate_drainage(const Grid& grid, std::span<const float> terrain, std::span<const std::uint8_t> runoff,
                           const HydrologyConfig& config, const StageProgress& progress) {
    const auto& dimensions = grid.config();
    if (dimensions.width > world_max_side || dimensions.height > world_max_side || terrain.size() != grid.cell_count() ||
        !std::isfinite(config.sea_level) || !std::isfinite(config.minimum_lake_depth) ||
        std::abs(config.sea_level) > 100000.f || config.minimum_lake_depth < 0.f ||
        config.river_runoff == 0 || config.minimum_lake_cells == 0) {
        throw std::invalid_argument("Grade ou parametros hidrograficos invalidos.");
    }
    const Raster raster(grid);
    constexpr auto stride = Drainage::runoff_stride;
    const auto rain_width = (raster.width + stride - 1) / stride;
    const auto rain_height = (raster.height + stride - 1) / stride;
    if (runoff.size() != rain_width * rain_height) { throw std::invalid_argument("Grade de aporte invalida."); }

    std::vector<std::uint16_t> original(raster.size);
    const auto chunks = grid.chunk_dimensions();
    for (std::int64_t ry = 0; ry < chunks.y; ++ry) {
        if (progress) { progress(.07f * static_cast<float>(ry) / static_cast<float>(chunks.y)); }
        for (std::int64_t rx = 0; rx < chunks.x; ++rx) {
            const auto tile = *grid.chunk({rx, ry});
            for (std::int64_t y = 0; y < tile.height; ++y) {
                const auto row = (tile.origin.y + y) * raster.width + tile.origin.x;
                const auto packed = tile.offset + static_cast<std::size_t>(y * tile.width);
                for (std::int64_t x = 0; x < tile.width; ++x) {
                    const auto level = std::floor((static_cast<double>(terrain[packed + x]) - config.sea_level) /
                                                   Drainage::step_metres) + Drainage::sea_bin;
                    if (!(level >= 0.0 && level < levels)) {
                        throw std::invalid_argument("Altitude fora da faixa da drenagem.");
                    }
                    original[static_cast<std::size_t>(row + x)] = static_cast<std::uint16_t>(level);
                }
            }
        }
    }

    Drainage result;
    result.sea_level = config.sea_level;
    result.spill = original;
    result.directions.assign(raster.size, unseen);
    result.water.resize(raster.size);
    std::vector<std::uint32_t> scratch(raster.size);
    std::vector<std::uint32_t> order;
    order.reserve(raster.size);
    {
        HeightQueue open(scratch);
        auto edge = [&](std::uint32_t cell) {
            if (result.directions[cell] != unseen) { return; }
            if (original[cell] < Drainage::sea_bin) { result.water[cell] = WaterKind::ocean; }
            result.directions[cell] = FlowDir::outlet;
            open.push(cell, original[cell]);
        };
        for (std::uint32_t x = 0; x < raster.width; ++x) {
            edge(x);
            edge(raster.size - raster.width + x);
        }
        for (std::uint32_t y = 0; y < raster.height; ++y) {
            edge(y * raster.width);
            edge((y + 1) * raster.width - 1);
        }
        for (auto cell = open.pop(); cell != empty; cell = open.pop()) {
            checkpoint(progress, static_cast<std::uint32_t>(order.size()), raster.size, .07f, .46f);
            order.push_back(cell);
            raster.adjacent(cell, [&](std::uint32_t next, FlowDir direction) {
                if (result.directions[next] != unseen) { return; }
                result.spill[next] = std::max(original[next], result.spill[cell]);
                result.directions[next] = opposite[static_cast<std::size_t>(direction)];
                if (result.water[cell] == WaterKind::ocean && original[next] < Drainage::sea_bin) {
                    result.water[next] = WaterKind::ocean;
                }
                open.push(next, result.spill[next]);
            });
        }
    }

    std::fill(scratch.begin(), scratch.end(), 0);
    for (std::uint32_t k = 0; k < raster.size; ++k) {
        checkpoint(progress, k, raster.size, .46f, .74f);
        const auto cell = order[raster.size - 1 - k];
        if (result.water[cell] == WaterKind::ocean) {
            result.directions[cell] = FlowDir::outlet;
            continue;
        }
        const auto rain = cell / raster.width / stride * rain_width + cell % raster.width / stride;
        scratch[cell] += runoff[rain];
        if (result.directions[cell] == FlowDir::outlet) { continue; }
        auto lowest = result.spill[cell];
        raster.adjacent(cell, [&](std::uint32_t neighbour, FlowDir direction) {
            if (result.spill[neighbour] < lowest) {
                lowest = result.spill[neighbour];
                result.directions[cell] = direction;
            }
        });
        scratch[raster.downstream(cell, result.directions[cell])] += scratch[cell];
    }
    label_lakes(result, raster, original, scratch, order, config, progress);
    result.strength.resize(raster.size);
    for (std::uint32_t cell = 0; cell < raster.size; ++cell) {
        checkpoint(progress, cell, raster.size, .92f, 1.f);
        result.strength[cell] = encode_runoff(scratch[cell]);
        if (result.water[cell] == rejected_lake) { result.water[cell] = WaterKind::dry; }
        if (result.water[cell] == WaterKind::dry && scratch[cell] >= config.river_runoff &&
            result.spill[cell] - original[cell] <= 2) {
            result.water[cell] = WaterKind::river;
        }
    }
    if (progress) { progress(1.f); }
    return result;
}

std::array<std::uint32_t, 4> connected_regions(const Grid& grid, std::span<const WaterKind> water,
                                               const StageProgress& progress) {
    const Raster raster(grid);
    if (water.size() != raster.size) { throw std::invalid_argument("Grade de conectividade invalida."); }
    std::array<std::uint32_t, 4> counts{};
    std::vector<bool> seen(raster.size);
    std::deque<std::uint32_t> frontier;
    std::uint32_t visited = 0;
    for (std::uint32_t start = 0; start < raster.size; ++start) {
        if (seen[start]) { continue; }
        const auto kind = water[start];
        ++counts[static_cast<std::size_t>(kind)];
        frontier.push_back(start);
        seen[start] = true;
        while (!frontier.empty()) {
            checkpoint(progress, visited++, raster.size, 0.f, 1.f);
            const auto cell = frontier.front();
            frontier.pop_front();
            raster.adjacent(cell, [&](std::uint32_t next, FlowDir) {
                if (!seen[next] && water[next] == kind) {
                    seen[next] = true;
                    frontier.push_back(next);
                }
            });
        }
    }
    return counts;
}

}
