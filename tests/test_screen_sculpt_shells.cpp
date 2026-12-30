// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Two shells close over each other in one Part: a stroke on the upper one leaves the lower one alone, as today's brush does (Sculpt.cpp
// dropCoveredFront). The picture way finds them once per stroke (ScreenSculptCover).
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Parts.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/Sculpt.h"
#include "core/Undo.h"

#include <atomic>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <memory>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;
constexpr float kGap = 0.3f * kRadius; // the lower shell, behind the upper one

// Every point's answer as a lay asks for them.
std::vector<uint8_t> asLaid(const CoveredShells& covered, size_t points) {
    std::vector<uint8_t> is(points);
    covered.layBegins();
    for (size_t i = 0; i < points; ++i) is[i] = covered.atLay(uint32_t(i));
    for (const uint32_t i : covered.rest()) is[i] = 1;
    return is;
}

std::vector<float> depthOf(const Mesh& m, const ScreenSculpt::View& v) { // every triangle, by hand
    std::vector<float> depth(size_t(kSize) * kSize, 1.0f);
    const glm::mat4 vp = v.proj * v.view;
    for (const glm::uvec3& t : m.triangles) {
        glm::vec3 q[3];
        for (int k = 0; k < 3; ++k) {
            const glm::vec4 c = vp * glm::vec4(m.positions[t[k]], 1.0f);
            q[k] = glm::vec3((c.x / c.w * 0.5f + 0.5f) * kSize, (c.y / c.w * 0.5f + 0.5f) * kSize, c.z / c.w * 0.5f + 0.5f);
        }
        const float area = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
        if (std::abs(area) < 1e-9f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({q[0].x, q[1].x, q[2].x})))), x1 = std::min(kSize - 1, int(std::max({q[0].x, q[1].x, q[2].x})));
        const int y0 = std::max(0, int(std::floor(std::min({q[0].y, q[1].y, q[2].y})))), y1 = std::min(kSize - 1, int(std::max({q[0].y, q[1].y, q[2].y})));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float u = ((q[1].x - px) * (q[2].y - py) - (q[1].y - py) * (q[2].x - px)) / area, w = ((q[2].x - px) * (q[0].y - py) - (q[2].y - py) * (q[0].x - px)) / area;
                if (u < 0.0f || w < 0.0f || u + w > 1.0f) continue;
                float& d = depth[size_t(y) * kSize + size_t(x)];
                d = std::min(d, u * q[0].z + w * q[1].z + (1.0f - u - w) * q[2].z);
            }
    }
    return depth;
}

// Both sheets face the view. -> the farthest a point of each moves: {upper, lower}.
glm::vec2 farthest(const Mesh& was, const Mesh& now, const glm::vec3& n) {
    glm::vec2 out(0.0f);
    for (size_t i = 0; i < was.positions.size(); ++i) {
        float& most = glm::dot(was.positions[i], n) < -0.5f * kGap ? out.y : out.x;
        most = std::max(most, glm::distance(was.positions[i], now.positions[i]));
    }
    return out;
}

void stroke(const char* name, int resolution, bool grounded) {
    const Mesh upper = makePlane(resolution, 0.6f);
    const glm::vec3 n = upper.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    Mesh lower = upper;
    for (glm::vec3& p : lower.positions) p -= n * kGap;
    lower.recomputeAllNormals();
    const Mesh start = mergeMeshes({&upper, &lower});

    ScreenSculpt::View v;
    const glm::vec3 eye = n * 3.0f;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), side);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    const auto dabAt = [&](float t) {
        DabParams p;
        p.center = side * t, p.viewDir = -n, p.eye = eye, p.radius = kRadius, p.strength = 0.5f;
        return p;
    };

    Mesh today = start;
    BVH tree;
    tree.build(today);
    Sculptor by;
    size_t region = 0;
    {
        std::vector<uint32_t> verts;
        ConnectedScratch scratch;
        const DabParams p = dabAt(0.0f);
        brushRegion(today, tree, p.center, p.viewDir, p.radius, false, false, verts, scratch);
        region = verts.size();
        // Without the mesh's shells known (dynamic topology, a draft) today's rule gives up past 60,000 points: written down here, not changed.
        std::vector<uint32_t> unknown = verts;
        const size_t dropped = dropCoveredFront(today, tree, p, p.radius, unknown);
        std::printf("  %-6s %zu points in a dab; shells unknown: %zu dropped\n", name, region, dropped);
        CHECK(region > 60000 ? dropped == 0 : dropped > 0); // (> 0: the lower sheet is within the brush's reach)
    }
    CHECK(by.beginStroke(today, "Sculpt"));
    for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) by.dab(today, tree, BrushType::Standard, dabAt(t), Symmetry{false, false, false});
    by.endStroke();

    Mesh ours = start;
    ScreenSculpt pic;
    ScreenSculpt::Scratch scratch;
    const auto depth = std::make_shared<const std::vector<float>>(depthOf(ours, v));
    CHECK(pic.begin(v, *depth));
    BVH ourTree;
    ourTree.build(ours);
    const std::shared_ptr<const Shells> shell = shellsIn(ours);
    CHECK(shell->count == 2);
    const CoveredShells hidden(ours, ourTree, v, depth, shell, brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, r));
    if (grounded) pic.ground(ours, 1, nullptr, [&](uint32_t i) { return hidden(i) ? PictureWeights::kCovered : 1.0f; });
    for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) { // (whole dabs at today's spacing)
        const glm::vec4 q = v.proj * v.view * glm::vec4(side * t, 1.0f);
        const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f;
        pic.dab(d);
    }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    PictureWeights weights;
    weights.begin(ours);
    const size_t covered = dropCoveredShells(ours, pic, hidden, weights);
    scratch.weights = weights.list();
    pic.lay(ours, scratch, points, moves);
    std::printf("  %-6s %zu covered points dropped\n", name, covered);
    CHECK(covered > 0);
    Sculptor our;
    CHECK(our.beginStroke(ours, "Sculpt"));
    our.moveVertices(ours, ourTree, points, moves);
    UndoStack history;
    history.push(our.endStroke());
    { // one Undo brings every point back to the bit, one Redo lays the same again
        const std::vector<glm::vec3> laid = ours.positions;
        CHECK(history.undo(ours, ourTree));
        CHECK(ours.positions == start.positions);
        CHECK(history.redo(ours, ourTree));
        CHECK(ours.positions == laid);
    }

    const glm::vec2 was = farthest(start, today, n), now = farthest(start, ours, n);
    std::printf("  %-6s upper / lower moved: today %.4f / %.4f, laid %.4f / %.4f\n", name, double(was.x), double(was.y), double(now.x), double(now.y));
    CHECK(was.x > 0.0f && was.y == 0.0f); // (today, shells known: nothing of the lower one, however many points)
    CHECK(std::abs(now.x - was.x) < 0.08f * was.x); // (the upper one as with the brush on the mesh)
    CHECK(now.y == 0.0f);
}

} // namespace

TEST(screen_sculpt_lower_shell_stays) { stroke("light", 200, false), stroke("light", 200, true); }

TEST(screen_sculpt_lower_shell_stays_past_60000_points) { stroke("dense", 600, false), stroke("dense", 600, true); }

namespace {

// A ball of radius 1 with a closed strap over its front, 0.02 above it and 0.02 thick, one Part.
Mesh strapOverBall(size_t& skin) {
    Mesh m;
    const auto at = [](float r, float lon, float lat) { return r * glm::vec3(std::cos(lat) * std::sin(lon), std::sin(lat), std::cos(lat) * std::cos(lon)); };
    constexpr float kPi = 3.14159265f;
    constexpr uint32_t nu = 900, rows = 449;
    for (uint32_t j = 0; j < rows; ++j)
        for (uint32_t i = 0; i < nu; ++i) m.positions.push_back(at(1.0f, float(i) * 2.0f * kPi / nu, -kPi / 2 + float(j + 1) * kPi / (rows + 1)));
    for (uint32_t j = 0; j + 1 < rows; ++j)
        for (uint32_t i = 0; i < nu; ++i) {
            const uint32_t a = j * nu + i, b = j * nu + (i + 1) % nu;
            m.triangles.push_back({a, b, b + nu}), m.triangles.push_back({a, b + nu, a + nu});
        }
    const uint32_t south = uint32_t(m.positions.size()), north = south + 1, top = (rows - 1) * nu;
    m.positions.push_back({0, -1, 0}), m.positions.push_back({0, 1, 0});
    for (uint32_t i = 0; i < nu; ++i) m.triangles.push_back({(i + 1) % nu, i, south}), m.triangles.push_back({top + i, top + (i + 1) % nu, north});
    skin = m.positions.size();

    constexpr uint32_t a = 361, b = 121, n = a * b;
    const uint32_t s = uint32_t(skin);
    for (const float r : {1.04f, 1.02f})
        for (uint32_t j = 0; j < b; ++j)
            for (uint32_t i = 0; i < a; ++i) m.positions.push_back(at(r, glm::radians(-60.0f + 120.0f * float(i) / (a - 1)), glm::radians(-20.0f + 40.0f * float(j) / (b - 1))));
    for (uint32_t j = 0; j + 1 < b; ++j)
        for (uint32_t i = 0; i + 1 < a; ++i) {
            const uint32_t q = s + j * a + i;
            m.triangles.push_back({q, q + 1, q + 1 + a}), m.triangles.push_back({q, q + 1 + a, q + a});
            m.triangles.push_back({q + n, q + n + 1 + a, q + n + 1}), m.triangles.push_back({q + n, q + n + a, q + n + 1 + a});
        }
    std::vector<uint32_t> ring; // the rim, once around
    for (uint32_t i = 0; i < a; ++i) ring.push_back(i);
    for (uint32_t j = 2; j <= b; ++j) ring.push_back(j * a - 1);
    for (uint32_t i = a - 1; i-- > 0;) ring.push_back((b - 1) * a + i);
    for (uint32_t j = b - 2; j > 0; --j) ring.push_back(j * a);
    for (size_t k = 0; k < ring.size(); ++k) {
        const uint32_t p = s + ring[k], q = s + ring[(k + 1) % ring.size()];
        m.triangles.push_back({p, p + n, q + n}), m.triangles.push_back({p, q + n, q});
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

} // namespace

// `near`: the points are asked as the dabs come to them (Press::atReach), not all at the press.
std::vector<glm::vec3> underStrap(bool grounded, bool near = false) {
    size_t skin = 0;
    const Mesh start = strapOverBall(skin);
    ScreenSculpt::View v;
    const glm::vec3 eye(0.0f, 0.0f, 4.2f);
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = 0.18f * (v.proj[1][1] * 0.5f * kSize) / 3.16f; // (about 60 px of the app's view of this ball)

    Mesh ours = start;
    BVH tree;
    tree.build(ours);
    const std::shared_ptr<const Shells> shell = shellsIn(ours);
    CHECK(shell->count == 2);
    Sculptor sc;
    UndoStack history;
    for (const float y : {0.0f, 0.06f, -0.06f, 0.0f}) {
        const auto depth = std::make_shared<const std::vector<float>>(depthOf(ours, v));
        ScreenSculpt pic;
        ScreenSculpt::Scratch scratch;
        CHECK(pic.begin(v, *depth));
        const CoveredShells hidden(ours, tree, v, depth, shell, brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, r));
        const ScreenSculpt::Weight gone = [&](uint32_t i) { return hidden(i) ? PictureWeights::kCovered : 1.0f; };
        if (near) pic.ground(ours, ScreenSculpt::Press{1, {}, {}, false, {}, {}, {}, gone});
        else if (grounded) pic.ground(ours, 1, nullptr, gone);
        for (float x = -0.3f; x <= 0.3f; x += 0.18f * 0.15f) { // (whole dabs)
            const glm::vec4 q = v.proj * v.view * glm::vec4(x, y, 1.04f, 1.0f);
            const glm::vec2 p = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = p.x, d.y = p.y, d.radius = r, d.strength = 0.5f;
            pic.dab(d);
        }
        PictureWeights weights;
        weights.begin(ours);
        CHECK(dropCoveredShells(ours, pic, hidden, weights) > 0);
        scratch.weights = weights.list();
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        {   // why a point of the skin moved, if one did
            size_t n = 0, listed = 0, told = 0;
            glm::vec3 lo(1e9f), hi(-1e9f);
            for (const uint32_t p : points) {
                if (p >= skin) continue;
                ++n, lo = glm::min(lo, ours.positions[p]), hi = glm::max(hi, ours.positions[p]);
                const bool h = hidden(p);
                listed += h;
                if (h || told++ >= 3) continue;
                const glm::vec3 x = ours.positions[p], toward = glm::normalize(eye - x);
                RayHit hit;
                const bool met = tree.raycast(ours, x + toward * 0.0054f, toward, hit);
                std::printf("    moved %u at (%.3f %.3f %.3f), not covered: facing %.2f, ray %s shell %d t %.4f\n", p, double(x.x), double(x.y), double(x.z),
                            double(glm::dot(ours.normals[p], toward)), met ? "met" : "met nothing", met ? int(shell->id[ours.triangles[hit.triangle].x]) : -1, met ? double(hit.t) : 0.0);
            }
            std::printf("  stroke y %.2f: skin moved %zu (%zu of them answer covered), x %.3f..%.3f y %.3f..%.3f | %s\n", double(y), n, listed, double(lo.x),
                        double(hi.x), double(lo.y), double(hi.y), hidden.counts().c_str());
        }
        CHECK(sc.beginStroke(ours, "Sculpt"));
        sc.moveVertices(ours, tree, points, moves);
        history.push(sc.endStroke());
    }
    size_t moved = 0;
    float strap = 0.0f, inward = 0.0f; // (the strap comes out of the ball, never into it: under the skin it would no longer cover it)
    for (size_t i = skin; i < start.positions.size(); ++i) inward = std::max(inward, glm::length(start.positions[i]) - glm::length(ours.positions[i]));
    std::printf("  strap went toward the ball's middle by at most %.4f\n", double(inward));
    CHECK(inward < 0.002f);
    for (size_t i = 0; i < start.positions.size(); ++i) {
        if (i < skin) moved += ours.positions[i] != start.positions[i];
        else strap = std::max(strap, glm::distance(ours.positions[i], start.positions[i]));
    }
    std::printf("  strap moved %.4f, skin points moved %zu\n", double(strap), moved);
    CHECK(strap > 0.02f);
    CHECK(moved == 0);
    const std::vector<glm::vec3> laid = ours.positions;
    for (int i = 0; i < 4; ++i) CHECK(history.undo(ours, tree));
    CHECK(ours.positions == start.positions);
    for (int i = 0; i < 4; ++i) CHECK(history.redo(ours, tree));
    CHECK(ours.positions == laid);
    return laid;
}

TEST(screen_sculpt_skin_under_a_strap_stays) {
    underStrap(false);
    CHECK(underStrap(true) == underStrap(true, true)); // (asked as the brush comes: the same stroke to the bit)
}

// The second stroke pressed before the first is laid (BRIEF point 13): done again on the mesh at its lay, it leaves the covered skin alone as well.
TEST(screen_sculpt_skin_under_a_strap_stays_when_done_again) {
    size_t skin = 0;
    const Mesh start = strapOverBall(skin);
    ScreenSculpt::View v;
    const glm::vec3 eye(0.0f, 0.0f, 4.2f);
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = 0.18f * (v.proj[1][1] * 0.5f * kSize) / 3.16f;
    Mesh ours = start;
    BVH tree;
    tree.build(ours);
    const std::shared_ptr<const Shells> shell = shellsIn(ours);
    CHECK(shell->count == 2);
    const auto depth = std::make_shared<const std::vector<float>>(depthOf(ours, v));
    const auto hidden = std::make_shared<const CoveredShells>(ours, tree, v, depth, shell, brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, r));
    const auto weightOf = [](std::shared_ptr<const CoveredShells> c) {
        return ScreenSculpt::Weight([c](uint32_t i) { return (*c)(i) ? PictureWeights::kCovered : 1.0f; });
    };
    ScreenSculpt::Dab press;
    const auto dabs = [&](ScreenSculpt& pic, float y) {
        for (float x = -0.3f; x <= 0.3f; x += 0.18f * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(x, y, 1.04f, 1.0f);
            const glm::vec2 p = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = p.x, d.y = p.y, d.radius = r, d.strength = 0.5f;
            if (x == -0.3f) press = d;
            pic.dab(d);
        }
    };
    Sculptor sc;
    const auto lay = [&](ScreenSculpt& pic, const CoveredShells& covered) {
        PictureWeights weights;
        weights.begin(ours);
        CHECK(dropCoveredShells(ours, pic, covered, weights) > 0);
        ScreenSculpt::Scratch scratch;
        scratch.weights = weights.list();
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        CHECK(sc.beginStroke(ours, "Sculpt"));
        sc.moveVertices(ours, tree, points, moves);
        sc.endStroke();
    };
    ScreenSculpt first;
    CHECK(first.begin(v, *depth));
    press.x = press.y = 0.5f * kSize, press.radius = r;
    first.ground(ours, 1, &press, weightOf(hidden));
    dabs(first, 0.0f);
    ScreenSculpt second; // pressed while the first still waits
    second.beginOn(first);
    dabs(second, 0.06f);
    lay(first, *hidden);
    const auto now = std::make_shared<const CoveredShells>(*hidden, nullptr);
    ScreenSculpt done;
    const ScreenSculpt::Cast cast = [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(ours, from, way, hit)) return false;
        at = hit.position;
        return true;
    };
    CHECK(second.again(done, ours, ScreenSculpt::Press{1, press, weightOf(now), false, {}}, cast) == ScreenSculpt::Again::Done);
    lay(done, *now);
    size_t moved = 0;
    for (size_t i = 0; i < skin; ++i) moved += ours.positions[i] != start.positions[i];
    std::printf("  done again: skin points moved %zu\n", moved);
    CHECK(moved == 0);
}

// A press while the mesh isn't quiet asks nothing about covered faces; the stroke is done again at the lay, asks then, and lands as the quiet one.
TEST(screen_sculpt_covered_press_on_a_busy_mesh_asks_nothing) {
    size_t skin = 0;
    const Mesh start = strapOverBall(skin);
    ScreenSculpt::View v;
    const glm::vec3 eye(0.0f, 0.0f, 4.2f);
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = 0.18f * (v.proj[1][1] * 0.5f * kSize) / 3.16f;
    const std::shared_ptr<const Shells> shell = shellsIn(start);
    std::vector<glm::vec3> ends[2];
    for (const bool busy : {false, true}) {
        Mesh ours = start;
        BVH tree;
        tree.build(ours);
        const auto depth = std::make_shared<const std::vector<float>>(depthOf(ours, v));
        const auto hidden = std::make_shared<const CoveredShells>(ours, tree, v, depth, shell, brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, r));
        std::atomic<size_t> asked{0};
        const auto weightOf = [&](std::shared_ptr<const CoveredShells> c) {
            return ScreenSculpt::Weight([c, &asked](uint32_t i) { return ++asked, (*c)(i) ? PictureWeights::kCovered : 1.0f; });
        };
        ScreenSculpt::Dab press;
        press.x = press.y = 0.5f * kSize, press.radius = r;
        ScreenSculpt pic;
        CHECK(pic.begin(v, *depth));
        if (busy) pic.doubt();
        pic.ground(ours, ScreenSculpt::Press{1, press, {}, false, {}, {}, {}, busy ? ScreenSculpt::Weight() : weightOf(hidden), {}});
        for (float x = -0.3f; x <= 0.3f; x += 0.18f * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(x, 0.0f, 1.04f, 1.0f);
            const glm::vec2 p = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = p.x, d.y = p.y, d.radius = r, d.strength = 0.5f;
            pic.dab(d);
        }
        CHECK((asked == 0) == busy);
        ScreenSculpt done;
        std::shared_ptr<const CoveredShells> covered = hidden;
        if (busy) {
            covered = std::make_shared<const CoveredShells>(*hidden, nullptr);
            const ScreenSculpt::Cast cast = [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
                RayHit hit;
                if (!tree.raycast(ours, from, way, hit)) return false;
                at = hit.position;
                return true;
            };
            CHECK(pic.again(done, ours, ScreenSculpt::Press{1, press, {}, false, {}, {}, {}, weightOf(covered), {}}, cast) == ScreenSculpt::Again::Done);
        }
        ScreenSculpt& laid = busy ? done : pic;
        PictureWeights weights;
        weights.begin(ours);
        CHECK(dropCoveredShells(ours, laid, *covered, weights) > 0);
        ScreenSculpt::Scratch scratch;
        scratch.weights = weights.list();
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        laid.lay(ours, scratch, points, moves);
        for (size_t i = 0; i < points.size(); ++i) ours.positions[points[i]] += moves[i];
        ends[busy] = ours.positions;
    }
    float most = 0.0f, apart = 0.0f;
    size_t moved = 0;
    for (size_t i = 0; i < start.positions.size(); ++i) {
        most = std::max(most, glm::distance(ends[0][i], start.positions[i])), apart = std::max(apart, glm::distance(ends[0][i], ends[1][i]));
        if (i < skin) moved += ends[1][i] != start.positions[i];
    }
    std::printf("  busy press: strap moved %.4f, busy and quiet %.4f apart, skin points moved %zu\n", double(most), double(apart), moved);
    CHECK(apart < 0.1f * most);
    CHECK(moved == 0);
}

namespace {

// By one thread and one plain loop: what any other way must find.
std::vector<uint32_t> piecesPlainly(const Mesh& m, uint32_t& count) {
    std::vector<uint32_t> up(m.positions.size()), id(m.positions.size(), ~0u);
    std::vector<bool> used(m.positions.size());
    for (uint32_t v = 0; v < uint32_t(up.size()); ++v) up[v] = v;
    const auto root = [&](uint32_t v) {
        while (up[v] != v) v = up[v] = up[up[v]];
        return v;
    };
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = root(t[k]), b = root(t[(k + 1) % 3]);
            up[std::max(a, b)] = std::min(a, b), used[t[k]] = true;
        }
    count = 0;
    for (uint32_t v = 0; v < uint32_t(up.size()); ++v)
        if (used[v]) id[v] = root(v) == v ? count++ : id[root(v)];
    return id;
}

Mesh piecesModel() { // three pieces, several blocks of points, and at the end two points of no triangle
    Mesh far = makeTorus(400, 1.0f), small = makeTorus(16, 0.2f);
    for (glm::vec3& p : far.positions) p.x += 5.0f;
    Mesh m = mergeMeshes({&far, &small, &far});
    const size_t n = m.positions.size();
    m.positions.resize(n + 2, glm::vec3(9.0f)), m.normals.resize(n + 2, glm::vec3(0.0f, 0.0f, 1.0f));
    return m;
}

} // namespace

TEST(screen_sculpt_the_pieces_found_a_part_at_a_time_are_those_found_at_once) {
    const Mesh m = piecesModel();
    uint32_t want = 0;
    const std::vector<uint32_t> plainly = piecesPlainly(m, want);
    CHECK(want == 3 && m.positions.size() > (size_t(2) << 16) && plainly.back() == ~0u);
    std::vector<uint32_t> once;
    CHECK(connectedShells(m, once) == want && once == plainly);
    size_t before = 0;
    for (const size_t items : {size_t(1), size_t(1) << 17, size_t(1) << 18, ~size_t(0)}) {
        ShellSearch s(m);
        size_t steps = 1;
        while (!s.step(m, items)) ++steps;
        std::printf("  %zu at a time: %zu steps\n", items, steps);
        CHECK(s.found.count == want && s.found.id == plainly);
        CHECK(before == 0 || steps < before); // (more at a time, fewer steps: it does stop in between)
        before = steps;
    }
    ShellSearch none{Mesh()};
    while (!none.step(Mesh(), 1)) {}
    CHECK(none.found.count == 0 && none.found.id.empty());
}

TEST(screen_sculpt_a_press_uses_the_pieces_found_ahead_and_none_of_other_triangles) {
    Mesh m = piecesModel();
    m.topologyDirty = true;
    m.clearDirty(); // (as the renderer leaves it)
    uint32_t want = 0;
    const std::vector<uint32_t> plainly = piecesPlainly(m, want);
    Sculptor s;
    CHECK(!s.shellsKnown(m));
    size_t steps = 1;
    while (!s.shellsAhead(m, 1)) ++steps;
    CHECK(steps > 10 && s.shellsKnown(m));
    const auto first = s.pressShells(m);
    CHECK(first && first->count == want && first->id == plainly);
    CHECK(s.pressShells(m) == first); // (the same list, not another)
    // A press when half of them are found: the rest is found then.
    Sculptor half;
    for (size_t i = 0; i < steps / 2; ++i) CHECK(!half.shellsAhead(m, 1));
    const auto rest = half.pressShells(m);
    CHECK(rest && rest->count == want && rest->id == plainly && half.shellsKnown(m));
    // Two pieces sewn together in between, by one triangle in the place of another, nowhere `sig` looks: the half is thrown away.
    for (const bool ahead : {false, true}) {
        Mesh sewn = m;
        sewn.clearDirty();
        Sculptor by;
        for (size_t i = 0; i < steps / 2; ++i) CHECK(!by.shellsAhead(sewn, 1));
        const size_t step = sewn.triangles.size() / 61;
        CHECK(step > 2);
        sewn.triangles[1] = {sewn.triangles[1].x, sewn.triangles[1].y, sewn.triangles[sewn.triangles.size() / 2].x};
        sewn.triangles[step + 1].z = sewn.triangles.back().x;
        sewn.topologyDirty = true;
        CHECK(by.shellsAhead(sewn, 1) && !by.shellsKnown(sewn)); // (not the time: not with the renderer yet)
        sewn.clearDirty();
        if (ahead)
            while (!by.shellsAhead(sewn, 1)) {}
        uint32_t now = 0;
        const std::vector<uint32_t> anew = piecesPlainly(sewn, now);
        CHECK(now < want);
        const auto got = by.pressShells(sewn);
        CHECK(now == 1 ? !got : got && got->count == now && got->id == anew);
    }
}

// One ray a pixel answers as a ray a point does, for every point, with a picture and without one; and most of the covered ones cast none.
TEST(screen_sculpt_covered_one_ray_a_pixel_answers_as_one_a_point) {
    size_t skin = 0;
    const Mesh mesh = strapOverBall(skin);
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.2f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    BVH tree;
    tree.build(mesh);
    const std::shared_ptr<const Shells> shell = shellsIn(mesh);
    const auto depth = std::make_shared<const std::vector<float>>(depthOf(mesh, v));
    const float brush = brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, 60.0f);
    for (const bool picture : {true, false}) {
        const std::shared_ptr<const std::vector<float>> d = picture ? depth : nullptr;
        const CoveredShells each(mesh, tree, v, d, shell, brush, false), pixel(mesh, tree, v, d, shell, brush);
        const std::vector<uint8_t> at = asLaid(pixel, mesh.positions.size());
        size_t differ = 0, covered = 0;
        for (uint32_t i = 0; i < mesh.positions.size(); ++i) {
            const bool is = each(i);
            covered += is;
            differ += is != (at[i] != 0);
        }
        std::printf("  %s: %zu covered, %zu answers differ\n    a ray a point:  %s\n    a ray a pixel:  %s\n", picture ? "picture" : "no picture", covered, differ, each.counts().c_str(),
                    pixel.counts().c_str());
        CHECK(covered > 1000);
        CHECK(differ == 0);
    }
}

// A second lay on the same object, the mesh moved between: nothing a pixel's ray met before may answer.
TEST(screen_sculpt_covered_one_ray_a_pixel_forgets_the_lay_before) {
    size_t skin = 0;
    Mesh mesh = strapOverBall(skin);
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.2f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    BVH tree;
    tree.build(mesh);
    const std::shared_ptr<const Shells> shell = shellsIn(mesh);
    const auto depth = std::make_shared<const std::vector<float>>(depthOf(mesh, v));
    const float brush = brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, 60.0f);
    const CoveredShells kept(mesh, tree, v, nullptr, shell, brush);
    asLaid(kept, mesh.positions.size());
    for (uint32_t i = 0; i < mesh.positions.size(); ++i)
        if (shell->id[i] != shell->id[0]) mesh.positions[i].x += 0.4f;
    tree.build(mesh);
    const CoveredShells each(mesh, tree, v, nullptr, shell, brush, false);
    const std::vector<uint8_t> at = asLaid(kept, mesh.positions.size());
    size_t differ = 0;
    for (uint32_t i = 0; i < mesh.positions.size(); ++i) differ += each(i) != (at[i] != 0);
    std::printf("  after the move: %zu answers differ\n", differ);
    CHECK(differ == 0);
}

// Only the points the dabs can reach are asked, and nothing comes of it: laid with every covered point of the model held back, asked or not, it is the same to the bit. With the
// dabs' places settled (points go along) no further than their own reach; found on the mesh by lay(), a quarter further.
TEST(screen_sculpt_covered_asks_only_where_the_dabs_reach) {
    size_t skin = 0;
    const Mesh start = strapOverBall(skin);
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 4.2f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = 0.18f * (v.proj[1][1] * 0.5f * kSize) / 3.16f;
    BVH tree;
    tree.build(start);
    const std::shared_ptr<const Shells> shell = shellsIn(start);
    const auto depth = std::make_shared<const std::vector<float>>(depthOf(start, v));
    const CoveredShells covered(start, tree, v, depth, shell, brushInMesh(v, *depth, 0.5f * kSize, 0.5f * kSize, r));
    PictureWeights all;
    all.begin(start);
    all.take(start, [&](uint32_t i) { return covered(i) ? PictureWeights::kCovered : 1.0f; }, true);
    for (const int many : {23, 600}) // (600: to and fro)
    for (const bool settled : {true, false}) {
        ScreenSculpt pic;
        CHECK(pic.begin(v, *depth));
        if (settled) pic.ground(start, 1, nullptr, [&](uint32_t i) { return covered(i) ? PictureWeights::kCovered : 1.0f; });
        for (int i = 0; i < many; ++i) {
            const int at = i % 44;
            const float x = -0.3f + 0.18f * 0.15f * float(at <= 22 ? at : 44 - at);
            const glm::vec4 q = v.proj * v.view * glm::vec4(x, 0.0f, 1.04f, 1.0f);
            const glm::vec2 p = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = p.x, d.y = p.y, d.radius = r, d.strength = 0.5f;
            pic.dab(d);
        }
        CHECK(pic.stand() == settled);
        // Covered points by how far they lie from the nearest dab, of its reach.
        size_t edge = 0, inside = 0, beside = 0;
        const std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
        std::vector<uint8_t> asks(start.positions.size(), 0); // each covered point against every dab
        for (uint32_t i = 0; i < start.positions.size(); ++i) {
            if (!(all.list()[i] < 0.0f)) continue;
            float far = 1e30f;
            for (const ScreenSculpt::OnMesh& d : dabs) {
                const glm::vec3 o = start.positions[i] - d.kernel.center;
                const float reach = settled ? d.reach() + 0.02f * d.kernel.r : d.reach() * 1.25f;
                asks[i] |= glm::dot(o, o) < reach * reach, far = std::min(far, glm::length(o) / d.reach());
            }
            edge += far > 0.95f && far < 0.999f, inside += far < 0.999f, beside += far < 1.249f;
        }
        CHECK(edge > 0); // (or a reach taken too short would not show)
        PictureWeights weights;
        weights.begin(start);
        const size_t found = dropCoveredShells(start, pic, covered, weights);
        std::printf("  %zu dabs, places %s: %zu covered points marked; %zu within the dabs' reach, %zu within a quarter more\n", dabs.size(), settled ? "settled" : "found by the lay", found, inside, beside);
        size_t unlike = 0;
        for (uint32_t i = 0; i < start.positions.size(); ++i) unlike += (weights.list()[i] < 0.0f) != (asks[i] != 0);
        CHECK(unlike == 0);
        CHECK(found >= inside);
        CHECK(settled ? found < beside : found >= beside);
        std::vector<uint32_t> points[2];
        std::vector<glm::vec3> moves[2];
        for (const int k : {0, 1}) {
            ScreenSculpt::Scratch scratch;
            scratch.weights = k ? all.list() : weights.list();
            pic.lay(start, scratch, points[k], moves[k]);
        }
        CHECK(!points[0].empty());
        CHECK(points[0] == points[1]);
        CHECK(moves[0] == moves[1]);
    }
}
