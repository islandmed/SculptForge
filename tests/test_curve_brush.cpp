// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush along curve (src/core/CurveBrush.cpp): the promises on the dense sphere (a carve only cuts, the falloff edge
// along the whole line is clean, a curve with a mirror copy keeps the model symmetric), re-applying after the points
// moved gives exactly what a fresh stroke of the new line gives (and is one undo step), a stroke over it since drops
// the link instead of erasing that work, and the refusals. curve_reapply (the stroke following a moved point when
// it is let go): the same result as a fresh stroke with the curve still the active Part, one undo step with the point
// move (undo brings both back, redo both forward), still following after an undo, and its refusals.
#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/CurveBrush.h"
#include "core/Tube.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

using namespace sf;
using glm::vec3;

namespace {

// Points on the unit sphere's front (z > 0), an arc from left to right through `lift` above the equator.
std::string arcOnSphere(float lift, int n = 7, float span = 0.6f) {
    std::ostringstream s;
    for (int i = 0; i < n; ++i) {
        const float a = -span + 2.0f * span * float(i) / float(n - 1);
        const vec3 p = glm::normalize(vec3(std::sin(a), lift + 0.15f * std::sin(3.0f * a), std::cos(a)));
        s << (i ? " " : "") << p.x << "," << p.y << "," << p.z;
    }
    return s.str();
}

std::vector<vec3> lineOf(const Document& doc, int curve, float step) {
    std::vector<vec3> out;
    for (const TubeSample& s : tubeCenterline(doc.partMesh(curve).tube, step)) out.push_back(s.position);
    return out;
}

int addCurve(Document& doc, CommandRegistry& reg, const std::string& points, float radius, bool mirror = false) {
    Args a{{"points", points}, {"radius", double(radius)}, {"curve", true}};
    if (mirror) a["symmetry"] = std::string("x");
    std::vector<uint32_t> ids;
    for (const Part& p : doc.parts) ids.push_back(p.id);
    CHECK(reg.execute(doc, "tube_new", a).ok);
    for (int i = 0; i < doc.partCount(); ++i) // (the new Part goes right after the active one, not at the end)
        if (std::find(ids.begin(), ids.end(), doc.parts[size_t(i)].id) == ids.end()) return i;
    return -1;
}

} // namespace

// A carve (Standard inverted) along a curve on the 1.3M sphere: no vertex rises along its normal, nothing moves
// beyond the dabs' reach, the falloff ring along the whole line has no spikes, and nothing folds. Prints the time
// (the cost of one apply or re-apply on a 1M+ mesh: the bench row).
TEST(curve_brush_invariant_carve_cuts_only_with_a_clean_edge_on_the_dense_sphere) {
    curveBrushForget();
    Document doc = geom::denseSphere();
    CommandRegistry reg;
    const float radius = 0.04f;
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), radius);
    CHECK(doc.activePart == 0 && curve == 1);
    const std::vector<vec3> before = doc.mesh.positions, normals = doc.mesh.normals;
    const auto t0 = std::chrono::steady_clock::now();
    const CommandResult r = reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Standard")},
                                                              {"invert", true}, {"strength", 0.6}});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(r.ok);
    std::printf("  curve_stroke on %zu triangles: %.1f ms (%s)\n", doc.mesh.triangleCount(), ms, r.message.c_str());
    const float edge = geom::meanEdge(doc.mesh);
    const float sink = geom::maxSink(before, doc.mesh, normals), rise = geom::maxRise(before, doc.mesh, normals);
    const std::vector<vec3> centres = lineOf(doc, curve, radius * 0.5f);
    const float outside = geom::maxMoveOutside(before, doc.mesh, centres, 1.05f * radius);
    std::printf("  sink %.5f  rise %.6f  outside %.6f (edge %.5f)\n", sink, rise, outside, edge);
    CHECK(sink > 0.1f * edge);
    CHECK(rise <= 0.02f * sink);
    CHECK(outside <= 1e-6f);
    const geom::EdgeReport e = geom::edgeOutliers(doc.mesh, before, centres, radius, edge);
    std::printf("  edge ring: %d vertices, worst %.3f, spikes %d\n", e.ring, e.worst, e.spikes);
    CHECK(e.ring > 100 && e.spikes == 0);
    CHECK(geom::nonFinite(doc.mesh) == 0 && geom::flippedFaces(before, doc.mesh) == 0);
    CHECK(ms < timeLimit(20000.0));
}

// A curve with a mirror copy strokes both sides: the sphere stays mirror-symmetric in X.
TEST(curve_brush_invariant_mirror_copy_keeps_symmetry) {
    curveBrushForget();
    Document doc = geom::denseSphere();
    CommandRegistry reg;
    const std::vector<uint32_t> map = geom::mirrorMapX(doc.mesh);
    // An arc on the right half only (x > 0), the mirror copy on the left.
    std::ostringstream s;
    for (int i = 0; i < 6; ++i) {
        const vec3 p = glm::normalize(vec3(0.25f + 0.08f * float(i), -0.2f + 0.1f * float(i), 1.0f));
        s << (i ? " " : "") << p.x << "," << p.y << "," << p.z;
    }
    const int curve = addCurve(doc, reg, s.str(), 0.035f, true);
    CHECK(reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Inflate")}, {"strength", 0.5}}).ok);
    CHECK(geom::maxMove(geom::denseSphereFixture().mesh.positions, doc.mesh) > 1e-3f);
    const float err = geom::symmetryError(doc.mesh, map);
    std::printf("  symmetry error %.7f\n", err);
    CHECK(err < 1e-4f);
}

// Move a point and apply again: the surface is exactly what a fresh stroke of the moved curve gives on the untouched
// sphere (the first stroke is put back, every brush, not just additive ones), in one undo step: undo goes back to the
// first stroke, undo again to the sphere.
TEST(curve_brush_reapply_after_moving_a_point_equals_a_fresh_stroke) {
    for (const char* brush : {"Inflate", "Smooth", "Crease"}) {
        curveBrushForget();
        Document doc = geom::denseSphere();
        CommandRegistry reg;
        const std::vector<vec3> sphere = doc.mesh.positions;
        const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
        const Args stroke{{"curve", double(curve)}, {"brush", std::string(brush)}, {"strength", 0.7}};
        CHECK(reg.execute(doc, "curve_stroke", stroke).ok);
        CHECK(curveBrushLinked(doc, curve));
        const std::vector<vec3> first = doc.mesh.positions;
        // Move the middle point up (the curve is the active Part while it's edited, as the dots make it).
        doc.selectPart(curve);
        TubePoint mid = doc.mesh.tube.points[3];
        const vec3 moved = glm::normalize(mid.position + vec3(0.0f, 0.12f, 0.0f));
        std::ostringstream at;
        at << moved.x << "," << moved.y << "," << moved.z;
        CHECK(reg.execute(doc, "tube_set_point", {{"index", 3.0}, {"position", at.str()}}).ok);
        doc.selectPart(0);
        const CommandResult again = reg.execute(doc, "curve_stroke", stroke);
        CHECK(again.ok && again.message.rfind("Re-applied", 0) == 0);
        const std::vector<vec3> reapplied = doc.mesh.positions;
        CHECK(geom::maxMove(first, doc.mesh) > 1e-4f); // (the line moved, so did the stroke)
        CHECK(geom::maxMove(sphere, doc.mesh) > 1e-4f);

        // A fresh sphere stroked with the moved curve.
        curveBrushForget();
        Document fresh = geom::denseSphere();
        const int c2 = addCurve(fresh, reg, arcOnSphere(0.1f), 0.04f);
        fresh.selectPart(c2);
        CHECK(reg.execute(fresh, "tube_set_point", {{"index", 3.0}, {"position", at.str()}}).ok);
        fresh.selectPart(0);
        CHECK(reg.execute(fresh, "curve_stroke", {{"curve", double(c2)}, {"brush", std::string(brush)}, {"strength", 0.7}}).ok);
        float diff = 0.0f;
        for (size_t v = 0; v < reapplied.size(); ++v) diff = std::max(diff, glm::distance(reapplied[v], fresh.mesh.positions[v]));
        std::printf("  %s: re-applied vs fresh %.8f\n", brush, diff);
        CHECK(diff < 1e-5f);

        CHECK(reg.execute(doc, "undo").ok);
        float back = 0.0f;
        for (size_t v = 0; v < first.size(); ++v) back = std::max(back, glm::distance(doc.mesh.positions[v], first[v]));
        CHECK(back < 1e-6f);
        CHECK(reg.execute(doc, "undo").ok);
        back = 0.0f;
        for (size_t v = 0; v < sphere.size(); ++v) back = std::max(back, glm::distance(doc.mesh.positions[v], sphere[v]));
        CHECK(back < 1e-6f);
    }
}

// A stroke over the curve's work since: applying again keeps that work (the link is dropped and the message says
// why) and adds the new stroke on top.
TEST(curve_brush_stroke_over_it_since_drops_the_link) {
    curveBrushForget();
    Document doc = geom::denseSphere();
    CommandRegistry reg;
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
    CHECK(reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Inflate")}}).ok);
    CHECK(reg.execute(doc, "stroke", {{"points", std::string("0,0.1,1.2")}, {"brush", std::string("Clay")}, {"radius", 0.1}}).ok);
    CHECK(!curveBrushLinked(doc, curve));
    const std::vector<vec3> was = doc.mesh.positions;
    const CommandResult r = reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Inflate")}});
    CHECK(r.ok && r.message.find("stays") != std::string::npos);
    // Nothing went down: the earlier inflate and the clay are still there, the new one on top.
    float sank = 0.0f;
    for (size_t v = 0; v < was.size(); ++v) sank = std::max(sank, -glm::dot(doc.mesh.positions[v] - was[v], glm::normalize(was[v])));
    CHECK(sank < 1e-4f);
}

TEST(curve_brush_refusals) {
    curveBrushForget();
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeIcosphere(4));
    doc.addPart(makeIcosphere(3), "Other", false);
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.05f);
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", std::string("Other")}}).ok); // not a curve
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", std::string("Nope")}}).ok);
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Move")}}).ok);
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"strength", 2.0}}).ok);
    doc.selectPart(curve);
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", double(curve)}}).ok); // the curve is the active Part
    doc.selectPart(0);
    // A curve far from the surface: nothing to stroke.
    const int far = addCurve(doc, reg, "5,5,5 6,5,5", 0.05f);
    CHECK(!reg.execute(doc, "curve_stroke", {{"curve", double(far)}, {"brush", std::string("Inflate")}}).ok);
    // A very long thin curve is capped, not hung.
    const int longCurve = addCurve(doc, reg, arcOnSphere(0.0f, 7, 1.4f), 0.0005f);
    const auto t0 = std::chrono::steady_clock::now();
    const CommandResult capped = reg.execute(doc, "curve_stroke", {{"curve", double(longCurve)}, {"brush", std::string("Inflate")}, {"width", 40.0}, {"spacing", 0.02}});
    std::printf("  long thin curve: %s\n", capped.message.c_str());
    CHECK(capped.ok);
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 10.0);
}

namespace {

// The middle point (3) of the arc moved up by `dy`, as tube_set_point's position.
std::string movedMid(const Document& doc, int curve, float dy) {
    const vec3 p = glm::normalize(doc.partMesh(curve).tube.points[3].position + vec3(0.0f, dy, 0.0f));
    std::ostringstream at;
    at << p.x << "," << p.y << "," << p.z;
    return at.str();
}

// A fresh dense sphere stroked once along the arc with its middle point at `mid` (the strokes remembered for other
// documents stay: the one under test keeps following).
std::vector<vec3> freshStroke(CommandRegistry& reg, const std::string& mid, const char* brush) {
    Document fresh = geom::denseSphere();
    const int c = addCurve(fresh, reg, arcOnSphere(0.1f), 0.04f);
    fresh.selectPart(c);
    CHECK(reg.execute(fresh, "tube_set_point", {{"index", 3.0}, {"position", mid}}).ok);
    fresh.selectPart(0);
    CHECK(reg.execute(fresh, "curve_stroke", {{"curve", double(c)}, {"brush", std::string(brush)}, {"strength", 0.7}}).ok);
    return fresh.mesh.positions;
}

float farthest(const std::vector<vec3>& a, const std::vector<vec3>& b) {
    float d = 0.0f;
    for (size_t v = 0; v < a.size() && v < b.size(); ++v) d = std::max(d, glm::distance(a[v], b[v]));
    return a.size() == b.size() ? d : 1e9f;
}

} // namespace

// The stroke follows a moved point with the curve still the active Part (as after dragging its dot): the sphere ends
// exactly as a fresh stroke of the moved curve leaves it, the curve stays active, and undo takes back the point AND the
// re-applied stroke as one step (redo brings both). After that undo it still follows: moved again, again exact.
// Prints the time (the bench row: what a point's release costs on the 1.3M sphere).
TEST(curve_brush_invariant_reapply_follows_a_moved_point_in_one_undo_step) {
    CommandRegistry reg;
    const char* brush = "Crease";
    curveBrushForget();
    Document doc = geom::denseSphere();
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
    CHECK(reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string(brush)}, {"strength", 0.7}}).ok);
    const std::vector<vec3> first = doc.mesh.positions;
    const TubePoint was = doc.partMesh(curve).tube.points[3];
    const std::string mid = movedMid(doc, curve, 0.12f), mid2 = movedMid(doc, curve, -0.1f);

    doc.selectPart(curve);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 3.0}, {"position", mid}}).ok);
    CHECK(curveBrushCanReapply(doc, curve));
    const auto t0 = std::chrono::steady_clock::now();
    const CommandResult r = reg.execute(doc, "curve_reapply", {{"curve", double(curve)}, {"join", true}});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  curve_reapply on %zu triangles: %.1f ms (%s)\n", doc.partMesh(0).triangleCount(), ms, r.message.c_str());
    CHECK(r.ok && r.message.rfind("Re-applied", 0) == 0);
    CHECK(doc.activePart == curve);
    const std::vector<vec3> followed = doc.partMesh(0).positions;
    const std::vector<vec3> expected = freshStroke(reg, mid, brush);
    std::printf("  followed vs fresh %.8f\n", farthest(followed, expected));
    CHECK(farthest(followed, expected) < 1e-5f);
    CHECK(farthest(followed, first) > 1e-4f);

    // One undo (the curve active): the point and the stroke both go back.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.activePart == curve);
    CHECK(glm::distance(doc.mesh.tube.points[3].position, was.position) < 1e-6f);
    CHECK(farthest(doc.partMesh(0).positions, first) < 1e-6f);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(farthest(doc.partMesh(0).positions, followed) < 1e-6f);
    CHECK(reg.execute(doc, "undo").ok);

    // Still following after the undo (the first stroke is on the surface again): moved down this time.
    CHECK(curveBrushCanReapply(doc, curve));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 3.0}, {"position", mid2}}).ok);
    CHECK(reg.execute(doc, "curve_reapply", {{"curve", double(curve)}, {"join", true}}).ok);
    CHECK(farthest(doc.partMesh(0).positions, freshStroke(reg, mid2, brush)) < 1e-5f);
    CHECK(ms < timeLimit(20000.0));
}

// Nothing to follow: no stroke from the curve, a stroke over its work since (that work stays, the surface is not
// touched), the Part it was made on deleted.
TEST(curve_brush_reapply_refusals) {
    curveBrushForget();
    Document doc = geom::denseSphere();
    CommandRegistry reg;
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
    CHECK(!curveBrushCanReapply(doc, curve));
    const CommandResult none = reg.execute(doc, "curve_reapply", {{"curve", double(curve)}});
    CHECK(!none.ok && none.message.find("no stroke") != std::string::npos);
    CHECK(!reg.execute(doc, "curve_reapply", {{"curve", std::string("Nope")}}).ok);

    CHECK(reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Inflate")}}).ok);
    CHECK(reg.execute(doc, "stroke", {{"points", std::string("0,0.1,1.2")}, {"brush", std::string("Clay")}, {"radius", 0.1}}).ok);
    const std::vector<vec3> was = doc.mesh.positions;
    doc.selectPart(curve);
    CHECK(!curveBrushCanReapply(doc, curve));
    const CommandResult stays = reg.execute(doc, "curve_reapply", {{"curve", double(curve)}, {"join", true}});
    CHECK(!stays.ok && stays.message.find("stays") != std::string::npos);
    CHECK(doc.activePart == curve);
    CHECK(farthest(doc.partMesh(0).positions, was) == 0.0f);

    // The Part it was made on is gone.
    doc.selectPart(0);
    CHECK(reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Inflate")}}).ok);
    const int curveId = int(doc.parts[size_t(curve)].id);
    CHECK(reg.execute(doc, "part_delete", {{"index", 0.0}}).ok);
    const int now = doc.partIndex(uint32_t(curveId));
    CHECK(now >= 0);
    CHECK(!curveBrushCanReapply(doc, now));
    CHECK(!reg.execute(doc, "curve_reapply", {{"curve", double(now)}}).ok);
}

// Spacing (the Tool > Tube > Brush along curve slider, curve_stroke `spacing`, in dab radii): 2 puts one stamp after
// another edge to edge, so the line has quiet gaps between the stamps (an alpha reads as a repeating pattern); the
// brush's own 0.15 overlaps them into one unbroken band. Counts the dabs and the quiet stretches along the line.
TEST(curve_brush_spacing_two_gives_one_clean_stamp_per_step) {
    const float radius = 0.04f;
    struct Run { int dabs = 0, gaps = 0; float peak = 0.0f; };
    auto run = [&](double spacing) {
        curveBrushForget();
        Document doc = geom::denseSphere();
        CommandRegistry reg;
        const int curve = addCurve(doc, reg, arcOnSphere(0.1f), radius);
        const std::vector<vec3> before = doc.mesh.positions;
        Args a{{"curve", double(curve)}, {"brush", std::string("Standard")}, {"strength", 0.6}};
        if (spacing > 0.0) a["spacing"] = spacing;
        const CommandResult r = reg.execute(doc, "curve_stroke", a);
        CHECK(r.ok);
        Run out;
        const size_t at = r.message.find(": ");
        out.dabs = at == std::string::npos ? 0 : std::atoi(r.message.c_str() + at + 2);
        std::vector<float> moved(before.size());
        for (size_t i = 0; i < before.size(); ++i) out.peak = std::max(out.peak, moved[i] = glm::distance(before[i], doc.mesh.positions[i]));
        // Walk the line: a point is quiet when no vertex within 0.1 radius of it moved more than 3% of the peak.
        std::vector<vec3> loud;
        for (size_t i = 0; i < before.size(); ++i)
            if (moved[i] >= 0.03f * out.peak) loud.push_back(before[i]);
        bool inGap = false;
        for (const vec3& p : lineOf(doc, curve, radius * 0.125f)) {
            const bool quiet = std::none_of(loud.begin(), loud.end(), [&](const vec3& v) { return glm::distance(v, p) < 0.1f * radius; });
            if (quiet && !inGap) ++out.gaps;
            inGap = quiet;
        }
        return out;
    };
    const Run own = run(0.0), two = run(2.0);
    std::printf("  own spacing: %d dabs, %d quiet gaps; spacing 2: %d dabs, %d quiet gaps\n", own.dabs, own.gaps, two.dabs, two.gaps);
    CHECK(own.dabs >= 5 * two.dabs); // 0.15 against 2 (the line is sampled every quarter radius, so about 7 times as many)
    CHECK(own.gaps == 0);            // one unbroken band
    CHECK(two.dabs >= 4);
    CHECK(two.gaps >= two.dabs - 2); // a quiet stretch between every two stamps (the ends may lie off the line)
}

// The alpha's options along a curve (Alpha > Follow stroke direction, Angle, Angle jitter; curve_stroke alpha_follow,
// alpha_angle, alpha_jitter, alpha_seed): an asymmetric alpha (Stitches) is turned by each, a turn of 180 either way is the
// same stamp, the same seed strokes the same again (so a re-applied stroke is the one it replaces) and another seed does not.
namespace {

std::vector<vec3> curveStrokePositions(const Args& extra, double* dabsOut = nullptr, float* spacingOut = nullptr) {
    curveBrushForget();
    Document doc = geom::denseSphere();
    BrushAlpha alpha;
    CHECK(BrushAlpha::builtin("stitches", alpha));
    doc.brushAlpha = alpha;
    CommandRegistry reg;
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
    Args a{{"curve", double(curve)}, {"brush", std::string("Standard")}, {"strength", 0.6}, {"spacing", 1.0}};
    for (const auto& kv : extra) a[kv.first] = kv.second;
    const CommandResult r = reg.execute(doc, "curve_stroke", a);
    CHECK(r.ok);
    if (dabsOut) {
        const size_t at = r.message.find(": ");
        *dabsOut = at == std::string::npos ? 0.0 : std::atoi(r.message.c_str() + at + 2);
    }
    (void)spacingOut;
    return doc.mesh.positions;
}

float differs(const std::vector<vec3>& a, const std::vector<vec3>& b) { // the largest distance between the same vertices
    float d = 0.0f;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) d = std::max(d, glm::distance(a[i], b[i]));
    return d;
}

} // namespace

TEST(curve_brush_alpha_options_turn_the_stamps) {
    const float tiny = 1e-4f, clear = 5e-4f; // (the stamps are 0.04 across; a turned stitch moves vertices by far more)
    const std::vector<vec3> along = curveStrokePositions({});                       // (the default: along the curve, as before)
    const std::vector<vec3> alongExplicit = curveStrokePositions({{"alpha_follow", true}, {"alpha_angle", 0.0}});
    const std::vector<vec3> upright = curveStrokePositions({{"alpha_follow", false}});
    const std::vector<vec3> quarter = curveStrokePositions({{"alpha_follow", false}, {"alpha_angle", 90.0}});
    const std::vector<vec3> halfTurnA = curveStrokePositions({{"alpha_follow", false}, {"alpha_angle", 180.0}});
    const std::vector<vec3> halfTurnB = curveStrokePositions({{"alpha_follow", false}, {"alpha_angle", -180.0}});
    const std::vector<vec3> alongQuarter = curveStrokePositions({{"alpha_angle", 90.0}});
    std::printf("  along vs upright %.5f, upright vs +90 %.5f, along vs along+90 %.5f, +180 vs -180 %.7f\n", differs(along, upright),
                differs(upright, quarter), differs(along, alongQuarter), differs(halfTurnA, halfTurnB));
    CHECK(differs(along, alongExplicit) == 0.0f); // (Follow is on unless asked off: scripts keep their result)
    CHECK(differs(along, upright) > clear);        // Follow stroke direction off: the stamps stop turning with the curve
    CHECK(differs(upright, quarter) > clear);      // Angle turns them
    CHECK(differs(along, alongQuarter) > clear);   // ... also on top of the curve's direction
    CHECK(differs(halfTurnA, halfTurnB) < tiny);   // 180 and -180 are one stamp
}

TEST(curve_brush_alpha_jitter_is_seeded_and_the_reapply_replaces_it) {
    const float clear = 5e-4f;
    const Args jit{{"alpha_jitter", 180.0}};
    const std::vector<vec3> none = curveStrokePositions({});
    const std::vector<vec3> a = curveStrokePositions(jit);
    const std::vector<vec3> b = curveStrokePositions(jit);
    const std::vector<vec3> other = curveStrokePositions({{"alpha_jitter", 180.0}, {"alpha_seed", 7.0}});
    CHECK(differs(none, a) > clear);  // each stamp turns by its own random amount
    CHECK(differs(a, b) == 0.0f);     // the same seed: the same stroke
    CHECK(differs(a, other) > clear); // another seed: another one
    // Re-applied (nothing moved): the old stroke is put back and the same one made again, so nothing changes.
    curveBrushForget();
    Document doc = geom::denseSphere();
    BrushAlpha alpha;
    CHECK(BrushAlpha::builtin("stitches", alpha));
    doc.brushAlpha = alpha;
    CommandRegistry reg;
    const int curve = addCurve(doc, reg, arcOnSphere(0.1f), 0.04f);
    const CommandResult r = reg.execute(doc, "curve_stroke", {{"curve", double(curve)}, {"brush", std::string("Standard")}, {"strength", 0.6},
                                                              {"spacing", 1.0}, {"alpha_jitter", 180.0}});
    CHECK(r.ok);
    const std::vector<vec3> first = doc.mesh.positions;
    CHECK(reg.execute(doc, "curve_reapply", {{"curve", double(curve)}}).ok);
    CHECK(differs(first, doc.mesh.positions) < 1e-6f);
    CHECK(differs(first, a) < 1e-6f); // (and it is the stroke the same arguments make from a clean mesh)
}

// Whole stamps (`fit`): a whole number of stamps covers the curve from end to end, each in its own equal share: the count
// is the length over the spacing, rounded, and the spacing used is the nearest that fits (never more than half a stamp
// of the curve left over or short).
TEST(curve_brush_fit_puts_a_whole_number_of_stamps_over_the_curve) {
    const float radius = 0.04f;
    double length = 0.0;
    {
        Document doc = geom::denseSphere();
        CommandRegistry reg;
        const int curve = addCurve(doc, reg, arcOnSphere(0.1f), radius);
        const std::vector<vec3> line = lineOf(doc, curve, radius * 0.05f);
        for (size_t i = 1; i < line.size(); ++i) length += glm::distance(line[i], line[i - 1]);
    }
    for (const double spacing : {2.0, 1.3, 0.7}) {
        double dabs = 0.0;
        curveStrokePositions({{"spacing", spacing}, {"fit", true}}, &dabs);
        const double want = std::round(length / (spacing * radius));
        std::printf("  spacing %.1f: %.0f whole stamps (line %.4f long, %.2f stamps asked)\n", spacing, dabs, length, length / (spacing * radius));
        CHECK(want >= 3.0);
        CHECK(std::abs(dabs - want) <= 1.0); // (a stamp or two may lie off the surface at the ends of the line; the count is the fit's)
        // the same curve with a longer asked-for spacing never needs more stamps
    }
    double two = 0.0, four = 0.0;
    curveStrokePositions({{"spacing", 2.0}, {"fit", true}}, &two);
    curveStrokePositions({{"spacing", 4.0}, {"fit", true}}, &four);
    CHECK(two > four);
    CHECK(four >= 1.0);
}

// Push along curve (curve_push): the surface along the whole line moves as one piece.
namespace {

struct Pushed {
    Document doc;
    CommandRegistry reg;
    int curve = -1;
    std::vector<vec3> before;
    Pushed(Mesh m, const std::string& points, float radius, bool mirror = false) {
        curveBrushForget();
        doc.setMesh(std::move(m), "Sculpt");
        curve = addCurve(doc, reg, points, radius, mirror);
        before = doc.mesh.positions;
    }
    CommandResult push(Args a) {
        a["curve"] = double(curve);
        return reg.execute(doc, "curve_push", a);
    }
};

} // namespace

TEST(curve_push_moves_a_straight_line_on_a_plane_evenly) {
    Pushed s(makePlane(400, 2.0f), "-0.6,0,0 -0.2,0,0 0.2,0,0 0.6,0,0", 0.1f);
    CHECK(s.push({{"distance", 0.1}, {"width", 2.0}}).ok);
    int line = 0;
    float worst = 0.0f, spread = 0.0f;
    for (size_t v = 0; v < s.before.size(); ++v) {
        const vec3 p = s.before[v];
        const float moved = s.doc.mesh.positions[v].y - p.y;
        if (std::abs(p.x) <= 0.55f && std::abs(p.z) < 1e-4f) ++line, worst = std::max(worst, std::abs(moved - 0.1f));
        if (std::abs(p.x) <= 0.35f) { // the same cross-section everywhere along the line
            const float x = std::abs(p.z) / 0.2f, want = x < 1.0f ? 0.1f * (1 - x * x) * (1 - x * x) : 0.0f;
            spread = std::max(spread, std::abs(moved - want));
        }
    }
    std::printf("  push: %d vertices on the line, worst %.6f, cross-section off by %.6f\n", line, worst, spread);
    CHECK(line > 100 && worst < 0.002f && spread < 0.002f);
    // one undo step
    CHECK(s.doc.undo.undo(s.doc.mesh, s.doc.bvh));
    CHECK(s.doc.mesh.positions == s.before);
}

TEST(curve_push_taper_ends_and_mask_hold) {
    Pushed s(makePlane(200, 2.0f), "-0.6,0,0 0,0,0 0.6,0,0", 0.1f);
    s.doc.mesh.mask.assign(s.doc.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < s.before.size(); ++v)
        if (s.before[v].x > 0.2f) s.doc.mesh.mask[v] = 1.0f;
    CHECK(s.push({{"distance", -0.1}, {"width", 2.0}, {"taper", 1.0}}).ok);
    float end = 0.0f, middle = 0.0f;
    for (size_t v = 0; v < s.before.size(); ++v) {
        const vec3 p = s.before[v];
        const float moved = s.before[v].y - s.doc.mesh.positions[v].y;
        CHECK(p.x <= 0.2f || moved == 0.0f);
        if (p.x < -0.57f) end = std::max(end, moved);
        if (std::abs(p.x) < 0.02f) middle = std::max(middle, moved);
    }
    CHECK(middle > 0.095f && end < 0.05f * middle);
}

TEST(curve_push_invariant_dense_sphere_clean_edge_and_mirror) {
    Pushed s(makeIcosphere(7), arcOnSphere(0.1f), 0.04f, true);
    const std::vector<vec3> normals = s.doc.mesh.normals;
    const std::vector<uint32_t> mirror = geom::mirrorMapX(s.doc.mesh);
    CHECK(s.push({{"distance", 0.03}, {"width", 3.0}}).ok);
    const float edge = geom::meanEdge(s.doc.mesh);
    CHECK(geom::maxRise(s.before, s.doc.mesh, normals) > 0.025f);
    CHECK(geom::maxSink(s.before, s.doc.mesh, normals) < 0.001f);
    CHECK(geom::nonFinite(s.doc.mesh) == 0 && geom::flippedFaces(s.before, s.doc.mesh) == 0);
    const std::vector<vec3> centres = lineOf(s.doc, s.curve, 0.02f);
    std::vector<vec3> both = centres;
    for (const vec3& c : centres) both.push_back({-c.x, c.y, c.z});
    const geom::EdgeReport e = geom::edgeOutliers(s.doc.mesh, s.before, both, 0.12f, edge);
    std::printf("  push edge ring: %d vertices, worst %.3f, spikes %d, mirror %.7f\n", e.ring, e.worst, e.spikes, geom::symmetryError(s.doc.mesh, mirror));
    CHECK(e.spikes == 0);
    CHECK(geom::symmetryError(s.doc.mesh, mirror) < 2e-4f);
}

TEST(curve_push_follows_the_curve_when_a_point_moves) {
    const std::string pts = arcOnSphere(0.1f);
    Pushed s(makeIcosphere(6), pts, 0.05f);
    CHECK(s.push({{"distance", 0.04}, {"width", 2.0}}).ok);
    s.doc.selectPart(s.curve);
    CHECK(s.reg.execute(s.doc, "tube_set_point", {{"index", 3.0}, {"position", std::string("0,0.45,0.89")}}).ok);
    std::string message;
    CHECK(curveBrushReapply(s.doc, s.curve, true, message));
    const std::vector<vec3> followed = s.doc.partMesh(0).positions;
    // A fresh push along the new curve.
    Pushed fresh(makeIcosphere(6), pts, 0.05f);
    fresh.doc.selectPart(fresh.curve);
    CHECK(fresh.reg.execute(fresh.doc, "tube_set_point", {{"index", 3.0}, {"position", std::string("0,0.45,0.89")}}).ok);
    fresh.doc.selectPart(0);
    CHECK(fresh.push({{"distance", 0.04}, {"width", 2.0}}).ok);
    float off = 0.0f;
    for (size_t v = 0; v < followed.size(); ++v) off = std::max(off, glm::distance(followed[v], fresh.doc.mesh.positions[v]));
    CHECK(off < 0.02f * 0.04f);
}

// A typed reach far below the curve's own segments: the lookup grid stays coarse, so it returns at once.
TEST(curve_push_a_tiny_reach_returns_quickly) {
    Pushed s(makePlane(100, 2.0f), "-0.6,0,0 0,0,0 0.6,0,0", 0.1f);
    const auto from = std::chrono::steady_clock::now();
    s.push({{"distance", 0.1}, {"radius", 1e-6}});
    CHECK(std::chrono::steady_clock::now() - from < std::chrono::seconds(5));
}
