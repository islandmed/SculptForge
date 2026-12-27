// MeshRay against every point through every dab.
#include "TestHarness.h"
#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptRay.h"
#include "core/ShownPoint.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace sf;

namespace {

// One stroke along the top of the ring. Every `every` dabs, rays round the pen and beside it: MeshRay against every point through every dab.
// `back`: the dabs go to and fro over one place this wide (radians), 0: straight on. `side`: rays each way from the pen's.
void against(const Mesh& start, const char* name, BrushType type, float radius, int dabs, float back, int every, int side,
             const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {}, bool invert = false) {
    BVH tree;
    tree.build(start);
    MeshRay ray;
    ray.begin(start, tree, weight, atReach);
    // (on a Micro level the ray's corners begin where it shows them: so do these, and the heights between are left out here as there)
    const Shown shown(start);
    Mesh bent = start;
    bent.micro.reset();
    for (uint32_t v = 0; v < bent.vertexCount(); ++v) bent.positions[v] = shown(v);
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
        const bool check = (k % every == 0 || k + 1 == dabs) && !(shown.micro && k == 0); // (before the first dab it is the level's own ray, with every height)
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
        ray.add(d);
        for (size_t v = 0; v < bent.vertexCount(); ++v) {
            ScreenSculpt::Point q;
            q.x = bent.positions[v], q.from = shown(uint32_t(v));
            if (weight) q.weight = weight(uint32_t(v));
            if (atReach && q.weight >= 0.0f && atReach(uint32_t(v)) < 0.0f) q.weight = -1.0f; // (not there: it stays where it was)
            if (d.take(q, false)) bent.positions[v] = q.x;
        }
        stale = true;
    }
    std::printf("%s brush %d radius %.2f, %d dabs: %zu rays, hit or miss differs on %zu, depth over 1e-4 r on %zu, worst %.5f r; pen's cast %.3f ms a dab\n", name, int(type), radius, dabs, rays,
                differ, over, worst, ms / double(dabs));
    std::fflush(stdout);
    CHECK(differ == 0);
    CHECK(over == 0);
}

} // namespace

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh) {
    const Mesh ring = makeTorus(640, 2.0f);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch, BrushType::Flatten})
        for (const float radius : {0.08f, 0.25f, 0.5f}) against(ring, "ring", type, radius, 43, 0.0f, 1, 3);
    // Where the boxes grow most: many dabs to and fro over one place.
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const float radius : {0.08f, 0.25f}) against(ring, "to and fro", type, radius, 600, 2.0f * radius, 50, 3);
    // A ring in folds: sheets behind one another along the line of sight, and steep flanks.
    Mesh folded = ring;
    for (size_t v = 0; v < folded.vertexCount(); ++v) {
        const glm::vec3 x = folded.positions[v];
        folded.positions[v] += folded.normals[v] * (0.06f * std::sin(40.0f * std::atan2(x.z, x.x)));
    }
    folded.recomputeAllNormals();
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch})
        for (const float radius : {0.08f, 0.25f}) against(folded, "folds", type, radius, 100, 0.0f, 10, 3);
    // Inverted: a pull that pushes, a plane filled from the other side.
    for (const BrushType type : {BrushType::Pinch, BrushType::Crease, BrushType::Clay, BrushType::Trim, BrushType::Standard, BrushType::SharpCrease})
        for (const float radius : {0.08f, 0.25f}) {
            std::printf("inverted: ");
            against(ring, "ring", type, radius, 43, 0.0f, 1, 3, {}, {}, true);
            std::printf("inverted: ");
            against(folded, "folds", type, radius, 100, 0.0f, 10, 3, {}, {}, true);
        }
    // Points held back: by a soft mask, by a hard one, and points that aren't there (a covered shell). Stripes across the stroke, some dabs wide.
    for (const Mesh* mesh : {&ring, static_cast<const Mesh*>(&folded)}) {
        const auto along = [mesh](uint32_t v) { return std::atan2(mesh->positions[v].z, mesh->positions[v].x); };
        const ScreenSculpt::Weight soft = [along](uint32_t v) { return 0.5f + 0.5f * std::sin(25.0f * along(v)); };
        const ScreenSculpt::Weight hard = [along](uint32_t v) { return std::sin(25.0f * along(v)) > 0.0f ? 1.0f : 0.0f; };
        const ScreenSculpt::Weight covered = [along](uint32_t v) { return std::sin(17.0f * along(v)) > 0.3f ? -1.0f : 1.0f; };
        const char* name = mesh == &ring ? "ring" : "folds";
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
            std::printf("soft mask: ");
            against(*mesh, name, type, 0.25f, 60, 0.0f, 10, 3, soft);
            std::printf("hard mask: ");
            against(*mesh, name, type, 0.25f, 60, 0.0f, 10, 3, hard);
            std::printf("covered: ");
            against(*mesh, name, type, 0.25f, 60, 0.0f, 10, 3, {}, covered);
            std::printf("soft mask and covered, to and fro: ");
            against(*mesh, name, type, 0.08f, 600, 0.16f, 100, 3, soft, covered);
        }
    }

}

// A plane's point as at() carries it against the same point through every dab, to the bit: past a dab's reach a mask's edge still turns a normal.
TEST(mesh_ray_points_are_carried_to_the_bit_at_a_masks_edge) {
    const Mesh start = makeTorus(640, 2.0f);
    BVH tree;
    tree.build(start);
    const ScreenSculpt::Weight soft = [&](uint32_t v) { return 0.5f + 0.45f * std::sin(60.0f * std::atan2(start.positions[v].z, start.positions[v].x)); };
    MeshRay ray;
    ray.begin(start, tree, soft);
    std::vector<ScreenSculpt::OnMesh> dabs;
    for (int k = 0; k < 48; ++k) { // sixteen at one place: a block's ball is just their reach
        const size_t v = size_t(k / 16) * start.vertexCount() / 7;
        DabParams p;
        p.center = start.positions[v], p.viewDir = -start.normals[v], p.radius = 0.5f, p.strength = 1.0f;
        ScreenSculpt::OnMesh d;
        d.kernel = PlaneKernel::forDab(BrushType::Clay, p, start.normals[v], start.positions[v]);
        dabs.push_back(d);
        ray.add(d);
    }
    size_t differ = 0, turned = 0;
    for (uint32_t v = 0; v < uint32_t(start.vertexCount()); ++v) {
        ScreenSculpt::Point p{start.positions[v], start.positions[v], start.normals[v], soft(v), v, 0.0f};
        const glm::vec3 lean = weightLeans(start, soft, v);
        for (const ScreenSculpt::OnMesh& d : dabs) d.carry(p, 1.0f, lean);
        const MeshRay::At& at = ray.at(v);
        differ += std::memcmp(&at.x, &p.x, sizeof p.x) != 0 || std::memcmp(&at.normal, &p.normal, sizeof p.normal) != 0;
        turned += p.normal != start.normals[v] && p.x == start.positions[v];
    }
    std::printf("at(): %zu points, %zu differ, %zu turned without moving\n", start.vertexCount(), differ, turned);
    CHECK(differ == 0);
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

namespace {

// A ring with a Micro level on it whose heights go up and down along it: `high`, one wave every `wave`.
Mesh rippled(int segments, float high, float wave) {
    Mesh m = makeTorus(segments, 2.0f);
    std::string error;
    CHECK(microDivide(m, 2, error));
    MicroMesh& mm = mutableMicro(m);
    mm.ensureTopology(m);
    mm.widen(1.5f * high);
    MicroTriangle T;
    for (uint32_t t = 0; t < mm.baseTriangles; ++t) {
        T.set(m, t, mm.n);
        int most = 0;
        for (uint32_t j = 0, idx = 0; j <= mm.n; ++j)
            for (uint32_t i = 0; i + j <= mm.n; ++i, ++idx) {
                glm::vec3 at, normal;
                T.eval(i, j, at, normal);
                const int q = int(std::lround(high * std::sin(6.2831853f * 0.7f * std::atan2(at.z, at.x) / wave) / mm.step)); // (0.7: the ring's radius)
                mm.disp[size_t(t) * mm.samples + idx] = int16_t(q), most = std::max(most, std::abs(q));
            }
        mm.triRange[t] = uint16_t(most), mm.rangeMax = std::max(mm.rangeMax, uint16_t(most));
    }
    mm.markAllDirty(), mm.changed();
    return m;
}

} // namespace

// On a Micro level the ray meets the surface where it is shown: against surfaceRaycast on the same level really taken through the dabs, its base's normals made
// new after each. What is off is told apart: `turn` = the ray's corners against the corners shown by then (a height turns with its normal, the ray's corner keeps
// the way it had), `between` = those corners against every height (what stands between them isn't in the ray), `jump` = the same line of sight before and after
// the first dab where that dab didn't reach (before it the ray is the level's own). Ten strokes: each a ray of its own on what the last one left.
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown) {
    struct Off {
        std::vector<double> all;
        size_t over = 0;
        void add(double e) { all.push_back(e), over += e > 0.01; }
        double at(double share) {
            if (all.empty()) return 0.0;
            std::sort(all.begin(), all.end());
            return all[std::min(all.size() - 1, size_t(double(all.size()) * share))];
        }
    };
    for (const float radius : {0.12f, 0.25f})
        for (const int kind : {0, 1, 2, 3}) { // waves of 2 radii, 1, a quarter, all .3 radii high; and of 3 base edges, half as high
            const float edge = 6.2831853f * 0.7f / 640.0f, wave = kind == 0 ? 2.0f * radius : kind == 1 ? radius : kind == 2 ? 0.25f * radius : 3.0f * edge, high = kind == 3 ? 0.5f * wave : 0.3f * radius;
            for (const BrushType type : {BrushType::Standard, BrushType::Clay}) {
                Mesh bent = rippled(640, high, wave);
                mutableMicro(bent).bulgeMax += radius; // (the check's own ray finds its triangles by this bound: made for the surface before the dabs)
                BVH bentTree;
                bentTree.build(bent);
                for (int stroke = 1; stroke <= (kind < 2 ? 10 : 1); ++stroke) {
                    const Mesh start = bent;
                    const Shown shown(start);
                    CHECK(shown.micro);
                    BVH tree;
                    tree.build(start);
                    MeshRay ray, boxes;
                    const auto t0 = std::chrono::steady_clock::now();
                    ray.begin(start, tree);
                    const double press = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                    boxes.begin(start, tree);
                    if (stroke == 1) CHECK(boxes.outside() == 0);
                    boxes.begin(start, tree);
                    Off ours, turn, between, jump;
                    size_t rays = 0, differ = 0, only = 0, first = 0, plain = 0;
                    const bool print = stroke == 1 || stroke == 10;
                    for (int k = 0; k < 43; ++k) {
                        const float at = -0.4f + 0.15f * radius * float(k);
                        const glm::vec3 way = glm::normalize(glm::vec3(0.1f, -1.0f, 0.15f)), from = glm::vec3(0.7f * std::cos(at), 0.0f, 0.7f * std::sin(at)) - way * 3.0f;
                        std::vector<glm::vec3> eyes;
                        for (int i = -3; i <= 3; ++i)
                            for (int j = -3; j <= 3; ++j) eyes.push_back(from + glm::vec3(0.45f * radius * float(i), 0.0f, 0.45f * radius * float(j)));
                        const auto apart = [&](const RayHit& a, const RayHit& b) { return double(glm::distance(a.position, b.position)) / double(radius); };
                        if (print && (k < 3 || k % 6 == 0)) {
                            Mesh corners = bent; // the triangles alone, each corner where it is shown by now
                            const Shown now(bent);
                            for (uint32_t v = 0; v < bent.vertexCount(); ++v) corners.positions[v] = now(v);
                            corners.micro.reset();
                            BVH cornerTree;
                            cornerTree.build(corners);
                            for (const glm::vec3& o : eyes) {
                                RayHit x, y, z, c;
                                const bool there = ray.cast(o, way, x), truly = surfaceRaycast(bent, bentTree, o, way, y);
                                ++rays;
                                if (there != truly) {
                                    ++differ, only += there;
                                    continue;
                                }
                                if (!there) continue;
                                ours.add(apart(x, y));
                                if (k == 0) first += apart(x, y) != 0.0;
                                if (bentTree.raycast(bent, o, way, z)) plain += apart(z, y) > 0.01;
                                if (k > 0 && cornerTree.raycast(corners, o, way, c)) turn.add(apart(x, c)), between.add(apart(c, y));
                            }
                        }
                        RayHit a;
                        if (!ray.cast(from, way, a)) continue;
                        std::vector<RayHit> was(eyes.size());
                        std::vector<char> hit(eyes.size(), 0);
                        if (k == 0)
                            for (size_t i = 0; i < eyes.size(); ++i) hit[i] = ray.cast(eyes[i], way, was[i]);
                        DabParams p;
                        p.center = a.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                        ScreenSculpt::OnMesh d;
                        d.kernel = PlaneKernel::forDab(type, p, a.normal, a.position);
                        ray.add(d), boxes.add(d);
                        if (k == 0)
                            for (size_t i = 0; i < eyes.size(); ++i) {
                                RayHit x;
                                if (hit[i] && glm::distance(was[i].position, d.kernel.center) > 1.15f * d.reach() && ray.cast(eyes[i], way, x)) jump.add(apart(x, was[i]));
                            }
                        const Shown now(bent);
                        std::vector<glm::vec3> moves(bent.vertexCount(), glm::vec3(0.0f));
                        for (uint32_t v = 0; v < bent.vertexCount(); ++v) d.offset(ScreenSculpt::Point{now(v), shown(v), bent.normals[v], 1.0f, v, 0.0f}, moves[v]);
                        for (uint32_t v = 0; v < bent.vertexCount(); ++v) bent.positions[v] += moves[v];
                        bent.recomputeAllNormals();
                        bentTree.refitAll(bent);
                    }
                    if (!print) continue;
                    const size_t out = boxes.outside();
                    std::printf("  brush %d radius %.2f (%.0f base edges), waves of %.1f edges, %.2f high, stroke %d: %zu rays, hit or miss differs on %zu (only the ray hits: %zu), over .01 r on %zu (the bare base: %zu), p99 %.4f r, worst %.4f\n"
                                "      turn over on %zu, p99 %.4f, worst %.4f | between over on %zu, p99 %.4f, worst %.4f | jump after the first dab over on %zu of %zu, worst %.4f | before it %zu off; %zu corners outside; begin() %.2f ms\n",
                                int(type), double(radius), double(radius / edge), double(wave / edge), double(high / edge), stroke, rays, differ, only, ours.over, plain, ours.at(0.99), ours.at(1.0),
                                turn.over, turn.at(0.99), turn.at(1.0), between.over, between.at(0.99), between.at(1.0), jump.over, jump.all.size(), jump.at(1.0), first, out, press);
                    std::fflush(stdout);
                    CHECK(jump.all.size() > 0 && turn.all.size() > 0);
                    CHECK(first == 0);
                    CHECK(out == 0);
                    CHECK(differ == 0);
                    CHECK(ours.over == 0);
                    CHECK(jump.over == 0);
                    // at() is the planes' and stays the base's point, as before.
                    MeshRay none;
                    none.begin(start, tree);
                    for (uint32_t v = 0; v < start.vertexCount(); v += 997) CHECK(none.at(v).x == start.positions[v]);
                }
            }
        }
}

// The judge of the ray's boxes on a level: many rays over ripples .3 radii high, none may meet another place than every corner through every dab. (A box that
// left a height out would lose a triangle without a word.)
TEST(mesh_ray_on_a_micro_level_loses_no_triangle) {
    for (const float radius : {0.12f, 0.25f})
        for (const float wave : {2.0f, 1.0f, 0.25f}) {
            const Mesh level = rippled(640, 0.3f * radius, wave * radius);
            for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch}) {
                std::printf("ripples of %.2f r: ", double(wave));
                against(level, "level", type, radius, 43, 0.0f, 6, 12);
            }
            std::printf("ripples of %.2f r, to and fro: ", double(wave));
            against(level, "level", BrushType::Clay, radius, 200, 2.0f * radius, 40, 12);
        }
}

// A Micro stroke moves heights, not the mesh's points: who borrowed the mesh for a stroke's places must hear of it all the same.
TEST(picture_pick_lets_go_of_a_level_whose_heights_changed) {
    Mesh m = rippled(64, 0.02f, 0.3f);
    BVH tree;
    tree.build(m);
    const PicturePick picker(PicturePickFrom{}, m, tree);
    CHECK(picker.holds());
    MicroMesh& mm = mutableMicro(m);
    mm.disp[5] = int16_t(mm.disp[5] + 1);
    mm.markDirty(0);
    mm.changed();
    CHECK(!picker.holds());
    const PicturePick again(PicturePickFrom{}, m, tree);
    CHECK(again.holds());
    m.micro.reset(); // the level gone
    CHECK(!again.holds());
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

// The same on a Micro level with ripples .3 radii high: its points begin where they are shown, so what a box began with has to hold those. Every corner stays in its
// boxes, and no ray may meet another place.
TEST(mesh_ray_clay_built_up_on_a_micro_level) {
    for (const float radius : {0.12f, 0.25f})
        for (const float wave : {1.0f, 0.25f}) {
            const Mesh level = rippled(640, 0.3f * radius, wave * radius);
            const Shown shown(level);
            BVH tree;
            tree.build(level);
            for (const bool invert : {false, true}) {
                MeshRay ray;
                ray.begin(level, tree);
                for (int k = 0; k < 200; ++k) {
                    const float at = -0.4f + 0.05f * radius * float(k % 20);
                    const glm::vec3 way(0.0f, -1.0f, 0.0f), from(0.7f * std::cos(at), 3.0f, 0.7f * std::sin(at));
                    RayHit hit;
                    if (!ray.cast(from, way, hit)) continue;
                    DabParams p;
                    p.center = hit.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f, p.invert = invert, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                    ScreenSculpt::OnMesh d;
                    d.kernel = PlaneKernel::forDab(BrushType::Clay, p, hit.normal, hit.position);
                    ray.add(d);
                }
                MeshRay fresh; // (outside() wants boxes no ray has drawn in: the same dabs on a ray that cast none)
                fresh.begin(level, tree);
                for (const ScreenSculpt::OnMesh& d : ray.dabs()) fresh.add(d);
                const size_t out = fresh.outside();
                std::printf("boxes: clay on one place%s of a level, radius %.2f, waves of %.2f r: %zu dabs, %zu corners outside\n", invert ? " inverted" : "", double(radius), double(wave), ray.dabs().size(), out);
                CHECK(ray.dabs().size() > 150);
                CHECK(out == 0);
                std::printf("ripples of %.2f r, clay on one place: ", double(wave));
                against(level, "level", BrushType::Clay, radius, 200, 0.6f * radius, 40, 12, {}, {}, invert);
            }
        }
}
