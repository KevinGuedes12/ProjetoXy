#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace xy {

using Seed = std::uint64_t;

[[nodiscard]] Seed automatic_seed();
[[nodiscard]] std::optional<Seed> parse_seed(std::string_view decimal) noexcept;
[[nodiscard]] Seed derive_seed(Seed root, std::uint64_t stream, std::uint32_t version) noexcept;

class RandomStream {
public:
    explicit RandomStream(Seed seed) noexcept : state_(seed) {}
    [[nodiscard]] std::uint64_t next() noexcept;

private:
    Seed state_;
};

}
