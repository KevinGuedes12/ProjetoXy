#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <type_traits>

namespace xy::persistence {

inline constexpr std::uint32_t format_version = 1;
inline constexpr std::uint64_t archive_limit = 384ULL * 1024 * 1024;

class PersistenceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
class IncompatibleSave : public PersistenceError {
public:
    using PersistenceError::PersistenceError;
};

struct ArchiveInfo {
    std::uint64_t raw_bytes{}, file_bytes{}, checksum{};
    double codec_ms{}, io_ms{}, fields_ms{};
};

class ArchiveWriter {
public:
    ArchiveWriter(const std::filesystem::path& path, int compression);
    ~ArchiveWriter();
    void begin(std::uint16_t type, std::uint16_t version = 1);
    void bytes(std::span<const std::byte> value);
    void end();
    ArchiveInfo finish();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class ArchiveReader {
public:
    explicit ArchiveReader(const std::filesystem::path& path);
    ~ArchiveReader();
    void begin(std::uint16_t type, std::uint16_t version = 1);
    void bytes(std::span<std::byte> value);
    void end();
    ArchiveInfo finish();
    ArchiveInfo verify();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

void durable_file(const std::filesystem::path& path);
void publish_file(const std::filesystem::path& temporary, const std::filesystem::path& published);

template<class T> constexpr bool scalar_wire = std::is_integral_v<T> || std::is_enum_v<T> ||
    std::is_same_v<T, float> || std::is_same_v<T, double>;

template<bool Reading>
class Fields {
public:
    using Archive = std::conditional_t<Reading, ArchiveReader, ArchiveWriter>;
    static constexpr bool reading = Reading;
    explicit Fields(Archive& stream) : stream_(stream) {}

    template<class... T> void operator()(T&... values) { (one(values), ...); }

    template<class T> void bulk(std::span<T> values) {
        static_assert(scalar_wire<std::remove_const_t<T>> && !std::is_same_v<std::remove_const_t<T>, bool>);
        if constexpr (std::endian::native == std::endian::little) {
            if constexpr (Reading) stream_.bytes(std::as_writable_bytes(values));
            else stream_.bytes(std::as_bytes(values));
        } else {
            for (auto& value : values) one(value);
        }
    }

    template<class Container, class Item>
    void list(Container& items, std::uint32_t max, Item item) {
        auto size = static_cast<std::uint32_t>(items.size());
        one(size);
        if (size > max) throw PersistenceError("Quantidade de registros acima do limite.");
        if constexpr (Reading) items.resize(size);
        for (auto& entry : items) item(*this, entry);
    }

private:
    template<class T> void one(T& value) {
        using V = std::remove_const_t<T>;
        if constexpr (std::is_same_v<V, bool>) {
            std::uint8_t b = value;
            one(b);
            if constexpr (Reading) {
                if (b > 1) throw PersistenceError("Booleano inválido.");
                value = b != 0;
            }
        } else if constexpr (std::is_enum_v<V>) {
            std::uint8_t e = static_cast<std::uint8_t>(value);
            one(e);
            if constexpr (Reading) value = static_cast<V>(e);
        } else if constexpr (std::is_same_v<V, long double>) {
            // Sign, binary exponent and four 32-bit digits. No ABI-dependent padding.
            static_assert(std::numeric_limits<long double>::digits <= 128);
            bool negative = std::signbit(value);
            int exponent = 0;
            auto fraction = std::frexp(std::abs(value), &exponent);
            std::int32_t encoded_exponent = exponent;
            one(negative);
            one(encoded_exponent);
            std::uint32_t digits[4]{};
            for (auto& digit : digits) {
                if constexpr (!Reading) {
                    if (!std::isfinite(fraction)) throw PersistenceError("Energia não finita.");
                    fraction = std::ldexp(fraction, 32);
                    digit = static_cast<std::uint32_t>(fraction);
                    fraction -= digit;
                }
                one(digit);
            }
            if constexpr (Reading) {
                if (encoded_exponent < -20000 || encoded_exponent > 20000)
                    throw PersistenceError("Expoente inválido.");
                fraction = 0;
                for (int i = 3; i >= 0; --i) fraction = std::ldexp(fraction + digits[i], -32);
                value = std::ldexp(negative ? -fraction : fraction, encoded_exponent);
                if (!std::isfinite(value)) throw PersistenceError("Energia não finita.");
            }
        } else if constexpr (std::is_floating_point_v<V>) {
            static_assert(std::numeric_limits<V>::is_iec559);
            using Bits = std::conditional_t<sizeof(V) == 4, std::uint32_t, std::uint64_t>;
            auto bits = std::bit_cast<Bits>(value);
            one(bits);
            if constexpr (Reading) value = std::bit_cast<V>(bits);
            if (!std::isfinite(value)) throw PersistenceError("Escalar não finito.");
        } else {
            static_assert(std::is_integral_v<V> && sizeof(V) <= 8);
            using U = std::make_unsigned_t<V>;
            std::byte data[sizeof(V)]{};
            if constexpr (Reading) {
                stream_.bytes(data);
                std::uint64_t bits = 0;
                for (std::size_t i = 0; i < sizeof(V); ++i)
                    bits |= std::uint64_t{std::to_integer<unsigned char>(data[i])} << (8 * i);
                value = std::bit_cast<V>(static_cast<U>(bits));
            } else {
                const auto bits = static_cast<U>(value);
                for (std::size_t i = 0; i < sizeof(V); ++i) data[i] = static_cast<std::byte>((bits >> (8 * i)) & 255);
                stream_.bytes(data);
            }
        }
    }
    Archive& stream_;
};

}
