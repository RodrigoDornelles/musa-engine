#pragma once

#include <cstddef>
#include <string>

namespace musa::graphics::gl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLbitfield = unsigned int;
using GLboolean = unsigned char;
using GLfloat = float;
using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;

inline constexpr GLenum kColorBufferBit = 0x4000;
inline constexpr GLenum kDepthBufferBit = 0x0100;
inline constexpr GLenum kTriangles = 0x0004;
inline constexpr GLenum kDepthTest = 0x0B71;
inline constexpr GLenum kLessOrEqual = 0x0203;
inline constexpr GLenum kTexture2d = 0x0DE1;
inline constexpr GLenum kTexture0 = 0x84C0;
inline constexpr GLenum kTextureMagFilter = 0x2800;
inline constexpr GLenum kTextureMinFilter = 0x2801;
inline constexpr GLenum kTextureWrapS = 0x2802;
inline constexpr GLenum kTextureWrapT = 0x2803;
inline constexpr GLenum kNearest = 0x2600;
inline constexpr GLenum kLinear = 0x2601;
inline constexpr GLenum kLinearMipmapNearest = 0x2701;
inline constexpr GLenum kTexture1 = 0x84C1;
inline constexpr GLenum kRepeat = 0x2901;
inline constexpr GLenum kClampToEdge = 0x812F;
inline constexpr GLenum kAlpha = 0x1906;
inline constexpr GLenum kRgb = 0x1907;
inline constexpr GLenum kRgba = 0x1908;
inline constexpr GLenum kUnsignedShort565 = 0x8363;
inline constexpr GLenum kUnsignedShort5551 = 0x8034;
inline constexpr GLenum kUnpackAlignment = 0x0CF5;
inline constexpr GLenum kByte = 0x1400;
inline constexpr GLenum kUnsignedByte = 0x1401;
inline constexpr GLenum kShort = 0x1402;
inline constexpr GLenum kUnsignedShort = 0x1403;
inline constexpr GLenum kFloat = 0x1406;
inline constexpr GLenum kArrayBuffer = 0x8892;
inline constexpr GLenum kElementArrayBuffer = 0x8893;
inline constexpr GLenum kStaticDraw = 0x88E4;
inline constexpr GLenum kStreamDraw = 0x88E0;
inline constexpr GLenum kBlend = 0x0BE2;
inline constexpr GLenum kSrcAlpha = 0x0302;
inline constexpr GLenum kOneMinusSrcAlpha = 0x0303;
inline constexpr GLenum kFragmentShader = 0x8B30;
inline constexpr GLenum kVertexShader = 0x8B31;
inline constexpr GLenum kCompileStatus = 0x8B81;
inline constexpr GLenum kLinkStatus = 0x8B82;
inline constexpr GLenum kInfoLogLength = 0x8B84;
inline constexpr GLenum kFramebuffer = 0x8D40;
inline constexpr GLenum kAttachmentObjectType = 0x8CD0;
inline constexpr GLenum kAttachmentObjectName = 0x8CD1;
inline constexpr GLenum kTextureObject = 0x1702;
inline constexpr GLenum kRedBits = 0x0D52;
inline constexpr GLenum kGreenBits = 0x0D53;
inline constexpr GLenum kBlueBits = 0x0D54;
inline constexpr GLenum kAlphaBits = 0x0D55;
inline constexpr GLenum kDepthBits = 0x0D56;
inline constexpr GLenum kColorAttachment0 = 0x8CE0;

using GetProc = void (*(*)(const char*))();

#define MUSA_GL_FUNCTIONS(X)                                                                                                                       \
    X(void, ClearColor, GLfloat, GLfloat, GLfloat, GLfloat)                                                                                        \
    X(void, ColorMask, GLboolean, GLboolean, GLboolean, GLboolean)                                                                                \
    X(void, Clear, GLbitfield)                                                                                                                     \
    X(void, Viewport, GLint, GLint, GLsizei, GLsizei)                                                                                              \
    X(void, ReadPixels, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)                                                                      \
    X(void, Enable, GLenum)                                                                                                                        \
    X(void, Disable, GLenum)                                                                                                                       \
    X(void, DepthFunc, GLenum)                                                                                                                     \
    X(GLuint, CreateShader, GLenum)                                                                                                                \
    X(void, ShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*)                                                                     \
    X(void, CompileShader, GLuint)                                                                                                                 \
    X(void, GetShaderiv, GLuint, GLenum, GLint*)                                                                                                   \
    X(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                                                                                  \
    X(void, DeleteShader, GLuint)                                                                                                                  \
    X(GLuint, CreateProgram)                                                                                                                       \
    X(void, AttachShader, GLuint, GLuint)                                                                                                          \
    X(void, LinkProgram, GLuint)                                                                                                                   \
    X(void, GetProgramiv, GLuint, GLenum, GLint*)                                                                                                  \
    X(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                                                                                 \
    X(void, DeleteProgram, GLuint)                                                                                                                 \
    X(void, UseProgram, GLuint)                                                                                                                    \
    X(void, BindAttribLocation, GLuint, GLuint, const GLchar*)                                                                                     \
    X(GLint, GetUniformLocation, GLuint, const GLchar*)                                                                                            \
    X(void, Uniform1i, GLint, GLint)                                                                                                               \
    X(void, Uniform2fv, GLint, GLsizei, const GLfloat*)                                                                                            \
    X(void, Uniform1f, GLint, GLfloat)                                                                                                             \
    X(void, DepthMask, GLboolean)                                                                                                                  \
    X(void, BlendFunc, GLenum, GLenum)                                                                                                             \
    X(void, Uniform3fv, GLint, GLsizei, const GLfloat*)                                                                                            \
    X(void, Uniform4fv, GLint, GLsizei, const GLfloat*)                                                                                            \
    X(void, UniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*)                                                                           \
    X(void, GenBuffers, GLsizei, GLuint*)                                                                                                          \
    X(void, DeleteBuffers, GLsizei, const GLuint*)                                                                                                 \
    X(void, BindBuffer, GLenum, GLuint)                                                                                                            \
    X(void, BufferData, GLenum, GLsizeiptr, const void*, GLenum)                                                                                   \
    X(void, EnableVertexAttribArray, GLuint)                                                                                                       \
    X(void, VertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)                                                           \
    X(void, DrawElements, GLenum, GLsizei, GLenum, const void*)                                                                                    \
    X(void, GenTextures, GLsizei, GLuint*)                                                                                                         \
    X(void, DeleteTextures, GLsizei, const GLuint*)                                                                                                \
    X(void, BindTexture, GLenum, GLuint)                                                                                                           \
    X(void, ActiveTexture, GLenum)                                                                                                                 \
    X(void, TexImage2D, GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)                                                \
    X(void, TexSubImage2D, GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)                                              \
    X(void, GenerateMipmap, GLenum)                                                                                                                \
    X(void, TexParameteri, GLenum, GLenum, GLint)                                                                                                  \
    X(void, PixelStorei, GLenum, GLint)                                                                                                            \
    X(void, BindFramebuffer, GLenum, GLuint)                                                                                                      \
    X(void, GetIntegerv, GLenum, GLint*)                                                                                                           \
    X(void, GetFramebufferAttachmentParameteriv, GLenum, GLenum, GLenum, GLint*)

struct Functions {
#define MUSA_GL_MEMBER(ret, name, ...) ret (*name)(__VA_ARGS__) = nullptr;
    MUSA_GL_FUNCTIONS(MUSA_GL_MEMBER)
#undef MUSA_GL_MEMBER

    bool load(GetProc get_proc, std::string& missing);
};

}
