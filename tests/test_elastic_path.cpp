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
    const auto still = [](float) { return kPress; };
    return {
        {"Grab, 1 radius straight", BrushType::KelvinGrab, KelvinletKind::Grab, 0.4f, [](float t) { return kPress + glm::vec3(0.0f, kRadius * t, 0.0f); }, none},
        {"Grab, 3 radii straight", BrushType::KelvinGrab, KelvinletKind::Grab, 0.6f, [](float t) { return kPress + glm::vec3(0.0f, 3.0f * kRadius * t, 0.0f); }, none},
        {"Grab, a hook of 2 radii", BrushType::KelvinGrab, KelvinletKind::Grab, 0.6f,
         [](float t) { return kPress + kRadius * glm::vec3(1.0f - std::cos(3.1416f * t), std::sin(3.1416f * t), 0.0f) * glm::vec3(0.65f, 1.2f, 0.0f); }, none},
        {"Grab, there and back", BrushType::KelvinGrab, KelvinletKind::Grab, 0.7f, [](float t) { return kPress + glm::vec3(1.2f * kRadius * std::sin(3.1416f * 0.95f * t), 0.0f, 0.0f); }, none},
        {"Twist, 100 degrees", BrushType::KelvinTwist, KelvinletKind::Twist, 0.6f, still, [](float t) { return 1.75f * t; }},
        {"Twist, there and half back", BrushType::KelvinTwist, KelvinletKind::Twist, 0.7f, still, [](float t) { return 1.5f * std::sin(2.6f * t); }},
        {"Scale, swell", BrushType::KelvinScale, KelvinletKind::Scale, 0.6f, still, [](float t) { return 0.6f * t; }},
        {"Scale, pinch", BrushType::KelvinScale, KelvinletKind::Scale, 0.6f, still, [](float t) { return -0.9f * t; }},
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
    p.begin(d.kind, kPress, kRadius, -kView, KelvinletSettings{});
    float had = 0.0f;
    for (float t : frames(d.seconds, fps)) {
        if (d.kind == KelvinletKind::Grab) p.dragTo(d.grab(t), 1.0f);
        else p.turnBy(d.amount(t) - had), had = d.amount(t);
    }
    return p;
}
glm::vec3 along(const ElasticPath& p, glm::vec3 x, glm::mat3* way = nullptr) {
    for (const ElasticPiece& piece : p.pieces()) elasticStep(p.kernel(), p.cut(), p.axis(), piece, 1.0f, glm::vec3(0.0f), x, way);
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
    p.begin(KelvinletKind::Grab, kPress, kRadius, -kView, KelvinletSettings{});
    p.dragTo(kPress + glm::vec3(0.35f * kRadius, 0.0f, 0.0f), 0.5f);
    std::vector<ElasticPiece> s = p.pieces();
    CHECK(p.wholePieces() == 3 && s.size() == 4);
    glm::vec3 sum(0.0f);
    for (const ElasticPiece& e : s) sum += e.delta;
    CHECK(glm::distance(sum, glm::vec3(0.175f * kRadius, 0.0f, 0.0f)) < 1e-6f); // (half the way, at half the intensity)
    p.dragTo(kPress, 0.5f);
    sum = glm::vec3(0.0f);
    for (const ElasticPiece& e : p.pieces()) sum += e.delta;
    CHECK(glm::length(sum) < 1e-6f);
    p.begin(KelvinletKind::Twist, kPress, kRadius, -kView, KelvinletSettings{});
    p.turnBy(0.25f), p.turnBy(-0.3f);
    float turn = 0.0f;
    for (const ElasticPiece& e : p.pieces()) turn += e.amount;
    CHECK(std::abs(turn + 0.05f) < 1e-6f);
}

TEST(elastic_path_derivative_is_the_moves) {
    // The derivative a point carries against the same way run from points a hair beside it, with a weight that has a slope.
    const glm::vec3 slope(0.9f, -0.4f, 0.3f);
    for (const Drag& d : drags()) {
        const ElasticPath p = path(d, 60);
        float worst = 0.0f;
        for (int i = 0; i < 200; ++i) {
            const float a = 0.7f * float(i), r = kRadius * (0.02f + 0.0048f * float(i));
            const glm::vec3 start = kPress + r * glm::vec3(std::cos(a), std::sin(a), -0.3f * std::sin(0.31f * float(i)));
            const auto run = [&](const glm::vec3& at, glm::mat3* way) {
                glm::vec3 x = at;
                const float w = 0.6f + glm::dot(slope, at - start);
                for (const ElasticPiece& piece : p.pieces()) elasticStep(p.kernel(), p.cut(), p.axis(), piece, w, slope, x, way);
                return x;
            };
            glm::mat3 way(1.0f);
            run(start, &way);
            const float h = 2e-3f * kRadius;
            for (int c = 0; c < 3; ++c) {
                glm::vec3 e(0.0f);
                e[c] = h;
                const glm::vec3 fd = (run(start + e, nullptr) - run(start - e, nullptr)) / (2.0f * h);
                worst = std::max(worst, glm::distance(fd, way[c]) / std::max(1.0f, glm::length(way[c])));
            }
        }
        std::printf("  %-28s %3zu pieces, derivative off by at most %.1e\n", d.name, p.pieces().size(), worst);
        CHECK(worst < 2e-2f);
    }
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
    }
}

TEST(elastic_path_shading_is_the_laid_meshs) {
    // The normal a point carries is the moved surface's own; the laid mesh's is worked out from its faces. Where a drag bends the surface within a
    // face or two they part by what the faces can't show, so the gap must close as the mesh gets denser: held on 655,000 points, printed on fewer.
    for (const Drag& d : drags()) {
        const ElasticPath p = path(d, 144);
        for (int level = 6; level <= 8; ++level) {
            const Mesh start = makeIcosphere(level);
            Mesh laid = start;
            std::vector<glm::mat3> way(start.positions.size(), glm::mat3(1.0f));
            for (size_t v = 0; v < way.size(); ++v) laid.positions[v] = along(p, start.positions[v], &way[v]);
            laid.recomputeAllNormals();
            std::vector<float> degrees;
            size_t at = 0;
            float worst = -1.0f;
            for (size_t v = 0; v < way.size(); ++v) {
                if (laid.positions[v] == start.positions[v]) continue;
                degrees.push_back(glm::degrees(std::acos(std::clamp(glm::dot(elasticNormal(way[v], start.normals[v]), laid.normals[v]), -1.0f, 1.0f))));
                if (degrees.back() > worst) worst = degrees.back(), at = v;
            }
            std::sort(degrees.begin(), degrees.end());
            const float p99 = degrees[(degrees.size() - 1) * 99 / 100];
            std::printf("  %-28s %7zu points: shading off the laid mesh by p99 %.2f degrees, worst %.2f (%.2f radii from the press, there stretched %.1f times)\n", d.name,
                        way.size(), p99, worst, glm::distance(start.positions[at], kPress) / kRadius, std::max({glm::length(way[at][0]), glm::length(way[at][1]), glm::length(way[at][2])}));
            if (level == 8) CHECK(p99 < 3.0f);
        }
    }
}

TEST(elastic_path_laid_in_one_pass_is_the_path_with_the_brushs_options) {
    // Sculptor::layElastic, what the mesh gets when the pen lifts: every point where the path takes it, to the bit; mirrored sides alike; what a mask,
    // Front faces only, Connected only and Surface distance hold back stays; one undo step brings all of it back.
    const Mesh ball = makeIcosphere(6);
    const auto lay = [](Document& doc, const Drag& d, KelvinletStep how, Symmetry sym) {
        how.center = kPress, how.radius = kRadius, how.viewDir = kView, how.axis = -kView;
        doc.sculptor.beginStroke(doc.mesh, "Elastic");
        CHECK(doc.sculptor.layElastic(doc.mesh, doc.bvh, path(d, 60), how, sym));
        doc.undo.push(doc.sculptor.endStroke());
    };
    const Symmetry none{false, false, false};
    for (const Drag& d : drags()) {
        Document doc = makeDoc(ball);
        lay(doc, d, {}, none);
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
        lay(two, d, {}, Symmetry{true, false, false});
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

        // A mask over the upper half, and Front faces only.
        Document held = makeDoc(ball);
        held.mesh.mask.assign(ball.positions.size(), 0.0f);
        for (size_t v = 0; v < ball.positions.size(); ++v) held.mesh.mask[v] = ball.positions[v].y > 0.0f ? 1.0f : 0.0f;
        lay(held, d, {}, none);
        size_t leaked = 0, wrong = 0;
        for (size_t v = 0; v < ball.positions.size(); ++v)
            if (ball.positions[v].y > 0.0f) leaked += held.mesh.positions[v] != ball.positions[v];
            else wrong += held.mesh.positions[v] != along(p, ball.positions[v]);
        CHECK(leaked == 0 && wrong == 0);
        Document front = makeDoc(ball);
        KelvinletStep how;
        how.frontFacesOnly = true;
        lay(front, d, how, none);
        leaked = wrong = 0;
        for (size_t v = 0; v < ball.positions.size(); ++v)
            if (glm::dot(ball.normals[v], kView) > 0.0f) leaked += front.mesh.positions[v] != ball.positions[v];
            else wrong += front.mesh.positions[v] != along(p, ball.positions[v]);
        CHECK(leaked == 0 && wrong == 0);
    }
    // Two shells, the second a little behind the first: with either option it stays.
    Mesh pair = ball;
    const uint32_t shell = uint32_t(ball.positions.size());
    for (const glm::vec3& q : ball.positions) pair.positions.push_back(0.93f * q);
    for (const glm::uvec3& t : ball.triangles) pair.triangles.push_back(t + shell);
    pair.rebuildTopology();
    pair.recomputeAllNormals();
    for (const Drag& d : drags())
        for (int option = 0; option < 3; ++option) {
            Document doc = makeDoc(pair);
            KelvinletStep how;
            how.connectedOnly = option == 1, how.surfaceDistance = option == 2;
            lay(doc, d, how, none);
            size_t outer = 0, inner = 0;
            for (uint32_t v = 0; v < 2 * shell; ++v) (v < shell ? outer : inner) += doc.mesh.positions[v] != pair.positions[v];
            std::printf("  %-28s %-16s %6zu points of the shell pressed, %6zu of the one behind\n", d.name, option == 0 ? "no option" : option == 1 ? "Connected only" : "Surface distance", outer, inner);
            CHECK(outer > 500 && (option == 0 ? inner > 500 : inner == 0));
        }
}

TEST(elastic_path_shares_at_the_press_are_what_the_lay_holds_back) {
    // Sculptor::elasticField, what the graphics card draws a drag with when a mask, hidden faces or an option holds part of the surface: every point
    // walked with its entries ends where layElastic puts it (cto's bar: 1e-5 of the radius), and the normal it carries is the laid mesh's.
    Mesh ball = makeIcosphere(7);
    const Symmetry none{false, false, false}, x{true, false, false};
    struct Case {
        const char* name;
        bool mask, hidden, front, surface;
        Symmetry sym;
    };
    const Case cases[] = {{"soft mask", true, false, false, false, none},      {"soft mask, X", true, false, false, false, x},     {"hidden faces", false, true, false, false, none},
                          {"front faces only", false, false, true, false, none}, {"front faces only, X", false, false, true, false, x}, {"surface distance, X", false, false, false, true, x},
                          {"all of them, X", true, true, true, true, x}};
    for (const Drag& d : drags())
        for (const Case& c : cases) {
            Document doc = makeDoc(ball);
            Mesh& m = doc.mesh;
            if (c.mask) {
                m.mask.resize(m.vertexCount());
                for (size_t v = 0; v < m.mask.size(); ++v) m.mask[v] = std::clamp(0.5f + 3.0f * m.positions[v].y, 0.0f, 1.0f);
            }
            if (c.hidden) {
                m.hidden.assign(m.triangleCount(), 0);
                for (size_t t = 0; t < m.triangleCount(); ++t) m.hidden[t] = m.positions[m.triangles[t].x].y < -0.2f;
            }
            KelvinletStep how;
            how.center = kPress + glm::vec3(0.25f, 0.0f, -0.0318f), how.radius = kRadius, how.viewDir = kView, how.axis = -kView;
            how.frontFacesOnly = c.front, how.surfaceDistance = c.surface;
            ElasticPath p;
            p.begin(d.kind, how.center, kRadius, -kView, KelvinletSettings{});
            if (d.kind == KelvinletKind::Grab) p.dragTo(how.center + (d.grab(0.5f) - kPress), 1.0f);
            else p.turnBy(d.amount(0.5f));
            doc.sculptor.beginStroke(m, "Elastic");
            GrabField f;
            CHECK(doc.sculptor.elasticField(m, doc.bvh, how, p.cut(), c.sym, f));
            const std::vector<SymCopy> mirrors = doc.sculptor.elasticCopies(m, doc.bvh, c.sym, how.center, how.radius);
            const std::vector<glm::vec3> start = m.positions, normals = m.normals;
            std::vector<glm::vec3> drawn = start, turned = normals;
            for (uint32_t v = 0; v < start.size(); ++v) {
                glm::mat3 way(1.0f);
                for (ElasticPiece piece : p.pieces())
                    for (uint32_t k = 0; k < mirrors.size(); ++k) {
                        ElasticPiece q = piece;
                        q.center = mirrors[k].point(piece.center), q.delta = mirrors[k].dir(piece.delta);
                        glm::vec3 slope;
                        const float w = elasticFieldWeight(f, v, k, slope);
                        elasticStep(p.kernel(), p.cut(), mirrors[k].dir(p.axis()) * mirrors[k].handedness(), q, w, slope, drawn[v], &way);
                    }
                turned[v] = elasticNormal(way, normals[v]);
            }
            CHECK(doc.sculptor.layElastic(m, doc.bvh, p, how, c.sym));
            doc.undo.push(doc.sculptor.endStroke());
            const float off = farthest(drawn, m.positions) / kRadius;
            std::vector<float> degrees;
            for (size_t v = 0; v < start.size(); ++v)
                if (m.positions[v] != start[v] && !(m.hasHidden() && m.vertexHidden(uint32_t(v))))
                    degrees.push_back(glm::degrees(std::acos(std::clamp(glm::dot(turned[v], m.normals[v]), -1.0f, 1.0f))));
            std::sort(degrees.begin(), degrees.end());
            const float p99 = degrees.empty() ? 180.0f : degrees[(degrees.size() - 1) * 99 / 100];
            std::printf("  %-28s %-20s %7zu entries, %7zu points moved, off the lay by %.1e radii, shading p99 %.2f degrees\n", d.name, c.name, f.words.size() / 2, degrees.size(), off, p99);
            CHECK(off < 1e-5f && degrees.size() > 200);
            if (!c.front && !c.hidden) CHECK(p99 < 6.0f); // (a step from all to nothing within one face has no slope a point could carry: printed)
        }
    // What can't be told at the press says so.
    Document doc = makeDoc(ball);
    doc.sculptor.beginStroke(doc.mesh, "Elastic");
    KelvinletStep how;
    how.center = kPress, how.radius = kRadius, how.viewDir = kView, how.connectedOnly = true;
    GrabField f;
    CHECK(!doc.sculptor.elasticField(doc.mesh, doc.bvh, how, 1.0f, none, f));
    doc.sculptor.endStroke();
}

namespace {

// Elastic Tendril as the app drives it (App::tendrilTo): dabs a 0.15 radius apart, the tip under the pen.
std::vector<glm::vec3> pulled(const Drag& d, const Mesh& start, int fps, Symmetry sym) {
    Document doc = makeDoc(start);
    doc.sculptor.beginStroke(doc.mesh, "Elastic Tendril");
    glm::vec3 last = kPress;
    for (float t : frames(d.seconds, fps)) {
        DabParams p;
        p.viewDir = kView, p.radius = kRadius, p.strength = 0.5f;
        const glm::vec3 delta = d.grab(t) - last;
        const int steps = std::clamp(int(std::ceil(glm::length(delta) / (kRadius * 0.15f))), 1, 64);
        p.strokeDelta = delta / float(steps);
        for (int i = 0; i < steps; ++i) {
            p.center = last;
            doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::KelvinSnake, p, sym);
            last += p.strokeDelta;
        }
    }
    doc.sculptor.flushKelvinletFar(doc.mesh, doc.bvh, true);
    doc.sculptor.endStroke();
    return doc.mesh.positions;
}

// The same drag as the card's list, laid on the mesh at the lift.
std::vector<glm::vec3> listed(const Drag& d, const Mesh& start, int fps, Symmetry sym) {
    Document doc = makeDoc(start);
    ElasticPath p;
    p.begin(KelvinletKind::Grab, kPress, kRadius, -kView, doc.sculptor.kelvinlet, true);
    for (float t : frames(d.seconds, fps)) p.dragTo(d.grab(t), 1.0f);
    KelvinletStep how;
    how.center = kPress, how.radius = kRadius, how.viewDir = kView, how.axis = -kView;
    CHECK(doc.sculptor.beginStroke(doc.mesh, "Elastic Tendril"));
    CHECK(doc.sculptor.layElastic(doc.mesh, doc.bvh, p, how, sym));
    doc.sculptor.endStroke();
    return doc.mesh.positions;
}

} // namespace

TEST(elastic_path_tendril_is_the_brush_at_any_frame_rate) {
    const Mesh start = makeIcosphere(6);
    const Symmetry none{false, false, false}, mirrored{true, false, false};
    std::printf("  %-34s | the brush, 30 / 60 / 144 apart | the list to the brush | the list, 30 to 144 | height, brush and list (radii)\n", "tendril");
    std::vector<Drag> all;
    for (const Drag& d : drags())
        if (d.kind == KelvinletKind::Grab) all.push_back(d);
    for (const Drag& d : all)
        for (const Symmetry& sym : {none, mirrored}) {
            const std::array<std::vector<glm::vec3>, 3> today = {pulled(d, start, 30, sym), pulled(d, start, 60, sym), pulled(d, start, 144, sym)};
            const float spread = std::max({farthest(today[0], today[1]), farthest(today[1], today[2]), farthest(today[0], today[2])});
            const std::vector<glm::vec3> few = listed(d, start, 30, sym), many = listed(d, start, 144, sym);
            const float off = farthest(many, today[1]), own = farthest(few, many);
            std::printf("  %-26s %-7s | %10.4f | %10.4f | %10.4f | %.3f %.3f\n", d.name, sym.x ? "X" : "", spread / kRadius, off / kRadius, own / kRadius,
                        farthest(today[1], start.positions) / kRadius, farthest(many, start.positions) / kRadius);
            CHECK(off <= std::max(1.25f * spread, 0.02f * kRadius));
            CHECK(own <= std::max(0.5f * spread, 0.01f * kRadius));
        }
}
