// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the graphics card draws of a drag of steps against what the mesh gets of it (core/CardSteps.h), point by point: every kind the app has and the tests'
// own one (tests/CardProbe.h), with and without symmetry and weights. In pixels of a ball 1800 high (the largest window): 95 % within 0.5, none over 2.
#include "../CardProbe.h"

#include "core/Commands.h"
#include "core/GrabField.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/UploadOrder.h"
#include "render/CardShader.h"
#include "render/GL.h"
#include "render/GrabWeights.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace sf;

namespace {

constexpr int kWide = 1024;
constexpr float kPixels = 900.0f; // a unit

const char* kVS = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform ivec2 uSize;
uniform int uWhat;
flat out vec4 vOut;
vec3 decodeNormal(uint a) {
    vec2 e = vec2(float(int(a & 2047u) - 1024), float(int((a >> 11) & 2047u) - 1024)) / 1023.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
void main() {
    vec3 x = aPos, n = aNormal;
    cardMove(x, n);
    vOut = vec4(uWhat == 0 ? x : n, 1.0);
    ivec2 at = ivec2(gl_VertexID % uSize.x, gl_VertexID / uSize.x);
    gl_Position = vec4((vec2(at) + 0.5) / vec2(uSize) * 2.0 - 1.0, 0.0, 1.0);
    gl_PointSize = 1.0;
}
)";
const char* kFS = "#version 330 core\nflat in vec4 vOut;\nout vec4 fragColor;\nvoid main() { fragColor = vOut; }\n";

Document makeDoc(const Mesh& mesh) {
    Document d;
    d.setMesh(Mesh(mesh));
    return d;
}

GLuint shader(GLenum kind, const std::string& text) {
    const GLuint s = gl::CreateShader(kind);
    const char* p = text.c_str();
    gl::ShaderSource(s, 1, &p, nullptr);
    gl::CompileShader(s);
    GLint ok = 0;
    gl::GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        gl::GetShaderInfoLog(s, sizeof log, nullptr, log);
        std::printf("%s\n", log);
        return 0;
    }
    return s;
}

int run() {
    int bad = 0;
    std::vector<const CardKind*> kinds(cardKinds().begin(), cardKinds().end());
    const int probe = int(kinds.size());
    kinds.push_back(&cardProbe());
    const GLuint vs = shader(GL_VERTEX_SHADER, "#version 330 core\n" + cardShader(kinds) + kVS), fs = shader(GL_FRAGMENT_SHADER, kFS), program = gl::CreateProgram();
    if (!vs || !fs) return 1;
    gl::AttachShader(program, vs), gl::AttachShader(program, fs), gl::LinkProgram(program);
    GLint linked = 0;
    gl::GetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) return std::printf("the program does not link\n"), 1;
    gl::UseProgram(program);
    const auto at = [&](const char* n) { return gl::GetUniformLocation(program, n); };
    gl::Uniform1i(at("uCard"), 0), gl::Uniform1i(at("uGrabWords"), GrabWeights::kUnit), gl::Uniform1i(at("uCardMap"), GrabWeights::kMapUnit);

    const Mesh ball = makeIcosphere(6);
    UploadOrder order;
    order.build(ball);
    const auto from = order.fromGpu();
    const int high = int((order.size() + kWide - 1) / kWide);
    std::vector<glm::vec3> data;
    for (uint32_t v : from) data.push_back(ball.positions[v]), data.push_back(ball.normals[v]);
    GLuint vao = 0, points = 0, target = 0, fbo = 0, numbers = 0, texture = 0;
    gl::GenVertexArrays(1, &vao), gl::BindVertexArray(vao);
    gl::GenBuffers(1, &points), gl::BindBuffer(GL_ARRAY_BUFFER, points);
    gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(data.size() * sizeof(glm::vec3)), data.data(), GL_STATIC_DRAW);
    for (GLuint i = 0; i < 2; ++i) gl::EnableVertexAttribArray(i), gl::VertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, 2 * sizeof(glm::vec3), reinterpret_cast<const void*>(size_t(i) * sizeof(glm::vec3)));
    gl::GenTextures(1, &target), gl::BindTexture(GL_TEXTURE_2D, target);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA32F), kWide, high, 0, GL_RGBA, GL_FLOAT, nullptr);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::GenFramebuffers(1, &fbo), gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    gl::Viewport(0, 0, kWide, high);
    gl::Disable(GL_DEPTH_TEST);
    gl::Uniform2i(at("uSize"), kWide, high);
    gl::GenBuffers(1, &numbers), gl::GenTextures(1, &texture);

    GrabWeights card;
    const auto half = [&](uint32_t v) { return glm::clamp(0.5f + 4.0f * ball.positions[v].y, 0.0f, 1.0f); };
    for (const bool x : {false, true})
        for (int weights = 0; weights < 3; ++weights)
            for (const int which : {0, 1, 2}) { // Elastic Grab | the tests' own kind | Elastic Grab with the symmetry in its steps
                if (which == 2 && (!x || weights)) continue;
                const bool own = which == 1, sides = which == 2;
                CardRun drag = own ? cardProbeRun(ball) : cardGrabRun();
                Document d = makeDoc(ball);
                std::vector<SymCopy> copies = d.sculptor.cardCopies(d.mesh, d.bvh, Symmetry{x, false, false}, glm::vec3(0.4f, 0.0f, 0.9f), drag.radius);
                std::vector<glm::vec3> once; // (what the symmetry's copies lay: neither drawn nor laid twice)
                if (sides) {
                    Document s = makeDoc(ball);
                    s.sculptor.beginStroke(s.mesh, "Card");
                    s.sculptor.layCard(s.mesh, s.bvh, drag, copies);
                    once = s.mesh.positions;
                    drag = cardOwnSides(drag, copies);
                    copies.resize(1);
                }
                GrabField field;
                if (weights) cardShares(ball, copies.size(), weights == 2, drag.radius, [&](size_t c, uint32_t v) { return c ? 1.0f - half(v) : half(v); }, field);
                const GrabField* shares = weights ? &field : nullptr;
                const bool sent = (!shares || (card.begin(field, order, true) && card.more(field, order, 1e9) == GrabWeights::Sent::Done)) && card.setSteps(drag, order, shares != nullptr);
                const std::vector<glm::vec4> list = cardNumbers(drag, copies, shares, own ? probe : 0);
                gl::BindBuffer(GL_TEXTURE_BUFFER, numbers);
                gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(list.size() * sizeof(glm::vec4)), list.data(), GL_STATIC_DRAW);
                gl::ActiveTexture(GL_TEXTURE0);
                gl::BindTexture(GL_TEXTURE_BUFFER, texture);
                gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, numbers);
                std::vector<glm::vec4> shown[2];
                card.bind();
                for (int what = 0; what < 2; ++what) {
                    gl::Uniform1i(at("uWhat"), what);
                    gl::DrawArrays(GL_POINTS, 0, GLsizei(order.size()));
                    shown[what].resize(size_t(kWide) * size_t(high));
                    gl::ReadPixels(0, 0, kWide, high, GL_RGBA, GL_FLOAT, shown[what].data());
                }
                card.unbind();
                const size_t held = card.ownBytes();
                card.dropSteps();
                const bool freed = held == (own ? order.size() * 2 * sizeof(glm::vec4) : 0) && card.ownBytes() == 0;
                d.sculptor.beginStroke(d.mesh, "Card");
                d.sculptor.layCard(d.mesh, d.bvh, drag, copies, shares);
                std::vector<float> off, turned;
                size_t moved = 0;
                for (size_t s = 0; s < order.size(); ++s) {
                    const uint32_t v = from[s];
                    glm::vec3 p = ball.positions[v];
                    glm::mat3 way(1.0f);
                    cardMove(drag, list, shares, v, cardPoint(drag, ball, v), p, &way);
                    if (d.mesh.positions[v] == ball.positions[v] && glm::vec3(shown[0][s]) == ball.positions[v]) continue;
                    ++moved;
                    off.push_back(glm::distance(glm::vec3(shown[0][s]), d.mesh.positions[v]) * kPixels);
                    turned.push_back(glm::degrees(2.0f * std::asin(std::min(1.0f, 0.5f * glm::distance(glm::vec3(shown[1][s]), cardNormal(way, ball.normals[v]))))));
                }
                std::sort(off.begin(), off.end()), std::sort(turned.begin(), turned.end());
                const bool ok = sent && freed && (!sides || once == d.mesh.positions) && moved > 500 && off[off.size() * 95 / 100] <= 0.5f && off.back() <= 2.0f && turned[turned.size() * 99 / 100] < 0.5f;
                std::printf("%-12s%s %zu copies, weights %d: %6zu points, off by p95 %.4f px, worst %.4f; shading p99 %.3f degrees%s\n", drag.kind->name, sides ? " (X in its steps)" : "", copies.size(), weights, moved,
                            off.empty() ? 0.0f : off[off.size() * 95 / 100], off.empty() ? 0.0f : off.back(), turned.empty() ? 0.0f : turned[turned.size() * 99 / 100], ok ? "" : "  FAILED");
                bad += !ok;
            }
    card.release();
    if (gl::GetError() != GL_NO_ERROR) ++bad, std::printf("  FAILED: a GL error\n");
    return bad ? 1 : 0;
}

} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "SDL: %s\n", SDL_GetError()), 2;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_Window* window = SDL_CreateWindow("card_steps", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context) return std::fprintf(stderr, "OpenGL: %s\n", SDL_GetError()), 2;
    SDL_GL_MakeCurrent(window, context);
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) return std::fprintf(stderr, "no %s\n", missing), 2;
    std::printf("%s\n", reinterpret_cast<const char*>(gl::GetString(GL_RENDERER)));
    const int code = run();
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return code;
}
