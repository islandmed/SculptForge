// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mask brush with View falloff (a member report, 0.15.4, second time: "the mask spills onto the chest under the chin" seen from
// the top). View falloff measures the falloff on screen, so the brush is a cylinder through the model along the view; with Back
// faces ticked the dab must still leave the surface the head covers (the Visible surface only test, one ray each). View falloff
// without Back faces reaches through on purpose (the control: a zero below is the gate, not a missed stroke). Sculpt dabs take the
// same test; the Clay dab here moves nothing the head covers.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/StarterMeshes.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

const glm::vec3 kView(0.0f, -1.0f, 0.0f); // looking down at the top of the head
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);

struct Run {
    size_t masked = 0, covered = 0, coveredMoved = 0, top = 0;
};

// One stroke across the head from the top (a few dabs along X over the crown), with `back` Back faces ticked and `through` View falloff.
Run stroke(bool through, bool back, bool visibleOnly = false, bool sculpt = false) {
    Document d;
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    std::string error;
    if (head) CHECK(loadStarterMesh(*head, d, 2, error));
    const Mesh before = d.mesh;
    const AABB box = before.bounds();
    const float size = glm::length(box.extent());
    AutoMask am;
    am.channel[AutoMask::Backface].on = back;
    d.sculptor.beginStroke(d.mesh, "Test");
    for (int i = 0; i <= 12; ++i) {
        const float x = box.center().x + (float(i) / 12.0f - 0.5f) * 0.5f * (box.max.x - box.min.x);
        RayHit hit;
        if (!d.bvh.raycast(d.mesh, glm::vec3(x, box.max.y + 1.0f, box.center().z), kView, hit)) continue;
        DabParams p;
        p.center = hit.position;
        p.pickNormal = glm::normalize(hit.normal);
        p.viewDir = kView;
        p.radius = 0.25f * size;
        p.strength = 0.8f;
        p.viewFalloff = through;
        p.visibleOnly = visibleOnly;
        p.autoMask = back ? &am : nullptr;
        if (sculpt) d.sculptor.dab(d.mesh, d.bvh, BrushType::Clay, p, Symmetry{});
        else d.sculptor.dabMask(d.mesh, d.bvh, p, Symmetry{});
    }
    d.undo.push(d.sculptor.endStroke());
    BVH bvh;
    bvh.build(before);
    const float lift = 0.01f * size;
    Run r;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const bool changed = sculpt ? d.mesh.positions[v] != before.positions[v] : d.mesh.maskAt(v) > 0.0f;
        if (!changed) continue;
        ++r.masked;
        RayHit hit;
        if (bvh.raycast(before, before.positions[v] + kUp * lift, kUp, hit)) ++r.covered;
        else ++r.top;
    }
    return r;
}

} // namespace

TEST(mask_dab_view_falloff_reaches_through_without_back_faces) {
    const Run r = stroke(true, false);
    CHECK(r.covered > 0); // the gate: today's behaviour, kept on purpose
    CHECK(r.top > 0);
}

TEST(mask_dab_view_falloff_with_back_faces_skips_the_covered_surface) {
    const Run r = stroke(true, true);
    CHECK(r.covered == 0);
    CHECK(r.top > 0); // the head-top mask stays
    const Run flat = stroke(false, true); // (View falloff off: the sphere's own reach, Back faces as ever)
    CHECK(flat.top > 0);
}

TEST(mask_dab_visible_surface_only_unchanged) {
    CHECK(stroke(true, false, true).covered == 0);
}

TEST(sculpt_dab_view_falloff_with_back_faces_moves_nothing_covered) {
    CHECK(stroke(true, false, false, true).covered > 0);
    const Run r = stroke(true, true, false, true);
    CHECK(r.covered == 0);
    CHECK(r.top > 0);
}

// What the covered-surface test costs a dab: View falloff alone, View falloff with Back faces (one ray per vertex of the cylinder), and
// Back faces alone, on the dense sphere, 200 mask dabs each. Prints p50 and max; checks only that the mask is finite (a timing CHECK
// would flake on a loaded machine).
TEST(mask_dab_view_falloff_back_faces_speed) {
    AutoMask am;
    am.channel[AutoMask::Backface].on = true;
    struct Mode {
        const char* name;
        bool through, back;
    };
    for (const Mode& m : {Mode{"view falloff", true, false}, Mode{"view falloff + back faces", true, true}, Mode{"back faces", false, true}}) {
        Document d = geom::denseSphere();
        std::vector<double> ms;
        d.sculptor.beginStroke(d.mesh, "speed");
        for (int i = 0; i < 200; ++i) {
            DabParams p;
            p.center = glm::normalize(glm::vec3(-0.4f + 0.004f * float(i), 0.0f, 1.0f));
            p.pickNormal = p.center;
            p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
            p.radius = 0.39f;
            p.strength = 0.3f;
            p.viewFalloff = m.through;
            p.autoMask = m.back ? &am : nullptr;
            const auto t0 = std::chrono::steady_clock::now();
            d.sculptor.dabMask(d.mesh, d.bvh, p, Symmetry{});
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        d.undo.push(d.sculptor.endStroke());
        std::sort(ms.begin(), ms.end());
        std::printf("mask_dab_view_falloff_back_faces_speed %-26s %zu tris: p50 %.2f ms max %.2f ms\n", m.name, d.mesh.triangleCount(),
                    ms[ms.size() / 2], ms.back());
        CHECK(geom::nonFinite(d.mesh) == 0);
    }
}
