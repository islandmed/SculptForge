// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Scale-adaptive dabs (Sculptor::adaptiveDabs): a big brush's stroke comes out as the exact path's, within a
// small tolerance, for every brush that takes the adaptive path; small brushes are unchanged, bit for bit.
// SF_BOOST_TRIS=15000000 times one big Clay stroke on the standard head (the 240 px case) both ways.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/BrushAlpha.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"
#include "core/ThreadPool.h"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>

using namespace sf;

namespace {

std::vector<glm::vec3>* g_record = nullptr; // (diagnosis: the exact run's centres, replayed)
const std::vector<glm::vec3>* g_replay = nullptr;
bool g_pressure = false; // the pen's pressure on the size: the first dab full, the rest 0.62 to 0.85 of it, dab by dab
int g_outline = -1;      // this dab is placed at g_outlineCentre (beside the model, its sphere holding a few vertices) instead
glm::vec3 g_outlineCentre{0.0f};
std::vector<std::pair<glm::vec3, glm::vec3>>* g_groupCentres = nullptr; // (the fused stroke's centres, as its groups took them)
float g_outlineRadius = 0.0f; // (the dab at g_outline takes this radius, if set)
float pressureRadius(float radius, int i) { return i > 0 ? radius * (0.62f + 0.23f * float((i * 7) % 11) / 10.0f) : radius; }

struct StrokeResult {
    Mesh mesh;
    SculptTimings timings;
    double ms = 0.0, flushMs = 0.0;
};

// A stroke of `dabs` dabs across the face of `head` (0.15 radius apart, as the app spaces them), X symmetry.
StrokeResult strokeOn(const Mesh& head, BrushType type, float radius, bool adaptive, int dabs = 16, bool alpha = false,
                      bool mask = false, float strength = 0.3f, int batch = 0, bool catchUp = false) {
    Document d = makeDoc(head);
    if (mask) { // a hard-edged mask over part of the stroke (such regions take the exact path)
        d.mesh.ensureMask();
        for (size_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y > 0.1f ? 1.0f : 0.0f;
    }
    BrushAlpha stamp;
    if (alpha) {
        stamp.width = stamp.height = 64;
        stamp.values.resize(64 * 64);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) stamp.values[size_t(y) * 64 + x] = 0.5f + 0.5f * std::sin(0.3f * float(x)) * std::cos(0.2f * float(y));
    }
    d.sculptor.adaptiveDabs = adaptive;
    d.sculptor.analyticNormals = adaptive; // (the exact path: neither)
    d.sculptor.groupCentres = g_groupCentres;
    d.sculptor.beginStroke(d.mesh, brushName(type));
    StrokeResult out;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < dabs; ++i) {
        if (batch > 0 && i % batch == 0) { // (the solver's batches: picked on the surface as each began)
            d.sculptor.endBatch(d.mesh, d.bvh);
            if (catchUp) d.sculptor.catchUpBehind(d.mesh, d.bvh, 0.35); // (as the solver does after each batch)
            d.sculptor.beginBatch();
        }
        DabParams p;
        // (with the pen's pressure: to and fro over the face, crossing itself, so any number of dabs stays on the model)
        const float t = g_pressure ? -0.5f + float(std::abs(i % 24 - 12)) / 12.0f : -0.5f + float(i) * 0.15f * radius;
        p.center = glm::vec3(t, 0.1f, 1.0f);
        if (RayHit hit; d.bvh.raycast(d.mesh, glm::vec3(t, 0.1f, 5.0f), glm::vec3(0, 0, -1), hit)) {
            p.center = hit.position;
            p.pickNormal = glm::normalize(hit.normal);
        }
        if (i == g_outline) {
            p.center = g_outlineCentre;
            p.pickNormal = glm::vec3(0.0f);
        }
        if (g_record) g_record->push_back(p.center);
        if (g_replay) p.center = (*g_replay)[size_t(i)];
        p.viewDir = p.pickDir = glm::vec3(0, 0, -1);
        p.radius = g_pressure ? pressureRadius(radius, i) : radius;
        if (i == g_outline && g_outlineRadius > 0.0f) p.radius = g_outlineRadius;
        p.strength = strength;
        p.strokeDelta = glm::vec3(0.15f * radius, 0, 0);
        if (alpha) p.alpha = &stamp;
        d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{true, false, false});
    }
    d.sculptor.endBatch(d.mesh, d.bvh);
    const auto t1 = std::chrono::steady_clock::now();
    d.sculptor.flushDraft(d.mesh, d.bvh);
    const auto t2 = std::chrono::steady_clock::now();
    out.timings = d.sculptor.timings;
    out.ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    out.flushMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    d.sculptor.endStroke();
    out.mesh = std::move(d.mesh);
    return out;
}

struct Difference {
    float moved = 0.0f, position = 0.0f, normalDeg = 0.0f; // the most; normalDeg: of 999 vertices in 1000
    double meanDeg = 0.0;
};
Difference compare(const Mesh& start, const Mesh& a, const Mesh& b) {
    Difference r;
    std::vector<float> deg;
    for (size_t v = 0; v < a.positions.size(); ++v) {
        const float moved = glm::length(a.positions[v] - start.positions[v]);
        r.moved = std::max(r.moved, moved);
        r.position = std::max(r.position, glm::length(a.positions[v] - b.positions[v]));
        if (moved == 0.0f) continue;
        deg.push_back(glm::degrees(std::acos(std::clamp(glm::dot(a.normals[v], b.normals[v]), -1.0f, 1.0f))));
        r.meanDeg += deg.back();
    }
    if (deg.empty()) return r;
    r.meanDeg /= double(deg.size());
    std::nth_element(deg.begin(), deg.begin() + std::ptrdiff_t(deg.size() * 999 / 1000), deg.end());
    r.normalDeg = deg[deg.size() * 999 / 1000];
    return r;
}

// Adaptive strokes against the exact ones, for the brushes that take the adaptive path, from `first` (of six), `count` of them.
void adaptiveMatchesExact(size_t first, size_t count) {
    const Mesh head = makeBenchHead(3'000'000); // ~1.5M vertices: a 0.6 radius holds well over the threshold
    struct Case {
        BrushType type;
        bool alpha = false, mask = false;
        float strength = 0.3f;
    };
    // (Inflate, Nudge, Clay Block, alpha brushes and masked regions take the exact path: adaptive_dabs_leave_small_brushes_alone checks it.)
    const Case cases[] = {Case{BrushType::Clay}, Case{BrushType::Standard}, Case{BrushType::Flatten},
                          Case{BrushType::Pinch}, Case{BrushType::Crease}, Case{BrushType::Trim}};
    for (size_t i = first; i < std::min(first + count, std::size(cases)); ++i) {
        const Case c = cases[i];
        const StrokeResult exact = strokeOn(head, c.type, 0.8f, false, 16, c.alpha, c.mask, c.strength);
        const StrokeResult fast = strokeOn(head, c.type, 0.8f, true, 16, c.alpha, c.mask, c.strength);
        const Difference d = compare(head, exact.mesh, fast.mesh);
        const double perDab = double(fast.timings.vertices) / double(std::max<uint64_t>(1, fast.timings.dabs));
        std::printf("  %-12s%s%s %.0fk verts/dab, moved %.4f, adaptive within %.2g (%.2f%%), normals: mean %.3f, 99.9%% within %.2f deg; %.0f vs %.0f ms\n",
                    brushName(c.type), c.alpha ? " alpha" : "", c.mask ? " mask" : "", perDab / 1e3, double(d.moved), double(d.position),
                    100.0 * double(d.position / std::max(d.moved, 1e-9f)), d.meanDeg, double(d.normalDeg), exact.ms, fast.ms);
        CHECK(d.moved > 1e-3f);                 // (the stroke did something)
        CHECK(perDab > double(Sculptor::kAdaptiveMinVertices)); // (on the adaptive path)
        CHECK(d.position <= 0.01f * d.moved);   // within 1% of how far the stroke moved the surface
        // After the stroke the exact normals of nearly the same surface (where a plane brush's crease line moved
        // by a hair, a few vertices' normals turn by some degrees).
        CHECK(d.meanDeg < 0.5);
    }
}

// Batches of 2-6 dabs placed in one pass (Sculptor::beginBatch), each picked on the surface as its batch began:
// strokes of `dabs` dabs, each brush in batches of 2 and of 6 (`bothSizes`), or in one of them, taking turns; the brushes
// from `first` (of six), `count` of them.
void fusedBatchesMatchExact(int dabs, bool bothSizes, size_t first, size_t count) {
    const Mesh head = makeBenchHead(3'000'000);
    const BrushType types[] = {BrushType::Clay, BrushType::Standard, BrushType::Flatten, BrushType::Pinch, BrushType::Crease,
                               BrushType::SharpCrease};
    for (size_t i = first; i < std::min(first + count, std::size(types)); ++i) {
        const BrushType type = types[i];
        std::vector<glm::vec3> centres;
        static const bool replay = std::getenv("SF_BOOST_REPLAY") != nullptr;
        if (replay) g_record = &centres;
        const StrokeResult exact = strokeOn(head, type, 0.8f, false, dabs); // (one exact stroke for both sizes)
        g_record = nullptr;
        for (int batch : {2, 6}) {
            if (!bothSizes && batch != (i % 2 ? 6 : 2)) continue;
            if (replay) g_replay = &centres;
            const StrokeResult fused = strokeOn(head, type, 0.8f, true, dabs, false, false, 0.3f, batch);
            g_replay = nullptr;
            const Difference d = compare(head, exact.mesh, fused.mesh);
            std::printf("  %-12s batches of %d: moved %.4f, within %.2g (%.2f%%), normals: mean %.3f, 99.9%% within %.2f deg; %.0f vs %.0f ms\n",
                        brushName(type), batch, double(d.moved), double(d.position),
                        100.0 * double(d.position / std::max(d.moved, 1e-9f)), d.meanDeg, double(d.normalDeg), exact.ms, fused.ms);
            CHECK(d.moved > 1e-3f);
            CHECK(d.position <= 0.025f * d.moved); // within 2.5% (the centres are picked as the batch began)
            CHECK(d.meanDeg < 0.5);
        }
    }
}

// The app's groups: 16 dabs, and up to 64 once the pen has lifted, on a ROUGH model the brush reaches through (front and back in
// its sphere, their normals nearly cancelling in the area normal), with the pen's pressure on the size, so the group's dabs are
// smaller than the stroke's first. Each stroke makes its own picks, as in the app. (Replaying the exact stroke's picks in the
// fused one is no fair test: a group expects picks made as it began and moves each by its earlier dabs, so that counts twice.)
// (A group took its sample's density from the stroke's first dab: the smaller dabs' planes turned by 20 degrees.)
Mesh roughHead() {
    Mesh model = makeBenchHead(3'000'000);
    for (size_t v = 0; v < model.vertexCount(); ++v) { // roughness of a scan, about a hundredth of the brush
        const glm::vec3 x = model.positions[v] * 90.0f;
        model.positions[v] += model.normals[v] * (0.006f * std::sin(x.x + 1.7f * std::sin(x.y)) * std::cos(x.z + 1.3f * std::sin(x.x)));
    }
    model.recomputeAllNormals();
    return model;
}
void fusedGroupsMatchExact(int dabs, int batch, std::initializer_list<BrushType> types) {
    const Mesh model = roughHead();
    for (const BrushType type : types) {
        g_pressure = true;
        const StrokeResult exact = strokeOn(model, type, 1.2f, false, dabs);
        const StrokeResult fused = strokeOn(model, type, 1.2f, true, dabs, false, false, 0.3f, batch);
        g_pressure = false;
        const Difference d = compare(model, exact.mesh, fused.mesh);
        std::printf("  %-12s groups of %d, %d dabs: moved %.4f, within %.2g (%.2f%%), normals: mean %.3f deg; %.0f vs %.0f ms\n", brushName(type), batch,
                    dabs, double(d.moved), double(d.position), 100.0 * double(d.position / std::max(d.moved, 1e-9f)), d.meanDeg, exact.ms, fused.ms);
        CHECK(d.moved > 1e-3f);
        CHECK(d.position <= 0.025f * d.moved);
    }
}

// One dab of a group beside the model, at its outline: its sphere holds a dozen vertices where the group's other dabs hold
// hundreds of thousands. What this shows: a tiny dab in a group breaks nothing (the group's other dabs come out as dab by
// dab, and the tiny one's few vertices too). It does NOT show that the tiny dab gets its own plane right: its vertices sit
// at the rim of its sphere, where the falloff is nearly nothing, and barely move either way. (That needs a thin tip inside
// the sphere, on a group above the sample's cap.)
void fusedGroupWithADabAtTheOutline(std::initializer_list<BrushType> types) {
    const Mesh model = roughHead();
    const int dabs = 17, batch = 8, outline = 5; // (the 6th dab: inside the first group, dabs before and after it)
    const float radius = 1.2f, r = pressureRadius(radius, outline);
    size_t top = 0;
    for (size_t v = 0; v < model.vertexCount(); ++v)
        if (model.positions[v].y > model.positions[top].y) top = v;
    const glm::vec3 apex = model.positions[top];
    const auto inside = [&](float up, std::vector<uint32_t>* which = nullptr) {
        const glm::vec3 c = apex + glm::vec3(0.0f, up, 0.0f);
        size_t n = 0;
        for (size_t v = 0; v < model.vertexCount(); ++v) {
            if (glm::length(model.positions[v] - c) > r) continue;
            ++n;
            if (which) which->push_back(uint32_t(v));
        }
        return n;
    };
    float lo = 0.0f, hi = r; // the sphere's centre this far above the model's top: at lo it holds more than 12 vertices, at hi 12 or fewer
    for (int i = 0; i < 40; ++i) {
        const float mid = 0.5f * (lo + hi);
        (inside(mid) > 12 ? lo : hi) = mid;
    }
    std::vector<uint32_t> few;
    inside(hi, &few);
    CHECK(few.size() >= 2 && few.size() <= 12);
    for (const BrushType type : types) {
        g_pressure = true;
        g_outline = outline;
        g_outlineCentre = apex + glm::vec3(0.0f, hi, 0.0f);
        const StrokeResult exact = strokeOn(model, type, radius, false, dabs);
        const StrokeResult fused = strokeOn(model, type, radius, true, dabs, false, false, 0.3f, batch);
        g_outline = -1;
        g_pressure = false;
        const Difference d = compare(model, exact.mesh, fused.mesh);
        float movedThere = 0.0f, offThere = 0.0f; // the outline dab's own vertices
        for (const uint32_t v : few) {
            movedThere = std::max(movedThere, glm::length(exact.mesh.positions[v] - model.positions[v]));
            offThere = std::max(offThere, glm::length(exact.mesh.positions[v] - fused.mesh.positions[v]));
        }
        std::printf("  %-12s a dab at the outline (%zu vertices): they moved %.4g, fused within %.2g of it; the stroke moved %.4f, within %.2g (%.2f%%)\n",
                    brushName(type), few.size(), double(movedThere), double(offThere), double(d.moved), double(d.position),
                    100.0 * double(d.position / std::max(d.moved, 1e-9f)));
        CHECK(d.moved > 1e-3f);
        CHECK(d.position <= 0.025f * d.moved);
        CHECK(offThere <= 0.025f * d.moved);
    }
}


// The group's plane alone: the fused stroke against the same dabs placed one by one AT THE CENTRES THE GROUP TOOK (its picks,
// moved by its earlier dabs), so neither the picks' age nor the carry is in the difference, only each dab's plane and sample.
// The model has a thin, rough spike; one dab of a group of 16 sits on it and reaches a few thousand vertices where the stroke's
// first dab reached a million. (A group took its sample's density from the stroke's first dab: that dab's plane came from a
// handful of samples.)
Mesh spikedHead(float cap, float length) {
    Mesh model = roughHead();
    size_t top = 0;
    for (size_t v = 0; v < model.vertexCount(); ++v)
        if (model.positions[v].y > model.positions[top].y) top = v;
    const glm::vec3 apex = model.positions[top], up = glm::normalize(model.normals[top]);
    for (size_t v = 0; v < model.vertexCount(); ++v) {
        const float d = glm::length(model.positions[v] - apex);
        if (d >= cap) continue;
        const float t = 1.0f - d / cap;
        model.positions[v] += up * (length * t * t * (3.0f - 2.0f * t));
    }
    model.recomputeAllNormals();
    return model;
}
struct PlaneAlone {
    float moved = 0.0f, off = 0.0f, movedThere = 0.0f, offThere = 0.0f;
    size_t there = 0;
};
PlaneAlone fusedPlaneAlone(const Mesh& model, BrushType type, float radius, float spikeRadius, int dabs, int batch, int onSpike) {
    size_t top = 0;
    for (size_t v = 0; v < model.vertexCount(); ++v)
        if (model.positions[v].y > model.positions[top].y) top = v;
    const glm::vec3 tip = model.positions[top];
    std::vector<glm::vec3> picks;
    std::vector<std::pair<glm::vec3, glm::vec3>> took;
    g_pressure = true;
    g_outline = onSpike, g_outlineCentre = tip, g_outlineRadius = spikeRadius;
    g_record = &picks, g_groupCentres = &took;
    const StrokeResult fused = strokeOn(model, type, radius, true, dabs, false, false, 0.3f, batch);
    g_record = nullptr, g_groupCentres = nullptr;
    std::vector<glm::vec3> centres = picks; // (a dab no group took keeps its pick)
    size_t at = 0;
    for (size_t i = 0; i < picks.size(); ++i)
        if (at < took.size() && took[at].first == picks[i]) centres[i] = took[at++].second;
    CHECK(at == took.size());
    g_replay = &centres;
    const StrokeResult exact = strokeOn(model, type, radius, false, dabs);
    g_replay = nullptr;
    g_outline = -1, g_outlineRadius = 0.0f, g_pressure = false;
    PlaneAlone r;
    for (size_t v = 0; v < model.vertexCount(); ++v) {
        const float moved = glm::length(exact.mesh.positions[v] - model.positions[v]);
        const float off = glm::length(exact.mesh.positions[v] - fused.mesh.positions[v]);
        r.moved = std::max(r.moved, moved), r.off = std::max(r.off, off);
        if (glm::length(model.positions[v] - tip) > spikeRadius) continue;
        ++r.there;
        r.movedThere = std::max(r.movedThere, moved), r.offThere = std::max(r.offThere, off);
    }
    std::printf("  %-9s plane alone, groups of %d, spike dab r %.2f (%zu vertices, %zu centres from groups): stroke moved %.4f, off %.2g (%.2f%%); on the spike moved %.4f, off %.2g (%.2f%% of the spike's own move)\n",
                brushName(type), batch, double(spikeRadius), r.there, took.size(), double(r.moved), double(r.off),
                100.0 * double(r.off / std::max(r.moved, 1e-9f)), double(r.movedThere), double(r.offThere),
                100.0 * double(r.offThere / std::max(r.movedThere, 1e-9f)));
    return r;
}
// (Main, before the fix, on this model: the stroke 4.6 % off and the spike's own move 105 % off with Standard, 3.8 % and 108 % with Clay.)
void fusedGroupPlaneOnAThinPart(std::initializer_list<BrushType> types) {
    const Mesh model = spikedHead(0.10f, 1.0f);
    for (const BrushType type : types) {
        const PlaneAlone r = fusedPlaneAlone(model, type, 1.2f, 0.8f, 33, 16, 21);
        CHECK(r.there >= 200 && r.there <= 5000); // (far fewer than the stroke's first dab, which reaches hundreds of thousands)
        CHECK(r.moved > 1e-3f && r.movedThere > 1e-3f);
        CHECK(r.off <= 0.025f * r.moved);
        CHECK(r.offThere <= 0.025f * r.movedThere);
    }
}

} // namespace

TEST(adaptive_dabs_fused_group_invariant_a_dab_on_a_thin_part_takes_the_plane_of_dab_by_dab) { fusedGroupPlaneOnAThinPart({BrushType::Standard, BrushType::Clay}); }
TEST(adaptive_dabs_fused_group_with_a_tiny_dab_at_the_outline_breaks_nothing) { fusedGroupWithADabAtTheOutline({BrushType::Standard, BrushType::Clay}); }
TEST(adaptive_dabs_fused_groups_of_8_match_exact_on_a_rough_model) { fusedGroupsMatchExact(17, 8, {BrushType::Standard, BrushType::Clay}); }
TEST(adaptive_dabs_fused_groups_of_16_match_exact_on_a_rough_model) { fusedGroupsMatchExact(33, 16, {BrushType::Standard, BrushType::Clay}); }

// Each brush's strokes take 1-3 s (the 3M-triangle head copied and its BVH built per stroke): the cases run as two
// tests of three brushes each, which the shards (tests/shard_times.inc) put on different processes.
// Unbatched: the full 16-dab strokes (with 8 the Trim stroke's few moved vertices make its mean normal turn 0.6 deg).
TEST(adaptive_dabs_match_exact_strokes) { adaptiveMatchesExact(0, 3); }
TEST(adaptive_dabs_match_exact_strokes_2) { adaptiveMatchesExact(3, 3); }
// Fused: strokes of 8 dabs (18 nightly). The stroke's length doesn't change the path a dab takes: the 0.8 radius on
// the 3M-triangle head holds every dab's region over Sculptor::kAdaptiveMinVertices (adaptive_dabs_match_exact_strokes
// checks it), and a batch of 6 still fuses (dabs 0-5, then 6-7). Each brush in one batch size, 2 and 6 taking turns,
// so both sizes and every brush's kernel are covered; nightly runs every brush in both, at full length.
TEST(adaptive_dabs_fused_batches_match_exact_strokes) { fusedBatchesMatchExact(8, false, 0, 3); }
TEST(adaptive_dabs_fused_batches_match_exact_strokes_2) { fusedBatchesMatchExact(8, false, 3, 3); }
TEST(nightly_adaptive_dabs_fused_batches_match_exact_strokes) { fusedBatchesMatchExact(18, true, 0, 6); }

TEST(adaptive_dabs_analytic_normals_match_finite_differences) {
    // PlaneKernel::offsetAndNormal against the moved surface's normal from offsets a hair apart, on a bumpy patch.
    for (BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Crease, BrushType::Pinch,
                           BrushType::SharpCrease, BrushType::Trim})
        for (float focal : {0.0f, -0.6f, 0.5f})
            for (bool invert : {false, true}) {
                PlaneKernel k;
                k.type = type;
                k.center = glm::vec3(0.05f, -0.02f, 0.0f);
                k.areaNormal = glm::normalize(glm::vec3(0.1f, 0.05f, 1.0f));
                k.areaCenter = glm::vec3(0.0f, 0.0f, -0.01f);
                k.strokeDir = glm::vec3(1, 0, 0);
                k.r = 0.5f;
                k.s = 0.6f;
                k.sign = invert ? -1.0f : 1.0f;
                k.invert = invert;
                k.focal = focal;
                const float kexp = std::exp2(2.0f * focal);
                float worst = 0.0f;
                for (int i = 0; i < 400; ++i) {
                    const float u = -0.45f + 0.9f * float(i % 20) / 19.0f, w = -0.45f + 0.9f * float(i / 20) / 19.0f;
                    const glm::vec3 x(u, w, 0.03f * std::sin(9.0f * u) * std::cos(7.0f * w));
                    const glm::vec3 n = glm::normalize(glm::vec3(-0.27f * std::cos(9.0f * u) * std::cos(7.0f * w),
                                                                 0.21f * std::sin(9.0f * u) * std::sin(7.0f * w), 1.0f));
                    glm::vec3 d;
                    const glm::vec3 a = k.offsetAndNormal(x, n, kexp, d);
                    CHECK(glm::length(d - k.offset(x)) < 1e-6f);
                    const glm::vec3 t1 = glm::normalize(glm::cross(n, glm::vec3(1, 0, 0))), t2 = glm::cross(n, t1);
                    const float h = 1e-3f;
                    const glm::vec3 p1 = t1 + (k.offset(x + t1 * h) - k.offset(x - t1 * h)) / (2.0f * h);
                    const glm::vec3 p2 = t2 + (k.offset(x + t2 * h) - k.offset(x - t2 * h)) / (2.0f * h);
                    const glm::vec3 fd = glm::normalize(glm::cross(p1, p2));
                    if (glm::dot(fd, n) <= 0.0f) continue; // (folded: both keep n)
                    // (a negative focal's falloff is infinitely steep at the rim: differences a hair apart can't follow)
                    if (k.r - glm::length(x - k.center) < 0.05f) continue;
                    // (where Clay / Trim cut in, the slope jumps: points a hair from the cut are skipped)
                    const float cut = glm::length(k.offset(x + t1 * 2e-3f) - k.offset(x - t1 * 2e-3f)) + glm::length(k.offset(x + t2 * 2e-3f) - k.offset(x - t2 * 2e-3f));
                    if ((type == BrushType::Clay || type == BrushType::Trim) && cut > 0.0f && glm::length(d) < 1e-4f) continue;
                    worst = std::max(worst, glm::degrees(std::acos(std::clamp(glm::dot(a, fd), -1.0f, 1.0f))));
                }
                if (worst >= 1.0f)
                    std::printf("  %s focal %.1f%s: analytic normals within %.3f deg\n", brushName(type), double(focal),
                                invert ? " inverted" : "", double(worst));
                CHECK(worst < 1.0f); // (Trim: its min(1, ...) bends the slope)
            }
}

TEST(adaptive_dabs_catch_up_behind_ends_exact) {
    // Catching up the exact normals behind the brush after each batch ends where flushing them all at the end does.
    const Mesh head = makeBenchHead(3'000'000);
    const StrokeResult once = strokeOn(head, BrushType::Clay, 0.8f, true, 18, false, false, 0.3f, 3, false);
    const StrokeResult spread = strokeOn(head, BrushType::Clay, 0.8f, true, 18, false, false, 0.3f, 3, true);
    // (The caught-up normals feed the later dabs' planes, which then move the surface by a hair differently.)
    const Difference d = compare(head, once.mesh, spread.mesh);
    std::printf("  spread catch-up vs one flush: within %.2g (%.3f%% of the move), normals mean %.4f deg; pen-up flush %.0f vs %.0f ms\n",
                double(d.position), 100.0 * double(d.position / std::max(d.moved, 1e-9f)), d.meanDeg, spread.flushMs, once.flushMs);
    CHECK(d.position <= 0.005f * d.moved);
    CHECK(d.meanDeg < 0.05);
}

TEST(adaptive_dabs_leave_small_brushes_alone) {
    // Small brushes, and the brushes that always take the exact path, come out bit for bit as before.
    const Mesh head = makeBenchHead(1'500'000);
    for (const auto& [type, radius, alpha] : {std::tuple{BrushType::Clay, 0.08f, false}, std::tuple{BrushType::Smooth, 0.8f, false},
                                              std::tuple{BrushType::Nudge, 0.8f, false}, std::tuple{BrushType::Inflate, 0.8f, false}, std::tuple{BrushType::ClayBlock, 0.8f, false}, std::tuple{BrushType::Standard, 0.8f, true}}) {
        const StrokeResult exact = strokeOn(head, type, radius, false, 8, alpha), fast = strokeOn(head, type, radius, true, 8, alpha);
        CHECK(exact.mesh.positions == fast.mesh.positions);
        CHECK(exact.mesh.normals == fast.mesh.normals);
    }
    const StrokeResult exact = strokeOn(head, BrushType::Clay, 0.8f, false, 8, false, true);
    const StrokeResult fast = strokeOn(head, BrushType::Clay, 0.8f, true, 8, false, true);
    CHECK(exact.mesh.positions == fast.mesh.positions); // (a masked region)
}

TEST(adaptive_dabs_normals_during_the_stroke) {
    // Mid-stroke (before the exact normals catch up) the adaptive ones are already close to the exact ones.
    const Mesh head = makeBenchHead(1'500'000);
    auto run = [&](bool adaptive) {
        Document d = makeDoc(head);
        d.sculptor.adaptiveDabs = adaptive;
        d.sculptor.analyticNormals = adaptive;
        d.sculptor.beginStroke(d.mesh, "Clay");
        for (int i = 0; i < 8; ++i) {
            DabParams p;
            p.center = glm::vec3(-0.3f + 0.09f * float(i), 0.1f, 0.0f);
            if (RayHit hit; d.bvh.raycast(d.mesh, glm::vec3(p.center.x, 0.1f, 5.0f), glm::vec3(0, 0, -1), hit))
                p.center = hit.position;
            p.radius = 0.6f;
            p.strength = 1.0f;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{});
        }
        Mesh m = d.mesh; // (before endStroke's exact normals)
        d.sculptor.endStroke();
        return m;
    };
    const Mesh exact = run(false), fast = run(true);
    double sum = 0.0;
    float worst = 0.0f;
    for (size_t v = 0; v < exact.normals.size(); ++v) {
        const float a = glm::degrees(std::acos(std::clamp(glm::dot(exact.normals[v], fast.normals[v]), -1.0f, 1.0f)));
        sum += a;
        worst = std::max(worst, a);
    }
    const double mean = sum / double(exact.normals.size());
    std::printf("  mid-stroke normals: mean %.4f deg, worst %.2f deg from the exact ones\n", mean, double(worst));
    CHECK(mean < 0.05);
    CHECK(worst < 5.0f);
}

TEST(adaptive_dabs_timing) {
    const char* env = std::getenv("SF_BOOST_TRIS");
    if (!env) return; // (a measurement, not a check: SF_BOOST_TRIS=15000000)
    if (const char* t = std::getenv("SF_BOOST_THREADS")) ThreadPool::setSharedThreadCount(std::atoi(t)); // (before first use)
    const Mesh head = makeBenchHead(size_t(std::strtod(env, nullptr)));
    const float radius = std::getenv("SF_BOOST_RADIUS") ? float(std::strtod(std::getenv("SF_BOOST_RADIUS"), nullptr)) : 0.7f;
    const int batch = std::getenv("SF_BOOST_BATCH") ? std::atoi(std::getenv("SF_BOOST_BATCH")) : 4;
    for (bool adaptive : {false, true}) {
        const StrokeResult r = strokeOn(head, BrushType::Clay, radius, adaptive, 16, false, false, 0.3f, adaptive ? batch : 0);
        const SculptTimings& t = r.timings;
        std::printf("  %s: %zu vertices, %.1f k verts/dab, %.1f ms/dab (kernel %.1f, normals %.1f, BVH %.1f), end %.0f ms\n",
                    adaptive ? "adaptive" : "exact   ", head.vertexCount(), double(t.vertices) / double(std::max<uint64_t>(1, t.dabs)) / 1e3,
                    r.ms / 16.0, t.kernelMs / 16.0, t.normalsMs / 16.0, t.bvhMs / 16.0, r.flushMs);
    }
}

// A batch collects its vertices round its dabs' centres as they were PICKED; the centres then go along with the surface the earlier dabs
// raise. 161 dabs 0.02 radii apart on a ball, from its front to where it leans 52 degrees away, in groups of 16: the centres are carried by
// up to the brush's radius, and the vertices a carried dab reached outside the collected ones stayed put. The same dabs, where the batch
// carried them, placed one by one by a second Sculptor say where every vertex belongs. (So it shows that no vertex is left out, not that the
// centres are where dab by dab would put them: both sides take the batch's.) Both cures are forced: the wider try (3 tries, no
// guess at the reach) and the cut (1 try); and the guess makes the second try rare.
TEST(fused_batch_moves_every_vertex_its_carried_dabs_reach) {
    const float radius = 0.55f, px = radius / 240.0f;
    const auto ball = [](Document& d) {
        d.setMesh(makeIcosphere(9)); // (2.6M vertices: a dab reaches about 190k, enough for a batch)
        d.syncBvh();
    };
    for (const bool mirrored : {false, true})
        for (const float strength : {0.2f, 0.5f})
            for (const auto& [tries, guess] : {std::pair{0, false}, std::pair{3, false}, std::pair{1, false}, std::pair{3, true}}) {
                Document s, one;
                ball(s), ball(one);
                Symmetry sym;
                sym.x = mirrored, sym.y = sym.z = false;
                s.sculptor.adaptiveDabs = true, one.sculptor.adaptiveDabs = false;
                s.sculptor.batchTriesMost = tries, s.sculptor.batchGuess = guess;
                s.sculptor.beginStroke(s.mesh, "Standard"), one.sculptor.beginStroke(one.mesh, "Standard");
                float carried = 0.0f;
                double ms = 0.0;
                size_t took[4] = {}, retriesBefore = 0; // (batches worked out once, twice, three times)
                for (int first = 0, n = 1; first < 161; first += n) {
                    n = first > 0 ? 16 : 1; // (a stroke's first dab is placed as it comes)
                    std::vector<DabParams> dabs;
                    for (int i = first; i < first + n; ++i) {
                        const glm::vec3 to = glm::normalize(glm::vec3((mirrored ? 0.3f : 0.0f) + 0.008f * float(i), 0.0f, 1.0f));
                        RayHit hit;
                        DabParams p;
                        CHECK(s.bvh.raycast(s.mesh, to * 4.0f, -to, hit));
                        p.center = hit.position, p.pickNormal = glm::normalize(hit.normal);
                        p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
                        p.radius = radius, p.strength = strength;
                        dabs.push_back(p);
                    }
                    std::vector<std::pair<glm::vec3, glm::vec3>> centres;
                    s.sculptor.groupCentres = &centres;
                    const auto t0 = std::chrono::steady_clock::now();
                    if (n > 1) s.sculptor.beginBatch();
                    for (const DabParams& p : dabs) s.sculptor.dab(s.mesh, s.bvh, BrushType::Standard, p, sym);
                    if (n > 1) s.sculptor.endBatch(s.mesh, s.bvh);
                    ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                    s.sculptor.groupCentres = nullptr;
                    if (n > 1) ++took[std::min<size_t>(3, 1 + s.sculptor.batchRetries - retriesBefore)], retriesBefore = s.sculptor.batchRetries;
                    if (n > 1) CHECK(centres.size() == dabs.size()); // (every dab went the fused way, once)
                    for (size_t i = 0; i < dabs.size(); ++i) {
                        DabParams p = dabs[i];
                        if (i < centres.size()) p.center = centres[i].second;
                        carried = std::max(carried, glm::distance(p.center, dabs[i].center) / px);
                        one.sculptor.dab(one.mesh, one.bvh, BrushType::Standard, p, sym);
                    }
                }
                float worst = 0.0f;
                size_t off = 0;
                for (size_t v = 0; v < s.mesh.positions.size(); ++v) {
                    const float d = glm::distance(s.mesh.positions[v], one.mesh.positions[v]) / px;
                    worst = std::max(worst, d), off += d > 0.25f;
                }
                std::printf("  strength %.1f%s, %s: carried up to %.0f px, off by up to %.2f px of a 240 px brush, %zu vertices by more than 0.25; worked out "
                            "again %zu, cut %zu; of 10 batches once %zu, twice %zu, more %zu; %.2f ms a dab\n",
                            double(strength), mirrored ? ", X symmetry" : "", tries == 0 ? "not looked at" : tries == 1 ? "cut at once" : guess ? "AS SHIPPED, with the guess" : "no guess",
                            double(carried), double(worst), off, s.sculptor.batchRetries, s.sculptor.batchCuts, took[1], took[2], took[3], ms / 161.0);
                if (tries == 0) CHECK(worst > 1.0f); // (the fault, as it was)
                if (tries == 3 && !guess) CHECK(s.sculptor.batchRetries > 0);
                if (guess) CHECK(s.sculptor.batchRetries <= 1); // (right nine times in ten)
                if (tries == 1) CHECK(s.sculptor.batchCuts > 0);
                if (tries > 0) CHECK(worst < (strength < 0.3f ? 0.25f : 3.0f)); // (what the sampled planes leave)
                s.undo.push(s.sculptor.endStroke()), one.undo.push(one.sculptor.endStroke());
            }
}

// The promise as an artist sees it (GeomInvariants.h): a big brush leaves no step in the surface where a batch's reach ends, and the mirrored
// side is the same. The stroke of the test above, X symmetry on, against the same dabs one by one: the roughest place of the move (its
// umbrella, in mean edges), in the falloff ring and inside, may be no rougher than theirs by more than a spike. With the reach not looked at it is.
TEST(fused_batch_invariant_no_step_where_its_reach_ends_and_symmetry_holds) {
    const float radius = 0.55f, px = radius / 240.0f;
    const Mesh model = makeIcosphere(9);
    const std::vector<uint32_t> mirror = geom::mirrorMapX(model);
    const float edge = geom::meanEdge(model);
    Symmetry sym;
    sym.x = true, sym.y = sym.z = false;
    for (const int tries : {0, 3}) {
        Document s, one;
        s.setMesh(model), one.setMesh(model);
        s.syncBvh(), one.syncBvh();
        s.sculptor.adaptiveDabs = true, one.sculptor.adaptiveDabs = false;
        s.sculptor.batchTriesMost = tries;
        s.sculptor.beginStroke(s.mesh, "Standard"), one.sculptor.beginStroke(one.mesh, "Standard");
        std::vector<glm::vec3> placed; // (both sides)
        for (int first = 0, n = 1; first < 161; first += n) {
            n = first > 0 ? 16 : 1;
            std::vector<DabParams> dabs;
            for (int i = first; i < first + n; ++i) {
                const glm::vec3 to = glm::normalize(glm::vec3(0.3f + 0.008f * float(i), 0.0f, 1.0f));
                RayHit hit;
                CHECK(s.bvh.raycast(s.mesh, to * 4.0f, -to, hit));
                DabParams p;
                p.center = hit.position, p.pickNormal = glm::normalize(hit.normal);
                p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
                p.radius = radius, p.strength = 0.2f;
                dabs.push_back(p);
            }
            std::vector<std::pair<glm::vec3, glm::vec3>> centres;
            s.sculptor.groupCentres = &centres;
            if (n > 1) s.sculptor.beginBatch();
            for (const DabParams& p : dabs) s.sculptor.dab(s.mesh, s.bvh, BrushType::Standard, p, sym);
            if (n > 1) s.sculptor.endBatch(s.mesh, s.bvh);
            s.sculptor.groupCentres = nullptr;
            for (size_t i = 0; i < dabs.size(); ++i) {
                DabParams p = dabs[i];
                if (i < centres.size()) p.center = centres[i].second;
                placed.push_back(p.center), placed.push_back(p.center * glm::vec3(-1.0f, 1.0f, 1.0f));
                one.sculptor.dab(one.mesh, one.bvh, BrushType::Standard, p, sym);
            }
        }
        s.undo.push(s.sculptor.endStroke()), one.undo.push(one.sculptor.endStroke());
        const geom::EdgeReport a = geom::edgeOutliers(s.mesh, model.positions, placed, radius, edge);
        const geom::EdgeReport b = geom::edgeOutliers(one.mesh, model.positions, placed, radius, edge);
        const float apart = geom::symmetryError(s.mesh, mirror) / px;
        std::printf("  %s: roughest place in the ring %.3f edges (one by one %.3f), inside %.3f (%.3f), spikes %d (%d); mirror off by %.3f px of a 240 px brush\n",
                    tries == 0 ? "reach not looked at" : "as shipped", double(a.worst), double(b.worst), double(a.interior), double(b.interior), a.spikes, b.spikes,
                    double(apart));
        const float rougher = std::max(a.worst - b.worst, a.interior - b.interior);
        if (tries == 0) {
            CHECK(rougher > geom::kSpike); // (the fault, as it was)
            continue;
        }
        CHECK(rougher <= geom::kSpike);
        CHECK(a.spikes <= b.spikes);
        CHECK(apart < 0.5f);
        CHECK(geom::nonFinite(s.mesh) == 0);
        CHECK(geom::invertedFaces(model.positions, s.mesh) <= geom::invertedFaces(model.positions, one.mesh));
    }
}
