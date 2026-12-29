// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small brush's stroke laid on a Micro level's heights at once (MicroStroke::lay) against the same dabs one by one (MicroStroke::dab): the height
// within 8 %, 99 % of the grid points within 5 % of the greatest height, the base and all outside the brush bit for bit, no crack, undo and redo exact.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "app/DabPick.h"
#include "app/MicroLay.h"
#include "core/Benchmark.h"
#include "core/Document.h"
#include "core/FocusDetail.h"
#include "core/Micro.h"
#include "core/Project.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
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
    bool pen = false; // its pressure goes from 0.2 to 1 and back on the way
    float strengthAt(size_t k, size_t count) const { return pen ? strength * (1.0f - 0.8f * std::abs(2.0f * float(k) / float(std::max<size_t>(count, 2) - 1) - 1.0f)) : strength; }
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

// The pen as the app has it: a camera, a canvas, a place on it for each dab and the brush's size in pixels (pickDabAgain: the ring search beside an outline, the
// radius from the hit, the hit's distance through the stroke's smoother).
using Way = std::vector<DabPickFrom>;
constexpr float kWide = 1200.0f, kHigh = 900.0f;

glm::vec2 pixelOf(const Camera& cam, const glm::vec3& p) {
    const glm::vec3 d = p - cam.position(), right = cam.rotate(glm::vec3(1.0f, 0.0f, 0.0f)), up = cam.rotate(glm::vec3(0.0f, 1.0f, 0.0f));
    const float t = std::tan(cam.fovY * 0.5f) * glm::dot(d, cam.forward());
    return {(glm::dot(d, right) / (t * cam.aspect) + 1.0f) * 0.5f * kWide, (1.0f - glm::dot(d, up) / t) * 0.5f * kHigh};
}
Camera front() { // on the unit ball
    Camera cam;
    cam.distance = 4.0f, cam.aspect = kWide / kHigh;
    return cam;
}
DabPickFrom pen(const Camera& cam, const glm::vec2& at, float radiusPx) {
    DabPickFrom f;
    f.camera = cam, f.canvas = {0.0f, 0.0f, kWide, kHigh}, f.x = at.x, f.y = at.y, f.radiusPx = radiusPx;
    return f;
}
Way wayOf(const Stroke& s, float edge) { // over the front, straight at the surface; dabs 0.15 radii apart
    Way w;
    const Camera cam = front();
    const float r = s.edges * edge, half = std::max(1.5f * r, 0.12f), step = 0.15f * r, px = r / cam.worldPerPixel(glm::vec3(0.0f, 0.0f, 1.0f), kHigh);
    const int count = int(2.0f * half / step);
    for (int k = 0; k < s.times; ++k)
        for (int i = 0; i <= count; ++i) {
            const float a = -half + step * float(k % 2 ? count - i : i);
            w.push_back(pen(cam, pixelOf(cam, glm::normalize(glm::vec3(std::sin(a), 0.3f * std::sin(a), std::cos(a)))), px));
        }
    return w;
}

// Where the pen meets the level. On a streamed one the tile under it is made full first, as the app has done by the time the pen is there.
bool penAt(Mesh& m, const BVH& bvh, const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) {
    if (!microRaycast(m, bvh, eye, ray, hit, frontOnly)) return false;
    if (!m.micro->focus) return true;
    const uint32_t under = hit.triangle;
    m.micro->focus->ensureFull(*m.micro, std::span<const uint32_t>(&under, 1), false);
    return microRaycast(m, bvh, eye, ray, hit, frontOnly);
}

double since(const std::chrono::steady_clock::time_point& t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

LayDab dabOf(const Stroke& s, const DabParams& p, float strength) {
    LayDab d;
    d.center = p.center, d.viewDir = p.viewDir, d.radius = p.radius, d.strength = strength, d.invert = s.invert;
    return d;
}

struct Took { // ms: the dabs or lay() alone, and the places asked for before it
    double work = 0.0, picks = 0.0;
    uint32_t planes = 1;                 // the same of its dabs' planes, the most
    uint32_t finest = ~0u, coarsest = 0; // how far apart the points are its dabs worked on: the least and the most
};

std::unique_ptr<MicroUndo> byDabs(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, uint32_t stride = 0, Took* ms = nullptr, std::vector<LayDab>* placed = nullptr, std::vector<MicroStroke::LayRay>* rays = nullptr) {
    MicroStroke stroke;
    PickSmoother smoother;
    stroke.tryStride = stride; // (0: as today, a wide brush on every second, fourth.. point, its change spread over those between; else all dabs on points this far apart)
    stroke.begin(m);
    size_t dab = 0;
    const auto cast = [&](const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) {
        const bool on = penAt(m, bvh, eye, ray, frontOnly, hit);
        const glm::vec3 way = glm::normalize(ray);
        if (rays) rays->push_back({dab, eye, way, frontOnly, on ? glm::dot(hit.position - eye, way) : -1.0f, on ? hit.triangle : ~0u, on ? "met" : "nothing"});
        return on;
    };
    for (size_t k = 0; k < w.size(); ++k) {
        dab = k;
        DabParams p;
        const auto t0 = std::chrono::steady_clock::now();
        const bool on = pickDabAgain(w[k], cast, &smoother, p);
        if (ms) ms->picks += since(t0);
        if (placed) placed->push_back(on ? dabOf(s, p, s.strengthAt(k, w.size())) : LayDab{});
        if (!on) continue;
        const auto t1 = std::chrono::steady_clock::now();
        stroke.dab(m, bvh, s.type, p.center, p.viewDir, p.radius, s.strengthAt(k, w.size()), s.invert, 0.0f, glm::vec3(0.0f, 1.0f, 0.0f), false, 0.0f);
        if (ms) ms->work += since(t1), ms->finest = std::min(ms->finest, stroke.lastStride), ms->coarsest = std::max(ms->coarsest, stroke.lastStride), ms->planes = std::max(ms->planes, stroke.lastPlaneStride);
    }
    return stroke.end(m);
}

std::vector<MicroPenDab> penOf(const Stroke& s, const Way& w) {
    std::vector<MicroPenDab> out;
    for (size_t k = 0; k < w.size(); ++k) out.push_back({w[k], s.strengthAt(k, w.size())});
    return out;
}

std::unique_ptr<MicroUndo> atOnce(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, MicroStroke& stroke, Took* ms = nullptr) {
    stroke.begin(m);
    MicroLayTook took;
    CHECK(layMicroStroke(stroke, m, bvh, s.type, penOf(s, w), 0.0f, s.invert, [&](const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) { return penAt(m, bvh, eye, ray, frontOnly, hit); }, &took));
    if (ms) ms->picks = took.looked, ms->work = took.worked;
    return stroke.end(m);
}

// The laying's own dabs, but each written before the next, as dab() does: a move of less than half a step is lost every time. `placed`: where the laying had
// them; none: where the pen puts them on the surface as it is by then.
void oneByOne(Mesh& m, const BVH& bvh, const Stroke& s, const Way& w, const std::vector<LayDab>* placed) {
    PickSmoother smoother;
    for (size_t k = 0; k < w.size(); ++k) {
        LayDab d;
        if (placed) {
            if (k == placed->size()) break;
            d = (*placed)[k];
        } else {
            DabParams p;
            const auto cast = [&](const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) { return penAt(m, bvh, eye, ray, frontOnly, hit); };
            if (!pickDabAgain(w[k], cast, &smoother, p)) continue;
            d = dabOf(s, p, s.strengthAt(k, w.size()));
        }
        if (!(d.radius > 0.0f)) continue;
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
    size_t moved = 0;             // points either moves by more than a step
    // The most that counts as rounding, for 99 % of the points and for every one outside.
    bool within() const { return same && p99 <= 10.0 && p99Edges <= 0.0025 && farthest <= 10.0 && farthestEdges <= 0.0025; }
};

// Control (d), for a miss 'outside' the others don't explain: the same stroke on the same heights with a step 8 times finer, by today's dabs and laid; 4 times where 8
// doesn't fit the 16 bits. If what sets them apart is the rounding, dab by dab, and nothing the dabs carry on (Flatten's plane), it goes with the step: anywhere at
// most twice its share of what it was (a quarter at 8, half at 4), 4 normal steps at the most. Then each point that today's dabs leave and the laying moves counts
// against today's finer stroke: 10 normal steps and 0.0025 base edges. No limit by the number of dabs: that would hide a fault in a long stroke. At 2 it says nothing.
bool roundingInFineSteps(const Mesh& was, const BVH& bvh, const Stroke& s, const Way& w, const Mesh& today, const Mesh& laid, int finer = 0, float enough = 0.0f) { // finer: 0, the finest that fits; enough: MicroStroke::layEnough, 0: its own
    if (was.micro->focus) return std::printf("      (d) not possible here: a streamed level\n"), false;
    int top = 0;
    for (const int16_t h : was.micro->disp) top = std::max(top, std::abs(int(h)));
    const bool mayBe4 = !finer && top * 8 <= 32767; // (8 may still not fit what the stroke adds: then 4)
    if (!finer) finer = mayBe4 ? 8 : 4;
    if (top * finer > 32767) return std::printf("      (d) not possible here: heights to %d steps, not even 4 times finer fits: NO JUDGEMENT\n", top), false;
    Mesh start = was;
    MicroMesh& mm = mutableMicro(start);
    mm.step /= float(finer), mm.rangeMax = uint16_t(std::min(32767, mm.rangeMax * finer));
    size_t cut = 0; // heights the 16 bits cut off, as the level is made and after either stroke
    for (int16_t& h : mm.disp) cut += std::abs(int(h) * finer) > 32767, h = int16_t(std::clamp(int(h) * finer, -32767, 32767));
    for (uint16_t& r : mm.triRange) r = uint16_t(std::min(32767, r * finer));
    Mesh a = start, b = start;
    MicroStroke stroke;
    if (enough > 0.0f) stroke.layEnough = enough;
    byDabs(a, bvh, s, w), atOnce(b, bvh, s, w, stroke);
    const float step = was.micro->step;
    if (a.micro->step != mm.step || b.micro->step != mm.step || today.micro->step != step || laid.micro->step != step) {
        std::printf("      (d) with a step %d times finer the range widened (today's %.0f times, the laying's %.0f): not comparable\n", finer, double(a.micro->step / mm.step), double(b.micro->step / mm.step));
        return mayBe4 && roundingInFineSteps(was, bvh, s, w, today, laid, 4, enough);
    }
    for (const Mesh* m : {&a, &b})
        for (const int16_t h : m->micro->disp) cut += std::abs(int(h)) >= 32767;
    float now = 0.0f, fine = 0.0f, awayBy = 0.0f;
    size_t outside = 0;
    for (size_t i = 0; i < was.micro->disp.size(); ++i) {
        const int h0 = was.micro->disp[i], ha = today.micro->disp[i], hb = laid.micro->disp[i];
        now = std::max(now, float(std::abs(ha - hb))), fine = std::max(fine, float(std::abs(int(a.micro->disp[i]) - int(b.micro->disp[i]))) / float(finer));
        if (ha == h0 && std::abs(hb - h0) > 1) ++outside, awayBy = std::max(awayBy, std::abs(float(hb) - float(a.micro->disp[i]) / float(finer)));
    }
    const float most = std::min(finer == 8 ? std::round(now / 4.0f) : now / 2.0f, 4.0f), farEdges = awayBy * step / was.micro->baseEdge;
    const bool rounding = fine <= most, closeBy = awayBy <= 10.0f && farEdges <= 0.0025f;
    std::printf("      (d) with a step %d times finer, %zu heights cut off: today's and the laying %.2f normal steps apart at most (now %.0f, may be %.1f): %s; the %zu points outside at most %.2f steps = %.5f edges from today's finer: %s\n", finer, cut,
                double(fine), double(now), double(most), rounding ? "ROUNDING" : "NOT ROUNDING ALONE", outside, double(awayBy), double(farEdges), closeBy ? "within" : "TOO FAR");
    const bool yes = rounding && closeBy && cut == 0;
    if (yes) std::printf("      accounted for: rounding, dab by dab, shown in finer steps\n");
    return yes;
}

// Points outside where today's own dabs, one by one at the laying's places, leave some too. (Taken up after the figures, cto 12-29, when wide brushes went to every second
// point: two cells.) The laying's lie no further out than those, within the limits for rounding, at most twice as many and never over 1 in 1,000 of the points moved.
bool noFurther(const Apart& laid, const Apart& ones) {
    if (!laid.same || !ones.same || ones.outside == 0 || laid.farthest > ones.farthest || laid.farthest > 10.0 || laid.farthestEdges > 0.0025) return false;
    return laid.outside <= 2 * ones.outside && laid.outside * 1000 <= laid.moved;
}
bool tryBeyond = false; // a fault made on purpose: one() lets one point the stroke leaves stand a step further out than the furthest of those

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
    r.moved = off.size(), r.p99 = p99, r.p99Edges = p99 * double(ma.step) / edge, r.outside = outside, r.farthest = farthest, r.farthestEdges = double(farthest) * double(ma.step) / edge;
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
// `way`: the pen's, instead of over the ball's front. `fresh`: makes the level anew for each (a streamed one: a copy would stand alone, all its tiles full).
int one(const Mesh& was, const BVH& bvh, const Stroke& s, const char* what, const Way* way = nullptr, const std::function<Mesh()>& fresh = {}) {
    const float edge = was.micro->baseEdge, r = s.edges * edge;
    const Way w = way ? *way : wayOf(s, edge);
    Mesh a = fresh ? fresh() : was, b = fresh ? fresh() : was;
    Took today, laid;
    const auto ua = byDabs(a, bvh, s, w, 0, &today);
    MicroStroke stroke;
    const auto ub = atOnce(b, bvh, s, w, stroke, &laid);
    CHECK(ua && ub);
    if (!ua || !ub) return 1;
    const auto full = [](Mesh& m) { // (to compare: what is still coarse is no brush's doing)
        if (m.micro->focus) m.micro->focus->ensureAllFull(*m.micro, false);
    };
    full(a), full(b);
    const MicroMesh &mw = *was.micro, &ma = *a.micro, &mb = *b.micro;
    const size_t N = mw.disp.size();
    float highA = 0.0f, highB = 0.0f;
    std::vector<float> off;
    size_t outside = 0;
    // What a mask holds wholly, the base's or the level's own, never moves, not by a step.
    size_t held = 0, slipped = 0;
    if (was.hasMask() || mw.hasMask())
        for (uint32_t t = 0; t < was.triangleCount(); ++t) {
            const glm::uvec3 tr = was.triangles[t];
            for (uint32_t j = 0; j <= mw.n; ++j)
                for (uint32_t i = 0; i + j <= mw.n; ++i) {
                    const size_t at = size_t(t) * mw.samples + MicroMesh::index(i, j, mw.n);
                    const float base = was.hasMask() ? (float(mw.n - i - j) * was.maskAt(tr.x) + float(i) * was.maskAt(tr.y) + float(j) * was.maskAt(tr.z)) / float(mw.n) : 0.0f;
                    if (base < 0.9999f && !(mw.hasMask() && mw.mask[at] == 255)) continue;
                    ++held, slipped += float(mb.disp[at]) * mb.step != float(mw.disp[at]) * mw.step;
                }
        }
    if (held) std::printf("      held wholly by a mask: %zu points, %zu of them moved\n", held, slipped);
    CHECK(slipped == 0);
    const float div = mb.step / mw.step; // (a widened range: the heights in a coarser step, rounded towards 0)
    std::vector<glm::vec3> centers;
    float widest = r;
    for (const LayDab& d : stroke.layPlaced)
        if (d.radius > 0.0f) centers.push_back(d.center), widest = std::max(widest, d.radius);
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
    // Near by each triangle's own size: a real model's are many times the mean where it is smooth. And today's dabs by the same count.
    size_t awayBy = 0, farToday = 0;
    for (uint32_t t = 0; t < was.triangleCount(); ++t) {
        const glm::uvec3 tr = was.triangles[t];
        const glm::vec3 c = (was.positions[tr.x] + was.positions[tr.y] + was.positions[tr.z]) / 3.0f;
        float closeBy = 1e30f;
        for (const glm::vec3& p : centers) closeBy = std::min(closeBy, glm::distance(p, c));
        const float span = std::max({glm::distance(c, was.positions[tr.x]), glm::distance(c, was.positions[tr.y]), glm::distance(c, was.positions[tr.z])}), stands = float(mw.triRange[t]) * mw.step;
        if (closeBy < 1.2f * widest + span + stands + std::max(highA, highB)) continue;
        for (uint32_t k = 0; k < mw.samples; ++k) {
            const int before = mw.disp[size_t(t) * mw.samples + k];
            awayBy += mb.disp[size_t(t) * mw.samples + k] != int16_t(before / int(div + 0.5f));
            farToday += ma.disp[size_t(t) * mw.samples + k] != int16_t(before / int(ma.step / mw.step + 0.5f));
        }
    }
    std::sort(off.begin(), off.end());
    const float p99 = off.empty() ? 0.0f : off[off.size() * 99 / 100], most = off.empty() ? 0.0f : off.back();
    const size_t open = cracks(b);
    const bool base = sameBase(b, was);
    const Mesh after = b;
    ub->swapWith(b);
    full(b);
    bool exact = div > 1.0f || sameHeights(b, was); // (after a widen the stroke's undo gives the heights in the new step: as after dabs)
    if (div > 1.0f) {
        Mesh back = a;
        ua->swapWith(back);
        exact = ma.step == mb.step ? sameHeights(back, b) : true;
    }
    ub->swapWith(b);
    full(b);
    exact = exact && sameHeights(b, after);
    std::string miss;
    if (!(std::abs(highB / highA - 1.0f) <= 0.08f)) miss += " height";
    if (!(p99 <= 0.05f * highA)) miss += " p99";
    if (open) miss += " CRACKS";
    if (!base) miss += " BASE";
    if (awayBy) miss += " FAR";
    if (outside) miss += " OUTSIDE";
    if (!exact) miss += " UNDO";
    std::printf("  %-8s %-9s r %4.1f edges I %3.0f x%-2d%s | high A %.3f B %.3f edges (%+.1f %%) | off p99 %.2f %% most %.1f %% of it (%zu points) | p99 %.1f steps, far %zu (today's %zu), outside %zu | step %.0fx | picks %.1f and %.1f | today %.1f ms, laid %.1f: find %.1f shells %.1f save %.1f planes %.1f points %.1f stitch %.1f (asking %.1f of the planes, looked %d) | %s\n", what, brushName(s.type),
                double(s.edges), double(s.strength * 100.0f), s.times, s.invert ? s.pen ? " carved, pen" : " carved" : s.pen ? " pen" : "", double(highA / edge), double(highB / edge), double((highB / highA - 1.0f) * 100.0f), double(p99 / highA * 100.0f), double(most / highA * 100.0f),
                off.size(), double(p99 / mb.step), awayBy, farToday, outside, double(div), today.picks, laid.picks, today.work, laid.work, stroke.layFindMs, stroke.layCoverMs, stroke.laySaveMs, stroke.layPlaneMs, stroke.layPointsMs, stroke.layStitchMs, stroke.layAskMs, stroke.layLooks, miss.empty() ? "ok" : ("MISS" + miss).c_str());
    if (!miss.empty()) { // which of the differences is it?
        Mesh rays = was, centers = was, every = was;
        oneByOne(rays, bvh, s, w, nullptr);
        oneByOne(centers, bvh, s, w, &stroke.layPlaced);
        (void)byDabs(every, bvh, s, w, stroke.lastStride); // (all dabs on the very points the laying worked on)
        std::vector<LayDab> places;
        std::vector<MicroStroke::LayRay> raysA, raysB;
        size_t first = w.size();
        Mesh once = was;
        full(once);
        (void)byDabs(once, bvh, s, w, 0, nullptr, &places, &raysA);
        size_t apart = 0, alone = 0;
        for (size_t k = 0; k < std::min(places.size(), stroke.layPlaced.size()); ++k) {
            const LayDab &p = places[k], &q = stroke.layPlaced[k];
            const bool one = (p.radius > 0.0f) != (q.radius > 0.0f);
            const float gap = one || !(p.radius > 0.0f) ? 0.0f : glm::distance(p.center, q.center) / p.radius;
            alone += one, apart += gap > 0.02f;
            if (one || gap > 0.02f) first = std::min(first, k);
            if ((one || gap > 0.02f) && alone + apart <= 3)
                std::printf("      dab %zu of %zu: %s, %.3f radii apart, of it along the sight %.3f\n", k + 1, w.size(), one ? p.radius > 0.0f ? "TODAY'S ALONE" : "THE LAYING'S ALONE" : "both", double(gap),
                            one ? 0.0 : double(glm::dot(q.center - p.center, p.viewDir) / p.radius));
        }
        if (first < w.size()) { // (its rays on both sides, how far in base edges from today's place)
            Mesh again = was;
            MicroStroke other;
            other.layRays = &raysB;
            (void)atOnce(again, bvh, s, w, other);
            const glm::vec3 to = places[first].center;
            for (const auto* rays : {&raysA, &raysB}) {
                int shown = 0;
                for (const MicroStroke::LayRay& ray : *rays)
                    if (ray.dab == first && shown++ < 40)
                        std::printf("        %s ray %2d%s passes %.4f edges beside today's place, %s, triangle %d, %.4f edges along from it\n", rays == &raysA ? "today " : "laying", shown, ray.front ? " (front)" : "",
                                    double(glm::length(glm::cross(to - ray.from, ray.way)) / edge), ray.by, int(ray.triangle), ray.t < 0.0f ? 0.0 : double((ray.t - glm::dot(to - ray.from, ray.way)) / edge));
            }
        }
        std::printf("      places: %zu dabs over 0.02 radii apart, %zu found by one alone, of %zu\n", apart, alone, w.size());
        const Apart rounded = against("(b) its dabs one by one where it had them, against today's", was, a, centers, highA);
        if (tryBeyond)
            for (size_t i = 0; i < N; ++i) // (`div` is 1 in such a stroke)
                if (ma.disp[i] == mw.disp[i] && mb.disp[i] == mw.disp[i]) {
                    mutableMicro(b).disp[i] = int16_t(mw.disp[i] + int(rounded.farthest) + 1);
                    break;
                }
        const Apart asIs = against("the laying against today's", was, a, b, highA);
        against("(a) its dabs one by one, the pen cast anew, against today's", was, a, rays, highA);
        const Apart fine = against("(c) the laying against today's worked out at its own points", was, every, b, highA);
        against("    today's itself: at those points against as it is", was, a, every, highA);
        // Two things the dabs do that the laying doesn't copy, each only where its control shows it is that and nothing else. Any other miss stays one.
        // Rounding: its dabs one by one are today's, so what is lost is the moves of less than half a step.
        const bool rounding = rounded.same && rounded.p99 <= 1.0 && rounded.outside == 0 && asIs.within();
        std::printf("      points worked on: the laying every %u, today's dabs every %u to %u\n", stroke.lastStride, today.finest, today.coarsest);
        // Today's wide brush asks every second, fourth.. point, each dab by its own radius: 'outside' goes by the one that asks where the laying does.
        // (Only where some of them did ask elsewhere: at the same points it is the laying against today's once more, and shows no cause.)
        const bool coarser = (today.finest != stroke.lastStride || today.coarsest != stroke.lastStride) && fine.within();
        // The points outside alone: where the same dabs one by one at the laying's own places leave them all, what moves them is rounding too, however far the pen's
        // place has the rest from today's (that the p99 above judges).
        const bool edges = rounded.same && rounded.outside == 0 && asIs.same && asIs.farthest <= 10.0 && asIs.farthestEdges <= 0.0025;
        if ((miss == " OUTSIDE" && (rounding || coarser || edges)) || ((miss == " p99" || miss == " p99 OUTSIDE") && rounding)) {
            std::printf("      accounted for: %s\n", rounding ? "rounding, dab by dab" : coarser ? "today's dabs on other points" : "outside only, by rounding");
            miss.clear();
        }
        const bool asFar = miss == " OUTSIDE" && noFurther(asIs, rounded);
        rays = centers = every = once = Mesh{}; // (a real model's are gigabytes)
        if (miss == " OUTSIDE" && roundingInFineSteps(was, bvh, s, w, a, b)) miss.clear();
        if (!miss.empty() && asFar) {
            std::printf("      accounted for: no further out than today's own dabs one by one: %zu points by %.0f steps, theirs %zu by %.0f, of %zu moved\n", asIs.outside, asIs.farthest, rounded.outside, rounded.farthest, asIs.moved);
            miss.clear();
        }
        // The plane from fewer points than a dab's, for time (micro_lay_planes_from_fewer_points holds what that does), adds to the rounding: where (d) says rounding with a
        // plane as fine as a dab's, that is all there is. (cto 12-29, after the figures. So the stroke as it is laid has bounds of its own, and it is for three strokes at most.)
        if (miss == " OUTSIDE" && stroke.lastPlaneStride > today.planes && p99 <= 0.005f * highA && most <= 0.01f * highA && asIs.farthest <= 10.0 && asIs.farthestEdges <= 0.0025) {
            Mesh whole = was;
            MicroStroke other;
            other.layEnough = other.planeSamples;
            (void)atOnce(whole, bvh, s, w, other);
            static int used = 0;
            if (other.lastPlaneStride == today.planes && roundingInFineSteps(was, bvh, s, w, a, whole, 0, other.layEnough)) {
                std::printf("      accounted for: with its plane from every %u. point, as a dab's, and not every %u.: use %d, 3 at the most\n", today.planes, stroke.lastPlaneStride, ++used);
                CHECK(used <= 3);
                miss.clear();
            }
        }
    }
    std::fflush(stdout);
    return miss.empty() ? 0 : 1;
}

// Masks in waves over the ball: the base's and the level's own, soft; and steeper, so that parts under a stroke are held wholly.
struct Masked {
    Mesh soft, own, hardBase, hardOwn;
};
Masked masked(const Mesh& was) {
    Mesh soft = was, own = was;
    soft.mask.resize(soft.vertexCount());
    for (uint32_t v = 0; v < soft.vertexCount(); ++v) soft.mask[v] = 0.5f + 0.5f * std::sin(9.0f * soft.positions[v].x);
    MicroMesh& mm = mutableMicro(own);
    mm.mask.assign(mm.disp.size(), 0);
    for (uint32_t t = 0; t < own.triangleCount(); ++t) {
        MicroTriangle T;
        T.set(own, t, mm.n);
        for (uint32_t j = 0; j <= mm.n; ++j)
            for (uint32_t i = 0; i + j <= mm.n; ++i) {
                glm::vec3 p, n;
                T.eval(i, j, p, n);
                mm.mask[size_t(t) * mm.samples + MicroMesh::index(i, j, mm.n)] = uint8_t(std::lround(127.5f + 127.5f * std::sin(9.0f * p.x)));
            }
    }
    // The same masks steeper, so parts under the stroke are held wholly.
    Mesh hardBase = soft, hardOwn = own;
    for (float& v : hardBase.mask) v = std::clamp(0.5f + 1.6f * (v - 0.5f), 0.0f, 1.0f);
    for (uint8_t& v : mutableMicro(hardOwn).mask) v = uint8_t(std::clamp(std::lround(127.5f + 1.6f * (float(v) - 127.5f)), 0L, 255L));
    return {std::move(soft), std::move(own), std::move(hardBase), std::move(hardOwn)};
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
// Begun beside the outline, the brush's circle over it, and drawn out over it and back.
TEST(micro_lay_at_an_outline) {
    int missed = 0, all = 0;
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    const Camera cam = front();
    const float away = std::asin(1.0f / cam.distance); // (the ball's outline: where the eye's rays just touch it)
    const glm::vec3 rim(std::cos(away), 0.0f, std::sin(away));
    for (const bool begun : {true, false})
        for (const int kind : {0, 1, 2, 3})
            for (const float edges : {1.5f, 4.0f, 12.0f}) {
                Stroke s;
                s.type = kind < 2 ? BrushType::Clay : kind == 2 ? BrushType::Standard : BrushType::Flatten;
                s.invert = kind == 0, s.edges = edges;
                Way w;
                const float px = edges * was.micro->baseEdge / cam.worldPerPixel(rim, kHigh);
                const glm::vec2 at = pixelOf(cam, rim);
                const auto go = [&](float from, float to) { // (in radii beyond the outline)
                    const int count = int(std::abs(to - from) / 0.15f);
                    for (int i = 0; i <= count; ++i) w.push_back(pen(cam, at + glm::vec2((from + (to > from ? 0.15f : -0.15f) * float(i)) * px, 0.0f), px));
                };
                if (begun) go(0.8f, -2.2f);
                else go(-2.0f, 1.3f), go(1.3f, -2.0f);
                missed += one(was, bvh, s, begun ? "from rim" : "over rim", &w), ++all;
            }
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

// A dab's place is the first face of the grid its ray meets, as the dabs before it left it: at every dab, the pen's own rays and rays that skim an outline, against
// every face there is. (The laying looks through a thinned sample for the cells a ray can pass; one it left out would be a dab in the wrong place.)
TEST(micro_lay_its_rays_meet_what_every_face_says) {
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    const Camera cam = front();
    const float away = std::asin(1.0f / cam.distance);
    const glm::vec3 rim(std::cos(away), 0.0f, std::sin(away));
    int grew = 0; // strokes laid whole that went past where they were looked for
    for (const float edges : {1.5f, 4.0f, 12.0f})
        for (const bool carve : {false, true})
            for (const int dabs : {43, 200}) {
                Stroke s;
                s.type = BrushType::Clay, s.invert = carve, s.edges = edges, s.strength = dabs == 200 ? 1.0f : 0.5f;
                const float px = edges * was.micro->baseEdge / cam.worldPerPixel(rim, kHigh);
                const glm::vec2 at = pixelOf(cam, rim);
                Way w;
                for (int k = 0; k < dabs; ++k) { // from two radii inside the outline to one beyond, and back
                    const int lap = k / 20, in = k % 20;
                    w.push_back(pen(cam, at + glm::vec2((-2.0f + 0.15f * float(lap % 2 ? 19 - in : in)) * px, 0.0f), px));
                }
                Mesh m = was;
                MicroStroke stroke;
                MicroStroke::LayProof proof;
                stroke.layProof = &proof;
                stroke.begin(m);
                const auto cast = [&](const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) { return penAt(m, bvh, eye, ray, frontOnly, hit); };
                const bool laid = layMicroStroke(stroke, m, bvh, s.type, penOf(s, w), 0.0f, s.invert, cast); // (carved very deep it may say no: then its dabs go one by one)
                (void)stroke.end(m);
                std::printf("  %s Clay r %4.1f edges%s, %3d dabs: %zu rays, %zu of them skim, %zu meet a face, %zu DIFFER, worst %.5f edges, every %u-th point sampled, looked %d\n", laid ? "laid   " : "REFUSED", double(edges), carve ? " carved" : " raised", dabs, proof.rays, proof.skim,
                            proof.met, proof.differ, double(proof.worst), stroke.lastPlaneStride, stroke.layLooks);
                CHECK(laid || (carve && dabs == 200));
                CHECK(proof.dabs >= size_t(laid ? dabs : 20)); // (one that says no stops at its 24th dab or later: it looks once, not three times over)
                CHECK(proof.skim > proof.dabs);
                CHECK(proof.met * 4 > proof.rays);
                CHECK(proof.differ == 0);
                grew += laid && stroke.layLooks > 1;
            }
    CHECK(grew > 0);
}

// Seen at a slant, all rays the same way: what a dab raises meets the next one's ray beside its old place.
TEST(micro_lay_seen_at_a_slant) {
    int missed = 0, all = 0;
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    for (const float turned : {30.0f, 45.0f, 60.0f})
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten})
            for (const float edges : {1.5f, 4.0f, 12.0f}) {
                Stroke s;
                s.type = type, s.edges = edges, s.times = 2;
                Way w;
                const Camera cam = front();
                const float r = edges * was.micro->baseEdge, x = std::sin(turned * 0.01745329f), half = std::max(1.5f * r, 0.12f), step = 0.15f * r;
                const auto on = [&](float y) { return glm::vec3(x, y, std::sqrt(std::max(1.0f - x * x - y * y, 0.0f))); };
                const float px = r / cam.worldPerPixel(on(0.0f), kHigh);
                const int count = int(2.0f * half / step);
                for (int k = 0; k < s.times; ++k)
                    for (int i = 0; i <= count; ++i) w.push_back(pen(cam, pixelOf(cam, on(-half + step * float(k % 2 ? count - i : i))), px));
                missed += one(was, bvh, s, turned < 40.0f ? "at 30" : turned < 50.0f ? "at 45" : "at 60", &w), ++all;
                if (type != BrushType::Clay || edges < 2.0f) continue;
                s.invert = true, s.times = 1, w.resize(size_t(count) + 1); // (cut into detail: the widest shifts under the pen)
                missed += one(was, bvh, s, turned < 40.0f ? "at 30" : turned < 50.0f ? "at 45" : "at 60", &w), ++all;
            }
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

// Other strengths, Clay carved, masks that let a point move in part (the base's and the level's own, each fading across the stroke).
TEST(micro_lay_at_other_strengths_carved_and_under_soft_masks) {
    int missed = 0, all = 0;
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    const auto run = [&](const Mesh& m, BrushType type, float edges, float strength, int times, bool invert, const char* what) {
        Stroke s;
        s.type = type, s.edges = edges, s.strength = strength, s.times = times, s.invert = invert;
        missed += one(m, bvh, s, what), ++all;
    };
    for (const BrushType type : {BrushType::Standard, BrushType::Inflate, BrushType::Clay, BrushType::Flatten, BrushType::Trim})
        for (const float edges : {1.5f, 12.0f})
            for (const float strength : {0.25f, 1.0f}) run(was, type, edges, strength, 1, false, "detail");
    for (const float edges : {1.5f, 4.0f, 12.0f})
        for (const int times : {1, 5}) run(was, BrushType::Clay, edges, 0.5f, times, true, "detail");
    for (const int kind : {0, 1, 2}) // the pen presses harder and lets go again
        for (const float edges : {1.5f, 4.0f, 12.0f}) {
            Stroke s;
            s.type = kind ? BrushType::Clay : BrushType::Standard, s.invert = kind == 2, s.edges = edges, s.strength = 1.0f, s.pen = true;
            missed += one(was, bvh, s, "detail"), ++all;
            Mesh a = was, b = was; // (it tells: not the stroke of one strength)
            Stroke even = s;
            even.pen = false;
            byDabs(a, bvh, s, wayOf(s, was.micro->baseEdge)), byDabs(b, bvh, even, wayOf(s, was.micro->baseEdge));
            CHECK(!sameHeights(a, b));
        }
    const auto [soft, own, hardBase, hardOwn] = masked(was);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten})
        for (const int times : {1, 5}) run(soft, type, 4.0f, 0.5f, times, false, "softbase"), run(own, type, 4.0f, 0.5f, times, false, "softown");
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten}) run(hardBase, type, 4.0f, 0.5f, 5, false, "heldbase"), run(hardOwn, type, 4.0f, 0.5f, 5, false, "heldown");
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

// Control (d) with a step 4 times finer judges as with 8, on the two strokes 8 has called rounding: the same answer, and with the laying's plane set off on purpose by
// a few steps it is rounding no longer.
TEST(micro_lay_rounding_is_told_from_a_fault_in_steps_four_times_finer) {
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    const Masked m = masked(was);
    Stroke s;
    s.type = BrushType::Flatten, s.edges = 4.0f, s.strength = 0.5f, s.times = 5;
    for (const Mesh* level : {&m.hardBase, &m.hardOwn})
        for (const int off : {0, 3, -3, 5, -5}) {
            const Way w = wayOf(s, level->micro->baseEdge);
            Mesh a = *level, b = *level;
            byDabs(a, bvh, s, w);
            MicroStroke::tryPlaneOff = float(off) * level->micro->step;
            MicroStroke stroke;
            atOnce(b, bvh, s, w, stroke);
            std::printf("  %s, the laying's plane off by %d steps:\n", level == &m.hardBase ? "the base's mask" : "the level's own", off);
            const bool eight = roundingInFineSteps(*level, bvh, s, w, a, b, 8), four = roundingInFineSteps(*level, bvh, s, w, a, b, 4);
            MicroStroke::tryPlaneOff = 0.0f;
            CHECK(eight == (off == 0));
            CHECK(four == (off == 0));
        }
}

// The rule for points no further out than today's own (noFurther) lets such a stroke by, and not with one point a single step beyond them.
TEST(micro_lay_one_point_a_step_too_far_is_told) {
    const Mesh was = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(was);
    Stroke s;
    s.type = BrushType::Flatten, s.edges = 12.0f, s.strength = 1.0f;
    CHECK(one(was, bvh, s, "as it is") == 0);
    tryBeyond = true;
    const int told = one(was, bvh, s, "beyond");
    tryBeyond = false;
    CHECK(told == 1);
    Apart ones, laid;
    ones.same = laid.same = true, ones.outside = 4, ones.farthest = laid.farthest = 3.0, laid.farthestEdges = 0.0007, laid.moved = 100000;
    laid.outside = 8;
    CHECK(noFurther(laid, ones));
    laid.outside = 9; // more than twice as many
    CHECK(!noFurther(laid, ones));
    laid.outside = 8, laid.moved = 7999; // over 1 in 1,000
    CHECK(!noFurther(laid, ones));
    laid.moved = 100000, ones.outside = 0; // none of today's own: not for this rule
    CHECK(!noFurther(laid, ones));
}

// A 'no' from lay(): the dabs one by one from the same stroke, so today's heights to the bit, with one undo for all of it. At the first dab, in the middle, at
// the last; on tiles that stream in too.
TEST(micro_lay_that_says_no_leaves_the_dabs_one_by_one) {
    const auto check = [](const char* what, const auto& fresh, const BVH& bvh, const Stroke& s) {
        const Way w = wayOf(s, fresh().micro->baseEdge);
        const auto full = [](Mesh& m) {
            if (m.micro->focus) m.micro->focus->ensureAllFull(*m.micro, false);
        };
        Mesh was = fresh(), today = fresh();
        full(was);
        const auto undoToday = byDabs(today, bvh, s, w);
        full(today);
        CHECK(!sameHeights(today, was));
        Mesh before = today; // (a stroke that needed a wider range leaves the heights in the new step: today's undo gives them so)
        if (undoToday) undoToday->swapWith(before);
        full(before);
        for (const size_t at : {size_t(0), w.size() / 2, w.size() - 1}) {
            Mesh m = fresh();
            MicroStroke stroke;
            stroke.layLeaveAt = at;
            stroke.begin(m);
            const bool atOnce = layMicroStroke(stroke, m, bvh, s.type, penOf(s, w), 0.0f, s.invert, [&](const glm::vec3& eye, const glm::vec3& ray, bool frontOnly, RayHit& hit) { return penAt(m, bvh, eye, ray, frontOnly, hit); });
            auto undo = stroke.end(m);
            full(m);
            const bool same = sameHeights(m, today) && sameBase(m, was);
            CHECK(!atOnce && stroke.layLooks <= int(at) + 1); // (at most one more look for each dab before it)
            CHECK(same);
            CHECK(undo != nullptr);
            if (!undo) continue;
            undo->swapWith(m);
            full(m);
            const bool back = sameHeights(m, before) && sameBase(m, was);
            undo->swapWith(m);
            full(m);
            const bool again = sameHeights(m, today);
            CHECK(back);
            CHECK(again);
            std::printf("  %-8s %-9s r %4.1f%s, no at dab %zu of %zu after %d looks: %s, one undo %s, redo %s\n", what, brushName(s.type), double(s.edges), s.invert ? " carved" : s.pen ? " pen" : "", at + 1, w.size(), stroke.layLooks,
                        same ? "today's to the bit" : "ANOTHER STROKE", back ? "exact" : "WRONG", again ? "exact" : "WRONG");
        }
    };
    std::vector<Stroke> strokes(5);
    strokes[4].type = BrushType::Clay, strokes[4].strength = 1.0f, strokes[4].pen = true;
    strokes[1].type = strokes[2].type = BrushType::Clay, strokes[2].invert = true, strokes[2].edges = 12.0f, strokes[3].type = BrushType::Flatten, strokes[3].edges = 1.5f;
    const Mesh rough = roughSphere(6, 3, 0.5f);
    BVH bvh;
    bvh.build(rough);
    for (const Stroke& s : strokes) check("detail", [&] { return rough; }, bvh, s);
    const auto dir = std::filesystem::temp_directory_path() / "sf-micro-lay-no-test";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "streamed.sfdetail").string();
    std::string error;
    CHECK(focusWriteSyntheticHead(path, 20000, 4, error));
    const auto fresh = [&] {
        Mesh m;
        std::string why;
        CHECK(FocusDetail::open(path, m, why) != nullptr);
        return m;
    };
    const Mesh first = fresh();
    CHECK(first.micro && first.micro->focus);
    if (!first.micro || !first.micro->focus) return;
    BVH tree;
    tree.build(first);
    for (const Stroke& s : strokes) check("streamed", fresh, tree, s);
}

// What the planes' sample costs in shape: 2000 points under the dab against 3000, the largest difference anywhere.
TEST(micro_lay_planes_from_fewer_points) {
    double worst = 0.0;
    int coarser = 0;
    for (const float rough : {0.0f, 0.5f}) {
        const Mesh was = roughSphere(6, 3, rough);
        BVH bvh;
        bvh.build(was);
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Trim}) {
            if (rough == 0.0f && type == BrushType::Trim) continue; // (nothing stands out on a smooth form)
            for (const float edges : {4.0f, 12.0f})
                for (const int times : {1, 10}) { // (ten: whether it adds up)
                    Stroke s;
                    s.type = type, s.edges = edges, s.times = times;
                    const Way w = wayOf(s, was.micro->baseEdge);
                    Mesh a = was, b = was;
                    MicroStroke few, more;
                    more.layEnough = more.planeSamples; // (as a dab's)
                    (void)atOnce(a, bvh, s, w, few), (void)atOnce(b, bvh, s, w, more);
                    float high = 0.0f, off = 0.0f;
                    for (size_t i = 0; i < was.micro->disp.size(); ++i) {
                        const float h0 = float(was.micro->disp[i]) * was.micro->step, ha = float(a.micro->disp[i]) * a.micro->step, hb = float(b.micro->disp[i]) * b.micro->step;
                        high = std::max(high, std::abs(hb - h0)), off = std::max(off, std::abs(ha - hb));
                    }
                    const double share = 100.0 * double(off / std::max(high, 1e-12f));
                    worst = std::max(worst, share), coarser += few.lastPlaneStride > more.lastPlaneStride;
                    std::printf("  %s %-9s r %4.1f edges x%-2d: every %u. and every %u. point, at most %.5f edges apart, %.2f %% of the height\n", rough > 0.0f ? "detail" : "smooth", brushName(type), double(edges), times,
                                few.lastPlaneStride, more.lastPlaneStride, double(off / was.micro->baseEdge), share);
                    CHECK(share <= 0.5);
                }
        }
    }
    std::printf("  at most %.2f %%, in %d strokes the plane was coarser\n", worst, coarser);
    CHECK(coarser > 0);
}

// Control (d) tells a plane that is too coarse from rounding: from one in 16 of the points a dab's plane has, it is not rounding alone.
TEST(micro_lay_a_plane_too_coarse_is_told) {
    const Mesh was = roughSphere(6, 3, 0.0f);
    BVH bvh;
    bvh.build(was);
    Stroke s;
    s.type = BrushType::Flatten, s.edges = 12.0f, s.times = 5;
    const Way w = wayOf(s, was.micro->baseEdge);
    Took dabs;
    Mesh today = was, laid = was, broken = was;
    byDabs(today, bvh, s, w, 0, &dabs);
    MicroStroke as, bad;
    as.layEnough = as.planeSamples, bad.layEnough = 1.0f;
    atOnce(laid, bvh, s, w, as), atOnce(broken, bvh, s, w, bad);
    std::printf("  planes: a dab's from every %u. point, the broken one's from every %u.\n", dabs.planes, bad.lastPlaneStride);
    CHECK(bad.lastPlaneStride == 4 * dabs.planes);
    CHECK(roundingInFineSteps(was, bvh, s, w, today, laid, 0, as.layEnough));
    CHECK(!roundingInFineSteps(was, bvh, s, w, today, broken, 0, bad.layEnough));
}

TEST(micro_lay_on_streamed_tiles) {
    const auto dir = std::filesystem::temp_directory_path() / "sf-micro-lay-test";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "streamed.sfdetail").string();
    std::string error;
    CHECK(focusWriteSyntheticHead(path, 20000, 4, error));
    const auto fresh = [&] {
        Mesh m;
        std::string why;
        CHECK(FocusDetail::open(path, m, why) != nullptr);
        CHECK(m.micro && m.micro->focus);
        return m;
    };
    Mesh was = fresh();
    if (!was.micro || !was.micro->focus) return;
    was.micro->focus->ensureAllFull(*was.micro, false);
    const Mesh alone = was; // (its own copy, for the strokes that go one by one)
    BVH bvh;
    bvh.build(was);
    int missed = 0, all = 0;
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten})
        for (const float edges : {1.5f, 4.0f, 12.0f}) {
            Stroke s;
            s.type = type, s.edges = edges, s.times = 2;
            missed += one(alone, bvh, s, "streamed", nullptr, fresh), ++all;
        }
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

// A real model: SF_MICRO_LAY_FILE, a project with a Micro level. Seen from its thin side, the smoothest and the roughest place, strokes across each.
TEST(micro_lay_on_a_real_model) {
    const char* file = std::getenv("SF_MICRO_LAY_FILE");
    if (!file || !*file) return sf::test::skip("SF_MICRO_LAY_FILE names no model");
    Mesh was;
    {
        Document doc;
        std::string error;
        if (!loadProject(file, doc, error) || !doc.mesh.micro) {
            std::printf("  can't open %s: %s\n", file, error.c_str());
            CHECK(false);
            return;
        }
        was = std::move(doc.mesh);
    }
    mutableMicro(was).ensureTopology(was);
    BVH bvh;
    bvh.build(was);
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const glm::vec3& p : was.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    const glm::vec3 size = hi - lo;
    int tall = 0, thin = 0;
    for (int k = 1; k < 3; ++k) tall = size[k] > size[tall] ? k : tall, thin = size[k] < size[thin] ? k : thin;
    const int wide = 3 - tall - thin;
    const float edge = was.micro->baseEdge, round = 14.0f * edge;
    glm::vec3 ray(0.0f), side(0.0f), up(0.0f);
    ray[thin] = -1.0f, side[wide] = up[tall] = 1.0f;
    std::printf("  %zu base points, Micro %d, heights up to %.2f base edges\n", was.vertexCount(), was.micro->level, double(float(was.micro->rangeMax) * was.micro->step / edge));
    const auto eyeOver = [&](const glm::vec3& p) {
        glm::vec3 e = p;
        e[thin] = hi[thin] + 0.1f * size[thin];
        return e;
    };
    // How uneven the surface is round a place: the spread of its distance along the ray, in base edges; -1: it isn't all there (an outline, a gap in depth).
    const auto uneven = [&](const glm::vec3& at) {
        RayHit mid;
        if (!microRaycast(was, bvh, eyeOver(at), ray, mid)) return -1.0f;
        float sum = 0.0f, before = 0.0f;
        for (int k = 0; k <= 48; ++k) {
            const float a = 6.2831853f * float(k) / 16.0f, r = round * float(1 + k / 17) / 3.0f;
            RayHit h;
            if (!microRaycast(was, bvh, eyeOver(at + side * (std::cos(a) * r) + up * (std::sin(a) * r)), ray, h)) return -1.0f;
            const float off = (h.position[thin] - mid.position[thin]) / edge;
            if (std::abs(off) > 14.0f) return -1.0f;
            sum += std::abs(off - before), before = off;
        }
        return sum / 49.0f;
    };
    glm::vec3 places[2]{};
    float best[2] = {1e30f, -1.0f};
    for (int y = 1; y < 90; ++y)
        for (int x = 1; x < 60; ++x) {
            glm::vec3 p = lo;
            p[wide] += size[wide] * float(x) / 60.0f, p[tall] += size[tall] * float(y) / 90.0f;
            const float u = uneven(p);
            if (u < 0.0f) continue;
            if (u < best[0]) best[0] = u, places[0] = p;
            if (u > best[1]) best[1] = u, places[1] = p;
        }
    CHECK(best[1] > 0.0f);
    int missed = 0, all = 0;
    for (int k = 0; k < 2; ++k) {
        std::printf("  %s: uneven by %.3f base edges\n", k ? "roughest" : "smoothest", double(best[k]));
        for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten})
            for (const float edges : {1.5f, 4.0f, 12.0f})
                for (const int times : {1, 5}) {
                    Stroke s;
                    s.type = type, s.edges = edges, s.times = times;
                    Way w;
                    RayHit on;
                    CHECK(microRaycast(was, bvh, eyeOver(places[k]), ray, on));
                    Camera cam; // (a base edge 8 pixels wide)
                    cam.aspect = kWide / kHigh, cam.target = on.position, cam.distance = edge * kHigh / (16.0f * std::tan(cam.fovY * 0.5f));
                    cam.setOrientation(glm::quat_cast(glm::mat3(glm::cross(ray, up), up, -ray)));
                    const float r = edges * edge, half = 1.5f * r, step = 0.15f * r;
                    const int count = int(2.0f * half / step);
                    for (int j = 0; j < times; ++j)
                        for (int i = 0; i <= count; ++i) w.push_back(pen(cam, pixelOf(cam, on.position + side * (-half + step * float(j % 2 ? count - i : i))), r / cam.worldPerPixel(on.position, kHigh)));
                    missed += one(was, bvh, s, k ? "rough" : "skin", &w), ++all;
                }
    }
    std::printf("  %d of %d missed\n", missed, all);
    CHECK(missed == 0);
}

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
