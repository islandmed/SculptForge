// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UV transfer over a Quad Remesh (core/UvTransfer.h, GH #246): a Part with a seamed UV map (two islands) comes
// through the Bridge, is remeshed, and goes back out: the UV map is still there, no face reads the island across
// a seam (UV error at the island borders), the seams are the old border (not a band of edges around it), marked
// seams are carried, and a quad stays one face.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Uv.h"
#include "core/UvTransfer.h"
#include "io/BridgeIO.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

// The lower hemisphere is island B (planar UVs in the upper right quarter), the rest island A (lower left): the
// equator is the seam. The UV of a point is a function of position and island, so any error is measurable.
glm::vec2 islandUv(const glm::vec3& p, bool upper) {
    const glm::vec2 q = glm::vec2(p.x, p.y) * 0.2f + glm::vec2(0.25f); // (0.05 .. 0.45, then 0.55 .. 0.95)
    return upper ? q : q + glm::vec2(0.5f);
}
bool upperIsland(const Mesh& m, uint32_t t) {
    const glm::uvec3 tv = m.triangles[t];
    return m.positions[tv.x].z + m.positions[tv.y].z + m.positions[tv.z].z >= 0.0f;
}

Mesh twoIslandSphere(int subdivisions) {
    Mesh m = makeIcosphere(subdivisions, 1.0f);
    m.uvs.resize(m.triangleCount() * 3);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const bool upper = upperIsland(m, t);
        for (int c = 0; c < 3; ++c) m.uvs[size_t(t) * 3 + size_t(c)] = islandUv(m.positions[m.triangles[t][c]], upper);
    }
    return m;
}

// Per triangle: which island its UVs are in (the box they lie in).
bool uvInUpper(const glm::vec2& uv) { return uv.x < 0.5f; }

struct Error {
    float worst = 0.0f;       // against the position-and-island function
    float worstBorder = 0.0f; // the same for corners within `border` of the equator
    size_t bleed = 0;         // faces with a corner in the wrong island's box, or halves of a quad in two islands
};
Error measure(const Mesh& m, float border) {
    Error e;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const bool upper = uvInUpper(m.uvs[size_t(t) * 3]);
        for (int c = 0; c < 3; ++c) {
            const glm::vec2 uv = m.uvs[size_t(t) * 3 + size_t(c)];
            if (uvInUpper(uv) != upper || uv.x > 1.0f || uv.y > 1.0f || uv.x < 0.0f || uv.y < 0.0f) ++e.bleed;
            const glm::vec3 p = m.positions[m.triangles[t][c]];
            const float d = glm::length(uv - islandUv(p, upper));
            e.worst = std::max(e.worst, d);
            if (std::abs(p.z) < border) e.worstBorder = std::max(e.worstBorder, d);
        }
        const uint32_t u = m.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && uvInUpper(m.uvs[size_t(u) * 3]) != upper) ++e.bleed;
    }
    return e;
}

size_t seamEdgeCount(const Mesh& m) {
    const UvTopology topo = buildUvTopology(m);
    size_t n = 0;
    for (uint32_t c = 0; c < topo.border.size(); ++c) {
        const uint32_t d = topo.twin[c];
        if (!topo.border[c] || d == kNoCorner || d < c) continue;
        const uint32_t u = m.quadPartnerAt(c / 3);
        if (u != Mesh::kNoQuad && u == d / 3) continue;
        ++n;
    }
    return n;
}

} // namespace

TEST(uv_transfer_through_the_bridge_and_quad_remesh_keeps_the_map_and_its_seams) {
    const Mesh source = twoIslandSphere(4);
    const UvTopology before = buildUvTopology(source);
    CHECK(before.islandCount == 2);
    const size_t seamBefore = seamEdgeCount(source);
    CHECK(seamBefore > 20);

    // Bridge in (what Blender sent: UVs per face corner), Quad Remesh, Bridge out.
    Mesh received;
    std::string err;
    CHECK(parseBridge(writeBridge(source, "Rounded"), received, err));
    CHECK(received.hasUvs());
    Document doc = makeDoc(received);
    CommandRegistry reg;
    const CommandResult r = reg.execute(doc, "qremesh", {{"target", 800.0}, {"adaptive", 0.5}, {"symmetry", std::string("x")}});
    CHECK(r.ok);
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.message.find("UV map kept") != std::string::npos);
    CHECK(doc.mesh.uvs.size() == doc.mesh.triangleCount() * 3);
    CHECK(doc.mesh.quadCount() > 100);

    Mesh back;
    CHECK(parseBridge(writeBridge(doc.mesh, "Rounded"), back, err));
    CHECK(back.hasUvs()); // (the active UV map goes back to Blender)
    CHECK(back.quadCount() > 100); // (a quad is not split into two triangles by a UV seam on its diagonal)

    // Island borders: no bleed, and the UV is within a fraction of a new edge of the exact value everywhere.
    const float edge = std::sqrt(4.0f * 3.14159f / 800.0f);
    const Error e = measure(doc.mesh, 2.0f * edge);
    std::printf("  UV error worst %.4f, at the border %.4f, bleed %zu (new edge %.3f); seams %zu -> %zu\n", e.worst,
                e.worstBorder, e.bleed, edge, seamBefore, seamEdgeCount(doc.mesh));
    CHECK(e.bleed == 0);
    CHECK(e.worst < 0.25f * edge);
    CHECK(e.worstBorder < 0.25f * edge);
    const UvTopology after = buildUvTopology(doc.mesh);
    CHECK(after.islandCount == 2);
    // The seam is the old border: its length, within the staircase of a coarser grid (never the 12x of a band).
    const size_t seamAfter = seamEdgeCount(doc.mesh);
    CHECK(seamAfter >= 10);
    CHECK(seamAfter <= 3 * 2 * 3.14159f / edge);
    // The same through the bridge.
    CHECK(buildUvTopology(back).islandCount == 2);
}

TEST(uv_transfer_follows_the_old_island_not_the_nearest_corner) {
    // A finer target than the source: every face still reads its own island's side of the seam.
    const Mesh source = twoIslandSphere(3);
    Mesh target = makeIcosphere(5, 1.0f);
    CHECK(transferUvs(source, target));
    const Error e = measure(target, 0.05f);
    CHECK(e.bleed == 0);
    CHECK(e.worst < 0.03f);
    CHECK(buildUvTopology(target).islandCount == 2);
}

TEST(uv_transfer_one_island_stays_one_island_and_marked_seams_are_carried) {
    Mesh source = makeIcosphere(3, 1.0f);
    source.uvs.resize(source.triangleCount() * 3);
    for (uint32_t t = 0; t < source.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) { // a smooth map of position: no UV borders
            const glm::vec3 p = source.positions[source.triangles[t][c]];
            source.uvs[size_t(t) * 3 + size_t(c)] = {0.5f + 0.2f * p.x, 0.5f + 0.3f * p.z};
        }
    Mesh plain = makeIcosphere(4, 1.0f);
    CHECK(transferUvs(source, plain));
    CHECK(buildUvTopology(plain).islandCount == 1);
    CHECK(plain.uvFlags.empty());

    // A marked seam (same UVs on both sides) along the equator: the target gets its two sides as flagged edges.
    source.uvFlags.assign(source.triangleCount() * 3, 0);
    const std::vector<uint32_t> twin = cornerTwins(source);
    for (uint32_t c = 0; c < twin.size(); ++c) { // the edges between the two hemispheres: a closed loop
        const uint32_t d = twin[c];
        if (d != kNoCorner && upperIsland(source, c / 3) != upperIsland(source, d / 3)) source.uvFlags[c] |= kUvSeam;
    }
    CHECK(buildUvTopology(source).islandCount == 2);
    Mesh marked = makeIcosphere(4, 1.0f);
    UvTransferStats st;
    CHECK(transferUvs(source, marked, &st));
    CHECK(st.islands == 2);
    CHECK(st.sourceIslands == 2);
    CHECK(!marked.uvFlags.empty());
    size_t flagged = 0;
    for (uint8_t f : marked.uvFlags) flagged += (f & kUvSeam) != 0;
    CHECK(flagged > 0);
}

TEST(uv_transfer_says_so_when_it_has_nothing_to_carry_or_cannot) {
    Mesh plain = makeIcosphere(2, 1.0f), target = makeIcosphere(3, 1.0f);
    CHECK(carryUvsNote(plain, target, true).empty()); // no UVs: nothing to say
    CHECK(!transferUvs(plain, target));
    Mesh bad = twoIslandSphere(2);
    bad.uvs.pop_back(); // not one UV per corner: can't be carried, and the Part is told
    const std::string note = carryUvsNote(bad, target, true);
    CHECK(note.find("could not be kept") != std::string::npos);
    CHECK(!target.hasUvs());
}
