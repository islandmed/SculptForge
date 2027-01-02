// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/ScreenStroke.h"

#include <cstring>
#include <glm/gtc/type_ptr.hpp>

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace sf {

namespace {

constexpr GLenum kDepthComponent = 0x1902;
constexpr GLbitfield kDepthBit = 0x00000100;

const char* kVS = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Keep the kernel in step with ghostMove (render/Ghost.cpp, Standard) and the shading with the mesh shader's Lit
// Sphere branch (Renderer.cpp); tools/optimistic bench: app/OptimisticBench.cpp.
const char* kFS = R"(#version 330 core
uniform sampler2D uColor, uDepth, uLitSphereTex;
uniform mat4 uInvProj, uProj;
uniform mat3 uLightRot;
uniform vec4 uViewport; // x, y, w, h in target pixels
uniform vec2 uProjScale, uSize;
uniform float uFocal;
uniform int uCount;
uniform int uKind;      // 1 Standard, 2 Clay (GhostKind order is not used: the shader's own)
uniform vec4 uDabC[64]; // view-space centre, radius
uniform vec4 uDabN[64]; // view-space area normal, signed strength (strength, negative inverted)
uniform vec4 uDabA[64]; // view-space area centre, weight
out vec4 fragColor;
bool surface(ivec2 p) { return texelFetch(uDepth, clamp(p, ivec2(0), ivec2(uSize) - 1), 0).r < 1.0; }
vec3 viewPos(ivec2 p) {
    p = clamp(p, ivec2(0), ivec2(uSize) - 1);
    float d = texelFetch(uDepth, p, 0).r;
    vec2 ndc = (vec2(p) + 0.5 - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec4 q = uInvProj * vec4(ndc, d * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
vec2 toPixel(vec3 P) {
    vec4 c = uProj * vec4(P, 1.0);
    return uViewport.xy + (c.xy / c.w * 0.5 + 0.5) * uViewport.zw - 0.5;
}
float falloff(float dist, float rad) {
    float t = clamp(1.0 - dist / rad, 0.0, 1.0);
    if (uFocal != 0.0) t = pow(t, exp2(2.0 * clamp(uFocal, -1.0, 1.0)));
    return t * t * (3.0 - 2.0 * t);
}
float clayPull(float s) { return s >= 0.5 ? 1.0 : 2.0 * max(s, 0.0); } // sf::clayPull (core/Sculpt.h)
// How far dab i moves P along its area normal (ghostMove's Standard and Clay).
float amount(int i, vec3 P) {
    float dist = length(P - uDabC[i].xyz), rad = uDabC[i].w;
    if (dist >= rad) return 0.0;
    float f = falloff(dist, rad) * uDabA[i].w, s = uDabN[i].w;
    if (uKind == 1) return s * rad * 0.06 * f;
    // Clay: up to its plane, the solver's (PlaneKernel::clayPlaneAt: the plane reaches the cursor, the pull shrinks by how
    // much higher that is) and its pull (sf::clayPull)
    float sg = s < 0.0 ? -1.0 : 1.0, st = abs(s), standoff = rad * 0.05 * st;
    float lift = max(standoff, sg * dot(uDabC[i].xyz - uDabA[i].xyz, uDabN[i].xyz));
    float pull = clayPull(st) * (lift > 1e-12 ? standoff / lift : 1.0);
    float h = dot(P - (uDabA[i].xyz + uDabN[i].xyz * (sg * lift)), uDabN[i].xyz);
    return (sg > 0.0 ? h < 0.0 : h > 0.0) ? -h * f * pull : 0.0;
}
// The dabs' displacement of P, and (bend) the tangential gradient of each move that bends the normal n.
vec3 displace(vec3 P, vec3 n, bool bend, out vec3 g) {
    vec3 m = vec3(0.0);
    g = vec3(0.0);
    vec3 t1 = normalize(abs(n.x) < 0.9 ? cross(n, vec3(1.0, 0.0, 0.0)) : cross(n, vec3(0.0, 1.0, 0.0))), t2 = cross(n, t1);
    for (int i = 0; i < uCount; ++i) {
        if (distance(P, uDabC[i].xyz) >= uDabC[i].w) continue;
        m += uDabN[i].xyz * amount(i, P);
        if (bend) {
            float e = uDabC[i].w * 2e-3;
            vec3 grad = t1 * (amount(i, P + t1 * e) - amount(i, P - t1 * e)) / (2.0 * e) +
                        t2 * (amount(i, P + t2 * e) - amount(i, P - t2 * e)) / (2.0 * e);
            g += grad * dot(uDabN[i].xyz, n);
        }
    }
    return m;
}
// The surface normal from depth, smoothed over baselines of 1-3 pixels (the view holds facets, the mesh shader
// interpolates vertex normals), each pair skipped across a depth jump.
vec3 normalAt(ivec2 p) {
    vec3 P = viewPos(p), sum = vec3(0.0);
    for (int k = 1; k <= 3; ++k) {
        vec3 l = viewPos(p - ivec2(k, 0)), r = viewPos(p + ivec2(k, 0)), d = viewPos(p - ivec2(0, k)), u = viewPos(p + ivec2(0, k));
        float jump = 0.05 * abs(P.z);
        if (abs(r.z - l.z) > jump || abs(u.z - d.z) > jump) continue;
        sum += cross(r - l, u - d);
    }
    if (dot(sum, sum) < 1e-30) {
        vec3 l = viewPos(p - ivec2(1, 0)), r = viewPos(p + ivec2(1, 0)), d = viewPos(p - ivec2(0, 1)), u = viewPos(p + ivec2(0, 1));
        sum = cross(abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l, abs(u.z - P.z) < abs(P.z - d.z) ? u - P : P - d);
    }
    vec3 n = normalize(sum);
    return dot(n, P) > 0.0 ? -n : n;
}
vec3 lit(vec3 n, vec3 v) {
    vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
    vec3 by = cross(v, bx);
    vec3 ln = transpose(uLightRot) * n;
    vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
    return pow(texture(uLitSphereTex, uv).rgb, vec3(2.2));
}
void main() {
    vec2 p = gl_FragCoord.xy - 0.5;
    ivec2 ip = ivec2(p);
    // Inverse warp: the drawn pixel q whose displaced surface point lands on p (fixed point q = p - offset(q)), from
    // p and from points towards the nearest dab (where the surface grows over the background); the closest landing.
    vec2 toward = vec2(0.0);
    float near = 1e30;
    for (int i = 0; i < uCount; ++i) {
        vec2 c = toPixel(uDabC[i].xyz);
        if (distance(c, p) < near) near = distance(c, p), toward = c - p;
    }
    vec2 best = vec2(-1.0);
    float bestErr = 4.0;
    vec3 g;
    for (int s = 0; s < 4 && bestErr > 0.04; ++s) {
        vec2 q = p + toward * (0.12 * float(s));
        for (int k = 0; k < 16; ++k) {
            ivec2 iq = ivec2(floor(q + 0.5));
            if (!surface(iq)) break;
            vec3 P = viewPos(iq);
            vec2 err = toPixel(P + displace(P, vec3(0.0), false, g)) - p;
            float e = dot(err, err);
            if (e < bestErr) bestErr = e, best = q - err;
            if (e < 0.04) break;
            q -= err * (k < 8 ? 1.0 : 0.5);
        }
    }
    if (best.x < 0.0) {
        if (!surface(ip)) discard; // background stays as drawn
        best = p;
    }
    ivec2 iq = ivec2(floor(best + 0.5));
    vec3 n0 = normalAt(iq);
    displace(viewPos(iq), n0, true, g);
    vec3 n1 = normalize(n0 - g);
    vec2 ndc = (gl_FragCoord.xy - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec3 v = normalize(vec3(-ndc / uProjScale, 1.0)); // the mesh shader's viewRay
    vec3 ratio = lit(n1, v) / max(lit(n0, v), vec3(1e-3));
    vec4 c = texture(uColor, (best + 0.5) / uSize);
    fragColor = vec4(pow(pow(c.rgb, vec3(2.2)) * ratio, vec3(1.0 / 2.2)), 1.0);
}
)";

GLuint compile(GLenum type, const char* src) {
    GLuint s = gl::CreateShader(type);
    gl::ShaderSource(s, 1, &src, nullptr);
    gl::CompileShader(s);
    return s;
}

} // namespace

ScreenStroke::~ScreenStroke() = default; // (GL objects go in release(), with the context current)

void ScreenStroke::release() {
    if (prog_) gl::DeleteProgram(prog_);
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
    if (color_) gl::DeleteTextures(1, &color_);
    if (depth_) gl::DeleteTextures(1, &depth_);
    prog_ = vao_ = fbo_ = color_ = depth_ = 0;
    w_ = h_ = 0;
}

bool ScreenStroke::ensure(int width, int height) {
    if (failed_) return false;
    if (!prog_) {
        GLuint vs = compile(GL_VERTEX_SHADER, kVS), fs = compile(GL_FRAGMENT_SHADER, kFS);
        prog_ = gl::CreateProgram();
        gl::AttachShader(prog_, vs);
        gl::AttachShader(prog_, fs);
        gl::LinkProgram(prog_);
        GLint ok = 0;
        gl::GetProgramiv(prog_, GL_LINK_STATUS, &ok);
        gl::DeleteShader(vs);
        gl::DeleteShader(fs);
        if (!ok) {
            failed_ = true;
            return false;
        }
        gl::GenVertexArrays(1, &vao_);
    }
    if (fbo_ && width == w_ && height == h_) return true;
    if (fbo_) {
        gl::DeleteFramebuffers(1, &fbo_);
        gl::DeleteTextures(1, &color_);
        gl::DeleteTextures(1, &depth_);
    }
    gl::GenTextures(1, &color_);
    gl::BindTexture(GL_TEXTURE_2D, color_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    gl::GenTextures(1, &depth_);
    gl::BindTexture(GL_TEXTURE_2D, depth_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), width, height, 0, kDepthComponent, GL_FLOAT, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::GenFramebuffers(1, &fbo_);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
    const bool ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    w_ = width, h_ = height;
    if (!ok) failed_ = true;
    return ok;
}

bool ScreenStroke::apply(const GhostStroke& g, GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::mat4& view,
                         const glm::mat4& proj, const glm::vec4& viewport, GLuint litsphere, const glm::mat3& lightRot) {
    if (!supports(g) || !litsphere || !ensure(width, height)) return false;
    // The pass's inputs: the resolved colour and the view's depth (a multisample depth resolves by nearest sample).
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, kDepthBit, GL_NEAREST);
    // The dabs in view space, and the screen rectangle they reach (grown: the surface may move past the radius).
    std::vector<glm::vec4> c, n, a;
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    const float sign = g.invert ? -1.0f : 1.0f;
    for (const GhostDab& d : g.dabs) {
        if (c.size() >= 64) break;
        const glm::vec3 cv = glm::vec3(view * glm::vec4(d.center, 1.0f));
        const glm::vec3 nv = glm::normalize(glm::mat3(view) * d.normal);
        c.emplace_back(cv, d.radius);
        n.emplace_back(nv, sign * d.strength);
        a.emplace_back(glm::vec3(view * glm::vec4(d.areaCenter, 1.0f)), d.weight);
        const glm::vec4 cc = proj * glm::vec4(cv, 1.0f);
        if (cc.w <= 0.0f) continue;
        const float sx = viewport.x + (cc.x / cc.w * 0.5f + 0.5f) * viewport.z, sy = viewport.y + (cc.y / cc.w * 0.5f + 0.5f) * viewport.w;
        const float rp = 1.5f * d.radius * proj[1][1] / cc.w * 0.5f * viewport.w + 2.0f;
        x0 = std::min(x0, sx - rp), y0 = std::min(y0, sy - rp), x1 = std::max(x1, sx + rp), y1 = std::max(y1, sy + rp);
    }
    if (c.empty() || x1 <= x0) return false;
    gl::BindFramebuffer(GL_FRAMEBUFFER, resolveFbo);
    gl::Viewport(0, 0, width, height);
    gl::Enable(GL_SCISSOR_TEST);
    const int sx0 = std::max(0, int(x0)), sy0 = std::max(0, int(y0));
    gl::Scissor(sx0, sy0, std::min(width, int(x1) + 1) - sx0, std::min(height, int(y1) + 1) - sy0);
    gl::Disable(GL_DEPTH_TEST);
    gl::UseProgram(prog_);
    auto at = [&](const char* name) { return gl::GetUniformLocation(prog_, name); };
    gl::Uniform1i(at("uColor"), 0);
    gl::Uniform1i(at("uDepth"), 1);
    gl::Uniform1i(at("uLitSphereTex"), 2);
    const glm::mat4 invProj = glm::inverse(proj);
    gl::UniformMatrix4fv(at("uInvProj"), 1, GL_FALSE, glm::value_ptr(invProj));
    gl::UniformMatrix4fv(at("uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    gl::UniformMatrix3fv(at("uLightRot"), 1, GL_FALSE, glm::value_ptr(lightRot));
    gl::Uniform4fv(at("uViewport"), 1, glm::value_ptr(viewport));
    gl::Uniform2f(at("uProjScale"), proj[0][0], proj[1][1]);
    gl::Uniform2f(at("uSize"), float(width), float(height));
    gl::Uniform1f(at("uFocal"), g.focal);
    gl::Uniform1i(at("uCount"), GLint(c.size()));
    gl::Uniform4fv(at("uDabC"), GLsizei(c.size()), glm::value_ptr(c[0]));
    gl::Uniform4fv(at("uDabN"), GLsizei(n.size()), glm::value_ptr(n[0]));
    gl::Uniform4fv(at("uDabA"), GLsizei(a.size()), glm::value_ptr(a[0]));
    gl::Uniform1i(at("uKind"), g.kind == GhostKind::Clay ? 2 : 1);
    gl::ActiveTexture(GL_TEXTURE0 + 2);
    gl::BindTexture(GL_TEXTURE_2D, litsphere);
    gl::ActiveTexture(GL_TEXTURE0 + 1);
    gl::BindTexture(GL_TEXTURE_2D, depth_);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::BindTexture(GL_TEXTURE_2D, color_);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

// ---------------------------------------------------------------------------

namespace {

constexpr GLenum kR32F = 0x822E, kRed = 0x1903, kRgba16UI = 0x8D76, kRgbaInteger = 0x8D99;

const char* kPictureFS = R"(#version 330 core
uniform sampler2D uColor, uDepth, uMoved, uLitSphereTex, uFront; // uFront: of all Parts, uDepth: of the one that moves
uniform mat4 uInvProj;
uniform mat3 uLightRot;
uniform vec4 uViewport; // x, y, w, h in target pixels
uniform vec2 uProjScale;
uniform float uF;       // pixels per unit of depth (orthographic), or the focal length in pixels
uniform bool uOrtho;
out vec4 fragColor;
ivec2 inside(ivec2 p) { return clamp(p, ivec2(uViewport.xy), ivec2(uViewport.xy + uViewport.zw) - 1); }
vec3 viewPos(ivec2 p) {
    p = inside(p);
    float d = texelFetch(uDepth, p, 0).r;
    vec2 ndc = (vec2(p) + 0.5 - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec4 q = uInvProj * vec4(ndc, d * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
vec3 movedPos(ivec2 p, vec3 P) {
    float m = texelFetch(uMoved, inside(p) - ivec2(uViewport.xy), 0).r;
    return uOrtho ? P + vec3(0.0, 0.0, m / uF) : P * exp(-m / uF);
}
vec3 facingEye(vec3 n, vec3 P) { n = normalize(n); return dot(n, uOrtho ? vec3(0.0, 0.0, -1.0) : P) > 0.0 ? -n : n; }
vec3 lit(vec3 n, vec3 v) {
    vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
    vec3 by = cross(v, bx);
    vec3 ln = transpose(uLightRot) * n;
    vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
    return pow(texture(uLitSphereTex, uv).rgb, vec3(2.2));
}
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    float own = texelFetch(uDepth, p, 0).r;
    if (own >= 1.0) discard; // the background stays
    if (texelFetch(uFront, p, 0).r < own - 3e-7) discard; // so does another Part in front
    // Both normals from the same pixels, over baselines of 1 to 3, each pair left out across a jump in depth.
    vec3 P = viewPos(p), s0 = vec3(0.0), s1 = vec3(0.0);
    float jump = (uOrtho ? 1.0 / uF : abs(P.z) / uF) * 10.0;
    for (int k = 1; k <= 3; ++k) {
        ivec2 pl = p - ivec2(k, 0), pr = p + ivec2(k, 0), pd = p - ivec2(0, k), pu = p + ivec2(0, k);
        vec3 l = viewPos(pl), r = viewPos(pr), d = viewPos(pd), u = viewPos(pu);
        if (abs(l.z - P.z) > jump * float(k)) l = P, pl = p;
        if (abs(r.z - P.z) > jump * float(k)) r = P, pr = p;
        if (abs(d.z - P.z) > jump * float(k)) d = P, pd = p;
        if (abs(u.z - P.z) > jump * float(k)) u = P, pu = p;
        if (pl == pr || pd == pu) continue;
        s0 += cross(r - l, u - d);
        s1 += cross(movedPos(pr, r) - movedPos(pl, l), movedPos(pu, u) - movedPos(pd, d));
    }
    vec4 c = texelFetch(uColor, p, 0);
    if (dot(s0, s0) < 1e-30 || dot(s1, s1) < 1e-30) {
        fragColor = vec4(c.rgb, 1.0);
        return;
    }
    vec2 ndc = (gl_FragCoord.xy - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec3 v = uOrtho ? vec3(0.0, 0.0, 1.0) : normalize(vec3(-ndc / uProjScale, 1.0)); // the mesh shader's viewRay
    vec3 ratio = lit(facingEye(s1, P), v) / max(lit(facingEye(s0, P), v), vec3(1e-3));
    fragColor = vec4(pow(pow(c.rgb, vec3(2.2)) * ratio, vec3(1.0 / 2.2)), 1.0);
}
)";

} // namespace

void ScreenPicture::release() {
    dropProgram(making_);
    surface_.release();
    forget();
    if (prog_) gl::DeleteProgram(prog_);
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
    prog_ = vao_ = 0;
}

void ScreenPicture::forget() {
    surface_.forget();
    if (there_) gl::DeleteSync(there_), there_ = nullptr;
    if (asked_) gl::DeleteBuffers(1, &asked_), asked_ = 0;
    askedBytes_ = 0;
    for (GLuint* f : {&fbo_, &factsFbo_, &aloneFbo_, &behindFbo_})
        if (*f) gl::DeleteFramebuffers(1, f), *f = 0;
    for (GLuint* t : {&color_, &depth_, &moved_, &facts_, &tint_, &alone_, &behind_, &behindDepth_})
        if (*t) gl::DeleteTextures(1, t), *t = 0;
    factsW_ = factsH_ = aloneW_ = aloneH_ = behindW_ = behindH_ = w_ = h_ = 0;
    byDabs_ = hasFacts_ = byItself_ = hasBehind_ = movedReady_ = false;
    movedFor_ = glm::ivec2(0), rect_ = glm::ivec4(0);
}

size_t ScreenPicture::bytes() const {
    const auto of = [](int w, int h, size_t each) { return size_t(w) * size_t(h) * each; };
    return askedBytes_ + of(w_, h_, 4 + 4) + of(movedFor_.x, movedFor_.y, 4) + of(factsW_, factsH_, 8 + 8) + of(aloneW_, aloneH_, 4) + of(behindW_, behindH_, 4 + 4) + surface_.bytes();
}

constexpr GLenum kPackBuffer = 0x88EB; // GL_PIXEL_PACK_BUFFER

void ScreenPicture::hand() {
    if (!prog_ && !making_.program) making_ = handProgram(kVS, kPictureFS);
    surface_.hand();
}

bool ScreenPicture::handed() const { return programDone(making_) && surface_.handed(); }

bool ScreenPicture::makeProgram() {
    if (prog_) return true;
    if (!making_.program) making_ = handProgram(kVS, kPictureFS);
    std::string error;
    prog_ = takeProgram(making_, error);
    if (!prog_) return false;
    gl::GenVertexArrays(1, &vao_);
    return true;
}

void ScreenPicture::ahead(int part, const PictureSurface::Look& look) {
    if (failed_) return;
    if (part == 0) failed_ = !makeProgram();
    else if (part <= PictureSurface::kPrograms) surface_.linkNext();
    else if (part < kMaskedPart) surface_.rehearse(look);
    else surface_.linkMasked(look);
}

bool ScreenPicture::makeOwn(int width, int height) {
    w_ = h_ = 0;
    const auto texture = [](GLuint& t, GLint format, int w, int h, GLenum from, GLenum type) {
        if (!t) gl::GenTextures(1, &t);
        gl::BindTexture(GL_TEXTURE_2D, t);
        gl::TexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, from, type, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    };
    texture(color_, GLint(GL_RGBA8), width, height, GL_RGBA, GL_UNSIGNED_BYTE);
    texture(depth_, GLint(GL_DEPTH_COMPONENT24), width, height, kDepthComponent, GL_FLOAT);
    if (!fbo_) gl::GenFramebuffers(1, &fbo_);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    w_ = width, h_ = height;
    return true;
}

bool ScreenPicture::makeFacts() {
    factsW_ = factsH_ = 0;
    for (const auto& [t, format, from, type] : {std::tuple{&facts_, kRgba16UI, kRgbaInteger, GLenum(0x1403)}, std::tuple{&tint_, GLenum(0x881A), GLenum(GL_RGBA), GLenum(0x140B)}}) {
        if (!*t) gl::GenTextures(1, t);
        gl::BindTexture(GL_TEXTURE_2D, *t);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(format), w_, h_, 0, from, type, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
    if (!factsFbo_) gl::GenFramebuffers(1, &factsFbo_);
    gl::BindFramebuffer(GL_FRAMEBUFFER, factsFbo_);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, facts_, 0);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + 1, GL_TEXTURE_2D, tint_, 0);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
    const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
    gl::DrawBuffers(2, both);
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    factsW_ = w_, factsH_ = h_;
    return true;
}

bool ScreenPicture::makeBehind() {
    behindW_ = behindH_ = 0;
    gl::ActiveTexture(GL_TEXTURE0);
    for (const auto& [t, format, from, type] : {std::tuple{&behind_, GLint(GL_RGBA8), GLenum(GL_RGBA), GLenum(GL_UNSIGNED_BYTE)},
                                                std::tuple{&behindDepth_, GLint(GL_DEPTH_COMPONENT24), GLenum(kDepthComponent), GLenum(GL_FLOAT)}}) {
        if (!*t) gl::GenTextures(1, t);
        gl::BindTexture(GL_TEXTURE_2D, *t);
        gl::TexImage2D(GL_TEXTURE_2D, 0, format, w_, h_, 0, from, type, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
    if (!behindFbo_) gl::GenFramebuffers(1, &behindFbo_);
    gl::BindFramebuffer(GL_FRAMEBUFFER, behindFbo_);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, behind_, 0);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, behindDepth_, 0);
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    behindW_ = w_, behindH_ = h_;
    return true;
}

bool ScreenPicture::atHand(int width, int height, const glm::ivec2& picture, bool behind) {
    if (failed_ || width <= 0 || height <= 0) return true;
    if (!prog_) return failed_ = !makeProgram();
    const auto taken = [](bool whole, GLbitfield what) { // (a driver takes the memory at the first use, not at the asking)
        if (whole) {
            gl::Disable(GL_SCISSOR_TEST);
            gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            gl::DepthMask(GL_TRUE);
            gl::Clear(what);
        }
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        return !whole; // (not to be had: what comes next does without it, as at a press)
    };
    gl::ActiveTexture(GL_TEXTURE0);
    if (!fbo_ || w_ != width || h_ != height) return failed_ = taken(makeOwn(width, height), GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (factsW_ != w_ || factsH_ != h_) {
        const bool whole = makeFacts();
        if (whole) { // (whole numbers: glClear is not for them)
            const GLuint none[4] = {};
            const GLfloat clear[4] = {};
            gl::Disable(GL_SCISSOR_TEST);
            gl::ClearBufferuiv(0x1800 /* GL_COLOR */, 0, none);
            gl::ClearBufferfv(0x1800 /* GL_COLOR */, 1, clear);
        }
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        return !whole;
    }
    if (behind && (!behindFbo_ || behindW_ != w_ || behindH_ != h_)) return taken(makeBehind(), GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return surface_.atHand({w_, h_}, picture);
}

// SF_PICTURE_AHEAD=begun: what was begun on the card ahead is begun again at the press and compared; begun-old: and never thrown away (the control, which must see an old one).
static std::string_view aheadTest() {
    static const char* v = std::getenv("SF_PICTURE_AHEAD");
    return v ? v : "";
}

// What a stroke may have been begun on ahead is no more.
void ScreenPicture::drawnOver() {
    if (aheadTest() != "begun-old") surface_.stale();
}

bool ScreenPicture::take(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, const std::function<bool()>& facts) {
    static const bool never = [] { const char* v = std::getenv("SF_PICTURE_FAIL"); return v && *v == '1'; }(); // (tests: a driver that can't)
    if (never) failed_ = true;
    if (failed_) return false;
    if (failed_ || !drawFbo || !resolveFbo || rect.z <= 0 || rect.w <= 0) return false;
    if (!makeProgram()) return failed_ = true, false;
    gl::ActiveTexture(GL_TEXTURE0);
    if ((!fbo_ || w_ != width || h_ != height) && !makeOwn(width, height)) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        return failed_ = true, false;
    }
    byDabs_ = byItself_ = hasBehind_ = false;
    drawnOver();
    movedReady_ = false;
    rect_ = rect;
    painted_ = glm::ivec4(0);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, kDepthBit, GL_NEAREST);
    hasFacts_ = facts && drawFacts(facts);
    if (facts && !hasFacts_) { // (its depth may be half drawn)
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
        gl::Disable(GL_SCISSOR_TEST);
        gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, kDepthBit, GL_NEAREST);
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void ScreenPicture::ask() {
    askedBytes_ = size_t(rect_.z) * size_t(rect_.w) * sizeof(float);
    if (there_) gl::DeleteSync(there_), there_ = nullptr;
    if (!asked_) gl::GenBuffers(1, &asked_);
    gl::BindBuffer(kPackBuffer, asked_);
    gl::BufferData(kPackBuffer, GLsizeiptr(askedBytes_), nullptr, 0x88E1 /* GL_STREAM_READ */);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl::ReadPixels(rect_.x, rect_.y, rect_.z, rect_.w, kDepthComponent, GL_FLOAT, nullptr);
    gl::BindBuffer(kPackBuffer, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    there_ = gl::FenceSync(0x9117 /* GL_SYNC_GPU_COMMANDS_COMPLETE */, 0);
}

bool ScreenPicture::read(std::vector<float>& depth, bool wait) {
    if (!there_) return false;
    const GLenum state = gl::ClientWaitSync(there_, 1 /* GL_SYNC_FLUSH_COMMANDS_BIT */, wait ? 2000000000u : 0u);
    if (state == 0x911B /* GL_TIMEOUT_EXPIRED */ && !wait) return false;
    gl::DeleteSync(there_), there_ = nullptr;
    gl::BindBuffer(kPackBuffer, asked_);
    const void* from = gl::MapBufferRange(kPackBuffer, 0, GLsizeiptr(askedBytes_), 1 /* GL_MAP_READ_BIT */);
    if (from) {
        depth.resize(askedBytes_ / sizeof(float));
        std::memcpy(depth.data(), from, askedBytes_);
        gl::UnmapBuffer(kPackBuffer);
    }
    gl::BindBuffer(kPackBuffer, 0);
    return from != nullptr;
}

std::array<std::vector<uint8_t>, 5> ScreenPicture::all() const {
    std::array<std::vector<uint8_t>, 5> out;
    const size_t n = size_t(rect_.z) * size_t(rect_.w);
    const auto get = [&](std::vector<uint8_t>& to, GLuint fbo, GLenum attachment, size_t each, GLenum format, GLenum type) {
        to.resize(n * each);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        if (attachment) gl::ReadBuffer(attachment);
        gl::ReadPixels(rect_.x, rect_.y, rect_.z, rect_.w, format, type, to.data());
        if (attachment) gl::ReadBuffer(GL_COLOR_ATTACHMENT0);
    };
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    get(out[0], fbo_, GL_COLOR_ATTACHMENT0, 4, GL_RGBA, GL_UNSIGNED_BYTE);
    if (hasFacts_) get(out[1], factsFbo_, GL_COLOR_ATTACHMENT0, 8, kRgbaInteger, 0x1403), get(out[2], factsFbo_, GL_COLOR_ATTACHMENT0 + 1, 16, GL_RGBA, GL_FLOAT);
    if (hasBehind_) get(out[3], behindFbo_, GL_COLOR_ATTACHMENT0, 4, GL_RGBA, GL_UNSIGNED_BYTE), get(out[4], behindFbo_, 0, 4, kDepthComponent, GL_FLOAT);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return out;
}

bool ScreenPicture::hold(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, std::vector<float>& depth,
                         const std::function<bool()>& facts, std::vector<uint8_t>* takes) {
    if (takes) takes->clear();
    if (!take(drawFbo, resolveFbo, width, height, rect, facts)) return false;
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    depth.resize(size_t(rect.z) * size_t(rect.w));
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl::ReadPixels(rect.x, rect.y, rect.z, rect.w, kDepthComponent, GL_FLOAT, depth.data());
    if (takes && hasFacts_) {
        std::vector<uint16_t> four(depth.size() * 4);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, factsFbo_);
        gl::ReadPixels(rect.x, rect.y, rect.z, rect.w, kRgbaInteger, 0x1403, four.data());
        takes->resize(depth.size());
        for (size_t i = 0; i < takes->size(); ++i) (*takes)[i] = uint8_t(255 - (four[4 * i + 2] & 255));
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return gl::GetError() == GL_NO_ERROR;
}

bool ScreenPicture::drawFacts(const std::function<bool()>& draw) {
    if ((factsW_ != w_ || factsH_ != h_) && !makeFacts()) return false;
    gl::BindFramebuffer(GL_FRAMEBUFFER, factsFbo_);
    gl::Disable(GL_SCISSOR_TEST);
    gl::Disable(GL_BLEND);
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::DepthMask(GL_TRUE);
    gl::Clear(GL_DEPTH_BUFFER_BIT); // (the colours are read only where the depth says something was drawn)
    return draw() && gl::GetError() == GL_NO_ERROR;
}

static bool neverByDabs() {
    static const bool never = [] { const char* v = std::getenv("SF_PICTURE_FAIL"); return v && *v == '2'; }(); // (tests: a driver that can't do this alone)
    return never;
}

PictureSurface::Held ScreenPicture::heldFor(const glm::mat4& view, const glm::mat4& proj, bool weights) const {
    PictureSurface::Held h;
    h.color = color_, h.depth = depth_, h.width = w_, h.height = h_, h.rect = rect_, h.view = view, h.proj = proj;
    if (hasFacts_) h.facts = facts_, h.tint = tint_, h.weights = weights;
    if (hasBehind_) h.behind = behind_, h.behindDepth = behindDepth_;
    return h;
}

bool ScreenPicture::byDabs(const glm::mat4& view, const glm::mat4& proj, bool weights) {
    if (neverByDabs()) {
        neverByDabs_ = true;
        return byDabs_ = false;
    }
    const PictureSurface::Held held = heldFor(view, proj, weights);
    if (fbo_ && aheadTest().starts_with("begun") && surface_.begunPieces() == PictureSurface::kPieces) {
        const bool found = surface_.begin(held); // (as at any press: what was begun ahead)
        const std::vector<float> ahead = surface_.begunWith();
        surface_.stale();
        const bool now = surface_.begin(held);
        SDL_Log("picture stroke: begun on the card ahead beside begun now: %s, %zu numbers", found && now && !ahead.empty() && ahead == surface_.begunWith() ? "alike to the bit" : "NOT THE SAME", ahead.size());
        return byDabs_ = now;
    }
    return byDabs_ = fbo_ && surface_.begin(held);
}

bool ScreenPicture::byDabsAhead(const glm::mat4& view, const glm::mat4& proj, bool weights, int side) {
    return neverByDabs() || !fbo_ || surface_.beginAhead(heldFor(view, proj, weights), side);
}

bool ScreenPicture::holdAlone(GLuint drawFbo, std::vector<float>& depth) {
    drawnOver();
    if (!alone_ || aloneW_ != w_ || aloneH_ != h_) {
        gl::ActiveTexture(GL_TEXTURE0);
        if (!alone_) gl::GenTextures(1, &alone_);
        gl::BindTexture(GL_TEXTURE_2D, alone_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), w_, h_, 0, kDepthComponent, GL_FLOAT, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        if (!aloneFbo_) gl::GenFramebuffers(1, &aloneFbo_);
        gl::BindFramebuffer(GL_FRAMEBUFFER, aloneFbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, alone_, 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0); // (never drawn to: some drivers want one)
        const bool whole = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!whole) return failed_ = true, false;
        aloneW_ = w_, aloneH_ = h_;
    }
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, aloneFbo_);
    gl::BlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, kDepthBit, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, aloneFbo_);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl::ReadPixels(rect_.x, rect_.y, rect_.z, rect_.w, kDepthComponent, GL_FLOAT, depth.data());
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return byItself_ = gl::GetError() == GL_NO_ERROR;
}

bool ScreenPicture::holdBehind(GLuint drawFbo, GLuint resolveFbo) {
    drawnOver();
    if ((!behindFbo_ || behindW_ != w_ || behindH_ != h_) && !makeBehind()) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, behindFbo_);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo);
    gl::BlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
    gl::BlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, kDepthBit, GL_NEAREST);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return hasBehind_ = gl::GetError() == GL_NO_ERROR;
}

void ScreenPicture::nothingMoved() {
    if (movedReady_ || rect_.z <= 0 || rect_.w <= 0) return;
    const std::vector<float> zero(size_t(rect_.z) * size_t(rect_.w), 0.0f);
    gl::ActiveTexture(GL_TEXTURE0);
    if (!moved_) gl::GenTextures(1, &moved_);
    gl::BindTexture(GL_TEXTURE_2D, moved_);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (movedFor_ != glm::ivec2(rect_.z, rect_.w)) {
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kR32F), rect_.z, rect_.w, 0, kRed, GL_FLOAT, zero.data());
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        movedFor_ = glm::ivec2(rect_.z, rect_.w);
    } else {
        gl::TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, rect_.z, rect_.w, kRed, GL_FLOAT, zero.data());
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
    movedReady_ = true;
}

void ScreenPicture::setMoved(const float* moved, int x0, int y0, int x1, int y1, float pixelsPerDepth, bool ortho) {
    f_ = pixelsPerDepth, ortho_ = ortho;
    if (x0 >= x1 || y0 >= y1) return;
    nothingMoved();
    if (!moved_) return;
    gl::ActiveTexture(GL_TEXTURE0);
    gl::BindTexture(GL_TEXTURE_2D, moved_);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl::PixelStorei(GL_UNPACK_ROW_LENGTH, rect_.z);
    gl::TexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x1 - x0, y1 - y0, kRed, GL_FLOAT, moved + size_t(y0) * size_t(rect_.z) + size_t(x0));
    gl::PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    if (painted_.x >= painted_.z) painted_ = {x0, y0, x1, y1};
    else painted_ = {std::min(painted_.x, x0), std::min(painted_.y, y0), std::max(painted_.z, x1), std::max(painted_.w, y1)};
}

void ScreenPicture::bind(GLuint prog, const glm::mat4& proj, GLuint litsphere, const glm::mat3& lightRot) {
    gl::UseProgram(prog);
    auto at = [&](const char* name) { return gl::GetUniformLocation(prog, name); };
    gl::Uniform1i(at("uColor"), 0);
    gl::Uniform1i(at("uDepth"), 1);
    gl::Uniform1i(at("uLitSphereTex"), 2);
    gl::Uniform1i(at("uMoved"), 3);
    gl::Uniform1i(at("uFront"), 4);
    gl::UniformMatrix4fv(at("uInvProj"), 1, GL_FALSE, glm::value_ptr(glm::inverse(proj)));
    gl::UniformMatrix3fv(at("uLightRot"), 1, GL_FALSE, glm::value_ptr(lightRot));
    gl::Uniform4fv(at("uViewport"), 1, glm::value_ptr(glm::vec4(rect_)));
    gl::Uniform2f(at("uProjScale"), proj[0][0], proj[1][1]);
    gl::Uniform1f(at("uF"), f_);
    gl::Uniform1i(at("uOrtho"), ortho_ ? 1 : 0);
    const GLuint textures[5] = {color_, byItself_ ? alone_ : depth_, litsphere, moved_, depth_};
    for (int k = 4; k >= 0; --k) {
        gl::ActiveTexture(GL_TEXTURE0 + GLenum(k));
        gl::BindTexture(GL_TEXTURE_2D, textures[k]);
    }
}

bool ScreenPicture::draw(GLuint target, const glm::mat4& proj, const PictureSurface::Look& look, bool unlit) {
    if (!fbo_ || !prog_ || !look.material.drawable() || (!unlit && !(look.plain() || (byDabs_ && (hasFacts_ || !look.needsPixels()))))) return false;
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, target);
    gl::BlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (byDabs_) return surface_.draw(target, look, unlit);
    // (unlit: nothing is shaded anew, and here only the shading follows the dabs: the held colour as it is)
    if (unlit || painted_.x >= painted_.z) return true;
    gl::BindFramebuffer(GL_FRAMEBUFFER, target);
    gl::Viewport(0, 0, w_, h_);
    gl::Enable(GL_SCISSOR_TEST);
    // (3 pixels more: the normals reach that far)
    const int x0 = std::max(painted_.x - 3, 0), y0 = std::max(painted_.y - 3, 0), x1 = std::min(painted_.z + 3, rect_.z), y1 = std::min(painted_.w + 3, rect_.w);
    gl::Scissor(rect_.x + x0, rect_.y + y0, x1 - x0, y1 - y0);
    gl::Disable(GL_DEPTH_TEST);
    nothingMoved();
    bind(prog_, proj, look.material.litsphere, look.material.lightRot);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::Disable(GL_SCISSOR_TEST);
    return true;
}

} // namespace sf
