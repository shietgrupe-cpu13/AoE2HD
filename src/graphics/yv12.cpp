#include "aoe2hd/graphics/yv12.hpp"

#include <algorithm>
#include <limits>

namespace aoe2hd::graphics {
namespace {

bool fits(std::size_t size, std::size_t stride, std::size_t row_bytes,
          std::size_t rows) noexcept {
    if (stride < row_bytes || rows == 0)
        return false;
    if (rows - 1 > (std::numeric_limits<std::size_t>::max() - row_bytes) / stride)
        return false;
    return (rows - 1) * stride + row_bytes <= size;
}

std::uint8_t clamp8(int value) noexcept {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

int floor_div_256(int value) noexcept {
    return value >= 0 ? value / 256 : -((-value + 255) / 256);
}

void convert_pixel(int y, int v, int u, YuvRange range,
                   std::uint8_t* rgba) noexcept {
    const int d = u - 128;
    const int e = v - 128;
    int r, g, b;
    if (range == YuvRange::limited) {
        const int c = std::max(0, y - 16);
        r = floor_div_256(298 * c + 409 * e + 128);
        g = floor_div_256(298 * c - 100 * d - 208 * e + 128);
        b = floor_div_256(298 * c + 516 * d + 128);
    } else {
        r = y + floor_div_256(359 * e + 128);
        g = y - floor_div_256(88 * d + 183 * e + 128);
        b = y + floor_div_256(454 * d + 128);
    }
    rgba[0] = clamp8(r);
    rgba[1] = clamp8(g);
    rgba[2] = clamp8(b);
    rgba[3] = 255;
}

} // namespace

bool yv12_to_rgba8(std::uint32_t width, std::uint32_t height,
                   Yv12PlaneView y, Yv12PlaneView v, Yv12PlaneView u,
                   Rgba8View rgba, YuvRange range) noexcept {
    if (width == 0 || height == 0 || !y.data || !v.data || !u.data || !rgba.data)
        return false;

    const std::size_t w = width;
    const std::size_t h = height;
    const std::size_t cw = w / 2 + w % 2;
    const std::size_t ch = h / 2 + h % 2;
    if (w > std::numeric_limits<std::size_t>::max() / 4)
        return false;
    const std::size_t output_row = w * 4;
    if (!fits(y.size_bytes, y.row_stride, w, h) ||
        !fits(v.size_bytes, v.row_stride, cw, ch) ||
        !fits(u.size_bytes, u.row_stride, cw, ch) ||
        !fits(rgba.size_bytes, rgba.row_stride, output_row, h))
        return false;

    for (std::size_t row = 0; row < h; ++row) {
        const std::uint8_t* yrow = y.data + row * y.row_stride;
        const std::uint8_t* vrow = v.data + (row / 2) * v.row_stride;
        const std::uint8_t* urow = u.data + (row / 2) * u.row_stride;
        std::uint8_t* out = rgba.data + row * rgba.row_stride;
        for (std::size_t col = 0; col < w; ++col)
            convert_pixel(yrow[col], vrow[col / 2], urow[col / 2], range,
                          out + col * 4);
    }
    return true;
}

} // namespace aoe2hd::graphics
