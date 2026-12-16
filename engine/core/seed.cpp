#include "engine/core/seed.hpp"

#include <charconv>
#include <random>

namespace xy {
namespace {

constexpr Seed step = 0x9e3779b97f4a7c15ULL;

Seed mix(Seed value) noexcept {
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

}

Seed automatic_seed() {
    std::random_device source;
    return (static_cast<Seed>(source()) << 32) | static_cast<std::uint32_t>(source());
}

std::optional<Seed> parse_seed(std::string_view decimal) noexcept {
    if (decimal.empty()) {
        return std::nullopt;
    }
    Seed result{};
    const auto end = decimal.data() + decimal.size();
    const auto [last, error] = std::from_chars(decimal.data(), end, result);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }
    return result;
}

Seed derive_seed(Seed root, std::uint64_t stream, std::uint32_t version) noexcept {
    return mix(root + mix(stream + step) + mix(static_cast<Seed>(version) + step));
}

std::uint64_t RandomStream::next() noexcept {
    state_ += step;
    return mix(state_);
}

}
