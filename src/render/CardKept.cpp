// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/CardKept.h"

#include "core/PictureMemory.h"
#include "render/CardShader.h"
#include "render/GrabWeights.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace sf {

namespace {

constexpr GLenum kRgbaInteger = 0x8D99, kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2, kScissorBox = 0x0C10;

// The points as they stand on the mesh, one texel each.
const char* kFirstVS = R"(#version 330 core
layout(location = 0) in uvec2 aPos;
layout(location = 1) in uint aNormal;
uniform vec3 uGridOrigin;
uniform float uGridStep;
uniform ivec2 uSize;
flat out uvec4 vPlace;
)";
const char* kFirstMain = R"(
void main() {
    uvec3 q = uvec3(aPos.x & 0x1FFFFFu, (aPos.x >> 21) | ((aPos.y & 0x3FFu) << 11), (aPos.y >> 10) & 0x1FFFFFu);
    vPlace = cardPlace(uGridOrigin + vec3(q) * uGridStep, decodeNormal(aNormal));
    ivec2 at = ivec2(gl_VertexID % uSize.x, gl_VertexID / uSize.x);
    gl_Position = vec4((vec2(at) + 0.5) / vec2(uSize) * 2.0 - 1.0, 0.0, 1.0);
    gl_PointSize = 1.0;
}
)";
const char* kFirstFS = "#version 330 core\nflat in uvec4 vPlace;\nout uvec4 fragPlace;\nvoid main() { fragPlace = vPlace; }\n";

const char* kStepVS = "#version 330 core\nvoid main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }\n";
const char* kStepMain = R"(
uniform int uRow; // the strip's first
out uvec4 fragPlace;
void main() {
    vec3 x, n;
    cardPlaceOf(texelFetch(uCardKept, ivec2(gl_FragCoord.xy) + ivec2(0, uRow), 0), x, n);
    cardMove(x, n);
    fragPlace = cardPlace(x, n);
}
)";
// (as the mesh shaders')
const char* kDecode = R"(
vec3 decodeNormal(uint a) {
    vec2 e = vec2(float(int(a & 2047u) - 1024), float(int((a >> 11) & 2047u) - 1024)) / 1023.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
)";

const char* kPickVS = R"(
layout(location = 0) in uvec2 aPos;
layout(location = 1) in uint aNormal;
uniform vec3 uGridOrigin;
uniform float uGridStep;
uniform mat4 uSeen;
uniform int uReached; // 0: a cluster the drag doesn't reach
out vec3 vPlace;
)";
const char* kPickMain = R"(
void main() {
    uvec3 q = uvec3(aPos.x & 0x1FFFFFu, (aPos.x >> 21) | ((aPos.y & 0x3FFu) << 11), (aPos.y >> 10) & 0x1FFFFFu);
    vec3 x = uGridOrigin + vec3(q) * uGridStep, n = decodeNormal(aNormal);
    if (uReached != 0) {
        cardStart(x, n);
        cardMove(x, n);
    }
    vPlace = x;
    gl_Position = uSeen * vec4(x, 1.0);
}
)";
const char* kPickFS = R"(#version 330 core
in vec3 vPlace;
uniform int uFronts; // 0: both sides; 1: a triangle seen from behind is not there; -1: the same in a mirrored view, which turns them round
out uvec4 fragPlace;
void main() {
    if (uFronts != 0 && gl_FrontFacing != (uFronts > 0)) discard;
    fragPlace = uvec4(floatBitsToUint(vPlace), 1u);
}
)";

GLuint shader(GLenum kind, const std::string& text) {
    const GLuint s = gl::CreateShader(kind);
    const char* p = text.c_str();
    gl::ShaderSource(s, 1, &p, nullptr);
    gl::CompileShader(s);
    return s;
}
GLuint program(const std::string& vs, const std::string& fs) { // (asked for in linked())
    const GLuint v = shader(GL_VERTEX_SHADER, vs), f = shader(GL_FRAGMENT_SHADER, fs), p = gl::CreateProgram();
    gl::AttachShader(p, v), gl::AttachShader(p, f), gl::LinkProgram(p);
    gl::DeleteShader(v), gl::DeleteShader(f); // (they go with the program)
    return p;
}
bool linked(GLuint p) {
    GLint ok = 0;
    if (p) gl::GetProgramiv(p, GL_LINK_STATUS, &ok);
    if (ok) return true;
    char log[1024] = {};
    if (p) gl::GetProgramInfoLog(p, sizeof log, nullptr, log);
    SDL_Log("drag: kept places: a program does not link: %s", log);
    return false;
}

double msSince(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

// What the passes change, put back at the end.
struct State {
    GLint draw = 0, view[4] = {}, box[4] = {}, scissor = 0, depth = 0, blend = 0, cull = 0;
    State() {
        gl::GetIntegerv(kFramebufferBinding, &draw), gl::GetIntegerv(kViewport, view), gl::GetIntegerv(kScissorBox, box);
        gl::GetIntegerv(GL_SCISSOR_TEST, &scissor), gl::GetIntegerv(GL_DEPTH_TEST, &depth), gl::GetIntegerv(GL_BLEND, &blend), gl::GetIntegerv(GL_CULL_FACE, &cull);
        gl::Disable(GL_DEPTH_TEST), gl::Disable(GL_BLEND), gl::Disable(GL_CULL_FACE), gl::Disable(GL_SCISSOR_TEST);
    }
    ~State() {
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(draw));
        gl::Viewport(view[0], view[1], view[2], view[3]);
        gl::Scissor(box[0], box[1], box[2], box[3]);
        const auto put = [](GLenum cap, GLint on) { on ? gl::Enable(cap) : gl::Disable(cap); };
        put(GL_SCISSOR_TEST, scissor), put(GL_DEPTH_TEST, depth), put(GL_BLEND, blend), put(GL_CULL_FACE, cull);
        gl::BindVertexArray(0);
        gl::UseProgram(0);
    }
};

} // namespace

void CardKept::hand() {
    if (failed_) return;
    if (!first_) first_ = program(std::string(kFirstVS) + cardPlaceShader() + kDecode + kFirstMain, kFirstFS);
    if (!step_) step_ = program(kStepVS, "#version 330 core\n" + cardShader(cardKinds(), CardStage::Fragment) + kDecode + kStepMain);
}

bool CardKept::programs() {
    if (linked_) return true;
    if (failed_) return false;
    hand();
    linked_ = linked(first_) && linked(step_);
    if (!linked_)
        for (GLuint* p : {&first_, &step_})
            if (*p) gl::DeleteProgram(*p), *p = 0;
    failed_ = !linked_;
    return linked_;
}

// (Many drivers finish a program, and give a texture its memory, only at the first draw.)
void CardKept::firstDraw(const Points& points) {
    const State state;
    const GLuint none[4] = {};
    for (const GLuint f : {placesFbo_, stripFbo_}) gl::BindFramebuffer(GL_FRAMEBUFFER, f), gl::ClearBufferuiv(0x1800 /* GL_COLOR */, 0, none);
    const auto at = [](GLuint p, const char* n) { return gl::GetUniformLocation(p, n); };
    gl::BindFramebuffer(GL_FRAMEBUFFER, placesFbo_);
    gl::Viewport(0, 0, kWide, high_);
    gl::UseProgram(first_);
    gl::Uniform3fv(at(first_, "uGridOrigin"), 1, &points.gridOrigin.x);
    gl::Uniform1f(at(first_, "uGridStep"), points.gridStep);
    gl::Uniform2i(at(first_, "uSize"), kWide, high_);
    gl::BindVertexArray(points.vao);
    gl::DrawArrays(GL_POINTS, 0, 1); // (a drag draws each of its clusters in anew)
}

bool CardKept::rest(size_t slots, const Points& points) {
    if (slots == 0 || ready(slots) || refused(slots)) return false;
    static const bool log = std::getenv("SF_FRAME_LOG") != nullptr;
    const auto start = std::chrono::steady_clock::now();
    const char* what = "";
    if (stage_ == Stage::None || slots_ != slots) {
        if (places_) release();
        hand();
        slots_ = slots, stage_ = Stage::Handed, what = "the shaders, to the driver";
    } else if (stage_ == Stage::Handed) {
        if (room(slots)) stage_ = Stage::Room;
        else refuse(slots);
        what = "the room";
    } else {
        if (programs()) firstDraw(points), stage_ = Stage::Ready;
        else refuse(slots);
        what = "the shaders asked for, and a first draw";
    }
    if (log) SDL_Log("drag: kept places at rest: %s, %.1f ms, %zu MB", what, msSince(start), bytes() >> 20);
    return !ready(slots) && !refused(slots);
}

bool CardKept::room(size_t slots) {
    GLint largest = 0;
    gl::GetIntegerv(0x0D33 /* GL_MAX_TEXTURE_SIZE */, &largest);
    high_ = int((slots + size_t(kWide) - 1) / size_t(kWide));
    if (largest < kWide || high_ > largest) return false;
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {}
    GLint fbo = 0;
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    bool whole = true;
    const auto make = [&](GLuint& t, GLuint& f, int rows) {
        gl::GenTextures(1, &t), gl::GenFramebuffers(1, &f);
        gl::BindTexture(GL_TEXTURE_2D, t);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA32UI), kWide, rows, 0, kRgbaInteger, GL_UNSIGNED_INT, nullptr);
        for (GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) gl::TexParameteri(GL_TEXTURE_2D, p, GLint(GL_NEAREST));
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, f);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
        whole = whole && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    };
    make(places_, placesFbo_, high_);
    make(strip_, stripFbo_, kStrip);
    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    if (!vao_) gl::GenVertexArrays(1, &vao_);
    if (const GLenum e = gl::GetError(); e == GL_NO_ERROR && whole) {
        PictureMemory::shared().has(PictureMemory::Kind::CardPlaces, bytes());
        return true;
    } else SDL_Log("drag: no room for kept places (0x%x), %zu MB", unsigned(e), bytes() >> 20);
    return false;
}

void CardKept::dropBeside() {
    if (beside_) gl::DeleteTextures(1, &beside_), beside_ = 0;
    if (besideFbo_) gl::DeleteFramebuffers(1, &besideFbo_), besideFbo_ = 0;
    besideKept_.clear();
}

bool CardKept::restBeside(bool wanted) {
    if (!ready(slots_)) return false;
    if (!wanted) {
        if (beside_) dropBeside(), PictureMemory::shared().has(PictureMemory::Kind::CardPlaces, bytes());
        return false;
    }
    if (beside_ || besideRefused_ == slots_) return false;
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {}
    const State state;
    gl::GenTextures(1, &beside_), gl::GenFramebuffers(1, &besideFbo_);
    gl::BindTexture(GL_TEXTURE_2D, beside_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA32UI), kWide, high_, 0, kRgbaInteger, GL_UNSIGNED_INT, nullptr);
    for (GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) gl::TexParameteri(GL_TEXTURE_2D, p, GLint(GL_NEAREST));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, besideFbo_);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, beside_, 0);
    bool whole = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (whole) { // (all of it written once: a driver takes the memory with the first write, and that would be at a press)
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, placesFbo_);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, besideFbo_);
        gl::BlitFramebuffer(0, 0, kWide, high_, 0, 0, kWide, high_, 0x4000 /* GL_COLOR_BUFFER_BIT */, GL_NEAREST);
    }
    if (const GLenum e = gl::GetError(); e != GL_NO_ERROR || !whole) {
        SDL_Log("drag: no room for a second drag's places (0x%x), %zu MB: its press waits for the mesh", unsigned(e), besideBytes() >> 20);
        dropBeside();
        besideRefused_ = slots_;
        return false;
    }
    PictureMemory::shared().has(PictureMemory::Kind::CardPlaces, bytes() + besideBytes());
    return false;
}

bool CardKept::keepBeside(const UploadOrder& order) {
    const auto clusters = order.clusters();
    if (!on_ || !beside_ || !ready(order.size()) || kept_.size() != clusters.size()) return false;
    const State state;
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, placesFbo_);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, besideFbo_);
    size_t from = 0, to = 0; // rows
    const auto copy = [&] {
        if (from < to) gl::BlitFramebuffer(0, GLint(from), kWide, GLint(to), 0, GLint(from), kWide, GLint(to), 0x4000 /* GL_COLOR_BUFFER_BIT */, GL_NEAREST);
    };
    for (uint32_t c = 0; c < clusters.size(); ++c) {
        const size_t begin = clusters[c].firstVertex, end = std::min(begin + clusters[c].vertexCount, slots_);
        if (begin >= end || !kept_[c]) continue;
        const size_t first = begin / size_t(kWide), last = (end - 1) / size_t(kWide) + 1;
        if (first > to || from == to) copy(), from = first, to = last;
        else to = std::max(to, last);
    }
    copy();
    besideKept_ = kept_, besideTo_ = lastTo_; // (to_ counts the drag that begins)
    return true;
}

bool CardKept::goBack() {
    if (!on_ || !beside_ || besideKept_.empty()) return false;
    std::swap(places_, beside_), std::swap(placesFbo_, besideFbo_);
    kept_ = std::move(besideKept_), to_ = besideTo_;
    besideKept_.clear();
    return true;
}

void CardKept::release() {
    dropBeside();
    besideRefused_ = 0;
    if (places_) PictureMemory::shared().has(PictureMemory::Kind::CardPlaces, 0);
    for (GLuint* t : {&places_, &strip_})
        if (*t) gl::DeleteTextures(1, t), *t = 0;
    for (GLuint* f : {&placesFbo_, &stripFbo_})
        if (*f) gl::DeleteFramebuffers(1, f), *f = 0;
    slots_ = 0, high_ = 0, on_ = false, stage_ = Stage::None;
}

void CardKept::bind() const {
    gl::ActiveTexture(GL_TEXTURE0 + GLenum(kUnit));
    gl::BindTexture(GL_TEXTURE_2D, places_);
    gl::ActiveTexture(GL_TEXTURE0);
}

bool CardKept::take(const UploadOrder& order, const std::function<bool(uint32_t)>& reaches, const Points& points, int cardUnit, size_t steps) {
    const auto clusters = order.clusters();
    if (!on_ || !ready(order.size()) || kept_.size() != clusters.size()) return false;
    struct Run {
        size_t begin, end;
    };
    std::vector<Run> fresh, rows; // points | rows of the texture
    const auto add = [](std::vector<Run>& to, size_t begin, size_t end) {
        if (!to.empty() && begin <= to.back().end) to.back().end = std::max(to.back().end, end);
        else to.push_back({begin, end});
    };
    for (uint32_t c = 0; c < clusters.size(); ++c) {
        const size_t begin = clusters[c].firstVertex, end = std::min(begin + clusters[c].vertexCount, slots_);
        if (begin >= end || (!kept_[c] && !reaches(c))) continue;
        if (!std::exchange(kept_[c], uint8_t(1))) add(fresh, begin, end);
        if (steps) add(rows, begin / size_t(kWide), (end - 1) / size_t(kWide) + 1);
    }
    if (fresh.empty() && steps == 0) return true;
    const State state;
    const auto at = [](GLuint p, const char* n) { return gl::GetUniformLocation(p, n); };
    if (!fresh.empty()) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, placesFbo_);
        gl::Viewport(0, 0, kWide, high_);
        gl::UseProgram(first_);
        gl::Uniform3fv(at(first_, "uGridOrigin"), 1, &points.gridOrigin.x);
        gl::Uniform1f(at(first_, "uGridStep"), points.gridStep);
        gl::Uniform2i(at(first_, "uSize"), kWide, high_);
        gl::BindVertexArray(points.vao);
        for (const Run& r : fresh) gl::DrawArrays(GL_POINTS, GLint(r.begin), GLsizei(r.end - r.begin));
    }
    if (steps) {
        gl::UseProgram(step_);
        gl::Uniform1i(at(step_, "uCard"), cardUnit);
        gl::Uniform1i(at(step_, "uCardMap"), GrabWeights::kMapUnit);
        gl::Uniform1i(at(step_, "uGrabWords"), GrabWeights::kUnit);
        gl::Uniform1i(at(step_, "uCardKept"), kUnit);
        const GLint row = at(step_, "uRow");
        bind();
        gl::BindVertexArray(vao_);
        for (const Run& r : rows)
            for (size_t b = r.begin; b < r.end; b += size_t(kStrip)) {
                const int n = int(std::min(size_t(kStrip), r.end - b));
                gl::BindFramebuffer(GL_FRAMEBUFFER, stripFbo_);
                gl::Viewport(0, 0, kWide, n);
                gl::Uniform1i(row, GLint(b));
                gl::DrawArrays(GL_TRIANGLES, 0, 3);
                gl::BindFramebuffer(GL_READ_FRAMEBUFFER, stripFbo_);
                gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, placesFbo_);
                gl::BlitFramebuffer(0, 0, kWide, n, 0, GLint(b), kWide, GLint(b) + n, 0x4000 /* GL_COLOR_BUFFER_BIT */, GL_NEAREST);
            }
        to_ += steps;
    }
    return true;
}

bool CardPick::rest(const CardKeptPoints& points, int cardUnit) {
    if (ready_ || failed_) return false;
    if (!program_) {
        program_ = program("#version 330 core\n" + cardShader(cardKinds()) + kPickVS + kDecode + kPickMain, kPickFS);
        return true;
    }
    const State state;
    failed_ = !linked(program_);
    if (!failed_) {
        gl::GenFramebuffers(1, &fbo_), gl::GenRenderbuffers(1, &color_), gl::GenRenderbuffers(1, &depth_);
        gl::BindRenderbuffer(GL_RENDERBUFFER, color_), gl::RenderbufferStorage(GL_RENDERBUFFER, 0x8D70 /* GL_RGBA32UI */, 1, 1);
        gl::BindRenderbuffer(GL_RENDERBUFFER, depth_), gl::RenderbufferStorage(GL_RENDERBUFFER, 0x8CAC /* GL_DEPTH_COMPONENT32F */, 1, 1);
        gl::BindRenderbuffer(GL_RENDERBUFFER, 0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color_);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
        failed_ = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE;
    }
    if (failed_) release();
    ready_ = !failed_;
    if (ready_) firstDraw(points, cardUnit);
    return false;
}

// One triangle, read back: a press's own first read took 34 ms in place of 3 where the driver had yet to finish the program.
void CardPick::firstDraw(const CardKeptPoints& points, int cardUnit) {
    glm::vec3 place;
    at(points, glm::mat4(1.0f), glm::mat4(1.0f), cardUnit, false, [](bool reached) { if (reached) gl::DrawArrays(GL_TRIANGLES, 0, 3); }, place);
}

void CardPick::release() {
    if (program_) gl::DeleteProgram(program_);
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
    for (const GLuint* b : {&color_, &depth_})
        if (*b) gl::DeleteRenderbuffers(1, b);
    program_ = fbo_ = color_ = depth_ = 0, ready_ = false;
}

glm::mat4 CardPick::narrowed(const glm::mat4& proj, glm::vec2 at, glm::vec2 pixels) {
    glm::mat4 m(1.0f);
    m[0][0] = pixels.x, m[1][1] = pixels.y;
    m[3] = glm::vec4(-at.x * pixels.x, -at.y * pixels.y, 0.0f, 1.0f);
    return m * proj;
}

CardPick::Said CardPick::at(const CardKeptPoints& points, const glm::mat4& view, const glm::mat4& proj, int cardUnit, bool fronts, const std::function<void(bool reached)>& draw, glm::vec3& place) {
    if (!ready_) return Said::Failed;
    const State state;
    GLint writes = 1, func = 0x0201;
    gl::GetIntegerv(0x0B72 /* GL_DEPTH_WRITEMASK */, &writes), gl::GetIntegerv(0x0B74 /* GL_DEPTH_FUNC */, &func);
    const auto u = [&](const char* n) { return gl::GetUniformLocation(program_, n); };
    const glm::mat4 seen = proj * view;
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo_);
    gl::Viewport(0, 0, 1, 1);
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::DepthMask(GL_TRUE);
    const GLuint none[4] = {};
    gl::ClearBufferuiv(0x1800 /* GL_COLOR */, 0, none);
    gl::Clear(GL_DEPTH_BUFFER_BIT);
    gl::Enable(GL_DEPTH_TEST), gl::DepthFunc(0x0201 /* GL_LESS */);
    gl::UseProgram(program_);
    gl::Uniform1i(u("uCard"), cardUnit), gl::Uniform1i(u("uGrabWords"), GrabWeights::kUnit), gl::Uniform1i(u("uCardMap"), GrabWeights::kMapUnit), gl::Uniform1i(u("uCardKept"), CardKept::kUnit);
    gl::Uniform3fv(u("uGridOrigin"), 1, &points.gridOrigin.x), gl::Uniform1f(u("uGridStep"), points.gridStep);
    gl::UniformMatrix4fv(u("uSeen"), 1, GL_FALSE, &seen[0][0]);
    gl::Uniform1i(u("uFronts"), !fronts ? 0 : glm::determinant(glm::mat3(view)) > 0.0f ? 1 : -1);
    gl::BindVertexArray(points.vao);
    for (const bool reached : {true, false}) gl::Uniform1i(u("uReached"), reached ? 1 : 0), draw(reached);
    GLuint got[4] = {};
    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl::ReadPixels(0, 0, 1, 1, 0x8D99 /* GL_RGBA_INTEGER */, GL_UNSIGNED_INT, got); // (waits for what the card still has to do: about a frame)
    gl::DepthMask(writes ? GL_TRUE : GL_FALSE), gl::DepthFunc(GLenum(func));
    if (got[3] != 1u) return Said::Nothing;
    std::memcpy(&place, got, sizeof place);
    return std::isfinite(place.x + place.y + place.z) ? Said::Place : Said::Failed;
}

} // namespace sf
