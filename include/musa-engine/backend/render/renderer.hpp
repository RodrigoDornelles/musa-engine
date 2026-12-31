#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "musa-engine/common/result/result.hpp"
#include "musa-engine/backend/render/ctx/gl.hpp"
#include "musa-engine/backend/render/scene/scene.hpp"

namespace musa::render {

struct Target {
    unsigned framebuffer = 0;
    int width = 0;
    int height = 0;
    enum class Filter { Bilinear, Nearest } filter = Filter::Bilinear;
};

class Renderer {
public:
    static Result<std::unique_ptr<Renderer>> create(gl::GetProc get_proc);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void render(const Scene& scene, const assets::Library& library, Target target);
    std::vector<std::string> take_errors();
    bool capture_ppm(const char* path, int width, int height);
    const std::string& framebuffer_format() const { return format_; }
    std::uint64_t last_triangles() const { return triangles_; }
    std::uint32_t last_draws() const { return draws_; }
    std::uint64_t last_static_vertices() const { return static_vertices_; }
    std::uint64_t last_streamed_vertices() const { return streamed_vertices_; }
    std::uint64_t last_streamed_bytes() const { return streamed_bytes_; }

private:
    struct GpuMesh {
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        gl::GLsizei count = 0;
        gl::GLsizei vertex_count = 0;
    };

    struct Program {
        gl::GLuint id = 0;
        bool failed = false;
        std::uint64_t prepared_frame = 0;
        gl::GLint viewproj = -1, model = -1, time = -1, wind = -1, camera = -1, terrain = -1, terrain_c = -1;
        gl::GLint flip = -1, specular = -1, matcap = -1, matcap_on = -1, right = -1, above = -1, texture = -1, tint = -1, light_dir = -1, light_color = -1, ambient = -1, ground = -1, fog_color = -1, fog_range = -1;
        std::unordered_map<std::string, gl::GLint> custom;
    };

    struct GpuTexture {
        gl::GLuint id = 0;
        std::size_t applied = 0;
        std::uint32_t revision = 0;
        std::vector<std::uint8_t> shown;
    };

    Renderer() = default;

    Program& program_for(assets::ShaderId id, const assets::Library& library);
    Result<gl::GLuint> compile(gl::GLenum type, const std::string& source);
    void prepare(Program& program, const Scene& scene, const assets::ShaderData* shader, const math::Mat4& view_projection);
    void draw_pass(const Scene& scene, const assets::Library& library, const math::Mat4& view_projection, bool blended);
    void forget_content();
    const GpuMesh* upload_mesh(assets::MeshId id, const assets::Library& library);
    gl::GLuint upload_texture(assets::TextureId id, const assets::Library& library);
    void bind_vertex_layout();
    void refresh_texture(GpuTexture& texture, const assets::TextureData& data);

    gl::Functions gl_;
    gl::GLuint white_ = 0;
    gl::GLuint black_ = 0;
    gl::GLuint bound_matcap_ = 0;
    gl::GLuint stream_vertices_ = 0;
    gl::GLuint stream_indices_ = 0;
    std::string format_;
    gl::GLuint host_texture_ = 0;
    int host_filter_ = -1;
    std::uint64_t frame_ = 0;
    std::uint64_t triangles_ = 0;
    std::uint32_t draws_ = 0;
    std::uint64_t static_vertices_ = 0;
    std::uint64_t streamed_vertices_ = 0;
    std::uint64_t streamed_bytes_ = 0;
    std::uint64_t library_uid_ = 0;
    gl::GLuint bound_program_ = 0;
    gl::GLuint bound_texture_ = 0;
    std::vector<std::uint32_t> order_;
    std::vector<std::string> errors_;
    std::unordered_map<assets::ShaderId, Program> programs_;
    std::unordered_map<assets::MeshId, GpuMesh> meshes_;
    std::unordered_map<assets::TextureId, GpuTexture> textures_;
};

}
