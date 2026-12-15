#include "musa-engine/render/renderer.hpp"

#include <cstddef>

#include "musa-engine/render/shader_source.hpp"

namespace musa::render {

namespace {

constexpr gl::GLuint kPosition = 0, kNormal = 1, kUv = 2, kColor = 3;

bool power_of_two(int v) { return v > 0 && (v & (v - 1)) == 0; }

}

Result<std::unique_ptr<Renderer>> Renderer::create(gl::GetProc get_proc) {
    std::unique_ptr<Renderer> renderer{new Renderer()};
    gl::Functions& g = renderer->gl_;
    if (!g.load(get_proc)) return failure("the graphics context lacks required OpenGL ES 2.0 functions");

    const std::uint8_t white[4] = {255, 255, 255, 255};
    g.GenTextures(1, &renderer->white_);
    g.BindTexture(gl::kTexture2d, renderer->white_);
    g.PixelStorei(gl::kUnpackAlignment, 1);
    g.TexImage2D(gl::kTexture2d, 0, gl::kRgba, 1, 1, 0, gl::kRgba, gl::kUnsignedByte, white);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, gl::kNearest);
    g.GenBuffers(1, &renderer->stream_vertices_);
    g.GenBuffers(1, &renderer->stream_indices_);

    return renderer;
}

Renderer::~Renderer() {
    if (!gl_.DeleteProgram) return;
    forget_content();
    for (auto& [id, program] : programs_) {
        if (program.id) gl_.DeleteProgram(program.id);
    }
    if (white_) gl_.DeleteTextures(1, &white_);
    gl_.DeleteBuffers(1, &stream_vertices_);
    gl_.DeleteBuffers(1, &stream_indices_);
}

std::vector<std::string> Renderer::take_errors() {
    std::vector<std::string> out;
    out.swap(errors_);
    return out;
}

Result<gl::GLuint> Renderer::compile(gl::GLenum type, const std::string& source) {
    const gl::GLuint shader = gl_.CreateShader(type);
    const char* text = source.c_str();
    gl_.ShaderSource(shader, 1, &text, nullptr);
    gl_.CompileShader(shader);
    gl::GLint ok = 0;
    gl_.GetShaderiv(shader, gl::kCompileStatus, &ok);
    if (ok) return shader;
    char log[1024] = {};
    gl_.GetShaderInfoLog(shader, sizeof log, nullptr, log);
    gl_.DeleteShader(shader);
    return failure(std::string{type == gl::kVertexShader ? "vertex shader: " : "fragment shader: "} + log);
}

Renderer::Program& Renderer::program_for(assets::ShaderId id, const assets::Library& library) {
    if (const auto found = programs_.find(id); found != programs_.end()) return found->second;
    Program& program = programs_[id];

    Result<assets::ShaderData> parts = id == 0 ? split_shader(default_shader()) : Result<assets::ShaderData>{failure("unknown shader")};
    if (id != 0) {
        if (const assets::ShaderData* data = library.shader(id)) parts = *data;
    }
    if (!parts) {
        program.failed = true;
        errors_.push_back(parts.error());
        return program;
    }
    auto vertex = compile(gl::kVertexShader, std::string{vertex_prefix()} + parts->vertex);
    auto fragment = compile(gl::kFragmentShader, std::string{fragment_prefix()} + parts->fragment);
    if (!vertex || !fragment) {
        if (vertex) gl_.DeleteShader(*vertex);
        if (fragment) gl_.DeleteShader(*fragment);
        program.failed = true;
        errors_.push_back("shader " + std::to_string(id) + ": " + (!vertex ? vertex.error() : fragment.error()));
        return program;
    }

    program.id = gl_.CreateProgram();
    gl_.AttachShader(program.id, *vertex);
    gl_.AttachShader(program.id, *fragment);
    gl_.BindAttribLocation(program.id, kPosition, "a_position");
    gl_.BindAttribLocation(program.id, kNormal, "a_normal");
    gl_.BindAttribLocation(program.id, kUv, "a_uv");
    gl_.BindAttribLocation(program.id, kColor, "a_color");
    gl_.LinkProgram(program.id);
    gl_.DeleteShader(*vertex);
    gl_.DeleteShader(*fragment);
    gl::GLint linked = 0;
    gl_.GetProgramiv(program.id, gl::kLinkStatus, &linked);
    if (!linked) {
        char log[1024] = {};
        gl_.GetProgramInfoLog(program.id, sizeof log, nullptr, log);
        errors_.push_back("shader " + std::to_string(id) + " link: " + log);
        gl_.DeleteProgram(program.id);
        program.id = 0;
        program.failed = true;
        return program;
    }
    const auto at = [&](const char* name) { return gl_.GetUniformLocation(program.id, name); };
    program.viewproj = at("u_viewproj");
    program.model = at("u_model");
    program.time = at("u_time");
    program.wind = at("u_wind");
    program.camera = at("u_camera");
    program.texture = at("u_texture");
    program.tint = at("u_tint");
    program.light_dir = at("u_light_dir");
    program.light_color = at("u_light_color");
    program.ambient = at("u_ambient");
    program.fog_color = at("u_fog_color");
    program.fog_range = at("u_fog_range");
    return program;
}

void Renderer::prepare(Program& program, const Scene& scene, const assets::ShaderData* shader, const math::Mat4& view_projection) {
    if (bound_program_ != program.id) {
        gl_.UseProgram(program.id);
        bound_program_ = program.id;
    }
    if (program.prepared_frame == frame_) return;
    program.prepared_frame = frame_;

    const float fog_range[2] = {scene.fog.start, scene.fog.end};
    const math::Vec3 toward_light = -scene.light.direction;
    gl_.UniformMatrix4fv(program.viewproj, 1, 0, view_projection.data());
    gl_.Uniform1f(program.time, scene.time);
    gl_.Uniform3fv(program.wind, 1, reinterpret_cast<const float*>(&scene.wind));
    gl_.Uniform3fv(program.camera, 1, reinterpret_cast<const float*>(&scene.camera.eye));
    gl_.Uniform3fv(program.light_dir, 1, reinterpret_cast<const float*>(&toward_light));
    gl_.Uniform3fv(program.light_color, 1, reinterpret_cast<const float*>(&scene.light.color));
    gl_.Uniform3fv(program.ambient, 1, reinterpret_cast<const float*>(&scene.light.ambient));
    gl_.Uniform3fv(program.fog_color, 1, reinterpret_cast<const float*>(&scene.fog.color));
    gl_.Uniform2fv(program.fog_range, 1, fog_range);
    gl_.Uniform1i(program.texture, 0);

    if (!shader) return;
    for (const auto& [name, value] : shader->params) {
        auto found = program.custom.find(name);
        if (found == program.custom.end()) found = program.custom.emplace(name, gl_.GetUniformLocation(program.id, name.c_str())).first;
        if (found->second < 0) continue;
        const float* v = value.values.data();
        switch (value.size) {
            case 1: gl_.Uniform1f(found->second, v[0]); break;
            case 2: gl_.Uniform2fv(found->second, 1, v); break;
            case 3: gl_.Uniform3fv(found->second, 1, v); break;
            default: gl_.Uniform4fv(found->second, 1, v); break;
        }
    }
}

void Renderer::forget_content() {
    for (auto& [id, mesh] : meshes_) {
        gl_.DeleteBuffers(1, &mesh.vertices);
        gl_.DeleteBuffers(1, &mesh.indices);
    }
    for (auto& [id, texture] : textures_) gl_.DeleteTextures(1, &texture);
    for (auto& [id, program] : programs_) {
        if (program.id) gl_.DeleteProgram(program.id);
    }
    meshes_.clear();
    textures_.clear();
    programs_.clear();
    bound_program_ = 0;
}

const Renderer::GpuMesh* Renderer::upload_mesh(assets::MeshId id, const assets::Library& library) {
    if (const auto found = meshes_.find(id); found != meshes_.end()) return &found->second;
    const assets::MeshData* data = library.mesh(id);
    if (!data) return nullptr;
    GpuMesh mesh;
    gl_.GenBuffers(1, &mesh.vertices);
    gl_.BindBuffer(gl::kArrayBuffer, mesh.vertices);
    gl_.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(data->vertices.size() * sizeof(assets::Vertex)), data->vertices.data(), gl::kStaticDraw);
    gl_.GenBuffers(1, &mesh.indices);
    gl_.BindBuffer(gl::kElementArrayBuffer, mesh.indices);
    gl_.BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(data->indices.size() * sizeof(std::uint16_t)), data->indices.data(), gl::kStaticDraw);
    mesh.count = static_cast<gl::GLsizei>(data->indices.size());
    return &meshes_.emplace(id, mesh).first->second;
}

gl::GLuint Renderer::upload_texture(assets::TextureId id, const assets::Library& library) {
    if (id == 0) return white_;
    if (const auto found = textures_.find(id); found != textures_.end()) return found->second;
    const assets::TextureData* data = library.texture(id);
    if (!data) return white_;
    gl::GLuint texture = 0;
    gl_.GenTextures(1, &texture);
    gl_.BindTexture(gl::kTexture2d, texture);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl::GLenum format = gl::kRgba, type = gl::kUnsignedByte;
    if (data->format == assets::PixelFormat::Rgb565) {
        format = gl::kRgb;
        type = gl::kUnsignedShort565;
    } else if (data->format == assets::PixelFormat::Rgba5551) {
        type = gl::kUnsignedShort5551;
    }
    gl_.TexImage2D(gl::kTexture2d, 0, static_cast<gl::GLint>(format), data->width, data->height, 0, format, type, data->bytes.data());
    const bool tiles = power_of_two(data->width) && power_of_two(data->height);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapS, tiles ? gl::kRepeat : gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapT, tiles ? gl::kRepeat : gl::kClampToEdge);
    textures_.emplace(id, texture);
    return texture;
}

void Renderer::bind_vertex_layout() {
    constexpr gl::GLsizei stride = sizeof(assets::Vertex);
    gl_.VertexAttribPointer(kPosition, 3, gl::kFloat, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, position)));
    gl_.VertexAttribPointer(kNormal, 4, gl::kByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, normal)));
    gl_.VertexAttribPointer(kUv, 2, gl::kFloat, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, uv)));
    gl_.VertexAttribPointer(kColor, 4, gl::kUnsignedByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, color)));
}

void Renderer::draw_pass(const Scene& scene, const assets::Library& library, const math::Mat4& view_projection, bool blended) {
    for (const DrawCommand& command : scene.commands) {
        if (command.blend != blended) continue;
        Program& program = program_for(command.shader, library);
        if (program.failed) continue;
        prepare(program, scene, library.shader(command.shader), view_projection);

        gl_.UniformMatrix4fv(program.model, 1, 0, command.model.data());
        gl_.Uniform4fv(program.tint, 1, reinterpret_cast<const float*>(&command.tint));
        gl_.BindTexture(gl::kTexture2d, upload_texture(command.texture, library));

        gl::GLsizei count = 0;
        if (command.transient) {
            if (command.transient > scene.transients.size()) continue;
            const assets::MeshData& data = scene.transients[command.transient - 1];
            if (data.indices.empty()) continue;
            gl_.BindBuffer(gl::kArrayBuffer, stream_vertices_);
            gl_.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(data.vertices.size() * sizeof(assets::Vertex)), data.vertices.data(), gl::kStreamDraw);
            gl_.BindBuffer(gl::kElementArrayBuffer, stream_indices_);
            gl_.BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(data.indices.size() * sizeof(std::uint16_t)), data.indices.data(), gl::kStreamDraw);
            count = static_cast<gl::GLsizei>(data.indices.size());
        } else {
            const GpuMesh* mesh = upload_mesh(command.mesh, library);
            if (!mesh) continue;
            gl_.BindBuffer(gl::kArrayBuffer, mesh->vertices);
            gl_.BindBuffer(gl::kElementArrayBuffer, mesh->indices);
            count = mesh->count;
        }
        bind_vertex_layout();
        gl_.DrawElements(gl::kTriangles, count, gl::kUnsignedShort, nullptr);
    }
}

void Renderer::render(const Scene& scene, const assets::Library& library, Target target) {
    ++frame_;
    if (library.uid() != library_uid_) {
        forget_content();
        library_uid_ = library.uid();
    }
    for (const assets::MeshId id : library.take_retired()) {
        if (const auto found = meshes_.find(id); found != meshes_.end()) {
            gl_.DeleteBuffers(1, &found->second.vertices);
            gl_.DeleteBuffers(1, &found->second.indices);
            meshes_.erase(found);
        }
    }

    gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
    gl_.Viewport(0, 0, target.width, target.height);
    gl_.ClearColor(scene.clear.x(), scene.clear.y(), scene.clear.z(), scene.clear.w());
    gl_.DepthMask(1);
    gl_.Clear(gl::kColorBufferBit | gl::kDepthBufferBit);
    gl_.Enable(gl::kDepthTest);
    gl_.DepthFunc(gl::kLessOrEqual);
    gl_.Disable(gl::kBlend);
    gl_.ActiveTexture(gl::kTexture0);
    for (gl::GLuint attribute : {kPosition, kNormal, kUv, kColor}) gl_.EnableVertexAttribArray(attribute);

    const CameraState& camera = scene.camera;
    const float aspect = target.height > 0 ? static_cast<float>(target.width) / static_cast<float>(target.height) : 1.0f;
    const math::Mat4 view_projection = math::Mat4::perspective(camera.fov_y, aspect, camera.near_plane, camera.far_plane) *
                                       math::Mat4::look_at(camera.eye, camera.target, camera.up);

    bound_program_ = 0;
    draw_pass(scene, library, view_projection, false);

    gl_.Enable(gl::kBlend);
    gl_.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl_.DepthMask(0);
    draw_pass(scene, library, view_projection, true);
    gl_.DepthMask(1);
    gl_.Disable(gl::kBlend);
}

}
