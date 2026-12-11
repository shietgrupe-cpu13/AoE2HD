#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace recomp::graphics {

struct ShaderTranslation {
    std::string glsl_es;
    std::vector<std::string> errors;

    explicit operator bool() const noexcept { return !glsl_es.empty() && errors.empty(); }
};

// Translate a Direct3D shader token stream to GLSL ES 3.0 source. The caller
// retains ownership of bytecode; no OpenGL context or driver is required here.
ShaderTranslation translate_d3d_shader_glsles3(const std::uint8_t* bytecode,
                                                std::uint32_t byte_count);

} // namespace recomp::graphics
