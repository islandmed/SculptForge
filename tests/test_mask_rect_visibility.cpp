// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Ctrl-drag mask rectangle (and Lasso, Circle) honours the brush's Back faces, View angle and Visible surface only when they
// are ticked (member report, 0.15.3: a rectangle across a head seen from the top masked 1,868 of 3,992 vertices that face away).
// Off, the shape masks straight through the model as it always did (the control: Classic users rely on it, and a zero below is the
// gate, not a missed shape). On a real head, seen from the top, with the shape across all of it.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/Masking.h"
#include "core/ScreenSelect.h"
#include "core/StarterMeshes.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <sstream>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

const glm::vec3 kUp(0.0f, 1.0f, 0.0f); // the viewer is above the head

struct Top {
    Document d;
    std::string viewProj;
};

Top loadTop() {
    Top t;
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    std::string error;
    if (head) CHECK(loadStarterMesh(*head, t.d, 2, error));
    const AABB box = t.d.mesh.bounds();
    const float half = 0.6f * glm::length(box.extent());
    const glm::mat4 vp = glm::ortho(-half, half, -half, half, 0.1f, 4.0f * half) *
                         glm::lookAt(box.center() + kUp * 2.0f * half, box.center(), glm::vec3(0.0f, 0.0f, -1.0f));
    std::ostringstream s;
    s.precision(9);
    for (int i = 0; i < 16; ++i) s << (i ? " " : "") << vp[i / 4][i % 4];
    t.viewProj = s.str();
    return t;
}

struct Counts {
    size_t masked = 0, away = 0, covered = 0, facing = 0;
    float awayMax = 0.0f;
};

// One rectangle over the whole head from the top with `extra` args; counts what it masked.
Counts rectangle(const Args& extra) {
    Top t = loadTop();
    const Mesh before = t.d.mesh;
    Args a{{"view_proj", t.viewProj}, {"x0", -1.0}, {"y0", -1.0}, {"x1", 1.0}, {"y1", 1.0}};
    for (const auto& [k, v] : extra) a[k] = v;
    CHECK(registry().execute(t.d, "mask_rect", a).ok);
    BVH bvh;
    bvh.build(before);
    const float lift = 0.01f * glm::length(before.bounds().extent());
    Counts c;
    for (uint32_t v = 0; v < t.d.mesh.vertexCount(); ++v) {
        const float m = t.d.mesh.maskAt(v);
        if (m <= 0.0f) continue;
        ++c.masked;
        const float facing = glm::dot(t.d.mesh.normals[v], kUp);
        if (facing <= 0.0f) ++c.away, c.awayMax = std::max(c.awayMax, m);
        if (facing > 0.1f) ++c.facing;
        RayHit hit;
        if (bvh.raycast(before, before.positions[v] + kUp * lift, kUp, hit)) ++c.covered;
    }
    return c;
}

const std::string kBackFaces = R"({"backface":{"strength":1,"curve":1}})";

} // namespace

TEST(mask_rect_through_the_head_is_unchanged_with_everything_off) {
    const Counts off = rectangle({});
    Top t = loadTop();
    CHECK(off.masked == t.d.mesh.vertexCount()); // the whole head, both sides: as before
    CHECK(off.away > 0);                         // the gate
    CHECK(off.covered > 0);
    CHECK(rectangle({{"auto_mask", std::string("{}")}, {"visible_only", false}}).masked == off.masked);
}

TEST(mask_rect_back_faces_leaves_what_faces_away) {
    const Counts off = rectangle({});
    const Counts on = rectangle({{"auto_mask", kBackFaces}});
    CHECK(on.away == 0);
    CHECK(on.facing == off.facing); // the near side is the rectangle it was
    CHECK(on.masked < off.masked);
    const Counts mirrored = rectangle({{"auto_mask", kBackFaces}, {"symmetry", std::string("x")}});
    CHECK(mirrored.away == 0);
    CHECK(mirrored.facing == off.facing);
}

TEST(mask_rect_view_angle_keeps_the_steep_sides) {
    const std::string limit60 = R"({"view_angle":{"strength":1,"curve":1,"limit":60}})";
    const Counts off = rectangle({});
    const Counts on = rectangle({{"auto_mask", limit60}});
    CHECK(on.masked < off.masked);
    CHECK(on.away == 0);
    // nothing past the Limit angle (60 degrees from the view: cosine 0.5) takes mask
    Top t = loadTop();
    CHECK(registry().execute(t.d, "mask_rect", {{"view_proj", t.viewProj}, {"x0", -1.0}, {"y0", -1.0}, {"x1", 1.0}, {"y1", 1.0},
                                                {"auto_mask", limit60}}).ok);
    size_t steep = 0;
    for (uint32_t v = 0; v < t.d.mesh.vertexCount(); ++v)
        if (glm::dot(t.d.mesh.normals[v], kUp) < 0.49f && t.d.mesh.maskAt(v) > 0.0f) ++steep;
    CHECK(steep == 0);
}

TEST(mask_rect_visible_surface_only_skips_what_is_covered) {
    const Counts off = rectangle({});
    const Counts on = rectangle({{"visible_only", true}});
    CHECK(off.covered > 0);
    CHECK(on.covered == 0);
    CHECK(on.masked > 0 && on.masked < off.masked);
    CHECK(on.facing > 0);
    const Counts mirrored = rectangle({{"visible_only", true}, {"symmetry", std::string("x")}});
    CHECK(mirrored.covered == 0);
}

TEST(mask_lasso_honours_back_faces_too) {
    Top t = loadTop();
    CHECK(registry().execute(t.d, "mask_lasso", {{"view_proj", t.viewProj}, {"points", std::string("-1 -1 1 -1 1 1 -1 1")},
                                                 {"auto_mask", kBackFaces}}).ok);
    size_t away = 0, masked = 0;
    for (uint32_t v = 0; v < t.d.mesh.vertexCount(); ++v) {
        masked += t.d.mesh.maskAt(v) > 0.0f;
        away += glm::dot(t.d.mesh.normals[v], kUp) <= 0.0f && t.d.mesh.maskAt(v) > 0.0f;
    }
    CHECK(masked > 0);
    CHECK(away == 0);
    CHECK(!registry().execute(t.d, "mask_lasso", {{"points", std::string("-1 -1 1 -1 1 1")}, {"auto_mask", std::string("{nope")}}).ok);
}
