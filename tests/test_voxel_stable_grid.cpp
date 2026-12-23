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

#include "core/Primitives.h"
#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <cstdio>
#include <unordered_map>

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
    std::printf("    worst of passes 2..%d: mean %.4f, bottomGap growth %.3f voxels; last pass kept %.4f; self-intersections %zu -> %zu\n", kPasses,
                worstM, worstGap, s.still.back().kept, size_t(crease::selfIntersections(s.pass[0])),
                size_t(crease::selfIntersections(s.pass[kPasses - 1])));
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

// Keep Thin Parts ON over 20 passes, each on the previous result (cto): it acts on the first (the source is not a result) and
// after that only beside stretched triangles, so from pass 2 on it equals OFF bit for bit and nothing creeps. A needle added
// after pass 10 (as a pull leaves it) is kept by the next pass, and the one after that equals OFF again.
TEST(nightly_voxel_stable_grid_invariant_keep_thin_passes_do_not_creep) {
    const Mesh& source = fixture().mesh;
    auto run = [](const Mesh& m, bool keepThin) { return voxelRemesh(m, 200, nullptr, {}, false, false, nullptr, keepThin); };
    auto same = [](const Mesh& a, const Mesh& b) { return a.positions == b.positions && a.triangles == b.triangles; };
    Mesh m = run(source, true), tenth;
    CHECK(m.triangleCount() > 0);
    for (int pass = 2; pass <= 20; ++pass) {
        Mesh on = run(m, true);
        const bool equal = same(on, run(m, false));
        if (!equal) std::printf("    pass %d: Keep Thin Parts on differs from off\n", pass);
        CHECK(equal);
        m = std::move(on);
        if (pass == 10) tenth = m;
    }
    const size_t crossed = size_t(crease::selfIntersections(m));
    std::printf("    pass 20: %zu self-intersections\n", crossed);
    CHECK(crossed == 0);

    // A needle from inside the body out past its surface, a voxel in radius at its base (about one across where it leaves), its
    // triangles many cells long. Hair-thin ones, under about half a voxel across, are not held, on a result or on any mesh.
    VoxelLattice lat;
    CHECK(voxelLattice(tenth.bounds(), 200, 4, lat));
    const AABB box = tenth.bounds();
    const glm::vec3 centre = 0.5f * (box.min + box.max), half = 0.5f * (box.max - box.min);
    const glm::vec3 from(centre.x + 0.7f * half.x, centre.y + 0.6f * half.y, centre.z), tip(centre.x + 0.97f * half.x, from.y, from.z);
    constexpr uint32_t kSides = 12;
    Mesh spiked = tenth;
    const uint32_t base = uint32_t(spiked.positions.size());
    for (uint32_t s = 0; s < kSides; ++s) {
        const float a = 6.2831853f * float(s) / float(kSides);
        spiked.positions.push_back(from + lat.cell * glm::vec3(0.0f, std::cos(a), std::sin(a)));
    }
    const uint32_t end = base + kSides, start = end + 1;
    spiked.positions.push_back(tip);
    spiked.positions.push_back(from);
    for (uint32_t s = 0; s < kSides; ++s) {
        const uint32_t a = base + s, b = base + (s + 1) % kSides;
        spiked.triangles.push_back({a, b, end});
        spiked.triangles.push_back({b, a, start});
    }
    spiked.quadPartners.resize(spiked.triangles.size(), Mesh::kNoQuad);
    spiked.rebuildTopology();
    spiked.recomputeAllNormals();
    auto shortOfTip = [&](const Mesh& r) {
        float d = 1e9f;
        for (const glm::vec3& p : r.positions) d = std::min(d, glm::distance(p, tip));
        return d / lat.cell;
    };
    const Mesh eleventh = run(spiked, true);
    const float on = shortOfTip(eleventh), off = shortOfTip(run(spiked, false));
    std::printf("    needle after pass 10: ends %.1f voxels from its tip on, %.1f off\n", on, off);
    CHECK(on < 2.0f);
    CHECK(off > 4.0f);
    CHECK(same(run(eleventh, true), run(eleventh, false)));
}
