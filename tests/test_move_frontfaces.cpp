// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Move with Front faces only (a member's slit sphere, 0.15.5: "Move flattens the surface as it pulls"): on a sphere split in
// two, the grab at the lip of the slit moves the point under the cursor by the whole drag and the surface round it follows the
// brush curve, as without Front faces only; what faces away from the camera (the far side, the inside of the slit) stays.
#include "GeomInvariants.h"

#include "core/Micro.h"

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNoSymmetry{false, false, false};

// A unit icosphere cut through the middle by a slit `gap` wide: two separate caps.
Document slitSphere(int level, float gap, float rough = 0.0f) {
    Mesh m = makeIcosphere(level);
    std::vector<glm::uvec3> keep;
    for (const glm::uvec3& t : m.triangles) {
        const float y = (m.positions[t.x].y + m.positions[t.y].y + m.positions[t.z].y) / 3.0f;
        if (std::abs(y) >= gap * 0.5f) keep.push_back(t);
    }
    m.triangles = std::move(keep);
    m.rebuildTopology();
    if (rough > 0.0f) { // (a ragged cut: the lip's points off the sphere by hashed noise of `rough` edges, as a sculpted or boolean-cut rim)
        const float edge = meanEdge(m);
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            glm::vec3& q = m.positions[v];
            if (m.neighbors(v).empty() || std::abs(q.y) > gap * 0.5f + 0.05f) continue;
            const uint32_t h = ::sf::test::shardHash((std::to_string(std::lround(q.x * 1e5)) + ":" + std::to_string(std::lround(q.y * 1e5)) + ":" +
                                                       std::to_string(std::lround(q.z * 1e5))).c_str());
            const auto n = [&](uint32_t k) { return float((h >> k) % 2001) / 1000.0f - 1.0f; };
            q += glm::vec3(n(0), n(8), n(16)) * (rough * edge);
        }
    }
    m.recomputeAllNormals();
    BVH b;
    b.build(m);
    Document d;
    d.setMesh(std::move(m), "Sculpt", &b);
    return d;
}

struct Result {
    float centre = 0.0f;       // the move of the point under the cursor, as a share of the drag
    float curveError = 0.0f;   // largest |move - drag * brush curve| / |drag| over the front surface in the brush
    float behind = 0.0f;       // largest move of anything facing away, / |drag|
    float share = 0.0f;        // the share of the front surface in the brush that is off the curve by more than 0.1
};

// A drag up of 0.3 radii at the lip of the upper cap, seen from the front, with Front faces only `front`.
Result lipGrab(bool front, float radius, float gap, glm::vec3 at, float rough) {
    Document d = slitSphere(7, gap, rough);
    Mesh& m = d.mesh;
    const std::vector<glm::vec3> before = m.positions;
    uint32_t grabbed = 0;
    float best = 1e9f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const bool used = !m.neighbors(v).empty();
        const float dist = glm::distance(before[v], at);
        if (used && dist < best) best = dist, grabbed = v;
    }
    const glm::vec3 c = before[grabbed], drag(0.0f, 0.3f * radius, 0.0f);
    DabParams p;
    p.center = c;
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = radius;
    p.strength = 0.5f;
    p.frontFacesOnly = front;
    d.sculptor.beginStroke(m, "move");
    d.sculptor.beginGrab(m, d.bvh, p, kNoSymmetry);
    for (int i = 0; i < 10; ++i) d.sculptor.grab(m, d.bvh, drag / 10.0f);
    d.undo.push(d.sculptor.endStroke());
    Result r;
    size_t inBrush = 0, off = 0;
    r.centre = glm::dot(m.positions[grabbed] - before[grabbed], drag) / glm::dot(drag, drag);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.neighbors(v).empty()) continue;
        const glm::vec3 moved = m.positions[v] - before[v];
        if (before[v].z < 0.0f) { // (the far side of the cap)
            r.behind = std::max(r.behind, glm::length(moved) / glm::length(drag));
            continue;
        }
        const float dist = glm::distance(before[v], c);
        if (dist >= radius) continue;
        const float err = glm::length(moved - drag * brushFalloff(dist, radius)) / glm::length(drag);
        r.curveError = std::max(r.curveError, err);
        ++inBrush, off += err > 0.1f;
    }
    r.share = inBrush ? float(off) / float(inBrush) : 0.0f;
    return r;
}

} // namespace

TEST(move_front_faces_lip_invariant) {
    struct Case { const char* name; glm::vec3 at; float radius, gap, rough; };
    const Case cases[] = {
        {"lip, mid front", {0.4f, 0.04f, 0.9f}, 0.5f, 0.06f, 0.0f},
        {"lip, towards the silhouette", {0.8f, 0.04f, 0.55f}, 0.4f, 0.06f, 0.0f},
        {"ragged lip, mid front", {0.4f, 0.04f, 0.9f}, 0.5f, 0.06f, 1.0f},
        {"ragged lip, towards the silhouette", {0.73f, 0.16f, 0.58f}, 0.4f, 0.06f, 1.0f},
        {"ragged lip, small brush", {0.4f, 0.04f, 0.9f}, 0.25f, 0.06f, 1.0f},
    };
    for (const Case& c : cases) {
        const Result plain = lipGrab(false, c.radius, c.gap, c.at, c.rough), front = lipGrab(true, c.radius, c.gap, c.at, c.rough);
        std::printf("  %s: point under the cursor moves %.2f of the drag (plain %.2f), off the brush curve by %.2f (plain %.2f; %.1f%% of the surface by more than 0.1), far side moves %.2f\n",
                    c.name, front.centre, plain.centre, front.curveError, plain.curveError, 100.0f * front.share, front.behind);
        CHECK(front.centre > 0.9f);
        CHECK(front.share < 0.2f); // (the surface turning away near the silhouette fades by design: 7% on a plain lip there)
        CHECK(front.behind < 0.02f);
    }
}

// Ordinary meshes grab exactly as before: on a clean sphere the rim fix lifts no vertex's Front faces weight above what its own
// normal gives (a smooth surface differs from its neighbourhood by a few hundredths, the fix needs 0.3), and what faces away is 0.
TEST(move_front_faces_clean_sphere_weights_are_the_own_facing_invariant) {
    Document d = makeDoc(makeIcosphere(6, 1.0f));
    const Mesh& m = d.mesh;
    const glm::vec3 view(0.0f, 0.0f, -1.0f), c = glm::normalize(glm::vec3(0.3f, 0.1f, 0.9f));
    std::vector<uint32_t> region;
    ConnectedScratch scratch;
    brushRegion(m, d.bvh, c, view, 1.3f, false, false, region, scratch);
    const auto keep = grabFrontField(m, region, view, kGrabFrontReach * 1.3f);
    size_t lifted = 0, away = 0, awayKept = 0;
    for (uint32_t v : region) {
        const float own = grabFrontWeight(-glm::dot(m.normals[v], view));
        const auto it = keep.find(v);
        const float got = it == keep.end() ? 1.0f : it->second;
        lifted += got > own + 1e-6f;
        if (-glm::dot(m.normals[v], view) <= 0.0f) ++away, awayKept += got != 0.0f;
    }
    std::printf("  clean sphere: %zu of %zu region vertices above their own facing weight, %zu face away (%zu kept any weight)\n", lifted,
                region.size(), away, awayKept);
    CHECK(lifted == 0);
    CHECK(away > 100);
    CHECK(awayKept == 0);
}

// The hint's measure: the share of its weight the grabbed point keeps. A grab at the front keeps all, one on the silhouette
// holds still, and with Front faces only off it is always all.
TEST(move_front_faces_grab_reports_what_the_grabbed_point_keeps_invariant) {
    Document d = makeDoc(makeIcosphere(6, 1.0f));
    const glm::vec3 view(0.0f, 0.0f, -1.0f);
    const auto keep = [&](glm::vec3 at, bool front) {
        DabParams p;
        p.center = glm::normalize(at);
        p.viewDir = view;
        p.radius = 0.4f;
        p.strength = 0.5f;
        p.frontFacesOnly = front;
        d.sculptor.beginStroke(d.mesh, "move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNoSymmetry);
        const float k = d.sculptor.grabFrontKeep();
        d.sculptor.endStroke();
        return k;
    };
    const float front = keep({0.1f, 0.0f, 1.0f}, true), edge = keep({1.0f, 0.0f, 0.12f}, true), off = keep({1.0f, 0.0f, 0.12f}, false);
    std::printf("  grabbed point keeps %.2f at the front, %.2f near the silhouette, %.2f there with Front faces only off\n", front, edge, off);
    CHECK(front > 0.99f);
    CHECK(edge < 0.6f);
    CHECK(off == 1.0f);
}
