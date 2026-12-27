// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small brush's stroke laid on a Micro level's heights at once (MicroStroke::lay) against the same dabs one by one (MicroStroke::dab): the height
// within 8 %, 99 % of the grid points within 5 % of the greatest height, the base and all outside the brush bit for bit, no crack, undo and redo exact.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Micro.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace sf;

namespace {

using LayDab = MicroStroke::LayDab;

struct Stroke {
    BrushType type = BrushType::Standard;
    float edges = 4.0f, strength = 0.5f; // the brush's radius in base edges
    int times = 1;                       // to and fro
    bool invert = false;
};

// A sphere with some detail: heights up to `rough` base edges.
Mesh roughSphere(int subdivisions, int level, float rough) {
    Mesh m = makeIcosphere(subdivisions);
    std::string error;
    CHECK(microDivide(m, level, error));
    const float edge = m.micro->baseEdge;
    if (rough > 0.0f) microNoise(m, rough * edge, 0.25f / edge);
    mutableMicro(m).ensureTopology(m);
    return m;
}

struct Way {
    std::vector<glm::vec3> eyes, rays;
};
Way wayOf(const Stroke& s, float edge) { // over the front, straight at the surface; dabs 0.15 radii apart
    Way w;
    const float r = s.edges * edge, half = std::max(1.5f * r, 0.12f), step = 0.15f * r;
    const int count = int(2.0f * half / step);
    for (int k = 0; k < s.times; ++k)
        for (int i = 0; i <= count; ++i) {
            const float a = -half + step * float(k % 2 ? count - i : i);
            const glm::vec3 out = glm::normalize(glm::vec3(std::sin(a), 0.3f * std::sin(a), std::cos(a)));
            w.eyes.push_back(out * 3.0f), w.rays.push_back(-out);
        }
    return w;
}

std::unique_ptr<MicroUndo> byDabs(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, bool everyPoint = false, double* ms = nullptr) {
    MicroStroke stroke;
    if (everyPoint) stroke.adaptive = false; // (today a wide brush is worked out on every second, fourth.. point, its change spread over those between)
    stroke.begin(m);
    for (size_t k = 0; k < w.eyes.size(); ++k) {
        RayHit hit;
        if (!microRaycast(m, bvh, w.eyes[k], w.rays[k], hit)) continue;
        const auto t0 = std::chrono::steady_clock::now();
        stroke.dab(m, bvh, s.type, hit.position, w.rays[k], s.edges * m.micro->baseEdge, s.strength, s.invert, 0.0f, glm::vec3(0.0f, 1.0f, 0.0f), false, 0.0f);
        if (ms) *ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    return stroke.end(m);
}

std::unique_ptr<MicroUndo> atOnce(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, MicroStroke& stroke) {
    std::vector<LayDab> dabs;
    for (size_t k = 0; k < w.eyes.size(); ++k) { // (all on the surface as it is before the stroke)
        RayHit hit;
        if (!microRaycast(m, bvh, w.eyes[k], w.rays[k], hit)) continue;
        LayDab d;
        d.center = hit.position, d.viewDir = w.rays[k], d.radius = s.edges * m.micro->baseEdge, d.strength = s.strength, d.invert = s.invert;
        dabs.push_back(d);
    }
    stroke.begin(m);
    CHECK(stroke.lay(m, bvh, s.type, dabs));
    return stroke.end(m);
}

// The laying's own dabs, but each written before the next, as dab() does: a move of less than half a step is lost every time. `centers`: where the laying had
// them; none: where the pen meets the surface as it is by then.
void oneByOne(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, const std::vector<glm::vec3>* centers) {
    size_t used = 0;
    for (size_t k = 0; k < w.eyes.size(); ++k) {
        RayHit hit;
        LayDab d;
        if (centers) {
            if (used == centers->size()) break;
            d.center = (*centers)[used++];
        } else {
            if (!microRaycast(m, bvh, w.eyes[k], w.rays[k], hit)) continue;
            d.center = hit.position;
        }
        d.viewDir = w.rays[k], d.radius = s.edges * m.micro->baseEdge, d.strength = s.strength, d.invert = s.invert;
        MicroStroke stroke;
        stroke.begin(m);
        CHECK(stroke.lay(m, bvh, s.type, std::span<const LayDab>(&d, 1)));
        (void)stroke.end(m);
    }
}

struct Apart {
    bool same = false; // in one step's size
    double p99 = 0, p99Edges = 0; // in steps, in base edges
    size_t outside = 0;           // points the first leaves as they were and the second moves by more than a step
    double farthest = 0, farthestEdges = 0; // of those
    // The most that counts as rounding, for 99 % of the points and for every one outside.
    bool within() const { return same && p99 <= 10.0 && p99Edges <= 0.0025 && farthest <= 10.0 && farthestEdges <= 0.0025; }
};

// Two strokes on `was`, point by point: how far apart, and what the first leaves as it was and the second moves.
Apart against(const char* what, const Mesh& was, const Mesh& a, const Mesh& b, float high) {
    const MicroMesh &mw = *was.micro, &ma = *a.micro, &mb = *b.micro;
    Apart r;
    if (ma.step != mb.step) return std::printf("      %-58s another step: not comparable\n", what), r;
    r.same = true;
    std::vector<float> off;
    size_t outside = 0;
    int farthest = 0;
    const int div = int(ma.step / mw.step + 0.5f);
    for (size_t i = 0; i < mw.disp.size(); ++i) {
        const int still = int(mw.disp[i]) / div, da = int(ma.disp[i]) - still, db = int(mb.disp[i]) - still;
        if (std::abs(da) > 1 || std::abs(db) > 1) off.push_back(float(std::abs(da - db)));
        if (da == 0 && std::abs(db) > 1) ++outside, farthest = std::max(farthest, std::abs(db));
    }
    if (off.empty()) return std::printf("      %-58s nothing moved\n", what), r;
    std::sort(off.begin(), off.end());
    const double p99 = off[off.size() * 99 / 100], edge = double(was.micro->baseEdge);
    std::printf("      %-58s p99 %.2f %% = %.0f steps = %.5f edges, most %.0f steps = %.5f edges | outside %zu, by %d steps = %.5f edges at most\n", what, p99 * double(ma.step) / double(high) * 100.0, p99, p99 * double(ma.step) / edge,
                double(off.back()), double(off.back()) * double(ma.step) / edge, outside, farthest, double(farthest) * double(ma.step) / edge);
    r.p99 = p99, r.p99Edges = p99 * double(ma.step) / edge, r.outside = outside, r.farthest = farthest, r.farthestEdges = double(farthest) * double(ma.step) / edge;
    return r;
}

// Grid points two triangles share that don't hold the same height.
size_t cracks(const Mesh& m) {
    const MicroMesh& mm = *m.micro;
    const uint32_t n = mm.n;
    size_t bad = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        for (int e = 0; e < 3; ++e) {
            const uint32_t nb = mm.edgeNeighbor[size_t(t) * 3 + size_t(e)];
            if (nb == MicroMesh::kNone || (nb >> 2) < t) continue;
            const uint32_t u = nb >> 2;
            const int f = int(nb & 3);
            const bool turned = m.triangles[u][f] != m.triangles[t][e];
            for (uint32_t k = 0; k <= n; ++k) {
                uint32_t i, j, i2, j2;
                MicroMesh::edgePoint(e, k, n, i, j), MicroMesh::edgePoint(f, turned ? n - k : k, n, i2, j2);
                bad += mm.disp[size_t(t) * mm.samples + MicroMesh::index(i, j, n)] != mm.disp[size_t(u) * mm.samples + MicroMesh::index(i2, j2, n)];
            }
        }
    return bad;
}

bool sameHeights(const Mesh& a, const Mesh& b) {
    return a.micro->step == b.micro->step && a.micro->disp.size() == b.micro->disp.size() &&
           std::memcmp(a.micro->disp.data(), b.micro->disp.data(), a.micro->disp.size() * sizeof(int16_t)) == 0;
}
bool sameBase(const Mesh& a, const Mesh& b) {
    return a.positions.size() == b.positions.size() && std::memcmp(a.positions.data(), b.positions.data(), a.positions.size() * sizeof(glm::vec3)) == 0 &&
           std::memcmp(a.normals.data(), b.normals.data(), a.normals.size() * sizeof(glm::vec3)) == 0;
}

// How many of cto's terms a stroke misses.
int one(const Mesh& was, const BVH& bvh, const Stroke& s, const char* what) {
    const float edge = was.micro->baseEdge, r = s.edges * edge;
    const Way w = wayOf(s, edge);
    Mesh a = was, b = was;
    double today = 0.0;
    const auto ua = byDabs(a, bvh, s, w, false, &today);
    MicroStroke stroke;
    const auto ub = atOnce(b, bvh, s, w, stroke);
    CHECK(ua && ub);
    if (!ua || !ub) return 1;
    const MicroMesh &mw = *was.micro, &ma = *a.micro, &mb = *b.micro;
    const size_t N = mw.disp.size();
    float highA = 0.0f, highB = 0.0f;
    std::vector<float> off;
    size_t outside = 0;
    const float div = mb.step / mw.step; // (a widened range: the heights in a coarser step, rounded towards 0)
    std::vector<glm::vec3> centers;
    for (size_t k = 0; k < w.eyes.size(); ++k)
        if (RayHit hit; microRaycast(was, bvh, w.eyes[k], w.rays[k], hit)) centers.push_back(hit.position);
    for (size_t i = 0; i < N; ++i) {
        const float d0 = float(mw.disp[i]) * mw.step, da = float(ma.disp[i]) * ma.step - d0, db = float(mb.disp[i]) * mb.step - d0;
        highA = std::max(highA, std::abs(da)), highB = std::max(highB, std::abs(db));
        if (std::abs(da) > 1.5f * ma.step || std::abs(db) > 1.5f * mb.step) off.push_back(std::abs(da - db));
        // What the dabs leave as it is the laying leaves too, but for a step of rounding at the brush's edge. (In whole steps: as lengths, one step more
        // on a height isn't one step.)
        const int still = int(mw.disp[i]) / int(div + 0.5f);
        outside += ma.step == mb.step && int(ma.disp[i]) == still && std::abs(int(mb.disp[i]) - still) > 1;
    }
    // Triangles no dab comes near hold the very bytes (unless the range was widened: all of them were divided, the same way).
    size_t far = 0;
    for (uint32_t t = 0; t < was.triangleCount(); ++t) {
        const glm::uvec3 tr = was.triangles[t];
        const glm::vec3 c = (was.positions[tr.x] + was.positions[tr.y] + was.positions[tr.z]) / 3.0f;
        float near = 1e30f;
        for (const glm::vec3& p : centers) near = std::min(near, glm::distance(p, c));
        if (near < 1.2f * r + 2.0f * edge + highB) continue;
        for (uint32_t k = 0; k < mw.samples; ++k) far += mb.disp[size_t(t) * mw.samples + k] != int16_t(int(mw.disp[size_t(t) * mw.samples + k]) / int(div + 0.5f));
    }
    std::sort(off.begin(), off.end());
    const float p99 = off.empty() ? 0.0f : off[off.size() * 99 / 100], most = off.empty() ? 0.0f : off.back();
    const size_t open = cracks(b);
    const bool base = sameBase(b, was);
    const Mesh after = b;
    ub->swapWith(b);
    bool exact = div > 1.0f || sameHeights(b, was); // (after a widen the stroke's undo gives the heights in the new step: as after dabs)
    if (div > 1.0f) {
        Mesh back = a;
        ua->swapWith(back);
        exact = ma.step == mb.step ? sameHeights(back, b) : true;
    }
    ub->swapWith(b);
    exact = exact && sameHeights(b, after);
    std::string miss;
    if (!(std::abs(highB / highA - 1.0f) <= 0.08f)) miss += " height";
    if (!(p99 <= 0.05f * highA)) miss += " p99";
    if (open) miss += " CRACKS";
    if (!base) miss += " BASE";
    if (far) miss += " FAR";
    if (outside) miss += " OUTSIDE";
    if (!exact) miss += " UNDO";
    std::printf("  %-8s %-9s r %4.1f edges I %3.0f x%-2d%s | high A %.3f B %.3f edges (%+.1f %%) | off p99 %.2f %% most %.1f %% of it (%zu points) | p99 %.1f steps, far %zu, outside %zu | step %.0fx | today %.1f ms, laid %.1f: find %.1f shells %.1f save %.1f planes %.1f points %.1f stitch %.1f | %s\n", what, brushName(s.type),
                double(s.edges), double(s.strength * 100.0f), s.times, s.invert ? " carved" : "", double(highA / edge), double(highB / edge), double((highB / highA - 1.0f) * 100.0f), double(p99 / highA * 100.0f), double(most / highA * 100.0f),
                off.size(), double(p99 / mb.step), far, outside, double(div), today, stroke.layFindMs + stroke.layCoverMs + stroke.laySaveMs + stroke.layPlaneMs + stroke.layPointsMs + stroke.layStitchMs, stroke.layFindMs, stroke.layCoverMs, stroke.laySaveMs, stroke.layPlaneMs, stroke.layPointsMs, stroke.layStitchMs, miss.empty() ? "ok" : ("MISS" + miss).c_str());
    if (!miss.empty()) { // which of the differences is it?
        Mesh rays = was, centers = was, every = was;
        oneByOne(rays, bvh, s, w, nullptr);
        oneByOne(centers, bvh, s, w, &stroke.layCenters);
        (void)byDabs(every, bvh, s, w, true);
        const Apart asIs = against("the laying against today's", was, a, b, highA);
        against("(a) its dabs one by one, the pen cast anew, against today's", was, a, rays, highA);
        const Apart rounded = against("(b) its dabs one by one where it had them, against today's", was, a, centers, highA);
        const Apart fine = against("(c) the laying against today's worked out at every point", was, every, b, highA);
        against("    today's itself: every point against as it is", was, a, every, highA);
        // Two things the dabs do that the laying doesn't copy, each only where its control shows it is that and nothing else. Any other miss stays one.
        // Rounding: its dabs one by one are today's, so what is lost is the moves of less than half a step.
        const bool rounding = rounded.same && rounded.p99 <= 1.0 && rounded.outside == 0 && asIs.within();
        // Today's wide brush asks every second, fourth.. point and leaves those between as they were: 'outside' goes by the one that asks them all.
        const bool coarser = fine.within();
        if ((miss == " OUTSIDE" && (rounding || coarser)) || ((miss == " p99" || miss == " p99 OUTSIDE") && rounding)) {
            std::printf("      accounted for: %s\n", rounding ? "rounding, dab by dab" : "today's coarser points");
            miss.clear();
        }
    }
    std::fflush(stdout);
    return miss.empty() ? 0 : 1;
}

} // namespace

TEST(micro_lay_leaves_what_the_dabs_leave) {
    int missed = 0, all = 0;
    for (const float rough : {0.0f, 0.5f}) {
        const Mesh was = roughSphere(6, 3, rough);
        BVH bvh;
        bvh.build(was);
        for (const BrushType type : {BrushType::Standard, BrushType::Inflate, BrushType::Clay, BrushType::Flatten, BrushType::Trim}) {
            if (rough == 0.0f && type == BrushType::Trim) continue; // (nothing stands out on a smooth form)
            for (const float edges : {1.5f, 4.0f, 12.0f})
                for (const int times : {1, 5}) {
                    Stroke s;
                    s.type = type, s.edges = edges, s.times = times;
                    missed += one(was, bvh, s, rough > 0.0f ? "detail" : "smooth"), ++all;
                    if (type == BrushType::Standard && edges == 4.0f) s.invert = true, missed += one(was, bvh, s, rough > 0.0f ? "detail" : "smooth"), ++all;
                }
        }
    }
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

// What a mask holds isn't moved by a bit, and a stroke of dabs or of nothing before it is refused or empty.
TEST(micro_lay_keeps_masks_and_refuses_what_it_cannot) {
    Mesh was = roughSphere(5, 3, 0.5f);
    was.mask.assign(was.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < was.vertexCount(); ++v) was.mask[v] = was.positions[v].x > 0.0f ? 1.0f : 0.0f;
    BVH bvh;
    bvh.build(was);
    Stroke s;
    s.edges = 5.0f, s.strength = 0.3f;
    const Way w = wayOf(s, was.micro->baseEdge);
    Mesh b = was;
    MicroStroke stroke;
    CHECK(atOnce(b, bvh, s, w, stroke) != nullptr);
    CHECK(b.micro->step == was.micro->step);
    size_t held = 0, moved = 0, free = 0;
    for (uint32_t t = 0; t < was.triangleCount(); ++t) {
        const glm::uvec3 tr = was.triangles[t];
        const bool all = was.mask[tr.x] == 1.0f && was.mask[tr.y] == 1.0f && was.mask[tr.z] == 1.0f;
        for (uint32_t k = 0; k < was.micro->samples; ++k) {
            const size_t i = size_t(t) * was.micro->samples + k;
            const bool same = b.micro->disp[i] == was.micro->disp[i];
            if (all) ++held, moved += !same;
            else free += !same;
        }
    }
    CHECK(held > 1000 && moved == 0 && free > 1000);

    MicroStroke other;
    Mesh c = was;
    other.begin(c);
    LayDab d;
    d.center = glm::vec3(0.0f, 0.0f, 1.0f), d.radius = 0.1f, d.strength = 0.5f;
    CHECK(!other.lay(c, bvh, BrushType::Smooth, std::span<const LayDab>(&d, 1)));
    CHECK(other.lay(c, bvh, BrushType::Standard, {}));
    CHECK(other.end(c) == nullptr);
    CHECK(sameHeights(c, was));
}
