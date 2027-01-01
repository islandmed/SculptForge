// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the graphics card draws of a drag of steps against what the mesh gets of it (core/CardSteps.h), point by point: every kind the app has and the tests'
// own one (tests/CardProbe.h), with and without symmetry and weights. In pixels of a ball 1800 high (the largest window): 95 % within 0.5, none over 2.
// And a long drag whose steps are worked out once each (render/CardKept.h) against all of them worked anew: none over 0.05, and one wrong step is seen.
// And where a press meets what the card shows of two drags (CardPick) against a ray on the mesh once it has both: none over half a pixel, 'no model' at the same places.
// And a second drag behind the first, before the mesh has either: chained, in the kept places, and laid one after the other.
#include "../CardProbe.h"

#include "core/Commands.h"
#include "core/GrabField.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/UploadOrder.h"
#include "render/Camera.h"
#include "render/CardKept.h"
#include "render/CardShader.h"
#include "render/Clusters.h"
#include "render/GL.h"
#include "render/GrabWeights.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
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

// The points as the app has them on the card, from where the kept steps left them.
const char* kKeptVS = R"(
layout(location = 0) in uvec2 aPos;
layout(location = 1) in uint aNormal;
uniform vec3 uGridOrigin;
uniform float uGridStep;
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
    uvec3 q = uvec3(aPos.x & 0x1FFFFFu, (aPos.x >> 21) | ((aPos.y & 0x3FFu) << 11), (aPos.y >> 10) & 0x1FFFFFu);
    vec3 x = uGridOrigin + vec3(q) * uGridStep, n = decodeNormal(aNormal);
    cardStart(x, n);
    cardMove(x, n);
    vOut = vec4(uWhat == 0 ? x : n, 1.0);
    ivec2 at = ivec2(gl_VertexID % uSize.x, gl_VertexID / uSize.x);
    gl_Position = vec4((vec2(at) + 0.5) / vec2(uSize) * 2.0 - 1.0, 0.0, 1.0);
    gl_PointSize = 1.0;
}
)";

// Rays over the whole view, past the model's edge too: the one-pixel drawing of what `points` shows against the mesh the drags are laid on.
bool pressMeets(CardPick& pick, const CardKeptPoints& points, GLuint indices, const UploadOrder& order, std::span<const ClusterBounds> bounds, const GrabWeights& card, const Mesh& mesh, const BVH& bvh, bool wrong) {
    bool good = true;
    const glm::vec2 size(1400.0f, 1000.0f);
    for (int which = 0; which < 4; ++which) { // as it is | parallel | mirrored, front faces only | the same from inside the ball: nothing
        Camera eye;
        eye.target = glm::vec3(0.0f), eye.distance = 3.4f, eye.yaw = 0.25f, eye.pitch = 0.2f, eye.aspect = size.x / size.y;
        eye.ortho = which == 1;
        if (which == 2) eye = eye.inSpaceOf(glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f)));
        const bool fronts = which >= 2;
        if (which == 3) eye.distance = 0.5f;
        float worst = 0.0f;
        int met = 0, missed = 0, unlike = 0, far = 0;
        for (int i = 0; i < 24; ++i)
            for (int k = 0; k < 18; ++k) {
                const float x = (float(i) + 0.37f) / 24.0f * size.x, y = (float(k) + 0.61f) / 18.0f * size.y; // (between pixels)
                glm::vec3 from, dir, place(0.0f);
                eye.screenRay(x, y, size.x, size.y, from, dir);
                RayHit hit;
                const bool want = bvh.raycast(mesh, from, dir, hit, fronts);
                const glm::mat4 proj = CardPick::narrowed(eye.projection(), {2.0f * x / size.x - 1.0f, 1.0f - 2.0f * y / size.y}, size);
                const CullView near = CullView::from(eye.view(), proj);
                const CardPick::Said said = pick.at(points, eye.view(), proj, 0, fronts, [&](bool reached) {
                    gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
                    for (uint32_t c = 0; c < order.clusters().size(); ++c)
                        if (card.reaches(c) == reached && insideFrustum(near, bounds[c]))
                            gl::DrawElementsBaseVertex(GL_TRIANGLES, GLsizei(order.clusterTriangles(c) * 3), GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(size_t(order.firstTriangle(c)) * 3 * sizeof(uint16_t)),
                                                   GLint(order.clusters()[c].firstVertex));
                }, place);
                if (said == CardPick::Said::Failed || want != (said == CardPick::Said::Place)) {
                    ++unlike;
                    continue;
                }
                if (!want) {
                    ++missed;
                    continue;
                }
                ++met;
                const float off = glm::distance(place, hit.position) / eye.worldPerPixel(hit.position, size.y);
                worst = std::max(worst, off), far += off > 0.5f;
            }
        const bool same = unlike == 0 && far == 0;
        const bool ok = same != wrong || (wrong && which == 3); // (from inside no drag need be in sight)
        std::printf("  where a press meets it, %s: %d rays on the model, %d beside it, %d unlike, %d over half a pixel, worst %.4f px%s\n", which == 0 ? "perspective" : which == 1 ? "parallel" : which == 2 ? "mirrored, front faces" : "front faces, from inside", met, missed,
                    unlike, far, worst, ok && (met > 100 || which == 3) ? "" : "  FAILED");
        good &= ok && (met > 100 || which == 3);
    }
    return good;
}

int kept() {
    const GLuint vs = shader(GL_VERTEX_SHADER, "#version 330 core\n" + cardShader() + kKeptVS), fs = shader(GL_FRAGMENT_SHADER, kFS), program = gl::CreateProgram();
    if (!vs || !fs) return 1;
    gl::AttachShader(program, vs), gl::AttachShader(program, fs), gl::LinkProgram(program);
    GLint linked = 0;
    gl::GetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) return std::printf("the kept places' program does not link\n"), 1;
    const auto at = [&](const char* n) { return gl::GetUniformLocation(program, n); };
    const Mesh ball = makeIcosphere(7); // (80 clusters: with 20 both sides had all of theirs from the first step on)
    UploadOrder order;
    order.build(ball);
    const auto from = order.fromGpu();
    const int high = int((order.size() + kWide - 1) / kWide);
    AABB box;
    for (const glm::vec3& p : ball.positions) box.expand(p);
    const PositionGrid grid = PositionGrid::around(box);
    std::vector<PackedVertex> data(order.size());
    for (size_t s = 0; s < order.size(); ++s) packVertex(grid, ball.positions[from[s]], ball.normals[from[s]], 0.0f, data[s]);
    std::vector<ClusterBounds> bounds(order.clusters().size());
    for (size_t c = 0; c < bounds.size(); ++c) {
        const auto& k = order.clusters()[c];
        AABB b;
        for (uint32_t s = k.firstVertex; s < k.firstVertex + k.vertexCount && s < order.size(); ++s) b.expand(ball.positions[from[s]]);
        bounds[c].center = b.center(), bounds[c].radius = 0.5f * glm::length(b.max - b.min) + 1e-4f;
    }
    std::vector<uint16_t> triangles(order.triangleCount() * 3);
    for (uint32_t c = 0; c < order.clusters().size(); ++c) order.localTriangles(ball, c, triangles.data() + size_t(order.firstTriangle(c)) * 3);
    GLuint vao = 0, points = 0, target = 0, fbo = 0, numbers = 0, texture = 0, indices = 0;
    gl::GenVertexArrays(1, &vao), gl::BindVertexArray(vao);
    gl::GenBuffers(1, &indices), gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
    gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(triangles.size() * sizeof(uint16_t)), triangles.data(), GL_STATIC_DRAW);
    gl::GenBuffers(1, &points), gl::BindBuffer(GL_ARRAY_BUFFER, points);
    gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(data.size() * sizeof(PackedVertex)), data.data(), GL_STATIC_DRAW);
    gl::EnableVertexAttribArray(0), gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_INT, sizeof(PackedVertex), nullptr);
    gl::EnableVertexAttribArray(1), gl::VertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(PackedVertex), reinterpret_cast<const void*>(sizeof(uint32_t) * 2));
    gl::GenTextures(1, &target), gl::BindTexture(GL_TEXTURE_2D, target);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA32F), kWide, high, 0, GL_RGBA, GL_FLOAT, nullptr);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::GenFramebuffers(1, &fbo), gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    gl::GenBuffers(1, &numbers), gl::GenTextures(1, &texture);
    const auto send = [&](const std::vector<glm::vec4>& list) {
        gl::BindBuffer(GL_TEXTURE_BUFFER, numbers);
        gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(list.size() * sizeof(glm::vec4)), list.data(), GL_STATIC_DRAW);
        gl::ActiveTexture(GL_TEXTURE0);
        gl::BindTexture(GL_TEXTURE_BUFFER, texture);
        gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, numbers);
    };
    const auto draw = [&](std::vector<glm::vec4> (&shown)[2]) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
        gl::Viewport(0, 0, kWide, high);
        gl::Disable(GL_DEPTH_TEST);
        gl::UseProgram(program);
        gl::Uniform1i(at("uCard"), 0), gl::Uniform1i(at("uGrabWords"), GrabWeights::kUnit), gl::Uniform1i(at("uCardMap"), GrabWeights::kMapUnit), gl::Uniform1i(at("uCardKept"), CardKept::kUnit);
        gl::Uniform2i(at("uSize"), kWide, high);
        gl::Uniform3fv(at("uGridOrigin"), 1, &grid.origin.x), gl::Uniform1f(at("uGridStep"), grid.step);
        gl::BindVertexArray(vao);
        for (int what = 0; what < 2; ++what) {
            gl::Uniform1i(at("uWhat"), what);
            gl::DrawArrays(GL_POINTS, 0, GLsizei(order.size()));
            shown[what].resize(size_t(kWide) * size_t(high));
            gl::ReadPixels(0, 0, kWide, high, GL_RGBA, GL_FLOAT, shown[what].data());
        }
    };

    ElasticPath path; // 10 s to and fro
    path.begin(glm::vec3(0.4f, 0.0f, std::sqrt(0.84f)), 0.15f, KelvinletSettings{}); // (small: clusters join under way)
    for (int i = 0; path.run().whole < 300; ++i) { // (on the ball, and a little higher each time)
        const float across = i % 2 ? 0.1f : 0.6f, up = std::min(0.04f * float(i), 0.7f);
        path.dragTo(glm::vec3(across, up, std::sqrt(1.0f - across * across - up * up)), 0.9f);
    }
    path.dragTo(glm::vec3(0.35f, 0.1f, 1.0f), 0.9f);
    const CardRun drag = path.run();
    CardKept keep;
    GrabWeights card;
    int bad = 0;
    for (const bool x : {false, true})
        for (const bool wrong : {false, true}) {
            Document d = makeDoc(ball);
            const std::vector<SymCopy> copies = d.sculptor.cardCopies(d.mesh, d.bvh, Symmetry{x, false, false}, glm::vec3(0.4f, 0.0f, 0.9f), drag.radius);
            const auto stretch = [&](size_t a, size_t b) {
                CardRun part = drag;
                const auto each = std::ptrdiff_t(drag.kind->step.size());
                part.steps.assign(drag.steps.begin() + std::ptrdiff_t(a) * each, drag.steps.begin() + std::ptrdiff_t(b) * each);
                if (wrong && a <= 150 && 150 < b) part.steps[(150 - a) * size_t(each) + 1] *= 1.05f; // (one step of the 300 a twentieth too long)
                return cardNumbers(part, copies, nullptr, 0);
            };
            std::vector<glm::vec4> anew[2], once[2];
            send(cardNumbers(drag, copies, nullptr, 0));
            draw(anew);
            for (int i = 0; i < 8 && keep.rest(order.size(), {vao, grid.origin, grid.step}); ++i) {} // (as at rest: a piece a call)
            bool ok = keep.ready(order.size()) && card.setSteps(drag, order, false);
            keep.begin(order.clusters().size());
            size_t reached = 0, began = 0, first = 0;
            for (size_t a = 0, n = 1; a < drag.whole && ok; a += n) { // (a frame has one to seven new steps)
                n = std::min(1 + a % 7, drag.whole - a);
                const std::vector<glm::vec4> balls = cardReaches(drag, copies, a);
                card.reachSteps(bounds, std::span(balls).first(n * copies.size())); // (only these: most clusters join under way)
                if (a == 0)
                    for (uint32_t c = 0; c < bounds.size(); ++c) began += card.reaches(c);
                send(stretch(a, a + n));
                ok = keep.take(order, [&](uint32_t c) { return card.reaches(c); }, {vao, grid.origin, grid.step}, 0, n);
            }
            card.reachSteps(bounds, cardReaches(drag, copies, drag.whole)); // (the step the pen is in may reach more)
            ok = ok && keep.take(order, [&](uint32_t c) { return card.reaches(c); }, {vao, grid.origin, grid.step}, 0, 0);
            for (uint32_t c = 0; c < bounds.size(); ++c) reached += card.reaches(c);
            std::vector<glm::vec4> open = stretch(drag.whole, drag.count());
            open[1].z = float(CardKept::kWide);
            send(open);
            keep.bind();
            draw(once);
            float worst = 0.0f, turned = 0.0f;
            size_t moved = 0, same = 0;
            for (uint32_t c = 0; c < bounds.size(); ++c) {
                if (!card.reaches(c)) continue; // (drawn as it stands on the mesh)
                const auto& k = order.clusters()[c];
                for (size_t s = k.firstVertex; s < k.firstVertex + k.vertexCount && s < order.size(); ++s) {
                    const glm::vec3 a(anew[0][s]), b(once[0][s]);
                    first += a != unpackPosition(grid, data[s]);
                    ++moved, same += a == b;
                    worst = std::max(worst, glm::distance(a, b) * kPixels);
                    if (!(glm::distance(a, b) < 1e3f)) worst = 1e9f; // (not a number)
                    turned = std::max(turned, glm::degrees(2.0f * std::asin(std::min(1.0f, 0.5f * glm::distance(glm::vec3(anew[1][s]), glm::vec3(once[1][s]))))));
                }
            }
            const bool close = worst <= 0.05f && turned < 1.0f;
            ok = ok && keep.to() == drag.whole && drag.whole >= 300 && first > 500 && began < reached && close != wrong;
            std::printf("kept places, %zu steps, %zu copies%s: %zu clusters, then %zu of %zu, %zu points, %zu to the bit, worst %.4f px, %.3f degrees%s\n", drag.count(), copies.size(), wrong ? ", ONE STEP WRONG" : "", began, reached, bounds.size(), moved, same,
                        worst, turned, ok ? "" : "  FAILED");
            bad += !ok;
            card.dropSteps();
        }
    CardPick pick;
    while (pick.rest()) {}
    if (!pick.ready()) ++bad, std::printf("  FAILED: where a press meets it can't be drawn\n");
    // Two drags: the second with another radius, over what the first has pulled up. Wrong: the second begun from the mesh, as if the first were not there.
    for (const bool x : {false, true})
        for (const bool wrong : {false, true}) {
            ElasticPath one, two;
            one.begin(glm::vec3(0.4f, 0.0f, std::sqrt(0.84f)), 0.3f, KelvinletSettings{});
            one.dragTo(glm::vec3(0.45f, 0.35f, 1.0f), 0.9f), one.dragTo(glm::vec3(0.2f, 0.4f, 1.05f), 0.7f);
            two.begin(glm::vec3(0.3f, 0.3f, 1.0f), 0.18f, KelvinletSettings{});
            two.dragTo(glm::vec3(0.35f, -0.1f, 1.1f), 0.9f), two.dragTo(glm::vec3(0.02f, -0.05f, 1.0f), 0.8f);
            Document d = makeDoc(ball);
            std::vector<CardDrag> drags;
            for (const ElasticPath* p : {&one, &two}) drags.push_back({p->run(), d.sculptor.cardCopies(d.mesh, d.bvh, Symmetry{x, false, false}, glm::vec3(0.4f, 0.0f, 0.9f), p->run().radius), 0});
            std::vector<glm::vec4> chained[2], once[2];
            std::vector<glm::vec4> list = cardNumbers(drags);
            const size_t second = size_t(list[1].w);
            if (wrong) list = cardNumbers(std::span<const CardDrag>(drags).last(1)); // (what is drawn if the link is lost)
            send(list);
            draw(chained);
            bool ok = second > 0 && card.setSteps(drags[0].run, order, false) && keep.ready(order.size());
            keep.begin(order.clusters().size());
            for (const CardDrag& g : drags) { // (as Renderer::cardBehind: the first with the step the pen was in when it lifted)
                if (&g != drags.data()) keep.behind();
                card.reachSteps(bounds, cardReaches(g.run, g.copies));
                send(cardNumbers(g.run, g.copies, nullptr, 0));
                ok = ok && keep.take(order, [&](uint32_t c) { return card.reaches(c); }, {vao, grid.origin, grid.step}, 0, g.run.count());
            }
            CardRun none = drags[1].run;
            none.steps.clear(), none.whole = 0;
            std::vector<glm::vec4> open = cardNumbers(none, drags[1].copies, nullptr, 0);
            open[1].z = float(CardKept::kWide);
            send(open);
            keep.bind();
            draw(once);
            for (const CardDrag& g : drags) {
                d.sculptor.beginStroke(d.mesh, "Card");
                d.sculptor.layCard(d.mesh, d.bvh, g.run, g.copies);
                d.undo.push(d.sculptor.endStroke());
            }
            std::vector<float> off;
            float apart = 0.0f;
            for (uint32_t c = 0; c < bounds.size(); ++c) {
                if (!card.reaches(c)) continue;
                const auto& k = order.clusters()[c];
                for (size_t s = k.firstVertex; s < k.firstVertex + k.vertexCount && s < order.size(); ++s) {
                    const glm::vec3 a(chained[0][s]), b(once[0][s]), laid = d.mesh.positions[from[s]];
                    if (laid == ball.positions[from[s]] && b == a) continue;
                    apart = std::max(apart, glm::distance(a, b) * kPixels);
                    if (!(glm::distance(a, b) < 1e3f)) apart = 1e9f; // (not a number)
                    off.push_back(glm::distance(b, laid) * kPixels);
                }
            }
            std::sort(off.begin(), off.end());
            const bool lies = off.size() > 500 && off[off.size() * 95 / 100] <= 0.5f && off.back() <= 2.0f;
            ok = ok && lies && (apart <= 0.05f) != wrong && d.undo.undoCount() == 2;
            std::printf("two drags, %zu copies%s: %zu + %zu steps, %zu points, kept against chained %.4f px, against the mesh p95 %.4f, worst %.4f%s\n", drags[0].copies.size(), wrong ? ", THE FIRST LOST" : "",
                        drags[0].run.count(), drags[1].run.count(), off.size(), apart, off.empty() ? 0.0f : off[off.size() * 95 / 100], off.empty() ? 0.0f : off.back(), ok ? "" : "  FAILED");
            if (wrong) { // (the kept places hold both: the chained numbers say what is shown without the first)
                keep.end();
                send(list);
            }
            std::vector<ClusterBounds> shown(bounds.size()); // (round the points as they are drawn: a drag takes some a good way off)
            for (size_t c = 0; c < shown.size(); ++c) {
                const auto& k = order.clusters()[c];
                AABB b;
                for (size_t s = k.firstVertex; s < k.firstVertex + k.vertexCount && s < order.size(); ++s) b.expand(glm::vec3(chained[0][s]));
                shown[c].center = b.center(), shown[c].radius = 0.5f * glm::length(b.max - b.min) + 1e-3f;
            }
            ok = pressMeets(pick, {vao, grid.origin, grid.step}, indices, order, shown, card, d.mesh, d.bvh, wrong);
            bad += !ok;
            card.dropSteps();
        }
    pick.release();
    keep.refuse(order.size()); // (a card without the room: a drag finds nothing ready, and the card isn't asked again)
    if (keep.bytes() != 0 || keep.ready(order.size()) || keep.rest(order.size(), {vao, grid.origin, grid.step}) || !keep.refused(order.size())) ++bad, std::printf("  FAILED: refused, and yet asked\n");
    keep.release(), card.release();
    if (keep.bytes() != 0 || gl::GetError() != GL_NO_ERROR) ++bad, std::printf("  FAILED: a GL error, or room not given back\n");
    return bad;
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
    if (!context) {
        std::fprintf(stderr, "OpenGL: %s\n", SDL_GetError());
        const char* none = std::getenv("SF_NO_OPENGL_IN_JOB"); // (as picture_shade)
        if (!none || std::strcmp(none, "1") != 0) return 2;
        std::printf("SKIPPED: this job has no OpenGL (SF_NO_OPENGL_IN_JOB=1)\n");
        return 77;
    }
    SDL_GL_MakeCurrent(window, context);
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) return std::fprintf(stderr, "no %s\n", missing), 2;
    std::printf("%s\n", reinterpret_cast<const char*>(gl::GetString(GL_RENDERER)));
    const int code = run() + kept() ? 1 : 0;
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return code;
}
