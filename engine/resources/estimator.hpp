#pragma once
#include "engine/world/terrain/world.hpp"
#include <filesystem>

namespace xy::resources {
constexpr double MiB=1048576.;
struct Machine {
    std::string cpu,gpu;
    unsigned cores{},threads{};
    double total{},available{},vram{},shared{},free_disk{};
    bool integrated{},disk_known{};
    std::string fingerprint() const;
};
Machine probe(const std::filesystem::path& destination);
void refresh(Machine&,const std::filesystem::path&);
double working_set(bool peak=false);
struct Sample {
    std::string action;
    std::int64_t width{},height{};
    double depth{};
    Seed seed{};
    double generation{},mean_ram{},max_ram{},raw{},compressed{},load{},save{},ticks{},speed{};
    unsigned basins{},active{},base{};
    bool turbo{},replacing{};
    double steady{};
    int compression=3;
};
class History {
    std::filesystem::path file_;
    std::string machine_;
public:
    History(const std::filesystem::path& dir,const Machine& host);
    bool record(const Sample&,bool synthetic=false) const;
    std::vector<Sample> recent() const;
};
struct Estimate {
    double width_km{},length_km{},area{},volume{},cells{},chunks{},columns{},basins{},links{};
    double base{},dynamic{},ram{},peak{},gpu{},raw{},save{},copies{},temporary{},seconds{},tps{};
    double pressure{},disk_pressure{},margin{};
    unsigned samples{};
    int risk=-1;
    bool possible=true;
};
struct Options {
    int autosaves=3,compression=3;
    double resident{}; // additional MiB that remain alive until atomic replacement
};
struct ResourceEstimator {
    static Estimate predict(const WorldConfig&,const Machine&,Options={},std::span<const Sample> history={});
};
}
