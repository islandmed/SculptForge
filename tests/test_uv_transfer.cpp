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

namespace {

// GH #246 (0.15.0 retest): a short seam that ends inside an island. A cap (z > 0.8) is an island of its own (the
// "top seam"), and a slit runs down the front (x = 0, y < 0) from the cap's border to a tip at z = 0.5: the
// surface goes on round the tip, so the sides are one island, but its UVs split along the slit, the gap growing
// from nothing at the tip. UV = planar position, the right lip of the slit moved by the gap.
constexpr float kTip = 0.5f, kCap = 0.8f;
bool onSlit(const glm::vec3& p, float width) { return std::abs(p.x) < width && p.y < 0.0f && p.z > kTip - width && p.z <= kCap + width; }
glm::vec2 slitUv(const glm::vec3& p, bool rightLip, bool cap) {
    glm::vec2 uv = glm::vec2(p.x, p.y) * 0.2f + glm::vec2(0.25f);
    if (cap) return uv + glm::vec2(0.5f);
    if (rightLip) { // the right lip's shift fades out round the front, so only the slit splits
        const float phi = std::abs(std::atan2(p.x, -p.y));
        const float h = std::clamp((p.z - kTip) / (kCap - kTip), 0.0f, 1.0f);
        uv.x += 0.12f * h * std::max(0.0f, 1.0f - phi);
    }
    return uv;
}
Mesh slitSphere(int subdivisions) {
    Mesh m = makeIcosphere(subdivisions, 1.0f);
    m.uvs.resize(m.triangleCount() * 3);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 tv = m.triangles[t];
        const glm::vec3 centre = (m.positions[tv.x] + m.positions[tv.y] + m.positions[tv.z]) / 3.0f;
        for (int c = 0; c < 3; ++c) m.uvs[size_t(t) * 3 + size_t(c)] = slitUv(m.positions[tv[c]], centre.x > 0.0f, centre.z > kCap);
    }
    return m;
}

} // namespace

// What the slit's carry promises on `target` (faces about `edge` long, UVs from slitSphere): a chain of seam edges
// along the slit from the cap down towards its tip, no other UV split but the cap's border, no face over the gap,
// and every corner on the lip of its face.
void checkSlit(const Mesh& target, float edge) {
    const UvTopology topo = buildUvTopology(target);
    size_t slitSeams = 0, stray = 0;
    float slitReach = 0.0f;
    for (uint32_t c = 0; c < topo.border.size(); ++c) {
        const uint32_t d = topo.twin[c];
        if (!topo.border[c] || d == kNoCorner || d < c) continue;
        const glm::vec3 a = target.positions[target.triangles[c / 3][c % 3]], b = target.positions[target.triangles[cornerNext(c) / 3][cornerNext(c) % 3]];
        const bool capBorder = (a.z - kCap) * (b.z - kCap) <= 0.0f || (std::abs(a.z - kCap) < 2.0f * edge && std::abs(b.z - kCap) < 2.0f * edge);
        if (capBorder) continue;
        if (onSlit(a, 1.5f * edge) && onSlit(b, 1.5f * edge)) {
            ++slitSeams;
            slitReach = std::max(slitReach, std::max(a.z, b.z));
        } else ++stray;
    }
    std::printf("  slit seam edges %zu (slit %.2f long, new edge %.3f), stray UV splits %zu\n", slitSeams, kCap - kTip, edge, stray);
    CHECK(stray == 0); // no UV gap across a shared edge that is no seam
    // Every old seam chain has its match: the new chain follows the slit from the cap down to near its tip.
    CHECK(slitSeams >= size_t(0.6f * (kCap - kTip - 0.15f) / edge));
    CHECK(slitReach > kCap - 4.0f * edge);
    float lowest = 1.0f;
    for (uint32_t c = 0; c < topo.border.size(); ++c) {
        const uint32_t d = topo.twin[c];
        if (!topo.border[c] || d == kNoCorner) continue;
        const glm::vec3 a = target.positions[target.triangles[c / 3][c % 3]];
        if (onSlit(a, 1.5f * edge) && a.z < kCap - 2.0f * edge) lowest = std::min(lowest, a.z);
    }
    CHECK(lowest < kTip + 0.25f);

    // No face smears across the gap: a face's UVs span about its own size (the gap is 0.12 at the top).
    float worstSpan = 0.0f;
    for (uint32_t t = 0; t < target.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c)
            worstSpan = std::max(worstSpan, glm::length(target.uvs[size_t(t) * 3 + size_t((c + 1) % 3)] - target.uvs[size_t(t) * 3 + size_t(c)]));
    std::printf("  longest UV edge %.4f (new edge %.3f, UV scale 0.2)\n", worstSpan, edge);
    CHECK(worstSpan < 0.45f * edge + 0.01f); // (UV scale 0.2 plus the gap's ramp make 0.027; a face over the full gap would span 0.12)

    // Away from the slit and the cap, the UV is the analytic value of the lip the face is on.
    float worst = 0.0f;
    for (uint32_t t = 0; t < target.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = target.positions[target.triangles[t][c]];
            if (p.z > kCap - 3.0f * edge && p.z < kCap + 3.0f * edge) continue;
            if (onSlit(p, 3.0f * edge)) continue;
            const glm::uvec3 tv = target.triangles[t];
            const glm::vec3 mid = (target.positions[tv.x] + target.positions[tv.y] + target.positions[tv.z]) / 3.0f;
            worst = std::max(worst, glm::length(target.uvs[size_t(t) * 3 + size_t(c)] - slitUv(p, mid.x > 0.0f, mid.z > kCap)));
        }
    CHECK(worst < 0.3f * edge * 0.2f + 0.01f);
}

TEST(uv_transfer_keeps_a_short_seam_that_ends_inside_an_island) {
    const Mesh source = slitSphere(4);
    const UvTopology before = buildUvTopology(source);
    CHECK(before.islandCount == 2); // (the sides and the cap: the slit does not split the sides)
    Mesh target = makeIcosphere(4, 1.0f); // another tessellation, rotated so no vertex sits on the slit
    for (glm::vec3& p : target.positions) p = glm::vec3(p.x * 0.99f + p.y * 0.14f, p.y * 0.99f - p.x * 0.14f, p.z);
    for (glm::vec3& p : target.positions) p = glm::normalize(p);
    CHECK(transferUvs(source, target));
    checkSlit(target, std::sqrt(4.0f * 3.14159f / float(target.triangleCount()) * 2.0f)); // (about)
}

TEST(quad_remesh_keeps_a_short_seam_that_ends_inside_an_island) {
    Document doc = makeDoc(slitSphere(4));
    CommandRegistry reg;
    const CommandResult r = reg.execute(doc, "qremesh", {{"target", 1500.0}, {"adaptive", 0.5}, {"symmetry", std::string("x")}});
    CHECK(r.ok);
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.message.find("UV map kept") != std::string::npos);
    CHECK(doc.mesh.quadCount() > 100);
    checkSlit(doc.mesh, std::sqrt(4.0f * 3.14159f / float(doc.mesh.quadCount() ? doc.mesh.quadCount() : 1)));
}

namespace {

// GH #246 (0.15.2 retest): the member's model, a bevelled cube of 15 x 15 quads a side (3 big cells across the flat
// part, 6 fine rings in each bevel), UV-unwrapped with seams: the flat top is a cap island of its own (its border, 12
// edges, is the "top seam"), and a slit of 3 edges runs down the +Y side's flat part along the grid line x = 0.64, big
// triangles on its left and thin slivers of the bevel on its right, both ends free inside the island (the surface goes on
// round them, so the sides stay one island). The UV map splits along the slit, the gap largest in the middle.
constexpr float kHalfBox = 0.8f, kBevel = 0.16f, kLine = kHalfBox - kBevel; // 0.64: flat part |c| <= kLine
float boxLine(int k) { // the k-th grid line (0..15) of one axis: 6 fine rings, 3 big cells, 6 fine rings
    if (k <= 6) return -kHalfBox + float(k) * kBevel / 6.0f;
    if (k <= 9) return -kLine + float(k - 6) * (2.0f * kLine / 3.0f);
    return kLine + float(k - 9) * kBevel / 6.0f;
}
float boxIndexOf(float c) { return std::round((c + kHalfBox) / (2.0f * kHalfBox / 15.0f)); }

struct SlitBox {
    Mesh mesh;
    std::vector<glm::vec3> grid; // per vertex: its place on the unrounded box
    std::vector<uint32_t> chain; // the slit's vertices, bottom to top
    float length = 0.0f;         // of the chain
};

bool onChainGrid(const glm::vec3& q) { return std::abs(q.x - kLine) < 1e-4f && std::abs(q.y - kHalfBox) < 1e-4f && std::abs(q.z) <= kLine + 1e-4f; }
bool inCap(const glm::vec3& q) { return std::abs(q.z - kHalfBox) < 1e-4f && std::abs(q.x) <= kLine + 1e-4f && std::abs(q.y) <= kLine + 1e-4f; }

glm::vec2 boxUv(const glm::vec3& p, const glm::vec3& q, bool right, bool cap, bool second) {
    if (cap) return glm::vec2(p.x, p.y) * 0.2f + glm::vec2(1.5f, 0.5f);
    const float theta = std::acos(std::clamp(-p.z / glm::length(p), -1.0f, 1.0f));
    const glm::vec2 dir = glm::length(glm::vec2(p.x, p.y)) > 1e-6f ? glm::normalize(glm::vec2(p.x, p.y)) : glm::vec2(0.0f);
    glm::vec2 uv = dir * (0.15f * theta) + glm::vec2(0.5f);
    if (second) uv = glm::vec2(uv.y, uv.x * 0.8f + 0.1f * std::sin(6.0f * uv.y));
    if (right) { // the right lip moves by the gap: biggest mid-slit, to nothing at both ends, fading out to the right
        const float along = std::sin(3.14159265f * std::clamp((p.z + kLine) / (2.0f * kLine), 0.0f, 1.0f));
        const float across = std::max(0.0f, 1.0f - (p.x - kLine) / 0.5f);
        const float up = std::clamp((q.y - 0.3f) / 0.3f, 0.0f, 1.0f);
        uv.x += 0.12f * along * across * up;
    }
    return uv;
}

SlitBox slitBox(bool second, bool marked) {
    SlitBox b;
    b.mesh = makeCube(15, 2.0f * kHalfBox);
    Mesh& m = b.mesh;
    b.grid = m.positions;
    for (size_t v = 0; v < m.positions.size(); ++v) {
        glm::vec3 q = m.positions[v];
        for (int a = 0; a < 3; ++a) q[a] = boxLine(int(boxIndexOf(q[a])));
        b.grid[v] = q;
        const glm::vec3 inner = glm::clamp(q, glm::vec3(-kLine), glm::vec3(kLine));
        m.positions[v] = inner + kBevel * glm::normalize(q - inner);
    }
    const size_t tn = m.triangleCount();
    m.uvs.resize(tn * 3);
    for (uint32_t t = 0; t < tn; ++t) {
        const glm::uvec3 tv = m.triangles[t];
        const bool cap = inCap(b.grid[tv.x]) && inCap(b.grid[tv.y]) && inCap(b.grid[tv.z]);
        const float xmax = std::max({b.grid[tv.x].x, b.grid[tv.y].x, b.grid[tv.z].x});
        const bool right = xmax > kLine + 1e-4f; // (every triangle of the slit's right lip has a vertex right of x = 0.64)
        for (int c = 0; c < 3; ++c) m.uvs[size_t(t) * 3 + size_t(c)] = boxUv(m.positions[tv[c]], b.grid[tv[c]], right, cap, second);
    }
    if (marked) { // (Blender sends its seam marks along with the UVs: the UV borders)
        m.uvFlags.assign(tn * 3, 0);
        const UvTopology topo = buildUvTopology(m);
        for (uint32_t c = 0; c < tn * 3; ++c)
            if (topo.border[c] && topo.twin[c] != kNoCorner) m.uvFlags[c] |= kUvSeam;
    }
    for (uint32_t v = 0; v < m.positions.size(); ++v)
        if (onChainGrid(b.grid[v])) b.chain.push_back(v);
    std::sort(b.chain.begin(), b.chain.end(), [&](uint32_t x, uint32_t y) { return b.grid[x].z < b.grid[y].z; });
    for (size_t i = 1; i < b.chain.size(); ++i) b.length += glm::length(m.positions[b.chain[i]] - m.positions[b.chain[i - 1]]);
    return b;
}

float distToSegment(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b) {
    const glm::vec3 d = b - a;
    const float l2 = glm::dot(d, d);
    const float t = l2 > 0.0f ? std::clamp(glm::dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
    return glm::length(p - (a + t * d));
}

struct SlitCarry {
    size_t seamEdges = 0, stray = 0, branchVerts = 0, spurs = 0;
    float covered = 0.0f; // of the source chain's length, within reach of a carried seam edge
};
// What the carried slit looks like on `target` (faces about `edge` long): seam edges (UV splits and marked ones, no quad's
// diagonal) near the slit vs elsewhere (the cap's border is the other seam), how much of the slit's length they cover,
// and the shape of the chain: a vertex with 3 or more seam edges is a branch; a chain end that is not the slit's own two
// ends (within 2.5 edges) is a spur.
SlitCarry measureSlit(const SlitBox& src, const Mesh& target, float edge) {
    SlitCarry r;
    const UvTopology topo = buildUvTopology(target);
    const std::vector<uint32_t> twin = cornerTwins(target);
    std::vector<std::pair<glm::vec3, glm::vec3>> segs; // carried seam edges that are near the slit
    std::vector<uint32_t> seamDegree(target.positions.size(), 0);
    const glm::vec3 low = src.mesh.positions[src.chain.front()], high = src.mesh.positions[src.chain.back()];
    const auto nearChain = [&](const glm::vec3& p, float tol) {
        for (size_t i = 1; i < src.chain.size(); ++i)
            if (distToSegment(p, src.mesh.positions[src.chain[i - 1]], src.mesh.positions[src.chain[i]]) <= tol) return true;
        return false;
    };
    const auto flagged = [&](uint32_t c) { return target.uvFlags.size() == target.triangleCount() * 3 && (target.uvFlags[c] & kUvSeam); };
    for (uint32_t c = 0; c < topo.border.size(); ++c) {
        const uint32_t d = twin[c];
        if (d == kNoCorner || d < c) continue;
        const uint32_t u = target.quadPartnerAt(c / 3);
        if (u != Mesh::kNoQuad && u == d / 3) continue;
        if (!topo.border[c] && !flagged(c) && !flagged(d)) continue;
        const uint32_t va = target.triangles[c / 3][c % 3], vb = target.triangles[cornerNext(c) / 3][cornerNext(c) % 3];
        const glm::vec3 a = target.positions[va], b = target.positions[vb], mid = (a + b) * 0.5f;
        // the cap's border: on the top plane, at the flat part's edge (x or y = +-0.64)
        const float rim = std::abs(std::max(std::abs(mid.x), std::abs(mid.y)) - kLine);
        if (mid.z > kHalfBox - 0.03f && rim < 0.75f * edge) continue;
        ++seamDegree[va], ++seamDegree[vb];
        if (nearChain(mid, 1.0f * edge)) segs.push_back({a, b});
        else ++r.stray;
    }
    r.seamEdges = segs.size();
    float covered = 0.0f;
    for (size_t i = 1; i < src.chain.size(); ++i) {
        const glm::vec3 a = src.mesh.positions[src.chain[i - 1]], b = src.mesh.positions[src.chain[i]];
        const int steps = std::max(1, int(std::ceil(glm::length(b - a) / (0.25f * edge))));
        for (int s = 0; s < steps; ++s) {
            const glm::vec3 p = a + (b - a) * ((float(s) + 0.5f) / float(steps));
            for (const auto& sg : segs)
                if (distToSegment(p, sg.first, sg.second) <= 0.75f * edge) {
                    covered += glm::length(b - a) / float(steps);
                    break;
                }
        }
    }
    r.covered = covered / std::max(src.length, 1e-6f);
    for (uint32_t v = 0; v < seamDegree.size(); ++v) {
        const glm::vec3 p = target.positions[v];
        if (seamDegree[v] >= 3) ++r.branchVerts;
        if (seamDegree[v] == 1 && glm::length(p - low) > 2.5f * edge && glm::length(p - high) > 2.5f * edge) ++r.spurs;
    }
    return r;
}

void checkSlitCarried(const SlitBox& src, const Mesh& target, float edge, const char* what, bool second) {
    const SlitCarry r = measureSlit(src, target, edge);
    std::printf("  %s: slit %.2f long, new edge %.3f; carried seam edges %zu cover %.1f%%, stray %zu, branch vertices %zu, spurs %zu\n", what,
                src.length, edge, r.seamEdges, 100.0f * r.covered, r.stray, r.branchVerts, r.spurs);
    CHECK(r.covered >= 0.95f);
    CHECK(r.stray == 0);
    CHECK(r.branchVerts == 0);
    CHECK(r.spurs == 0);
    // Along the middle of the slit (the gap is 0.07 or more) every corner next to it has the UV of its own lip (the face's
    // side) as the UV map gives it, give or take the way a corner beyond the slit is held on the edge: never a gap off.
    float worst = 0.0f;
    for (uint32_t t = 0; t < target.triangleCount(); ++t) {
        const glm::uvec3 tv = target.triangles[t];
        const glm::vec3 mid = (target.positions[tv.x] + target.positions[tv.y] + target.positions[tv.z]) / 3.0f;
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = target.positions[tv[c]];
            if (p.y < kHalfBox - 0.002f || std::abs(p.z) > 0.38f || std::abs(p.x - kLine) > 3.0f * edge) continue;
            const glm::vec2 uv = target.uvs[size_t(t) * 3 + size_t(c)];
            const glm::vec3 q(p.x, kHalfBox, p.z);
            float err = glm::length(uv - boxUv(p, q, mid.x > kLine, false, second));
            if (std::abs(mid.x - kLine) < 0.2f * edge) err = std::min(err, glm::length(uv - boxUv(p, q, mid.x <= kLine, false, second))); // (a face on the slit's line: either lip)
            worst = std::max(worst, err);
        }
    }
    std::printf("    UV next to the slit: worst %.4f (a corner on the wrong lip is off by the gap, 0.07 or more here)\n", worst);
    CHECK(worst < 0.035f);
}

} // namespace

TEST(quad_remesh_carries_the_whole_slit_of_a_bevelled_cube) {
    struct Run {
        bool second, marked;
        double target;
        const char* symmetry;
    };
    // The member's settings (5000 faces, plain or marked seams, a second UV map) and other sizes and the mirrored remesh.
    const Run runs[] = {{false, false, 5000, ""}, {true, false, 5000, ""}, {false, true, 5000, ""}, {true, true, 5000, ""},
                        {false, false, 1500, ""}, {false, false, 12000, ""}, {true, true, 5000, "x"}, {false, false, 5000, "z"}};
    for (const Run& run : runs) {
        const SlitBox src = slitBox(run.second, run.marked);
        CHECK(buildUvTopology(src.mesh).islandCount == 2); // the cap and the rest (the slit does not split the rest)
        Document doc = makeDoc(src.mesh);
        CommandRegistry reg;
        Args args = {{"target", run.target}, {"adaptive", 0.5}};
        if (*run.symmetry) args["symmetry"] = std::string(run.symmetry);
        const CommandResult r = reg.execute(doc, "qremesh", args);
        CHECK(r.ok);
        CHECK(r.message.find("UV map kept") != std::string::npos);
        const float edge = std::sqrt(6.0f * 1.6f * 1.6f / float(std::max<size_t>(doc.mesh.quadCount(), 1)));
        char what[96];
        std::snprintf(what, sizeof what, "%.0f faces%s%s%s%s", run.target, run.second ? ", second map" : "", run.marked ? ", marked" : "",
                      *run.symmetry ? ", symmetry " : "", run.symmetry);
        checkSlitCarried(src, doc.mesh, edge, what, run.second);
    }
}
