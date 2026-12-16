#include "engine/persistence/repository.hpp"
#include "tests/geography_signature.hpp"

#include <gtest/gtest.h>
#include <sqlite3.h>
#include <cstdlib>
#include <fstream>
#include <limits>

namespace xy::persistence {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono_literals;

struct Workspace {
    fs::path path = fs::temp_directory_path() / ("xy-persistence-test-" + std::to_string(automatic_seed()));
    Workspace() { if (!fs::create_directory(path)) throw std::runtime_error("test directory already exists"); }
    ~Workspace() { std::error_code ignored; fs::remove_all(path, ignored); }
};

WorldConfig settings() {
    WorldConfig config;
    config.seed = std::numeric_limits<Seed>::max();
    config.grid.width = 67;
    config.grid.height = 64;
    return config;
}

void steps(Simulation& simulation, unsigned count) {
    for (unsigned i = 0; i < count; ++i) ASSERT_TRUE(simulation.step());
}

struct PhysicalSetup { BodyId body; ReservoirId ice; };
PhysicalSetup setup(const World& world, Simulation& s) {
    const auto z = *world.altitude_at({15, 15});
    const auto body = *s.spawn({Material::granite, 10, {155, 155, z + 25}, {1, 0, 0}, .12});
    const auto removed = *s.spawn({Material::granite, 2, {155, 165, *world.altitude_at({15, 16}) + 10}, {}, 0});
    EXPECT_TRUE(s.remove(removed));
    auto& heat = s.thermal().experiment();
    const auto ice = heat.add(*thermal_state(Material::water, 2, 273.15, PhaseChoice::solid));
    const auto stone = heat.add(*thermal_state(Material::granite, 1, 293.15));
    EXPECT_TRUE(heat.apply_energy(ice, 166750));
    EXPECT_TRUE(heat.set_power(ice, 300));
    EXPECT_TRUE(heat.connect(ice, stone, 0.01, 0.4, 0.4));
    EXPECT_TRUE(s.thermal().activate({0, 0}));
    return {body, ice};
}

void corrupt(const fs::path& file, std::streamoff offset) {
    std::fstream stream(file,std::ios::binary | std::ios::in | std::ios::out);
    ASSERT_TRUE(stream);
    stream.seekg(offset);
    char value{};
    stream.get(value);
    ASSERT_TRUE(stream);
    stream.seekp(offset);
    stream.put(static_cast<char>(value ^ 0x55));
    ASSERT_TRUE(stream);
}

TEST(Persistence, DependenciesMigrationsMetadataAndIndependentWorlds) {
    Workspace scratch;
    const World world(settings());
    const Simulation simulation(PhysicalTerrain(world),{}, {}, &world);
    WorldRepository repository(scratch.path);
    const auto [sqlite,zstd] = repository.library_versions();
    EXPECT_FALSE(sqlite.empty());
    EXPECT_FALSE(zstd.empty());
    EXPECT_TRUE(repository.settings().autosave);
    EXPECT_EQ(repository.settings().interval_seconds,300);
    auto revision = repository.create("O'Connor + São Paulo", "universo A", world, SnapshotCodec::capture(simulation));
    auto copy = repository.duplicate(revision.world,"Cópia");
    EXPECT_NE(copy.world,revision.world);
    EXPECT_NE(copy.path,revision.path);
    EXPECT_EQ(repository.worlds().size(),2);
    EXPECT_EQ(repository.load(copy.world).snapshot.world->config().seed,std::numeric_limits<Seed>::max());
    repository.rename(revision.world,"Mudança", "descrição");
    repository.map_preference(revision.world,16);
    repository.archive(copy.world);
    EXPECT_EQ(repository.worlds().front().name,"Mudança");
    EXPECT_EQ(repository.worlds().front().seed,"18446744073709551615");
    EXPECT_EQ(repository.worlds().front().map_mode,16);
    EXPECT_TRUE(fs::exists(scratch.path/copy.path));
    EXPECT_THROW((void)repository.load(copy.world),PersistenceError);
    EXPECT_EQ(WorldRepository(scratch.path).worlds().size(),1);

    sqlite3* db{};
    ASSERT_EQ(sqlite3_open((scratch.path/"xy_worlds.db").string().c_str(),&db),SQLITE_OK);
    EXPECT_EQ(sqlite3_exec(db,"PRAGMA user_version=77",nullptr,nullptr,nullptr),SQLITE_OK);
    sqlite3_close(db);
    EXPECT_THROW((void)WorldRepository(scratch.path),IncompatibleSave);
}

TEST(Persistence, CompleteContinuityAtTenThousandTicks) {
    Workspace scratch;
    WorldRepository repository(scratch.path);
    const World world(settings());
    Simulation continuous(PhysicalTerrain(world),{60,16},{},&world);
    auto uninterrupted = setup(world,continuous);
    std::unique_ptr<Simulation> restored;
    std::unique_ptr<World> loaded_world;
    {
        Simulation split(PhysicalTerrain(world),{60,16},{},&world);
        auto states = setup(world,split);
        auto initial = repository.create("Continuidade","",world,SnapshotCodec::capture(split));
        steps(split,5000);
        steps(continuous,5000);
        EXPECT_TRUE(split.apply_force(states.body,{25,0,3}));
        EXPECT_TRUE(continuous.apply_force(uninterrupted.body,{25,0,3}));
        auto revision = repository.save(initial.world,SaveKind::manual,world,SnapshotCodec::capture(split));
        auto loaded = repository.load(initial.world,revision.id);
        EXPECT_EQ(testing::geography_signature(world,1),testing::geography_signature(*loaded.snapshot.world,1));
        EXPECT_DOUBLE_EQ(world.matter_statistics().total_mass_kg,loaded.snapshot.world->matter_statistics().total_mass_kg);
        const auto saved_body = loaded.snapshot.simulation.bodies.front();
        EXPECT_EQ(saved_body.pending_force,(Vec3{25,0,3}));
        const auto old_phase = phase_reading(split.thermal().experiment().get(states.ice)->state);
        const auto new_phase = phase_reading(loaded.snapshot.simulation.laboratory.get(states.ice)->state);
        EXPECT_EQ(old_phase.fractions,new_phase.fractions);
        EXPECT_DOUBLE_EQ(old_phase.kelvin,new_phase.kelvin);
        EXPECT_GT(new_phase.fractions[0],0);
        EXPECT_GT(new_phase.fractions[1],0);
        loaded_world = std::move(loaded.snapshot.world);
        restored = SnapshotCodec::restore(*loaded_world,std::move(loaded.snapshot.simulation));
    }
    EXPECT_EQ(restored->clock().state().mode,RunState::paused);
    EXPECT_EQ(restored->clock().state().ticks,5000);
    steps(continuous,5000);
    steps(*restored,5000);
    EXPECT_EQ(restored->clock().state().ticks,10000);
    const auto a = SnapshotCodec::write(scratch.path/"continuous.xyworld",{4,5},world,SnapshotCodec::capture(continuous));
    const auto b = SnapshotCodec::write(scratch.path/"interrupted.xyworld",{4,5},*loaded_world,SnapshotCodec::capture(*restored));
    // Equality includes exact numeric fields, thermal ledgers, geography, identifiers and journal.
    EXPECT_EQ(a.raw_bytes,b.raw_bytes);
    EXPECT_EQ(a.checksum,b.checksum);
}

TEST(Persistence, PreservesRateBacklogFractionAndCustomSystemPeriod) {
    Workspace scratch;
    const World world(settings());
    Simulation sim(PhysicalTerrain(world),{60,4},{},&world,30);
    ASSERT_TRUE(sim.clock().set_rate(5));
    ASSERT_TRUE(sim.clock().start());
    sim.advance(55ms);
    const auto original = sim.clock().state();
    ASSERT_GT(original.pending,0);
    ASSERT_GT(original.fraction,0);
    const auto archive = scratch.path/"timer.xyworld";
    (void)SnapshotCodec::write(archive,{1,1},world,SnapshotCodec::capture(sim));
    auto loaded = SnapshotCodec::read(archive);
    auto next = SnapshotCodec::restore(*loaded.world,std::move(loaded.simulation));
    EXPECT_EQ(next->clock().state().pending,original.pending);
    EXPECT_EQ(next->clock().state().fraction,original.fraction);
    EXPECT_EQ(next->clock().state().rate,5);
    next->advance(10s);
    EXPECT_EQ(next->clock().state().ticks,original.ticks);
    EXPECT_TRUE(next->clock().resume());
    next->advance(100ms);
    sim.advance(100ms);
    EXPECT_EQ(next->clock().state(),sim.clock().state());
}

TEST(Persistence, InvalidArchiveAndRecoveryFromPrimary) {
    Workspace scratch;
    WorldRepository repository(scratch.path);
    const World world(settings());
    Simulation sim{PhysicalTerrain(world)};
    auto initial = repository.create("Recuperação","",world,SnapshotCodec::capture(sim));
    auto good = repository.save(initial.world,SaveKind::backup,world,SnapshotCodec::capture(sim));
    auto latest = repository.save(initial.world,SaveKind::manual,world,SnapshotCodec::capture(sim));
    const auto file = scratch.path/latest.path;
    const auto size = fs::file_size(file);
    corrupt(file,static_cast<std::streamoff>(size/2));
    EXPECT_THROW((void)repository.load(initial.world),PersistenceError);
    EXPECT_EQ(repository.revisions(initial.world).front().status,"failed");
    EXPECT_EQ(repository.load(initial.world,good.id).revision.id,good.id);
    EXPECT_TRUE(fs::exists(file));
    auto copy = scratch.path/"truncated.xyworld";
    fs::copy_file(scratch.path/initial.path,copy);
    fs::resize_file(copy,fs::file_size(copy)-12);
    EXPECT_THROW((void)SnapshotCodec::read(copy),PersistenceError);
    copy = scratch.path/"incompatible.xyworld";
    fs::copy_file(scratch.path/initial.path,copy);
    corrupt(copy,8);
    EXPECT_THROW((void)SnapshotCodec::read(copy),IncompatibleSave);
    copy = scratch.path/"too-large.xyworld";
    fs::copy_file(scratch.path/initial.path,copy);
    corrupt(copy,27);
    EXPECT_THROW((void)SnapshotCodec::read(copy),PersistenceError);
}

TEST(Persistence, PublicationAndTransactionsSurviveInterruptedSave) {
    Workspace scratch;
    WorldRepository repository(scratch.path);
    const World world(settings());
    Simulation sim{PhysicalTerrain(world)};
    const auto state = SnapshotCodec::capture(sim);
    const auto first = repository.create("Interrupção","",world,state);
    for (const auto point : {SaveStage::before_write,SaveStage::writing,SaveStage::compressed,
             SaveStage::verified,SaveStage::published,SaveStage::before_commit}) {
        EXPECT_THROW((void)repository.save(first.world,SaveKind::manual,world,state,{},[&](SaveStage stage) {
            if (stage == point) throw std::system_error(std::make_error_code(stage == SaveStage::before_write
                ? std::errc::permission_denied : std::errc::no_space_on_device));
        }),std::system_error);
        WorldRepository reopened(scratch.path);
        EXPECT_EQ(reopened.revisions(first.world).size(),1);
        EXPECT_EQ(reopened.load(first.world).revision.id,first.id);
    }
    EXPECT_THROW((void)repository.save(first.world,SaveKind::manual,world,state,{},[](SaveStage stage) {
        if (stage == SaveStage::committed) throw std::runtime_error("power loss after commit");
    }),std::runtime_error);
    EXPECT_EQ(repository.load(first.world).revision.number,2);

    sqlite3* db{};
    ASSERT_EQ(sqlite3_open((scratch.path/"xy_worlds.db").string().c_str(),&db),SQLITE_OK);
    EXPECT_EQ(sqlite3_exec(db,"CREATE TRIGGER refuse_insert BEFORE INSERT ON world_saves "
        "BEGIN SELECT RAISE(ABORT, 'simulated journal failure'); END;",nullptr,nullptr,nullptr),SQLITE_OK);
    sqlite3_close(db);
    EXPECT_THROW((void)repository.save(first.world,SaveKind::manual,world,state),PersistenceError);
    EXPECT_EQ(repository.load(first.world).revision.number,2);
}

TEST(Persistence, AutosaveTimerAndRetentionKeepManualAndPriorRevisions) {
    const AutosaveTimer::Clock::time_point start{};
    AutosaveTimer timer(start);
    Settings config;
    EXPECT_FALSE(timer.due(config,true,false,true,start+299s));
    EXPECT_TRUE(timer.due(config,true,false,true,start+300s));
    EXPECT_FALSE(timer.due(config,true,true,true,start+300s));
    EXPECT_FALSE(timer.due(config,true,false,false,start+300s));
    EXPECT_FALSE(timer.due(config,false,false,true,start+300s));
    config.autosave = false;
    EXPECT_FALSE(timer.due(config,true,false,true,start+300s));
    timer.reset(start+300s);
    config.autosave = true;
    EXPECT_FALSE(timer.due(config,true,false,true,start+599s));

    Workspace scratch;
    WorldRepository repository(scratch.path);
    repository.configure({true,2,1,3});
    const World world(settings());
    Simulation sim{PhysicalTerrain(world)};
    auto state = SnapshotCodec::capture(sim);
    auto first = repository.create("Autosave","",world,state);
    auto manual = repository.save(first.world,SaveKind::manual,world,state);
    auto old = repository.save(first.world,SaveKind::automatic,world,state);
    (void)repository.save(first.world,SaveKind::automatic,world,state,{},[](SaveStage point) {
        if (point == SaveStage::pruning) throw std::runtime_error("cleanup interrupted");
    });
    EXPECT_TRUE(fs::exists(scratch.path/old.path));
    auto final = repository.save(first.world,SaveKind::automatic,world,state);
    EXPECT_FALSE(fs::exists(scratch.path/old.path));
    EXPECT_TRUE(fs::exists(scratch.path/manual.path));
    EXPECT_TRUE(fs::exists(scratch.path/first.path));
    EXPECT_EQ(repository.load(final.world).revision.id,final.id);
    EXPECT_EQ(repository.revisions(first.world).size(),3);
}

#if GTEST_HAS_DEATH_TEST && defined(_WIN32)
TEST(Persistence, ProcessExitBeforeAndAfterSqliteCommit) {
    constexpr auto key = L"XY_TEST_PERSISTENCE_DEATH_ROOT";
    const auto* inherited = _wgetenv(key);
    std::unique_ptr<Workspace> owner;
    if (!inherited) owner = std::make_unique<Workspace>();
    const fs::path path = owner ? owner->path : fs::path(inherited);
    WorldRepository repo(path);
    const World world(settings());
    const Simulation sim{PhysicalTerrain(world)};
    const auto state = SnapshotCodec::capture(sim);
    if (owner) {
        const auto first = repo.create("Interrupção de processo","",world,state);
        ASSERT_EQ(first.world,1);
        ASSERT_EQ(_wputenv_s(key,path.c_str()),0);
    }
    for (const auto cut : {SaveStage::published, SaveStage::committed}) {
        EXPECT_EXIT({
            (void)repo.save(1,SaveKind::manual,world,state,{},[&](SaveStage point) {
                if (point == cut) std::_Exit(79);
            });
        }, ::testing::ExitedWithCode(79), "");
        if (owner) {
            WorldRepository restarted(path);
            EXPECT_EQ(restarted.load(1).revision.number, cut == SaveStage::published ? 1 : 2);
        }
    }
    if (owner) EXPECT_EQ(_wputenv_s(key,L""),0);
}
#endif
}
}
