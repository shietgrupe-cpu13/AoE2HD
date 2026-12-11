#include "recomp/graphics/shader_translate.hpp"

#include <cstdint>
#include <string>

int main() {
    // Synthetic vs_2_0 program: mov oPos, v0; end.
    // These tokens are fixture data, not extracted from a game shader.
    constexpr std::uint8_t shader[] = {
        0x00, 0x02, 0xFE, 0xFF, // vertex shader 2.0
        0x01, 0x00, 0x00, 0x02, // mov, two following parameter tokens
        0x00, 0x00, 0x0F, 0xC0, // oPos.xyzw
        0x00, 0x00, 0xE4, 0x90, // v0 identity swizzle
        0xFF, 0xFF, 0x00, 0x00  // end
    };
    const auto result = recomp::graphics::translate_d3d_shader_glsles3(
        shader, static_cast<std::uint32_t>(sizeof(shader)));
    if (!result || result.glsl_es.find("#version 300 es") == std::string::npos) {
        return 1;
    }

    const auto empty = recomp::graphics::translate_d3d_shader_glsles3(nullptr, 0);
    if (empty || empty.errors.empty()) {
        return 2;
    }
    return 0;
}
