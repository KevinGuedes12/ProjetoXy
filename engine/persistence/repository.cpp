#include "engine/persistence/repository.hpp"
#include <sqlite3.h>
#include <zstd.h>
#include <algorithm>
#include <fstream>

namespace xy::persistence {
namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr auto db_name = "xy_worlds.db";
constexpr auto select_revisions =
    "SELECT id,world_id,revision,kind,created_at,ticks,path,status,checksum,compressed,raw,format,simulation_seconds,"
    "duration_ms,codec_ms,io_ms,verify_ms FROM world_saves ";

double millis(Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }
void stage(const SaveHook& hook, SaveStage point) { if (hook) hook(point); }
void report(const SnapshotProgress& progress, double fraction) { if (progress) progress(fraction); }

class Database {
public:
    explicit Database(const fs::path& path, bool initialize = false) {
        const auto filename = path.u8string();
        sqlite3* raw{};
        const auto code = sqlite3_open_v2(reinterpret_cast<const char*>(filename.c_str()), &raw,
            SQLITE_OPEN_READWRITE | (initialize ? SQLITE_OPEN_CREATE : 0), nullptr);
        db_.reset(raw);
        check(code);
        sqlite3_busy_timeout(raw, 5000);
        sqlite3_limit(raw, SQLITE_LIMIT_LENGTH, 1024 * 1024);
        check(sqlite3_db_config(raw, SQLITE_DBCONFIG_DEFENSIVE, 1, nullptr));
        exec("PRAGMA foreign_keys=ON; PRAGMA trusted_schema=OFF; PRAGMA synchronous=FULL;");
    }
    [[nodiscard]] sqlite3* get() const { return db_.get(); }
    void check(int code) const {
        if (code != SQLITE_OK) throw PersistenceError(db_ ? sqlite3_errmsg(db_.get()) : "Falha ao abrir SQLite.");
    }
    void exec(const char* sql) const { check(sqlite3_exec(get(), sql, nullptr, nullptr, nullptr)); }
    [[nodiscard]] RecordId last() const { return sqlite3_last_insert_rowid(get()); }
private:
    std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db_{nullptr, sqlite3_close};
};

class Query {
public:
    Query(const Database& db, const char* sql) : db_(db) {
        sqlite3_stmt* statement{};
        const int code = sqlite3_prepare_v2(db.get(), sql, -1, &statement, nullptr);
        query_.reset(statement);
        db.check(code);
    }
    void at(int pos, RecordId value) { db_.check(sqlite3_bind_int64(query_.get(), pos, value)); }
    void at(int pos, std::string_view value) {
        db_.check(sqlite3_bind_text(query_.get(), pos, value.empty() ? "" : value.data(),
                                  static_cast<int>(value.size()), SQLITE_TRANSIENT));
    }
    void real(int pos, double value) { db_.check(sqlite3_bind_double(query_.get(), pos, value)); }
    bool row() {
        const int result = sqlite3_step(query_.get());
        if (result == SQLITE_ROW) return true;
        if (result != SQLITE_DONE) db_.check(result);
        return false;
    }
    [[nodiscard]] RecordId integer(int i) const { return sqlite3_column_int64(query_.get(), i); }
    [[nodiscard]] double real(int i) const { return sqlite3_column_double(query_.get(), i); }
    [[nodiscard]] std::string string(int i) const {
        const auto* value = sqlite3_column_text(query_.get(), i);
        return value ? std::string(reinterpret_cast<const char*>(value), sqlite3_column_bytes(query_.get(), i)) : "";
    }
private:
    const Database& db_;
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> query_{nullptr, sqlite3_finalize};
};

class Transaction {
public:
    explicit Transaction(const Database& db) : db_(db) { db_.exec("BEGIN IMMEDIATE;"); }
    ~Transaction() { if (!committed_) sqlite3_exec(db_.get(), "ROLLBACK;", nullptr, nullptr, nullptr); }
    void commit() { db_.exec("COMMIT;"); committed_ = true; }
private:
    const Database& db_;
    bool committed_{};
};

Revision decode(const Query& q) {
    const auto sum = parse_seed(q.string(8));
    if (!sum || q.integer(9) < 0 || q.integer(10) < 0) throw PersistenceError("Metadados da revisão inválidos.");
    return {q.integer(0), q.integer(1), q.integer(2), static_cast<SaveKind>(q.integer(3)), q.string(4),
        q.string(5), q.string(6), q.string(7), *sum, static_cast<std::uint64_t>(q.integer(9)),
        static_cast<std::uint64_t>(q.integer(10)), static_cast<std::uint32_t>(q.integer(11)), q.real(12),
        q.real(13), q.real(14), q.real(15), q.real(16)};
}

std::vector<Revision> list_revisions(const Database& db, RecordId id) {
    const auto sql = std::string(select_revisions) + "WHERE world_id=? AND status!='pruned' ORDER BY revision DESC";
    Query q(db, sql.c_str());
    q.at(1,id);
    std::vector<Revision> rows;
    while (q.row()) rows.push_back(decode(q));
    return rows;
}

std::string folder(RecordId id) { return "worlds/" + std::to_string(id) + "/"; }

fs::path checked(const fs::path& root, const std::string& relative) {
    const auto path = root / fs::path(relative);
    if (path.lexically_normal() != path || fs::weakly_canonical(path) != path)
        throw PersistenceError("Caminho fora da estrutura do repositório.");
    return path;
}

fs::path revision_file(const fs::path& root, const Revision& r) {
    const auto prefix = folder(r.world) + (r.kind == SaveKind::backup ? "backups/" : "saves/") +
        std::to_string(r.number) + '-';
    if (r.path.size() <= prefix.size() + 8 || !r.path.starts_with(prefix) || !r.path.ends_with(".xyworld"))
        throw PersistenceError("Caminho da revisão inválido.");
    const auto nonce = std::string_view(r.path).substr(prefix.size(), r.path.size() - prefix.size() - 8);
    if (nonce.size() > 20 || !std::ranges::all_of(nonce, [](char c) { return c >= '0' && c <= '9'; }))
        throw PersistenceError("Nome de revisão inválido.");
    return checked(root, r.path);
}

Settings read_settings(const Database& db) {
    Query q(db, "SELECT autosave,interval_seconds,retention,compression,coalesce(last_world,0) FROM settings WHERE id=1");
    if (!q.row()) throw PersistenceError("Configurações do repositório ausentes.");
    return {q.integer(0) != 0, static_cast<unsigned>(q.integer(1)), static_cast<unsigned>(q.integer(2)),
        static_cast<int>(q.integer(3)), q.integer(4)};
}

void check_names(std::string_view name, std::string_view description) {
    if (name.empty() || name.size() > 320 || description.size() > 4096 ||
        name.find_first_not_of(" \t\r\n") == name.npos || name.find('\0') != name.npos || description.find('\0') != description.npos)
        throw PersistenceError("Informe um nome e respeite o limite da descrição.");
}

struct TempFile {
    fs::path path;
    ~TempFile() { std::error_code ignored; fs::remove(path, ignored); }
};

void index_revision(const Database& db, const Revision& r) {
    Query q(db, "INSERT INTO world_saves(world_id,revision,kind,ticks,path,status,checksum,compressed,raw,format,"
        "simulation_seconds,duration_ms,codec_ms,io_ms,verify_ms) VALUES(?,?,?,?,?,'valid',?,?,?,?,?,?,?,?,?)");
    q.at(1,r.world); q.at(2,r.number); q.at(3,static_cast<RecordId>(r.kind)); q.at(4,r.ticks); q.at(5,r.path);
    q.at(6,std::to_string(r.checksum)); q.at(7,r.bytes); q.at(8,r.raw_bytes); q.at(9,r.version);
    q.real(10,r.seconds); q.real(11,r.duration_ms); q.real(12,r.codec_ms); q.real(13,r.io_ms); q.real(14,r.verify_ms);
    q.row();
}

void select_revision(const Database& db, const Revision& r, bool played) {
    Query q(db, played
        ? "UPDATE worlds SET current_save_id=?,simulation_ticks=?,last_played_at=CURRENT_TIMESTAMP WHERE id=?"
        : "UPDATE worlds SET current_save_id=?,simulation_ticks=?,updated_at=CURRENT_TIMESTAMP WHERE id=?");
    q.at(1,r.id); q.at(2,r.ticks); q.at(3,r.world); q.row();
    Query last(db, "UPDATE settings SET last_world=? WHERE id=1");
    last.at(1,r.world); last.row();
}

Revision store(const Database& db, const fs::path& root, RecordId id, SaveKind kind, const World& world,
    const SimulationSnapshot& snapshot, const SnapshotProgress& progress, const SaveHook& hook) {
    const auto start = Clock::now();
    Query next(db, "SELECT coalesce(max(revision),0)+1 FROM world_saves WHERE world_id=?");
    next.at(1,id); next.row();
    Revision r;
    r.world = id;
    r.number = next.integer(0);
    next.row();
    r.kind = kind;
    r.ticks = std::to_string(snapshot.clock.ticks);
    r.seconds = snapshot.clock.ticks / static_cast<double>(snapshot.clock_config.hz);
    r.version = format_version;
    r.path = folder(id) + (kind == SaveKind::backup ? "backups/" : "saves/") +
        std::to_string(r.number) + "-" + std::to_string(automatic_seed()) + ".xyworld";
    const auto final = revision_file(root, r);
    fs::create_directories(final.parent_path());
    (void)revision_file(root, r);
    auto path = final;
    path += ".tmp";
    if (fs::exists(path) || fs::exists(final)) throw PersistenceError("Nome de revisão já existe.");
    TempFile temporary{path};
    stage(hook, SaveStage::before_write);
    const auto metadata = SnapshotCodec::write(path,
        {static_cast<std::uint64_t>(id),static_cast<std::uint64_t>(r.number)}, world, snapshot,
        read_settings(db).compression, [&](double fraction) {
            if (fraction == .72) stage(hook, SaveStage::writing);
            report(progress, fraction * .88);
        });
    stage(hook, SaveStage::compressed);
    durable_file(path);
    const auto verification = Clock::now();
    const auto verify = ArchiveReader(path).verify();
    if (verify.checksum != metadata.checksum || verify.raw_bytes != metadata.raw_bytes)
        throw PersistenceError("A leitura de verificação divergiu.");
    r.verify_ms = millis(verification);
    r.bytes = metadata.file_bytes;
    r.raw_bytes = metadata.raw_bytes;
    r.checksum = metadata.checksum;
    r.codec_ms = metadata.codec_ms;
    r.io_ms = metadata.io_ms;
    r.fields_ms = metadata.fields_ms;
    stage(hook, SaveStage::verified);
    publish_file(path, final);
    stage(hook, SaveStage::published);
    report(progress, .97);
    r.duration_ms = millis(start);
    r.status = "valid";
    index_revision(db,r);
    r.id = db.last();
    Query created(db,"SELECT created_at FROM world_saves WHERE id=?");
    created.at(1,r.id);
    if (created.row()) r.created = created.string(0);
    created.row();
    select_revision(db,r,kind == SaveKind::initial);
    return r;
}

bool verified(const fs::path& root, const Revision& r) {
    try {
        const auto info = ArchiveReader(revision_file(root,r)).verify();
        return info.checksum == r.checksum && info.file_bytes == r.bytes && info.raw_bytes == r.raw_bytes;
    } catch (const std::exception&) { return false; }
}

void retain(const Database& db, const fs::path& root, RecordId id, const SaveHook& hook) {
    const auto limit = read_settings(db).automatic_revisions;
    const auto entries = list_revisions(db,id);
    std::vector<Revision> expired;
    unsigned count = 0;
    bool previous_valid = false;
    for (const auto& item : entries) {
        if (item.status != "valid") continue;
        if (item.kind == SaveKind::automatic && ++count > limit) expired.push_back(item);
        else if (item.id != entries.front().id && !previous_valid) previous_valid = verified(root,item);
    }
    if (!previous_valid) return;
    for (const auto& item : expired) {
        if (!verified(root,item)) continue;
        // A migrated universe must keep its pre-upgrade automatic revisions as well.
        if (SnapshotCodec::saved_engine(revision_file(root,item)) != engine_version) continue;
        stage(hook,SaveStage::pruning);
        Transaction txn(db);
        Query remove(db,"UPDATE world_saves SET status='pruned' WHERE id=? AND kind=2 AND status='valid' "
            "AND id!=(SELECT current_save_id FROM worlds WHERE id=world_id)");
        remove.at(1,item.id); remove.row();
        const bool changed = sqlite3_changes(db.get()) == 1;
        txn.commit();
        if (changed) { std::error_code ignored; fs::remove(revision_file(root,item),ignored); }
    }
}
}

WorldRepository::WorldRepository(fs::path directory) {
    fs::create_directories(directory);
    root_ = fs::canonical(directory);
    Database db(checked(root_,db_name),true);
    Query fk(db,"PRAGMA foreign_keys");
    if (!fk.row() || fk.integer(0) != 1) throw PersistenceError("Chaves estrangeiras SQLite indisponíveis.");
    fk.row();
    Transaction migration(db);
    Query version(db,"PRAGMA user_version");
    version.row();
    const auto current = version.integer(0);
    version.row();
    if (current != 0 && current != schema_version) throw IncompatibleSave("Versão do índice SQLite incompatível.");
    if (current == 0) {
        db.exec(R"SQL(
        CREATE TABLE worlds(
          id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, description TEXT NOT NULL, seed TEXT NOT NULL,
          created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
          last_played_at TEXT, simulation_ticks TEXT NOT NULL DEFAULT '0',
          generator INTEGER NOT NULL, engine INTEGER NOT NULL, format INTEGER NOT NULL,
          current_save_id INTEGER REFERENCES world_saves(id), thumbnail TEXT, status TEXT NOT NULL DEFAULT 'active',
          map_mode INTEGER NOT NULL DEFAULT 0);
        CREATE TABLE world_saves(
          id INTEGER PRIMARY KEY AUTOINCREMENT, world_id INTEGER NOT NULL REFERENCES worlds(id),
          revision INTEGER NOT NULL, kind INTEGER NOT NULL CHECK(kind BETWEEN 0 AND 3),
          created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, ticks TEXT NOT NULL, path TEXT NOT NULL UNIQUE,
          status TEXT NOT NULL, checksum TEXT NOT NULL, compressed INTEGER NOT NULL, raw INTEGER NOT NULL,
          format INTEGER NOT NULL, simulation_seconds REAL NOT NULL,
          duration_ms REAL NOT NULL, codec_ms REAL NOT NULL, io_ms REAL NOT NULL, verify_ms REAL NOT NULL,
          UNIQUE(world_id,revision));
        CREATE INDEX revision_retention ON world_saves(world_id,kind,status,revision);
        CREATE TABLE settings(
          id INTEGER PRIMARY KEY CHECK(id=1), autosave INTEGER NOT NULL, interval_seconds INTEGER NOT NULL,
          retention INTEGER NOT NULL, compression INTEGER NOT NULL, last_world INTEGER REFERENCES worlds(id));
        INSERT INTO settings VALUES(1,1,300,3,3,NULL);
        PRAGMA user_version=1;
        )SQL");
    }
    migration.commit();
    Query journal(db,"PRAGMA journal_mode=DELETE");
    if (!journal.row() || journal.string(0) != "delete") throw PersistenceError("Modo de journal SQLite indisponível.");
}

std::pair<std::string,std::string> WorldRepository::library_versions() { return {sqlite3_libversion(),ZSTD_versionString()}; }
Settings WorldRepository::settings() const { return read_settings(Database(checked(root_,db_name))); }

void WorldRepository::configure(const Settings& s) const {
    if (s.interval_seconds < 1 || s.interval_seconds > 86400 || s.automatic_revisions < 1 ||
        s.automatic_revisions > 30 || s.compression < 1 || s.compression > 12)
        throw PersistenceError("Configurações de salvamento fora da faixa.");
    Database db(checked(root_,db_name));
    Query q(db,"UPDATE settings SET autosave=?,interval_seconds=?,retention=?,compression=? WHERE id=1");
    q.at(1,s.autosave); q.at(2,s.interval_seconds); q.at(3,s.automatic_revisions); q.at(4,s.compression); q.row();
}

void WorldRepository::map_preference(RecordId id, int mode) const {
    if (mode < 0 || mode > 57) throw PersistenceError("Mapa inválido.");
    Database db(checked(root_,db_name));
    Query q(db,"UPDATE worlds SET map_mode=? WHERE id=? AND status='active'");
    q.at(1,mode); q.at(2,id); q.row();
}

std::vector<WorldEntry> WorldRepository::worlds() const {
    Database db(checked(root_,db_name));
    Query q(db,"SELECT w.id,w.current_save_id,w.name,w.description,w.seed,w.created_at,w.updated_at,w.last_played_at,"
        "w.thumbnail,w.status,w.simulation_ticks,(SELECT sum(s.compressed) FROM world_saves s "
        "WHERE s.world_id=w.id AND s.status!='pruned'),r.simulation_seconds,w.format,r.status,w.map_mode "
        "FROM worlds w JOIN world_saves r ON r.id=w.current_save_id WHERE w.status='active' ORDER BY w.updated_at DESC,w.id DESC");
    std::vector<WorldEntry> result;
    while (q.row()) {
        const auto id = q.integer(0);
        auto thumbnail = q.string(8);
        if (thumbnail != folder(id) + "thumbnail.png") thumbnail.clear();
        result.push_back({id,q.integer(1),q.string(2),q.string(3),q.string(4),q.string(5),q.string(6),q.string(7),
            thumbnail,q.string(9),q.string(10),static_cast<std::uint64_t>(q.integer(11)),q.real(12),
            static_cast<std::uint32_t>(q.integer(13)),q.string(14),static_cast<int>(q.integer(15))});
    }
    return result;
}
std::vector<Revision> WorldRepository::revisions(RecordId id) const {
    return list_revisions(Database(checked(root_,db_name)),id);
}

void WorldRepository::rename(RecordId id, std::string_view name, std::string_view description) const {
    check_names(name,description);
    Database db(checked(root_,db_name));
    Query q(db,"UPDATE worlds SET name=?,description=?,updated_at=CURRENT_TIMESTAMP WHERE id=? AND status='active'");
    q.at(1,name); q.at(2,description); q.at(3,id); q.row();
    if (sqlite3_changes(db.get()) != 1) throw PersistenceError("Universo indisponível.");
}

void WorldRepository::archive(RecordId id) const {
    Database db(checked(root_,db_name));
    Transaction txn(db);
    Query q(db,"UPDATE worlds SET status='archived' WHERE id=? AND status='active'");
    q.at(1,id); q.row();
    if (sqlite3_changes(db.get()) != 1) throw PersistenceError("Universo indisponível.");
    Query last(db,"UPDATE settings SET last_world=NULL WHERE last_world=?");
    last.at(1,id); last.row();
    txn.commit();
}

Revision WorldRepository::create(std::string_view name, std::string_view description, const World& world,
    const SimulationSnapshot& state, std::span<const std::byte> thumbnail, const SnapshotProgress& progress,
    const SaveHook& hook) const {
    check_names(name,description);
    Database db(checked(root_,db_name));
    Transaction txn(db);
    Query q(db,"INSERT INTO worlds(name,description,seed,generator,engine,format) VALUES(?,?,?,?,?,?)");
    q.at(1,name); q.at(2,description); q.at(3,std::to_string(world.config().seed));
    q.at(4,terrain_generator_version); q.at(5,engine_version); q.at(6,format_version); q.row();
    const auto id = db.last();
    auto r = store(db,root_,id,SaveKind::initial,world,state,progress,hook);
    stage(hook,SaveStage::before_commit);
    txn.commit();
    stage(hook,SaveStage::committed);
    if (!thumbnail.empty() && thumbnail.size() <= 512 * 1024) {
        try {
            const auto relative = folder(id) + "thumbnail.png";
            std::ofstream image(checked(root_,relative),std::ios::binary);
            image.write(reinterpret_cast<const char*>(thumbnail.data()),thumbnail.size());
            image.close();
            if (image) { Query q_image(db,"UPDATE worlds SET thumbnail=? WHERE id=?"); q_image.at(1,relative); q_image.at(2,id); q_image.row(); }
        } catch (const std::exception&) { /* A preview is optional. */ }
    }
    report(progress,1);
    return r;
}

Revision WorldRepository::save(RecordId id, SaveKind kind, const World& world, const SimulationSnapshot& state,
    const SnapshotProgress& progress, const SaveHook& hook) const {
    if (kind < SaveKind::manual || kind > SaveKind::backup) throw PersistenceError("Tipo de salvamento inválido.");
    Database db(checked(root_,db_name));
    Transaction txn(db);
    Query current(db,"SELECT seed FROM worlds WHERE id=? AND status='active'");
    current.at(1,id);
    if (!current.row() || current.string(0) != std::to_string(world.config().seed))
        throw PersistenceError("Universo ou seed divergente.");
    current.row();
    auto r = store(db,root_,id,kind,world,state,progress,hook);
    stage(hook,SaveStage::before_commit);
    txn.commit();
    stage(hook,SaveStage::committed);
    if (kind == SaveKind::automatic) {
        try { retain(db,root_,id,hook); } catch (const std::exception&) { /* Already committed. */ }
    }
    report(progress,1);
    return r;
}

OpenedWorld WorldRepository::load(RecordId id, RecordId revision, const SnapshotProgress& progress) const {
    Database db(checked(root_,db_name));
    Query active(db,"SELECT seed,current_save_id FROM worlds WHERE id=? AND status='active'");
    active.at(1,id);
    if (!active.row()) throw PersistenceError("Universo indisponível.");
    const auto seed = active.string(0);
    if (revision == 0) revision = active.integer(1);
    active.row();
    const auto sql = std::string(select_revisions) + "WHERE id=? AND world_id=? AND status!='pruned'";
    Query q(db,sql.c_str());
    q.at(1,revision); q.at(2,id);
    if (!q.row()) throw PersistenceError("Revisão indisponível. Consulte as revisões anteriores.");
    auto r = decode(q);
    q.row();
    const auto mark = [&](std::string_view status) {
        Query update(db,"UPDATE world_saves SET status=? WHERE id=? AND status!='pruned'");
        update.at(1,status); update.at(2,revision); update.row();
    };
    LoadedSnapshot loaded;
    try {
        if (r.version != format_version) throw IncompatibleSave("Versão de salvamento incompatível.");
        loaded = SnapshotCodec::read(revision_file(root_,r),[&](double f) { report(progress,f * .97); });
        if (loaded.identity != SnapshotIdentity{static_cast<std::uint64_t>(id),static_cast<std::uint64_t>(r.number)} ||
            loaded.archive.checksum != r.checksum || loaded.archive.file_bytes != r.bytes || loaded.archive.raw_bytes != r.raw_bytes ||
            std::to_string(loaded.world->config().seed) != seed || std::to_string(loaded.simulation.clock.ticks) != r.ticks)
            throw PersistenceError("Revisão e índice divergentes.");
    } catch (const IncompatibleSave&) { mark("incompatible"); throw; }
    catch (const std::exception&) { mark("failed"); throw; }
    Transaction txn(db);
    Query exists(db,"SELECT 1 FROM world_saves r JOIN worlds w ON w.id=r.world_id "
        "WHERE r.id=? AND r.status!='pruned' AND w.status='active'");
    exists.at(1,revision);
    if (!exists.row()) throw PersistenceError("Revisão arquivada durante a leitura.");
    exists.row();
    mark("valid");
    select_revision(db,r,true);
    txn.commit();
    r.status = "valid";
    report(progress,1);
    return {std::move(r),std::move(loaded)};
}

Revision WorldRepository::duplicate(RecordId id, std::string_view name, const SnapshotProgress& progress) const {
    check_names(name,"");
    std::string description;
    std::vector<std::byte> preview;
    for (const auto& w : worlds()) {
        if (w.id != id) continue;
        description = w.description;
        if (!w.thumbnail.empty()) {
            try {
                const auto path = checked(root_,w.thumbnail);
                const auto size = fs::file_size(path);
                if (size <= 512 * 1024) {
                    preview.resize(size);
                    std::ifstream file(path,std::ios::binary);
                    if (!file.read(reinterpret_cast<char*>(preview.data()),preview.size())) preview.clear();
                }
            } catch (const std::exception&) { preview.clear(); }
        }
        break;
    }
    auto original = load(id,0,[&](double f) { report(progress,.45*f); });
    return create(name,description,*original.snapshot.world,original.snapshot.simulation,preview,
        [&](double f) { report(progress,.45+.55*f); });
}
}
