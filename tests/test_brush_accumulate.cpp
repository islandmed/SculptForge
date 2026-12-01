// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Accumulate (a per-brush switch, DabParams::accumulate): on is how every brush has worked, strokes pile up where they overlap.
// Off, a stroke that crosses itself does not: within one stroke a vertex ends no further from where the stroke found it than the
// strongest single dab moved it. Measured on an even dense sphere with two strokes laid across each other (one stroke each, the pen
// never lifted between its dabs; the crossing is where they pile up), as the geometric invariants of tests/GeomInvariants.h.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include <algorithm>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

const geom::Fixture& sphere() {
    static const geom::Fixture f = [] {
        geom::Fixture x;
        x.mesh = makeIcosphere(6);
        x.bvh.build(x.mesh);
        return x;
    }();
    return f;
}

struct Result {
    std::vector<glm::vec3> before;
    Mesh after;
    float peak = 0.0f;       // the largest move of a vertex from where the stroke found it
    float peakStep = 0.0f;   // the largest move any one dab gave any vertex
    float overshoot = 0.0f;  // the most a vertex ended beyond the strongest single dab's move of it (0 = never)
    float ratio = 0.0f;      // the largest (moved / what its strongest dab alone moves it) over the vertices that one moves
    std::vector<glm::vec3> centers;
};

// `strokes` laid down as ONE stroke (one beginStroke ... endStroke: the crossing is the stroke crossing itself).
Result run(BrushType type, bool accumulate, const std::vector<std::vector<DabParams>>& strokes, const Symmetry& sym = Symmetry{false, false, false}) {
    Document d = geom::docFrom(sphere());
    Result r;
    r.before = d.mesh.positions;
    const size_t n = d.mesh.vertexCount();
    // What each vertex moves when each dab is alone on the untouched mesh (a dab's own reach: the strongest of them is the cap's reference).
    std::vector<float> alone(n, 0.0f);
    for (const auto& s : strokes)
        for (DabParams p : s) {
            Document one = geom::docFrom(sphere());
            CHECK(one.sculptor.beginStroke(one.mesh, brushName(type)));
            one.sculptor.dab(one.mesh, one.bvh, type, p, sym);
            one.undo.push(one.sculptor.endStroke());
            for (size_t v = 0; v < n; ++v) alone[v] = std::max(alone[v], glm::distance(one.mesh.positions[v], r.before[v]));
        }
    CHECK(d.sculptor.beginStroke(d.mesh, brushName(type)));
    for (const auto& s : strokes)
        for (DabParams p : s) {
            p.accumulate = accumulate;
            const std::vector<glm::vec3> was = d.mesh.positions;
            d.sculptor.dab(d.mesh, d.bvh, type, p, sym);
            for (size_t v = 0; v < n; ++v) {
                const float step = glm::distance(d.mesh.positions[v], was[v]);
                r.peakStep = std::max(r.peakStep, step);
            }
            r.centers.push_back(p.center);
        }
    CHECK((d.sculptor.pinchStateBytes() > 0) == !accumulate); // (the cap's start positions: held for the stroke only)
    d.undo.push(d.sculptor.endStroke());
    CHECK(d.sculptor.pinchStateBytes() == 0);
    for (size_t v = 0; v < n; ++v) {
        const float moved = glm::distance(d.mesh.positions[v], r.before[v]);
        r.peak = std::max(r.peak, moved);
        r.overshoot = std::max(r.overshoot, moved - 1.25f * alone[v]); // (a later dab sees the surface the earlier ones left: not exactly the pristine one's)
        if (alone[v] > 0.05f * r.peakStep) r.ratio = std::max(r.ratio, moved / alone[v]);
    }
    r.after = d.mesh;
    return r;
}

std::vector<std::vector<DabParams>> crossing(float radius, float strength, glm::vec3 at = glm::vec3(0.0f, 0.0f, 1.0f)) {
    auto s = geom::overlapStrokes(at, radius, strength, 0.125f);
    for (auto& stroke : s)
        for (DabParams& p : stroke) p.pressure = 1.0f; // (the cap compares dabs: the same pressure, so one is the strongest)
    return s;
}

} // namespace

TEST(accumulate_invariant_crossing_stroke) {
    const float radius = 0.3f;
    const auto strokes = crossing(radius, 0.5f);
    for (BrushType t : {BrushType::Standard, BrushType::Inflate, BrushType::Crease, BrushType::Clay, BrushType::Pinch, BrushType::SharpCrease}) {
        CHECK(brushAccumulates(t));
        const Result on = run(t, true, strokes), off = run(t, false, strokes);
        std::printf("accumulate %-12s peak on %.4f off %.4f (largest single dab %.4f), most moved / one dab: on %.2f off %.2f\n", brushName(t), on.peak,
                    off.peak, off.peakStep, on.ratio, off.ratio);
        CHECK(on.peak > 0.0f);
        // Off: no vertex ends beyond what its strongest dab alone moves it (a quarter of slack: the surface under a later dab is not
        // the pristine one). The brush that pulls to a plane (Clay) measures its plane from the surface the stroke has
        // left, so a later dab's reach is not the first one's: for them the crossing stays within one and a half of the strongest dab
        // of the stroke itself.
        if (t == BrushType::Clay) CHECK(off.peak <= 1.5f * off.peakStep);
        else CHECK(off.overshoot <= 0.05f * off.peakStep && off.ratio <= 1.25f); // (a sideways pinch also moves what a lone dab leaves)
        // ... and the crossing no longer piles up: it peaks well under what the same strokes build with the switch on.
        CHECK(off.peak < 0.75f * on.peak);
        CHECK(geom::nonFinite(off.after) == 0);
        const size_t flipsOn = geom::flippedFaces(on.before, on.after), flipsOff = geom::flippedFaces(off.before, off.after);
        std::printf("    flipped faces: on %zu off %zu\n", flipsOn, flipsOff);
        CHECK(flipsOff <= flipsOn);
    }
    // No switch where it means nothing, or where it crumples the result (Clay Block's flat slab turned 40 faces over).
    for (BrushType t : {BrushType::ClayBlock, BrushType::Smooth, BrushType::Move, BrushType::Layer, BrushType::Nudge, BrushType::Tendril, BrushType::Flatten})
        CHECK(!brushAccumulates(t));
}

TEST(accumulate_invariant_peak_is_one_dab) {
    // Along-the-normal brushes: the whole crossing stroke ends at what one dab at full pressure does there.
    const float radius = 0.3f;
    const auto strokes = crossing(radius, 0.5f);
    for (BrushType t : {BrushType::Standard, BrushType::Inflate}) {
        std::vector<std::vector<DabParams>> one(1, std::vector<DabParams>(1, strokes[0][strokes[0].size() / 2]));
        one[0][0].center = glm::vec3(0.0f, 0.0f, 1.0f);
        const Result single = run(t, true, one), off = run(t, false, strokes);
        std::printf("accumulate %-9s one dab %.4f, off crossing %.4f\n", brushName(t), single.peak, off.peak);
        CHECK(single.peak > 0.0f);
        CHECK(off.peak <= 1.1f * single.peak);
        CHECK(off.peak >= 0.8f * single.peak);
    }
}

TEST(accumulate_invariant_first_dab_is_unchanged) {
    // Nothing to cap on the first dab, so one dab (and a stroke that never overlaps itself) is the same on or off.
    DabParams p;
    p.center = glm::vec3(0.0f, 0.0f, 1.0f), p.viewDir = -p.center, p.radius = 0.3f, p.strength = 0.5f;
    for (BrushType t : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
        const Result on = run(t, true, {{p}}), off = run(t, false, {{p}});
        float worst = 0.0f;
        for (size_t v = 0; v < on.before.size(); ++v) worst = std::max(worst, glm::distance(on.after.positions[v], off.after.positions[v]));
        std::printf("accumulate %-9s one dab: on vs off differ by %.2g\n", brushName(t), worst);
        CHECK(on.peak > 0.0f);
        CHECK(worst <= 1e-6f);
    }
}

TEST(accumulate_invariant_falloff_edge_and_symmetry) {
    // The cap leaves a clean falloff ring (no spikes, no stair-steps), and a mirrored stroke stays mirrored.
    const float radius = 0.3f;
    const auto strokes = crossing(radius, 0.5f, glm::vec3(0.0f, 0.0f, 1.0f));
    const float edge = geom::meanEdge(sphere().mesh);
    const Result on = run(BrushType::Standard, true, strokes), off = run(BrushType::Standard, false, strokes);
    const geom::EdgeReport eon = geom::edgeOutliers(on.after, on.before, on.centers, radius, edge);
    const geom::EdgeReport eoff = geom::edgeOutliers(off.after, off.before, off.centers, radius, edge);
    std::printf("accumulate falloff ring: spikes on %d off %d, worst umbrella on %.3f off %.3f edges\n", eon.spikes, eoff.spikes, eon.worst, eoff.worst);
    CHECK(eoff.spikes <= eon.spikes);
    CHECK(eoff.worst <= std::max(geom::kSpike, eon.worst));

    // A stroke across the X mirror plane, with X symmetry: off keeps both halves alike (as on does).
    const auto across = crossing(radius, 0.5f, glm::normalize(glm::vec3(0.15f, 0.1f, 1.0f)));
    const std::vector<uint32_t> map = geom::mirrorMapX(sphere().mesh);
    Symmetry x{true, false, false};
    const Result mon = run(BrushType::Standard, true, across, x), moff = run(BrushType::Standard, false, across, x);
    const float son = geom::symmetryError(mon.after, map), soff = geom::symmetryError(moff.after, map);
    std::printf("accumulate X symmetry: error on %.2g off %.2g (peak off %.4f)\n", son, soff, moff.peak);
    CHECK(moff.peak > 0.0f);
    CHECK(soff <= std::max(1e-4f, 2.0f * son));
}

TEST(accumulate_off_does_not_leak_between_strokes) {
    // The cap is the stroke's own: a second stroke over the first builds on it again, and its state is freed when the stroke ends.
    Document d = geom::docFrom(sphere());
    DabParams p;
    p.center = glm::vec3(0.0f, 0.0f, 1.0f), p.viewDir = -p.center, p.radius = 0.3f, p.strength = 0.5f, p.accumulate = false;
    const std::vector<glm::vec3> before = d.mesh.positions;
    std::vector<float> peaks;
    for (int pass = 0; pass < 2; ++pass) {
        const std::vector<glm::vec3> was = d.mesh.positions;
        CHECK(d.sculptor.beginStroke(d.mesh, brushName(BrushType::Standard)));
        for (int i = 0; i < 6; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{false, false, false});
        d.undo.push(d.sculptor.endStroke());
        float peak = 0.0f;
        for (size_t v = 0; v < was.size(); ++v) peak = std::max(peak, glm::distance(d.mesh.positions[v], was[v]));
        peaks.push_back(peak);
    }
    std::printf("accumulate two strokes: peaks %.4f then %.4f\n", peaks[0], peaks[1]);
    CHECK(peaks[0] > 0.0f);
    CHECK(peaks[1] > 0.5f * peaks[0]); // (the second stroke adds its own dab's worth again)
    CHECK(d.sculptor.pinchStateBytes() == 0);
}
