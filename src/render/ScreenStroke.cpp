// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/ScreenStroke.h"

#include <glm/gtc/type_ptr.hpp>

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace sf {

namespace {

constexpr GLenum kDepthComponent = 0x1902;
constexpr GLbitfield kDepthBit = 0x00000100;
#ifdef SF_GLES
constexpr GLenum kDepthType = GL_UNSIGNED_INT; // (ES takes no other for DEPTH_COMPONENT24: Occlusion.cpp)
#else
constexpr GLenum kDepthType = GL_FLOAT;
#endif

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
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), width, height, 0, kDepthComponent, kDepthType, nullptr);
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

constexpr GLenum kR32F = 0x822E, kRed = 0x1903;

const char* kPictureFS = R"(#version 330 core
uniform sampler2D uColor, uDepth, uMoved, uLitSphereTex;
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
    if (texelFetch(uDepth, p, 0).r >= 1.0) discard; // the background stays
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

// One quad per 2 x 2 pixels of what moved, none across a step in depth.
const char* kTurnedVS = R"(#version 330 core
uniform sampler2D uDepth, uMoved;
uniform mat4 uInvProj, uTurn, uToProj;
uniform vec4 uViewport;
uniform float uF;
uniform bool uOrtho;
uniform vec4 uBox; // x, y, quads across
flat out ivec2 vPixel;
out float vMoved;
out vec3 vNormal, vFirst, vAt;
ivec2 inside(ivec2 p) { return clamp(p, ivec2(uViewport.xy), ivec2(uViewport.xy + uViewport.zw) - 1); }
float movedAt(ivec2 p) { return texelFetch(uMoved, inside(p) - ivec2(uViewport.xy), 0).r; }
vec3 viewPos(ivec2 p) {
    p = inside(p);
    vec2 ndc = (vec2(p) + 0.5 - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec4 q = uInvProj * vec4(ndc, texelFetch(uDepth, p, 0).r * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
vec3 movedPos(ivec2 p) {
    vec3 P = viewPos(p);
    float m = movedAt(p);
    return uOrtho ? P + vec3(0.0, 0.0, m / uF) : P * exp(-m / uF);
}
vec3 toEye(vec3 n, vec3 P) { return dot(n, uOrtho ? vec3(0.0, 0.0, -1.0) : P) > 0.0 ? -n : n; }
void main() {
    const ivec2 kCorner[6] = ivec2[6](ivec2(0, 0), ivec2(2, 0), ivec2(2, 2), ivec2(0, 0), ivec2(2, 2), ivec2(0, 2));
    int quad = gl_VertexID / 6;
    int across = int(uBox.z);
    ivec2 at = ivec2(uViewport.xy) + ivec2(uBox.xy) + 2 * ivec2(quad % across, quad / across);
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0); // (outside)
    vPixel = at;
    vMoved = 0.0, vNormal = vFirst = vec3(0.0, 0.0, 1.0), vAt = vec3(0.0);
    float lo = 1.0, any = 0.0;
    vec2 z = vec2(1e30, -1e30);
    for (int k = 0; k < 4; ++k) {
        ivec2 c = inside(at + 2 * ivec2(k & 1, k >> 1));
        if (texelFetch(uDepth, c, 0).r >= 1.0) return;
        float d = movedPos(c).z;
        z = vec2(min(z.x, d), max(z.y, d));
        any = max(any, abs(movedAt(c)));
    }
    if (any < 0.25 || z.y - z.x > (uOrtho ? 1.0 / uF : abs(z.y) / uF) * 24.0) return;
    ivec2 p = inside(at + kCorner[gl_VertexID % 6]);
    vec3 P = movedPos(p);
    vec3 n = cross(movedPos(p + ivec2(2, 0)) - movedPos(p - ivec2(2, 0)), movedPos(p + ivec2(0, 2)) - movedPos(p - ivec2(0, 2)));
    vec3 f = cross(viewPos(p + ivec2(2, 0)) - viewPos(p - ivec2(2, 0)), viewPos(p + ivec2(0, 2)) - viewPos(p - ivec2(0, 2)));
    vFirst = normalize(toEye(f, P));
    vNormal = mat3(uTurn) * normalize(toEye(n, P));
    vMoved = movedAt(p);
    vec4 q = uTurn * vec4(P, 1.0);
    vAt = q.xyz;
    gl_Position = uToProj * q;
}
)";
const char* kTurnedFS = R"(#version 330 core
uniform sampler2D uColor, uLitSphereTex;
uniform mat3 uLightRot;
uniform vec4 uViewport;
uniform vec2 uProjScale;
uniform bool uOrtho;
flat in ivec2 vPixel;
in float vMoved;
in vec3 vNormal, vFirst, vAt;
out vec4 fragColor;
vec3 lit(vec3 n, vec3 v) {
    vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
    vec3 by = cross(v, bx);
    vec3 ln = transpose(uLightRot) * n;
    vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
    return pow(texture(uLitSphereTex, uv).rgb, vec3(2.2));
}
void main() {
    if (abs(vMoved) < 0.25) discard; // the mesh shows it
    vec2 ndc = (vec2(vPixel) + 0.5 - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec3 v0 = uOrtho ? vec3(0.0, 0.0, 1.0) : normalize(vec3(-ndc / uProjScale, 1.0));
    vec3 v = uOrtho ? vec3(0.0, 0.0, 1.0) : normalize(-vAt), n = normalize(vNormal);
    if (dot(n, v) <= 0.0) discard; // turned away: nothing is known of its back
    vec3 ratio = lit(n, v) / max(lit(normalize(vFirst), v0), vec3(1e-3));
    fragColor = vec4(pow(pow(texelFetch(uColor, vPixel, 0).rgb, vec3(2.2)) * clamp(ratio, 0.0, 8.0), vec3(1.0 / 2.2)), 1.0);
}
)";

// A depth's 32 bits as four bytes of colour: the one read every OpenGL ES driver takes (RGBA, UNSIGNED_BYTE), at 4 bytes a pixel.
const char* kBitsFS = R"(#version 330 core
uniform sampler2D uDepth;
uniform vec2 uAt;
out vec4 fragColor;
void main() {
    uint b = floatBitsToUint(texelFetch(uDepth, ivec2(gl_FragCoord.xy) + ivec2(uAt), 0).r);
    fragColor = vec4(float(b & 255u), float((b >> 8) & 255u), float((b >> 16) & 255u), float(b >> 24)) / 255.0;
}
)";

constexpr GLenum kPackBuffer = 0x88EB, kStreamRead = 0x88E1, kDither = 0x0BD0, kViewport = 0x0BA2;
constexpr GLbitfield kMapRead = 0x0001;

// The read by a colour target and a buffer (SF_PICTURE_ES=1: tests on desktop OpenGL).
bool readsColour() {
#ifdef SF_GLES
    return true;
#else
    static const bool on = [] { const char* v = std::getenv("SF_PICTURE_ES"); return v && *v == '1'; }();
    return on;
#endif
}

GLuint linkPicture(const char* vsText, const char* fsText) {
    GLuint vs = compile(GL_VERTEX_SHADER, vsText), fs = compile(GL_FRAGMENT_SHADER, fsText);
    const GLuint p = gl::CreateProgram();
    gl::AttachShader(p, vs);
    gl::AttachShader(p, fs);
    gl::LinkProgram(p);
    GLint ok = 0;
    gl::GetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char text[512] = "";
        gl::GetProgramInfoLog(p, GLsizei(sizeof text), nullptr, text);
        SDL_Log("picture stroke: a shader of it does not link: %s", text);
    }
    gl::DeleteShader(vs);
    gl::DeleteShader(fs);
    if (ok) return p;
    gl::DeleteProgram(p);
    return 0;
}

} // namespace

bool ScreenPicture::cannot(const char* what) {
    SDL_Log("picture stroke: not on this graphics driver (%s)", what);
    cancelRead();
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    failed_ = true;
    return false;
}

void ScreenPicture::cancelRead() {
    if (fence_) gl::DeleteSync(fence_);
    fence_ = nullptr;
}

void ScreenPicture::prepare() {
    if (!readsColour() || failed_) return;
    if (!prog_) {
        if (!(prog_ = linkPicture(kVS, kPictureFS))) cannot("the picture's pass");
    } else if (!bitsProg_) {
        if (!(bitsProg_ = linkPicture(kVS, kBitsFS))) cannot("the depth pass");
    } else if (!turned_ && !turnedFailed_) turnedFailed_ = !(turned_ = linkPicture(kTurnedVS, kTurnedFS));
}

bool ScreenPicture::startRead(const glm::ivec4& rect) {
    if (!bitsProg_ && !(bitsProg_ = linkPicture(kVS, kBitsFS))) return cannot("the depth pass");
    if (!bitsFbo_ || bitsSize_ != glm::ivec2(rect.z, rect.w)) {
        if (!bits_) gl::GenTextures(1, &bits_);
        gl::BindTexture(GL_TEXTURE_2D, bits_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), rect.z, rect.w, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::BindTexture(GL_TEXTURE_2D, 0);
        if (!bitsFbo_) gl::GenFramebuffers(1, &bitsFbo_);
        gl::BindFramebuffer(GL_FRAMEBUFFER, bitsFbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bits_, 0);
        if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return cannot("its target");
        if (!buffer_) gl::GenBuffers(1, &buffer_);
        gl::BindBuffer(kPackBuffer, buffer_);
        gl::BufferData(kPackBuffer, GLsizeiptr(rect.z) * rect.w * 4, nullptr, kStreamRead);
        gl::BindBuffer(kPackBuffer, 0);
        bitsSize_ = {rect.z, rect.w};
    }
    GLint viewport[4] = {}, blend = 0, depthTest = 0;
    gl::GetIntegerv(kViewport, viewport);
    gl::GetIntegerv(GL_BLEND, &blend);
    gl::GetIntegerv(GL_DEPTH_TEST, &depthTest);
    gl::BindFramebuffer(GL_FRAMEBUFFER, bitsFbo_);
    gl::Viewport(0, 0, rect.z, rect.w);
    gl::Disable(GL_SCISSOR_TEST);
    gl::Disable(GL_DEPTH_TEST);
    gl::Disable(GL_BLEND);
    gl::Disable(GL_CULL_FACE);
    gl::Disable(kDither); // (on by default: these are bits, not colours)
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::UseProgram(bitsProg_);
    gl::Uniform1i(gl::GetUniformLocation(bitsProg_, "uDepth"), 0);
    gl::Uniform2f(gl::GetUniformLocation(bitsProg_, "uAt"), float(rect.x), float(rect.y));
    gl::ActiveTexture(GL_TEXTURE0);
    gl::BindTexture(GL_TEXTURE_2D, depth_);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindBuffer(kPackBuffer, buffer_);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl::ReadPixels(0, 0, rect.z, rect.w, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); // (into the buffer: does not wait)
    gl::BindBuffer(kPackBuffer, 0);
    gl::Enable(kDither);
    if (blend) gl::Enable(GL_BLEND);
    if (depthTest) gl::Enable(GL_DEPTH_TEST);
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    if (const GLenum e = gl::GetError(); e != GL_NO_ERROR) {
        char text[32];
        SDL_snprintf(text, sizeof text, "GL error 0x%04x", unsigned(e));
        return cannot(text);
    }
#ifndef SF_GLES
    if (const char* v = std::getenv("SF_PICTURE_CHECK"); v && *v == '1') {
        check_.resize(size_t(rect.z) * size_t(rect.w));
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
        gl::ReadPixels(rect.x, rect.y, rect.z, rect.w, kDepthComponent, GL_FLOAT, check_.data());
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    }
#endif
    fence_ = gl::FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    return fence_ != nullptr || cannot("no fence");
}

bool ScreenPicture::finish(std::vector<float>& depth, bool wait) {
    if (!fence_) return false;
    // (4 ms: a view at rest is mostly there by then, and a frame is hardly late for it. Two seconds: a GPU that has stopped answering.)
    const GLenum state = gl::ClientWaitSync(fence_, GL_SYNC_FLUSH_COMMANDS_BIT, wait ? GLuint64(2'000'000'000) : GLuint64(4'000'000));
    if (state == GL_TIMEOUT_EXPIRED && !wait) return false;
    cancelRead();
    if (state == GL_TIMEOUT_EXPIRED) return false;
    if (state == GL_WAIT_FAILED) return cannot("its fence");
    const size_t bytes = size_t(bitsSize_.x) * size_t(bitsSize_.y) * 4;
    gl::BindBuffer(kPackBuffer, buffer_);
    const void* from = gl::MapBufferRange(kPackBuffer, 0, GLsizeiptr(bytes), kMapRead);
    if (from) {
        depth.resize(bytes / 4);
        std::memcpy(depth.data(), from, bytes); // (red is the lowest byte, as in a little-endian float)
    }
    const bool whole = from && gl::UnmapBuffer(kPackBuffer);
    gl::BindBuffer(kPackBuffer, 0);
    if (whole && check_.size() == depth.size()) {
        size_t off = 0, solid = 0;
        float most = 0.0f;
        for (size_t i = 0; i < depth.size(); ++i) {
            solid += depth[i] < 1.0f;
            if (depth[i] != check_[i]) ++off, most = std::max(most, std::fabs(depth[i] - check_[i]));
        }
        SDL_Log("picture stroke: check: %zu depths, %zu of the surface, %zu differ (largest %.3g)", depth.size(), solid, off, double(most));
        check_.clear();
    }
    return whole || (!from && cannot("its buffer"));
}

void ScreenPicture::release() {
    cancelRead();
    for (GLuint* p : {&prog_, &turned_, &bitsProg_})
        if (*p) gl::DeleteProgram(*p), *p = 0;
    if (bitsFbo_) gl::DeleteFramebuffers(1, &bitsFbo_);
    if (buffer_) gl::DeleteBuffers(1, &buffer_);
    if (bits_) gl::DeleteTextures(1, &bits_);
    bitsFbo_ = buffer_ = bits_ = 0;
    bitsSize_ = glm::ivec2(0);
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
    for (GLuint* t : {&color_, &depth_, &moved_})
        if (*t) gl::DeleteTextures(1, t), *t = 0;
    prog_ = vao_ = fbo_ = 0;
    w_ = h_ = 0;
    rect_ = glm::ivec4(0);
}

bool ScreenPicture::hold(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, std::vector<float>& depth, bool wait) {
    static const bool never = [] { const char* v = std::getenv("SF_PICTURE_FAIL"); return v && *v == '1'; }(); // (tests: a driver that can't)
    if (never) failed_ = true;
    if (failed_) return false;
    if (failed_ || !drawFbo || !resolveFbo || rect.z <= 0 || rect.w <= 0) return false;
    if (readsColour()) {
        cancelRead();
        for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {} // (another pass's: not a reason to call this one failed)
    }
    if (!prog_ && !(prog_ = linkPicture(kVS, kPictureFS))) return failed_ = true, false;
    if (!turned_ && !turnedFailed_ && !(turned_ = linkPicture(kTurnedVS, kTurnedFS))) { // (without it a turned view shows a stroke once the mesh has it)
        turnedFailed_ = true;
        SDL_Log("picture stroke: no turned view on this graphics driver");
    }
    if (!vao_) gl::GenVertexArrays(1, &vao_);
    const auto texture = [](GLuint& t, GLint format, int w, int h, GLenum from, GLenum type) {
        if (!t) gl::GenTextures(1, &t);
        gl::BindTexture(GL_TEXTURE_2D, t);
        gl::TexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, from, type, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    };
    gl::ActiveTexture(GL_TEXTURE0);
    if (!fbo_ || w_ != width || h_ != height) {
        texture(color_, GLint(GL_RGBA8), width, height, GL_RGBA, GL_UNSIGNED_BYTE);
        texture(depth_, GLint(GL_DEPTH_COMPONENT24), width, height, kDepthComponent, kDepthType);
        if (!fbo_) gl::GenFramebuffers(1, &fbo_);
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
        if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            return failed_ = true, false;
        }
        w_ = width, h_ = height;
    }
    // Nothing has moved yet.
    std::vector<float> zero(size_t(rect.z) * size_t(rect.w), 0.0f);
    if (!moved_ || rect_.z != rect.z || rect_.w != rect.w) texture(moved_, GLint(kR32F), rect.z, rect.w, kRed, GL_FLOAT);
    gl::BindTexture(GL_TEXTURE_2D, moved_);
    gl::TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, rect.z, rect.w, kRed, GL_FLOAT, zero.data());
    gl::BindTexture(GL_TEXTURE_2D, 0);
    rect_ = rect;
    painted_ = glm::ivec4(0);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, drawFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, kDepthBit, GL_NEAREST);
    if (readsColour()) return startRead(rect) && finish(depth, wait);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    depth.resize(size_t(rect.z) * size_t(rect.w));
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl::ReadPixels(rect.x, rect.y, rect.z, rect.w, kDepthComponent, GL_FLOAT, depth.data());
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return gl::GetError() == GL_NO_ERROR;
}

void ScreenPicture::setMoved(const float* moved, int x0, int y0, int x1, int y1, float pixelsPerDepth, bool ortho) {
    f_ = pixelsPerDepth, ortho_ = ortho;
    if (!moved_ || x0 >= x1 || y0 >= y1) return;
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
    gl::UniformMatrix4fv(at("uInvProj"), 1, GL_FALSE, glm::value_ptr(glm::inverse(proj)));
    gl::UniformMatrix3fv(at("uLightRot"), 1, GL_FALSE, glm::value_ptr(lightRot));
    gl::Uniform4fv(at("uViewport"), 1, glm::value_ptr(glm::vec4(rect_)));
    gl::Uniform2f(at("uProjScale"), proj[0][0], proj[1][1]);
    gl::Uniform1f(at("uF"), f_);
    gl::Uniform1i(at("uOrtho"), ortho_ ? 1 : 0);
    const GLuint textures[4] = {color_, depth_, litsphere, moved_};
    for (int k = 3; k >= 0; --k) {
        gl::ActiveTexture(GL_TEXTURE0 + GLenum(k));
        gl::BindTexture(GL_TEXTURE_2D, textures[k]);
    }
}

bool ScreenPicture::draw(GLuint target, const glm::mat4& proj, GLuint litsphere, const glm::mat3& lightRot) {
    if (!fbo_ || !prog_ || !litsphere) return false;
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, target);
    gl::BlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (painted_.x >= painted_.z) return true;
    gl::BindFramebuffer(GL_FRAMEBUFFER, target);
    gl::Viewport(0, 0, w_, h_);
    gl::Enable(GL_SCISSOR_TEST);
    // (3 pixels more: the normals reach that far)
    const int x0 = std::max(painted_.x - 3, 0), y0 = std::max(painted_.y - 3, 0), x1 = std::min(painted_.z + 3, rect_.z), y1 = std::min(painted_.w + 3, rect_.w);
    gl::Scissor(rect_.x + x0, rect_.y + y0, x1 - x0, y1 - y0);
    gl::Disable(GL_DEPTH_TEST);
    bind(prog_, proj, litsphere, lightRot);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::Disable(GL_SCISSOR_TEST);
    return true;
}

bool ScreenPicture::drawTurned(const glm::mat4& proj, const glm::mat4& turn, const glm::mat4& toProj, GLuint litsphere, const glm::mat3& lightRot) {
    if (!fbo_ || !turned_ || !litsphere || painted_.x >= painted_.z || painted_.y >= painted_.w) return false;
    const int across = (painted_.z - painted_.x + 1) / 2, down = (painted_.w - painted_.y + 1) / 2;
    gl::Enable(GL_DEPTH_TEST);
    gl::DepthFunc(GL_LEQUAL);
    gl::DepthMask(GL_TRUE);
    gl::Disable(GL_CULL_FACE);
    gl::Disable(GL_BLEND);
    bind(turned_, proj, litsphere, lightRot);
    gl::UniformMatrix4fv(gl::GetUniformLocation(turned_, "uTurn"), 1, GL_FALSE, glm::value_ptr(turn));
    gl::UniformMatrix4fv(gl::GetUniformLocation(turned_, "uToProj"), 1, GL_FALSE, glm::value_ptr(toProj));
    gl::Uniform4fv(gl::GetUniformLocation(turned_, "uBox"), 1, glm::value_ptr(glm::vec4(float(painted_.x), float(painted_.y), float(across), 0.0f)));
    gl::BindVertexArray(vao_);
    gl::DrawArrays(GL_TRIANGLES, 0, across * down * 6);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    return true;
}

} // namespace sf
