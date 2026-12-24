// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Renderer::stillFrame: one frame of Still Render (render/StillRender.h). Written against the same GL 3.3 core / ES 3.x subset
// as the rest of the renderer (shaders are "#version 330 core", GL.cpp turns them into GLSL ES): a depth texture per light,
// a full-screen pass that compares the frame's depth with each, a multiply into the resolved colour.
#include "render/Renderer.h"

#include <SDL3/SDL_log.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace sf {

namespace {

constexpr GLenum kDepthComponent = 0x1902;
constexpr GLbitfield kDepthBit = 0x00000100;
constexpr GLenum kNone = 0;
constexpr int kMaxLights = 8;

const char* kVS = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// The composite: for each pixel, the share of the frame's light (each sampled direction weighted by its worth and by the
// cosine of the surface's facing) that reaches it. One shader for every light count: uCount of the eight samplers are used.
const char* kCompositeFS = R"(#version 330 core
uniform sampler2D uDepth;
uniform sampler2D uColor; // the frame as drawn (display colour)
uniform mat4 uInvProj;
uniform vec4 uViewport;
uniform vec2 uFull;
uniform int uOrtho;
uniform int uCount;
uniform float uStrength;
uniform mat4 uViewToLight[8];
uniform vec3 uLightDir[8];
uniform vec4 uLightBias[8]; // x: normal offset (view-space units), y: depth bias (ndc), z: weight
uniform float uShadowSize;
uniform sampler2D uShadow0;
uniform sampler2D uShadow1;
uniform sampler2D uShadow2;
uniform sampler2D uShadow3;
uniform sampler2D uShadow4;
uniform sampler2D uShadow5;
uniform sampler2D uShadow6;
uniform sampler2D uShadow7;
out vec4 fragColor;
float depthAt(ivec2 p) { return texelFetch(uDepth, clamp(p, ivec2(0), ivec2(uFull) - 1), 0).r; }
vec3 posAt(ivec2 p, float d) {
    vec2 ndc = (vec2(p) + 0.5 - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec4 q = uInvProj * vec4(ndc, d * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
// 1 where the point is lit, 0 where the map says something is nearer the light: a tent filter two texels wide over 4 x 4
// comparisons (the fine terraces of a sculpt would otherwise hatch the surface with streaks of shadow).
float lit(sampler2D map, vec3 ndc, float bias) {
    vec2 t = (ndc.xy * 0.5 + 0.5) * uShadowSize - 0.5;
    vec2 f = fract(t);
    ivec2 b = ivec2(floor(t));
    float z = ndc.z * 0.5 + 0.5 - bias * 0.5;
    ivec2 hi = ivec2(int(uShadowSize) - 1);
    // weights of the texels at -1, 0, 1, 2 from the floor for a tent of radius 1.5 texels centred f past texel 0
    vec4 wx = max(vec4(1.5) - abs(vec4(-1.0, 0.0, 1.0, 2.0) - f.x), 0.0);
    vec4 wy = max(vec4(1.5) - abs(vec4(-1.0, 0.0, 1.0, 2.0) - f.y), 0.0);
    float sum = 0.0, wsum = 0.0;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) {
            float w = wx[i] * wy[j];
            sum += w * (texelFetch(map, clamp(b + ivec2(i - 1, j - 1), ivec2(0), hi), 0).r >= z ? 1.0 : 0.0);
            wsum += w;
        }
    return sum / max(wsum, 1e-4);
}
float num, den;
void light(int i, sampler2D map, vec3 P, vec3 n) {
    if (i >= uCount) return;
    float c = clamp(dot(n, uLightDir[i]), 0.0, 1.0);
    float w = uLightBias[i].z * c;
    if (w <= 0.0) return;
    // Slope-scaled: a surface almost edge-on to the light needs more room (its depth changes fastest across a texel).
    float sn = sqrt(max(1.0 - c * c, 0.0));
    vec4 q = uViewToLight[i] * vec4(P + n * uLightBias[i].x * (0.5 + sn), 1.0);
    num += w * lit(map, q.xyz / q.w, uLightBias[i].y * (1.0 + 3.0 * sn / max(c, 0.3)));
    den += w;
}
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    float d = depthAt(p);
    if (d >= 1.0) {
        fragColor = texelFetch(uColor, p, 0);
        return;
    }
    vec3 P = posAt(p, d);
    // The normal from the neighbours on the side nearer in depth (no smearing across a silhouette), four pixels out (fine terraces and wrinkles would tilt a nearer normal, and their flanks read as shadowed, as in the view's own occlusion pass).
    const int K = 4;
    vec3 pr = posAt(p + ivec2(K, 0), depthAt(p + ivec2(K, 0))), pl = posAt(p - ivec2(K, 0), depthAt(p - ivec2(K, 0)));
    vec3 pu = posAt(p + ivec2(0, K), depthAt(p + ivec2(0, K))), pd = posAt(p - ivec2(0, K), depthAt(p - ivec2(0, K)));
    vec3 dx = abs(pr.z - P.z) < abs(P.z - pl.z) ? pr - P : P - pl;
    vec3 dy = abs(pu.z - P.z) < abs(P.z - pd.z) ? pu - P : P - pd;
    vec3 n = cross(dx, dy);
    vec3 toEye = uOrtho == 1 ? vec3(0.0, 0.0, 1.0) : normalize(-P);
    n = dot(n, n) > 1e-30 ? normalize(n) : toEye;
    if (dot(n, toEye) < 0.0) n = -n;
    num = 0.0;
    den = 0.0;
    light(0, uShadow0, P, n);
    light(1, uShadow1, P, n);
    light(2, uShadow2, P, n);
    light(3, uShadow3, P, n);
    light(4, uShadow4, P, n);
    light(5, uShadow5, P, n);
    light(6, uShadow6, P, n);
    light(7, uShadow7, P, n);
    float v = den > 1e-4 ? num / den : 1.0;
    v = mix(1.0, v, uStrength);
    vec4 c = texelFetch(uColor, p, 0);
    // A highlight is the light bouncing straight off the surface into the eye: the shadows of the diffuse light don't
    // take it away, so the brightest pixels keep most of their punch where the light reaches.
    float peak = max(c.r, max(c.g, c.b));
    v = mix(v, 1.0, 0.7 * smoothstep(0.7, 1.0, peak) * smoothstep(0.6, 0.95, v)); // (not inside a shadow: a bright edge there would glow)
    fragColor = vec4(c.rgb * pow(max(v, 0.0), 1.0 / 2.2), c.a); // (multiplied into display colour: ~ a linear multiply)
}
)";

GLuint compileProgram(const char* fs) {
    auto compile = [](GLenum type, const char* src) {
        GLuint sh = gl::CreateShader(type);
        gl::ShaderSource(sh, 1, &src, nullptr);
        gl::CompileShader(sh);
        GLint ok = 0;
        gl::GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            gl::GetShaderInfoLog(sh, sizeof log - 1, nullptr, log);
            SDL_Log("Still Render: shader compile error: %s", log);
        }
        return sh;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, kVS), f = compile(GL_FRAGMENT_SHADER, fs);
    GLuint prog = gl::CreateProgram();
    gl::AttachShader(prog, vs);
    gl::AttachShader(prog, f);
    gl::LinkProgram(prog);
    gl::DeleteShader(vs);
    gl::DeleteShader(f);
    GLint ok = 0;
    gl::GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        gl::DeleteProgram(prog);
        return 0;
    }
    return prog;
}

void depthTexture(GLuint& tex, int w, int h) {
    gl::GenTextures(1, &tex);
    gl::BindTexture(GL_TEXTURE_2D, tex);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), w, h, 0, kDepthComponent, GL_UNSIGNED_INT, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
}

// The camera of a light: orthographic, looking at the scene's centre from `dir`, wide enough for its bounding sphere.
Camera lightCamera(const glm::vec3& centre, float radius, const glm::vec3& dir) {
    Camera c;
    c.ortho = true;
    c.target = centre;
    c.distance = radius * 3.0f;
    c.fovY = 2.0f * std::atan(1.04f * radius / c.distance); // (the ortho half height is distance * tan(fovY / 2))
    c.aspect = 1.0f;
    const glm::vec3 z = glm::normalize(dir);
    const glm::vec3 up = std::abs(z.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 x = glm::normalize(glm::cross(up, z));
    const glm::vec3 y = glm::cross(z, x);
    c.setOrientation(glm::quat_cast(glm::mat3(x, y, z)));
    return c;
}

} // namespace

struct Renderer::StillGl {
    int width = 0, height = 0, samples = 0;
    GLuint mainFbo = 0, mainRb[2] = {}, resolveFbo = 0, resolveRb = 0, depthFbo = 0, depthTex = 0, colorFbo = 0, colorTex = 0;
    int shadowSize = 0, lights = 0;
    GLuint shadowFbo[kMaxLights] = {}, shadowTex[kMaxLights] = {}, shadowRb = 0;
    GLuint program = 0, vao = 0;
    bool failed = false;

    void freeMain() {
        if (mainFbo) gl::DeleteFramebuffers(1, &mainFbo);
        if (resolveFbo) gl::DeleteFramebuffers(1, &resolveFbo);
        if (depthFbo) gl::DeleteFramebuffers(1, &depthFbo);
        if (mainRb[0]) gl::DeleteRenderbuffers(2, mainRb);
        if (resolveRb) gl::DeleteRenderbuffers(1, &resolveRb);
        if (depthTex) gl::DeleteTextures(1, &depthTex);
        if (colorFbo) gl::DeleteFramebuffers(1, &colorFbo);
        if (colorTex) gl::DeleteTextures(1, &colorTex);
        mainFbo = resolveFbo = depthFbo = resolveRb = depthTex = colorFbo = colorTex = 0;
        mainRb[0] = mainRb[1] = 0;
        width = height = samples = 0;
    }
    void freeShadows() {
        for (int k = 0; k < kMaxLights; ++k) {
            if (shadowFbo[k]) gl::DeleteFramebuffers(1, &shadowFbo[k]);
            if (shadowTex[k]) gl::DeleteTextures(1, &shadowTex[k]);
            shadowFbo[k] = shadowTex[k] = 0;
        }
        if (shadowRb) gl::DeleteRenderbuffers(1, &shadowRb);
        shadowRb = 0;
        shadowSize = lights = 0;
    }
    void release() {
        freeMain();
        freeShadows();
        if (program) gl::DeleteProgram(program);
        if (vao) gl::DeleteVertexArrays(1, &vao);
        program = vao = 0;
    }
    bool ensureMain(int w, int h, std::string& error) {
        if (mainFbo && w == width && h == height) return true;
        freeMain();
        GLint maxSamples = 1;
        gl::GetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        for (int attempt = 0; attempt < 2; ++attempt) {
            const int n = attempt == 0 ? std::clamp(int(maxSamples), 1, 4) : 1;
            for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {
            }
            gl::GenFramebuffers(1, &mainFbo);
            gl::GenFramebuffers(1, &resolveFbo);
            gl::GenFramebuffers(1, &depthFbo);
            gl::GenRenderbuffers(2, mainRb);
            gl::GenRenderbuffers(1, &resolveRb);
            gl::BindRenderbuffer(GL_RENDERBUFFER, mainRb[0]);
            gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, n, GL_RGBA8, w, h);
            gl::BindRenderbuffer(GL_RENDERBUFFER, mainRb[1]);
            gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, n, GL_DEPTH_COMPONENT24, w, h);
            gl::BindRenderbuffer(GL_RENDERBUFFER, resolveRb);
            gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
            gl::BindFramebuffer(GL_FRAMEBUFFER, mainFbo);
            gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, mainRb[0]);
            gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mainRb[1]);
            bool ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            gl::BindFramebuffer(GL_FRAMEBUFFER, resolveFbo);
            gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, resolveRb);
            ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            depthTexture(depthTex, w, h);
            gl::BindFramebuffer(GL_FRAMEBUFFER, depthFbo);
            gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTex, 0);
            gl::DrawBuffers(1, &kNone);
            ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            gl::GenTextures(1, &colorTex);
            gl::BindTexture(GL_TEXTURE_2D, colorTex);
            gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
            gl::GenFramebuffers(1, &colorFbo);
            gl::BindFramebuffer(GL_FRAMEBUFFER, colorFbo);
            gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
            ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && gl::GetError() == GL_NO_ERROR;
            gl::BindTexture(GL_TEXTURE_2D, 0);
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            if (ok) {
                width = w;
                height = h;
                samples = n;
                return true;
            }
            freeMain();
        }
        error = "This GPU can't make a render target of " + std::to_string(w) + " x " + std::to_string(h) + " (out of memory?)";
        return false;
    }
    bool ensureShadows(int size, int count, std::string& error) {
        if (shadowTex[0] && size == shadowSize && count == lights) return true;
        freeShadows();
        for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {
        }
        gl::GenRenderbuffers(1, &shadowRb);
        gl::BindRenderbuffer(GL_RENDERBUFFER, shadowRb);
        gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, size, size);
        bool ok = true;
        for (int k = 0; k < count && ok; ++k) {
            depthTexture(shadowTex[k], size, size);
            gl::GenFramebuffers(1, &shadowFbo[k]);
            gl::BindFramebuffer(GL_FRAMEBUFFER, shadowFbo[k]);
            gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, shadowRb);
            gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex[k], 0);
            ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        ok = ok && gl::GetError() == GL_NO_ERROR;
        if (!ok) {
            freeShadows();
            error = "This GPU can't make " + std::to_string(count) + " shadow maps of " + std::to_string(size) + " x " +
                    std::to_string(size) + " (out of memory?); try fewer lights or a smaller shadow size";
            return false;
        }
        shadowSize = size;
        lights = count;
        return true;
    }
    bool ensureProgram() {
        if (program) return true;
        program = compileProgram(kCompositeFS);
        if (!vao) gl::GenVertexArrays(1, &vao);
        return program != 0;
    }
};

void Renderer::stillRelease() {
    if (!still_) return;
    still_->release();
    delete still_;
    still_ = nullptr;
}

bool Renderer::stillFrame(const Camera& camera, int width, int height, const RenderSettings& settings, const StillFrame& frame,
                          std::vector<uint8_t>& rgba, std::string& error) {
    if (!still_) still_ = new StillGl();
    StillGl& st = *still_;
    const int count = std::clamp(int(frame.lights.size()), 0, kMaxLights);
    const bool shadowed = count > 0 && frame.strength > 0.0f && !st.failed;
    if (!st.ensureMain(width, height, error)) return false;
    GLint maxTexture = 2048;
    gl::GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    const int shadowSize = std::clamp(frame.shadowSize, 256, int(maxTexture));
    if (shadowed && (!st.ensureShadows(shadowSize, count, error) || !st.ensureProgram())) {
        if (st.program == 0 && st.shadowTex[0]) error = "Still Render: the shadow shader didn't build on this GPU";
        return false;
    }

    // The scene is one draw() whatever it holds. Renders show only the references marked "Show in renders" (renderToImage).
    const bool viewReferences = viewReferences_;
    viewReferences_ = false;
    const glm::mat4 view = camera.view(), proj = camera.projection();
    const glm::mat4 invView = glm::inverse(view);

    // 1. A depth map from each light: the scene drawn lit by nothing (unlit, no background, full detail), orthographic.
    glm::mat4 viewToLight[kMaxLights];
    glm::vec3 lightView[kMaxLights];
    glm::vec4 lightBias[kMaxLights];
    if (shadowed) {
        RenderSettings ls = settings;
        ls.unlit = true;
        ls.wireframe = false;
        ls.showFaceGroups = false;
        ls.showMask = false;
        ls.floorGrid = false;
        ls.environmentBackground = false;
        ls.gradientBackground = false;
        ls.backgroundColor = glm::vec3(0.0f);
        ls.dimInactive = false;
        ls.fullDetail = true;
        ls.shadows = false;
        ls.ambientOcclusion = false;
        ls.xray = false;
        const float yaw = glm::radians(settings.environmentRotation);
        const glm::mat3 spin(glm::vec3(std::cos(yaw), 0.0f, -std::sin(yaw)), glm::vec3(0.0f, 1.0f, 0.0f),
                             glm::vec3(std::sin(yaw), 0.0f, std::cos(yaw)));
        float weightSum = 0.0f;
        for (int k = 0; k < count; ++k) weightSum += std::max(frame.lights[size_t(k)].weight, 0.0f);
        for (int k = 0; k < count; ++k) {
            glm::vec3 world = glm::normalize(frame.lights[size_t(k)].dir);
            if (frame.inEnvironmentFrame) { // the environment turns by `spin` (and with the view, when it is fixed to it)
                world = glm::transpose(spin) * world;
                if (settings.environmentFixedToView) world = glm::transpose(glm::mat3(view)) * world;
            }
            const Camera lc = lightCamera(frame.centre, frame.radius, world);
            gl::BindFramebuffer(GL_FRAMEBUFFER, st.shadowFbo[k]);
            draw(lc, shadowSize, shadowSize, ls);
            viewToLight[k] = lc.projection() * lc.view() * invView;
            lightView[k] = glm::normalize(glm::mat3(view) * world);
            const float texel = 2.0f * 1.04f * frame.radius / float(shadowSize); // world units a shadow texel spans
            // The ortho depth runs over +-far in the camera's own units: a bias of 1.5 texels, in ndc.
            constexpr float nOff = 1.0f, zBias = 1.5f; // (texels: the normal offset and the depth bias)
            lightBias[k] = glm::vec4(nOff * texel, zBias * texel / (100.0f * lc.distance),
                                     weightSum > 0.0f ? std::max(frame.lights[size_t(k)].weight, 0.0f) / weightSum : 1.0f / float(count), 0.0f);
        }
    }

    // 2. The frame itself.
    RenderSettings ms = settings;
    ms.shadows = false; // (the view's screen-space shadows give way to the maps')
    ms.ambientOcclusion = false;
    gl::BindFramebuffer(GL_FRAMEBUFFER, st.mainFbo);
    draw(camera, width, height, ms);
    viewReferences_ = viewReferences;
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, st.mainFbo);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, st.resolveFbo);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);

    // 3. Its shadows: the frame's depth (a multisample depth resolves by nearest sample) against every light's map.
    if (shadowed) {
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, st.mainFbo);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, st.depthFbo);
        gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, kDepthBit, GL_NEAREST);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, st.resolveFbo); // ... and the colour it will be multiplied into
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, st.colorFbo);
        gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (gl::GetError() != GL_NO_ERROR) {
            SDL_Log("Still Render: the frame's depth can't be read here, shadows left off");
            st.failed = true;
        } else {
            gl::BindFramebuffer(GL_FRAMEBUFFER, st.resolveFbo);
            gl::Viewport(0, 0, width, height);
            gl::Disable(GL_SCISSOR_TEST);
            gl::Disable(GL_DEPTH_TEST);
            gl::DepthMask(GL_FALSE);
            gl::Disable(GL_BLEND);
            gl::UseProgram(st.program);
            gl::BindVertexArray(st.vao);
            auto at = [&](const char* n) { return gl::GetUniformLocation(st.program, n); };
            const glm::mat4 invProj = glm::inverse(proj);
            gl::Uniform1i(at("uDepth"), 1);
            gl::Uniform1i(at("uColor"), 12);
            gl::ActiveTexture(GL_TEXTURE0 + 12);
            gl::BindTexture(GL_TEXTURE_2D, st.colorTex);
            gl::UniformMatrix4fv(at("uInvProj"), 1, GL_FALSE, glm::value_ptr(invProj));
            gl::Uniform4fv(at("uViewport"), 1, glm::value_ptr(glm::vec4(0.0f, 0.0f, float(width), float(height))));
            gl::Uniform2f(at("uFull"), float(width), float(height));
            gl::Uniform1i(at("uOrtho"), proj[3][3] > 0.5f ? 1 : 0);
            gl::Uniform1f(at("uStrength"), std::clamp(frame.strength, 0.0f, 1.0f));
            gl::Uniform1f(at("uShadowSize"), float(shadowSize));
            gl::UniformMatrix4fv(at("uViewToLight"), count, GL_FALSE, glm::value_ptr(viewToLight[0]));
            gl::Uniform3fv(at("uLightDir"), count, glm::value_ptr(lightView[0]));
            gl::Uniform4fv(at("uLightBias"), count, glm::value_ptr(lightBias[0]));
            gl::ActiveTexture(GL_TEXTURE0 + 1);
            gl::BindTexture(GL_TEXTURE_2D, st.depthTex);
            gl::Uniform1i(at("uCount"), count);
            for (int k = 0; k < kMaxLights; ++k) { // (the samplers past the count point at the frame's depth, a texture of the same type)
                gl::Uniform1i(at(("uShadow" + std::to_string(k)).c_str()), k < count ? 2 + k : 1);
                if (k >= count) continue;
                gl::ActiveTexture(GL_TEXTURE0 + GLenum(2 + k));
                gl::BindTexture(GL_TEXTURE_2D, st.shadowTex[k]);
            }
            gl::DrawArrays(GL_TRIANGLES, 0, 3);
            for (int unit = 2 + count - 1; unit >= 1; --unit) {
                gl::ActiveTexture(GL_TEXTURE0 + GLenum(unit));
                gl::BindTexture(GL_TEXTURE_2D, 0);
            }
            gl::ActiveTexture(GL_TEXTURE0 + 12);
            gl::BindTexture(GL_TEXTURE_2D, 0);
            gl::ActiveTexture(GL_TEXTURE0);
            gl::DepthMask(GL_TRUE);
            gl::Enable(GL_DEPTH_TEST);
            gl::BindVertexArray(0);
            gl::UseProgram(0);
        }
    }

    // 4. Read it back, top row first.
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, st.resolveFbo);
    std::vector<uint8_t> pixels(size_t(width) * size_t(height) * 4);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl::ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    rgba.resize(pixels.size());
    const size_t row = size_t(width) * 4;
    for (int y = 0; y < height; ++y) std::copy_n(pixels.data() + size_t(height - 1 - y) * row, row, rgba.data() + size_t(y) * row);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

} // namespace sf
