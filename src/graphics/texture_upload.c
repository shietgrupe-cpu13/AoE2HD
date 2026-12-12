#include "aoe2hd/graphics/texture_upload.h"
#include "d3d9_internal.h"
#include <limits.h>

GLenum upload_d3d_surface(uint32_t id, unsigned w, unsigned h,
    const uint8_t *src, size_t bytes, size_t pitch,
    const uint8_t *palette, size_t palette_bytes,
    uint8_t *scratch, size_t capacity, PFNGLPIXELSTOREIPROC pixel_store) {
    if (!src || !scratch || !pixel_store || !w || !h || w > INT_MAX || h > INT_MAX ||
        w > capacity / 4 / h) return GL_INVALID_VALUE;
    const bool indexed = id == 40 || id == 41;
    const D3dFormat *fmt = d3d_format(id);
    if (indexed && (!palette || palette_bytes < 1024)) return GL_INVALID_VALUE;
    if (!indexed && !d3d_texture_format(fmt)) return GL_INVALID_ENUM;
    const size_t block = indexed ? 1 : fmt->block;
    const size_t step = indexed ? (id == 40 ? 2 : 1) : fmt->bytes;
    const size_t columns = (w + block - 1) / block;
    const size_t rows = (h + block - 1) / block;
    if (columns > bytes / step) return GL_INVALID_VALUE;
    const size_t row = columns * step;
    if (pitch < row || rows - 1 > (bytes - row) / pitch) return GL_INVALID_VALUE;
    for (size_t i = 0; i < rows; ++i) {
        const uint8_t *in = src + i * pitch;
        uint8_t *out = scratch + i * block * w * 4;
        if (indexed) {
            for (unsigned x=0; x<w; ++x, in+=step, out+=4) {
                memcpy(out, palette + 4 * in[0], 4);
                if (id == 40) out[3] = in[1];
            }
        } else {
            const unsigned remaining = h - i * block;
            d3d_decode(fmt, in, w, remaining < block ? remaining : block, out);
        }
    }

    const GLenum keys[] = { GL_UNPACK_ALIGNMENT, GL_UNPACK_ROW_LENGTH,
                            GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS };
    const GLint desired[] = {4,0,0,0};
    GLint old[4], pbo;
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
    for (unsigned i=0; i<4; ++i) glGetIntegerv(keys[i], &old[i]);
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) return error;
    if (pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (unsigned i=0; i<4; ++i)
        if (old[i] != desired[i]) pixel_store(keys[i], desired[i]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, scratch);
    for (unsigned i=0; i<4; ++i)
        if (old[i] != desired[i]) pixel_store(keys[i], old[i]);
    if (pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
    return glGetError();
}
