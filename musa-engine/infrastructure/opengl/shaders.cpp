#include "musa-engine/infrastructure/opengl/shaders.hpp"

#include "musa_shaders.hpp"

namespace musa::graphics {

namespace {

std::string text(const unsigned char* bytes, unsigned size) { return {reinterpret_cast<const char*>(bytes), size}; }

#define MUSA_SHADER(name) text(name, name##_size)

}

std::string vertex_prefix() { return MUSA_SHADER(prefix_vert); }

std::string fragment_prefix() { return MUSA_SHADER(prefix_frag); }

std::string lighting_prefix() { return MUSA_SHADER(lighting_vert); }

std::string fragment_minimal_prefix() { return MUSA_SHADER(minimal_frag); }

assets::ShaderData builtin_shader(assets::ShaderId id) {
    switch (id) {
        case assets::kShaderCutout: return {MUSA_SHADER(foliage_vert), MUSA_SHADER(cutout_frag), {}};
        case assets::kShaderShadow: return {MUSA_SHADER(shadow_vert), MUSA_SHADER(flat_frag), {}};
        case assets::kShaderBillboard: return {MUSA_SHADER(billboard_vert), MUSA_SHADER(cutout_frag), {}};
        case assets::kShaderBatchBillboard: return {MUSA_SHADER(batch_vert), MUSA_SHADER(opaque_frag), {}};
        case assets::kShaderText: return {MUSA_SHADER(hud_vert), MUSA_SHADER(text_frag), {}};
        case assets::kShaderHud: return {MUSA_SHADER(hud_vert), MUSA_SHADER(flat_frag), {}};
        case assets::kShaderGloss: return {MUSA_SHADER(gloss_vert), MUSA_SHADER(gloss_frag), {}};
        case assets::kShaderFlat: return {MUSA_SHADER(lit_vert), MUSA_SHADER(flat_frag), {}};
        case assets::kShaderGround: return {MUSA_SHADER(ground_vert), MUSA_SHADER(ground_frag), {}};
        case assets::kShaderTerrain: return {MUSA_SHADER(terrain_vert), MUSA_SHADER(opaque_frag), {}};
        default: return {MUSA_SHADER(lit_vert), MUSA_SHADER(opaque_frag), {}};
    }
}

}
