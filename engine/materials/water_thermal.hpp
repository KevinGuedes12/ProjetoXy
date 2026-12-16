#pragma once

namespace xy {

// Constant-pressure approximation. Ice at its melting point defines h = 0.
struct WaterThermal {
    static constexpr double pressure_pa = 101325;
    static constexpr double melting_k = 273.15;
    static constexpr double boiling_k = 373.15;
    static constexpr double ice_cp = 2100;
    static constexpr double liquid_cp = 4180;
    static constexpr double vapour_cp = 2000;
    static constexpr double fusion = 333500;
    static constexpr double vaporization = 2257000;
    static constexpr double saturated_liquid_h = fusion + liquid_cp * (boiling_k - melting_k);
    static constexpr double saturated_vapour_h = saturated_liquid_h + vaporization;
    static constexpr double ice_k = 2.2;
    static constexpr double liquid_k = 0.598;
    static constexpr double vapour_k = 0.025;
};

}
