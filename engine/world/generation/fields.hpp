#pragma once

#include "engine/core/seed.hpp"

#include <FastNoiseLite.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <vector>

namespace xy::generation {

inline float smooth(float lo, float hi, float x) noexcept {
    const auto t = std::clamp((x - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

class Noise {
public:
    Noise(Seed seed, std::uint64_t id, double frequency, int octaves = 1, float gain = .5f,
          float lacunarity = 2.f, bool ridged = false) noexcept : frequency_(frequency) {
        RandomStream stream(derive_seed(seed, id, 1));
        noise_.SetSeed(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(stream.next())));
        phase_x_ = static_cast<double>(stream.next() >> 40) / 65536.0;
        phase_y_ = static_cast<double>(stream.next() >> 40) / 65536.0;
        noise_.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        noise_.SetFrequency(1.f);
        if (octaves > 1 || ridged) {
            noise_.SetFractalType(ridged ? FastNoiseLite::FractalType_Ridged : FastNoiseLite::FractalType_FBm);
            noise_.SetFractalOctaves(octaves);
            noise_.SetFractalGain(gain);
            noise_.SetFractalLacunarity(lacunarity);
        }
    }

    float operator()(double x, double y) const noexcept {
        return noise_.GetNoise(x * frequency_ + phase_x_, y * frequency_ + phase_y_);
    }

private:
    FastNoiseLite noise_;
    double frequency_, phase_x_, phase_y_;
};

// Samples a closed lattice over the valid cell centres, including the final row and column.
template <std::size_t Channels, int Step>
class Field {
public:
    using Sample = std::array<float, Channels>;

    Field(int width, int height)
        : width_(width), height_(height), columns_(1 + (width - 1 + Step - 1) / Step),
          rows_(1 + (height - 1 + Step - 1) / Step), values_(static_cast<std::size_t>(rows_ * columns_)) {}

    int columns() const noexcept { return columns_; }
    int rows() const noexcept { return rows_; }
    int cell_x(int column) const noexcept { return std::min(width_ - 1, column * Step); }
    int cell_y(int row) const noexcept { return std::min(height_ - 1, row * Step); }
    std::size_t bytes() const noexcept { return values_.capacity() * sizeof(Sample); }

    Sample& node(int x, int y) noexcept { return values_[static_cast<std::size_t>(y * columns_ + x)]; }
    const Sample& node(int x, int y) const noexcept { return values_[static_cast<std::size_t>(y * columns_ + x)]; }

    Sample sample(int x, int y) const noexcept {
        const auto ix = x / Step, iy = y / Step;
        const auto nx = std::min(ix + 1, columns_ - 1), ny = std::min(iy + 1, rows_ - 1);
        const auto tx = fraction(x, ix, width_), ty = fraction(y, iy, height_);
        const auto& a = node(ix, iy);
        const auto& b = node(nx, iy);
        const auto& c = node(ix, ny);
        const auto& d = node(nx, ny);
        Sample result;
        for (std::size_t i = 0; i < Channels; ++i) {
            const auto first = a[i] + (b[i] - a[i]) * tx;
            const auto second = c[i] + (d[i] - c[i]) * tx;
            result[i] = first + (second - first) * ty;
        }
        return result;
    }

private:
    static float fraction(int cell, int index, int extent) noexcept {
        const auto origin = index * Step;
        if (origin + Step < extent) {
            return static_cast<float>(cell - origin) / Step;
        }
        return static_cast<float>(cell - origin) / std::max(1, extent - 1 - origin);
    }

    int width_, height_, columns_, rows_;
    std::vector<Sample> values_;
};

}
