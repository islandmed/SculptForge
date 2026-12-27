// MeshRay against every point through every dab.
#include "TestHarness.h"
#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptRay.h"
#include "core/ScreenSculptRide.h"
#include "core/ShownPoint.h"
#include "core/RayTriangle.h"
#include "core/ThreadPool.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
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

// A dab on the level itself: each base point asked where it is seen, then the base's normals as the mesh makes them.
// `keeps`: Clay's memory, a point's own through a stroke.
void dabbed(Mesh& m, std::vector<glm::vec3>& keeps, const ScreenSculpt::OnMesh& d, const ScreenSculpt::Weight& weight = {}, bool keep = true) {
    const Shown now(m);
    std::vector<glm::vec3> moves(m.vertexCount(), glm::vec3(0.0f));
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        ScreenSculpt::Point p{now(v), keeps[v], m.normals[v], weight ? weight(v) : 1.0f, v, 0.0f};
        if (keep) d.remember(p), keeps[v] = p.from;
        d.offset(p, moves[v]);
    }
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.positions[v] += moves[v];
    m.recomputeAllNormals();
}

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

// One stroke along the top of the ring. Every `every` dabs, rays round the pen and beside it: MeshRay against every point through every dab.
// `back`: the dabs go to and fro over one place this wide (radians), 0: straight on. `side`: rays each way from the pen's.
void against(const Mesh& start, const char* name, BrushType type, float radius, int dabs, float back, int every, int side,
             const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {}, bool invert = false) {
    BVH tree;
    tree.build(start);
    MeshRay ray;
    ray.begin(start, tree, weight, atReach);
    const Shown shown(start);
    Mesh bent = start;
    Beside beside; // (on a Micro level)
    // There: the same with 1, 3 and 4 rings, dab by dab (a corner hangs on its neighbours' normals at every dab before: more dabs may want more rings), and the
    // points the lay takes along, all with their own normals.
    constexpr int kRings[3] = {1, 3, 4};
    MeshRay other[3];
    Beside others[3];
    std::optional<Ride> ride;
    std::string perDab;
    float laid = 0.0f;
    if (shown.micro) {
        for (MeshRay& o : other) o.begin(start, tree, weight, atReach);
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
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const bool check = (k % every == 0 || k + 1 == dabs);
        const auto off = [](const Beside& b) { return b.differ + b.over; };
        const size_t before[4] = {off(others[0]), off(beside), off(others[1]), off(others[2])};
        if (check) {
            if (stale && !shown.micro) bentTree.refitAll(bent), stale = false;
            std::optional<Brute> brute;
            if (shown.micro) brute.emplace(bent, from, way, 2.2f * radius);
            for (int i = -side; i <= side; ++i)
                for (int j = -side; j <= side; ++j) {
                    const glm::vec3 o = from + glm::vec3(1.35f * radius * float(i) / float(side), 0.0f, 1.35f * radius * float(j) / float(side));
                    ++rays;
                    if (brute) {
                        beside.add(ray, *brute, o, way, radius);
                        for (int n = 0; n < 3; ++n) MeshRay::tryRings = kRings[n], others[n].add(other[n], *brute, o, way, radius);
                        MeshRay::tryRings = 2;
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
            std::snprintf(at, sizeof at, " | after %d: %zu %zu %zu %zu", k, off(others[0]) - before[0], off(beside) - before[1], off(others[1]) - before[2], off(others[2]) - before[3]);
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
        ray.add(d);
        if (shown.micro) {
            for (MeshRay& o : other) o.add(d);
            dabbed(bent, keeps, d, weight);
            if (ride) {
                ride->through(std::span(&d, 1));
                for (size_t i = 0; i < ride->who.size(); ++i) laid = std::max(laid, glm::distance(ride->feet[i], bent.positions[ride->who[i]]));
            }
            continue;
        }
        for (size_t v = 0; v < bent.vertexCount(); ++v) {
            ScreenSculpt::Point q;
            q.x = bent.positions[v], q.from = keeps[v];
            if (weight) q.weight = weight(uint32_t(v));
            if (atReach && q.weight >= 0.0f && atReach(uint32_t(v)) < 0.0f) q.weight = -1.0f; // (not there: it stays where it was)
            if (d.take(q, false)) bent.positions[v] = q.x;
            keeps[v] = q.from;
        }
        stale = true;
    }
    if (shown.micro) {
        std::printf("%s brush %d radius %.2f, %d dabs: %zu rays, against every fine triangle: hit or miss differs on %zu, over .01 r on %zu (of both, %zu where it is sheer), p99 %.5f r, worst %.5f r; pen's cast %.3f ms a dab\n", name, int(type), double(radius),
                    dabs, rays, beside.differ, beside.over, beside.sheer, beside.at(0.99), beside.at(1.0), ms / double(dabs));
        std::printf("    rays off with 1, 2, 3, 4 rings%s\n    the lay's own points %.6f r off at most%s; %u leaves opened, %u points taken through a dab\n", perDab.c_str(), double(laid / radius), ride ? "" : " (not asked)", ray.work().y, ray.work().z);
        std::fflush(stdout);
        CHECK(beside.differ + beside.over == 0);
        return;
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
        ScreenSculpt::Point p{start.positions[v], ScreenSculpt::Point{}.from, start.normals[v], soft(v), v, 0.0f};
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

// On a Micro level the ray meets the heights where a stroke laid so far would leave them: against every fine triangle of a level really taken through the dabs. `mesh`: how
// often the mesh's own ray is as far off there (it gives up where a line misses the bare base). `still`: the same line before and after the first dab, where that dab didn't
// reach. Ten strokes: each a ray of its own on what the last one left. Then the stroke is laid in one, and the last ray meets that.
TEST(mesh_ray_on_a_micro_level_meets_what_is_shown) {
    for (const float radius : {0.12f, 0.25f})
        for (const int kind : {0, 1, 2, 3}) { // waves of 2 radii, 1, a quarter, all .3 radii high; and of 3 base edges, half as high
            const float edge = 6.2831853f * 0.7f / 640.0f, wave = kind == 0 ? 2.0f * radius : kind == 1 ? radius : kind == 2 ? 0.25f * radius : 3.0f * edge, high = kind == 3 ? 0.5f * wave : 0.3f * radius;
            for (const BrushType type : {BrushType::Standard, BrushType::Clay}) {
                Mesh bent = rippled(640, high, wave);
                BVH bentTree;
                bentTree.build(bent);
                for (int stroke = 1; stroke <= (kind < 2 ? 10 : 1); ++stroke) {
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
                    std::vector<glm::vec3> keeps(start.vertexCount(), ScreenSculpt::Point{}.from);
                    Beside ours;
                    size_t meshRay = 0, stillOver = 0, stills = 0;
                    const bool print = stroke == 1 || stroke == 10;
                    std::vector<double> casts;
                    // The same with 1, 3 and 4 rings: what a ring more is worth. And the lay's own code beside the level, dab for dab.
                    constexpr int kRings[3] = {1, 3, 4};
                    MeshRay other[3];
                    Beside others[3];
                    for (MeshRay& o : other) o.begin(start, tree);
                    std::vector<uint32_t> every(start.vertexCount());
                    std::iota(every.begin(), every.end(), 0u);
                    Ride ride(start, {}, every);
                    float laid = 0.0f;
                    int laidFrom = 0;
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
                            const Brute brute(bent, from, way, 2.2f * radius);
                            for (const glm::vec3& o : eyes) {
                                ours.add(ray, brute, o, way, radius);
                                for (int i = 0; i < 3; ++i) MeshRay::tryRings = kRings[i], others[i].add(other[i], brute, o, way, radius);
                                MeshRay::tryRings = 2;
                                RayHit x;
                                glm::vec3 y;
                                const bool there = surfaceRaycast(bent, bentTree, o, way, x), truly = brute.cast(o, y);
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
                        for (MeshRay& o : other) o.add(d);
                        if (k == 0)
                            for (size_t i = 0; i < eyes.size(); ++i) {
                                RayHit x;
                                if (hit[i] && glm::distance(was[i].position, d.kernel.center) > 1.15f * d.reach()) ++stills, stillOver += !ray.cast(eyes[i], way, x) || glm::distance(x.position, was[i].position) > 0.01f * radius;
                            }
                        dabbed(bent, keeps, d);
                        ride.through(std::span(&d, 1));
                        for (size_t s = 0; s < ride.who.size(); ++s) laid = std::max(laid, glm::distance(ride.feet[s], bent.positions[ride.who[s]]));
                        if (laid > 1e-4f * radius && !laidFrom) laidFrom = k + 1;
                        bentTree.refitAll(bent);
                    }
                    if (!print) continue;
                    const size_t out = boxes.outside();
                    std::sort(casts.begin(), casts.end());
                    std::printf("  brush %d radius %.2f (%.0f base edges), waves of %.1f edges, %.2f high, stroke %d: %zu rays, hit or miss differs on %zu, over .01 r on %zu (of both, %zu where it is sheer), p99 %.4f r, worst %.4f | the mesh's own ray: %zu | still over on %zu of %zu"
                                " | rays off with 1 ring %zu, 3 rings %zu, 4 rings %zu | the lay %.5f r off at most (over 1e-4 from dab %d); %zu corners outside; pen's cast median %.3f ms, 95th %.3f; %u nodes, %u leaves opened, %u points taken through a dab\n",
                                int(type), double(radius), double(radius / edge), double(wave / edge), double(high / edge), stroke, ours.rays, ours.differ, ours.over, ours.sheer, ours.at(0.99), ours.at(1.0), meshRay, stillOver, stills,
                                others[0].differ + others[0].over, others[1].differ + others[1].over, others[2].differ + others[2].over, double(laid / radius), laidFrom, out,
                                casts[casts.size() / 2], casts[casts.size() * 95 / 100], ray.work().x, ray.work().y, ray.work().z);
                    std::fflush(stdout);
                    CHECK(stills > 0);
                    CHECK(stillOver == 0);
                    CHECK(out == 0);
                    CHECK(laid < 1e-4f * radius);
                    CHECK(ours.differ + ours.over == 0);
                    // at() is the planes' and stays the base's point, as before.
                    MeshRay none;
                    none.begin(start, tree);
                    for (uint32_t v = 0; v < start.vertexCount(); v += 997) CHECK(none.at(v).x == start.positions[v]);
                }
            }
        }
}

// The judge of the ray's boxes on a level: many rays over ripples .3 radii high, none may meet another place than all the fine triangles have it. (A box that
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

// Clay on a Micro level beside today's brush there (Sculptor's, which weighs a point by where it is, however deep: on a level it keeps no place). With and without the
// memory a plain mesh's Clay has: fed today's own dabs, and finding its places and planes on the level as its own dabs leave it.
TEST(screen_sculpt_clay_grows_on_a_micro_level_as_todays) {
    const float radius = 0.25f;
    const auto dabAt = [&](const Mesh& m, const glm::vec3& at, const DabParams& p) { // the plane as Sculptor::microBaseKernel takes it
        glm::dvec3 n(0.0), c(0.0);
        double w = 0.0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            glm::vec3 normal;
            const glm::vec3 x = microShownCorner(m, v, &normal);
            const float d = glm::distance(x, at);
            if (!(d < radius)) continue;
            const double f = brushFalloff(d, radius, p.focal);
            n += glm::dvec3(normal) * f, c += glm::dvec3(x) * f, w += f;
        }
        ScreenSculpt::OnMesh d;
        d.kernel = PlaneKernel::forDab(BrushType::Clay, p, glm::vec3(glm::normalize(n)), glm::vec3(c / w));
        return d;
    };
    for (const float wave : {1.0f, 0.25f})
        for (const bool invert : {false, true})
            for (const float back : {0.0f, 0.6f}) { // one spot, or to and fro over this many radii
                const Mesh level = rippled(320, 0.3f * radius, wave * radius);
                CHECK(radius >= Sculptor::kMicroBaseSpan * level.micro->baseEdge);
                struct Side {
                    Mesh mesh;
                    BVH tree;
                    std::vector<glm::vec3> keeps;
                    float high[4] = {};
                };
                Side sides[5]; // today's; fed today's dabs with the memory and without; on its own with it and without
                for (Side& s : sides) s.mesh = level, s.tree.build(s.mesh), s.keeps.assign(level.vertexCount(), ScreenSculpt::Point{}.from);
                Sculptor sc;
                CHECK(sc.beginStroke(sides[0].mesh, "Sculpt"));
                const glm::vec3 way(0.0f, -1.0f, 0.0f);
                const auto highOf = [&](const Mesh& m) {
                    float most = 0.0f;
                    for (size_t v = 0; v < m.vertexCount(); ++v) most = std::max(most, glm::distance(m.positions[v], level.positions[v]));
                    return most / radius;
                };
                int missed = 0;
                for (int k = 0; k < 200; ++k) {
                    float gone = 0.15f * float(k);
                    gone = back > 0.0f ? back - std::abs(std::fmod(gone, 2.0f * back) - back) : 0.0f;
                    const float at = -0.4f + gone * radius / 0.7f;
                    const glm::vec3 from(0.7f * std::cos(at), 3.0f, 0.7f * std::sin(at));
                    ScreenSculpt::OnMesh todays;
                    for (int i = 0; i < 5; ++i) {
                        Side& s = sides[i];
                        DabParams p;
                        RayHit hit;
                        ScreenSculpt::OnMesh d = todays;
                        if (i == 0 || i > 2) {
                            if (!microRaycast(s.mesh, s.tree, from, way, hit)) {
                                ++missed;
                                continue;
                            }
                            p.center = hit.position, p.viewDir = way, p.radius = radius, p.strength = 0.5f, p.invert = invert, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                            d = dabAt(s.mesh, hit.position, p);
                        }
                        if (i == 0) todays = d, sc.dab(s.mesh, s.tree, BrushType::Clay, p, Symmetry{false, false, false});
                        else dabbed(s.mesh, s.keeps, d, {}, i % 2 == 1), s.tree.refitAll(s.mesh);
                        if (k % 50 == 49) s.high[k / 50] = highOf(s.mesh);
                    }
                }
                sc.endStroke();
                const auto off = [&](const Side& s) {
                    float most = 0.0f;
                    for (size_t v = 0; v < level.vertexCount(); ++v) most = std::max(most, glm::distance(s.mesh.positions[v], sides[0].mesh.positions[v]));
                    return double(most / radius);
                };
                std::printf("  clay %s on a level, waves of %.2f r, %s, %d missed: farthest any point went, in r, after 50, 100, 150, 200 dabs\n", invert ? "carved" : "raised", double(wave), back > 0.0f ? "to and fro" : "one spot", missed);
                const char* names[5] = {"today's", "today's dabs, memory", "today's dabs, none", "own dabs, memory", "own dabs, none"};
                for (int i = 0; i < 5; ++i)
                    std::printf("    %-22s %.3f %.3f %.3f %.3f | off today's by %.5f r at most\n", names[i], double(sides[i].high[0]), double(sides[i].high[1]), double(sides[i].high[2]), double(sides[i].high[3]), off(sides[i]));
                std::fflush(stdout);
                CHECK(off(sides[2]) < 1e-3); // (the control: today's dabs, a point weighed by where it is, are today's stroke)
                const Side& ours = sides[Ride::tryKeep ? 3 : 4];
                CHECK(ours.high[3] > 0.92f * sides[0].high[3] && ours.high[3] < 1.08f * sides[0].high[3]); // (no weaker than today's, nor stronger)
            }
}
