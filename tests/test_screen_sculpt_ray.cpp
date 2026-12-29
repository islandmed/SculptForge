// MeshRay against every point through every dab.
#include "TestHarness.h"
#include "core/Symmetry.h"
#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptRay.h"
#include "core/ScreenSculptRayBoxes.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace sf;

namespace {

// One stroke along the top of the ring. Every `every` dabs, rays round the pen and beside it: MeshRay against every point through every dab.
// `back`: the dabs go to and fro over one place this wide (radians), 0: straight on. `side`: rays each way from the pen's.
void against(const Mesh& start, const char* name, BrushType type, float radius, int dabs, float back, int every, int side,
             const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {}, bool invert = false, bool boxes = false, int close = 0, bool mirror = false, bool summed = false,
             const ScreenSculpt::Weight& imageWeight = {}, const ScreenSculpt::Weight& imageAtReach = {}) {
    BVH tree;
    tree.build(start);
    MeshRay ray;
    ray.begin(start, tree, weight, atReach, imageWeight, imageAtReach);
    SymCopy across; // (a mirrored stroke's image: across the plane z = 0)
    across.m[2][2] = -1.0f;
    if (summed) ray.mirror(across);
    Mesh bent = start;
    std::vector<glm::vec3> keeps(start.vertexCount(), ScreenSculpt::Point{}.from); // (Clay's memory, a point's own)
    BVH bentTree;
    bentTree.build(bent);
    size_t rays = 0, differ = 0, over = 0;
    double worst = 0.0, ms = 0.0;
    bool stale = false;
    for (int k = 0; k < dabs; ++k) {
        float gone = 0.15f * radius * float(k);
        if (back > 0.0f) gone = back - std::abs(std::fmod(gone, 2.0f * back) - back);
        const float at = -0.4f + gone;
        const glm::vec3 way = glm::normalize(glm::vec3(0.1f, -1.0f, 0.15f));
        const glm::vec3 from = glm::vec3(std::cos(at), 0.0f, std::sin(at)) - way * 3.0f;
        RayHit a, b;
        const auto t0 = std::chrono::steady_clock::now();
        const bool hitA = ray.cast(from, way, a);
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const bool check = k % every == 0 || k + 1 == dabs || (close > 0 && k >= close && k % 10 == 0); // (`close`: every tenth dab from there on)
        if (check) {
            if (stale) bentTree.refitAll(bent), stale = false;
            for (int i = -side; i <= side; ++i)
                for (int j = -side; j <= side; ++j) {
                    const glm::vec3 o = from + glm::vec3(1.35f * radius * float(i) / float(side), 0.0f, 1.35f * radius * float(j) / float(side));
                    RayHit x, y;
                    const bool there = ray.cast(o, way, x), truly = bentTree.raycast(bent, o, way, y);
                    ++rays;
                    if (there != truly) ++differ;
                    else if (there) {
                        const double e = std::abs(x.t - y.t) / radius;
                        worst = std::max(worst, e), over += e > 1e-4;
                    }
                }
        }
        if (!hitA) continue;
        // (the dab lands where the ray hit: its place needn't be checked here to be a fair dab)
        ScreenSculpt::OnMesh d;
        DabParams p;
        p.center = a.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f;
        p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
        p.invert = invert;
        d.kernel = PlaneKernel::forDab(type, p, a.normal, a.position);
        const auto laid = [&](const ScreenSculpt::OnMesh& dab) {
            ray.add(dab);
            for (size_t v = 0; v < bent.vertexCount(); ++v) {
                ScreenSculpt::Point q;
                q.x = bent.positions[v], q.from = keeps[v];
                if (weight) q.weight = weight(uint32_t(v));
                float other = imageWeight ? imageWeight(uint32_t(v)) : q.weight;
                if (imageAtReach && other >= 0.0f && imageAtReach(uint32_t(v)) < 0.0f) other = -1.0f;
                if (atReach && q.weight >= 0.0f && atReach(uint32_t(v)) < 0.0f) q.weight = -1.0f; // (not there: it stays where it was)
                const ScreenSculpt::OnMesh::Image image{&across, other};
                if (dab.take(q, false, glm::vec3(0.0f), summed ? &image : nullptr)) bent.positions[v] = q.x;
                keeps[v] = q.from;
            }
        };
        laid(d);
        if (mirror) { // (an image's dab is an add of its own right after; here across the plane z = 0)
            const glm::vec3 m(1.0f, 1.0f, -1.0f);
            DabParams q = p;
            q.center = p.center * m, q.viewDir = p.viewDir * m, q.strokeDelta = p.strokeDelta * m;
            ScreenSculpt::OnMesh e;
            e.kernel = PlaneKernel::forDab(type, q, a.normal * m, a.position * m);
            laid(e);
        }
        stale = true;
    }
    if (summed) { // a plane's points, where each side holds them as much as its own eye and mask say
        float most = 0.0f;
        for (uint32_t v = 0; v < start.vertexCount(); v += 7) most = std::max(most, glm::distance(ray.place(v), bent.positions[v]));
        if (!(most < 1e-4f * radius)) std::printf("  a plane's point %.5f r off\n", double(most / radius));
        CHECK(most < 1e-4f * radius);
    }
    std::printf("%s brush %d radius %.2f, %d dabs: %zu rays, hit or miss differs on %zu, depth over 1e-4 r on %zu, worst %.5f r; pen's cast %.3f ms a dab\n", name, int(type), radius, dabs, rays,
                differ, over, worst, ms / double(dabs));
    std::fflush(stdout);
    CHECK(differ == 0);
    CHECK(over == 0);
    if (boxes) {
        const size_t out = ray.outside();
        std::printf("    ... %zu corners outside their boxes\n", out);
        CHECK(out == 0);
    }
}

// The same from what is laid beside the mesh, taken anew every `cut` dabs and handed over `late` dabs after: every question is answered as without it, to the bit.
void fromTheStore(const Mesh& start, const char* name, BrushType type, float radius, int dabs, bool invert, int cut, int late, int boxEvery = 1) {
    BVH tree;
    tree.build(start);
    MeshRay with, without;
    with.begin(start, tree), without.begin(start, tree);
    LayAhead ahead;
    const ScreenSculpt::Scratch none;
    RayBoxesMaker maker(start, tree);
    int cuts = 0; // (boxes anew at every boxEvery'th cut alone: the ones before stay with the newer points)
    ahead.begin(start, none, nullptr, true, [&](const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>&) -> std::shared_ptr<const void> {
        if (before && ++cuts % boxEvery != 0) return before->beside;
        return maker.make(before, now);
    });
    std::shared_ptr<const LayAhead::Seen> seen;
    std::vector<ScreenSculpt::OnMesh> all;
    size_t rays = 0, differ = 0, points = 0, off = 0, out = 0, taken = 0;
    double msWith = 0.0, msWithout = 0.0, msMake = 0.0;
    const auto ms = [](auto t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    for (int k = 0; k < dabs; ++k) {
        const float back = 2.0f * radius, gone = back - std::abs(std::fmod(0.15f * radius * float(k), 2.0f * back) - back), at = -0.4f + gone;
        const glm::vec3 way = glm::normalize(glm::vec3(0.1f, -1.0f, 0.15f)), from = glm::vec3(std::cos(at), 0.0f, std::sin(at)) - way * 3.0f;
        if (seen && (k - late) % cut == 0) with.laid(seen), ++taken;
        RayHit a, b;
        auto t0 = std::chrono::steady_clock::now();
        const bool hit = with.cast(from, way, a);
        msWith += ms(t0), t0 = std::chrono::steady_clock::now();
        const bool truly = without.cast(from, way, b);
        msWithout += ms(t0);
        const auto same = [&](bool x, bool y, const RayHit& p, const RayHit& q) { ++rays, differ += x != y || (x && (p.t != q.t || p.triangle != q.triangle || p.normal != q.normal)); };
        same(hit, truly, a, b);
        if (k % 10 == 0)
            for (int i = -2; i <= 2; ++i)
                for (int j = -2; j <= 2; ++j) {
                    RayHit x, y;
                    const glm::vec3 o = from + glm::vec3(0.6f * radius * float(i), 0.0f, 0.6f * radius * float(j));
                    const bool one = with.cast(o, way, x), two = without.cast(o, way, y);
                    same(one, two, x, y);
                }
        if (!hit) continue;
        ScreenSculpt::OnMesh d;
        DabParams p;
        p.center = a.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f), p.invert = invert;
        d.kernel = PlaneKernel::forDab(type, p, a.normal, a.position);
        with.add(d), without.add(d), all.push_back(d);
        if (k % 10 == 3) { // a plane's points made ready together, against one after the other
            std::vector<uint32_t> near;
            tree.queryVertices(start, d.kernel.center, 1.5f * radius, near);
            std::sort(near.begin(), near.end());
            near.erase(std::unique(near.begin(), near.end()), near.end());
            with.ask(near, d.kernel.center, radius); // (the half outside the brush: where they are alone)
            for (const uint32_t v : near) {
                const MeshRay::At &x = with.at(v), &y = without.at(v);
                ++points, off += x.x != y.x || x.normal != y.normal || x.note != y.note;
            }
        }
        if (int(all.size()) % cut == 0) {
            t0 = std::chrono::steady_clock::now();
            ahead.add(all), seen = ahead.seen();
            msMake += ms(t0);
        }
    }
    CHECK(taken > 0);
    // The plane's points, normals too, and boxes made without a ray having looked into them.
    for (uint32_t v = 0; v < start.vertexCount(); v += 7) {
        const MeshRay::At &x = with.at(v), &y = without.at(v);
        ++points, off += x.x != y.x || x.normal != y.normal || x.note != y.note;
    }
    MeshRay again;
    again.begin(start, tree);
    for (const ScreenSculpt::OnMesh& d : all) again.add(d);
    again.laid(seen);
    out = again.outside();
    std::printf("%s brush %d %s radius %.2f, %d dabs, store every %d, %d late: %zu rays, %zu not alike to the bit; %zu points, %zu not; %zu corners outside; pen's cast %.3f ms a dab (%.3f without), a store %.1f ms, boxes %.1f MB\n", name, int(type),
                invert ? "carved" : "raised", double(radius), dabs, cut, late, rays, differ, points, off, out, msWith / dabs, msWithout / dabs, msMake / std::max(1, dabs / cut), double(static_cast<const RayBoxes*>(seen->beside.get())->bytes()) / 1e6);
    std::fflush(stdout);
    CHECK(differ == 0);
    CHECK(off == 0);
    CHECK(out == 0);
}

} // namespace

TEST(mesh_ray_from_what_is_laid_beside_the_mesh_is_the_same_to_the_bit) {
    const Mesh ring = makeTorus(400, 2.0f);
    Mesh walled = ring;
    for (size_t v = 0; v < ring.vertexCount(); ++v) {
        const glm::vec3 x = ring.positions[v];
        walled.positions[v] += ring.normals[v] * (0.2f * std::clamp((std::atan2(x.z, x.x) + 0.38f) * 100.0f, 0.0f, 1.0f));
    }
    walled.recomputeAllNormals();
    for (const BrushType type : {BrushType::Clay, BrushType::Standard, BrushType::Crease})
        for (const bool invert : {false, true})
            for (const int cut : {1, 7, 16, 40})
                for (const float radius : {0.05f, 0.25f}) {
                    if (cut == 1 && radius > 0.1f && type != BrushType::Clay) continue; // (time)
                    fromTheStore(walled, "wall", type, radius, cut == 1 ? 60 : 200, invert, cut, cut == 1 ? 0 : cut / 3);
                    fromTheStore(walled, "wall", type, radius, cut == 1 ? 60 : 200, invert, cut, cut == 1 ? 0 : cut / 3, 4); // (the boxes older than the points)
                }
}

// A stroke on the picture with a mirror: one dab added, which moves a point by itself and by its image, both from the same place, as lay() does.
TEST(mesh_ray_is_the_ray_with_a_mirrored_strokes_dabs) {
    const Mesh ring = makeTorus(640, 2.0f);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const float radius : {0.08f, 0.5f}) {
            std::printf("mirrored, summed: ");
            against(ring, "ring", type, radius, 200, 0.6f, 20, 3, {}, {}, false, true, 0, false, true);
        }
}

// With a mirror: two dabs a place, their reaches apart and (where the stroke comes to the plane) across one another.
// A mask that differs from side to side, and faces that one eye has and the other hasn't: each side of a mirrored stroke asks its own.
TEST(mesh_ray_is_the_ray_with_a_mirrored_strokes_two_masks) {
    const Mesh ring = makeTorus(400, 2.0f);
    const auto slope = [&](float at, float scale) {
        return ScreenSculpt::Weight([&ring, at, scale](uint32_t v) { return std::clamp((ring.positions[v].z - at) * scale + 0.5f, 0.0f, 1.0f); });
    };
    const auto part = [&](float above) { return ScreenSculpt::Weight([&ring, above](uint32_t v) { return ring.positions[v].z > above ? -1.0f : 1.0f; }); };
    const ScreenSculpt::Weight free([](uint32_t) { return 1.0f; });
    for (const BrushType type : {BrushType::Clay, BrushType::Standard, BrushType::Crease})
        for (const float radius : {0.08f, 0.25f}) {
            against(ring, "two masks", type, radius, 100, 0.6f, 20, 3, slope(0.0f, 3.0f), {}, false, true, 0, false, true, slope(0.1f, -5.0f));
            against(ring, "a mask on the pen's side alone", type, radius, 100, 0.6f, 20, 3, part(0.05f), {}, false, true, 0, false, true, free);
            against(ring, "covered for the pen", type, radius, 100, 0.6f, 20, 3, {}, part(0.02f), false, true, 0, false, true);
            against(ring, "covered for each", type, radius, 100, 0.6f, 20, 3, slope(0.0f, 2.0f), part(0.08f), false, true, 0, false, true, {}, part(-0.03f));
        }
}

TEST(mesh_ray_is_the_ray_with_a_mirror) {
    const Mesh ring = makeTorus(640, 2.0f);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const float radius : {0.08f, 0.5f}) {
            std::printf("mirrored: ");
            against(ring, "ring", type, radius, 200, 0.6f, 20, 3, {}, {}, false, true, 0, true);
        }
}

// Clay's long stroke, raised and carved: its boxes remember round where kept places are. On folds, and across a wall (a step up, where points lie far below a dab's plane).
TEST(mesh_ray_is_the_ray_on_clays_long_strokes) {
    const Mesh ring = makeTorus(640, 2.0f);
    Mesh folded = ring, walled = ring;
    for (size_t v = 0; v < ring.vertexCount(); ++v) {
        const glm::vec3 x = ring.positions[v];
        const float at = std::atan2(x.z, x.x);
        folded.positions[v] += ring.normals[v] * (0.06f * std::sin(40.0f * at));
        walled.positions[v] += ring.normals[v] * (0.2f * std::clamp((at + 0.38f) * 100.0f, 0.0f, 1.0f));
    }
    folded.recomputeAllNormals();
    walled.recomputeAllNormals();
    for (const bool invert : {false, true})
        for (const float radius : {0.02f, 0.12f, 0.25f}) {
            std::printf("%s: ", invert ? "carved" : "raised");
            against(folded, "folds", BrushType::Clay, radius, 600, 2.0f * radius, 50, 3, {}, {}, invert, true);
            std::printf("%s: ", invert ? "carved" : "raised");
            against(walled, "wall", BrushType::Clay, radius, 600, 2.0f * radius, 50, 3, {}, {}, invert, true);
        }
}

// The ray at the dabbed mesh, 77 strokes in seven tests (one of all took 269 s on Windows): 15 on the ring, 6 to and fro, 8 on folds, 12 + 12 inverted, 12 + 12 with
// points held back.
// A ring in folds: sheets behind one another along the line of sight, and steep flanks.
static Mesh inFolds(Mesh folded) {
    for (size_t v = 0; v < folded.vertexCount(); ++v) {
        const glm::vec3 x = folded.positions[v];
        folded.positions[v] += folded.normals[v] * (0.06f * std::sin(40.0f * std::atan2(x.z, x.x)));
    }
    folded.recomputeAllNormals();
    return folded;
}

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh) {
    const Mesh ring = makeTorus(640, 2.0f);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch, BrushType::Flatten})
        for (const float radius : {0.08f, 0.25f, 0.5f}) against(ring, "ring", type, radius, 43, 0.0f, 1, 3);
}

// Where the boxes grow most: many dabs to and fro over one place.
TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_to_and_fro) {
    const Mesh ring = makeTorus(640, 2.0f);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        // (The guard against boxes that are only an estimate is Standard at .08, looked at closely from dab 250. The .25 case does not catch those: at every 50th
        // dab it was green on them, and it is here for the shape only.)
        for (const float radius : {0.08f, 0.25f}) against(ring, "to and fro", type, radius, 600, 2.0f * radius, 50, 3, {}, {}, false, false, type == BrushType::Standard && radius == 0.08f ? 250 : 0);
}

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_on_folds) {
    const Mesh folded = inFolds(makeTorus(640, 2.0f));
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch})
        for (const float radius : {0.08f, 0.25f}) against(folded, "folds", type, radius, 100, 0.0f, 10, 3);
}

// Inverted: a pull that pushes, a plane filled from the other side.
static void inverted(const Mesh& mesh, const char* name, int dabs, int every) {
    for (const BrushType type : {BrushType::Pinch, BrushType::Crease, BrushType::Clay, BrushType::Trim, BrushType::Standard, BrushType::SharpCrease})
        for (const float radius : {0.08f, 0.25f}) {
            std::printf("inverted: ");
            against(mesh, name, type, radius, dabs, 0.0f, every, 3, {}, {}, true);
        }
}

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_inverted) { inverted(makeTorus(640, 2.0f), "ring", 43, 1); }

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_inverted_on_folds) { inverted(inFolds(makeTorus(640, 2.0f)), "folds", 100, 10); }

// Points held back: by a soft mask, by a hard one, and points that aren't there (a covered shell). Stripes across the stroke, some dabs wide.
static void heldBack(const Mesh& mesh, const char* name) {
    const auto along = [&mesh](uint32_t v) { return std::atan2(mesh.positions[v].z, mesh.positions[v].x); };
    const ScreenSculpt::Weight soft = [along](uint32_t v) { return 0.5f + 0.5f * std::sin(25.0f * along(v)); };
    const ScreenSculpt::Weight hard = [along](uint32_t v) { return std::sin(25.0f * along(v)) > 0.0f ? 1.0f : 0.0f; };
    const ScreenSculpt::Weight covered = [along](uint32_t v) { return std::sin(17.0f * along(v)) > 0.3f ? -1.0f : 1.0f; };
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
        std::printf("soft mask: ");
        against(mesh, name, type, 0.25f, 60, 0.0f, 10, 3, soft);
        std::printf("hard mask: ");
        against(mesh, name, type, 0.25f, 60, 0.0f, 10, 3, hard);
        std::printf("covered: ");
        against(mesh, name, type, 0.25f, 60, 0.0f, 10, 3, {}, covered);
        std::printf("soft mask and covered, to and fro: ");
        against(mesh, name, type, 0.08f, 600, 0.16f, 100, 3, soft, covered);
    }
}

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_with_points_held_back) { heldBack(makeTorus(640, 2.0f), "ring"); }

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh_with_points_held_back_on_folds) { heldBack(inFolds(makeTorus(640, 2.0f)), "folds"); }

// A plane's point as at() has it, to the bit: its place the same point's through every dab, its normal the one the moved mesh makes from its triangles, also where
// the points' weights change from one to the next. Asked after every sixteenth dab, and only at the end: the same.
TEST(mesh_ray_points_have_the_moved_meshs_normals_at_a_masks_edge) {
    const Mesh start = makeTorus(640, 2.0f);
    BVH tree;
    tree.build(start);
    const ScreenSculpt::Weight soft = [&](uint32_t v) { return 0.5f + 0.45f * std::sin(60.0f * std::atan2(start.positions[v].z, start.positions[v].x)); };
    MeshRay ray, late;
    ray.begin(start, tree, soft), late.begin(start, tree, soft);
    std::vector<ScreenSculpt::OnMesh> dabs;
    for (int k = 0; k < 48; ++k) { // sixteen at one place: a block's ball is just their reach
        const size_t v = size_t(k / 16) * start.vertexCount() / 7;
        DabParams p;
        p.center = start.positions[v], p.viewDir = -start.normals[v], p.radius = 0.5f, p.strength = 1.0f;
        ScreenSculpt::OnMesh d;
        d.kernel = PlaneKernel::forDab(BrushType::Clay, p, start.normals[v], start.positions[v]);
        dabs.push_back(d);
        ray.add(d), late.add(d);
        if (k % 16 == 15)
            for (uint32_t v = 0; v < uint32_t(start.vertexCount()); v += 3) ray.at(v);
    }
    Mesh moved = start;
    std::vector<uint32_t> went;
    for (uint32_t v = 0; v < uint32_t(start.vertexCount()); ++v) {
        ScreenSculpt::Point p{start.positions[v], ScreenSculpt::Point{}.from, start.normals[v], soft(v), v, 0.0f};
        for (const ScreenSculpt::OnMesh& d : dabs) d.take(p, false);
        moved.positions[v] = p.x;
        if (p.x != start.positions[v]) went.push_back(v);
    }
    moved.updateNormals(went);
    size_t places = 0, normals = 0, order = 0, turned = 0;
    for (uint32_t v = 0; v < uint32_t(start.vertexCount()); ++v) {
        const MeshRay::At &at = ray.at(v), &end = late.at(v);
        places += at.x != moved.positions[v], normals += at.normal != moved.normals[v], order += at.normal != end.normal || at.x != end.x;
        turned += moved.normals[v] != start.normals[v] && moved.positions[v] == start.positions[v];
    }
    std::printf("at(): %zu points, %zu moved; %zu places and %zu normals differ, %zu by when they were asked; %zu turned without moving\n", start.vertexCount(), went.size(), places, normals, order, turned);
    CHECK(places == 0);
    CHECK(normals == 0);
    CHECK(order == 0);
    CHECK(went.size() > 1000);
    CHECK(turned > 0);
}

// Every corner inside its node's box, and inside every box above, after 200 dabs of each brush both ways, the points' weights anywhere from 0 to 1.
TEST(mesh_ray_boxes_hold_every_corner) {
    const Mesh start = makeTorus(192, 2.0f);
    BVH tree;
    tree.build(start);
    const ScreenSculpt::Weight any = [](uint32_t v) { return float((uint64_t(v) * 0x9E3779B97F4A7C15ull >> 32) % 1001) / 1000.0f; };
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Trim, BrushType::Crease, BrushType::Pinch, BrushType::SharpCrease})
        for (const bool invert : {false, true}) {
            MeshRay ray;
            ray.begin(start, tree, any);
            for (int k = 0; k < 200; ++k) {
                const size_t v = size_t(k % 40) * 31;
                DabParams p;
                p.center = start.positions[v], p.viewDir = -start.normals[v], p.radius = k % 3 ? 0.2f : 0.45f, p.strength = 1.0f, p.invert = invert;
                p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                ScreenSculpt::OnMesh d;
                d.kernel = PlaneKernel::forDab(type, p, start.normals[v], start.positions[v]);
                ray.add(d);
            }
            const size_t out = ray.outside();
            std::printf("boxes: brush %d%s: %zu corners outside\n", int(type), invert ? " inverted" : "", out);
            CHECK(out == 0);
        }
}

// Clay built up on one place at full Intensity: points it brought up from deep below its plane are still measured by where they began.
TEST(mesh_ray_boxes_hold_every_corner_of_clay_on_one_place) {
    const Mesh start = makeTorus(192, 2.0f);
    BVH tree;
    tree.build(start);
    for (const bool invert : {false, true})
        for (const float radius : {0.2f, 0.45f, 0.8f}) {
            MeshRay ray;
            ray.begin(start, tree);
            DabParams p;
            p.center = start.positions[777], p.viewDir = -start.normals[777], p.radius = radius, p.strength = 1.0f, p.invert = invert;
            p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
            ScreenSculpt::OnMesh d;
            d.kernel = PlaneKernel::forDab(BrushType::Clay, p, start.normals[777], start.positions[777]);
            for (int k = 0; k < 200; ++k) ray.add(d);
            const size_t out = ray.outside();
            std::printf("boxes: clay on one place%s, radius %.2f: %zu corners outside\n", invert ? " inverted" : "", radius, out);
            CHECK(out == 0);
        }
}

// A rule reads Point::from as the place where the stroke found the point: so it is, asked for a picture's point without moving it and moved dab after dab.
TEST(screen_sculpt_a_rules_from_is_the_strokes_start) {
    struct Away : ScreenSculpt::Rule { // half a step along x, and as far again as the point has come
        glm::vec3 offset(const ScreenSculpt::OnMesh&, const ScreenSculpt::Point& p) const override { return glm::vec3(0.01f, 0.0f, 0.0f) + (p.x - p.from); }
    } rule;
    DabParams p;
    p.center = glm::vec3(0.0f), p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f), p.radius = 1.0f, p.strength = 1.0f;
    p.strokeDelta = glm::vec3(1.0f, 0.0f, 0.0f);
    ScreenSculpt::OnMesh d;
    d.kernel = PlaneKernel::forDab(BrushType::Standard, p, {0.0f, 0.0f, 1.0f}, glm::vec3(0.0f));
    d.rule = &rule;
    ScreenSculpt::Point q;
    glm::vec3 by(0.0f);
    CHECK(d.offset(q, by));
    CHECK(by == glm::vec3(0.01f, 0.0f, 0.0f));
    CHECK(d.take(q, false));
    CHECK(d.take(q, false));
    CHECK(std::abs(q.x.x - 0.03f) < 1e-6f); // (0.01, then 0.01 and the 0.01 it had come)
    CHECK(q.from == glm::vec3(0.0f));
}

// Clay on a .1 r sheet, whose far wall takes its height from farBehind further forward: it goes farther than the plane alone says, and the boxes must go along.
TEST(mesh_ray_boxes_hold_every_corner_of_clay_on_a_thin_sheet) {
    constexpr uint32_t n = 101;
    constexpr float kR = 0.2f, kThick = 0.1f * kR;
    Mesh start;
    for (const float z : {0.0f, -kThick})
        for (uint32_t j = 0; j < n; ++j)
            for (uint32_t i = 0; i < n; ++i) start.positions.push_back({float(i) / (n - 1) - 0.5f, float(j) / (n - 1) - 0.5f, z});
    for (uint32_t j = 0; j + 1 < n; ++j)
        for (uint32_t i = 0; i + 1 < n; ++i) {
            const uint32_t q = j * n + i, f = q + n * n;
            start.triangles.push_back({q, q + 1, q + 1 + n}), start.triangles.push_back({q, q + 1 + n, q + n});
            start.triangles.push_back({f, f + 1 + n, f + 1}), start.triangles.push_back({f, f + n, f + 1 + n});
        }
    start.rebuildTopology();
    start.recomputeAllNormals();
    BVH tree;
    tree.build(start);
    for (const BrushType type : {BrushType::Clay, BrushType::Flatten, BrushType::Trim})
    for (const bool invert : {false, true}) {
        MeshRay ray;
        ray.begin(start, tree);
        for (int k = 0; k < 200; ++k) {
            const glm::vec3 at(-0.1f + 0.001f * float(k), 0.0f, 0.0f), up(0.0f, 0.0f, 1.0f);
            DabParams p;
            p.center = at, p.viewDir = -up, p.radius = kR, p.strength = 1.0f, p.invert = invert;
            p.strokeDelta = glm::vec3(1.0f, 0.0f, 0.0f);
            ScreenSculpt::OnMesh d;
            d.kernel = PlaneKernel::forDab(type, p, up, at);
            d.farBehind = kThick;
            ray.add(d);
        }
        const size_t out = ray.outside();
        std::printf("boxes: brush %d on a thin sheet%s: %zu corners outside\n", int(type), invert ? " inverted" : "", out);
        CHECK(out == 0);
    }
}
