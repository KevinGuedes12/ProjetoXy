#pragma once
#include "engine/persistence/snapshot.hpp"
#include <chrono>
#include <string>

namespace xy::persistence {
using RecordId = std::int64_t;
enum class SaveKind { initial, manual, automatic, backup };
enum class SaveStage { before_write, writing, compressed, verified, published, before_commit, committed, pruning };
using SaveHook = std::function<void(SaveStage)>;
struct Settings {
    bool autosave = true;
    unsigned interval_seconds = 300, automatic_revisions = 3;
    int compression = 3;
    RecordId last_world{};
};
struct WorldEntry {
    RecordId id{}, current{};
    std::string name, description, seed, created, updated, played, thumbnail, status, ticks;
    std::uint64_t bytes{};
    double seconds{};
    std::uint32_t version{};
    std::string integrity;
    int map_mode{};
};
struct Revision {
    RecordId id{}, world{}, number{};
    SaveKind kind{};
    std::string created, ticks, path, status;
    std::uint64_t checksum{}, bytes{}, raw_bytes{};
    std::uint32_t version{};
    double seconds{}, duration_ms{}, codec_ms{}, io_ms{}, verify_ms{}, fields_ms{};
};
struct OpenedWorld { Revision revision; LoadedSnapshot snapshot; };

class WorldRepository {
public:
    static constexpr int schema_version = 1;
    explicit WorldRepository(std::filesystem::path directory);
    [[nodiscard]] Settings settings() const;
    void configure(const Settings& value) const;
    void map_preference(RecordId id, int mode) const;
    [[nodiscard]] std::vector<WorldEntry> worlds() const;
    [[nodiscard]] std::vector<Revision> revisions(RecordId world) const;
    void rename(RecordId id, std::string_view name, std::string_view description) const;
    void archive(RecordId id) const;
    [[nodiscard]] Revision create(std::string_view name, std::string_view description, const World& world,
        const SimulationSnapshot& snapshot, std::span<const std::byte> thumbnail = {},
        const SnapshotProgress& progress = {}, const SaveHook& hook = {}) const;
    [[nodiscard]] Revision save(RecordId id, SaveKind kind, const World& world, const SimulationSnapshot& snapshot,
        const SnapshotProgress& progress = {}, const SaveHook& hook = {}) const;
    [[nodiscard]] OpenedWorld load(RecordId id, RecordId revision = 0, const SnapshotProgress& progress = {}) const;
    [[nodiscard]] Revision duplicate(RecordId id, std::string_view name, const SnapshotProgress& progress = {}) const;
    [[nodiscard]] const std::filesystem::path& directory() const { return root_; }
    [[nodiscard]] static std::pair<std::string, std::string> library_versions();
private:
    std::filesystem::path root_;
};
class AutosaveTimer {
public:
    using Clock = std::chrono::steady_clock;
    explicit AutosaveTimer(Clock::time_point now = Clock::now()) : last_(now) {}
    void reset(Clock::time_point now = Clock::now()) { last_ = now; }
    [[nodiscard]] bool due(const Settings& settings, bool active, bool busy, bool dirty,
                           Clock::time_point now = Clock::now()) const {
        return settings.autosave && active && !busy && dirty &&
            now - last_ >= std::chrono::seconds(settings.interval_seconds);
    }
private:
    Clock::time_point last_;
};
}
