#include "musa-engine/render/renderer.hpp"

#include <string>
#include <vector>

namespace musa::render {

namespace {

constexpr gl::GLuint kPosition = 0, kNormal = 1, kUv = 2, kColor = 3;

constexpr const char* kVertexShader = R"glsl(
#ifdef GL_ES
precision mediump float;
#endif
attribute vec3 a_position;
attribute vec4 a_normal;
attribute vec2 a_uv;
attribute vec4 a_color;
uniform mat4 u_mvp;
uniform mat4 u_model;
varying vec3 v_normal;
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    v_normal = (u_model * vec4(a_normal.xyz, 0.0)).xyz;
    v_uv = a_uv;
    v_color = a_color;
    gl_Position = u_mvp * vec4(a_position, 1.0);
    v_depth = gl_Position.w;
}
)glsl";

constexpr const char* kFragmentShader = R"glsl(
#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D u_texture;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform vec3 u_ambient;
uniform vec4 u_tint;
uniform vec3 u_fog_color;
uniform vec2 u_fog_range;
varying vec3 v_normal;
varying vec2 v_uv;
varying vec4 v_color;
varying float v_depth;
void main() {
    float diffuse = abs(dot(normalize(v_normal), u_light_dir));
    vec4 base = texture2D(u_texture, v_uv) * v_color * u_tint;
    vec3 lit = base.rgb * (u_ambient + u_light_color * diffuse);
    float fog = clamp((v_depth - u_fog_range.x) / (u_fog_range.y - u_fog_range.x), 0.0, 1.0);
    gl_FragColor = vec4(mix(lit, u_fog_color, fog), base.a);
}
)glsl";

bool power_of_two(int v) { return v > 0 && (v & (v - 1)) == 0; }

}

Result<std::unique_ptr<Renderer>> Renderer::create(gl::GetProc get_proc) {
    std::unique_ptr<Renderer> renderer{new Renderer()};
    if (!renderer->gl_.load(get_proc)) return failure("the graphics context lacks required OpenGL ES 2.0 functions");
    if (auto ok = renderer->build_program(); !ok) return std::unexpected{ok.error()};

    gl::Functions& g = renderer->gl_;
    const std::uint8_t white[4] = {255, 255, 255, 255};
    g.GenTextures(1, &renderer->white_);
    g.BindTexture(gl::kTexture2d, renderer->white_);
    g.PixelStorei(gl::kUnpackAlignment, 1);
    g.TexImage2D(gl::kTexture2d, 0, gl::kRgba, 1, 1, 0, gl::kRgba, gl::kUnsignedByte, white);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, gl::kNearest);
    g.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, gl::kNearest);
    return renderer;
}

Renderer::~Renderer() {
    if (!gl_.DeleteProgram) return;
    forget_content();
    if (white_) gl_.DeleteTextures(1, &white_);
    if (program_) gl_.DeleteProgram(program_);
}

Result<void> Renderer::build_program() {
    const auto compile = [this](gl::GLenum type, const char* source) -> Result<gl::GLuint> {
        const gl::GLuint shader = gl_.CreateShader(type);
        gl_.ShaderSource(shader, 1, &source, nullptr);
        gl_.CompileShader(shader);
        gl::GLint ok = 0;
        gl_.GetShaderiv(shader, gl::kCompileStatus, &ok);
        if (ok) return shader;
        char log[512] = {};
        gl_.GetShaderInfoLog(shader, sizeof log, nullptr, log);
        gl_.DeleteShader(shader);
        return failure(std::string{"shader: "} + log);
    };
    auto vertex = compile(gl::kVertexShader, kVertexShader);
    if (!vertex) return std::unexpected{vertex.error()};
    auto fragment = compile(gl::kFragmentShader, kFragmentShader);
    if (!fragment) return std::unexpected{fragment.error()};

    program_ = gl_.CreateProgram();
    gl_.AttachShader(program_, *vertex);
    gl_.AttachShader(program_, *fragment);
    gl_.BindAttribLocation(program_, kPosition, "a_position");
    gl_.BindAttribLocation(program_, kNormal, "a_normal");
    gl_.BindAttribLocation(program_, kUv, "a_uv");
    gl_.BindAttribLocation(program_, kColor, "a_color");
    gl_.LinkProgram(program_);
    gl_.DeleteShader(*vertex);
    gl_.DeleteShader(*fragment);
    gl::GLint linked = 0;
    gl_.GetProgramiv(program_, gl::kLinkStatus, &linked);
    if (!linked) {
        char log[512] = {};
        gl_.GetProgramInfoLog(program_, sizeof log, nullptr, log);
        return failure(std::string{"program: "} + log);
    }
    mvp_ = gl_.GetUniformLocation(program_, "u_mvp");
    model_ = gl_.GetUniformLocation(program_, "u_model");
    tint_ = gl_.GetUniformLocation(program_, "u_tint");
    light_dir_ = gl_.GetUniformLocation(program_, "u_light_dir");
    light_color_ = gl_.GetUniformLocation(program_, "u_light_color");
    ambient_ = gl_.GetUniformLocation(program_, "u_ambient");
    sampler_ = gl_.GetUniformLocation(program_, "u_texture");
    fog_color_ = gl_.GetUniformLocation(program_, "u_fog_color");
    fog_range_ = gl_.GetUniformLocation(program_, "u_fog_range");
    return {};
}

void Renderer::forget_content() {
    for (auto& [id, mesh] : meshes_) {
        gl_.DeleteBuffers(1, &mesh.vertices);
        gl_.DeleteBuffers(1, &mesh.indices);
    }
    for (auto& [id, texture] : textures_) gl_.DeleteTextures(1, &texture);
    meshes_.clear();
    textures_.clear();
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

void Renderer::render(const Scene& scene, const assets::Library& library, Target target) {
    if (library.uid() != library_uid_) {
        forget_content();
        library_uid_ = library.uid();
    }

    gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
    gl_.Viewport(0, 0, target.width, target.height);
    gl_.ClearColor(scene.clear.x(), scene.clear.y(), scene.clear.z(), scene.clear.w());
    gl_.Clear(gl::kColorBufferBit | gl::kDepthBufferBit);
    gl_.Enable(gl::kDepthTest);
    gl_.DepthFunc(gl::kLessOrEqual);

    const CameraState& camera = scene.camera;
    const float aspect = target.height > 0 ? static_cast<float>(target.width) / static_cast<float>(target.height) : 1.0f;
    const math::Mat4 view_projection = math::Mat4::perspective(camera.fov_y, aspect, camera.near_plane, camera.far_plane) *
                                       math::Mat4::look_at(camera.eye, camera.target, camera.up);

    gl_.UseProgram(program_);
    const math::Vec3 toward_light = -scene.light.direction;
    gl_.Uniform3fv(light_dir_, 1, reinterpret_cast<const float*>(&toward_light));
    gl_.Uniform3fv(light_color_, 1, reinterpret_cast<const float*>(&scene.light.color));
    gl_.Uniform3fv(ambient_, 1, reinterpret_cast<const float*>(&scene.light.ambient));
    const float fog_range[2] = {scene.fog.start, scene.fog.end};
    gl_.Uniform3fv(fog_color_, 1, reinterpret_cast<const float*>(&scene.fog.color));
    gl_.Uniform2fv(fog_range_, 1, fog_range);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.Uniform1i(sampler_, 0);
    for (gl::GLuint attribute : {kPosition, kNormal, kUv, kColor}) gl_.EnableVertexAttribArray(attribute);

    for (const DrawCommand& command : scene.commands) {
        const GpuMesh* mesh = upload_mesh(command.mesh, library);
        if (!mesh) continue;
        const math::Mat4 mvp = view_projection * command.model;
        gl_.UniformMatrix4fv(mvp_, 1, 0, mvp.data());
        gl_.UniformMatrix4fv(model_, 1, 0, command.model.data());
        gl_.Uniform4fv(tint_, 1, reinterpret_cast<const float*>(&command.tint));
        gl_.BindTexture(gl::kTexture2d, upload_texture(command.texture, library));
        gl_.BindBuffer(gl::kArrayBuffer, mesh->vertices);
        gl_.BindBuffer(gl::kElementArrayBuffer, mesh->indices);
        constexpr gl::GLsizei stride = sizeof(assets::Vertex);
        gl_.VertexAttribPointer(kPosition, 3, gl::kFloat, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, position)));
        gl_.VertexAttribPointer(kNormal, 4, gl::kByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, normal)));
        gl_.VertexAttribPointer(kUv, 2, gl::kFloat, 0, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, uv)));
        gl_.VertexAttribPointer(kColor, 4, gl::kUnsignedByte, 1, stride, reinterpret_cast<const void*>(offsetof(assets::Vertex, color)));
        gl_.DrawElements(gl::kTriangles, mesh->count, gl::kUnsignedShort, nullptr);
    }
}

}
