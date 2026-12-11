#pragma once

#include <cstddef>
#include <cstdint>

namespace aoe2hd::graphics {

struct Yv12PlaneView {
    const std::uint8_t* data;
    std::size_t size_bytes;
    std::size_t row_stride;
};

struct Rgba8View {
    std::uint8_t* data;
    std::size_t size_bytes;
    std::size_t row_stride;
};

enum class YuvRange : std::uint8_t {
    limited,
    full,
};

// Convert separate Y, V, U 4:2:0 planes into tightly packed RGBA pixels.
// Each plane may have row padding. Chroma dimensions round up for odd sizes.
// Returns false for null pointers, zero dimensions, insufficient strides, or
// buffers too small for their declared layouts. The caller selects range
// explicitly; this routine applies the BT.601 matrix.
bool yv12_to_rgba8(std::uint32_t width, std::uint32_t height,
                   Yv12PlaneView y, Yv12PlaneView v, Yv12PlaneView u,
                   Rgba8View rgba, YuvRange range) noexcept;

} // namespace aoe2hd::graphics
