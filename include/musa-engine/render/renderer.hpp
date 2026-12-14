#pragma once

#include <memory>
#include <unordered_map>

#include "musa-engine/core/result.hpp"
#include "musa-engine/render/gl.hpp"
#include "musa-engine/render/scene.hpp"

namespace musa::render {

struct Target {
    unsigned framebuffer = 0;
    int width = 0;
    int height = 0;
};

class Renderer {
public:
    static Result<std::unique_ptr<Renderer>> create(gl::GetProc get_proc);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void render(const Scene& scene, const assets::Library& library, Target target);

private:
    struct GpuMesh {
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        gl::GLsizei count = 0;
    };

    Renderer() = default;

    Result<void> build_program();
    void forget_content();
    const GpuMesh* upload_mesh(assets::MeshId id, const assets::Library& library);
    gl::GLuint upload_texture(assets::TextureId id, const assets::Library& library);

    gl::Functions gl_;
    gl::GLuint program_ = 0;
    gl::GLuint white_ = 0;
    gl::GLint mvp_ = -1, model_ = -1, tint_ = -1, light_dir_ = -1, light_color_ = -1, ambient_ = -1, sampler_ = -1, fog_color_ = -1, fog_range_ = -1;
    std::uint64_t library_uid_ = 0;
    std::unordered_map<assets::MeshId, GpuMesh> meshes_;
    std::unordered_map<assets::TextureId, gl::GLuint> textures_;
};

}
