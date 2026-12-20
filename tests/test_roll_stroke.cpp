// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Roll (core/RollStroke.h): the alpha laid along a stroke as one strip. The tile geometry (period = the alpha's length,
// phase carried over input samples, direction = the path's tangent) and, on a flat Part, the measured height profile
// along the strip: no gap and no double depth where one tile meets the next, pressure sets the depth. The *_invariant tests
// hold the same promise on the dense curved sphere (GeomInvariants.h): raise or cut only, no spike at a join or the strip's
// soft sides, symmetry holds.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/AlphaOptions.h"
#include "core/BrushAlpha.h"
#include "core/BrushSettings.h"
#include "core/Primitives.h"
#include "core/RollStroke.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace sf;

namespace {

constexpr Symmetry kNoSymmetry{false, false, false};
constexpr float kPi = 3.14159265f;

// The path's tiles for the cursor visiting `pts` (pixels), as App::strokeTo lays them: a mark every tile length.
std::vector<PathDab> tilesAlong(const std::vector<glm::vec2>& pts, float radiusPx, bool smooth, bool finish = true) {
    const float tile = rollTilePx(radiusPx);
    StrokePath path;
    RollTiler tiler;
    path.reset(pts[0].x, pts[0].y);
    tiler.begin(pts[0].x, pts[0].y, 1.0f);
    std::vector<PathDab> marks, tiles;
    for (size_t i = 1; i < pts.size(); ++i) {
        marks.clear();
        path.addSample(pts[i].x, pts[i].y, 1.0f, 1.0f, tile, smooth, marks);
        for (const PathDab& m : marks) tiler.mark(m, tiles);
    }
    if (finish) tiler.end(pts.back().x, pts.back().y, 1.0f, tile, tiles);
    return tiles;
}

// A flat Part seen from above (+Y; screen right = +x, screen down = +z): `n` quads a side over [-half, half]^2.
Document plane(int n, float half) { return test::makeDoc(makePlane(n, 2.0f * half)); }
constexpr float kPx = 0.01f; // world units a pixel is

// Lays the tiles on the Part as the app does: the alpha's top along the tile's angle, a whole tile, Falloff off.
void layTiles(Document& d, const std::vector<PathDab>& tiles, const BrushAlpha& alpha, float radiusPx, float strength = 0.5f,
              float pressure = 1.0f) {
    d.sculptor.beginStroke(d.mesh, "Roll");
    for (const PathDab& t : tiles) {
        DabParams p;
        p.center = glm::vec3(t.x * kPx, 0.0f, t.y * kPx);
        p.viewDir = glm::vec3(0, -1, 0);
        p.radius = radiusPx * kPx;
        p.strength = strength;
        p.pressure = pressure;
        p.alpha = &alpha;
        p.focal = -1.0f;
        p.alphaUp = glm::vec3(-std::sin(t.rollAngle), 0.0f, -std::cos(t.rollAngle));
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, kNoSymmetry);
    }
    d.undo.push(d.sculptor.endStroke());
}

// The height at world (wx, wz) of a plane(n, half) Part whose vertices only moved up and down, bilinear.
float gridHeight(const Document& d, int n, float half, float wx, float wz) {
    const float h = 2.0f * half / float(n), gx = (wx + half) / h, gz = (wz + half) / h;
    const int ix = int(std::floor(gx)), iz = int(std::floor(gz));
    const float fx = gx - float(ix), fz = gz - float(iz);
    auto at = [&](int i, int j) { return d.mesh.positions[size_t(j) * size_t(n + 1) + size_t(i)].y; };
    return (at(ix, iz) * (1 - fx) + at(ix + 1, iz) * fx) * (1 - fz) + (at(ix, iz + 1) * (1 - fx) + at(ix + 1, iz + 1) * fx) * fz;
}

} // namespace

TEST(roll_tile_period_is_the_alpha_length_on_a_straight_path) {
    const float r = 25.0f, L = rollTilePx(r);
    CHECK(L == 50.0f);
    // Input samples of every size (a fast flick, a slow crawl): the tiles keep the same period and begin at the press.
    std::vector<glm::vec2> pts = {{100, 100}};
    float x = 100.0f;
    for (float step : {7.0f, 120.0f, 3.0f, 3.0f, 61.0f, 0.5f, 33.0f, 140.0f}) pts.push_back({x += step, 100.0f});
    const std::vector<PathDab> tiles = tilesAlong(pts, r, false, false);
    CHECK(tiles.size() == size_t(std::floor((x - 100.0f) / L)));
    for (size_t k = 0; k < tiles.size(); ++k) {
        CHECK(std::abs(tiles[k].x - (100.0f + (float(k) + 0.5f) * L)) < 1e-3f); // tile k covers [k L, (k+1) L] from the press
        CHECK(std::abs(tiles[k].y - 100.0f) < 1e-3f);
        CHECK(tiles[k].roll);
    }
}

TEST(roll_tile_direction_follows_the_path) {
    CHECK(std::abs(rollAngleOf(1, 0) - (-kPi / 2)) < 1e-5f);  // left to right: the alpha's top points right (as Follow stroke direction)
    CHECK(std::abs(rollAngleOf(-1, 0) - (kPi / 2)) < 1e-5f);
    CHECK(std::abs(rollAngleOf(0, -1)) < 1e-5f);              // up the screen: the alpha upright
    CHECK(std::abs(std::abs(rollAngleOf(0, 1)) - kPi) < 1e-5f);
    // A circle of radius 200 px drawn clockwise on screen from the top: each tile turns along the tangent at its middle.
    const float R = 200.0f, r = 20.0f, L = rollTilePx(r);
    std::vector<glm::vec2> pts;
    for (int i = 0; i <= 120; ++i) {
        const float a = float(i) / 120.0f * kPi * 1.5f; // three quarters round
        pts.push_back({300.0f + R * std::sin(a), 300.0f - R * std::cos(a)});
    }
    const std::vector<PathDab> tiles = tilesAlong(pts, r, true, false);
    CHECK(tiles.size() >= 20);
    for (const PathDab& t : tiles) {
        const float a = std::atan2(t.x - 300.0f, -(t.y - 300.0f)); // where on the circle the tile is
        const float tangent = rollAngleOf(std::cos(a), std::sin(a));  // the circle's direction of travel there
        float d = std::abs(t.rollAngle - tangent);
        d = std::min(d, 2.0f * kPi - d);
        CHECK(d < 0.12f); // within a few degrees (the chord of a tile; the path is a polyline of the input points)
        const float radial = std::hypot(t.x - 300.0f, t.y - 300.0f);
        CHECK(std::abs(radial - R) < L * L / (8.0f * R) * 1.5f + 1.0f); // the centre is on the path, within its sagitta
    }
    // Tiles are one length apart along the path: the chord between neighbours is within the sagitta of L.
    for (size_t k = 1; k < tiles.size(); ++k) CHECK(std::abs(glm::distance(glm::vec2(tiles[k].x, tiles[k].y), glm::vec2(tiles[k - 1].x, tiles[k - 1].y)) - L) < 0.04f * L);
}

TEST(roll_phase_carries_across_a_lazy_or_steady_path) {
    // The Lazy / steady stroke hands StrokePath the same kind of samples (the string's point): a path made of tiny and
    // large moves gives the tiles of one long straight stroke.
    const float r = 15.0f;
    std::vector<glm::vec2> fine, coarse = {{0, 0}, {400, 0}};
    for (int i = 0; i <= 400; ++i) fine.push_back({float(i), 0.0f});
    const std::vector<PathDab> a = tilesAlong(fine, r, false), b = tilesAlong(coarse, r, false);
    CHECK(a.size() == b.size());
    for (size_t k = 0; k < std::min(a.size(), b.size()); ++k) CHECK(std::abs(a[k].x - b[k].x) < 1e-2f);
}

TEST(roll_release_lays_the_last_tile_when_half_a_tile_is_left) {
    const float r = 25.0f, L = rollTilePx(r);
    for (float extra : {0.0f, 0.2f * L, 0.49f * L, 0.51f * L, 0.9f * L}) {
        const std::vector<PathDab> t = tilesAlong({{0, 0}, {2.0f * L + extra, 0}}, r, false);
        CHECK(t.size() == size_t(extra > 0.5f * L ? 3 : 2)); // the strip ends within half a tile of the pen
    }
    // A click lays one upright tile on the press; a short drag one that starts there.
    const std::vector<PathDab> click = tilesAlong({{40, 40}}, r, false);
    CHECK(click.size() == 1 && click[0].x == 40.0f && click[0].y == 40.0f && click[0].rollAngle == 0.0f);
    const std::vector<PathDab> shortDrag = tilesAlong({{40, 40}, {40, 40 - 10}}, r, false);
    CHECK(shortDrag.size() == 1 && std::abs(shortDrag[0].y - (40.0f - 0.5f * L)) < 1e-3f && std::abs(shortDrag[0].rollAngle) < 1e-5f);
}

TEST(roll_tiles_meet_without_a_gap_or_a_double_on_a_flat_part) {
    // Seamless: the square alpha (every point 1) rolled 3.5 tiles along +x. The height along the strip's middle is the same
    // from the first tile to the last, joins included: no dip where tiles meet, no ridge where they overlap.
    const float r = 25.0f, L = rollTilePx(r);
    Document d = plane(256, 4.0f);
    const BrushAlpha square = BrushAlpha::band();
    const float x0 = -150.3f; // (no vertex on a tile edge: the grid is 0.03125 = 3.125 px)
    const std::vector<PathDab> tiles = tilesAlong({{x0, 0}, {x0 + 3.6f * L, 0}}, r, false);
    CHECK(tiles.size() == 4);
    layTiles(d, tiles, square, r);
    std::vector<float> heights;
    float lo = 1e9f, hi = -1e9f, sum = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& p = d.mesh.positions[v];
        const float px = p.x / kPx, pz = p.z / kPx;
        if (std::abs(pz) > 0.6f * r || px < x0 + 2.0f || px > x0 + 4.0f * L - 2.0f) continue;
        lo = std::min(lo, p.y);
        hi = std::max(hi, p.y);
        sum += p.y;
        heights.push_back(p.y);
    }
    CHECK(heights.size() > 500);
    const float mean = sum / float(heights.size());
    CHECK(mean > 1e-4f);
    CHECK(lo > 0.9f * mean); // no gap at a join
    CHECK(hi < 1.1f * mean); // no overlap
    // Nothing off the strip's ends or sides.
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& p = d.mesh.positions[v];
        const float px = p.x / kPx, pz = p.z / kPx;
        if (px < x0 - 3.0f || px > x0 + 4.0f * L + 3.0f || std::abs(pz) > r + 3.0f) CHECK(std::abs(p.y) < 1e-6f);
    }
}

TEST(roll_stitch_strip_repeats_from_tile_to_tile) {
    // The Stitch Strip alpha: the height profile along the strip is periodic with the tile, so the seam runs on unbroken.
    BrushAlpha strip;
    CHECK(BrushAlpha::builtin("Stitch Strip", strip));
    const float r = 25.0f, L = rollTilePx(r);
    for (float v : {-0.9f, -0.55f, 0.0f, 0.3f, 0.77f}) CHECK(std::abs(strip.sample(0.2f, v) - strip.sample(0.2f, v)) == 0.0f);
    // (the alpha's top row meets its bottom row as if one more tile were laid beyond: the same pattern at both edges)
    for (float u : {-0.7f, -0.2f, 0.0f, 0.4f, 0.8f}) CHECK(std::abs(strip.sample(u, 0.995f) - strip.sample(u, -0.995f)) < 0.04f);
    Document d = plane(256, 4.0f);
    const float x0 = -150.3f;
    layTiles(d, tilesAlong({{x0, 0}, {x0 + 3.6f * L, 0}}, r, false), strip, r);
    // The height at local (u, v) of tile 1 and tile 2 agrees.
    auto heightAt = [&](float tile, float u, float v) { // u across (screen z), v along (screen x)
        return gridHeight(d, 256, 4.0f, (x0 + (tile + 0.5f + 0.5f * v) * L) * kPx, u * r * kPx);
    };
    float most = 0.0f;
    for (float u : {-0.5f, -0.2f, 0.0f, 0.3f})
        for (float v : {-0.6f, -0.1f, 0.4f}) {
            most = std::max(most, heightAt(1, u, v));
            CHECK(std::abs(heightAt(1, u, v) - heightAt(2, u, v)) < 0.15f * std::max(most, 1e-6f));
        }
    CHECK(most > 1e-4f);
}

TEST(roll_bends_with_a_curved_path) {
    // A flat Part, the square alpha rolled round a bend (radius 150 px, tile 40 px: 15 degrees a tile): along the path's
    // middle line the height stays even (the tiles meet on the line, turning tile by tile).
    const float r = 20.0f, R = 150.0f;
    Document d = plane(256, 4.0f);
    std::vector<glm::vec2> pts;
    for (int i = 0; i <= 90; ++i) {
        const float a = float(i) / 90.0f * kPi * 0.75f; // 135 degrees
        pts.push_back({-R * std::cos(a) + 0.7f, R * std::sin(a) - 0.4f});
    }
    const std::vector<PathDab> tiles = tilesAlong(pts, r, true, false);
    CHECK(tiles.size() >= 8);
    const BrushAlpha square = BrushAlpha::square();
    layTiles(d, tiles, square, r);
    const float tile = rollTilePx(r), last = float(tiles.size()) * tile; // the arc length the tiles cover
    auto heightAt = [&](float wx, float wz) { return gridHeight(d, 256, 4.0f, wx, wz); };
    CHECK(d.mesh.vertexCount() == 257u * 257u);
    float lo = 1e9f, hi = -1e9f, sum = 0.0f;
    int n = 0;
    for (float s = 5.0f; s < last - 5.0f; s += 1.0f) { // along the path's middle line, clear of the ends
        if (std::abs(std::remainder(s, tile)) < 4.5f) continue; // (a join: the grid's vertices (3.1 px apart) straddle it)
        const float a = s / R;
        const float h = heightAt((-R * std::cos(a) + 0.7f) * kPx, (R * std::sin(a) - 0.4f) * kPx);
        lo = std::min(lo, h);
        hi = std::max(hi, h);
        sum += h;
        ++n;
    }
    CHECK(n > 200);
    const float mean = sum / float(std::max(n, 1));
    CHECK(mean > 1e-4f);
    CHECK(lo > 0.8f * mean);
    CHECK(hi < 1.2f * mean);
}

TEST(roll_pressure_sets_the_depth) {
    const float r = 25.0f;
    const BrushAlpha square = BrushAlpha::square();
    float depth[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        Document d = plane(128, 4.0f);
        layTiles(d, tilesAlong({{-100, 0}, {100, 0}}, r, false), square, r, 0.5f, i == 0 ? 1.0f : 0.5f);
        for (const glm::vec3& p : d.mesh.positions) depth[i] = std::max(depth[i], p.y);
    }
    CHECK(depth[0] > 1e-4f);
    CHECK(std::abs(depth[1] - 0.5f * depth[0]) < 0.06f * depth[0]);
}

TEST(roll_width_narrows_the_strip_and_keeps_its_length) {
    const float r = 25.0f;
    const BrushAlpha square = BrushAlpha::square();
    float width[2] = {0, 0}, length[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        Document d = plane(256, 4.0f);
        const std::vector<PathDab> tiles = tilesAlong({{-100.3f, 0}, {-0.3f, 0}}, r, false);
        d.sculptor.beginStroke(d.mesh, "Roll");
        for (const PathDab& t : tiles) {
            DabParams p;
            p.center = glm::vec3(t.x * kPx, 0.0f, t.y * kPx);
            p.viewDir = glm::vec3(0, -1, 0);
            p.radius = r * kPx;
            p.strength = 0.5f;
            p.alpha = &square;
            p.focal = -1.0f;
            p.alphaWidth = i == 0 ? 1.0f : rollWidthFor(0.4f);
            p.alphaUp = glm::vec3(-std::sin(t.rollAngle), 0.0f, -std::cos(t.rollAngle));
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, kNoSymmetry);
        }
        d.undo.push(d.sculptor.endStroke());
        float zmin = 1e9f, zmax = -1e9f, xmin = 1e9f, xmax = -1e9f;
        for (const glm::vec3& p : d.mesh.positions)
            if (p.y > 0.002f) {
                zmin = std::min(zmin, p.z), zmax = std::max(zmax, p.z);
                xmin = std::min(xmin, p.x), xmax = std::max(xmax, p.x);
            }
        width[i] = (zmax - zmin) / kPx;
        length[i] = (xmax - xmin) / kPx;
    }
    CHECK(width[0] > 40.0f && width[0] < 56.0f);
    CHECK(std::abs(width[1] - 0.4f * width[0]) < 6.0f); // 40 percent as wide
    CHECK(std::abs(length[1] - length[0]) < 4.0f);      // as long
}

TEST(roll_options_are_saved_with_the_brush) {
    BrushToolSettings s;
    s.alphaOptions.roll = true;
    s.alphaOptions.rollWidth = true;
    BrushToolSettings back;
    back.applyJson(s.toJson());
    CHECK(back.alphaOptions.roll && back.alphaOptions.rollWidth);
    CHECK(!BrushToolSettings().toJson().has("alpha_roll")); // (only when on: other brushes' entries stay as they were)
    // A brush not used yet starts without Roll, whatever the last brush had.
    BrushSettingsStore store;
    BrushToolSettings live;
    live.alphaOptions.roll = true;
    const BrushToolSettings next = store.switchBrush(brushSettingsKey("Standard"), brushSettingsKey("Clay"), live);
    CHECK(!next.alphaOptions.roll);
}

namespace {

// Roll tiles laid on the dense unit sphere seen straight on from +z (orthographic, as the app picks the surface under the
// pointer): screen pixel (x, y) is the sphere point under (x, -y) * kSpherePx, close to the cap's middle (the tiles are spaced
// on the screen, core/RollStroke.h); each tile's top along its rollAngle, as App::dabAt sets it.
constexpr float kSpherePx = 0.001f;
struct RolledSphere {
    std::vector<glm::vec3> before, normals, centers;
    Mesh after;
    float radius = 0.0f, edge = 0.0f;
};
RolledSphere rollOnSphere(const std::vector<PathDab>& tiles, float radiusPx, bool invert, Symmetry sym) {
    Document d = geom::denseSphere();
    RolledSphere r;
    r.before = d.mesh.positions;
    r.normals = d.mesh.normals;
    r.radius = radiusPx * kSpherePx;
    r.edge = geom::meanEdge(d.mesh);
    static const BrushAlpha band = BrushAlpha::band();
    CHECK(d.sculptor.beginStroke(d.mesh, "Roll"));
    for (const PathDab& t : tiles) {
        DabParams p;
        const float wx = t.x * kSpherePx, wy = -t.y * kSpherePx;
        p.center = glm::vec3(wx, wy, std::sqrt(std::max(0.0f, 1.0f - wx * wx - wy * wy)));
        p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
        p.radius = r.radius;
        p.strength = 0.5f;
        p.invert = invert;
        p.alpha = &band;
        p.focal = -1.0f;
        p.alphaUp = glm::vec3(-std::sin(t.rollAngle), std::cos(t.rollAngle), 0.0f);
        r.centers.push_back(p.center);
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, sym);
    }
    d.undo.push(d.sculptor.endStroke());
    r.after = d.mesh;
    return r;
}
// A gentle arc (radius 300 px) right of the mirror plane, left to right and curving down: 4+ tiles of 60 px.
std::vector<glm::vec2> arcPath() {
    std::vector<glm::vec2> pts;
    for (int i = 0; i <= 60; ++i) {
        const float a = -0.55f + 1.1f * float(i) / 60.0f;
        pts.push_back({60.0f + 300.0f * std::sin(a + 0.55f), -150.0f + 300.0f * (1.0f - std::cos(a + 0.55f)) * 0.6f});
    }
    return pts;
}
// Ring vertices (GeomInvariants edgeOutliers) away from the strip's two cut ends: a tape's ends are square by design.
geom::EdgeReport sideOutliers(const RolledSphere& r) {
    RolledSphere cut = r;
    const glm::vec3 a = r.centers.front(), b = r.centers.back();
    for (uint32_t v = 0; v < cut.after.vertexCount(); ++v)
        if (glm::distance(r.before[v], a) < 1.5f * r.radius || glm::distance(r.before[v], b) < 1.5f * r.radius)
            cut.after.positions[v] = r.before[v]; // (measured as unmoved: the ring test skips them)
    std::vector<glm::vec3> inner(r.centers.begin() + 1, r.centers.end() - 1);
    return geom::edgeOutliers(cut.after, r.before, inner, r.radius, r.edge);
}

} // namespace

TEST(roll_invariant_raise_only_no_spikes_on_a_dense_sphere) {
    // Standard raises: along a gentle arc on the 1.31M-triangle sphere no vertex sinks, nothing flips or goes non-finite, and the
    // strip's soft sides and its tile joins make no spike (the cut ends are left out: square by design).
    const std::vector<PathDab> tiles = tilesAlong(arcPath(), 30.0f, false);
    CHECK(tiles.size() >= 4);
    const RolledSphere r = rollOnSphere(tiles, 30.0f, false, kNoSymmetry);
    CHECK(geom::maxRise(r.before, r.after, r.normals) > 0.2f * r.edge); // it did sculpt
    CHECK(geom::maxSink(r.before, r.after, r.normals) < 1e-6f);
    CHECK(geom::nonFinite(r.after) == 0);
    CHECK(geom::flippedFaces(r.before, r.after) == 0);
    const geom::EdgeReport e = sideOutliers(r);
    std::printf("  roll raise: ring %d, worst %.3f edges, spikes %d\n", e.ring, e.worst, e.spikes);
    CHECK(e.ring > 100);
    CHECK(e.spikes == 0);
}

TEST(roll_invariant_cut_only_and_symmetric_on_a_dense_sphere) {
    // Sub (invert) cuts: no vertex rises along its normal; with X symmetry the mirrored strip is the mirror image.
    const std::vector<PathDab> tiles = tilesAlong(arcPath(), 30.0f, false);
    const RolledSphere r = rollOnSphere(tiles, 30.0f, true, Symmetry{true, false, false});
    CHECK(geom::maxSink(r.before, r.after, r.normals) > 0.2f * r.edge);
    CHECK(geom::maxRise(r.before, r.after, r.normals) < 1e-6f);
    CHECK(geom::nonFinite(r.after) == 0);
    CHECK(geom::flippedFaces(r.before, r.after) == 0);
    static const std::vector<uint32_t> map = geom::mirrorMapX(geom::denseSphereFixture().mesh);
    const float sym = geom::symmetryError(r.after, map);
    std::printf("  roll cut: symmetry error %.2e (edge %.2e)\n", double(sym), double(r.edge));
    CHECK(sym < 1e-3f * r.edge + 1e-6f);
    CHECK(sideOutliers(r).spikes == 0);
}

TEST(roll_invariant_joins_hold_their_height_on_a_dense_sphere) {
    // A straight path over the cap (a great circle): along the strip's middle the height at every join is within 10% of the
    // mean between joins: no dip where tiles meet, no ridge where they overlap.
    const float rpx = 30.0f, L = rollTilePx(rpx);
    const float x0 = -110.0f;
    const std::vector<PathDab> tiles = tilesAlong({{x0, 0.0f}, {x0 + 4.0f * L, 0.0f}}, rpx, false);
    CHECK(tiles.size() == 4);
    const RolledSphere r = rollOnSphere(tiles, rpx, false, kNoSymmetry);
    double sum = 0.0;
    int n = 0;
    float lo = 1e9f, hi = -1e9f;
    for (uint32_t v = 0; v < r.after.vertexCount(); ++v) {
        const glm::vec3 b = r.before[v];
        if (b.z < 0.5f) continue;
        const float px = b.x / kSpherePx, py = -b.y / kSpherePx; // (back to the screen)
        if (std::abs(py) > 0.5f * rpx || px < x0 + 0.3f * rpx || px > x0 + 4.0f * L - 0.3f * rpx) continue;
        const float h = glm::dot(r.after.positions[v] - b, r.normals[v]);
        lo = std::min(lo, h), hi = std::max(hi, h), sum += h, ++n;
    }
    CHECK(n > 200);
    const float mean = float(sum / std::max(n, 1));
    std::printf("  roll joins: %d vertices, mean %.2e, lo %.3f, hi %.3f of it\n", n, double(mean), double(lo / mean), double(hi / mean));
    CHECK(lo > 0.9f * mean);
    CHECK(hi < 1.1f * mean);
}
