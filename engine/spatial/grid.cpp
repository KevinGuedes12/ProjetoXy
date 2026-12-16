#include "engine/spatial/grid.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace xy {

std::size_t ChunkLayout::size() const noexcept {
    return static_cast<std::size_t>(width * height);
}

std::optional<std::size_t> ChunkLayout::index(LocalCell cell) const noexcept {
    if (cell.x < 0 || cell.y < 0 || cell.x >= width || cell.y >= height) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(cell.y * width + cell.x);
}

Grid::Grid(GridConfig config) : config_(config) {
    constexpr auto max_dimension = std::numeric_limits<std::int32_t>::max();
    if (config.width < 1 || config.height < 1 || config.width > max_dimension ||
        config.height > max_dimension || config.chunk_side < 1 || config.chunk_side > max_dimension ||
        !std::isnormal(config.metres_per_cell) || config.metres_per_cell <= 0.0) {
        throw std::invalid_argument("Dimensoes, lado do chunk ou escala fisica invalidos.");
    }
    const auto width = static_cast<std::uint64_t>(config.width);
    const auto height = static_cast<std::uint64_t>(config.height);
    if (width > std::vector<float>{}.max_size() / height) {
        throw std::length_error("O terreno excede o tamanho representavel em memoria.");
    }
    const auto physical = extent();
    if (!std::isfinite(physical.x) || !std::isfinite(physical.y)) {
        throw std::invalid_argument("A extensao fisica excede a faixa numerica.");
    }
    chunks_ = {1 + (config.width - 1) / config.chunk_side,
               1 + (config.height - 1) / config.chunk_side};
}

std::size_t Grid::cell_count() const noexcept {
    return static_cast<std::size_t>(config_.width * config_.height);
}

std::size_t Grid::chunk_count() const noexcept {
    return static_cast<std::size_t>(chunks_.x * chunks_.y);
}

WorldMetres Grid::extent() const noexcept {
    return {static_cast<double>(config_.width) * config_.metres_per_cell,
            static_cast<double>(config_.height) * config_.metres_per_cell};
}

bool Grid::contains(CellCoord cell) const noexcept {
    return cell.x >= 0 && cell.y >= 0 && cell.x < config_.width && cell.y < config_.height;
}

std::optional<CellCoord> Grid::cell_at(WorldMetres position) const noexcept {
    const auto limits = extent();
    if (!(position.x >= 0 && position.y >= 0 && position.x < limits.x && position.y < limits.y)) {
        return std::nullopt;
    }
    return CellCoord{
        std::min(config_.width - 1, static_cast<std::int64_t>(position.x / config_.metres_per_cell)),
        std::min(config_.height - 1, static_cast<std::int64_t>(position.y / config_.metres_per_cell))};
}

std::optional<WorldMetres> Grid::cell_center(CellCoord cell) const noexcept {
    if (!contains(cell)) {
        return std::nullopt;
    }
    return WorldMetres{(static_cast<double>(cell.x) + 0.5) * config_.metres_per_cell,
                       (static_cast<double>(cell.y) + 0.5) * config_.metres_per_cell};
}

std::optional<ChunkCoord> Grid::chunk_at(CellCoord cell) const noexcept {
    if (!contains(cell)) {
        return std::nullopt;
    }
    return ChunkCoord{cell.x / config_.chunk_side, cell.y / config_.chunk_side};
}

std::optional<LocalCell> Grid::local_at(CellCoord cell) const noexcept {
    if (!contains(cell)) {
        return std::nullopt;
    }
    return LocalCell{cell.x % config_.chunk_side, cell.y % config_.chunk_side};
}

std::optional<CellCoord> Grid::global_cell(ChunkCoord coord, LocalCell local) const noexcept {
    const auto layout = chunk(coord);
    if (!layout || !layout->index(local)) {
        return std::nullopt;
    }
    return CellCoord{layout->origin.x + local.x, layout->origin.y + local.y};
}

std::optional<ChunkLayout> Grid::chunk(ChunkCoord coord) const noexcept {
    if (coord.x < 0 || coord.y < 0 || coord.x >= chunks_.x || coord.y >= chunks_.y) {
        return std::nullopt;
    }
    const CellCoord origin{coord.x * config_.chunk_side, coord.y * config_.chunk_side};
    const auto width = std::min(config_.chunk_side, config_.width - origin.x);
    const auto height = std::min(config_.chunk_side, config_.height - origin.y);
    return ChunkLayout{
        static_cast<std::size_t>(coord.y * chunks_.x + coord.x),
        origin, width, height,
        static_cast<std::size_t>(origin.y * config_.width + origin.x * height)};
}

std::optional<std::size_t> Grid::storage_index(CellCoord cell) const noexcept {
    if (!contains(cell)) {
        return std::nullopt;
    }
    return storage_index_unchecked(cell);
}

std::size_t Grid::storage_index_unchecked(CellCoord cell) const noexcept {
    const auto side = config_.chunk_side;
    const auto local_x = cell.x % side, local_y = cell.y % side;
    const auto origin_x = cell.x - local_x, origin_y = cell.y - local_y;
    const auto width = std::min(side, config_.width - origin_x);
    const auto height = std::min(side, config_.height - origin_y);
    return static_cast<std::size_t>(origin_y * config_.width + origin_x * height + local_y * width + local_x);
}

}
