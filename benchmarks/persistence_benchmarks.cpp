#include "engine/persistence/repository.hpp"

#include <benchmark/benchmark.h>
#include <chrono>

namespace {
namespace persist = xy::persistence;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

void PersistenceRoundTrip(benchmark::State& state) {
    xy::WorldConfig config;
    config.grid.width = config.grid.height = state.range(0);
    config.seed = 425729344589ULL;
    const xy::World world(config);
    xy::Simulation physics(xy::PhysicalTerrain(world), {}, {}, &world);
    const auto snapshot = persist::SnapshotCodec::capture(physics);
    const auto folder = fs::temp_directory_path() / ("xy-benchmark-persistence-" + std::to_string(xy::automatic_seed()));
    if (!fs::create_directory(folder)) {
        state.SkipWithError("benchmark directory already exists");
        return;
    }
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ignored; fs::remove_all(path,ignored); }
    } cleanup{folder};
    persist::WorldRepository repo(folder);
    auto settings = repo.settings();
    settings.compression = static_cast<int>(state.range(1));
    repo.configure(settings);
    const auto initial = repo.create("Benchmark", "", world, snapshot);
    persist::Revision saved;
    persist::ArchiveInfo read;
    double saved_ms = 0, loaded_ms = 0, write_fields = 0, write_io = 0, compression = 0, verify = 0;
    double read_fields = 0, read_io = 0, decompression = 0;
    for (auto iteration : state) {
        (void)iteration;
        const auto start = Clock::now();
        saved = repo.save(initial.world, persist::SaveKind::manual, world, snapshot);
        const auto did_save = Clock::now();
        auto restored = repo.load(initial.world, saved.id);
        const auto end = Clock::now();
        read = restored.snapshot.archive;
        saved_ms += std::chrono::duration<double,std::milli>(did_save-start).count();
        loaded_ms += std::chrono::duration<double,std::milli>(end-did_save).count();
        write_fields += saved.fields_ms;
        write_io += saved.io_ms;
        compression += saved.codec_ms;
        verify += saved.verify_ms;
        read_fields += read.fields_ms;
        read_io += read.io_ms;
        decompression += read.codec_ms;
        benchmark::DoNotOptimize(restored.snapshot.world.get());
    }
    const auto n = state.iterations();
    state.counters["save_ms"] = saved_ms/n;
    state.counters["load_ms"] = loaded_ms/n;
    state.counters["serialize_ms"] = write_fields/n;
    state.counters["write_ms"] = write_io/n;
    state.counters["compress_ms"] = compression/n;
    state.counters["verify_ms"] = verify/n;
    state.counters["deserialize_ms"] = read_fields/n;
    state.counters["read_ms"] = read_io/n;
    state.counters["decompress_ms"] = decompression/n;
    state.counters["raw_bytes"] = static_cast<double>(saved.raw_bytes);
    state.counters["stored_bytes"] = static_cast<double>(saved.bytes);
    state.counters["ratio"] = static_cast<double>(saved.raw_bytes)/saved.bytes;
}
BENCHMARK(PersistenceRoundTrip)->Args({96,1})->Args({96,3})->Args({96,6})
    ->Args({4096,1})->Args({4096,3})->Iterations(2)->UseRealTime()->Unit(benchmark::kMillisecond);
}
