// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Frame (F) fits what is SHOWN: hidden Parts and hidden triangles (Isolate, hide by mask or lasso) don't count, and the
// view is fitted to the sphere round the shown vertices, not to the bounds' diagonal (Discord, _wacom).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

using namespace sf;

namespace {

// Every vertex that the shown triangles of the visible Parts use, projected: the largest |ndc| (x scaled by the aspect's
// view, i.e. as the camera's projection makes it).
float largestNdc(const Document& doc, const Camera& cam) {
    const glm::mat4 vp = cam.projection() * cam.view();
    float worst = 0.0f;
    for (int i = 0; i < doc.partCount(); ++i) {
        if (!doc.parts[size_t(i)].visible) continue;
        const Mesh& m = doc.partMesh(i);
        for (size_t k = 0; k < m.triangles.size(); ++k) {
            if (m.triangleHidden(uint32_t(k))) continue;
            for (int c = 0; c < 3; ++c) {
                const glm::vec4 p = vp * doc.parts[size_t(i)].transform * glm::vec4(m.positions[m.triangles[k][c]], 1.0f);
                worst = std::max({worst, std::abs(p.x / p.w), std::abs(p.y / p.w)});
            }
        }
    }
    return worst;
}

} // namespace

TEST(frame_shown_invariant_sphere_leaves_out_hidden_triangles) {
    CommandRegistry reg;
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 4.0}}).ok);
    glm::vec3 c;
    float r;
    doc.shownSphere(-1, c, r);
    const AABB all = doc.partBounds(0);
    CHECK(r > 0.0f);
    CHECK(std::abs(r - glm::length(all.extent()) * 0.5f / std::sqrt(3.0f)) < 0.05f * r); // a sphere: radius, not the box diagonal

    // Hide the +X half: the ball holds the -X half only and is no bigger than the whole sphere's.
    Mesh& m = doc.mesh;
    std::vector<uint8_t>& hidden = m.ensureHidden();
    for (size_t k = 0; k < m.triangles.size(); ++k) {
        const glm::vec3 mid = (m.positions[m.triangles[k].x] + m.positions[m.triangles[k].y] + m.positions[m.triangles[k].z]) / 3.0f;
        hidden[k] = mid.x > 0.0f ? 1 : 0;
    }
    glm::vec3 c2;
    float r2;
    doc.shownSphere(-1, c2, r2);
    CHECK(r2 > 0.0f);
    CHECK(c2.x <= c.x + 0.05f * r); // (a hemisphere's smallest ball is the whole sphere's)
    CHECK(r2 < r * 1.02f); // (the box's middle would give 1.12 r)
    // Every shown vertex is inside it, none of the hidden-only ones were needed.
    for (size_t k = 0; k < m.triangles.size(); ++k)
        if (!hidden[k])
            for (int v = 0; v < 3; ++v) CHECK(glm::length(m.positions[m.triangles[k][v]] - c2) <= r2 * 1.0001f);
}

TEST(frame_shown_sphere_skips_hidden_parts_and_follows_the_transform) {
    CommandRegistry reg;
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("sphere")}, {"name", std::string("Far")}}).ok);
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("20,0,0")}}).ok);
    glm::vec3 both;
    float rBoth;
    doc.shownSphere(-1, both, rBoth);
    CHECK(rBoth > 9.0f); // both spheres, 20 apart
    doc.parts[size_t(doc.activePart)].visible = false;
    glm::vec3 one;
    float rOne;
    doc.shownSphere(-1, one, rOne);
    CHECK(rOne < 3.0f);
    CHECK(std::abs(one.x) < 1.0f);
    doc.parts[size_t(doc.activePart)].visible = true;
    doc.shownSphere(doc.activePart, one, rOne); // one Part
    CHECK(one.x > 19.0f); // beside the first, 20 further out
    CHECK(rOne < 1.0f);
    for (Part& p : doc.parts) p.visible = false;
    doc.shownSphere(-1, one, rOne);
    CHECK(rOne < 0.0f); // nothing shown
}

TEST(frame_shown_invariant_camera_sphere_fits_with_a_margin) {
    CommandRegistry reg;
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 5.0}}).ok);
    glm::vec3 c;
    float r;
    doc.shownSphere(-1, c, r);
    for (float aspect : {0.6f, 1.0f, 1.8f}) {
        Camera cam;
        cam.aspect = aspect;
        cam.frameSphere(c, r, glm::vec4(0, 0, 1, 1), 1.07f);
        const float worst = largestNdc(doc, cam);
        CHECK(worst <= 1.0f);   // all of it in view
        CHECK(worst >= 0.85f);  // and it fills it (a sphere: 1 / 1.07 and perspective's pull at the rim)
        Camera old;
        old.aspect = aspect;
        old.frame(doc.partBounds(0));
        CHECK(largestNdc(doc, old) < worst); // tighter than the box's diagonal
    }
}
