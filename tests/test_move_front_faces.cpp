// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Move with Front faces only (a user report, 0.13.12: Move under View falloff dragged the far side of a one-piece head,
// and Connected only can't help there). The invariants: with Front faces only on, no vertex (no micro sample) whose
// normal faces away from the view moves; the surface facing the camera squarely is the grab it was without it, bit for
// bit; the stretch between (the fade, grabFrontWeight) turns no triangle over: a hard cut at the silhouette tore the
// surface into a seam (artist-qa 11-23); off, the far side goes with it under View falloff (the guide's "through the
// model": a zero above is the gate, not a missed stroke).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Micro.h"
#include "core/StarterMeshes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

const glm::vec3 kView(0.0f, 0.0f, -1.0f); // looking down -Z at the sphere's +Z face

DabParams grabAt(const glm::vec3& c, float radius, bool frontOnly, bool viewFalloff) {
    DabParams p;
    p.center = c;
    p.viewDir = kView;
    p.radius = radius;
    p.strength = 0.8f;
    p.viewFalloff = viewFalloff;
    p.frontFacesOnly = frontOnly;
    return p;
}

void drag(Document& d, const DabParams& p, const Symmetry& sym, const glm::vec3& step = glm::vec3(0.03f, 0.01f, 0.02f)) {
    CHECK(d.sculptor.beginStroke(d.mesh, "Move"));
    d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
    for (int i = 0; i < 5; ++i) d.sculptor.grab(d.mesh, d.bvh, step);
    d.undo.push(d.sculptor.endStroke());
}

struct Moved {
    size_t back = 0, front = 0;
    bool frontSame = true; // every front vertex ended where the unrestricted grab left it
};

} // namespace

TEST(move_front_faces_only_leaves_back_facing_vertices_alone) {
    for (bool mirrored : {false, true}) {
        const Symmetry sym{mirrored, false, false};
        const glm::vec3 c = glm::normalize(glm::vec3(0.1f, 0.05f, 1.0f));
        Document off = makeDoc(makeIcosphere(6, 1.0f)), on = makeDoc(makeIcosphere(6, 1.0f));
        const std::vector<glm::vec3> start = off.mesh.positions;
        const std::vector<glm::vec3> nrm = off.mesh.normals;
        drag(off, grabAt(c, 1.3f, false, true), sym);
        drag(on, grabAt(c, 1.3f, true, true), sym);
        size_t backOff = 0, backOn = 0, frontOn = 0, frontDiffers = 0;
        for (size_t v = 0; v < start.size(); ++v) {
            const bool back = glm::dot(nrm[v], kView) > 0.0f;
            const bool movedOff = off.mesh.positions[v] != start[v], movedOn = on.mesh.positions[v] != start[v];
            if (back) {
                backOff += movedOff;
                backOn += movedOn;
            } else {
                frontOn += movedOn;
                // (squarely facing: the same grab bit for bit; the stretch towards what faces away eases in)
                if (-glm::dot(nrm[v], kView) >= 0.95f) frontDiffers += on.mesh.positions[v] != off.mesh.positions[v];
            }
        }
        std::printf("  Move, View falloff%s: back-facing vertices moved %zu off / %zu on; front moved %zu, differs %zu\n",
                    mirrored ? ", X mirror" : "", backOff, backOn, frontOn, frontDiffers);
        CHECK(backOff > 100); // (the control: without it the far side goes along)
        CHECK(backOn == 0);
        CHECK(frontOn > 100);
        CHECK(frontDiffers == 0); // (the near side is the same grab, bit for bit)
    }
}

namespace {
size_t turnedOver(const Mesh& before, const Mesh& after) {
    size_t n = 0;
    for (size_t t = 0; t < before.triangles.size(); ++t) {
        const glm::uvec3 f = before.triangles[t];
        const glm::vec3 a = glm::cross(before.positions[f.y] - before.positions[f.x], before.positions[f.z] - before.positions[f.x]);
        const glm::vec3 b = glm::cross(after.positions[f.y] - after.positions[f.x], after.positions[f.z] - after.positions[f.x]);
        n += glm::dot(a, b) < 0.0f;
    }
    return n;
}
} // namespace

TEST(move_front_faces_only_tears_nothing_at_the_silhouette) {
    // A long drag across the edge of the sphere with the brush reaching round it: the near side moves, the far side stays,
    // and the surface between folds over nowhere (the hard cut turned hundreds of triangles over here).
    for (bool viewFalloff : {false, true}) {
        Document d = makeDoc(makeIcosphere(6, 1.0f));
        const Mesh start = d.mesh;
        const glm::vec3 c = glm::normalize(glm::vec3(0.8f, 0.0f, 0.6f)); // near the right-hand silhouette
        drag(d, grabAt(c, 0.7f, true, viewFalloff), Symmetry{false, false, false}, glm::vec3(0.06f, 0.02f, 0.0f));
        const size_t folded = turnedOver(start, d.mesh);
        size_t backMoved = 0;
        for (size_t v = 0; v < start.positions.size(); ++v)
            backMoved += glm::dot(start.normals[v], kView) > 0.0f && d.mesh.positions[v] != start.positions[v];
        std::printf("  Move, Front faces only%s across the silhouette: %zu triangles turned over, %zu back-facing moved\n",
                    viewFalloff ? ", View falloff" : "", folded, backMoved);
        CHECK(backMoved == 0);
        CHECK(folded == 0);
    }
}

TEST(move_front_faces_only_tears_no_ear_on_a_head) {
    // The head from the front, a big Move dragged outward from each silhouette over the ears: ears and the thin skin round
    // them face away a few edges from facing surface, so the facing alone left them shredded (artist-qa 11-23, thousands of
    // folded edges). The weight follows the surface: nothing turned over, and what faces away stays.
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    if (!head) return;
    // Surface distance too: the grabbed point keeps its whole weight (the member's lip retest); the ears still tear nowhere and
    // what faces away stays.
    for (int run = 0; run < 3; ++run) {
        const bool viewFalloff = run == 1, surface = run == 2;
        Document d;
        std::string error;
        CHECK(loadStarterMesh(*head, d, 2, error));
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const glm::vec3& q : d.mesh.positions) lo = glm::min(lo, q), hi = glm::max(hi, q);
        const float height = hi.y - lo.y;
        const Mesh start = d.mesh;
        const glm::vec3 mid = (lo + hi) * 0.5f;
        CHECK(d.sculptor.beginStroke(d.mesh, "Move"));
        for (float side : {-1.0f, 1.0f}) {
            RayHit hit;
            const glm::vec3 from(mid.x + side * 0.46f * (hi.x - lo.x), lo.y + 0.55f * height, hi.z + 1.0f);
            if (!d.bvh.raycast(d.mesh, from, kView, hit)) continue;
            DabParams p = grabAt(hit.position, 0.2f * height, true, viewFalloff);
            p.surfaceDistance = surface;
            d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{false, false, false});
            for (int i = 0; i < 5; ++i) d.sculptor.grab(d.mesh, d.bvh, glm::vec3(side * 0.03f * height, 0.0f, 0.0f));
        }
        d.undo.push(d.sculptor.endStroke());
        size_t backMoved = 0;
        for (size_t v = 0; v < start.positions.size(); ++v)
            backMoved += glm::dot(start.normals[v], kView) > 0.0f && d.mesh.positions[v] != start.positions[v];
        const size_t folded = turnedOver(start, d.mesh);
        std::printf("  Move, Front faces only over a head's ears%s: %zu triangles turned over, %zu back-facing moved\n",
                    viewFalloff ? ", View falloff" : surface ? ", Surface distance" : "", folded, backMoved);
        CHECK(backMoved == 0);
        CHECK(folded == 0);
    }
}

TEST(move_front_faces_only_off_is_the_old_grab) {
    // The flag is the only thing that changes the result: a default DabParams and an explicit false give the same bits,
    // with and without View falloff.
    for (bool viewFalloff : {false, true}) {
        Document a = makeDoc(makeIcosphere(5, 1.0f)), b = makeDoc(makeIcosphere(5, 1.0f));
        DabParams p = grabAt(glm::vec3(0.0f, 0.0f, 1.0f), 0.9f, false, viewFalloff);
        drag(a, p, Symmetry{false, false, false});
        DabParams q;
        q.center = p.center, q.viewDir = p.viewDir, q.radius = p.radius, q.strength = p.strength, q.viewFalloff = viewFalloff;
        drag(b, q, Symmetry{false, false, false});
        CHECK(a.mesh.positions == b.mesh.positions && a.mesh.normals == b.mesh.normals);
    }
}

namespace {

// A micro level the grab runs on: Move along the normals (the grid) or on the cage below it.
Moved microRun(bool alongNormals, bool frontOnly, std::vector<glm::vec3>* grid = nullptr, std::vector<glm::vec3>* start = nullptr) {
    Document doc = makeDoc(makeBenchSphere(20000));
    std::string err;
    CHECK(microDivide(doc.mesh, 2, err));
    doc.sculptor.microMoveAlongNormals = alongNormals;
    const geom::MicroSnapshot before = geom::microSnapshot(doc.mesh, glm::vec3(0, 0, 1), -1.1f);
    drag(doc, grabAt(glm::vec3(0.0f, 0.0f, 1.0f), 2.1f, frontOnly, true) /* (the grid reaches by distance: out to the far pole) */, Symmetry{false, false, false});
    const geom::MicroSnapshot after = geom::microSnapshot(doc.mesh, glm::vec3(0, 0, 1), -1.1f);
    Moved r;
    for (size_t i = 0; i < before.points.size(); ++i) {
        const glm::vec3 d = glm::normalize(before.points[i]);
        const bool moved = glm::distance(before.points[i], after.points[i]) > 1e-6f;
        if (d.z < -0.15f) r.back += moved;
        else if (d.z > 0.15f) r.front += moved;
    }
    if (grid) *grid = after.points;
    if (start) *start = before.points;
    return r;
}

} // namespace

TEST(move_front_faces_only_holds_on_a_micro_level) {
    for (bool alongNormals : {true, false}) {
        std::vector<glm::vec3> offPts, onPts, startPts;
        const Moved off = microRun(alongNormals, false, &offPts, &startPts), on = microRun(alongNormals, true, &onPts);
        // (the option only ever takes weight away: no sample goes further with it than without; the near side's pull is the
        // grab's, eased where it is within reach of what faces away)
        size_t frontDiffers = 0;
        CHECK(offPts.size() == onPts.size() && offPts.size() == startPts.size());
        for (size_t i = 0; i < offPts.size() && i < onPts.size() && i < startPts.size(); ++i)
            if (glm::distance(startPts[i], onPts[i]) > glm::distance(startPts[i], offPts[i]) + 1e-5f) ++frontDiffers;
        std::printf("  Micro Move (%s): back samples moved %zu off / %zu on; front moved %zu, differs %zu\n",
                    alongNormals ? "along normals" : "cage", off.back, on.back, on.front, frontDiffers);
        CHECK(off.back > 0);
        CHECK(on.back == 0);
        CHECK(on.front > 0);
        CHECK(frontDiffers == 0);
    }
}

TEST(move_front_faces_only_invariant_says_when_it_holds_part_of_the_grab) {
    // The app tells a member that Front faces only is holding surface still while a long pull stretches the held band into a lip
    // (a member report, 0.16.14: spikes pulled far out, a hard step and stripe-stretched triangles): Sculptor::grabFrontHeld is
    // the question. A grab facing the camera holds nothing, one on the silhouette does, and with the option off it never does.
    const auto held = [](const glm::vec3& c, bool frontOnly) {
        Document d = makeDoc(makeIcosphere(6, 1.0f));
        CHECK(d.sculptor.beginStroke(d.mesh, "Move"));
        d.sculptor.beginGrab(d.mesh, d.bvh, grabAt(glm::normalize(c), 0.5f, frontOnly, false), Symmetry{false, false, false});
        CHECK(d.sculptor.grabRadius() == 0.5f);
        CHECK(d.sculptor.grabPulled() == 0.0f);
        d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.3f, 0.0f, 0.4f));
        CHECK(std::fabs(d.sculptor.grabPulled() - 0.5f) < 1e-5f);
        const bool r = d.sculptor.grabFrontHeld();
        d.undo.push(d.sculptor.endStroke());
        return r;
    };
    CHECK(!held(glm::vec3(0.1f, 0.05f, 1.0f), true));  // facing the camera: nothing faces away within reach
    CHECK(held(glm::vec3(0.95f, 0.0f, 0.3f), true));   // on the silhouette: the far side is held
    CHECK(!held(glm::vec3(0.95f, 0.0f, 0.3f), false)); // option off: never
}

TEST(move_front_faces_only_invariant_off_weights_are_untouched_by_the_hint) {
    // The hint's bookkeeping (grabFrontHeld) never changes a position: a silhouette grab with the option off is the old grab, bit for bit,
    // on a dense curved mesh, and no vertex of it stays out of reach of the pen on the near side.
    Document a = makeDoc(makeIcosphere(6, 1.0f)), b = makeDoc(makeIcosphere(6, 1.0f));
    const DabParams p = grabAt(glm::normalize(glm::vec3(0.95f, 0.0f, 0.3f)), 0.5f, false, false);
    drag(a, p, Symmetry{false, false, false});
    DabParams q;
    q.center = p.center, q.viewDir = p.viewDir, q.radius = p.radius, q.strength = p.strength;
    drag(b, q, Symmetry{false, false, false});
    CHECK(a.mesh.positions == b.mesh.positions);
    CHECK(!a.sculptor.grabFrontHeld());
}
