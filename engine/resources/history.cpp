#include "estimator.hpp"
#include "engine/persistence/snapshot.hpp"
#include <sqlite3.h>

namespace xy::resources {
namespace {
struct Query {
    sqlite3* db{};
    sqlite3_stmt* statement{};
    ~Query(){sqlite3_finalize(statement);sqlite3_close(db);}
    bool open(const std::filesystem::path& file,const std::string& host,const char* sql,bool write) {
        auto path=file.u8string();
        if(sqlite3_open_v2(reinterpret_cast<const char*>(path.c_str()),&db,
            write ? SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE : SQLITE_OPEN_READONLY,nullptr)!=SQLITE_OK) return false;
        sqlite3_busy_timeout(db,35);
        if(write && sqlite3_exec(db,R"(CREATE TABLE IF NOT EXISTS performance(
            engine INTEGER, hardware TEXT, operation TEXT, width INTEGER, height INTEGER, depth_m REAL, seed TEXT,
            generation_s REAL, avg_mib REAL, peak_mib REAL, raw_bytes INTEGER, compressed_bytes INTEGER,
            load_s REAL, save_s REAL, tps REAL, acceleration REAL, basins INTEGER, active INTEGER,
            time_base INTEGER, turbo INTEGER, steady_mib REAL, zstd INTEGER, replacing INTEGER, measured_utc TEXT))",nullptr,nullptr,nullptr)!=SQLITE_OK)
            return false;
        if(sqlite3_prepare_v2(db,sql,-1,&statement,nullptr)!=SQLITE_OK) return false;
        sqlite3_bind_int(statement,1,persistence::engine_version);
        sqlite3_bind_text(statement,2,host.c_str(),-1,SQLITE_TRANSIENT);
        return true;
    }
};
}
History::History(const std::filesystem::path& dir,const Machine& h):file_(dir/"performance.sqlite"),machine_(h.fingerprint()) {}
bool History::record(const Sample& s,bool synthetic) const {
    if(synthetic || s.width<=0 || s.height<=0 || s.depth<=0) return false;
    Query q;
    if(!q.open(file_,machine_,"INSERT INTO performance VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,datetime('now'))",true))
        return false;
    auto st=q.statement;
    sqlite3_bind_text(st,3,s.action.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_int64(st,4,s.width);
    sqlite3_bind_int64(st,5,s.height);
    sqlite3_bind_double(st,6,s.depth);
    sqlite3_bind_text(st,7,std::to_string(s.seed).c_str(),-1,SQLITE_TRANSIENT);
    int col=8;
    for(double d:{s.generation,s.mean_ram,s.max_ram,s.raw,s.compressed,s.load,s.save,s.ticks,s.speed}) {
        if(d>0) sqlite3_bind_double(st,col,d);
        ++col;
    }
    sqlite3_bind_int(st,17,s.basins);
    sqlite3_bind_int(st,18,s.active);
    sqlite3_bind_int(st,19,s.base);
    sqlite3_bind_int(st,20,s.turbo);
    sqlite3_bind_double(st,21,s.steady);
    sqlite3_bind_int(st,22,s.compression);
    sqlite3_bind_int(st,23,s.replacing);
    return sqlite3_step(st)==SQLITE_DONE;
}
std::vector<Sample> History::recent() const {
    Query q;
    std::vector<Sample> out;
    if(!q.open(file_,machine_,"SELECT * FROM performance WHERE engine=? AND hardware=? ORDER BY rowid DESC LIMIT 128",false))
        return out;
    auto st=q.statement;
    auto val=[&](int i){return sqlite3_column_double(st,i);};
    while(sqlite3_step(st)==SQLITE_ROW) {
        Sample s;
        if(auto op=sqlite3_column_text(st,2)) s.action=reinterpret_cast<const char*>(op);
        s.replacing=sqlite3_column_int(st,22)!=0;
        s.width=sqlite3_column_int64(st,3);s.height=sqlite3_column_int64(st,4);s.depth=val(5);
        if(const auto* seed=sqlite3_column_text(st,6)) s.seed=parse_seed(reinterpret_cast<const char*>(seed)).value_or(0);
        s.generation=val(7);s.mean_ram=val(8);s.max_ram=val(9);s.raw=val(10);s.compressed=val(11);
        s.load=val(12);s.save=val(13);s.ticks=val(14);s.speed=val(15);
        s.basins=sqlite3_column_int(st,16);s.active=sqlite3_column_int(st,17);
        s.base=sqlite3_column_int(st,18);s.turbo=sqlite3_column_int(st,19)!=0;
        s.steady=val(20);s.compression=sqlite3_column_int(st,21);
        out.push_back(s);
    }
    return out;
}
}
