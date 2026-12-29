// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// An elastic drag as one list of steps (core/ElasticPath.h): its derivative turns the normals as the moved surface does, the list does not
// depend on the frame rate, and its shape is the brush's own: as near to it as two frame rates of the brush are to each other.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/ElasticPath.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace sf;

namespace {
constexpr float kRadius = 0.4f;
const glm::vec3 kPress(0.0f, 0.0f, 1.0f), kView(0.0f, 0.0f, -1.0f);

struct Drag {
    const char* name;
    BrushType type;
    KelvinletKind kind;
    float seconds;
    std::function<glm::vec3(float)> grab;  // where the pen is, t 0..1 (Grab)
    std::function<float(float)> amount;    // how far it has turned or swelled (the others)
};
std::vector<Drag> drags() {
    const auto none = [](float) { return 0.0f; };
    return {
        {"Grab, 1 radius straight", BrushType::KelvinGrab, KelvinletKind::Grab, 0.4f, [](float t) { return kPress + glm::vec3(0.0f, kRadius * t, 0.0f); }, none},
        {"Grab, 3 radii straight", BrushType::KelvinGrab, KelvinletKind::Grab, 0.6f, [](float t) { return kPress + glm::vec3(0.0f, 3.0f * kRadius * t, 0.0f); }, none},
        {"Grab, a hook of 2 radii", BrushType::KelvinGrab, KelvinletKind::Grab, 0.6f,
         [](float t) { return kPress + kRadius * glm::vec3(1.0f - std::cos(3.1416f * t), std::sin(3.1416f * t), 0.0f) * glm::vec3(0.65f, 1.2f, 0.0f); }, none},
        {"Grab, there and back", BrushType::KelvinGrab, KelvinletKind::Grab, 0.7f, [](float t) { return kPress + glm::vec3(1.2f * kRadius * std::sin(3.1416f * 0.95f * t), 0.0f, 0.0f); }, none},
    };
}
std::vector<float> frames(float seconds, int fps) {
    std::vector<float> t;
    const int n = std::max(1, int(std::lround(seconds * float(fps))));
    for (int i = 1; i <= n; ++i) t.push_back(float(i) / float(n));
    return t;
}
// The brush as the app drives it, a bounded move a frame (App::kelvinNextStep).
std::vector<glm::vec3> framed(const Drag& d, const Mesh& start, int fps, Symmetry sym = Symmetry{false, false, false}) {
    Document doc = makeDoc(start);
    doc.sculptor.beginStroke(doc.mesh, "Elastic");
    KelvinletStep step;
    step.radius = kRadius, step.viewDir = kView, step.axis = -kView;
    glm::vec3 last = kPress, target = kPress;
    float pending = 0.0f, had = 0.0f;
    const float most = d.kind == KelvinletKind::Twist ? 0.3f : 0.2f;
    const auto once = [&] {
        if (d.kind == KelvinletKind::Grab) {
            glm::vec3 delta = target - last;
            const float len = glm::length(delta);
            if (len < 1e-7f * kRadius) return false;
            if (len > kRadius) delta *= kRadius / len;
            step.center = last, step.delta = step.travel = delta;
            step.substeps = std::clamp(int(std::ceil(glm::length(delta) / (0.4f * kRadius))), 1, 3);
            last += delta;
        } else {
            if (std::abs(pending) < 1e-6f) return false;
            const float now = std::clamp(pending, -most, most);
            pending -= now;
            step.center = kPress;
            (d.kind == KelvinletKind::Twist ? step.angle : step.logScale) = now;
        }
        doc.sculptor.kelvinletStep(doc.mesh, doc.bvh, d.type, step, sym);
        return true;
    };
    for (float t : frames(d.seconds, fps)) {
        target = d.grab(t);
        pending += d.amount(t) - had, had = d.amount(t);
        once();
    }
    while (once()) {}
    doc.sculptor.flushKelvinletFar(doc.mesh, doc.bvh, true);
    doc.sculptor.endStroke();
    return doc.mesh.positions;
}
ElasticPath path(const Drag& d, int fps) {
    ElasticPath p;
    p.begin(kPress, kRadius, KelvinletSettings{});
    for (float t : frames(d.seconds, fps)) p.dragTo(d.grab(t), 1.0f);
    return p;
}
glm::vec3 along(const ElasticPath& p, glm::vec3 x, glm::mat3* way = nullptr) {
    static const std::vector<SymCopy> one(1);
    const CardRun r = p.run();
    CardPoint at;
    at.start = x;
    cardMove(r, cardNumbers(r, one, nullptr, 0), nullptr, 0, at, x, way);
    return x;
}
float farthest(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    float worst = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) worst = std::max(worst, glm::distance(a[i], b[i]));
    return worst;
}
} // namespace

TEST(elastic_path_pieces_follow_the_pens_way) {
    ElasticPath p;
    p.begin(kPress, kRadius, KelvinletSettings{});
    CHECK(!p.moves() && p.run().count() == 0);
    p.dragTo(kPress + glm::vec3(0.35f * kRadius, 0.0f, 0.0f), 0.5f);
    const auto sum = [&] {
        glm::vec3 all(0.0f);
        const CardRun r = p.run();
        for (size_t i = 0; i < r.count(); ++i) all += glm::vec3(r.step(i)[1]);
        return all;
    };
    CHECK(p.wholePieces() == 3 && p.run().count() == 4 && p.run().whole == 3);
    CHECK(glm::distance(sum(), glm::vec3(0.175f * kRadius, 0.0f, 0.0f)) < 1e-6f); // (half the way, at half the intensity)
    p.dragTo(kPress, 0.5f);
    CHECK(glm::length(sum()) < 1e-6f);
}

TEST(elastic_path_is_the_brush_at_any_frame_rate) {
    const Mesh start = makeIcosphere(6);
    std::printf("  %-28s | the brush, 30 / 60 / 144 frames apart | the list to the brush at 60 | the list, 30 to 144 | height, brush and list (radii)\n", "drag");
    for (const Drag& d : drags()) {
        const std::array<std::vector<glm::vec3>, 3> today = {framed(d, start, 30), framed(d, start, 60), framed(d, start, 144)};
        const float spread = std::max({farthest(today[0], today[1]), farthest(today[1], today[2]), farthest(today[0], today[2])});
        std::array<std::vector<glm::vec3>, 2> list;
        std::vector<glm::mat3> way(start.positions.size(), glm::mat3(1.0f));
        for (size_t i = 0; i < 2; ++i) {
            const ElasticPath p = path(d, i ? 144 : 30);
            list[i] = start.positions;
            for (size_t v = 0; v < list[i].size(); ++v) list[i][v] = along(p, start.positions[v], i ? &way[v] : nullptr);
        }
        const float off = farthest(list[1], today[1]), own = farthest(list[0], list[1]);
        std::printf("  %-28s | %10.4f %27s | %10.4f %16s | %10.4f %8s | %.3f %.3f\n", d.name, spread / kRadius, "", off / kRadius, "", own / kRadius, "",
                    farthest(today[1], start.positions) / kRadius, farthest(list[1], start.positions) / kRadius);
        // (a floor of 2 % of the radius, under a pixel or two: where frame rates agree by chance, as in a straight turn)
        CHECK(off <= std::max(1.25f * spread, 0.02f * kRadius));
        CHECK(own <= std::max(0.5f * spread, 0.01f * kRadius));
        // The shading the card gives it is the moved mesh's: up to its facets, whose part falls to a quarter with every finer ball (the hook's fold: p99 26
        // degrees, 6.7 here, 1.7 on the next). So most points, not the last hundredth, which stands on the fold.
        Mesh laid = start;
        laid.positions = list[1];
        laid.recomputeAllNormals();
        std::vector<float> degrees;
        for (size_t v = 0; v < way.size(); ++v)
            if (list[1][v] != start.positions[v])
                degrees.push_back(glm::degrees(std::acos(std::clamp(glm::dot(cardNormal(way[v], start.normals[v]), laid.normals[v]), -1.0f, 1.0f))));
        std::sort(degrees.begin(), degrees.end());
        const float p95 = degrees[(degrees.size() - 1) * 95 / 100], p99 = degrees[(degrees.size() - 1) * 99 / 100];
        std::printf("  %-28s   shading off the laid mesh by p95 %.2f, p99 %.2f degrees, worst %.2f\n", "", p95, p99, degrees.back());
        CHECK(p95 < 2.0f);
    }
}

TEST(elastic_path_laid_in_one_pass_is_the_path) {
    // Sculptor::layCard, what the mesh gets when the pen lifts: every point where the path takes it, to the bit; mirrored sides alike; one undo step brings
    // all of it back.
    const Mesh ball = makeIcosphere(6);
    const auto lay = [](Document& doc, const Drag& d, Symmetry sym) {
        doc.sculptor.beginStroke(doc.mesh, "Elastic");
        CHECK(doc.sculptor.layCard(doc.mesh, doc.bvh, path(d, 60).run(), doc.sculptor.cardCopies(doc.mesh, doc.bvh, sym, kPress, kRadius)));
        doc.undo.push(doc.sculptor.endStroke());
    };
    const Symmetry none{false, false, false};
    for (const Drag& d : drags()) {
        Document doc = makeDoc(ball);
        lay(doc, d, none);
        const ElasticPath p = path(d, 60);
        size_t off = 0, moved = 0;
        for (size_t v = 0; v < ball.positions.size(); ++v) off += doc.mesh.positions[v] != along(p, ball.positions[v]), moved += doc.mesh.positions[v] != ball.positions[v];
        Mesh anew = doc.mesh;
        anew.recomputeAllNormals();
        float turned = 0.0f;
        for (size_t v = 0; v < anew.normals.size(); ++v) turned = std::max(turned, glm::distance(anew.normals[v], doc.mesh.normals[v]));
        BVH fresh;
        fresh.build(doc.mesh);
        size_t rays = 0;
        for (int i = 0; i < 400; ++i) { // (the search tree follows)
            RayHit a, b;
            const glm::vec3 from(-1.4f + 0.14f * float(i % 20), -1.4f + 0.14f * float(i / 20), 4.0f);
            const bool x = doc.bvh.raycast(doc.mesh, from, kView, a), y = fresh.raycast(doc.mesh, from, kView, b);
            rays += x != y || (x && a.t != b.t);
        }
        std::printf("  %-28s %6zu points moved, %zu not where the path takes them, normals off by %.1e, %zu rays of 400 differ\n", d.name, moved, off, turned, rays);
        CHECK(off == 0 && moved > 500 && rays == 0);
        CHECK(turned < 1e-4f);
        doc.undo.undo(doc.mesh, doc.bvh);
        CHECK(doc.mesh.positions == ball.positions);

        // Mirrored in X, the press on the plane and the drag across it: both sides as alike as the brush in steps leaves them (one side goes first there too).
        Document two = makeDoc(ball);
        lay(two, d, Symmetry{true, false, false});
        BVH start;
        start.build(ball);
        const std::vector<glm::vec3> steps = framed(d, ball, 60, Symmetry{true, false, false});
        float apart = 0.0f, today = 0.0f;
        std::vector<uint32_t> near;
        for (size_t v = 0; v < ball.positions.size(); ++v) {
            const glm::vec3 q = ball.positions[v] * glm::vec3(-1.0f, 1.0f, 1.0f);
            start.queryVertices(ball, q, 1e-4f, near);
            for (uint32_t w : near) {
                apart = std::max(apart, glm::distance(two.mesh.positions[w], two.mesh.positions[v] * glm::vec3(-1.0f, 1.0f, 1.0f)));
                today = std::max(today, glm::distance(steps[w], steps[v] * glm::vec3(-1.0f, 1.0f, 1.0f)));
            }
        }
        std::printf("  %-28s mirrored sides %.4f radii apart, the brush in steps %.4f\n", d.name, apart / kRadius, today / kRadius);
        CHECK(apart <= std::max(1.25f * today, 0.02f * kRadius));
    }
}
