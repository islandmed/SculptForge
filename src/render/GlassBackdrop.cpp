// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/GlassBackdrop.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

const char* kVS = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// One direction of a Gaussian: taps on the texel grid, each pair of neighbours read once at their weighted middle (the sampler
// is linear), so 9 reads make a 17-tap blur.
const char* kBlurFS = R"(#version 330 core
uniform sampler2D uSrc;
uniform vec2 uStep;   // one texel along the blur's direction, in texture coordinates
uniform float uSigma; // texels
out vec4 fragColor;
void main() {
    vec2 size = vec2(textureSize(uSrc, 0));
    vec2 uv = gl_FragCoord.xy / size;
    float inv = 1.0 / max(2.0 * uSigma * uSigma, 1e-4);
    vec4 sum = texture(uSrc, uv);
    float wsum = 1.0;
    for (int i = 1; i <= 8; ++i) {
        float a = float(2 * i - 1), b = float(2 * i);
        float wa = exp(-a * a * inv), wb = exp(-b * b * inv);
        float w = wa + wb;
        float at = (a * wa + b * wb) / max(w, 1e-6);
        sum += (texture(uSrc, uv + uStep * at) + texture(uSrc, uv - uStep * at)) * w;
        wsum += 2.0 * w;
    }
    fragColor = vec4((sum / wsum).rgb, 1.0);
}
)";

GLuint buildProgram() {
    auto compile = [](GLenum type, const char* src) {
        GLuint s = gl::CreateShader(type);
        gl::ShaderSource(s, 1, &src, nullptr);
        gl::CompileShader(s);
        GLint ok = 0;
        gl::GetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            gl::GetShaderInfoLog(s, sizeof log - 1, nullptr, log);
            SDL_Log("Glass blur: shader compile error: %s", log);
        }
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, kVS), f = compile(GL_FRAGMENT_SHADER, kBlurFS);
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

// (Re)specifies the texture's storage; the name stays.
void storage(GLuint tex, int w, int h) {
    gl::BindTexture(GL_TEXTURE_2D, tex);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
}

GLuint target(GLuint& fbo, GLuint& tex) {
    gl::GenTextures(1, &tex);
    gl::GenFramebuffers(1, &fbo);
    gl::BindTexture(GL_TEXTURE_2D, tex);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    return fbo;
}

} // namespace

GlassBackdrop::~GlassBackdrop() = default; // (GL objects go in release(), with the context current)

void GlassBackdrop::release() {
    if (prog_) gl::DeleteProgram(prog_);
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
    if (halfFbo_) gl::DeleteFramebuffers(1, &halfFbo_);
    if (fullFbo_) gl::DeleteFramebuffers(1, &fullFbo_);
    if (full_) gl::DeleteTextures(1, &full_);
    if (half_) gl::DeleteTextures(1, &half_);
    if (fbo_[0]) gl::DeleteFramebuffers(2, fbo_);
    if (tex_[0]) gl::DeleteTextures(2, tex_);
    prog_ = vao_ = halfFbo_ = half_ = fullFbo_ = full_ = result_ = 0;
    fbo_[0] = fbo_[1] = tex_[0] = tex_[1] = 0;
    w_ = h_ = 0;
}

bool GlassBackdrop::ensure(int width, int height) {
    if (failed_) return false;
    if (!prog_) {
        prog_ = buildProgram();
        if (!prog_) {
            SDL_Log("Glass blur: not supported by this driver (shaders), panels stay tinted only");
            failed_ = true;
            return false;
        }
        gl::GenVertexArrays(1, &vao_);
        uSrc_ = gl::GetUniformLocation(prog_, "uSrc");
        uSigma_ = gl::GetUniformLocation(prog_, "uSigma");
        uStep_ = gl::GetUniformLocation(prog_, "uStep");
    }
    if (halfFbo_ && width == w_ && height == h_) return true;
    verified_ = false;
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {
    }
    const int hw = std::max(1, width / 2), hh = std::max(1, height / 2), qw = std::max(1, width / 4), qh = std::max(1, height / 4);
    bool ok = true;
    auto complete = [&] { return gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; };
    if (!halfFbo_) {
        target(halfFbo_, half_);
        storage(half_, hw, hh);
        ok = ok && complete();
        for (int i = 0; i < 2; ++i) {
            target(fbo_[i], tex_[i]);
            storage(tex_[i], qw, qh);
            ok = ok && complete();
        }
    } else { // resized: the same names, new storage
        storage(half_, hw, hh);
        storage(tex_[0], qw, qh);
        storage(tex_[1], qw, qh);
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    ok = ok && gl::GetError() == GL_NO_ERROR;
    w_ = width, h_ = height;
    result_ = tex_[0];
    if (!ok) {
        SDL_Log("Glass blur: not supported by this driver (render targets), panels stay tinted only");
        failed_ = true;
        result_ = 0;
    }
    return ok;
}

bool GlassBackdrop::prepare(int width, int height) {
    if (width < 8 || height < 8 || failed_) return false;
    if (halfFbo_ && width == w_ && height == h_) return true;
    GLint drawFb = 0, readFb = 0;
    gl::GetIntegerv(0x8CA6, &drawFb); // GL_DRAW_FRAMEBUFFER_BINDING
    gl::GetIntegerv(0x8CAA, &readFb); // GL_READ_FRAMEBUFFER_BINDING
    const bool first = !halfFbo_;
    const bool ok = ensure(width, height);
    if (ok) { // (new storage is undefined: a dark graphite, the panels' own colour, until a capture fills it)
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_[0]);
        gl::ClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        gl::Clear(GL_COLOR_BUFFER_BIT);
    }
    (void)first;
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(drawFb));
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFb));
    return ok;
}

bool GlassBackdrop::capture(int width, int height, float radiusPx) {
    if (width < 8 || height < 8) return false;
    // The frame is wherever the view and the interface are being drawn (the window's, on iPad not framebuffer 0, or a capture target): read
    // before ensure(), which leaves 0 bound when it (re)allocates.
    GLint src = 0, samples = 0;
    gl::GetIntegerv(0x8CA6, &src); // GL_DRAW_FRAMEBUFFER_BINDING
    if (!ensure(width, height)) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(src));
        return false;
    }
    // (GL errors are looked for on the first capture at a size only: a glGetError each frame can make the driver wait for the GPU)
    const bool check = !verified_;
    if (check)
        for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {
        }
    const int hw = std::max(1, width / 2), hh = std::max(1, height / 2), qw = std::max(1, width / 4), qh = std::max(1, height / 4);
    // The frame, halved, halved again (each a plain 2x2 average: no tap is missed on the way down).
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(src));
    gl::GetIntegerv(0x80A9, &samples); // GL_SAMPLES
    if (samples > 1) { // multisampled (a capture target): a same-size resolve first, a scaled blit can't take it
        if (!fullFbo_ || fullW_ != width || fullH_ != height) {
            if (!fullFbo_) target(fullFbo_, full_);
            storage(full_, width, height);
            gl::BindFramebuffer(GL_FRAMEBUFFER, fullFbo_);
            fullW_ = width, fullH_ = height;
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(src));
        }
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fullFbo_);
        gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fullFbo_);
    }
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, halfFbo_);
    gl::BlitFramebuffer(0, 0, width, height, 0, 0, hw, hh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, halfFbo_);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_[0]);
    gl::BlitFramebuffer(0, 0, hw, hh, 0, 0, qw, qh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    if (check && gl::GetError() != GL_NO_ERROR) {
        SDL_Log("Glass blur: the window's frame can't be read here, panels stay tinted only");
        failed_ = true;
        result_ = 0;
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(src));
        return false;
    }
    // The blur: across (into the second), then down (back into the first).
    GLint viewport[4] = {};
    gl::GetIntegerv(0x0BA2, viewport); // GL_VIEWPORT
    gl::Disable(GL_DEPTH_TEST);
    gl::Disable(GL_BLEND);
    gl::Disable(GL_SCISSOR_TEST);
    gl::Viewport(0, 0, qw, qh);
    gl::UseProgram(prog_);
    gl::BindVertexArray(vao_);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::Uniform1i(uSrc_, 0);
    gl::Uniform1f(uSigma_, std::clamp(radiusPx / 4.0f, 0.5f, 12.0f)); // (the quarter-size texels)
    for (int pass = 0; pass < 2; ++pass) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_[1 - pass]);
        gl::BindTexture(GL_TEXTURE_2D, tex_[pass]);
        gl::Uniform2f(uStep_, pass == 0 ? 1.0f / float(qw) : 0.0f, pass == 0 ? 0.0f : 1.0f / float(qh));
        gl::DrawArrays(GL_TRIANGLES, 0, 3);
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(src)); // (back to what was being drawn to)
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    if (!check) return true;
    if (const GLenum err = gl::GetError(); err != GL_NO_ERROR) {
        SDL_Log("Glass blur: GL error 0x%x in the blur, panels stay tinted only", unsigned(err));
        failed_ = true;
        result_ = 0;
        return false;
    }
    verified_ = true;
    return true;
}

} // namespace sf
