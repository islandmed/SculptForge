// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Minimal OpenGL 3.3 core loader covering exactly the functions we use.
// Avoids a generated loader dependency; works on Linux, macOS and Windows.
#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define SF_GLAPI __stdcall
#else
#define SF_GLAPI
#endif

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLboolean = unsigned char;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;
using GLuint64 = uint64_t;
using GLsync = struct __GLsync*;

constexpr GLenum GL_FALSE = 0;
constexpr GLenum GL_TRUE = 1;
constexpr GLenum GL_TRIANGLES = 0x0004;
constexpr GLenum GL_LINES = 0x0001;
constexpr GLenum GL_LEQUAL = 0x0203;
constexpr GLenum GL_GREATER = 0x0204;
constexpr GLenum GL_SRC_ALPHA = 0x0302;
constexpr GLenum GL_ONE_MINUS_SRC_ALPHA = 0x0303;
constexpr GLenum GL_FRONT_AND_BACK = 0x0408;
constexpr GLenum GL_DEPTH_TEST = 0x0B71;
constexpr GLenum GL_TEXTURE_BINDING_2D = 0x8069;
constexpr GLenum GL_BLEND = 0x0BE2;
constexpr GLenum GL_UNSIGNED_INT = 0x1405;
constexpr GLenum GL_FLOAT = 0x1406;
constexpr GLenum GL_LINE = 0x1B01;
constexpr GLenum GL_FILL = 0x1B02;
constexpr GLenum GL_RENDERER = 0x1F01;
constexpr GLenum GL_VERSION = 0x1F02;
constexpr GLenum GL_POLYGON_OFFSET_FILL = 0x8037;
constexpr GLenum GL_MULTISAMPLE = 0x809D;
constexpr GLenum GL_SCISSOR_TEST = 0x0C11;
constexpr GLenum GL_ARRAY_BUFFER = 0x8892;
constexpr GLenum GL_ELEMENT_ARRAY_BUFFER = 0x8893;
constexpr GLenum GL_STATIC_DRAW = 0x88E4;
constexpr GLenum GL_DYNAMIC_DRAW = 0x88E8;
constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
constexpr GLenum GL_LINK_STATUS = 0x8B82;
constexpr GLenum GL_TEXTURE_2D = 0x0DE1;
constexpr GLenum GL_UNPACK_ALIGNMENT = 0x0CF5;
constexpr GLenum GL_PACK_ALIGNMENT = 0x0D05;
constexpr GLenum GL_UNSIGNED_BYTE = 0x1401;
constexpr GLenum GL_RGBA = 0x1908;
constexpr GLenum GL_NEAREST = 0x2600;
constexpr GLenum GL_LINEAR = 0x2601;
constexpr GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum GL_TEXTURE_WRAP_S = 0x2802;
constexpr GLenum GL_TEXTURE_WRAP_T = 0x2803;
constexpr GLenum GL_RGBA8 = 0x8058;
constexpr GLenum GL_DEPTH_COMPONENT24 = 0x81A6;
constexpr GLenum GL_CLAMP_TO_EDGE = 0x812F;
constexpr GLenum GL_READ_FRAMEBUFFER = 0x8CA8;
constexpr GLenum GL_DRAW_FRAMEBUFFER = 0x8CA9;
constexpr GLenum GL_MAX_SAMPLES = 0x8D57;
constexpr GLenum GL_NO_ERROR = 0;
constexpr GLenum GL_OUT_OF_MEMORY = 0x0505;
constexpr GLenum GL_FRAMEBUFFER_COMPLETE = 0x8CD5;
constexpr GLenum GL_COLOR_ATTACHMENT0 = 0x8CE0;
constexpr GLenum GL_DEPTH_ATTACHMENT = 0x8D00;
constexpr GLenum GL_FRAMEBUFFER = 0x8D40;
constexpr GLenum GL_RENDERBUFFER = 0x8D41;
constexpr GLenum GL_ONE = 1;
constexpr GLenum GL_TRIANGLE_STRIP = 0x0005;
constexpr GLenum GL_TEXTURE0 = 0x84C0;
constexpr GLenum GL_TEXTURE1 = 0x84C1;
constexpr GLenum GL_RGBA32F = 0x8814;
constexpr GLenum GL_STREAM_DRAW = 0x88E0;
constexpr GLenum GL_TEXTURE_BUFFER = 0x8C2A;
constexpr GLenum GL_MAX_TEXTURE_BUFFER_SIZE = 0x8C2B;
constexpr GLenum GL_R32UI = 0x8236;
constexpr GLenum GL_RG32F = 0x8230;
constexpr GLenum GL_RG = 0x8227;
constexpr GLenum GL_MAX_TEXTURE_SIZE = 0x0D33;
constexpr GLenum GL_GEOMETRY_SHADER = 0x8DD9;
constexpr GLenum GL_SRGB8_ALPHA8 = 0x8C43;
constexpr GLenum GL_LINEAR_MIPMAP_LINEAR = 0x2703;
constexpr GLenum GL_UNPACK_ROW_LENGTH = 0x0CF2;
constexpr GLenum GL_TEXTURE3 = 0x84C3;
constexpr GLenum GL_TEXTURE4 = 0x84C4;
constexpr GLenum GL_POINTS = 0x0000;
constexpr GLenum GL_R32I = 0x8235;
constexpr GLenum GL_INT = 0x1404;
constexpr GLbitfield GL_MAP_READ_BIT = 0x0001;
constexpr GLbitfield GL_MAP_WRITE_BIT = 0x0002;
constexpr GLbitfield GL_MAP_INVALIDATE_BUFFER_BIT = 0x0008;
constexpr GLenum GL_UNSIGNED_SHORT = 0x1403;
constexpr GLenum GL_CULL_FACE = 0x0B44;
constexpr GLenum GL_FRONT = 0x0404;
constexpr GLenum GL_BACK = 0x0405;
constexpr GLenum GL_CW = 0x0900;
constexpr GLenum GL_CCW = 0x0901;
constexpr GLenum GL_R16UI = 0x8234;
constexpr GLenum GL_RED_INTEGER = 0x8D94;
constexpr GLenum GL_R16I = 0x8233;
constexpr GLenum GL_RG16F = 0x822F;
constexpr GLenum GL_RGBA32UI = 0x8D70;
constexpr GLbitfield GL_MAP_INVALIDATE_RANGE_BIT = 0x0004;
constexpr GLbitfield GL_DEPTH_BUFFER_BIT = 0x0100;
constexpr GLbitfield GL_COLOR_BUFFER_BIT = 0x4000;

#define SF_GL_FUNCTIONS(X)                                                                  \
    X(void, Clear, GLbitfield)                                                               \
    X(void, ClearColor, GLfloat, GLfloat, GLfloat, GLfloat)                                  \
    X(void, Viewport, GLint, GLint, GLsizei, GLsizei)                                        \
    X(void, Scissor, GLint, GLint, GLsizei, GLsizei)                                         \
    X(void, Enable, GLenum)                                                                  \
    X(void, Disable, GLenum)                                                                 \
    X(void, CullFace, GLenum)                                                                \
    X(void, FrontFace, GLenum)                                                               \
    X(void, DepthFunc, GLenum)                                                               \
    X(void, DepthMask, GLboolean)                                                            \
    X(void, ColorMask, GLboolean, GLboolean, GLboolean, GLboolean)                           \
    X(void, DrawBuffers, GLsizei, const GLenum*)                                             \
    X(void, ReadBuffer, GLenum)                                                              \
    X(void, ClearBufferuiv, GLenum, GLint, const GLuint*)                                    \
    X(void, ClearBufferfv, GLenum, GLint, const GLfloat*)                                    \
    X(void, BlendFunc, GLenum, GLenum)                                                       \
    X(void, PolygonMode, GLenum, GLenum)                                                     \
    X(void, PolygonOffset, GLfloat, GLfloat)                                                 \
    X(const GLubyte*, GetString, GLenum)                                                     \
    X(void, Finish, void)                                                                    \
    X(void, Flush, void)                                                                     \
    X(GLenum, GetError, void)                                                                \
    X(void, GenBuffers, GLsizei, GLuint*)                                                    \
    X(void, DeleteBuffers, GLsizei, const GLuint*)                                           \
    X(void, BindBuffer, GLenum, GLuint)                                                      \
    X(void, BufferData, GLenum, GLsizeiptr, const void*, GLenum)                             \
    X(void, BufferSubData, GLenum, GLintptr, GLsizeiptr, const void*)                        \
    X(void, GetBufferSubData, GLenum, GLintptr, GLsizeiptr, void*)                           \
    X(void, GenVertexArrays, GLsizei, GLuint*)                                               \
    X(void, DeleteVertexArrays, GLsizei, const GLuint*)                                      \
    X(void, BindVertexArray, GLuint)                                                         \
    X(void, EnableVertexAttribArray, GLuint)                                                 \
    X(void, VertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)     \
    X(GLuint, CreateShader, GLenum)                                                          \
    X(void, ShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*)               \
    X(void, CompileShader, GLuint)                                                           \
    X(void, GetShaderiv, GLuint, GLenum, GLint*)                                             \
    X(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                            \
    X(GLuint, CreateProgram)                                                                 \
    X(void, AttachShader, GLuint, GLuint)                                                    \
    X(void, LinkProgram, GLuint)                                                             \
    X(void, GetProgramiv, GLuint, GLenum, GLint*)                                            \
    X(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                           \
    X(void, DeleteShader, GLuint)                                                            \
    X(void, DeleteProgram, GLuint)                                                           \
    X(void, UseProgram, GLuint)                                                              \
    X(GLint, GetUniformLocation, GLuint, const GLchar*)                                      \
    X(void, UniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*)                     \
    X(void, UniformMatrix3fv, GLint, GLsizei, GLboolean, const GLfloat*)                     \
    X(void, Uniform3fv, GLint, GLsizei, const GLfloat*)                                      \
    X(void, Uniform4fv, GLint, GLsizei, const GLfloat*)                                      \
    X(void, DrawElements, GLenum, GLsizei, GLenum, const void*)                              \
    X(void, DrawArrays, GLenum, GLint, GLsizei)                                              \
    X(void, GenTextures, GLsizei, GLuint*)                                                   \
    X(void, DeleteTextures, GLsizei, const GLuint*)                                          \
    X(void, BindTexture, GLenum, GLuint)                                                     \
    X(void, TexImage2D, GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) \
    X(void, TexParameteri, GLenum, GLenum, GLint)                                            \
    X(void, TexSubImage2D, GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) \
    X(void, GenerateMipmap, GLenum)                                                          \
    X(void, PixelStorei, GLenum, GLint)                                                      \
    X(void, ReadPixels, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)               \
    X(void, GenFramebuffers, GLsizei, GLuint*)                                               \
    X(void, DeleteFramebuffers, GLsizei, const GLuint*)                                      \
    X(void, BindFramebuffer, GLenum, GLuint)                                                 \
    X(GLenum, CheckFramebufferStatus, GLenum)                                                \
    X(void, FramebufferRenderbuffer, GLenum, GLenum, GLenum, GLuint)                         \
    X(void, GenRenderbuffers, GLsizei, GLuint*)                                              \
    X(void, DeleteRenderbuffers, GLsizei, const GLuint*)                                     \
    X(void, BindRenderbuffer, GLenum, GLuint)                                                \
    X(void, RenderbufferStorage, GLenum, GLenum, GLsizei, GLsizei)                           \
    X(void, RenderbufferStorageMultisample, GLenum, GLsizei, GLenum, GLsizei, GLsizei)       \
    X(void, BlitFramebuffer, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum) \
    X(void, FramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint)                    \
    X(void, TexBuffer, GLenum, GLenum, GLuint)                                               \
    X(void, GetBufferParameteriv, GLenum, GLenum, GLint*)                                    \
    X(void, VertexAttribIPointer, GLuint, GLint, GLenum, GLsizei, const void*)               \
    X(void, VertexAttribDivisor, GLuint, GLuint)                                             \
    X(void, DrawArraysInstanced, GLenum, GLint, GLsizei, GLsizei)                            \
    X(void, DrawElementsInstanced, GLenum, GLsizei, GLenum, const void*, GLsizei)            \
    X(void, ActiveTexture, GLenum)                                                           \
    X(void, GetIntegerv, GLenum, GLint*)                                                     \
    X(void, Uniform1i, GLint, GLint)                                                         \
    X(void, Uniform1iv, GLint, GLsizei, const GLint*)                                        \
    X(void, Uniform1f, GLint, GLfloat)                                                       \
    X(void, Uniform2f, GLint, GLfloat, GLfloat)                                              \
    X(void, Uniform2i, GLint, GLint, GLint)                                                  \
    X(void, Uniform3i, GLint, GLint, GLint, GLint)                                           \
    X(void, Uniform4i, GLint, GLint, GLint, GLint, GLint)                                    \
    X(void, Uniform2iv, GLint, GLsizei, const GLint*)                                        \
    X(void, DisableVertexAttribArray, GLuint)                                                \
    X(void, VertexAttrib1f, GLuint, GLfloat)                                                 \
    X(void, VertexAttrib3f, GLuint, GLfloat, GLfloat, GLfloat)                               \
    X(void, VertexAttrib4f, GLuint, GLfloat, GLfloat, GLfloat, GLfloat)                      \
    X(void, DrawElementsBaseVertex, GLenum, GLsizei, GLenum, const void*, GLint)             \
    X(void*, MapBufferRange, GLenum, GLintptr, GLsizeiptr, GLbitfield)                       \
    X(GLboolean, UnmapBuffer, GLenum)                                                        \
    X(void, CopyBufferSubData, GLenum, GLenum, GLintptr, GLintptr, GLsizeiptr)               \
    X(GLsync, FenceSync, GLenum, GLbitfield)                                                 \
    X(GLenum, ClientWaitSync, GLsync, GLbitfield, GLuint64)                                  \
    X(void, DeleteSync, GLsync)                                                              \
    X(void, MultiDrawElementsBaseVertex, GLenum, const GLsizei*, GLenum, const void* const*, GLsizei, const GLint*)

using GLDEBUGPROC = void(SF_GLAPI*)(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message,
                                    const void* userParam);

// Optional (GL 4.4 / GL_ARB_buffer_storage; macOS stops at 4.1; GL 4.3 / ES 3.2 debug output): null when missing.
#define SF_GL_OPTIONAL(X)                                          \
    X(void, BufferStorage, GLenum, GLsizeiptr, const void*, GLbitfield) \
    X(void, DebugMessageCallback, GLDEBUGPROC, const void*)        \
    X(const GLubyte*, GetStringi, GLenum, GLuint)
constexpr GLenum GL_DEBUG_OUTPUT = 0x92E0;
constexpr GLenum GL_DEBUG_TYPE_ERROR = 0x824C;
constexpr GLenum GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR = 0x824E;

constexpr GLenum GL_COPY_READ_BUFFER = 0x8F36;
constexpr GLenum GL_COPY_WRITE_BUFFER = 0x8F37;
constexpr GLenum GL_SYNC_GPU_COMMANDS_COMPLETE = 0x9117;
constexpr GLbitfield GL_SYNC_FLUSH_COMMANDS_BIT = 0x00000001;
constexpr GLenum GL_TIMEOUT_EXPIRED = 0x911B;
constexpr GLenum GL_WAIT_FAILED = 0x911D;
constexpr GLbitfield GL_MAP_PERSISTENT_BIT = 0x0040;
constexpr GLbitfield GL_MAP_COHERENT_BIT = 0x0080;

namespace gl {

#define SF_GL_DECLARE(ret, name, ...)                    \
    using PFN_##name = ret(SF_GLAPI*)(__VA_ARGS__);      \
    extern PFN_##name name;
SF_GL_FUNCTIONS(SF_GL_DECLARE)
SF_GL_OPTIONAL(SF_GL_DECLARE)
#undef SF_GL_DECLARE

using GenericProc = void (*)();
using ProcLoader = GenericProc (*)(const char* name);

// Returns the name of the first missing function, or nullptr on success.
const char* load(ProcLoader loader);

// The buffer-texture limit the renderer reads (GL_MAX_TEXTURE_BUFFER_SIZE, in texels) and the most texels one buffer of the
// micro renderer holds (`natural`, 2^26): the driver's, or less while a UI test script has lowered it (`gl_limits`, tests only,
// no setting or environment reaches it), so the path a mesh past a small GPU's limits takes runs on CI's.
GLint maxTextureBufferTexels();
uint32_t bufferChunkTexels(uint32_t natural);
void setTestTexelLimit(uint32_t texels); // 0: the driver's limits
void setTestChunkTexels(uint32_t texels); // the most one micro buffer holds, the card's own limit as it is; 0: as without a test
// Buffer textures made (TexBuffer) past that limit since start: a driver may reject the draw that reads one (Mali-G72: GL error
// 0x0501, "glTexBuffer ... extends beyond the allocated buffer"). The UI value texbuffer_over_limit; each one is logged once.
uint32_t texBufferOverLimit();
bool testTexelLimitSet(); // a UI test lowered the limit (the renderer then also checks its buffer sampler units, Renderer::bind)
// Tests only (gl_limits reject_textured=1): the first textured draw of a Part counts as one the driver rejected with an error.
void setTestRejectTextured(bool reject);

// The driver's own words for what it rejects (KHR_debug, core in ES 3.2 and GL 4.3): errors and undefined behaviour go to the
// log, the first 40 different ones, each with the call it came from. On in the ES build (Mali-G72, 11-22: "GL error 0x0501" and
// no word of which call); elsewhere with SF_GL_DEBUG=1. Needs a current context.
void enableDebugLog();
bool testRejectTextured();
bool testTinyGpu(); // a test lowered the limit to 256 texels or less: no 2D-texture fallback either (a texture then cannot be shown)
// Partial buffer updates as GPU copies (render/BufferUpload.h): on Mesa's OpenGL over D3D12, whose glBufferSubData into
// busy texture buffers removes the device; elsewhere BufferSubData (copies cost large micro strokes a third of their frame
// rate on Mesa/Apple, 11-17). setTestCopyUploads: 1/0 forces it (`gl_limits copies=`, tests only), -1 the driver's.
bool copyUploads();
void setTestCopyUploads(int copies);
// How often something was sent to a texture (and its mipmaps made), and to a buffer, since the start: what was drawn before and what would be drawn now can only
// be alike while both stand still. Every call counts that brings contents, whoever makes it; storage asked for without any does not. (Not seen: what is written
// into a persistent mapping, BufferStorage: the strokes on the mesh, which the mesh's own stamp tells.)
uint64_t textureUploads();
uint64_t bufferUploads();
// Can this context still draw offscreen (a 4x4 framebuffer completes, no GL error)? false once the GPU dropped the device
// (Mesa's OpenGL over D3D12: "D3D12: Removing Device"). Clears pending GL errors first.
bool contextHealthy();

// The OpenGL ES 3.0 tier (iPad, and ES drivers before 3.2): texture buffers stand in as 2D textures 4096 texels wide (the
// shaders' texelFetch on them is rewritten), the base vertex of a draw re-points the vertex array's attributes, and what has
// no stand-in (geometry shaders, gl_PrimitiveID: face group colours, the texture preview, the wireframe's fade) is left out
// by the renderer. SF_GLES_LEVEL=300 runs this tier on any driver, desktop GL included (tests: tests/render_matrix). Set by load().
bool es30Tier();

// The window's own framebuffer when it is not 0 (the iPad: SDL's UIKit view draws into a framebuffer object of its own).
// Set before load(): binding framebuffer 0 then binds that one, so the renderer's "back to the window" works unchanged.
void setWindowFramebuffer(GLuint framebuffer);

} // namespace gl
