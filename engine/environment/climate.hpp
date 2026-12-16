#pragma once
#include "engine/environment/water.hpp"

namespace xy::env {
// A single grey layer, two thermal streams and a short-wave partition.
struct SkyLayer {
    double cloud{}, reflection{}, absorption{}, ir{}, kelvin{}, space{};
    double transmission() const { return 1-reflection-absorption; }
    double sky_k() const;
    static SkyLayer from(const AirColumn&,const Cloud&,double space);
};
struct Radiation {
    double incoming{},reflected{},short_air{},long_air{},outgoing{},ground{},air{};
    double residual() const {return incoming-reflected-outgoing-ground-air;}
    void add(const Radiation&);
    bool operator==(const Radiation&) const = default;
};
Radiation split(const SkyLayer&, RadiativeProperties, double incident_j,double exposure,double net_emission_j);
struct Period {
    double seconds{},temperature{},humidity{},min_k{2000},max_k{},rain{},evap{},frozen{},supply{};
    std::optional<double> aridity() const {
        if(seconds<=0 || rain+evap<=0) return {};
        return evap/(rain+evap);
    }
    void add(const Period&);
    bool operator==(const Period&) const = default;
};
struct Weather {
    double dry_k{},skin_k{},capacity{},initial_k{},initial_wet{};
    Material material{};
    double cloud{},rain{},evap{},supply{},solar{},net{},air_net{};
    Radiation pending{};
    double covered{},weighted_k{};
    bool operator==(const Weather&) const = default;
};
struct ClimateState {
    std::vector<Weather> cells;
    std::vector<std::vector<Period>> months;
    std::uint64_t last_tick{},updates{};
    double elapsed{},month_s{};
    Radiation integral;
    bool operator==(const ClimateState&) const = default;
};
class Climate {
public:
    Climate()=default;
    Climate(const World*,const Atmosphere&);
    const ClimateState& state() const {return data_;}
    const Weather& at(Node i) const {return data_.cells.at(i);}
    double ms() const {return ms_;}
    Period history(Node) const;
    bool consolidated() const {return data_.elapsed>=12*month_length;}
    static constexpr double month_length=30.*86400;
    SkyLayer layer(Node i,const Atmosphere& a,const Hydrology& h,double space) const;
    void record(Node,const Radiation&,double area_seconds,double k);
    void tick(std::uint64_t,unsigned,Atmosphere&,const Hydrology&,Thermodynamics&);
    bool valid(const Atmosphere&,std::uint64_t tick) const;
private:
    friend struct xy::persistence::SnapshotCodec;
    ClimateState data_;
    struct Water {double evap{},wet{},capacity{},soil{};};
    std::vector<Water> water_;
    double ms_{};
};
}
