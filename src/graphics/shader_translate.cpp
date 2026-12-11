#include "recomp/graphics/shader_translate.hpp"

#include <mojoshader.h>

namespace recomp::graphics {

ShaderTranslation translate_d3d_shader_glsles3(const std::uint8_t* bytecode,
                                                std::uint32_t byte_count) {
    ShaderTranslation result;
    if (bytecode == nullptr || byte_count == 0) {
        result.errors.emplace_back("empty shader bytecode");
        return result;
    }

    const auto* parsed = MOJOSHADER_parse(MOJOSHADER_PROFILE_GLSLES3, nullptr,
                                           bytecode, byte_count, nullptr, 0,
                                           nullptr, 0, nullptr, nullptr, nullptr);
    if (parsed == nullptr) {
        result.errors.emplace_back("MojoShader returned no parse result");
        return result;
    }
    for (int i = 0; i < parsed->error_count; ++i) {
        const auto& error = parsed->errors[i];
        result.errors.emplace_back(error.error != nullptr ? error.error : "unknown shader translation error");
    }
    if (parsed->output != nullptr && parsed->output_len > 0) {
        result.glsl_es.assign(parsed->output, static_cast<std::size_t>(parsed->output_len));
    } else if (result.errors.empty()) {
        result.errors.emplace_back("shader translation produced no source");
    }
    MOJOSHADER_freeParseData(parsed);
    return result;
}

} // namespace recomp::graphics
