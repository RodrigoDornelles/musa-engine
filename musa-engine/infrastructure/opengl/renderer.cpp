#include "musa-engine/infrastructure/opengl/renderer.hpp"

#include <algorithm>
#include <cstdio>
#include <cstddef>

#include "musa-engine/infrastructure/opengl/shaders.hpp"

namespace musa::graphics {

namespace {

constexpr gl::GLuint kPosition = 0, kNormal = 1, kUv = 2, kColor = 3;

bool power_of_two(int v) { return v > 0 && (v & (v - 1)) == 0; }

}

Result<std::unique_ptr<Renderer>> Renderer::create(gl::GetProc get_proc) {
    std::unique_ptr<Renderer> renderer{new Renderer()};
    gl::Functions& g = renderer->gl_;
    std::string missing;
    if (!g.load(get_proc, missing)) return failure("the graphics context lacks OpenGL ES 2.0 functions:" + missing);

    const std::uint8_t white[4] = {255, 255, 255, 255};
    g.GenTextures(1, &renderer->white_);
    g.BindTexture(gl::kTexture2d, renderer->white_);
    g.PixelStorei(gl::kUnpackAlignment, 1);
    g.TexImage2D(gl::kTexture2d, 0, gl::kRgba, 1, 1, 0, gl::kRgba, gl::kUnsignedByte, white);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, gl::kNearest);
    const std::uint8_t black[4] = {0, 0, 0, 255};
    g.GenTextures(1, &renderer->black_);
    g.BindTexture(gl::kTexture2d, renderer->black_);
    g.TexImage2D(gl::kTexture2d, 0, gl::kRgba, 1, 1, 0, gl::kRgba, gl::kUnsignedByte, black);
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
    if (black_) gl_.DeleteTextures(1, &black_);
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
    if (id != 0 && id < assets::kShaderBuiltinFirst && !library.shader(id)) {
        static Program pending;
        pending.failed = true;
        return pending;
    }
    Program& program = programs_[id];

    const bool builtin = id == 0 || id >= assets::kShaderBuiltinFirst;
    Result<assets::ShaderData> parts = failure("unknown shader");
    if (builtin) {
        parts = builtin_shader(id);
    } else if (const assets::ShaderData* data = library.shader(id)) {
        parts = *data;
    }
    if (!parts) {
        program.failed = true;
        errors_.push_back(parts.error());
        return program;
    }
    auto vertex = compile(gl::kVertexShader, vertex_prefix() + (builtin ? lighting_prefix() : std::string{}) + parts->vertex);
    auto fragment = compile(gl::kFragmentShader, (builtin ? fragment_minimal_prefix() : fragment_prefix()) + parts->fragment);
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
    gl_.BindAttribLocation(program.id, kUv, "a_uv16");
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
    program.terrain = at("u_terrain");
    program.terrain_c = at("u_terrain_c");
    program.texture = at("u_texture");
    program.tint = at("u_tint");
    program.flip = at("u_flip");
    program.specular = at("u_specular");
    program.matcap = at("u_matcap");
    program.matcap_on = at("u_matcap_on");
    program.right = at("u_right");
    program.above = at("u_above");
    program.light_dir = at("u_light_dir");
    program.light_color = at("u_light_color");
    program.ambient = at("u_ambient");
    program.ground = at("u_ground");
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
    const float terrain[4] = {scene.terrain.amplitude, scene.terrain.frequency, scene.terrain.phase_a, scene.terrain.phase_b};
    gl_.Uniform4fv(program.terrain, 1, terrain);
    gl_.Uniform1f(program.terrain_c, scene.terrain.phase_c);
    gl_.Uniform3fv(program.wind, 1, reinterpret_cast<const float*>(&scene.wind));
    gl_.Uniform3fv(program.camera, 1, reinterpret_cast<const float*>(&scene.camera.eye));
    gl_.Uniform3fv(program.light_dir, 1, reinterpret_cast<const float*>(&toward_light));
    gl_.Uniform3fv(program.light_color, 1, reinterpret_cast<const float*>(&scene.light.color));
    gl_.Uniform3fv(program.ambient, 1, reinterpret_cast<const float*>(&scene.light.ambient));
    gl_.Uniform3fv(program.ground, 1, reinterpret_cast<const float*>(&scene.light.ground));
    gl_.Uniform3fv(program.fog_color, 1, reinterpret_cast<const float*>(&scene.fog.color));
    gl_.Uniform2fv(program.fog_range, 1, fog_range);
    gl_.Uniform1i(program.texture, 0);
    if (program.matcap >= 0) gl_.Uniform1i(program.matcap, 1);
    if (program.right >= 0) {
        const math::Vec3 forward = math::normalized(scene.camera.target - scene.camera.eye);
        const math::Vec3 side = math::normalized(math::cross(forward, scene.camera.up));
        const math::Vec3 above = math::cross(side, forward);
        gl_.Uniform3fv(program.right, 1, reinterpret_cast<const float*>(&side));
        gl_.Uniform3fv(program.above, 1, reinterpret_cast<const float*>(&above));
    }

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
    for (auto& [id, texture] : textures_) gl_.DeleteTextures(1, &texture.id);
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
    mesh.vertex_count = static_cast<gl::GLsizei>(data->vertices.size());
    return &meshes_.emplace(id, mesh).first->second;
}

gl::GLuint Renderer::upload_texture(assets::TextureId id, const assets::Library& library) {
    if (id == 0) return white_;
    const auto found = textures_.find(id);
    const assets::TextureData* data = library.texture(id);
    if (found != textures_.end()) {
        if (data && (data->format == assets::PixelFormat::Alpha8 || data->revision != found->second.revision)) refresh_texture(found->second, *data);
        return found->second.id;
    }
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
    } else if (data->format == assets::PixelFormat::Alpha8) {
        format = gl::kAlpha;
    }
    gl_.TexImage2D(gl::kTexture2d, 0, static_cast<gl::GLint>(format), data->width, data->height, 0, format, type, data->bytes.data());
    const bool tiles = power_of_two(data->width) && power_of_two(data->height);
    const bool mipmapped = data->mipmap && tiles;
    if (mipmapped) gl_.GenerateMipmap(gl::kTexture2d);
    const gl::GLint wrap = tiles && !data->clamp ? gl::kRepeat : gl::kClampToEdge;
    const auto filter = static_cast<gl::GLint>(data->smooth ? gl::kLinear : gl::kNearest);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, mipmapped ? static_cast<gl::GLint>(gl::kLinearMipmapNearest) : filter);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, filter);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapS, wrap);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapT, wrap);
    textures_.emplace(id, GpuTexture{texture, data->updates.size(), data->revision, data->revision ? data->bytes : std::vector<std::uint8_t>{}});
    bound_texture_ = texture;
    return texture;
}

void Renderer::refresh_texture(GpuTexture& texture, const assets::TextureData& data) {
    if (data.revision) {
        texture.revision = data.revision;
        if (texture.shown == data.bytes) return;
        texture.shown = data.bytes;
        gl_.BindTexture(gl::kTexture2d, texture.id);
        bound_texture_ = texture.id;
        gl_.PixelStorei(gl::kUnpackAlignment, 1);
        gl_.TexSubImage2D(gl::kTexture2d, 0, 0, 0, data.width, data.height, gl::kRgb, gl::kUnsignedShort565, data.bytes.data());
        if (data.mipmap) gl_.GenerateMipmap(gl::kTexture2d);
        return;
    }
    if (texture.applied >= data.updates.size()) return;
    int top = data.height, bottom = 0;
    for (std::size_t i = texture.applied; i < data.updates.size(); ++i) {
        top = std::min(top, data.updates[i].top);
        bottom = std::max(bottom, data.updates[i].top + data.updates[i].rows);
    }
    texture.applied = data.updates.size();
    gl_.BindTexture(gl::kTexture2d, texture.id);
    bound_texture_ = texture.id;
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl_.TexSubImage2D(gl::kTexture2d, 0, 0, top, data.width, bottom - top, gl::kAlpha, gl::kUnsignedByte,
                      data.bytes.data() + static_cast<std::size_t>(top) * static_cast<std::size_t>(data.width));
}

void Renderer::bind_vertex_layout() {
    constexpr gl::GLsizei stride = sizeof(assets::Vertex);
    gl_.VertexAttribPointer(kPosition, 3, gl::kFloat, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, position)));
    gl_.VertexAttribPointer(kNormal, 4, gl::kByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, normal)));
    gl_.VertexAttribPointer(kUv, 2, gl::kShort, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, uv)));
    gl_.VertexAttribPointer(kColor, 4, gl::kUnsignedByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, color)));
}

void Renderer::draw_pass(const Scene& scene, const assets::Library& library, const math::Mat4& view_projection, bool blended) {
    order_.clear();
    for (std::uint32_t i = 0; i < scene.commands.size(); ++i) {
        if (scene.commands[i].blend == blended) order_.push_back(i);
    }
    if (!blended) {
        const math::Vec3 eye = scene.camera.eye;
        const auto key = [&](const DrawCommand& command) {
            const bool tested = command.shader == assets::kShaderCutout || command.shader == assets::kShaderBillboard || command.shader == assets::kShaderHud;
            const float* m = command.model.data();
            const float dx = m[12] - eye.x(), dy = m[13] - eye.y(), dz = m[14] - eye.z();
            const float distance = command.distance >= 0.0f ? command.distance : dx * dx + dy * dy + dz * dz;
            return std::pair{tested, distance};
        };
        std::stable_sort(order_.begin(), order_.end(), [&](std::uint32_t a, std::uint32_t b) { return key(scene.commands[a]) < key(scene.commands[b]); });
    }

    assets::MeshId last_mesh = 0;
    for (const std::uint32_t index : order_) {
        const DrawCommand& command = scene.commands[index];
        const bool gloss = command.shader == 0 && (command.specular > 0.0f || command.matcap != 0);
        const assets::ShaderId shader = gloss ? assets::kShaderGloss : command.shader == 0 && command.texture == 0 && !command.transient ? assets::kShaderFlat : command.shader;
        Program& program = program_for(shader, library);
        if (program.failed) continue;
        prepare(program, scene, library.shader(shader), view_projection);

        gl_.UniformMatrix4fv(program.model, 1, 0, command.model.data());
        gl_.Uniform4fv(program.tint, 1, reinterpret_cast<const float*>(&command.tint));
        if (program.flip >= 0) gl_.Uniform1f(program.flip, command.mirrored ? 1.0f : 0.0f);
        if (gloss) {
            gl_.Uniform1f(program.specular, command.specular);
            gl_.Uniform1f(program.matcap_on, command.matcap ? 1.0f : 0.0f);
            gl_.ActiveTexture(gl::kTexture1);
            const gl::GLuint matcap = command.matcap ? upload_texture(command.matcap, library) : black_;
            if (matcap != bound_matcap_ || command.matcap) {
                gl_.BindTexture(gl::kTexture2d, matcap);
                bound_matcap_ = matcap;
            }
            gl_.ActiveTexture(gl::kTexture0);
            bound_texture_ = 0;
        }
        const gl::GLuint texture = upload_texture(command.texture, library);
        if (texture != bound_texture_) {
            gl_.BindTexture(gl::kTexture2d, texture);
            bound_texture_ = texture;
        }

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
            stats_.streamed_vertices += data.vertices.size();
            stats_.streamed_bytes += data.vertices.size() * sizeof(assets::Vertex) + data.indices.size() * sizeof(std::uint16_t);
            bind_vertex_layout();
            last_mesh = 0;
        } else {
            const GpuMesh* mesh = upload_mesh(command.mesh, library);
            if (!mesh) continue;
            if (command.mesh != last_mesh) {
                gl_.BindBuffer(gl::kArrayBuffer, mesh->vertices);
                gl_.BindBuffer(gl::kElementArrayBuffer, mesh->indices);
                bind_vertex_layout();
                last_mesh = command.mesh;
            }
            count = mesh->count;
            stats_.static_vertices += static_cast<std::uint64_t>(mesh->vertex_count);
        }
        gl_.DrawElements(gl::kTriangles, count, gl::kUnsignedShort, nullptr);
        stats_.triangles += static_cast<std::uint64_t>(count) / 3;
        ++stats_.draws;
    }
}

bool Renderer::capture_ppm(const char* path, int width, int height) {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    gl_.ReadPixels(0, 0, width, height, gl::kRgba, gl::kUnsignedByte, pixels.data());
    std::FILE* file = std::fopen(path, "wb");
    if (!file) return false;
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    std::vector<std::uint8_t> row(static_cast<std::size_t>(width) * 3);
    for (int y = height - 1; y >= 0; --y) {
        const std::uint8_t* source = pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 4;
        for (int x = 0; x < width; ++x) {
            row[static_cast<std::size_t>(x) * 3] = source[x * 4];
            row[static_cast<std::size_t>(x) * 3 + 1] = source[x * 4 + 1];
            row[static_cast<std::size_t>(x) * 3 + 2] = source[x * 4 + 2];
        }
        std::fwrite(row.data(), 1, row.size(), file);
    }
    std::fclose(file);
    std::size_t transparent = 0;
    for (std::size_t i = 3; i < pixels.size(); i += 4) transparent += pixels[i] != 255;
    std::fprintf(stderr, "capture: %zu of %zu pixels with alpha below 255\n", transparent, pixels.size() / 4);
    return true;
}

void Renderer::render(const Scene& scene, const assets::Library& library, Target target) {
    ++frame_;
    stats_.triangles = 0;
    stats_.draws = 0;
    stats_.static_vertices = 0;
    stats_.streamed_vertices = 0;
    stats_.streamed_bytes = 0;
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

    if (format_.empty() && frame_ >= 2) {
        gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
        gl::GLint r = 0, g = 0, b = 0, a = 0, d = 0;
        gl_.GetIntegerv(gl::kRedBits, &r);
        gl_.GetIntegerv(gl::kGreenBits, &g);
        gl_.GetIntegerv(gl::kBlueBits, &b);
        gl_.GetIntegerv(gl::kAlphaBits, &a);
        gl_.GetIntegerv(gl::kDepthBits, &d);
        gl::GLint kind = 0, name = 0;
        gl_.GetFramebufferAttachmentParameteriv(gl::kFramebuffer, gl::kColorAttachment0, gl::kAttachmentObjectType, &kind);
        gl_.GetFramebufferAttachmentParameteriv(gl::kFramebuffer, gl::kColorAttachment0, gl::kAttachmentObjectName, &name);
        if (kind == static_cast<gl::GLint>(gl::kTextureObject)) host_texture_ = static_cast<gl::GLuint>(name);
        format_ = std::string{host_texture_ ? "host texture " : "host renderbuffer "} + std::to_string(name) + ", host framebuffer bits r" + std::to_string(r) + " g" + std::to_string(g) + " b" + std::to_string(b) + " a" + std::to_string(a) + " depth" + std::to_string(d);
    }
    if (host_texture_) {
        const int wanted = target.filter == Target::Filter::Nearest ? 0 : 1;
        if (host_filter_ != wanted) {
            const auto mode = static_cast<gl::GLint>(wanted ? gl::kLinear : gl::kNearest);
            gl_.BindTexture(gl::kTexture2d, host_texture_);
            gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, mode);
            gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, mode);
            host_filter_ = wanted;
            bound_texture_ = 0;
        }
    }
    gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
    gl_.Viewport(0, 0, target.width, target.height);
    gl_.ClearColor(scene.clear.x(), scene.clear.y(), scene.clear.z(), scene.clear.w());
    gl_.DepthMask(1);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.Clear(gl::kColorBufferBit | gl::kDepthBufferBit);
    gl_.ColorMask(1, 1, 1, 0);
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
    bound_texture_ = 0;
    bound_matcap_ = 0;
    draw_pass(scene, library, view_projection, false);

    gl_.Enable(gl::kBlend);
    gl_.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl_.DepthMask(0);
    draw_pass(scene, library, view_projection, true);
    gl_.DepthMask(1);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.Disable(gl::kBlend);
}

}
