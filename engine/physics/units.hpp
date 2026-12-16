#pragma once

namespace xy::si {

[[nodiscard]] constexpr double kilograms_to_tonnes(double kilograms) noexcept { return kilograms / 1000.; }
[[nodiscard]] constexpr double cubic_metres_to_cubic_kilometres(double cubic_metres) noexcept {
    return cubic_metres / 1.e9;
}

}
