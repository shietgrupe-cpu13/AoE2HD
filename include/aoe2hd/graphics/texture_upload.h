#pragma once
#include <GLES3/gl3.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Upload level 0 of the bound, allocated RGBA8 2D texture on the GL thread.
// Input is a pitched D3D9 surface. Palette is 256 RGBA8 entries for P8/A8P8.
// Scratch is non-overlapping caller storage, reusable across frames.
// Pass glPixelStorei from the same provider as the active GLES context.
// Requires a clean GL error state. No texture or unpack state is retained.
GLenum upload_d3d_surface(uint32_t format, unsigned width, unsigned height,
    const uint8_t *src, size_t bytes, size_t pitch,
    const uint8_t *palette, size_t palette_bytes,
    uint8_t *scratch, size_t capacity, PFNGLPIXELSTOREIPROC pixel_store);

#ifdef __cplusplus
}
#endif
