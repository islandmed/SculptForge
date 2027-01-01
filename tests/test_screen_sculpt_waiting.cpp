// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture that wait for the mesh (core/ScreenSculptWait.cpp): what a turned view moves the mesh's points by is the strokes' own
// dabs, one after the other, for every brush the picture takes, on the side it never showed too. Anything else is a jump, or a hole, when the mesh arrives.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Symmetry.h"
#include "core/ThreadPool.h"

#include <glm/gtc/matrix_transform.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

using namespace sf;

namespace {

constexpr int kWide = 640, kHigh = 512;

void waitingIsTheDabs(BrushType brush, bool ortho, float focal, bool invert, bool scribble = false, bool mirrored = false, bool late = false) {
    const SymCopy copy{glm::mat3(glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f))};
    Mesh m = makeQuadSphere(200, 2.0f);
    m.clearDirty(); // (as with the renderer: a list of twins holds for no mesh whose triangles are still marked)
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.4f, 0.3f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const float half = 1.3f, aspect = float(kWide) / float(kHigh);
    v.proj = ortho ? glm::ortho(-half * aspect, half * aspect, -half, half, 0.1f, 10.0f) : glm::perspective(2.0f * std::atan(half / 4.0f), aspect, 0.1f, 10.0f);
    v.width = kWide, v.height = kHigh;
    std::vector<float> depth(size_t(kWide) * kHigh, 1.0f);
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const glm::vec2 ndc((float(x) + 0.5f) / kWide * 2.0f - 1.0f, (float(y) + 0.5f) / kHigh * 2.0f - 1.0f);
            const glm::vec4 a = back * glm::vec4(ndc, -1.0f, 1.0f), b = back * glm::vec4(ndc, 1.0f, 1.0f);
            const glm::vec3 o = glm::vec3(a) / a.w, d = glm::normalize(glm::vec3(b) / b.w - o);
            const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
            if (q < 0.0f) continue;
            const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
            depth[size_t(y) * kWide + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
        }
    // Two strokes on across the ball's rim (off the ball a dab takes the nearest place it shows).
    std::vector<ScreenSculpt> pics(2);
    const auto twins = mirrored ? ScreenSculpt::twins(m, copy) : nullptr; // (without them lay() makes the planes anew, and the mesh isn't where the picture was)
    for (size_t k = 0; k < pics.size(); ++k) {
        const float r = 70.0f - 20.0f * float(k);
        if (k == 0) {
            CHECK(pics[0].begin(v, depth));
            if (mirrored) CHECK(pics[0].mirror(copy));
            pics[0].ground(m, 1, nullptr, {}, false, {}, nullptr, late ? nullptr : twins.get());
        } else {
            pics[k].beginOn(pics[k - 1]);
            if (mirrored) CHECK(pics[k].mirror(copy));
        }
        const int steps = scribble ? 400 : 90; // (a scribble: eleven times across the ball without a lift)
        for (int i = 0; i <= steps; ++i) {
            const float t = float(i) / float(steps), to = std::abs(std::remainder(11.0f * t, 2.0f));
            ScreenSculpt::Dab d;
            d.x = kWide * (0.35f + 0.55f * t), d.y = kHigh * (0.35f + 0.15f * float(k) + 0.1f * t), d.radius = r, d.strength = 0.5f, d.focal = focal, d.share = 0.35f;
            if (scribble) d.x = kWide * (0.35f + 0.3f * to), d.y = kHigh * (0.25f + 0.5f * t);
            d.brush = brush, d.invert = invert;
            pics[k].dab(d);
        }
    }
    const std::vector<const ScreenSculpt*> all{&pics[0], &pics[1]};
    const auto t0 = std::chrono::steady_clock::now();
    const ScreenSculpt::Waiting w = ScreenSculpt::waiting(all);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    double listed = 0.0, full = 0.0; // dabs a cell names
    for (size_t c = 3, cells = size_t(w.data[1].x) * size_t(w.data[1].y) * size_t(w.data[1].z); c < cells + 3; ++c)
        if (const float n = w.data[size_t(w.data[1].w) + c - 3].y; n > 0.0f) listed += double(n), full += 1.0;
    std::printf("  %.2f ms, %.0f dabs in all, %.1f a cell\n", ms, double((w.data[1].w - 3.0f) / 5.0f), listed / std::max(full, 1.0));
    CHECK(!w.data.empty() && ScreenSculpt::waiting({}).data.empty());
    std::vector<std::vector<ScreenSculpt::OnMesh>> dabs;
    for (const ScreenSculpt& p : pics) dabs.push_back(p.onMesh(nullptr, nullptr));
    const ScreenSculpt::OnMesh::Image image{&copy};
    size_t deep = 0; // dabs that weighed a point by where it began (PlaneKernel::byStart)
    const auto laid = [&](const glm::vec3& x) {
        ScreenSculpt::Point p;
        p.x = x;
        for (const auto& stroke : dabs) {
            p.from = ScreenSculpt::Point{}.from;
            for (const ScreenSculpt::OnMesh& d : stroke)
                if (glm::vec3 by; d.remember(p, mirrored ? &image : nullptr), d.offset(p, mirrored ? &image : nullptr, by)) deep += d.kernel.byStart(p.from) > 0.0f && by != glm::vec3(0.0f), p.x += by;
        }
        return p.x;
    };
    const float px = v.proj[1][1] * 0.5f * kHigh / (ortho ? 1.0f : 3.0f); // pixels per unit, about
    const glm::vec3 eye(glm::inverse(v.view)[3]);
    float worst = 0.0f, top = 0.0f, hidden = 0.0f;
    double tilt = 0.0, turned = 0.0;
    size_t count = 0;
    for (size_t k = 0; k < (scribble ? 1 : 3) * m.positions.size(); ++k) { // (the ball, and two shells inside it, inverted outside: a wall far beyond a dab's plane)
        const size_t i = k % m.positions.size();
        const glm::vec3 from = m.positions[i] * (1.0f + (invert ? 0.11f : -0.11f) * float(k / m.positions.size())), normal = m.normals[i], to = laid(from);
        glm::vec3 p = from, n = normal;
        ScreenSculpt::waitedMove(w, p, n);
        const float way = glm::distance(to, from);
        CHECK(way <= w.most);
        worst = std::max(worst, glm::distance(p, to) * px), top = std::max(top, way * px);
        if (way * px <= 1.0f) continue;
        if (glm::dot(normal, ortho ? glm::vec3(glm::inverse(v.view)[2]) : eye - from) < 0.0f) hidden = std::max(hidden, way * px);
        if (i % 7) continue;
        const glm::vec3 a = glm::normalize(std::abs(normal.x) < 0.9f ? glm::cross(normal, glm::vec3(1.0f, 0.0f, 0.0f)) : glm::cross(normal, glm::vec3(0.0f, 1.0f, 0.0f)));
        const glm::vec3 b = glm::cross(normal, a);
        const float e = 1e-3f;
        const glm::vec3 across = glm::cross(laid(from + a * e) - laid(from - a * e), laid(from + b * e) - laid(from - b * e));
        if (glm::length(across) < 1e-9f) continue; // (folded flat)
        const glm::vec3 want = glm::normalize(across);
        tilt += double(glm::length(n - want)), turned += double(glm::length(normal - want)), ++count;
    }
    tilt /= double(std::max<size_t>(count, 1)), turned /= double(std::max<size_t>(count, 1));
    std::printf("  brush %d%s%s, focal %.1f: up to %.1f px (out of sight %.1f), at most %.4f px from the dabs, normals %.4f off (unmoved %.4f), bound %.0f px, %zu KB, %zu by where they began\n", int(brush),
                invert ? " inverted" : "", ortho ? ", flat view" : mirrored ? ", mirrored" : "", double(focal), double(top), double(hidden), double(worst), tilt, turned, double(w.most * px), w.data.size() / 64, deep);
    // ... and where the mesh itself is once they are laid.
    Mesh done = m;
    ScreenSculpt::Scratch scratch;
    scratch.twins = twins.get();
    for (ScreenSculpt& pic : pics) {
        CHECK(pic.needsTwins() == late);
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(done, scratch, points, moves);
        for (size_t i = 0; i < points.size(); ++i) done.positions[points[i]] += moves[i];
        done.recomputeAllNormals();
    }
    float jump = 0.0f;
    for (size_t i = 0; i < m.positions.size(); ++i) {
        glm::vec3 p = m.positions[i], n = m.normals[i];
        ScreenSculpt::waitedMove(w, p, n);
        jump = std::max(jump, glm::distance(p, done.positions[i]) * px);
    }
    std::printf("    at most %.4f px from the laid mesh%s\n", double(jump), late ? " (KNOWN: the list of twins came after the press, and not done again)" : "");
    CHECK(jump < (late ? 3.0f : 0.05f));
    CHECK(top > 1.0f);
    CHECK(worst < 0.02f);
    CHECK(tilt < 0.1 * turned + 0.004);
    if (brush == BrushType::Clay && !scribble) CHECK(deep > 1000);
    if (brush == BrushType::Standard && !scribble) CHECK(hidden > 2.0f);
}

// The same strokes with every dab in every cell: what the short lists leave out must not matter.
ScreenSculpt::Waiting whole(const ScreenSculpt::Waiting& w) {
    ScreenSculpt::Waiting all = w;
    const size_t cells = size_t(w.data[1].w), dabs = (cells - 3) / 5, n = size_t(w.data[1].x) * size_t(w.data[1].y) * size_t(w.data[1].z);
    all.data.resize(cells + n + (dabs + 3) / 4);
    for (size_t c = 0; c < n; ++c) all.data[cells + c] = {0.0f, float(dabs), 0.0f, 0.0f};
    for (size_t i = 0; i < dabs; ++i) all.data[cells + n + i / 4][int(i % 4)] = float(i);
    all.data[2].x = float(cells + n);
    return all;
}

// `strokes` strokes at full Intensity over one spot, one on the other: each on the plane the last one left.
void shortListsAreEnough(BrushType brush, int strokes, bool mirrored) {
    const SymCopy copy{glm::mat3(glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f))};
    const Mesh m = makeQuadSphere(120, 2.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.62f, float(kWide) / float(kHigh), 0.1f, 10.0f), v.width = kWide, v.height = kHigh;
    std::vector<float> depth(size_t(kWide) * kHigh, 1.0f);
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const glm::vec4 b = back * glm::vec4((float(x) + 0.5f) / kWide * 2.0f - 1.0f, (float(y) + 0.5f) / kHigh * 2.0f - 1.0f, 1.0f, 1.0f);
            const glm::vec3 o(0.0f, 0.0f, 4.0f), d = glm::normalize(glm::vec3(b) / b.w - o);
            const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
            if (q < 0.0f) continue;
            const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
            depth[size_t(y) * kWide + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
        }
    std::vector<ScreenSculpt> pics(static_cast<size_t>(strokes));
    for (size_t k = 0; k < pics.size(); ++k) {
        if (k == 0) CHECK(pics[0].begin(v, depth));
        else pics[k].beginOn(pics[k - 1]);
        if (mirrored) CHECK(pics[k].mirror(copy));
        else pics[k].roam();
        if (k == 0) pics[0].ground(m, 1);
        for (int i = 0; i < 30; ++i) {
            ScreenSculpt::Dab d;
            d.x = kWide * 0.45f + float(i % 10), d.y = kHigh * 0.5f + float(i % 3), d.radius = 40.0f, d.strength = 1.0f, d.share = 0.5f, d.brush = brush;
            pics[k].dab(d);
        }
    }
    std::vector<const ScreenSculpt*> all;
    for (const ScreenSculpt& p : pics) all.push_back(&p);
    const ScreenSculpt::Waiting w = ScreenSculpt::waiting(all), full = whole(w);
    CHECK(!w.data.empty());
    size_t moved = 0;
    float top = 0.0f;
    for (size_t k = 0; k < 3 * m.positions.size(); ++k) { // (the ball, and shells off it, which the dabs reach on their way)
        const size_t i = k % m.positions.size();
        const glm::vec3 from = m.positions[i] * (1.0f + 0.06f * float(k / m.positions.size()));
        glm::vec3 a = from, an = m.normals[i], b = from, bn = m.normals[i];
        ScreenSculpt::waitedMove(w, a, an), ScreenSculpt::waitedMove(full, b, bn);
        CHECK(a == b && an == bn);
        CHECK(glm::distance(b, from) <= w.most);
        moved += b != from, top = std::max(top, glm::distance(b, from));
    }
    const float radius = 40.0f * 3.0f / (v.proj[1][1] * 0.5f * kHigh);
    std::printf("  brush %d, %d strokes in one spot%s: up to %.2f radii, bound %.2f\n", int(brush), strokes, mirrored ? ", mirrored" : "", double(top / radius), double(w.most / radius));
    CHECK(moved > 100);
    if (brush == BrushType::Clay && strokes >= 10) CHECK(top > 1.0f * radius);
}

} // namespace

// Whether a press lands on the model is asked of the picture as the strokes have left it, not as it began: the app turns the camera beside it.
TEST(screen_sculpt_a_press_past_the_old_outline_finds_what_was_raised_there) {
    for (const bool carved : {false, true}) {
        Mesh m = makeQuadSphere(200, 2.0f);
        m.clearDirty();
        ScreenSculpt::View v;
        const float half = 1.3f, aspect = float(kWide) / float(kHigh);
        v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)), v.proj = glm::ortho(-half * aspect, half * aspect, -half, half, 0.1f, 10.0f);
        v.width = kWide, v.height = kHigh;
        const float px = 2.0f * half / float(kHigh), edge = 0.5f * kWide + 1.0f / px; // (the ball's outline on the line through its middle)
        std::vector<float> depth(size_t(kWide) * kHigh, 1.0f);
        for (int y = 0; y < kHigh; ++y)
            for (int x = 0; x < kWide; ++x) {
                const float a = (float(x) + 0.5f - 0.5f * kWide) * px, b = (float(y) + 0.5f - 0.5f * kHigh) * px, q = 1.0f - a * a - b * b;
                if (q > 0.0f) depth[size_t(y) * kWide + size_t(x)] = (v.proj * v.view * glm::vec4(a, b, std::sqrt(q), 1.0f)).z * 0.5f + 0.5f;
            }
        ScreenSculpt first, next;
        CHECK(first.begin(v, depth));
        first.roam();
        first.ground(m, 1);
        const float mid = 0.5f * kHigh, beside = edge + 6.0f, within = edge - 6.0f;
        CHECK(!first.shows(beside, mid) && first.shows(within, mid)); // (no dab yet)
        // (A dab is a ball in space: 8 px inside the outline the surface is 56 px nearer than the outline, and the brush must reach that far.)
        for (int i = 0; i < 24; ++i) {
            ScreenSculpt::Dab d;
            d.x = edge - 8.0f, d.y = mid + 0.5f * float(i) - 6.0f, d.radius = 110.0f, d.strength = 0.8f, d.share = 0.35f, d.brush = BrushType::Standard, d.invert = carved;
            CHECK(first.dab(d));
        }
        // Where the mesh has its outline with that stroke on it.
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        Mesh laid = m;
        first.lay(laid, scratch, points, moves);
        for (size_t i = 0; i < points.size(); ++i) laid.positions[points[i]] += moves[i];
        float out = 0.0f, known = 0.0f; // known: of the points the picture saw at the press. A carved outline is made of those that lay behind it
        for (size_t i = 0; i < laid.positions.size(); ++i) {
            if (!(std::abs(laid.positions[i].y) < 2.0f * px)) continue;
            const float at = 0.5f * kWide + laid.positions[i].x / px;
            out = std::max(out, at);
            if (m.positions[i].z > 0.0f) known = std::max(known, at);
        }
        // Along the line through the middle: never the model where there is none, nor nothing where it is. What the picture can't know it says, and only between
        // where the points it saw have come to (5.4 px: they end up to 3.4 px short of the mesh's, at a grid's cell) and the old outline.
        const auto right = [&](const ScreenSculpt& s) {
            size_t wrong = 0, open = 0;
            for (float x = edge - 80.0f; x < edge + 40.0f; x += 1.0f) {
                const bool shows = s.shows(x, mid), unseen = s.unseen(x, mid);
                open += unseen;
                wrong += shows && unseen;
                wrong += x > out + 3.0f && shows;
                wrong += x < out - 3.0f && !shows && !unseen;
                wrong += unseen && (!carved || x < known - 5.4f || x > edge + 1.0f);
            }
            std::printf("  %.0f px it can't know, %zu wrong\n", double(open), wrong);
            return wrong == 0 && (open > 0) == carved;
        };
        std::printf("  %s: the outline %.1f px %s\n", carved ? "carved" : "raised", double(std::abs(out - edge)), out > edge ? "out" : "in");
        CHECK(carved ? out < edge - 9.0f : out > edge + 9.0f);
        CHECK(first.shows(beside, mid) == !carved && first.shows(within, mid) == !carved);
        CHECK(right(first));
        CHECK(!first.shows(-1.0f, mid) && !first.shows(float(kWide), mid));
        // The next stroke, before a dab of its own: it has no points yet, and shows the same.
        next.beginOn(first);
        next.roam();
        CHECK(next.shows(beside, mid) == !carved && next.shows(within, mid) == !carved);
        CHECK(right(next));
    }
}

TEST(screen_sculpt_waiting_short_lists_leave_nothing_out) {
    for (BrushType b : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Trim, BrushType::Crease, BrushType::Pinch, BrushType::SharpCrease}) shortListsAreEnough(b, 10, false);
    shortListsAreEnough(BrushType::Clay, 20, false);
    shortListsAreEnough(BrushType::Clay, 10, true);
    shortListsAreEnough(BrushType::Clay, 20, true); // (an image moves on top of its own dab, so its share is a sum: twenty strokes don't outgrow that either)
}

// What the strokes that wait do to the mesh, 23 cases in four tests (8 + 6 + 3 + 6): one test took up to 203 s, and over 20 minutes in the sanitizer build.
TEST(screen_sculpt_waiting_strokes_move_the_mesh_by_their_dabs) {
    for (BrushType b : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Trim}) {
        CHECK(ScreenSculpt::takes(b));
        waitingIsTheDabs(b, false, 0.0f, false);
        waitingIsTheDabs(b, false, 0.4f, true);
    }
}

TEST(screen_sculpt_waiting_strokes_move_the_mesh_by_their_dabs_narrow_brushes) {
    for (BrushType b : {BrushType::Crease, BrushType::Pinch, BrushType::SharpCrease}) {
        CHECK(ScreenSculpt::takes(b));
        waitingIsTheDabs(b, false, 0.0f, false);
        waitingIsTheDabs(b, false, 0.4f, true);
    }
}

TEST(screen_sculpt_waiting_strokes_move_the_mesh_by_their_dabs_flat_view_and_to_and_fro) {
    waitingIsTheDabs(BrushType::Standard, true, 0.0f, false);
    waitingIsTheDabs(BrushType::Standard, false, 0.0f, false, true);
    waitingIsTheDabs(BrushType::Clay, false, 0.0f, false, true);
}

// With a mirror image: strokes that begin on one side and cross the plane, where a dab and its image reach the same points.
TEST(screen_sculpt_waiting_strokes_move_the_mesh_by_their_dabs_mirrored) {
    for (BrushType b : {BrushType::Standard, BrushType::Clay, BrushType::Trim, BrushType::SharpCrease}) waitingIsTheDabs(b, false, 0.0f, false, false, true);
    waitingIsTheDabs(BrushType::Clay, true, 0.0f, false, false, true);
    waitingIsTheDabs(BrushType::Clay, false, 0.0f, false, true, true);
}

// KNOWN: pressed before the mesh's list of twins was there, a mirrored stroke gets its planes anew when it is laid as it is, so the mesh ends a little beside the picture.
// The app does such a stroke again with the list first (screen_sculpt_a_mirrored_stroke_begun_before_its_twins_is_done_again_with_them).
TEST(screen_sculpt_a_mirrored_stroke_begun_before_its_twins_lands_near_its_picture) {
    for (BrushType b : {BrushType::Standard, BrushType::Clay, BrushType::Trim, BrushType::SharpCrease}) waitingIsTheDabs(b, false, 0.0f, false, false, true, true);
}

namespace {

// A push out along the dabs' plane that goes by where the surface faces: a rule that reads the normal, so it is carried at every dab.
struct Leaning : ScreenSculpt::Rule {
    Leaning() { normals = true; }
    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const float t = 1.0f - glm::distance(p.x, d.kernel.center) / d.kernel.r;
        if (!(t > 0.0f)) return glm::vec3(0.0f);
        return d.kernel.areaNormal * (d.kernel.r * 0.06f * t * t * std::max(glm::dot(p.normal, d.kernel.areaNormal), 0.0f));
    }
};

} // namespace

// The points a stroke moves as it goes and the same points worked out from its dabs afterwards (what the next stroke does) are the same to the bit. A dab
// turns the normal of a point just beyond it, where its move begins beside the point.
TEST(screen_sculpt_a_stroke_on_the_picture_keeps_what_its_dabs_make_of_a_point_again) {
    Mesh m = makeQuadSphere(200, 2.0f);
    m.clearDirty();
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.62f, float(kWide) / float(kHigh), 0.1f, 10.0f), v.width = kWide, v.height = kHigh;
    std::vector<float> depth(size_t(kWide) * kHigh, 1.0f);
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const glm::vec4 b = back * glm::vec4((float(x) + 0.5f) / kWide * 2.0f - 1.0f, (float(y) + 0.5f) / kHigh * 2.0f - 1.0f, 1.0f, 1.0f);
            const glm::vec3 o(0.0f, 0.0f, 4.0f), d = glm::normalize(glm::vec3(b) / b.w - o);
            const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
            if (q < 0.0f) continue;
            const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
            depth[size_t(y) * kWide + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
        }
    const auto rule = std::make_shared<const Leaning>();
    for (const bool ruled : {false, true})
        for (const float radius : {40.0f, 130.0f}) { // (a point for every pixel, and points apart)
            std::vector<ScreenSculpt> pics(2);
            for (size_t k = 0; k < pics.size(); ++k) {
                if (k == 0) CHECK(pics[0].begin(v, depth));
                else pics[k].beginOn(pics[k - 1]);
                pics[k].roam();
                if (k == 0) pics[0].ground(m, 1);
                for (int i = 0; i < 40; ++i) {
                    ScreenSculpt::Dab d;
                    d.x = kWide * 0.42f + 3.0f * float(i % 20), d.y = kHigh * 0.5f + 5.0f * float(k) + float(i % 3), d.radius = radius, d.strength = 1.0f, d.share = 0.5f;
                    d.brush = ruled ? BrushType::Standard : BrushType::Clay;
                    if (ruled) d.rule = rule;
                    pics[k].dab(d);
                }
                const size_t off = pics[k].gridOff();
                std::printf("  %s, %.0f px, stroke %zu: %zu points not as the dabs make them\n", ruled ? "a rule" : "Clay", double(radius), k + 1, off);
                CHECK(off == 0);
            }
        }
}

namespace {

const SymCopy kAcross{glm::mat3(glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f))};

// Strokes on one picture of a ball, none laid before all are drawn.
struct Chain {
    Mesh m = makeQuadSphere(160, 2.0f);
    ScreenSculpt::View v;
    std::vector<float> depth = std::vector<float>(size_t(kWide) * kHigh, 1.0f);
    std::shared_ptr<const ScreenSculpt::Twins> twins;
    bool mirrored = false;
    std::vector<std::unique_ptr<ScreenSculpt>> pics;

    explicit Chain(bool mirror) : mirrored(mirror) {
        m.clearDirty();
        v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        v.proj = glm::perspective(0.62f, float(kWide) / float(kHigh), 0.1f, 10.0f), v.width = kWide, v.height = kHigh;
        const glm::mat4 back = glm::inverse(v.proj * v.view);
        for (int y = 0; y < kHigh; ++y)
            for (int x = 0; x < kWide; ++x) {
                const glm::vec4 b = back * glm::vec4((float(x) + 0.5f) / kWide * 2.0f - 1.0f, (float(y) + 0.5f) / kHigh * 2.0f - 1.0f, 1.0f, 1.0f);
                const glm::vec3 o(0.0f, 0.0f, 4.0f), d = glm::normalize(glm::vec3(b) / b.w - o);
                const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
                if (q < 0.0f) continue;
                const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
                depth[size_t(y) * kWide + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
        if (mirrored) twins = ScreenSculpt::twins(m, kAcross);
    }
    // A stroke on the picture as `before` left it (none: the first).
    ScreenSculpt& next(const ScreenSculpt* before, bool mirror) {
        pics.push_back(std::make_unique<ScreenSculpt>());
        ScreenSculpt& pic = *pics.back();
        if (before) pic.beginOn(*before);
        else CHECK(pic.begin(v, depth));
        if (mirror) CHECK(pic.mirror(kAcross));
        else pic.roam();
        if (!before) pic.ground(m, 1, nullptr, {}, false, {}, nullptr, twins.get());
        return pic;
    }
    // `swell`: the radius goes up and down by this much along the stroke, and differs from stroke to stroke at its start, as a pen's pressure has it.
    static void draw(ScreenSculpt& pic, size_t k, BrushType brush, float radius, const std::shared_ptr<const ScreenSculpt::Rule>& rule, float swell = 0.0f) {
        for (int i = 0; i < 30; ++i) {
            ScreenSculpt::Dab d;
            d.x = kWide * 0.4f + 4.0f * float(i % 15), d.y = kHigh * 0.45f + 14.0f * float(k) + float(i % 3), d.radius = radius + swell * std::sin(1.7f * float(k) + 0.4f * float(i)), d.strength = 1.0f, d.share = 0.5f;
            d.brush = brush, d.rule = rule;
            pic.dab(d);
        }
    }
    // What the picture shows, place by place.
    static std::vector<bool> shown(const ScreenSculpt& pic) {
        std::vector<bool> out;
        for (float y = 20.5f; y < float(kHigh); y += 13.0f)
            for (float x = 20.5f; x < float(kWide); x += 11.0f) out.push_back(pic.shows(x, y));
        return out;
    }
    std::vector<glm::vec3> lay(std::initializer_list<size_t> which) const {
        Mesh done = m;
        ScreenSculpt::Scratch scratch;
        scratch.twins = twins.get();
        for (const size_t k : which) {
            std::vector<uint32_t> points;
            std::vector<glm::vec3> moves;
            pics[k]->lay(done, scratch, points, moves);
            CHECK(!points.empty());
            for (size_t i = 0; i < points.size(); ++i) done.positions[points[i]] += moves[i];
            done.recomputeAllNormals();
        }
        return done.positions;
    }
};

bool sameBits(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) { return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof a[0]) == 0; }

struct HandOn {
    const bool was = ScreenSculpt::handOn;
    explicit HandOn(bool on) { ScreenSculpt::handOn = on; }
    ~HandOn() { ScreenSculpt::handOn = was; }
};

} // namespace

// A stroke takes the grid of the one before instead of replaying every earlier dab: the same points to the bit, on any number of threads, and the same mesh
// with all the strokes laid after they were drawn (the stroke that gave its grid away is still waiting to be laid).
// (A test per brush kind and mirror, so no one of them is long: kind 0 Clay, 1 Standard, 2 a rule that reads the normal.)
namespace {
void handedOnIsFresh(bool mirrored, int kind, std::initializer_list<float> radii = {40.0f, 130.0f}) {
    const auto rule = std::make_shared<const Leaning>();
    for (const float radius : radii) {
        const BrushType brush = kind == 0 ? BrushType::Clay : BrushType::Standard;
        std::vector<glm::vec3> fresh;
        std::vector<std::vector<bool>> freshShown;
        for (const int threads : {0, 1, 2, 8}) { // 0: none handed on
            const HandOn hand(threads != 0);
            ThreadPool pool(static_cast<unsigned>(std::max(threads, 1)));
            const PoolInstead instead(pool);
            Chain c(mirrored);
            std::vector<std::vector<bool>> shown;
            for (size_t k = 0; k < 4; ++k) {
                ScreenSculpt& pic = c.next(k ? c.pics[k - 1].get() : nullptr, mirrored);
                Chain::draw(pic, k, brush, radius, kind == 2 ? rule : nullptr);
                CHECK(pic.handedGrid() == (k > 0 && threads != 0));
                CHECK(pic.gridOff() == 0);
                shown.push_back(Chain::shown(pic));
            }
            for (size_t k = 0; k < 3; ++k) CHECK(Chain::shown(*c.pics[k]) == shown[k]); // (asked again, its grid gone: as before)
            const std::vector<glm::vec3> laid = c.lay({0, 1, 2, 3});
            if (threads == 0) fresh = laid, freshShown = shown;
            else CHECK(sameBits(laid, fresh) && shown == freshShown);
        }
    }
}
} // namespace

TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_clay) { handedOnIsFresh(false, 0); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_standard) { handedOnIsFresh(false, 1); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_rule) { handedOnIsFresh(false, 2); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_clay_mirrored) { handedOnIsFresh(true, 0); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_standard_mirrored) { handedOnIsFresh(true, 1); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_rule_mirrored_small) { handedOnIsFresh(true, 2, {40.0f}); }
TEST(screen_sculpt_a_grid_handed_on_is_a_fresh_one_to_the_bit_rule_mirrored_large) { handedOnIsFresh(true, 2, {130.0f}); }

// A stroke taken back after it took the grid: the one before is drawn on again, asked about first or not.
TEST(screen_sculpt_a_stroke_taken_back_leaves_the_one_before_as_it_was) {
    for (const bool mirrored : {false, true})
        for (const bool asked : {false, true}) {
            std::vector<glm::vec3> fresh;
            for (const bool on : {false, true}) {
                const HandOn hand(on);
                Chain c(mirrored);
                Chain::draw(c.next(nullptr, mirrored), 0, BrushType::Clay, 60.0f, nullptr);
                Chain::draw(c.next(c.pics[0].get(), mirrored), 1, BrushType::Clay, 60.0f, nullptr);
                const std::vector<bool> shown = Chain::shown(*c.pics[1]);
                Chain::draw(c.next(c.pics[1].get(), mirrored), 2, BrushType::Clay, 60.0f, nullptr);
                c.pics.pop_back(); // (taken back)
                if (asked) CHECK(Chain::shown(*c.pics[1]) == shown);
                ScreenSculpt& again = c.next(c.pics[1].get(), mirrored);
                Chain::draw(again, 3, BrushType::Clay, 60.0f, nullptr);
                CHECK(again.handedGrid() == (on && asked) && again.gridOff() == 0);
                const std::vector<glm::vec3> laid = c.lay({0, 1, 2});
                if (!on) fresh = laid;
                else CHECK(sameBits(laid, fresh));
            }
        }
}

TEST(screen_sculpt_a_grid_goes_on_through_radii_that_differ_at_one_spacing) {
    for (const bool mirrored : {false, true})
        for (const BrushType brush : {BrushType::Clay, BrushType::Standard})
            for (const float radius : {60.0f, 140.0f}) { // (every pixel a point, and 3 apart; the swell stays within)
                std::vector<glm::vec3> fresh;
                for (const bool on : {false, true}) {
                    const HandOn hand(on);
                    Chain c(mirrored);
                    for (size_t k = 0; k < 4; ++k) {
                        ScreenSculpt& pic = c.next(k ? c.pics[k - 1].get() : nullptr, mirrored);
                        Chain::draw(pic, k, brush, radius, nullptr, 15.0f);
                        CHECK(pic.handedGrid() == (on && k > 0));
                        CHECK(pic.gridOff() == 0);
                    }
                    const std::vector<glm::vec3> laid = c.lay({0, 1, 2, 3});
                    if (!on) fresh = laid;
                    else CHECK(sameBits(laid, fresh));
                }
            }
}

TEST(screen_sculpt_a_grid_is_not_handed_to_another_spacing_or_mirror) {
    const HandOn hand(true);
    for (const int other : {0, 1}) {
        Chain c(true);
        Chain::draw(c.next(nullptr, other == 1), 0, BrushType::Clay, 60.0f, nullptr); // (0: another mirror; 1: another spacing)
        ScreenSculpt& pic = c.next(c.pics[0].get(), true);
        Chain::draw(pic, 1, BrushType::Clay, other == 1 ? 90.0f : 60.0f, nullptr);
        CHECK(pic.handedGrid() == false && pic.gridOff() == 0);
    }
}
