// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The held picture's colours when its normals turn (render/PictureShade.h), 256 x 256 pairs of normals a material:
//   plain Lit Sphere: the same bytes as the ratio of the two lookups gave before there was a block for it;
//   every material: what the picture shows after the turn against the material itself there; not turned: the picture as it was.
// That the block's formulas are the mesh shader's is tools/dev/check_gles_shaders.py's work.
#include "render/PictureShade.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

using namespace sf;

namespace {

constexpr int kSide = 256;

const char* kVS = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
// The cases, one a pixel: a normal within 75 degrees of the eye, another up to `uTurn` away, two view rays, a colour.
const char* kCase = R"(
uniform int uWhat;
uniform float uTurn;
out vec4 fragColor;
float dice(int k) { return fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233)) + float(k) * 37.719) * 43758.5453); }
vec3 around(vec3 a, float angle, float turn) {
    vec3 s = normalize(cross(a, abs(a.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0))), t = cross(a, s);
    return normalize(a * cos(angle) + (s * cos(turn) + t * sin(turn)) * sin(angle));
}
void main() {
    vec3 v0 = normalize(vec3((dice(0) - 0.5) * 0.5, (dice(1) - 0.5) * 0.5, 1.0)), v1 = normalize(v0 + vec3(dice(2) - 0.5, dice(3) - 0.5, 0.0) * 0.02 * step(1e-6, uTurn));
    vec3 n0 = around(v0, dice(4) * 1.3, dice(5) * 6.2831853), n1 = uTurn > 0.0 ? around(n0, dice(6) * uTurn, dice(7) * 6.2831853) : n0;
    if (dot(n1, v1) < 0.1) n1 = n0;
)";
const char* kBefore = R"(
    vec3 held = vec3(dice(8), dice(9), dice(10));
    vec3 ratio = lit(n1, v1) / max(lit(n0, v0), vec3(1e-3));
    fragColor = vec4(pow(pow(held, vec3(2.2)) * ratio, vec3(1.0 / 2.2)), 1.0);
}
)";
const char* kBeforeSH = R"(
uniform sampler2D uLitSphereTex;
uniform mat3 uLightRot;
vec3 lit(vec3 n, vec3 v) {
    vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
    vec3 by = cross(v, bx);
    vec3 ln = transpose(uLightRot) * n;
    vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
    return pow(texture(uLitSphereTex, uv).rgb, vec3(2.2));
}
)";
// 0: any picture, turned; 1: the material's own picture (eight bits), turned; 2: the material there; 3: its own picture as it was
const char* kNow = R"(
    vec3 held = vec3(dice(8), dice(9), dice(10));
    if (uWhat != 0) held = floor(pow(shaded(uShadeColour, uMaterial.x, uMaterial.y, 0.0, n0, v0), vec3(1.0 / 2.2)) * 255.0 + 0.5) / 255.0;
    if (uWhat == 2) fragColor = vec4(pow(shaded(uShadeColour, uMaterial.x, uMaterial.y, 0.0, n1, v1), vec3(1.0 / 2.2)), 1.0);
    else if (uWhat == 3) fragColor = vec4(held, 1.0);
    else fragColor = vec4(reshaded(held, ivec2(gl_FragCoord.xy), n0, v0, n1, v1), 1.0);
}
)";

GLuint link(const std::string& fs) {
    const auto compile = [](GLenum type, const std::string& text) {
        const GLuint s = gl::CreateShader(type);
        const char* src = text.c_str();
        gl::ShaderSource(s, 1, &src, nullptr);
        gl::CompileShader(s);
        return s;
    };
    const GLuint p = gl::CreateProgram();
    gl::AttachShader(p, compile(GL_VERTEX_SHADER, kVS));
    gl::AttachShader(p, compile(GL_FRAGMENT_SHADER, fs));
    gl::LinkProgram(p);
    GLint ok = 0;
    gl::GetProgramiv(p, GL_LINK_STATUS, &ok);
    return ok ? p : 0;
}

template <class F> GLuint texture(int w, int h, F of) {
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4, 255);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const glm::vec3 c = of((float(x) + 0.5f) / float(w), (float(y) + 0.5f) / float(h));
            for (int k = 0; k < 3; ++k) px[(size_t(y) * size_t(w) + size_t(x)) * 4 + size_t(k)] = uint8_t(std::clamp(c[k], 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    GLuint t = 0;
    gl::GenTextures(1, &t);
    gl::BindTexture(GL_TEXTURE_2D, t);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    return t;
}

std::vector<uint8_t> drawn(GLuint prog, const PictureMaterial& m, int what, float turn) {
    gl::UseProgram(prog);
    if (!setPictureShade(prog, m, {5, 6, 7})) return {};
    gl::Uniform1i(gl::GetUniformLocation(prog, "uWhat"), what);
    gl::Uniform1f(gl::GetUniformLocation(prog, "uTurn"), turn);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    std::vector<uint8_t> px(size_t(kSide) * kSide * 4);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl::ReadPixels(0, 0, kSide, kSide, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    return px;
}

int run() {
    int bad = 0;
    const auto check = [&](bool ok, const char* what) { if (!ok) ++bad, std::printf("  FAILED %s\n", what); };
    const std::string head = "#version 330 core\n";
    const GLuint now = link(head + kPictureShadeSH + kCase + kNow), before = link(head + kBeforeSH + kCase + kBefore);
    if (!now || !before) return std::printf("a shader does not link\n"), 1;
    GLuint vao = 0, fbo = 0;
    gl::GenVertexArrays(1, &vao);
    gl::BindVertexArray(vao);
    const GLuint target = texture(kSide, kSide, [](float, float) { return glm::vec3(0.0f); });
    gl::GenFramebuffers(1, &fbo);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    gl::Viewport(0, 0, kSide, kSide);
    gl::Disable(GL_DEPTH_TEST);

    PictureMaterial plain;
    plain.litsphere = texture(128, 128, [](float x, float y) {
        const float l = 0.35f + 0.5f * y + 0.15f * x, spot = std::exp(-60.0f * ((x - 0.4f) * (x - 0.4f) + (y - 0.7f) * (y - 0.7f)));
        return glm::vec3(l * 0.9f + spot, l * 0.7f + spot, l * 0.6f + spot);
    });
    const float turned = 0.4f;
    plain.lightRot = glm::mat3(std::cos(turned), 0.0f, -std::sin(turned), 0.0f, 1.0f, 0.0f, std::sin(turned), 0.0f, std::cos(turned));
    const std::vector<uint8_t> a = drawn(now, plain, 0, 0.6f), b = drawn(before, plain, 0, 0.6f), c = drawn(now, plain, 0, 0.0f);
    size_t differ = 0;
    for (size_t i = 0; i < a.size(); ++i) differ += a[i] != b[i];
    std::printf("plain Lit Sphere against the ratio of before: %zu of %zu bytes differ\n", differ, a.size());
    check(!a.empty() && differ == 0, "the plain Lit Sphere");
    check(a != c, "turning shows"); // (else the comparison above says nothing)

    std::vector<std::pair<std::string, PictureMaterial>> all;
    PictureMaterial m = plain;
    m.lightDirs = {glm::normalize(glm::vec3(-0.5f, 0.6f, 0.6f)), glm::normalize(glm::vec3(0.7f, 0.1f, 0.4f))};
    m.lightColours = {glm::vec3(0.9f, 0.8f, 0.7f), glm::vec3(0.2f, 0.3f, 0.5f)};
    m.colour = glm::vec3(0.9f, 0.6f, 0.4f);
    m.lightLevels = {0.8f, 0.3f}, all.emplace_back("Lit Sphere, dimmed, ambient", m);
    m.lights = 2, all.emplace_back("Lit Sphere, two lights", m);
    m.kind = PictureMaterial::Kind::Studio, m.colour = glm::vec3(0.62f, 0.58f, 0.53f), m.lightLevels = {1.0f, 0.0f}, m.lights = 0, all.emplace_back("studio", m);
    m.lights = 2, all.emplace_back("studio, two lights", m);
    m.kind = PictureMaterial::Kind::Pbr, m.lights = 0;
    m.environment = texture(64, 32, [](float x, float y) { return glm::vec3(0.5f + 0.4f * std::sin(x * 6.2831853f), 0.45f + 0.2f * y, 0.8f - 0.5f * y); });
    m.brdf = texture(32, 32, [](float x, float y) { return glm::vec3(0.95f - 0.4f * y, 0.05f + 0.1f * (1.0f - x), 0.0f); });
    m.sh[0] = glm::vec3(2.2f, 2.3f, 2.4f), m.sh[1] = glm::vec3(0.7f), m.sh[2] = glm::vec3(0.3f, 0.2f, 0.1f), m.sh[6] = glm::vec3(0.1f);
    for (int tone = 0; tone < 4; ++tone) m.toneMap = tone, all.emplace_back("PBR, tone map " + std::to_string(tone), m);
    m.toneMap = 0, m.rough = 0.2f, m.metal = 1.0f, m.colour = glm::vec3(0.9f, 0.7f, 0.3f), all.emplace_back("PBR, polished metal", m);
    m.lights = 2, all.emplace_back("PBR, polished metal, two lights", m);
    m.rough = 0.6f, m.metal = 0.0f, m.exposure = 1.0f, all.emplace_back("PBR, brighter, two lights", m);
    for (const auto& [name, of] : all) {
        const std::vector<uint8_t> is = drawn(now, of, 1, 0.6f), should = drawn(now, of, 2, 0.6f), rest = drawn(now, of, 1, 0.0f), held = drawn(now, of, 3, 0.0f);
        if (is.empty()) { check(false, name.c_str()); continue; }
        std::vector<int> off;
        int still = 0, moved = 0;
        for (size_t i = 0; i < is.size(); ++i) {
            if (i % 4 == 3) continue;
            off.push_back(std::abs(int(is[i]) - int(should[i])));
            still = std::max(still, std::abs(int(rest[i]) - int(held[i]))), moved = std::max(moved, std::abs(int(should[i]) - int(held[i])));
        }
        std::sort(off.begin(), off.end());
        const auto far = off.end() - std::upper_bound(off.begin(), off.end(), 6);
        std::printf("%-34s off by (of 255) p99 %d, worst %d, over 6: %lld; not turned: %d; the turn itself: up to %d\n", name.c_str(), off[off.size() * 99 / 100], off.back(), static_cast<long long>(far), still, moved);
        check(off[off.size() * 99 / 100] <= 3 && far == 0 && still <= 1 && moved > 20, name.c_str());
    }
    PictureMaterial none;
    check(drawn(now, none, 0, 0.0f).empty(), "a Lit Sphere without its picture is refused");
    check(gl::GetError() == GL_NO_ERROR, "a GL error");
    return bad ? 1 : 0;
}

} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "SDL: %s\n", SDL_GetError()), 2;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_Window* window = SDL_CreateWindow("picture_shade", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context) {
        std::fprintf(stderr, "OpenGL: %s\n", SDL_GetError());
        // Only the job whose container has no OpenGL says so (ci.yml, CY2026). Everywhere else a missing card is red.
        const char* none = std::getenv("SF_NO_OPENGL_IN_JOB");
        if (!none || std::strcmp(none, "1") != 0) return 2;
        std::printf("SKIPPED: this job has no OpenGL (SF_NO_OPENGL_IN_JOB=1)\n");
        return 77;
    }
    SDL_GL_MakeCurrent(window, context);
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) return std::fprintf(stderr, "no %s\n", missing), 2;
    std::printf("%s\n", reinterpret_cast<const char*>(gl::GetString(GL_RENDERER)));
    const int code = run();
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return code;
}
