#include "aoe2hd/graphics/yv12.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <vector>

using aoe2hd::graphics::Rgba8View;
using aoe2hd::graphics::YuvRange;
using aoe2hd::graphics::Yv12PlaneView;
using aoe2hd::graphics::yv12_to_rgba8;

namespace {

bool expect_pixel(const std::vector<std::uint8_t>& out, std::size_t stride,
                  std::size_t x, std::size_t y,
                  std::array<int, 4> expected, const char* label) {
    const std::size_t at = y * stride + x * 4;
    for (std::size_t c = 0; c < expected.size(); ++c) {
        if (out[at + c] != expected[c]) {
            std::fprintf(stderr, "%s pixel(%zu,%zu) channel %zu: got %u expected %d\n",
                         label, x, y, c, unsigned(out[at + c]), expected[c]);
            return false;
        }
    }
    return true;
}

bool padded_odd_frame() {
    // 3x3 luma and 2x2 chroma. Distinct row strides and sentinel padding
    // expose plane-order, pitch, and odd-dimension indexing mistakes.
    std::array<std::uint8_t, 15> y{{16, 81, 41, 0xEE, 0xEE,
                                   235, 145, 81, 0xEE, 0xEE,
                                   128, 128, 128, 0xEE, 0xEE}};
    std::array<std::uint8_t, 6> v{{128, 240, 0xEE, 110, 34, 0xEE}};
    std::array<std::uint8_t, 6> u{{128, 90, 0xEE, 240, 54, 0xEE}};
    constexpr std::size_t out_stride = 16;
    std::vector<std::uint8_t> out(out_stride * 3, 0xCD);
    const bool converted = yv12_to_rgba8(
        3, 3, {y.data(), y.size(), 5}, {v.data(), v.size(), 3},
        {u.data(), u.size(), 3}, {out.data(), out.size(), out_stride},
        YuvRange::limited);
    if (!converted) {
        std::fprintf(stderr, "odd padded YV12 conversion rejected\n");
        return false;
    }

    const std::array<std::array<int, 4>, 9> expected{{
        {{0, 0, 0, 255}}, {{76, 76, 76, 255}}, {{208, 0, 0, 255}},
        {{255, 255, 255, 255}}, {{150, 150, 150, 255}}, {{255, 0, 0, 255}},
        {{102, 101, 255, 255}}, {{102, 101, 255, 255}}, {{0, 236, 0, 255}},
    }};
    for (std::size_t py = 0; py < 3; ++py)
        for (std::size_t px = 0; px < 3; ++px)
            if (!expect_pixel(out, out_stride, px, py, expected[py * 3 + px], "odd"))
                return false;
    for (std::size_t row = 0; row < 3; ++row)
        for (std::size_t i = 12; i < out_stride; ++i)
            if (out[row * out_stride + i] != 0xCD) {
                std::fprintf(stderr, "output row padding was modified\n");
                return false;
            }
    return true;
}

bool full_range_and_validation() {
    const std::array<std::uint8_t, 8> y{{76, 76, 76, 76, 128, 128, 128, 128}};
    const std::array<std::uint8_t, 2> v{{255, 128}};
    const std::array<std::uint8_t, 2> u{{85, 128}};
    std::array<std::uint8_t, 32> out{};
    if (!yv12_to_rgba8(2, 4, {y.data(), y.size(), 2}, {v.data(), v.size(), 1},
                       {u.data(), u.size(), 1}, {out.data(), out.size(), 8},
                       YuvRange::full)) {
        std::fprintf(stderr, "full-range YV12 conversion rejected\n");
        return false;
    }
    for (std::size_t c = 0; c < 4; ++c) {
        if (out[c] != std::array<int,4>{{254, 0, 0, 255}}[c] ||
            out[16 + c] != std::array<int,4>{{128, 128, 128, 255}}[c]) {
            std::fprintf(stderr, "full-range reference pixel mismatch at %zu: red=%u neutral=%u\n",
                         c, unsigned(out[c]), unsigned(out[16 + c]));
            return false;
        }
    }

    // A truncated V plane and an undersized output pitch must be rejected.
    if (yv12_to_rgba8(2, 4, {y.data(), y.size(), 2}, {v.data(), 0, 1},
                      {u.data(), u.size(), 1}, {out.data(), out.size(), 8},
                      YuvRange::limited)) {
        std::fprintf(stderr, "truncated V plane was accepted\n");
        return false;
    }
    if (yv12_to_rgba8(2, 4, {y.data(), y.size(), 2}, {v.data(), v.size(), 1},
                      {u.data(), u.size(), 1}, {out.data(), out.size(), 7},
                      YuvRange::limited)) {
        std::fprintf(stderr, "undersized output pitch was accepted\n");
        return false;
    }
    return true;
}

} // namespace

int main() {
    if (!padded_odd_frame() || !full_range_and_validation())
        return 1;
    std::puts("YV12 fixture: PASS");
    return 0;
}
