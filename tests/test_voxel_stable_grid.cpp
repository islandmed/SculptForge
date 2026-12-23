// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Voxel Remesh again and again on a surface nothing touched (gh#240 follow-up): the voxel grid used to be laid out from the
// mesh's own bounds (cell size and origin), and a remeshed surface's bounds differ a little from its source's, so every pass
// sampled a different lattice: the wireframe changed each time and creases slowly softened. The grid is now fixed in world
// space (cell size from a ladder, origin a whole number of cells), so an unchanged surface resamples onto the lattice it
// already sits on. On the creased sphere (tests/CreaseProbe.h), 20 passes at Resolution 200, each of the previous result:
//   passes 2..20 stay within a small bound of pass 1 (Hausdorff and mean distance, in voxels),
//   the crease keeps its depth (bottomGap and depthCv against the source stay near pass 1's),
//   the vertices stop moving (churn: the share of a pass's vertices that are not exactly a vertex of the pass before).
#include "TestHarness.h"

#include "CreaseProbe.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

using namespace sf;

namespace {
struct Dist {
    double hausdorff = 0.0, mean = 0.0;
};

// Vertices of `a` to the surface of `b` (both ways, the larger Hausdorff and the mean of the two means), in voxels.
Dist distance(const Mesh& a, const Mesh& b, float voxel) {
    TriangleBVH ta, tb;
    ta.build(a);
    tb.build(b);
    Dist d;
    double sum = 0.0;
    size_t n = 0;
    auto side = [&](const Mesh& from, const TriangleBVH& to) {
        for (const glm::vec3& p : from.positions) {
            SurfaceHit hit;
            if (!to.closestPoint(p, 1e9f, hit)) continue;
            d.hausdorff = std::max(d.hausdorff, double(hit.distance) / voxel);
            sum += double(hit.distance) / voxel, ++n;
        }
    };
    side(a, tb);
    side(b, ta);
    d.mean = n ? sum / double(n) : 0.0;
    return d;
}

// Distance in voxels from each vertex of `m` to the nearest vertex of `prev`: the share within 0.05 voxel (the wireframe
// kept) and the median.
struct Churn {
    double kept = 0.0, median = 0.0;
};
Churn churn(const Mesh& m, const Mesh& prev, float voxel) {
    std::unordered_map<uint64_t, std::vector<uint32_t>> bins;
    auto key = [](const glm::ivec3& c) { return (uint64_t(uint32_t(c.x + 4096)) << 42) ^ (uint64_t(uint32_t(c.y + 4096)) << 21) ^ uint64_t(uint32_t(c.z + 4096)); };
    for (uint32_t i = 0; i < prev.positions.size(); ++i) bins[key(glm::ivec3(glm::floor(prev.positions[i] / voxel)))].push_back(i);
    std::vector<float> d(m.positions.size(), 1e9f);
    for (size_t v = 0; v < m.positions.size(); ++v) {
        const glm::ivec3 c(glm::floor(m.positions[v] / voxel));
        for (int z = -1; z <= 1; ++z)
            for (int y = -1; y <= 1; ++y)
                for (int x = -1; x <= 1; ++x) {
                    const auto it = bins.find(key(c + glm::ivec3(x, y, z)));
                    if (it == bins.end()) continue;
                    for (uint32_t i : it->second) d[v] = std::min(d[v], glm::distance(m.positions[v], prev.positions[i]) / voxel);
                }
    }
    Churn out;
    if (d.empty()) return out;
    size_t kept = 0;
    for (float x : d) kept += x < 0.05f;
    out.kept = double(kept) / double(d.size());
    std::nth_element(d.begin(), d.begin() + long(d.size() / 2), d.end());
    out.median = d[d.size() / 2];
    return out;
}

constexpr int kPasses = 20;

struct Series {
    std::vector<Mesh> pass; // [0] = pass 1
    std::vector<Dist> toFirst;
    std::vector<Churn> still; // [i] for pass i+1 against pass i (pass 1: none)
    std::vector<crease::Measure> against;
    float voxel = 0.0f;
};

Series run(const crease::Fixture& f, int resolution) {
    Series s;
    const glm::vec3 ext = f.mesh.bounds().extent();
    s.voxel = std::max({ext.x, ext.y, ext.z}) / float(resolution);
    Mesh cur = f.mesh;
    for (int i = 0; i < kPasses; ++i) {
        std::string error;
        Mesh next = voxelRemesh(cur, resolution, &error);
        s.pass.push_back(next);
        s.toFirst.push_back(i ? distance(next, s.pass[0], s.voxel) : Dist{});
        s.still.push_back(i ? churn(next, cur, s.voxel) : Churn{});
        s.against.push_back(crease::measure(f, next, s.voxel));
        std::printf("    pass %2d: %zu tris, to pass 1: Hausdorff %.3f mean %.4f vox, kept %.3f med %.4f, bottomGap %.3f depthCv %.3f\n", i + 1,
                    next.triangleCount(), s.toFirst.back().hausdorff, s.toFirst.back().mean, s.still.back().kept, s.still.back().median, s.against.back().bottomGap,
                    s.against.back().depthCv);
        cur = std::move(next);
    }
    return s;
}

const crease::Fixture& fixture() {
    static const crease::Fixture f = crease::makeCreasedSphere(0.008f, 0.012f, 768, 0.01f);
    return f;
}
} // namespace

// The grid is the same lattice whatever the mesh's bounds do by a voxel, and a remesh's own bounds are a little off its source's.
TEST(voxel_stable_grid_invariant_lattice_is_fixed_in_space) {
    const Mesh m = voxelRemesh(fixture().mesh, 200);
    VoxelLattice a, b, c;
    CHECK(voxelLattice(fixture().mesh.bounds(), 200, 4, a));
    CHECK(voxelLattice(m.bounds(), 200, 4, b));
    CHECK(a.cell == b.cell);
    CHECK(a.origin == b.origin);
    CHECK(a.dims == b.dims);
    AABB moved = fixture().mesh.bounds();
    moved.min -= glm::vec3(0.05f * a.cell), moved.max += glm::vec3(0.04f * a.cell); // (a ladder step is 2.2%: a bound that drifts across a step changes the lattice once, then settles)
    CHECK(voxelLattice(moved, 200, 4, c));
    CHECK(c.cell == a.cell);
    // (the origin is a whole number of cells)
    for (int k = 0; k < 3; ++k) CHECK(std::abs(a.origin[k] / a.cell - std::round(a.origin[k] / a.cell)) < 1e-3f);
    // (within 1.1% of what was asked, either way)
    const glm::vec3 ext = fixture().mesh.bounds().extent();
    const float asked = std::max({ext.x, ext.y, ext.z}) / 200.0f;
    CHECK(a.cell <= asked * 1.012f);
    CHECK(a.cell >= asked * 0.988f);
}

// 20 passes, each on the previous result. Before: Hausdorff 1.67, mean 0.068 voxels from pass 1 at pass 20, crease bottom gap
// 0.33 -> 0.96 voxels (still growing), no vertex kept from one pass to the next. Now the passes settle on a fixed point.
TEST(nightly_voxel_stable_grid_invariant_repeat_remesh_holds) {
    const Series s = run(fixture(), 200);
    double worstM = 0.0, worstGap = 0.0;
    for (int i = 1; i < kPasses; ++i) {
        worstM = std::max(worstM, s.toFirst[size_t(i)].mean);
        worstGap = std::max(worstGap, s.against[size_t(i)].bottomGap - s.against[0].bottomGap);
    }
    std::printf("    worst of passes 2..%d: mean %.4f, bottomGap growth %.3f voxels; last pass kept %.4f\n", kPasses, worstM, worstGap,
                s.still.back().kept);
    CHECK(s.pass[0].triangleCount() > 0);
    CHECK(worstM <= 0.01);   // (mean distance to pass 1, voxels; 0.068 before)
    CHECK(worstGap <= 0.35); // (crease bottom, voxels; 0.64 before)
    CHECK(s.still[2].kept >= 0.98); // (the wireframe: from pass 3 on, 98% of the vertices where they were)
    CHECK(s.still.back().kept >= 0.999);
    // (a fixed point: the triangle count settles to a few triangles of a slit's tip flipping, not a wireframe that changes)
    const size_t t19 = s.pass[kPasses - 2].triangleCount(), t20 = s.pass[kPasses - 1].triangleCount();
    CHECK((t19 > t20 ? t19 - t20 : t20 - t19) <= 32);
    CHECK(crease::selfIntersections(s.pass[kPasses - 1]) <= crease::selfIntersections(s.pass[0]));
}

// A stroke on a remeshed surface still remeshes: a bump of two voxels is kept (its height within half a voxel), and far from it
// the vertices stay where they were, exactly.
TEST(voxel_stable_grid_invariant_edit_changes_only_its_area) {
    Mesh base = voxelRemesh(fixture().mesh, 200);
    base = voxelRemesh(base, 200);
    const float voxel = [&] { VoxelLattice l; voxelLattice(base.bounds(), 200, 4, l); return l.cell; }();
    const size_t top = base.positions.size() / 3;
    const glm::vec3 centre = base.positions[top];
    Mesh edited = base;
    edited.recomputeAllNormals();
    const float radius = 6.0f * voxel, height = 2.0f * voxel;
    for (size_t v = 0; v < edited.positions.size(); ++v) {
        const float d = glm::distance(edited.positions[v], centre);
        if (d < radius) {
            const float w = 0.5f * (1.0f + std::cos(3.14159265f * d / radius));
            edited.positions[v] += edited.normals[v] * (height * w);
        }
    }
    const Mesh after = voxelRemesh(edited, 200);
    TriangleBVH bvh;
    bvh.build(after);
    SurfaceHit hit;
    CHECK(bvh.closestPoint(edited.positions[top], 1e9f, hit));
    CHECK(hit.distance <= 0.5f * voxel); // (the bump's top is still there)
    size_t far = 0, farKept = 0;
    std::unordered_map<uint64_t, int> baseCells;
    const float q = voxel * 1e-3f;
    auto key = [&](const glm::vec3& p) { return (uint64_t(uint32_t(std::lround(p.x / q))) * 73856093ull) ^ (uint64_t(uint32_t(std::lround(p.y / q))) * 19349663ull) ^ (uint64_t(uint32_t(std::lround(p.z / q))) * 83492791ull); };
    for (const glm::vec3& p : base.positions) baseCells[key(p)] = 1;
    for (const glm::vec3& p : after.positions)
        if (glm::distance(p, centre) > radius + 6.0f * voxel) ++far, farKept += baseCells.count(key(p));
    std::printf("    edit: bump top %.3f voxels from the result, %zu of %zu far vertices kept\n", hit.distance / voxel, farKept, far);
    CHECK(far > 1000);
    CHECK(farKept >= far - far / 50); // (98%)
}

// chet9999: a remesh result, sculpted (Inflate, then Smooth) and remeshed again. Only some new vertices landed near an old
// one, and putting those back alone made patches: the angle between neighbouring normals differed from the source's by
// 0.358 degrees RMS (0.283 with no vertex put back).
TEST(voxel_stable_grid_invariant_moved_surface_has_no_patches) {
    CommandRegistry reg;
    Document doc = test::makeDoc(makeIcosphere(6, 1.0f));
    CHECK(reg.execute(doc, "remesh", {{"resolution", 120.0}}).ok);
    const std::string path = "-0.2,0.6,1 -0.05,0.2,1 -0.3,-0.2,1 -0.15,-0.5,1";
    CHECK(reg.execute(doc, "stroke", {{"points", path}, {"brush", std::string("Inflate")}, {"radius", 0.14}, {"strength", 0.5}, {"seed", 1.0}}).ok);
    CHECK(reg.execute(doc, "stroke", {{"points", path}, {"brush", std::string("Smooth")}, {"radius", 0.3}, {"strength", 0.8}, {"seed", 2.0}}).ok);
    const Mesh& source = doc.mesh;
    const Mesh result = voxelRemesh(source, 120);
    CHECK(result.triangleCount() > 0);
    TriangleBVH bvh;
    bvh.build(source);
    auto normals = [](const Mesh& m) {
        std::vector<glm::vec3> n(m.positions.size(), glm::vec3(0.0f));
        for (const glm::uvec3& t : m.triangles) {
            const glm::vec3 f = glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]);
            n[t.x] += f, n[t.y] += f, n[t.z] += f;
        }
        for (auto& v : n) v = glm::length(v) > 1e-20f ? glm::normalize(v) : glm::vec3(0, 1, 0);
        return n;
    };
    const std::vector<glm::vec3> sn = normals(source), rn = normals(result);
    std::vector<glm::vec3> want(result.positions.size(), glm::vec3(0.0f));
    for (size_t i = 0; i < result.positions.size(); ++i) {
        SurfaceHit h;
        if (!bvh.closestPoint(result.positions[i], 0.1f, h)) continue;
        const glm::uvec3 t = source.triangles[h.prim];
        want[i] = glm::normalize(sn[t.x] * h.bary.x + sn[t.y] * h.bary.y + sn[t.z] * h.bary.z);
    }
    auto angle = [](const glm::vec3& a, const glm::vec3& b) { return double(glm::degrees(std::acos(std::clamp(glm::dot(a, b), -1.0f, 1.0f)))); };
    double sum = 0.0;
    size_t count = 0;
    for (const glm::uvec3& t : result.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            const glm::vec3 p = result.positions[a];
            if (p.z < 0.6f || std::abs(p.x + 0.18f) > 0.35f) continue;
            const double d = angle(rn[a], rn[b]) - angle(want[a], want[b]);
            sum += d * d, ++count;
        }
    CHECK(count > 1000);
    const double grain = std::sqrt(sum / double(std::max<size_t>(1, count)));
    std::printf("  neighbour grain %.4f deg\n", grain);
    CHECK(grain <= 0.30);
}

