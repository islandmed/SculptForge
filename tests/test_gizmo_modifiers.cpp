// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Transform gizmo's scale-ball modifiers and Mirror twins (wacom on Discord), as geometric promises on a dense curved
// mesh (tests/GeomInvariants.h): Ctrl+drag Scale clips flat (nothing passes the plane, nothing short of it moves), Ctrl+Shift
// inflates (straight out along the normals, masked stays), Alt+drag scales from the opposite side (that side stays put), and
// a Mirror twin takes the mirrored transform. Each one undoes bit for bit.
#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/MeshTransform.h"
#include "core/Project.h"
#include "core/UndoBatch.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstring>

using namespace sf;

namespace {

template <class V> bool sameBits(const std::vector<V>& a, const std::vector<V>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(V)) == 0);
}

bool near(const glm::vec3& a, const glm::vec3& b, float eps) { return glm::length(a - b) <= eps; }

// A clip as the gizmo runs it (App::gizmoScaleEdit): points past the plane dot(a, p) = d land on it.
glm::vec3 clipTo(const glm::vec3& p, const glm::vec3& a, float d) {
    const float over = glm::dot(a, p) - d;
    return over > 0.0f ? p - a * over : p;
}

} // namespace

TEST(gizmo_clip_flattens_past_the_plane_only) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    const std::vector<glm::vec3> before = m.positions;
    const glm::vec3 a = glm::normalize(glm::vec3(1.0f, 0.3f, 0.0f)); // (a turned gizmo axis: not a world one)
    const glm::vec2 e = extentAlong(m, {}, glm::mat4(1.0f), a);
    CHECK(std::abs(e.x + 1.0f) < 1e-3f && std::abs(e.y - 1.0f) < 1e-3f); // (a unit sphere reaches 1 every way)
    const float plane = 0.4f;
    TransformSession s;
    CHECK(s.begin(m, {}, Symmetry{false, false, false}, glm::vec3(0.0f)));
    for (float dd : {0.9f, 0.2f, plane}) // (a drag goes back and forth: each frame starts from the press)
        s.applyDisplace(m, [&](const glm::vec3& p, const glm::vec3&) { return clipTo(p, a, dd); });
    float past = 0.0f;
    size_t shortMoved = 0, clipped = 0;
    for (size_t v = 0; v < before.size(); ++v) {
        past = std::max(past, glm::dot(a, m.positions[v]) - plane);
        if (glm::dot(a, before[v]) <= plane) shortMoved += m.positions[v] != before[v];
        else clipped += 1;
        // A clipped point moves along the axis only: straight onto the plane, never sideways.
        const glm::vec3 moved = m.positions[v] - before[v];
        if (glm::length(moved) > 0.0f) CHECK(glm::length(moved - a * glm::dot(a, moved)) < 1e-5f);
    }
    std::printf("  clip: %zu clipped, past the plane by %.2e, %zu short of it moved\n", clipped, double(past), shortMoved);
    CHECK(past <= 1e-5f);
    CHECK(shortMoved == 0);
    CHECK(clipped > 0);
    CHECK(geom::nonFinite(m) == 0);
    UndoRecord r = s.finish(m, d.partBvh(0), "Gizmo Clip");
    CHECK(!r.empty() && !r.transformOp);
    d.partUndo(0).push(std::move(r));
    CHECK(undoOnce(d));
    CHECK(sameBits(m.positions, before));
}

TEST(gizmo_clip_keeps_masked_and_layers) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    m.ensureMask();
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.0f ? 1.0f : 0.0f; // the top half masked
    const std::vector<glm::vec3> before = m.positions;
    TransformSession s;
    CHECK(s.begin(m, transformWeights(m, true, 0.0f), Symmetry{true, false, false}, glm::vec3(0.0f)));
    s.applyDisplace(m, [](const glm::vec3& p, const glm::vec3&) { return clipTo(p, glm::vec3(1, 0, 0), 0.0f); });
    size_t maskedMoved = 0, past = 0;
    for (size_t v = 0; v < before.size(); ++v) {
        if (m.mask[v] >= 1.0f) maskedMoved += m.positions[v] != before[v];
        else past += m.positions[v].x > 1e-6f;
    }
    CHECK(maskedMoved == 0); // (symmetry on: the clip is its own, it doesn't mirror to the other side)
    CHECK(past == 0);
    s.cancel(m, d.partBvh(0));
    CHECK(sameBits(m.positions, before));
}

TEST(gizmo_inflate_moves_along_normals_only) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    m.ensureMask();
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].z < -0.5f ? 1.0f : 0.0f;
    const std::vector<glm::vec3> before = m.positions, normals = m.normals;
    const float amount = 0.02f;
    TransformSession s;
    CHECK(s.begin(m, transformWeights(m, true, 0.0f), Symmetry{false, false, false}, glm::vec3(0.0f)));
    s.applyDisplace(m, [&](const glm::vec3& p, const glm::vec3& n) { return p + n * amount; });
    float worst = 0.0f;
    size_t maskedMoved = 0;
    for (size_t v = 0; v < before.size(); ++v) {
        if (m.mask[v] >= 1.0f) {
            maskedMoved += m.positions[v] != before[v];
            continue;
        }
        worst = std::max(worst, glm::length(m.positions[v] - (before[v] + normals[v] * amount)));
    }
    std::printf("  inflate: off the normal line by %.2e, masked moved %zu\n", double(worst), maskedMoved);
    CHECK(worst < 1e-6f);
    CHECK(maskedMoved == 0);
    CHECK(geom::maxSink(before, m, normals) <= 1e-6f); // build only: nothing goes in
    CHECK(geom::nonFinite(m) == 0);
    UndoRecord r = s.finish(m, d.partBvh(0), "Gizmo Inflate");
    d.partUndo(0).push(std::move(r));
    CHECK(undoOnce(d));
    CHECK(sameBits(m.positions, before));
}

TEST(gizmo_one_side_scale_keeps_the_far_side) {
    Document d = geom::denseSphere();
    Mesh& m = d.partMesh(0);
    const glm::vec3 a = glm::normalize(glm::vec3(0.2f, 1.0f, 0.1f));
    const glm::vec2 e0 = extentAlong(m, {}, glm::mat4(1.0f), a);
    // As App::gizmoDragTo builds it: the pivot slides along the axis to the far end of what moves.
    MeshTransform t;
    t.frame = glm::mat3(glm::normalize(glm::cross(a, glm::vec3(0, 0, 1))), a, glm::vec3(0.0f));
    t.frame[2] = glm::cross(t.frame[0], t.frame[1]);
    t.pivot = a * e0.x;
    t.scale = glm::vec3(1.0f, 1.6f, 1.0f);
    TransformSession s;
    CHECK(s.begin(m, {}, Symmetry{false, false, false}, t.pivot));
    s.apply(m, t);
    const glm::vec2 e1 = extentAlong(m, {}, glm::mat4(1.0f), a);
    std::printf("  one side: far end %.5f -> %.5f, near end %.5f -> %.5f\n", double(e0.x), double(e1.x), double(e0.y), double(e1.y));
    CHECK(std::abs(e1.x - e0.x) < 1e-5f);
    CHECK(std::abs(e1.y - (e0.x + 1.6f * (e0.y - e0.x))) < 1e-4f);
    s.cancel(m, d.partBvh(0));
}

TEST(gizmo_extent_along_follows_the_part_placement) {
    Mesh m = makeIcosphere(3);
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(5, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(2.0f));
    const glm::vec2 e = extentAlong(m, {}, place, glm::vec3(1, 0, 0));
    CHECK(std::abs(e.x - 3.0f) < 1e-4f && std::abs(e.y - 7.0f) < 1e-4f);
    std::vector<float> none(m.vertexCount(), 0.0f);
    CHECK(extentAlong(m, none, place, glm::vec3(1, 0, 0)) == glm::vec2(0.0f));
}

TEST(gizmo_mirrored_transform_is_the_mirror_image) {
    MeshTransform t;
    t.pivot = glm::vec3(0.7f, -0.2f, 0.3f);
    t.frame = glm::mat3_cast(glm::angleAxis(0.6f, glm::normalize(glm::vec3(1, 2, 3))));
    t.translate = glm::vec3(0.3f, 0.1f, -0.4f);
    t.rotate = glm::angleAxis(0.9f, glm::normalize(glm::vec3(-1, 0.5f, 2)));
    t.scale = glm::vec3(1.3f, 0.8f, 1.1f);
    const glm::vec3 pts[] = {{0, 0, 0}, {1, 2, 3}, {-0.5f, 0.25f, 4}, {2, -1, -1}};
    for (int axis = 0; axis < 3; ++axis) {
        const MeshTransform m = mirroredTransform(t, axis);
        CHECK(glm::determinant(m.frame) > 0.99f);
        for (const glm::vec3& p : pts) {
            glm::vec3 rp = p;
            rp[axis] = -rp[axis];
            glm::vec3 want = t.apply(p);
            want[axis] = -want[axis];
            CHECK(near(m.apply(rp), want, 1e-4f)); // M t M
        }
        const MeshTransform back = mirroredTransform(m, axis); // twice is the transform again
        for (const glm::vec3& p : pts) CHECK(near(back.apply(p), t.apply(p), 1e-4f));
    }
}

// Two Parts with their own meshes (a left and a right ear): linked by name only, saved in the project, unlinked by clear.
TEST(gizmo_mirror_twin_link_saves_and_unlinks) {
    CommandRegistry reg;
    Document doc;
    doc.setMesh(makeIcosphere(2), "Ear L");
    Mesh right = makeIcosphere(2);
    for (glm::vec3& p : right.positions) p.x += 3.0f;
    doc.addPart(std::move(right), "Ear R");
    doc.addPart(makeIcosphere(1), "Head");
    CHECK(doc.twinPartner(0) < 0 && doc.twinPartner(1) < 0); // never guessed
    doc.selectPart(0);
    CHECK(!reg.execute(doc, "part_twin", {{"with", std::string("Ear L")}}).ok); // not with itself
    CHECK(!reg.execute(doc, "part_twin", {{"with", std::string("Nope")}}).ok);
    CHECK(reg.execute(doc, "part_twin", {{"with", std::string("Ear R")}, {"axis", std::string("x")}}).ok);
    CHECK(doc.twinPartner(0) == 1 && doc.twinPartner(1) == 0 && doc.twinPartner(2) < 0);
    // Relinking one end lets go of its old partner.
    doc.selectPart(2);
    CHECK(reg.execute(doc, "part_twin", {{"with", std::string("Ear R")}, {"axis", std::string("y")}}).ok);
    CHECK(doc.twinPartner(0) < 0 && doc.twinPartner(1) == 2 && doc.parts[1].twinAxis == 1);
    doc.selectPart(0);
    CHECK(reg.execute(doc, "part_twin", {{"with", std::string("Ear R")}}).ok);
    const std::string path = tempPath("sf_mirror_twin.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3 && back.twinPartner(0) == 1 && back.twinPartner(1) == 0 && back.parts[0].twinAxis == 0);
    CHECK(back.twinPartner(2) < 0);
    back.selectPart(1);
    CHECK(reg.execute(back, "part_twin", {{"clear", true}}).ok);
    CHECK(back.twinPartner(0) < 0 && back.twinPartner(1) < 0);
    // A deleted twin is no twin.
    doc.selectPart(1);
    CHECK(reg.execute(doc, "part_delete").ok);
    CHECK(doc.twinPartner(0) < 0);
}
