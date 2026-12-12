#include "recomp/graphics/shader_translate.hpp"

#include <cstdint>
#include <iostream>
#include <string>

int main() {
    // Synthetic vs_1_1 program: mov oPos, v0; end.
    // These tokens are fixture data, not extracted from a game shader.
    constexpr std::uint8_t shader[] = {
        0x01, 0x01, 0xFE, 0xFF, // vertex shader 1.1
        0x01, 0x00, 0x00, 0x00, // mov
        0x00, 0x00, 0x0F, 0xC0, // oPos.xyzw
        0x00, 0x00, 0xE4, 0x90, // v0 identity swizzle
        0xFF, 0xFF, 0x00, 0x00  // end
    };
    const auto result = recomp::graphics::translate_d3d_shader_glsles3(
        shader, static_cast<std::uint32_t>(sizeof(shader)));
    if (!result) {
        for (const auto& error : result.errors) std::cerr << error << '\n';
        std::cerr << result.glsl_es;
        return 1;
    }
    if (result.glsl_es.find("#version 300 es") == std::string::npos) {
        std::cerr << "GLSL ES 3 version directive missing:\n" << result.glsl_es;
        return 1;
    }

    const auto empty = recomp::graphics::translate_d3d_shader_glsles3(nullptr, 0);
    if (empty || empty.errors.empty()) {
        return 2;
    }
    return 0;
}
