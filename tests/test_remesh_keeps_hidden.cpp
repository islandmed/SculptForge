// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// #244: a remesh (Voxel, Quad, Remesh after each stroke) keeps what is hidden hidden, and the mask and face groups with it.
// A dense cube with its upper half hidden (Hide Outside on the lower part): after the remesh every triangle on the upper
// side is still hidden and every one on the lower side is shown (within a voxel of the border).
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

glm::vec3 centre(const Mesh& m, uint32_t t) {
    const glm::uvec3 a = m.triangles[t];
    return (m.positions[a.x] + m.positions[a.y] + m.positions[a.z]) / 3.0f;
}

// The upper half (y > 0) hidden, and the mask and two face groups split the same way across x.
Mesh hiddenHalfCube() {
    Mesh m = makeCube(48, 2.0f);
    m.ensureHidden();
    m.ensureMask();
    std::vector<uint32_t>& groups = m.ensureFaceGroups(0u);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::vec3 c = centre(m, t);
        m.hidden[t] = c.y > 0.0f ? 1 : 0;
        groups[t] = c.x > 0.0f ? 2u : 1u;
    }
    for (uint32_t v = 0; v < m.positions.size(); ++v) m.mask[v] = m.positions[v].z > 0.5f ? 1.0f : 0.0f;
    return m;
}

struct Split {
    size_t shownAbove = 0, hiddenBelow = 0, hiddenAbove = 0, shownBelow = 0;
};

// Triangles clear of the border (|y| > margin) that are on the wrong side of the hide.
Split count(const Mesh& m, float margin) {
    Split s;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const float y = centre(m, t).y;
        const bool hid = m.triangleHidden(t);
        if (y > margin) (hid ? s.hiddenAbove : s.shownAbove)++;
        else if (y < -margin) (hid ? s.hiddenBelow : s.shownBelow)++;
    }
    return s;
}

} // namespace

TEST(remesh_voxel_invariant_keeps_hidden_faces) {
    const Mesh src = hiddenHalfCube();
    const Mesh out = voxelRemesh(src, 96);
    CHECK(out.triangleCount() > 0);
    CHECK(out.hasHidden());
    CHECK(out.hidden.size() == out.triangleCount());
    const Split s = count(out, 0.06f); // (a voxel is about 2/96)
    std::printf("  voxel: hidden above %zu, shown above %zu, hidden below %zu, shown below %zu\n", s.hiddenAbove, s.shownAbove,
                s.hiddenBelow, s.shownBelow);
    CHECK(s.hiddenAbove > 1000 && s.shownBelow > 1000);
    CHECK(s.shownAbove == 0);
    CHECK(s.hiddenBelow == 0);
}

TEST(remesh_voxel_invariant_sparse_path_keeps_hidden_faces) {
    setVoxelSparseAbove(32); // (the brick grid, as the high resolutions)
    const Mesh out = voxelRemesh(hiddenHalfCube(), 64);
    setVoxelSparseAbove(512);
    const Split s = count(out, 0.08f);
    CHECK(s.hiddenAbove > 500 && s.shownBelow > 500);
    CHECK(s.shownAbove == 0 && s.hiddenBelow == 0);
}

TEST(remesh_voxel_invariant_keeps_mask_and_groups_with_hidden) {
    const Mesh src = hiddenHalfCube();
    const Mesh out = voxelRemesh(src, 96, nullptr, {}, false, true);
    CHECK(out.hasMask() && out.hasFaceGroups() && out.hasHidden());
    size_t maskedWrong = 0, groupWrong = 0, checked = 0;
    for (uint32_t v = 0; v < out.positions.size(); ++v) {
        const float z = out.positions[v].z;
        if (z > 0.9f) maskedWrong += out.mask[v] < 0.99f;
        if (z < 0.1f) maskedWrong += out.mask[v] > 0.01f;
    }
    for (uint32_t t = 0; t < out.triangleCount(); ++t) {
        const float x = centre(out, t).x;
        if (std::abs(x) < 0.06f) continue;
        ++checked;
        groupWrong += out.facegroups[t] != (x > 0.0f ? 2u : 1u);
    }
    CHECK(maskedWrong == 0);
    CHECK(checked > 1000 && groupWrong == 0);
}

TEST(remesh_voxel_invariant_no_hidden_stays_without_hidden) {
    Mesh m = makeCube(16, 2.0f);
    const Mesh out = voxelRemesh(m, 48);
    CHECK(!out.hasHidden());
}

TEST(remesh_quad_invariant_keeps_hidden_faces) {
    const Mesh src = hiddenHalfCube();
    QRemeshOptions o;
    o.targetQuads = 6000;
    Mesh out;
    std::string error;
    CHECK(qremesh(src, o, out, error, {}));
    CHECK(error.empty());
    CHECK(out.hasHidden() && out.hidden.size() == out.triangleCount());
    const Split s = count(out, 0.15f);
    std::printf("  quad: hidden above %zu, shown above %zu, hidden below %zu, shown below %zu\n", s.hiddenAbove, s.shownAbove,
                s.hiddenBelow, s.shownBelow);
    CHECK(s.hiddenAbove > 500 && s.shownBelow > 500);
    CHECK(s.shownAbove == 0 && s.hiddenBelow == 0);
    // A quad hides or shows as one.
    for (uint32_t t = 0; t < out.triangleCount(); ++t) {
        const uint32_t u = t < out.quadPartners.size() ? out.quadPartners[t] : Mesh::kNoQuad;
        if (u < out.triangleCount()) CHECK(out.hidden[t] == out.hidden[u]);
    }
}

TEST(remesh_voxel_invariant_keep_masked_keeps_hidden_faces) {
    CommandRegistry reg;
    Document doc = makeDoc(hiddenHalfCube());
    const CommandResult r = reg.execute(doc, "remesh", {{"resolution", 96.0}, {"keep_masked", true}});
    CHECK(r.ok);
    CHECK(doc.mesh.hasHidden() && doc.mesh.hidden.size() == doc.mesh.triangleCount());
    const Split s = count(doc.mesh, 0.1f);
    CHECK(s.hiddenAbove > 500 && s.shownBelow > 500);
    CHECK(s.shownAbove == 0 && s.hiddenBelow == 0);
    doc.undo.undo(doc.mesh, doc.bvh); // as undo does: the hide comes back with the old mesh
    CHECK(doc.mesh.hasHidden());
}
