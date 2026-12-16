#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace xy {

struct CellCoord {
    std::int64_t x{}, y{};
    bool operator==(const CellCoord&) const = default;
};

struct ChunkCoord {
    std::int64_t x{}, y{};
    bool operator==(const ChunkCoord&) const = default;
};

struct LocalCell {
    std::int64_t x{}, y{};
    bool operator==(const LocalCell&) const = default;
};

// Continuous position in the world, with an origin at the upper-left boundary.
struct WorldMetres {
    double x{}, y{};
    bool operator==(const WorldMetres&) const = default;
};

inline constexpr std::int64_t world_max_side = 4096; // bounded by drainage raster and tested memory budget
inline constexpr std::int64_t creation_max_side = world_max_side;
struct GridConfig {
    std::int64_t width = creation_max_side;
    std::int64_t height = creation_max_side;
    std::int64_t chunk_side = 32;
    double metres_per_cell = 10.0;
};

struct ChunkLayout {
    std::size_t id;
    CellCoord origin;
    std::int64_t width, height;
    std::size_t offset;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::optional<std::size_t> index(LocalCell cell) const noexcept;
};

class Grid {
public:
    explicit Grid(GridConfig config = {});
    [[nodiscard]] const GridConfig& config() const noexcept { return config_; }
    [[nodiscard]] std::size_t cell_count() const noexcept;
    [[nodiscard]] std::size_t chunk_count() const noexcept;
    [[nodiscard]] ChunkCoord chunk_dimensions() const noexcept { return chunks_; }
    [[nodiscard]] WorldMetres extent() const noexcept;
    [[nodiscard]] bool contains(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<CellCoord> cell_at(WorldMetres position) const noexcept;
    [[nodiscard]] std::optional<WorldMetres> cell_center(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<ChunkCoord> chunk_at(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<LocalCell> local_at(CellCoord cell) const noexcept;
    [[nodiscard]] std::optional<CellCoord> global_cell(ChunkCoord chunk, LocalCell local) const noexcept;
    [[nodiscard]] std::optional<ChunkLayout> chunk(ChunkCoord coord) const noexcept;
    [[nodiscard]] std::optional<std::size_t> storage_index(CellCoord cell) const noexcept;
    // The caller has already checked the coordinate against this grid.
    [[nodiscard]] std::size_t storage_index_unchecked(CellCoord cell) const noexcept;

private:
    GridConfig config_;
    ChunkCoord chunks_;
};

}
