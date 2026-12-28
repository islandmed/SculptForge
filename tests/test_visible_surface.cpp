// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Visible surface only (a member report, 0.15.0: "brushes still pass through levels of geometry, project to what is under but
// not behind"). A front-view Standard stroke across a head's eyes and mouth moved hundreds of vertices the viewer cannot see
// (the inside of the eye openings, the mouth behind the lips): Front faces only left them, the inside of an opening faces the
// viewer too. The invariants: with the option on, no dab moves a vertex that other surface covers along the view at that
// moment, with X symmetry too (the mirrored dab sees from the mirrored camera); off, the stroke is what it always was (the
// control: a zero above is the gate, not a missed stroke).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/StarterMeshes.h"
#include "core/VisibleDepth.h"

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

const glm::vec3 kView(0.0f, 0.0f, -1.0f); // looking down -Z at the face

struct Head {
    Document d;
    glm::vec3 lo{1e9f}, hi{-1e9f};
    float height() const { return hi.y - lo.y; }
    // The app's camera on the face: in front, about three heads away (a perspective view: a ray to the eye leans several degrees
    // off the view direction at the side of a big brush, enough to look into an eye socket).
    glm::vec3 eye() const { return glm::vec3(0.0f, 0.5f * (lo.y + hi.y), hi.z + 2.8f * height()); }
};

Head loadHead() {
    Head h;
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    std::string error;
    if (head) CHECK(loadStarterMesh(*head, h.d, 2, error));
    for (const glm::vec3& q : h.d.mesh.positions) h.lo = glm::min(h.lo, q), h.hi = glm::max(h.hi, q);
    return h;
}

// The test's own ray test (artist-qa's, from the real camera eye): a vertex that moved is hidden when a ray from a little way above
// it, towards the eye, meets the surface as it stood before. The lift is well over the filter's (a vertex a hair under a lid's rim, whose
// ray grazes the edge, is a toss-up either way; one more than a percent of the head under it is not).
struct Moved {
    size_t hidden = 0, visible = 0;
    float hiddenMax = 0.0f; // the farthest a hidden vertex moved
};
Moved movedCounts(const Mesh& before, const Mesh& after, const glm::vec3& eye, float lift) {
    BVH bvh;
    bvh.build(before);
    Moved n;
    for (size_t v = 0; v < before.positions.size(); ++v) {
        if (after.positions[v] == before.positions[v]) continue;
        RayHit hit;
        const glm::vec3 toward = glm::normalize(eye - before.positions[v]);
        if (bvh.raycast(before, before.positions[v] + toward * lift, toward, hit)) ++n.hidden, n.hiddenMax = std::max(n.hiddenMax, glm::distance(before.positions[v], after.positions[v]));
        else ++n.visible;
    }
    return n;
}

// Three vertical strokes down the face (eye height to chin), as the report: one on the middle, one each side across the eyes.
// Every dab is measured against the surface as it stood before that dab (an earlier dab moves a lid over what it covered).
Moved strokeFace(Head& h, bool visibleOnly, bool mirrored, BrushType type = BrushType::Standard) {
    const float height = h.height(), width = h.hi.x - h.lo.x;
    const float radius = 0.12f * height, lift = 0.01f * height; // (a big brush: the report's was 60 px on a head filling the view)
    Moved total;
    h.d.sculptor.beginStroke(h.d.mesh, "Test");
    for (const float x : {-0.17f * width, 0.0f, 0.17f * width})
        for (int i = 0; i <= 40; ++i) {
            const float y = h.lo.y + (0.74f - 0.5f * float(i) / 40.0f) * height;
            RayHit hit;
            if (!h.d.bvh.raycast(h.d.mesh, glm::vec3(x, y, h.hi.z + 1.0f), kView, hit)) continue;
            DabParams p;
            p.center = hit.position;
            p.pickNormal = glm::normalize(hit.normal);
            p.viewDir = kView;
            p.radius = radius;
            p.strength = 0.5f;
            p.visibleOnly = visibleOnly;
            p.eye = h.eye(), p.hasEye = true;
            const Mesh before = h.d.mesh;
            h.d.sculptor.dab(h.d.mesh, h.d.bvh, type, p, Symmetry{mirrored, false, false});
            const Moved m = movedCounts(before, h.d.mesh, h.eye(), lift);
            total.hidden += m.hidden, total.visible += m.visible, total.hiddenMax = std::max(total.hiddenMax, m.hiddenMax);
        }
    h.d.undo.push(h.d.sculptor.endStroke());
    return total;
}

} // namespace

TEST(visible_surface_only_moves_nothing_the_view_cannot_see) {
    for (const bool mirrored : {false, true}) {
        Head off = loadHead(), on = loadHead();
        const Moved a = strokeFace(off, false, mirrored), b = strokeFace(on, true, mirrored);
        std::printf("  Standard, front view%s: hidden vertex moves %zu off / %zu on; visible %zu off / %zu on\n",
                    mirrored ? ", X symmetry" : "", a.hidden, b.hidden, a.visible, b.visible);
        CHECK(a.hidden > 50); // (the control: without it the stroke reaches inside the eyes and the mouth)
        CHECK(b.hidden == 0);
        CHECK(b.visible > 5000);
        CHECK(b.visible * 2 >= a.visible); // (the surface in plain view is still sculpted: not a stroke that moves nothing)
    }
}

TEST(visible_surface_only_off_is_the_stroke_it_was) {
    // A project made before the option, or a brush file without it: the dab is the same bit for bit.
    Head a = loadHead(), b = loadHead();
    strokeFace(a, false, true);
    strokeFace(b, false, true);
    CHECK(a.d.mesh.positions == b.d.mesh.positions);
}

TEST(visible_surface_only_covers_the_other_brushes) {
    for (const BrushType t : {BrushType::Clay, BrushType::Inflate, BrushType::Smooth, BrushType::Crease}) {
        Head on = loadHead();
        const Moved m = strokeFace(on, true, true, t);
        std::printf("  %-8s front view, X symmetry: hidden vertex moves %zu (farthest %.5f of the radius %.4f), visible %zu\n", brushName(t), m.hidden, double(m.hiddenMax), double(0.12f * on.height()), m.visible);
        // (Clay and Crease also relax the material they drag towards its neighbours, after the dab: a hidden vertex beside a
        // visible one may follow it by up to an edge. Those few, never a stroke's worth.)
        CHECK(m.hidden * 2000 <= m.visible);
        CHECK(m.visible > 1000);
    }
}

TEST(visible_surface_only_move_grab_leaves_the_hidden_inside_alone) {
    // Move grabs once, at the press: what it takes is chosen there. Drag at the mouth with a big brush, X symmetry.
    for (const bool on : {false, true}) {
        Head h = loadHead();
        const Mesh before = h.d.mesh;
        const float height = h.height();
        RayHit hit;
        const glm::vec3 from(0.0f, h.lo.y + 0.38f * height, h.hi.z + 1.0f);
        CHECK(h.d.bvh.raycast(h.d.mesh, from, kView, hit));
        DabParams p;
        p.center = hit.position;
        p.viewDir = kView;
        p.radius = 0.12f * height;
        p.strength = 0.8f;
        p.visibleOnly = on;
        p.eye = h.eye(), p.hasEye = true;
        CHECK(h.d.sculptor.beginStroke(h.d.mesh, "Move"));
        h.d.sculptor.beginGrab(h.d.mesh, h.d.bvh, p, Symmetry{true, false, false});
        for (int i = 0; i < 5; ++i) h.d.sculptor.grab(h.d.mesh, h.d.bvh, glm::vec3(0.0f, -0.01f, 0.02f) * height);
        h.d.undo.push(h.d.sculptor.endStroke());
        const Moved m = movedCounts(before, h.d.mesh, h.eye(), 0.01f * height);
        std::printf("  Move at the mouth, option %s: hidden vertices moved %zu, visible %zu\n", on ? "on" : "off", m.hidden, m.visible);
        if (on) CHECK(m.hidden == 0);
        else CHECK(m.hidden > 20); // (the control)
        CHECK(m.visible > 200);
    }
}

// A ray for each point, nothing remembered: what keepVisibleSurface has to give, to the point.
void keepByRays(const Mesh& mesh, const BVH& bvh, const DabParams& p, std::vector<uint32_t>& verts) {
    std::erase_if(verts, [&](uint32_t v) {
        const glm::vec3 way = p.eye - mesh.positions[v];
        return !visibleAlong(mesh, bvh, v, p.hasEye ? way / glm::length(way) : -p.viewDir / glm::length(p.viewDir), p.radius);
    });
}

TEST(visible_surface_last_blocker_keeps_the_rays_set_where_most_is_covered) {
    // Points that the face over the point before covers too get no ray of their own. A folded floor under a wavy lid with holes: most of the floor
    // is covered, its folds cover each other, and every hole and rim is a silhouette. Point for point the set of a ray each, with and without the map.
    constexpr int kFloor = 420, kLid = 260;
    Mesh m;
    const auto sheet = [&](int n, float half, auto&& height, auto&& open) {
        const uint32_t first = uint32_t(m.positions.size());
        for (int y = 0; y <= n; ++y)
            for (int x = 0; x <= n; ++x) {
                const float u = (2.0f * float(x) / float(n) - 1.0f) * half, v = (2.0f * float(y) / float(n) - 1.0f) * half;
                m.positions.emplace_back(u, v, height(u, v));
            }
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                if (open(x, y)) continue;
                const uint32_t a = first + uint32_t(y * (n + 1) + x), b = a + 1, c = a + uint32_t(n) + 1, d = c + 1;
                m.triangles.emplace_back(a, b, d);
                m.triangles.emplace_back(a, d, c);
            }
    };
    sheet(kFloor, 1.0f, [](float u, float v) { return 0.06f * std::sin(37.0f * u + 3.0f * v); }, [](int, int) { return false; });
    const size_t floor = m.positions.size();
    sheet(kLid, 1.3f, [](float u, float v) { return 0.35f + 0.03f * std::sin(9.0f * u) * std::cos(11.0f * v); },
          [](int x, int y) { return x % 65 < 9 && y % 52 < 8; });
    m.rebuildTopology();
    m.recomputeAllNormals();
    BVH bvh;
    bvh.build(m);
    std::vector<uint32_t> all;
    brushVertices(m, bvh, glm::vec3(0.0f), 1.2f, all);
    std::erase_if(all, [&](uint32_t v) { return v >= floor; });
    const size_t was = visibleMapFrom;
    for (const glm::vec3 eye : {glm::vec3(0.0f, 0.0f, 4.0f), glm::vec3(2.5f, 0.6f, 3.0f), glm::vec3(3.5f, -1.0f, 1.2f)})
        for (const bool perspective : {true, false}) {
            DabParams p;
            p.center = glm::vec3(0.0f), p.radius = 1.2f;
            p.eye = eye, p.hasEye = perspective;
            p.viewDir = glm::normalize(-eye);
            std::vector<uint32_t> rays = all;
            const auto ms = [](auto since) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count(); };
            auto t = std::chrono::steady_clock::now();
            keepByRays(m, bvh, p, rays);
            const double rayMs = ms(t); // (on one core)
            size_t towards = 0; // (what faces well away needs no ray either way)
            for (uint32_t v : all) towards += glm::dot(m.normals[v], glm::normalize(eye - (perspective ? m.positions[v] : glm::vec3(0.0f)))) > 0.0f;
            for (const size_t from : {~size_t(0), size_t(1)}) {
                std::vector<uint32_t> kept = all;
                visibleMapFrom = from;
                t = std::chrono::steady_clock::now();
                keepVisibleSurface(m, bvh, p, p.radius, kept);
                const double keptMs = ms(t);
                const size_t cast = visibleRaysCast.load();
                std::printf("  eye %.1f %.1f %.1f %-11s %s: %zu points, %zu facing it, %zu seen, %zu rays (%zu covered, %zu clear), %.1f ms (a ray each, one core: %.0f)\n", eye.x, eye.y, eye.z, perspective ? "perspective" : "parallel",
                            from == 1 ? "map   " : "no map", all.size(), towards, rays.size(), cast, visibleRaysMet.load(), cast - visibleRaysMet.load(), keptMs, rayMs);
                CHECK(kept == rays);
                CHECK(rays.size() > 500 && rays.size() * 4 < all.size()); // (most is covered, not all)
            }
        }
    // Hidden faces cover nothing: half of the lid hidden, the points under it are seen, the rest as before.
    m.hidden.assign(m.triangles.size(), 0);
    for (size_t t = 0; t < m.triangles.size(); ++t) m.hidden[t] = m.triangles[t].x >= floor && m.positions[m.triangles[t].x].x < 0.0f;
    for (const bool perspective : {true, false}) {
        DabParams p;
        p.center = glm::vec3(0.0f), p.radius = 1.2f;
        p.eye = glm::vec3(2.5f, 0.6f, 3.0f), p.hasEye = perspective;
        p.viewDir = glm::normalize(-p.eye);
        std::vector<uint32_t> rays = all, kept = all;
        keepByRays(m, bvh, p, rays);
        visibleMapFrom = 1;
        keepVisibleSurface(m, bvh, p, p.radius, kept);
        std::printf("  half the lid hidden: %zu of %zu points seen\n", rays.size(), all.size());
        CHECK(kept == rays);
        CHECK(rays.size() * 8 > all.size()); // (with the whole lid it is one in 45 to 67)
    }
    // Far from the origin the floats are coarse, and just over the lid it fills the view: still the rays' set.
    m.hidden.clear();
    const glm::vec3 far(700.0f, -300.0f, 500.0f);
    for (glm::vec3& x : m.positions) x += far;
    bvh.build(m);
    for (const glm::vec3 eye : {glm::vec3(2.5f, 0.6f, 3.0f), glm::vec3(0.1f, 0.05f, 0.45f)})
        for (const bool perspective : {true, false}) {
            DabParams p;
            p.center = far, p.radius = 1.2f;
            p.eye = far + eye, p.hasEye = perspective;
            p.viewDir = eye.z < 1.0f ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::normalize(-eye);
            std::vector<uint32_t> rays = all, kept = all;
            keepByRays(m, bvh, p, rays);
            visibleMapFrom = 1;
            keepVisibleSurface(m, bvh, p, p.radius, kept);
            std::printf("  far from the origin, %s: %zu of %zu points seen, %zu rays\n", perspective ? "perspective" : "parallel", rays.size(), all.size(),
                        visibleRaysCast.load());
            CHECK(kept == rays);
            CHECK(!rays.empty() && rays.size() < all.size());
        }
    visibleMapFrom = was;
}

TEST(visible_surface_depth_map_keeps_the_rays_set) {
    // Big brushes look at a map of the nearest surface first and cast rays only where it can't say (core/VisibleDepth.h): point for point the
    // set of a ray each, on a face with its folds and openings, near and far cameras, in parallel, from the side, and through the model.
    Head h = loadHead();
    const float height = h.height();
    const glm::vec3 mid = 0.5f * (h.lo + h.hi), front(mid.x, mid.y, h.hi.z);
    struct View {
        const char* name;
        glm::vec3 eye;
        bool perspective;
        float radius;
    };
    const size_t was = visibleMapFrom;
    for (const View& w : {View{"from the front", h.eye(), true, 0.5f}, View{"in parallel", h.eye(), false, 0.5f}, View{"close", front + glm::vec3(0.1f, 0.05f, 0.5f) * height, true, 0.3f},
                          View{"from below", mid + glm::vec3(0.4f, -2.0f, 1.0f) * height, true, 0.6f}, View{"from the side", mid + glm::vec3(3.0f, 0.2f, 0.4f) * height, true, 0.2f},
                          View{"from inside", mid, true, 0.4f}}) {
        DabParams p;
        p.center = front;
        p.radius = w.radius * height;
        p.eye = w.eye, p.hasEye = w.perspective;
        p.viewDir = glm::normalize(front - w.eye);
        std::vector<uint32_t> all, rays, map;
        brushVertices(h.d.mesh, h.d.bvh, p.center, p.radius, all);
        rays = map = all;
        auto t = std::chrono::steady_clock::now();
        keepByRays(h.d.mesh, h.d.bvh, p, rays);
        const double rayMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        visibleMapFrom = 1;
        t = std::chrono::steady_clock::now();
        keepVisibleSurface(h.d.mesh, h.d.bvh, p, p.radius, map);
        const double mapMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        VisibleDepth depth;
        size_t clear = 0;
        const bool built = depth.build(h.d.mesh, all, p.viewDir, p.hasEye ? &p.eye : nullptr);
        if (built)
            for (uint32_t v : rays) clear += depth.surelyClear(h.d.mesh.positions[v], 0.03f * p.radius);
        std::printf("  %-15s %7zu points, %7zu seen, %5.1f %% of those by the map alone; %.1f ms with rays, %.1f with the map\n", w.name, all.size(), rays.size(),
                    100.0 * double(clear) / double(std::max<size_t>(rays.size(), 1)), rayMs, mapMs);
        CHECK(map == rays);
        CHECK(rays.size() < all.size() && (rays.empty() == (std::string(w.name) == "from inside")));
        if (std::string(w.name) != "from inside") CHECK(built && clear * 10 > rays.size() * 8); // (or it saves nothing)
    }
    visibleMapFrom = was;
}
