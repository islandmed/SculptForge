// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Voxel Remesh of Parts that were merged down while their shells overlapped (a shoulder piece pushed into a chest, a duplicate
// moved a little): one Part holding several closed shells that cross each other. The remesh must treat the union of their
// volumes as the solid: one watertight surface, no pepper (loose bits, pits) and no holes along the crossings, with Keep Face
// Groups on or off. The meshes here are our own synthetic spheres and boxes.
#include "TestHarness.h"

#include "core/Mesh.h"
#include "core/Primitives.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numeric>
#include <string>
#include <vector>

using namespace sf;

#define CHECK_MSG(cond, msg)                                                       \
    do {                                                                           \
        const bool ok_ = (cond);                                                   \
        CHECK(ok_);                                                                \
        if (!ok_) std::printf("    %s\n", std::string(msg).c_str());             \
    } while (0)

namespace {

constexpr double kPi = 3.14159265358979323846;

// Appends `b` to `a` as another shell of the same Part, its triangles in face group `group`.
void addShell(Mesh& a, const Mesh& b, uint32_t group) {
    const uint32_t base = uint32_t(a.positions.size());
    std::vector<uint32_t>& g = a.ensureFaceGroups(0u); // (before the new triangles: it sizes to the triangles it finds)
    g.resize(a.triangles.size() + b.triangles.size(), group);
    for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(base));
    a.positions.insert(a.positions.end(), b.positions.begin(), b.positions.end());
}

Mesh moved(Mesh m, const glm::vec3& by, const glm::vec3& scale = glm::vec3(1.0f)) {
    for (glm::vec3& p : m.positions) p = p * scale + by;
    return m;
}

// Triangles of the box lo..hi, `n` cells per side, as a closed welded mesh (makeCube moved and scaled).
Mesh box(const glm::vec3& lo, const glm::vec3& hi, int n) {
    Mesh m = makeCube(n, 1.0f);
    return moved(m, (lo + hi) * 0.5f, hi - lo);
}

double signedVolume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
    return v / 6.0;
}

struct Topology {
    size_t open = 0, nonManifold = 0, pieces = 0, vertices = 0, edges = 0, faces = 0;
    int euler() const { return int(vertices) - int(edges) + int(faces); }
};

Topology topology(const Mesh& m) {
    Topology r;
    std::vector<uint64_t> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint64_t a = t[k], b = t[(k + 1) % 3];
            edges.push_back((std::min(a, b) << 32) | std::max(a, b));
        }
    std::sort(edges.begin(), edges.end());
    for (size_t i = 0; i < edges.size();) {
        size_t j = i;
        while (j < edges.size() && edges[j] == edges[i]) ++j;
        r.open += j - i == 1;
        r.nonManifold += j - i > 2;
        ++r.edges;
        i = j;
    }
    std::vector<uint32_t> parent(m.vertexCount());
    std::iota(parent.begin(), parent.end(), 0u);
    auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    std::vector<uint8_t> used(m.vertexCount(), 0), seen(m.vertexCount(), 0);
    for (const glm::uvec3& t : m.triangles) {
        parent[find(t.y)] = find(t.x);
        parent[find(t.z)] = find(t.x);
        used[t.x] = used[t.y] = used[t.z] = 1;
    }
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (used[v]) {
            ++r.vertices;
            if (!seen[find(v)]) seen[find(v)] = 1, ++r.pieces;
        }
    r.faces = m.triangles.size();
    return r;
}

// What the remesh of `source` must be: the union of `shells` closed shells is one surface of genus `genus` (0 for these blobs; a
// hole or a pit that goes through the surface adds a handle or a piece), watertight, with a volume of `volume` (voxel noise
// aside) and, when `groups`, both face groups on it.
void checkUnion(const char* name, const Mesh& source, int resolution, bool keepGroups, double volume, int genus, double tolerance) {
    std::string error;
    const Mesh out = voxelRemesh(source, resolution, &error, {}, false, keepGroups);
    const std::string tag = std::string(name) + " at " + std::to_string(resolution) + (keepGroups ? ", Keep Face Groups" : "") + ": ";
    CHECK_MSG(out.triangleCount() > 0, tag + error);
    if (out.triangleCount() == 0) return;
    const Topology t = topology(out);
    CHECK_MSG(t.pieces == 1, tag + std::to_string(t.pieces) + " pieces (pepper)");
    CHECK_MSG(t.open == 0, tag + std::to_string(t.open) + " open edges (holes)");
    CHECK_MSG(t.nonManifold == 0, tag + std::to_string(t.nonManifold) + " non-manifold edges");
    CHECK_MSG(t.euler() == 2 - 2 * genus, tag + "Euler characteristic " + std::to_string(t.euler()) + " (a pit or handle at the crossing)");
    const double v = signedVolume(out);
    CHECK_MSG(std::abs(v - volume) <= tolerance * volume, tag + "volume " + std::to_string(v) + " vs union " + std::to_string(volume));
    if (keepGroups) {
        std::vector<uint32_t> seen;
        for (uint32_t g : out.facegroups)
            if (std::find(seen.begin(), seen.end(), g) == seen.end()) seen.push_back(g);
        CHECK_MSG(seen.size() >= 2, tag + "the face groups collapsed to " + std::to_string(seen.size()) + " (first " + std::to_string(seen.empty() ? 99u : seen[0]) + ", src " + std::to_string(source.facegroups.size()) + "/" + std::to_string(source.triangleCount()) + ", out " + std::to_string(out.facegroups.size()) + "/" + std::to_string(out.triangleCount()) + ")");
    }
}

// How far the remesh's vertices stray from the union's true surface (`sdf`: signed distance to it, negative inside), in cells: a
// pit or a ripple along a crossing shows here where volume and genus don't. The surface nets put vertices within a cell of it.
void checkSurfaceDeviation(const char* name, const Mesh& source, int resolution, bool keepGroups, const std::function<float(const glm::vec3&)>& sdf) {
    const Mesh out = voxelRemesh(source, resolution, nullptr, {}, false, keepGroups);
    const glm::vec3 e = source.bounds().extent();
    const float cell = std::max({e.x, e.y, e.z}) / float(resolution);
    float worst = 0.0f;
    for (const glm::vec3& p : out.positions) worst = std::max(worst, std::abs(sdf(p)) / cell);
    CHECK_MSG(out.triangleCount() > 0 && worst <= 0.75f, std::string(name) + " at " + std::to_string(resolution) + (keepGroups ? ", Keep Face Groups" : "") +
                                                          ": a vertex " + std::to_string(worst) + " cells from the union's surface");
}

// Volume of two spheres (radii r1, r2) whose centres are d apart.
double sphereUnion(double r1, double r2, double d) {
    const double v1 = 4.0 / 3.0 * kPi * r1 * r1 * r1, v2 = 4.0 / 3.0 * kPi * r2 * r2 * r2;
    const double lens = kPi * (r1 + r2 - d) * (r1 + r2 - d) * (d * d + 2 * d * r2 - 3 * r2 * r2 + 2 * d * r1 + 6 * r1 * r2 - 3 * r1 * r1) / (12.0 * d);
    return v1 + v2 - lens;
}

} // namespace

// A chest and a shoulder: two spheres of different size, one pushed a third of the way into the other, each in its own face
// group (Keep Face Groups) and merged into one Part.
TEST(voxel_remesh_invariant_overlap_two_spheres_are_one_solid) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, moved(makeIcosphere(5, 0.7f), {1.1f, 0.0f, 0.0f}), 2u);
    a.rebuildTopology();
    const double volume = sphereUnion(1.0, 0.7, 1.1);
    for (int resolution : {48, 96})
        for (bool keep : {false, true}) checkUnion("two spheres", a, resolution, keep, volume, 0, 0.04);
}

// A box through a sphere: the box's faces cross the sphere at every angle, its edges and corners poke out of it.
TEST(voxel_remesh_invariant_overlap_box_through_sphere_is_one_solid) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, box({-0.5f, -0.5f, -1.5f}, {0.5f, 0.5f, 1.5f}, 8), 2u);
    a.rebuildTopology();
    // Sphere (4/3 pi) plus the two box ends outside it: the box is 1 x 1 x 3, the sphere covers its middle.
    // The part of the box inside the sphere is not counted twice: measured from the volume of the box minus its inside part.
    double outside = 0.0; // (summed on a fine grid: the box column, minus what the unit sphere holds)
    const int n = 200;
    const double h = 1.0 / n;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            const double x = -0.5 + (i + 0.5) * h, y = -0.5 + (j + 0.5) * h;
            const double r2 = x * x + y * y;
            const double zs = r2 < 1.0 ? std::sqrt(1.0 - r2) : 0.0; // (the sphere's half height here)
            outside += 2.0 * std::max(0.0, 1.5 - zs) * h * h;
        }
    const double volume = 4.0 / 3.0 * kPi + outside;
    for (int resolution : {48, 96})
        for (bool keep : {false, true}) checkUnion("box through sphere", a, resolution, keep, volume, 0, 0.04);
}

// A duplicate nudged a little (Duplicate, Move a hair, Merge Down): two near-coincident shells, 0.6 of a voxel apart at the
// first resolution, so the crossing lines run all over the surface.
TEST(voxel_remesh_invariant_overlap_nudged_duplicate_is_one_solid) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, moved(makeIcosphere(5, 1.0f), {0.02f, 0.01f, 0.0f}), 2u);
    a.rebuildTopology();
    const double volume = sphereUnion(1.0, 1.0, std::sqrt(0.02 * 0.02 + 0.01 * 0.01));
    for (int resolution : {48, 96})
        for (bool keep : {false, true}) checkUnion("nudged duplicate", a, resolution, keep, volume, 0, 0.04);
}

// A duplicate nudged and turned (Duplicate, Move, Rotate, Merge down): its own triangulation crosses the first's everywhere.
// And one exactly on top of the first (Duplicate, Merge down): the same surface twice, which must stay one surface.
TEST(voxel_remesh_invariant_overlap_surface_stays_on_the_union) {
    const glm::vec3 c(0.06f, 0.03f, 0.02f);
    Mesh turned = makeIcosphere(5, 1.0f);
    const float ca = std::cos(0.21f), sa = std::sin(0.21f); // (12 degrees about Y)
    for (glm::vec3& p : turned.positions) p = glm::vec3(ca * p.x + sa * p.z, p.y, -sa * p.x + ca * p.z) + c;
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, turned, 2u);
    a.rebuildTopology();
    Mesh same = makeIcosphere(5, 1.0f);
    same.ensureFaceGroups(1u);
    addShell(same, makeIcosphere(5, 1.0f), 2u);
    same.rebuildTopology();
    // (128 and 256, not 200 and 400: the cell is still 2.4x and 4.8x smaller than the icosphere's edge (0.038), so its triangles
    // cross many cells as before, for about a quarter of the voxels)
    for (int resolution : {128, 256})
        for (bool keep : {false, true}) {
            checkSurfaceDeviation("turned duplicate", a, resolution, keep,
                                  [&](const glm::vec3& p) { return std::min(glm::length(p) - 1.0f, glm::length(p - c) - 1.0f); });
            checkSurfaceDeviation("duplicate on top", same, resolution, keep, [](const glm::vec3& p) { return glm::length(p) - 1.0f; });
        }
    checkUnion("duplicate on top", same, 96, false, 4.0 / 3.0 * kPi, 0, 0.04); // (no group check: the two copies are the same surface)
}

// A box pushed into a sphere: no notches along the crossing at its bottom edge (big flat triangles cross the sphere).
TEST(voxel_remesh_invariant_overlap_box_edge_crossing_is_clean) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    const glm::vec3 centre(0.4f, 0.1f, 0.2f);
    addShell(a, moved(makeCube(8, 1.0f), centre, glm::vec3(1.2f)), 2u);
    a.rebuildTopology();
    auto sdf = [&](const glm::vec3& p) {
        const glm::vec3 q = glm::abs(p - centre) - glm::vec3(0.6f);
        const float box = glm::length(glm::max(q, glm::vec3(0.0f))) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f);
        return std::min(glm::length(p) - 1.0f, box);
    };
    for (int resolution : {200, 400})
        for (bool keep : {false, true}) checkSurfaceDeviation("box in sphere", a, resolution, keep, sdf);
}

// A flat plate laid across the side of a sphere, its faces nearly tangent to the sphere where it enters: the shells cross at a
// shallow angle, so one surface runs a long way just under the other.
TEST(voxel_remesh_invariant_overlap_plate_across_sphere_is_one_solid) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, box({0.55f, -0.9f, -0.9f}, {1.45f, 0.9f, 0.9f}, 10), 2u);
    a.rebuildTopology();
    // Volume: the sphere plus the part of the plate outside it, summed on a grid over the plate's footprint (x slices).
    double outside = 0.0;
    const int n = 400;
    const double h = 1.8 / n;
    for (int j = 0; j < n; ++j)
        for (int k = 0; k < n; ++k) {
            const double y = -0.9 + (j + 0.5) * h, z = -0.9 + (k + 0.5) * h;
            const double r2 = y * y + z * z;
            const double xs = r2 < 1.0 ? std::sqrt(1.0 - r2) : 0.0; // (the sphere's extent along x here)
            outside += std::max(0.0, 1.45 - std::max(xs, 0.55)) * h * h;
        }
    const double volume = 4.0 / 3.0 * kPi + outside;
    for (int resolution : {64, 128})
        for (bool keep : {false, true}) checkUnion("plate across sphere", a, resolution, keep, volume, 0, 0.04);
}

// The same on the brick grid (what Resolution above 512 uses; forced here at a small size).
TEST(voxel_remesh_invariant_overlap_nudged_duplicate_on_bricks) {
    Mesh a = makeIcosphere(5, 1.0f);
    a.ensureFaceGroups(1u);
    addShell(a, moved(makeIcosphere(5, 1.0f), {0.02f, 0.01f, 0.0f}), 2u);
    a.rebuildTopology();
    const double volume = sphereUnion(1.0, 1.0, std::sqrt(0.02 * 0.02 + 0.01 * 0.01));
    setVoxelSparseAbove(0);
    for (int resolution : {96, 160}) checkUnion("nudged duplicate on bricks", a, resolution, true, volume, 0, 0.04);
    setVoxelSparseAbove(kVoxelDenseMax);
}
