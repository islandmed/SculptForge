// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Move with symmetry (follow-up to a report on a wide brush, Surface distance on): the point under the brush follows the
// drag 1:1 whatever the symmetry. Each mirror's grab used to be added to the next, so a brush wider than the distance to the
// mirror plane (or to the radial copy) pulled its own centre by the mirror's share too: 0.79 across the plane, 1.21 along
// it, 2.0 on it (Kelvin Grab, Elastic Grab, was the model). The promises:
//   - the surface under the brush ends where the drag put it, on or off the plane, X / Y / Z / radial, Surface distance on or off;
//   - a stroke that is symmetric stays symmetric (the mirror's region moves as the original's);
//   - a brush whose mirror is out of reach is the grab it was, bit for bit (non-symmetric strokes have one copy: the same).
#include "GeomInvariants.h"

#include "core/StarterMeshes.h"

#include <chrono>

using namespace sf;
using namespace sf::geom;

namespace {

struct Run {
    Document d;
    std::vector<glm::vec3> before;
    uint32_t press = 0; // the vertex nearest the brush's centre
};

Run drag(const Mesh& sphere, const Symmetry& sym, const glm::vec3& centre, float radius, const glm::vec3& total, bool surfaceDistance) {
    Run r;
    r.d = makeDoc(sphere);
    Mesh& m = r.d.mesh;
    r.before = m.positions;
    float best = 1e30f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (const float d = glm::distance(m.positions[v], centre); d < best) best = d, r.press = v;
    DabParams p;
    p.center = centre;
    p.viewDir = -glm::normalize(centre);
    p.radius = radius;
    p.strength = 0.5f; // (the grab's weight scale clamps strength x 2 to 1)
    p.surfaceDistance = surfaceDistance;
    r.d.sculptor.beginStroke(m, "move");
    r.d.sculptor.beginGrab(m, r.d.bvh, p, sym);
    for (int i = 0; i < 5; ++i) r.d.sculptor.grab(m, r.d.bvh, total / 5.0f);
    r.d.undo.push(r.d.sculptor.endStroke());
    return r;
}

Symmetry radial(int axis, int count) {
    Symmetry s{false, false, false};
    s.radialEnabled = true;
    s.radial = count;
    s.radialAxis = axis;
    return s;
}

} // namespace

TEST(move_point_under_the_brush_follows_the_drag_with_symmetry) {
    const Mesh sphere = makeIcosphere(7);
    struct Case {
        const char* what;
        Symmetry sym;
        glm::vec3 centre, total; // raw centre (put on the sphere), the drag
        float radius;
        float tol; // how far the centre may be from the drag: a centre a third of a radius from the plane sits between the
                   // copies' shares (a smooth rule cannot hand it wholly to the original; 1.6 before)
    };
    // (The drag has no component across a plane the centre lies on: that part cancels with the mirror's, by symmetry.)
    const Case cases[] = {
        {"X, off the plane, r 1.0", Symmetry{true, false, false}, {0.35f, 0.2f, 1.0f}, {0.04f, 0.10f, 0.15f}, 1.0f, 0.03f},
        {"X, across the plane, r 0.6", Symmetry{true, false, false}, {0.12f, 0.4f, 1.0f}, {0.03f, 0.08f, 0.12f}, 0.6f, 0.10f},
        {"X, ON the plane, r 1.0", Symmetry{true, false, false}, {0.0f, 0.4f, 1.0f}, {0.0f, 0.10f, 0.15f}, 1.0f, 0.03f},
        {"Y, ON the plane, r 1.0", Symmetry{false, true, false}, {0.5f, 0.0f, 1.0f}, {0.10f, 0.0f, 0.15f}, 1.0f, 0.03f},
        {"Z, ON the plane, r 0.8", Symmetry{false, false, true}, {0.5f, 0.4f, 0.0f}, {0.10f, 0.12f, 0.0f}, 0.8f, 0.03f},
        {"X+Y, ON both planes, r 1.0", Symmetry{true, true, false}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.15f}, 1.0f, 0.03f},
        {"radial 4 about Y, on the axis, r 1.0", radial(1, 4), {0.0f, 1.0f, 0.0f}, {0.0f, 0.15f, 0.0f}, 1.0f, 0.03f},
        {"radial 6 about Y, off the axis, r 1.0", radial(1, 6), {0.5f, 0.3f, 0.9f}, {0.05f, 0.10f, 0.0f}, 1.0f, 0.03f},
    };
    for (const Case& c : cases)
        for (int sd = 0; sd < 2; ++sd) {
            const glm::vec3 centre = glm::normalize(c.centre);
            Run r = drag(sphere, c.sym, centre, c.radius, c.total, sd == 1);
            const glm::vec3 moved = r.d.mesh.positions[r.press] - r.before[r.press];
            const float follow = glm::dot(moved, c.total) / glm::dot(c.total, c.total), off = glm::length(moved - c.total) / glm::length(c.total);
            std::printf("  %-40s Surface distance %s: the centre follows %.3f, %.3f of the drag off\n", c.what, sd ? "on " : "off", follow, off);
            CHECK(std::abs(follow - 1.0f) < c.tol);
            CHECK(off < c.tol + 0.02f);
        }
}

TEST(move_symmetric_stroke_stays_symmetric) {
    const Mesh sphere = makeIcosphere(7);
    for (int sd = 0; sd < 2; ++sd)
        for (float x : {0.0f, 0.1f, 0.35f}) {
            Run r = drag(sphere, Symmetry{true, false, false}, glm::normalize(glm::vec3(x, 0.4f, 1.0f)), 0.9f, glm::vec3(0.0f, 0.1f, 0.12f), sd == 1);
            const std::vector<uint32_t> map = mirrorMapX(r.d.mesh, 1e-4f);
            float worst = 0.0f;
            size_t mapped = 0;
            for (uint32_t v = 0; v < r.d.mesh.vertexCount(); ++v) {
                if (map[v] == ~0u) continue;
                ++mapped;
                const glm::vec3 a = r.d.mesh.positions[v] - r.before[v], b = r.d.mesh.positions[map[v]] - r.before[map[v]];
                worst = std::max(worst, glm::length(a - glm::vec3(-b.x, b.y, b.z)));
            }
            std::printf("  centre x %.2f, Surface distance %d: mirror error %.2e (%zu of %zu vertices paired)\n", x, sd, worst, mapped,
                        r.d.mesh.vertexCount());
            CHECK(mapped > r.d.mesh.vertexCount() / 2);
            // (Surface distance's own distance field on a centre exactly on the plane is not exactly mirror-symmetric, 2e-5 with
            // no symmetry on at all: edge ties in the path search; the share between the copies adds none)
            CHECK(worst < (sd == 1 ? 1e-4f : 1e-5f));
            // The shares between the copies are a smooth blend: no fold, no spike or step in the falloff ring of either copy.
            const glm::vec3 c = glm::normalize(glm::vec3(x, 0.4f, 1.0f));
            const EdgeReport e = edgeOutliers(r.d.mesh, r.before, {c, glm::vec3(-c.x, c.y, c.z)}, 0.9f, meanEdge(r.d.mesh));
            const size_t folds = foldedFaces(r.before, r.d.mesh);
            std::printf("    falloff ring: %d of %d vertices spike (worst %.2f edges), %zu folded faces\n", e.spikes, e.ring, e.worst, folds);
            CHECK(e.spikes == 0);
            CHECK(folds == 0);
        }
}

TEST(move_with_the_mirror_out_of_reach_is_the_plain_grab) {
    // A brush that does not reach its mirror: two independent grabs (the original, then the mirror image of it) move the same
    // vertices to the same bits as the symmetric one (no vertex is in both, nothing is combined).
    const Mesh sphere = makeIcosphere(7);
    const glm::vec3 centre = glm::normalize(glm::vec3(0.8f, 0.3f, 0.6f)), total(0.05f, 0.08f, 0.1f);
    for (int sd = 0; sd < 2; ++sd) {
        Run sym = drag(sphere, Symmetry{true, false, false}, centre, 0.35f, total, sd == 1);
        Run one = drag(sphere, Symmetry{false, false, false}, centre, 0.35f, total, sd == 1);
        // the mirror image, on the first one's result
        DabParams p;
        p.center = glm::vec3(-centre.x, centre.y, centre.z);
        p.viewDir = -glm::normalize(p.center);
        p.radius = 0.35f;
        p.strength = 0.5f;
        p.surfaceDistance = sd == 1;
        one.d.sculptor.beginStroke(one.d.mesh, "move");
        one.d.sculptor.beginGrab(one.d.mesh, one.d.bvh, p, Symmetry{false, false, false});
        for (int i = 0; i < 5; ++i) one.d.sculptor.grab(one.d.mesh, one.d.bvh, glm::vec3(-total.x, total.y, total.z) / 5.0f);
        one.d.undo.push(one.d.sculptor.endStroke());
        size_t differ = 0, moved = 0;
        for (uint32_t v = 0; v < sym.d.mesh.vertexCount(); ++v) {
            differ += sym.d.mesh.positions[v] != one.d.mesh.positions[v];
            moved += sym.d.mesh.positions[v] != sym.before[v];
        }
        std::printf("  Surface distance %d: %zu vertices moved, %zu differ from the two plain grabs\n", sd, moved, differ);
        CHECK(moved > 100);
        CHECK(differ == 0);
    }
}

// The cost: the copies are combined once, at the press; the drag's per-step loop is the grab's own. Printed, with the press and
// ten drag steps of X symmetry against none on the dense sphere (a brush wide enough to overlap its mirror).
TEST(move_symmetry_press_and_drag_cost) {
    Document d = denseSphere();
    DabParams p;
    p.center = glm::normalize(glm::vec3(0.1f, 0.3f, 1.0f));
    p.viewDir = -p.center;
    p.radius = 0.8f;
    p.strength = 0.5f;
    for (int on = 0; on < 2; ++on) {
        const Symmetry sym{on == 1, false, false};
        d.sculptor.beginStroke(d.mesh, "move");
        const auto t0 = std::chrono::steady_clock::now();
        d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
        const auto t1 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; ++i) d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.0f, 0.004f, 0.006f));
        const auto t2 = std::chrono::steady_clock::now();
        std::printf("  symmetry %s: press %.1f ms (%zu vertices), drag %.2f ms a step\n", on ? "X" : "off",
                    std::chrono::duration<double, std::milli>(t1 - t0).count(), d.sculptor.grabVertices(),
                    std::chrono::duration<double, std::milli>(t2 - t1).count() / 10.0);
        d.undo.push(d.sculptor.endStroke());
    }
}
