// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Move with Front faces only (a member's slit sphere, 0.15.5: "Move flattens the surface as it pulls"): at the lip of a slit the
// wall faces away and stays still, so the grabbed point can follow the pen only partly; the press says so (Sculptor::grabFrontKeep,
// the toast in App.cpp). The weights themselves are what they were: a clean sphere's are exactly its own facing's.
#include "GeomInvariants.h"

#include "core/Micro.h"

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNoSymmetry{false, false, false};

} // namespace

// The weights are the facing's own: on a clean sphere no vertex's Front faces weight is above what its own normal gives, and
// what faces away keeps none.
TEST(move_front_faces_clean_sphere_weights_are_the_own_facing_invariant) {
    Document d = makeDoc(makeIcosphere(6, 1.0f));
    const Mesh& m = d.mesh;
    const glm::vec3 view(0.0f, 0.0f, -1.0f), c = glm::normalize(glm::vec3(0.3f, 0.1f, 0.9f));
    std::vector<uint32_t> region;
    ConnectedScratch scratch;
    brushRegion(m, d.bvh, c, view, 1.3f, false, false, region, scratch);
    std::vector<float> keep;
    grabFrontField(m, region, view, kGrabFrontReach * 1.3f, keep);
    size_t lifted = 0, away = 0, awayKept = 0;
    for (size_t i = 0; i < region.size(); ++i) {
        const uint32_t v = region[i];
        const float own = grabFrontWeight(-glm::dot(m.normals[v], view));
        const float got = keep[i];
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
