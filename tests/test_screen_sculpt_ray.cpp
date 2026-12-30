// MeshRay against every point through every dab.
#include "ScreenSculptLevel.h"
#include "TestHarness.h"
#include "app/PicturePick.h"
#include "core/Symmetry.h"
#include "core/BVH.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptRay.h"
#include "core/ScreenSculptRide.h"
#include "core/ShownPoint.h"
#include "core/RayTriangle.h"
#include "core/ThreadPool.h"
#include "core/ScreenSculptRayBoxes.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

using namespace sf;

namespace {

// The yardstick on a Micro level: every fine triangle near a bundle of lines (all within `wide` of the first one's, all one way), each asked of each line. No tree, no
// bound, and nothing it gives up on.
class Brute {
public:
    Brute(const Mesh& m, const glm::vec3& from, const glm::vec3& way, float wide) : way_(way) {
        const uint32_t n = m.micro->n;
        std::vector<std::vector<glm::vec3>> parts((m.triangleCount() + 4095) / 4096);
        poolFor(m.triangleCount(), [&](size_t b, size_t e) {
            std::vector<glm::vec3> p(m.micro->samples);
            for (size_t t = b; t < e; ++t) {
                bool near = false;
                for (uint32_t j = 0, k = 0; j <= n; ++j)
                    for (uint32_t i = 0; i + j <= n; ++i, ++k) {
                        p[k] = microPoint(m, uint32_t(t), i, j);
                        near = near || glm::length(glm::cross(p[k] - from, way)) < wide;
                    }
                if (!near) continue;
                const auto at = [&](uint32_t i, uint32_t j) { return p[MicroMesh::index(i, j, n)]; };
                auto& out = parts[b / 4096];
                for (uint32_t j = 0; j < n; ++j)
                    for (uint32_t i = 0; i + j < n; ++i) {
                        out.insert(out.end(), {at(i, j), at(i + 1, j), at(i, j + 1)});
                        if (i + j + 1 < n) out.insert(out.end(), {at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
                    }
            }
        }, 4096);
        for (const auto& p : parts) corners_.insert(corners_.end(), p.begin(), p.end());
    }
    bool cast(const glm::vec3& from, glm::vec3& at) const {
        std::vector<float> best((corners_.size() / 3 + 8191) / 8192, 1e30f);
        poolFor(corners_.size() / 3, [&](size_t b, size_t e) {
            for (size_t t = b; t < e; ++t) {
                RayTriangleHit hit;
                if (rayTriangle(from, way_, corners_[3 * t], corners_[3 * t + 1], corners_[3 * t + 2], hit) && hit.t > 0.0f) best[b / 8192] = std::min(best[b / 8192], hit.t);
            }
        }, 8192);
        const float t = best.empty() ? 1e30f : *std::min_element(best.begin(), best.end());
        at = from + way_ * t;
        return t < 1e30f;
    }

private:
    std::vector<glm::vec3> corners_;
    glm::vec3 way_;
};

// A ray's answers beside the yardstick's, in the brush's radii.
struct Beside {
    size_t rays = 0, differ = 0, over = 0, sheer = 0; // sheer: of those apart, the surface a hundredth of the radius beside the line is as far off
    std::vector<double> all;
    void add(MeshRay& ray, const Brute& brute, const glm::vec3& o, const glm::vec3& way, float radius) {
        RayHit x;
        glm::vec3 y;
        const bool there = ray.cast(o, way, x), truly = brute.cast(o, y);
        ++rays;
        if (!there && !truly) return;
        const double e = there && truly ? double(glm::distance(x.position, y)) / double(radius) : 0.0;
        if (there && truly) all.push_back(e);
        if (there == truly && !(e > 0.01)) return;
        there == truly ? ++over : ++differ;
        glm::vec3 a, b;
        PlaneKernel::tangents(way, a, b);
        float least = 1e30f, most = -1e30f;
        bool none = !truly;
        for (const glm::vec3& side : {a, b, -a, -b}) {
            glm::vec3 z;
            if (brute.cast(o + side * (0.01f * radius), z)) least = std::min(least, glm::dot(z - o, way)), most = std::max(most, glm::dot(z - o, way));
            else none = true;
        }
        if (truly) least = std::min(least, glm::dot(y - o, way)), most = std::max(most, glm::dot(y - o, way));
        if (!there) sheer += none;
        else if (const float t = glm::dot(x.position - o, way); most > -1e30f) sheer += t >= least - 0.01f * radius && t <= most + 0.01f * radius;
    }
    double at(double share) {
        if (all.empty()) return 0.0;
        std::sort(all.begin(), all.end());
        return all[std::min(all.size() - 1, size_t(double(all.size()) * share))];
    }
};

// What the lay's own code has made of the level so far: all of the mesh's points were given to it, in order.
void takeLaid(Mesh& m, const Ride& ride) {
    for (size_t i = 0; i < ride.who.size(); ++i) m.positions[ride.who[i]] = ride.feet[i];
    m.recomputeAllNormals();
}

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
    const Shown shown(start);
    Mesh bent = start, asLaid = start; // (on a Micro level the ray is judged by what the lay makes of it; how far that is from every dab on the level itself is the lay's matter)
    Beside beside;                     // (there)
    // There, dab by dab: how many rays are off, and the points the lay takes along beside the level's own.
    std::vector<double> casts;
    std::optional<Ride> ride;
    std::string perDab;
    float laid = 0.0f;
    if (shown.micro) {
        std::vector<uint32_t> every1(start.vertexCount());
        std::iota(every1.begin(), every1.end(), 0u);
        if (!weight && !atReach) ride.emplace(start, std::vector<float>{}, every1);
    }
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
        casts.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()), ms += casts.back();
        const bool check = k % every == 0 || k + 1 == dabs || (close > 0 && k >= close && k % 10 == 0); // (`close`: every tenth dab from there on)
        const size_t before = beside.differ + beside.over;
        if (check) {
            if (stale && !shown.micro) bentTree.refitAll(bent), stale = false;
            std::optional<Brute> brute;
            if (shown.micro) {
                CHECK(ride.has_value()); // (no test holds a level's points back)
                takeLaid(asLaid, *ride);
                brute.emplace(asLaid, from, way, 2.2f * radius);
            }
            for (int i = -side; i <= side; ++i)
                for (int j = -side; j <= side; ++j) {
                    const glm::vec3 o = from + glm::vec3(1.35f * radius * float(i) / float(side), 0.0f, 1.35f * radius * float(j) / float(side));
                    ++rays;
                    if (brute) {
                        beside.add(ray, *brute, o, way, radius);
                        continue;
                    }
                    RayHit x, y;
                    const bool there = ray.cast(o, way, x), truly = bentTree.raycast(bent, o, way, y);
                    if (there != truly) ++differ;
                    else if (there) {
                        const double e = std::abs(x.t - y.t) / radius;
                        worst = std::max(worst, e), over += e > 1e-4;
                    }
                }
        }
        if (check && shown.micro) {
            char at[96];
            std::snprintf(at, sizeof at, " | after %d: %zu (lay %.5f r)", k, beside.differ + beside.over - before, double(laid / radius));
            perDab += at;
        }
        if (!hitA) continue;
        // (the dab lands where the ray hit: its place needn't be checked here to be a fair dab)
        ScreenSculpt::OnMesh d;
        DabParams p;
        p.center = a.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f;
        p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
        p.invert = invert;
        d.kernel = PlaneKernel::forDab(type, p, a.normal, a.position);
        if (shown.micro) {
            ray.add(d);
            dabbed(bent, keeps, d, weight);
            if (ride) {
                ride->through(std::span(&d, 1));
                for (size_t i = 0; i < ride->who.size(); ++i) laid = std::max(laid, glm::distance(ride->feet[i], bent.positions[ride->who[i]]));
            }
            continue;
        }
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
    if (shown.micro) {
        std::printf("%s brush %d radius %.2f, %d dabs: %zu rays, against every fine triangle: hit or miss differs on %zu, over .01 r on %zu (of both, %zu where it is sheer), p99 %.5f r, worst %.5f r; pen's cast %.3f ms a dab\n", name, int(type), double(radius),
                    dabs, rays, beside.differ, beside.over, beside.sheer, beside.at(0.99), beside.at(1.0), ms / double(dabs));
        std::printf("    rays off, and the lay's own points%s\n    the lay's own points %.6f r off at most%s; %u leaves opened, %u points taken through a dab\n", perDab.c_str(), double(laid / radius), ride ? "" : " (not asked)", ray.work().y, ray.work().z);
        std::sort(casts.begin(), casts.end());
        std::printf("    pen's cast median %.3f ms, 95th %.3f, most %.3f\n", casts[casts.size() / 2], casts[casts.size() * 95 / 100], casts.back());
        std::fflush(stdout);
        CHECK(beside.differ + beside.over == 0);
        return;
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

// A whole stroke on the level itself, every dab whole. Begun one float step off (`nudge` 1..4: the odd or the even points, out or in) it shows how far such a stroke
// parts from itself by rounding alone.
struct WholeStroke {
    Mesh mesh;
    std::vector<glm::vec3> keeps;
    WholeStroke(const Mesh& start, int nudge) : mesh(start), keeps(start.vertexCount(), ScreenSculpt::Point{}.from) {
        if (nudge == 0) return;
        for (uint32_t v = uint32_t(nudge & 1); v < mesh.vertexCount(); v += 2) mesh.positions[v] *= nudge < 3 ? 1.0f + 1.2e-7f : 1.0f - 1.2e-7f;
    }
};

} // namespace

// On a Micro level the ray meets the heights where a stroke laid so far leaves them: against every fine triangle of what the lay's own code makes of the level. `mesh`: how
// often the mesh's own ray is as far off there (it gives up where a line misses the bare base). `still`: the same line before and after the first dab, where that dab didn't
// reach. Ten strokes: each a ray of its own on what the last one left. Then the stroke is laid in one, and the last ray meets that.
// Without `all`: the wide brush, one `only`, on waves of one `sort`.
static void meetsWhatIsShown(bool all, BrushType only = BrushType::Standard, int sort = 0) {
    for (const float radius : {0.12f, 0.25f})
        for (const int kind : {0, 1, 2, 3}) {
            if (!all && (radius < 0.2f || kind != sort)) continue;
            // waves of 2 radii, 1, a quarter, all .3 radii high; and of 3 base edges, half as high
            const float edge = 6.2831853f * 0.7f / 640.0f, wave = kind == 0 ? 2.0f * radius : kind == 1 ? radius : kind == 2 ? 0.25f * radius : 3.0f * edge, high = kind == 3 ? 0.5f * wave : 0.3f * radius;
            for (const BrushType type : {BrushType::Standard, BrushType::Clay}) {
                if (!all && type != only) continue;
                const int last = kind > 1 ? 1 : all ? 10 : 2;
                Mesh bent = rippled(640, high, wave);
                BVH bentTree;
                bentTree.build(bent);
                for (int stroke = 1; stroke <= last; ++stroke) {
                    const Mesh start = bent;
                    const Shown shown(start);
                    CHECK(shown.micro);
                    BVH tree;
                    tree.build(start);
                    MeshRay ray, boxes;
                    ray.begin(start, tree);
                    boxes.begin(start, tree);
                    if (stroke == 1) CHECK(boxes.outside() == 0);
                    boxes.begin(start, tree);
                    Beside ours;
                    size_t meshRay = 0, stillOver = 0, stills = 0, went = 0;
                    const bool print = stroke == 1 || stroke == last;
                    std::vector<double> casts;
                    // And the lay's own code beside the level, dab for dab.
                    std::vector<uint32_t> every(start.vertexCount());
                    std::iota(every.begin(), every.end(), 0u);
                    Ride ride(start, {}, every);
                    Mesh asLaid = start;
                    float laid = 0.0f;
                    int laidFrom = 0;
                    // And whole strokes: how far the lay is from the yardstick's, beside how far the yardstick is from its own begun one float step off (Clay).
                    std::vector<WholeStroke> whole;
                    if (stroke == 1)
                        for (int nudge = 0; nudge <= (type == BrushType::Clay ? 4 : 0); ++nudge) whole.emplace_back(start, nudge);
                    float apart = 0.0f, self[5] = {};
                    for (int k = 0; k <= 43; ++k) {
                        const float at = -0.4f + 0.15f * radius * float(k);
                        const glm::vec3 way = glm::normalize(glm::vec3(0.1f, -1.0f, 0.15f)), from = glm::vec3(0.7f * std::cos(at), 0.0f, 0.7f * std::sin(at)) - way * 3.0f;
                        std::vector<glm::vec3> eyes;
                        for (int i = -3; i <= 3; ++i)
                            for (int j = -3; j <= 3; ++j) eyes.push_back(from + glm::vec3(0.45f * radius * float(i), 0.0f, 0.45f * radius * float(j)));
                        RayHit a;
                        const auto t0 = std::chrono::steady_clock::now();
                        const bool met = ray.cast(from, way, a);
                        casts.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                        if (print && (k < 3 || k % 6 == 0 || k == 43)) {
                            takeLaid(asLaid, ride);
                            bentTree.refitAll(asLaid);
                            const Brute brute(asLaid, from, way, 2.2f * radius);
                            for (const glm::vec3& o : eyes) {
                                ours.add(ray, brute, o, way, radius);
                                RayHit x;
                                glm::vec3 y;
                                const bool there = surfaceRaycast(asLaid, bentTree, o, way, x), truly = brute.cast(o, y);
                                meshRay += there != truly || (truly && glm::distance(x.position, y) > 0.01f * radius);
                            }
                        }
                        if (!met || k == 43) continue;
                        std::vector<RayHit> was(eyes.size());
                        std::vector<char> hit(eyes.size(), 0);
                        if (k == 0)
                            for (size_t i = 0; i < eyes.size(); ++i) hit[i] = ray.cast(eyes[i], way, was[i]);
                        DabParams p;
                        p.center = a.position, p.viewDir = way, p.radius = radius, p.strength = 1.0f, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                        ScreenSculpt::OnMesh d;
                        d.kernel = PlaneKernel::forDab(type, p, a.normal, a.position);
                        ray.add(d), boxes.add(d);
                        // Dab for dab from one state: the level as the lay has it so far, dabbed whole, against the lay's own next dab, which carries its points, normals and
                        // heights from dab to dab. (Not two whole strokes: Clay on a steep wall pulls a point nearer and then harder, so the last bit of a float grows to .04 r.)
                        takeLaid(asLaid, ride);
                        std::vector<glm::vec3> keeps(start.vertexCount(), ScreenSculpt::Point{}.from);
                        if (!ride.from.empty())
                            for (size_t s = 0; s < ride.who.size(); ++s) keeps[ride.who[s]] = ride.from[s];
                        dabbed(asLaid, keeps, d);
                        ride.through(std::span(&d, 1));
                        if (k == 0 && print) { // where the dab didn't reach, the ray stays, unless what is shown there went along (a height swings with the base beside it)
                            takeLaid(asLaid, ride);
                            const Brute now(asLaid, from, way, 2.2f * radius);
                            for (size_t i = 0; i < eyes.size(); ++i) {
                                if (!hit[i] || glm::distance(was[i].position, d.kernel.center) <= 1.15f * d.reach()) continue;
                                RayHit x;
                                glm::vec3 y;
                                const bool met = ray.cast(eyes[i], way, x), truly = now.cast(eyes[i], y);
                                ++stills;
                                const bool moved = !met || glm::distance(x.position, was[i].position) > 0.01f * radius;
                                went += moved, stillOver += moved && (met != truly || (met && glm::distance(x.position, y) > 0.01f * radius));
                            }
                        }
                        for (size_t s = 0; s < ride.who.size(); ++s)
                            if (const float by = glm::distance(ride.feet[s], asLaid.positions[ride.who[s]]); by > laid) laid = by, laidFrom = k + 1;
                        for (WholeStroke& w : whole) dabbed(w.mesh, w.keeps, d);
                        if (!whole.empty())
                            for (size_t s = 0; s < ride.who.size(); ++s) apart = std::max(apart, glm::distance(ride.feet[s], whole[0].mesh.positions[ride.who[s]]));
                        for (size_t n = 1; n < whole.size(); ++n)
                            for (size_t v = 0; v < start.vertexCount(); ++v) self[n] = std::max(self[n], glm::distance(whole[n].mesh.positions[v], whole[0].mesh.positions[v]));
                    }
                    CHECK(laid < 1e-5f * radius);
                    if (!whole.empty()) {
                        const float most = *std::max_element(self, self + 5), ceiling = std::max(1e-4f * radius, 1.5f * most);
                        std::printf("  brush %d radius %.2f, waves of %.1f edges, whole stroke: the lay %.6f r from the yardstick, ceiling %.6f; the yardstick from itself begun one float step off: %.6f %.6f %.6f %.6f\n", int(type), double(radius),
                                    double(wave / edge), double(apart / radius), double(ceiling / radius), double(self[1] / radius), double(self[2] / radius), double(self[3] / radius), double(self[4] / radius));
                        CHECK(apart <= ceiling);
                    }
                    takeLaid(asLaid, ride);
                    bent = asLaid;
                    if (!print) continue;
                    const size_t out = boxes.outside();
                    std::sort(casts.begin(), casts.end());
                    std::printf("  brush %d radius %.2f (%.0f base edges), waves of %.1f edges, %.2f high, stroke %d: %zu rays, hit or miss differs on %zu, over .01 r on %zu (of both, %zu where it is sheer), p99 %.4f r, worst %.4f | the mesh's own ray: %zu | still over on %zu of %zu (%zu went along)"
                                " | the lay's next dab %.8f r off at most (dab %d); %zu corners outside; pen's cast median %.3f ms, 95th %.3f; %u nodes, %u leaves opened, %u points taken through a dab\n",
                                int(type), double(radius), double(radius / edge), double(wave / edge), double(high / edge), stroke, ours.rays, ours.differ, ours.over, ours.sheer, ours.at(0.99), ours.at(1.0), meshRay, stillOver, stills, went,
                                double(laid / radius), laidFrom, out,
                                casts[casts.size() / 2], casts[casts.size() * 95 / 100], ray.work().x, ray.work().y, ray.work().z);
                    std::fflush(stdout);
                    CHECK(stills > 0);
                    CHECK(stillOver == 0);
                    CHECK(out == 0);
                    CHECK(ours.differ + ours.over == 0);
                    // at() is the planes' and stays the base's point, as before.
                    MeshRay none;
                    none.begin(start, tree);
                    for (uint32_t v = 0; v < start.vertexCount(); v += 997) CHECK(none.at(v).x == start.positions[v]);
                }
            }
        }
    ScreenSculpt::OnMesh::tryKeep = true;
}
// (four, each a ctest entry of its own, CMakeLists.txt: as one it took 329 of its shard's 600 s on GitHub, and another test ran out of time, 12-29)
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown_standard_wide_waves) { meetsWhatIsShown(false, BrushType::Standard, 0); }
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown_standard_fine_waves) { meetsWhatIsShown(false, BrushType::Standard, 3); }
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown_clay_wide_waves) { meetsWhatIsShown(false, BrushType::Clay, 0); }
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown_clay_fine_waves) { meetsWhatIsShown(false, BrushType::Clay, 3); }
TEST(nightly_mesh_ray_on_a_micro_level_meets_what_is_shown) { meetsWhatIsShown(true); } // (4 min on GitHub)

// The judge of the ray's boxes on a level: many rays over ripples .3 radii high, none may meet another place than all the fine triangles have it. (A box that
// left a height out would lose a triangle without a word.)
// `one`: this brush alone; else all four and Clay to and fro (nightly).
static void losesNoTriangle(std::optional<BrushType> one, float radius, std::initializer_list<float> waves) {
    for (const float wave : waves) {
        const Mesh level = rippled(640, 0.3f * radius, wave * radius);
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch}) {
            if (one && type != *one) continue;
            std::printf("ripples of %.2f r: ", double(wave));
            against(level, "level", type, radius, 43, 0.0f, 6, 12);
        }
        if (one) continue;
        std::printf("ripples of %.2f r, to and fro: ", double(wave));
        against(level, "level", BrushType::Clay, radius, 200, 2.0f * radius, 40, 12);
    }
}
// (two: in one they took 143 s on GitHub, 12-29)
TEST(mesh_ray_on_a_micro_level_loses_no_triangle_clay) { losesNoTriangle(BrushType::Clay, 0.25f, {0.25f}); }
TEST(mesh_ray_on_a_micro_level_loses_no_triangle_pinch) { losesNoTriangle(BrushType::Pinch, 0.25f, {0.25f}); }
// (three: in one it took 9 min on GitHub, the wide brush alone as long on a slow runner)
TEST(nightly_mesh_ray_on_a_micro_level_loses_no_triangle_small_brush) { losesNoTriangle(std::nullopt, 0.12f, {2.0f, 1.0f, 0.25f}); }
TEST(nightly_mesh_ray_on_a_micro_level_loses_no_triangle_wide_brush_long_waves) { losesNoTriangle(std::nullopt, 0.25f, {2.0f}); }
TEST(nightly_mesh_ray_on_a_micro_level_loses_no_triangle_wide_brush_short_waves) { losesNoTriangle(std::nullopt, 0.25f, {1.0f, 0.25f}); }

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
static void clayBuiltUp(bool all) {
    for (const float radius : {0.12f, 0.25f})
        for (const float wave : {1.0f, 0.25f}) {
            if (!all && (radius > 0.2f || wave != 0.25f)) continue;
            const Mesh level = rippled(640, 0.3f * radius, wave * radius);
            const Shown shown(level);
            BVH tree;
            tree.build(level);
            for (const bool invert : {false, true}) {
                if (invert && !all) continue;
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
TEST(mesh_ray_clay_built_up_on_a_micro_level) { clayBuiltUp(false); }
TEST(nightly_mesh_ray_clay_built_up_on_a_micro_level) { clayBuiltUp(true); }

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

// The points round a dab are looked for in nodes of some hundred points, not down to the leaves: every node met has its box brought through all the dabs of the stroke,
// on one thread, and a small brush on a very fine mesh met so many of them that its later dabs took a tenth of a second. Who is in the ball stays the same.
TEST(mesh_ray_points_round_a_dab_are_found_without_opening_every_node) {
    const Mesh mesh = makeTorus(1400, 2.0f);
    BVH tree;
    tree.build(mesh);
    while (!tree.advanceVertexOwners(mesh, 0.0)) {}
    CHECK(tree.ownsFor(mesh));
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        constexpr size_t kFew[] = {0, 128, 512, MeshRay::kUnopened}; // (0: down to the leaves; the last is what the app asks)
        constexpr size_t kWays = std::size(kFew);
        MeshRay rays[kWays];
        for (MeshRay& ray : rays) ray.begin(mesh, tree, {});
        const size_t first = mesh.vertexCount() / 3;
        const glm::vec3 start = mesh.positions[first], n0 = mesh.normals[first];
        const glm::vec3 along = glm::normalize(glm::cross(n0, std::abs(n0.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
        const float r = 0.12f;
        size_t inside = 0;
        struct {
            size_t nodes = 0, widened = 0, looked = 0, listed = 0, missing = 0, twice = 0; // the most in a dab; the last three in all
            MeshRay::Walked last;
        } of[kWays];
        for (int k = 0; k < 34; ++k) {
            const glm::vec3 center = start + along * (0.15f * r * float(k));
            std::vector<uint32_t> finest, points;
            for (size_t w = 0; w < kWays; ++w) {
                std::atomic<size_t> looked{0};
                const auto keep = [&](uint32_t v) { return looked.fetch_add(1, std::memory_order_relaxed), v % 8 == 0; }; // (as where only some of the points are asked)
                rays[w].within(center, 1.5f * r, keep, points, kFew[w]);
                std::sort(points.begin(), points.end());
                of[w].twice += std::adjacent_find(points.begin(), points.end()) != points.end();
                if (w == 0) {
                    finest = points;
                    std::erase_if(finest, [&](uint32_t v) { return !(glm::distance(rays[0].place(v), center) < 1.5f * r); });
                    inside += finest.size();
                }
                for (const uint32_t v : finest) of[w].missing += !std::binary_search(points.begin(), points.end(), v);
                const MeshRay::Walked now = rays[w].walked();
                of[w].nodes = std::max(of[w].nodes, now.nodes - of[w].last.nodes), of[w].widened = std::max(of[w].widened, now.widened - of[w].last.widened);
                of[w].last = now, of[w].looked = std::max(of[w].looked, looked.load()), of[w].listed += points.size();
            }
            DabParams p;
            p.center = center, p.viewDir = -n0, p.radius = r, p.strength = 0.8f, p.strokeDelta = along;
            ScreenSculpt::OnMesh d;
            d.kernel = PlaneKernel::forDab(brush, p, n0, center);
            for (MeshRay& ray : rays) ray.add(d);
        }
        for (size_t w = 0; w < kWays; ++w) {
            std::printf("  %s, nodes of %zu points not opened: at most %zu nodes met, %zu boxes through a dab, %zu points looked at; %zu listed, %zu in the ball, %zu missing\n", brushName(brush), kFew[w], of[w].nodes,
                        of[w].widened, of[w].looked, of[w].listed, inside, of[w].missing);
            CHECK(of[w].missing == 0 && of[w].twice == 0);
        }
        CHECK(inside > 1000);
        CHECK(of[kWays - 1].nodes * 12 < of[0].nodes && of[kWays - 1].widened * 12 < of[0].widened); // (fixed for nodes of 256 points; 15 was for 512)
        CHECK(of[kWays - 1].looked < of[0].looked * 3 / 2);
    }
}

// How much one ray looks at while a big brush's stroke grows: a shown dab asks where the pen is on the moved model.
TEST(mesh_ray_counts_of_one_ray_under_a_big_brush) {
    const Mesh mesh = makeTorus(1400, 2.0f);
    BVH tree;
    tree.build(mesh);
    while (!tree.advanceVertexOwners(mesh, 0.0)) {}
    for (const BrushType brush : {BrushType::Clay, BrushType::Standard}) {
        for (const float r : {0.12f, 0.25f}) { // (a wider stroke runs off the tube)
            MeshRay ray;
            ray.begin(mesh, tree, {});
            const size_t first = mesh.vertexCount() / 3;
            const glm::vec3 start = mesh.positions[first], n0 = mesh.normals[first];
            const glm::vec3 along = glm::normalize(glm::cross(n0, std::abs(n0.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
            std::printf("  %s, brush %.2f, a ray at each dab (leaves/corners/through dabs):", brushName(brush), double(r));
            size_t missed = 0, off = 0;
            MeshRay::Walked last;
            for (int k = 0; k < 12; ++k) {
                const glm::vec3 center = start + along * (0.15f * r * float(k < 7 ? k : 12 - k)); // (there and back: straight on, the wider brush leaves the tube)
                RayHit hit;
                off += !tree.raycast(mesh, center + 3.0f * n0, -n0, hit, true);
                missed += !ray.cast(center + 3.0f * n0, -n0, hit, true);
                const MeshRay::Walked now = ray.walked();
                std::printf(" %zu/%zu/%zu", now.entered - last.entered, now.corners - last.corners, now.moved - last.moved);
                last = now;
                DabParams p;
                p.center = center, p.viewDir = -n0, p.radius = r, p.strength = 0.8f, p.strokeDelta = along;
                ScreenSculpt::OnMesh d;
                d.kernel = PlaneKernel::forDab(brush, p, n0, center);
                ray.add(d);
            }
            std::printf("\n");
            std::printf("    %zu off the model, %zu missed\n", off, missed);
            CHECK(off == 0); // (else the test's own stroke left the model)
            CHECK(missed == 0);
        }
    }
}
