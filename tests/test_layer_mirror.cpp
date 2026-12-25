// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Layer with the mirror on, a stroke beside the middle line: one half got a stepped line where the other copy's reach ends (each vertex rose along the
// direction of whichever copy came to it first). Both halves come out alike and nothing jumps (Sculptor::finishLayer).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/BrushAlpha.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/Stencil.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace sf;

namespace {

// A head, and for each vertex the one at its mirrored place across x = 0 (itself on the line; ~0u: none within a hair).
struct Head {
    Mesh mesh;
    std::vector<uint32_t> twin;
    size_t alone = 0;
    explicit Head(size_t triangles) : mesh(makeBenchHead(triangles)) {
        mesh.recomputeAllNormals();
        constexpr float kHair = 1e-5f;
        const std::vector<glm::vec3>& p = mesh.positions;
        const auto rowOf = [](float y) { return int64_t(std::floor(double(y) * 20000.0)); };
        std::vector<std::pair<int64_t, std::pair<float, uint32_t>>> rows(p.size()); // (by height, then depth)
        for (uint32_t v = 0; v < p.size(); ++v) rows[v] = {rowOf(p[v].y), {p[v].z, v}};
        std::sort(rows.begin(), rows.end());
        twin.assign(p.size(), ~0u);
        for (uint32_t v = 0; v < p.size(); ++v) {
            const glm::vec3 want(-p[v].x, p[v].y, p[v].z);
            float best = kHair;
            for (int64_t r = rowOf(want.y - kHair); r <= rowOf(want.y + kHair); ++r)
                for (auto it = std::lower_bound(rows.begin(), rows.end(), std::make_pair(r, std::make_pair(want.z - kHair, 0u)));
                     it != rows.end() && it->first == r && it->second.first <= want.z + kHair; ++it)
                    if (const float d = glm::distance(p[it->second.second], want); d < best) best = d, twin[v] = it->second.second;
            alone += twin[v] == ~0u;
        }
    }
};

struct How {
    float radius = 0.40f, pen = 0.40f / 3.0f, strength = 0.35f;
    float slant = 0.0f; // (the pen moves this far to the side over the stroke)
    bool back = false;  // (... by its middle, and back again to its end)
    bool asks = true; // (Sculptor::layerAsksOverlap)
    int dynamicOffAt = -1; // (the dab before which Dynamic is switched off)
    bool together = true, invert = false;
    Symmetry sym{true, false, false};
    BrushType type = BrushType::Layer;
    bool viewFalloff = false;
    const StencilView* stencil = nullptr;
};

// One line up the front at the app's own spacing (0.15 radii), each dab picked on the surface as it stands.
void stroke(Document& d, const How& h) {
    d.sculptor.layerTogether = h.together;
    d.sculptor.layerAsksOverlap = h.asks;
    d.sculptor.beginStroke(d.mesh, "stroke");
    glm::vec3 last(0.0f);
    bool first = true;
    int dabs = 0;
    for (float y = -0.40f; y <= 0.40f; y += 0.15f * h.radius) {
        if (dabs++ == h.dynamicOffAt) d.sculptor.dyntopo.enabled = false;
        RayHit hit;
        if (!d.bvh.raycast(d.mesh, glm::vec3(h.pen + h.slant * (h.back ? 1.0f - std::abs(y) / 0.40f : (y + 0.40f) / 0.80f), y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit)) continue;
        DabParams p;
        p.center = hit.position, p.pickNormal = glm::normalize(hit.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
        p.radius = h.radius, p.strength = h.strength, p.invert = h.invert, p.viewFalloff = h.viewFalloff;
        if (h.stencil) p.stencil = *h.stencil;
        if (!first) p.strokeDelta = p.center - last;
        last = p.center, first = false;
        d.sculptor.dab(d.mesh, d.bvh, h.type, p, h.sym);
    }
    d.undo.push(d.sculptor.endStroke());
}

struct Result {
    std::vector<glm::vec3> at;
    float height = 0.0f, apart = 0.0f, step = 0.0f; // (the largest move; percent of it: the two sides apart, a vertex's move off its neighbours' mean)
};

Result after(const Head& head, const How& h) {
    Document d;
    d.setMesh(head.mesh);
    d.syncBvh();
    stroke(d, h);
    Result r;
    r.at = d.mesh.positions;
    const std::vector<glm::vec3>& was = head.mesh.positions;
    std::vector<glm::vec3> move(was.size());
    for (size_t v = 0; v < was.size(); ++v) move[v] = r.at[v] - was[v], r.height = std::max(r.height, glm::length(move[v]));
    for (uint32_t v = 0; v < was.size(); ++v) {
        if (move[v] == glm::vec3(0.0f)) continue;
        if (const uint32_t t = head.twin[v]; t != ~0u) r.apart = std::max(r.apart, glm::distance(move[v] * glm::vec3(-1, 1, 1), move[t]));
        const auto ring = d.mesh.polygonNeighbors(v);
        glm::vec3 mean(0.0f);
        for (const uint32_t n : ring) mean += move[n];
        if (!ring.empty()) r.step = std::max(r.step, glm::distance(move[v], mean / float(ring.size())));
    }
    r.apart *= 100.0f / r.height, r.step *= 100.0f / r.height;
    return r;
}

bool sameBits(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(glm::vec3)) == 0;
}

} // namespace

TEST(layer_mirror_both_halves_alike_no_step) {
    const Head head(1'000'000);
    for (const float pen : {0.40f / 3.0f, 0.05f, 0.25f})
        for (const float strength : {0.35f, 1.0f})
            for (const bool invert : {false, true}) {
                if (invert && strength > 0.5f) continue;
                How h;
                h.pen = pen, h.strength = strength, h.invert = invert;
                const Result now = after(head, h);
                h.together = false;
                const Result turn = after(head, h);
                h.sym = Symmetry{false, false, false};
                const Result alone = after(head, h); // (no mirror: how much an ordinary stroke bends)
                std::printf("LAYER pen %.3f, strength %.2f%s: apart %.2f %% (in turn %.2f), step %.2f %% (in turn %.2f, no mirror %.2f), height %.4f (in turn %.4f)\n", double(pen), double(strength), invert ? ", inverted" : "",
                            double(now.apart), double(turn.apart), double(now.step), double(turn.step), double(alone.step), double(now.height), double(turn.height));
                CHECK(turn.apart > 5.0f); // (the test sees the fault)
                CHECK(turn.step > 2.0f * alone.step);
                CHECK(now.apart <= 1.0f);
                CHECK(now.step <= 1.25f * alone.step);
                CHECK(std::abs(now.height / turn.height - 1.0f) <= 0.03f);
            }
}

// What Layer promises, on a dense sphere (1.3M triangles): with the mirror both halves are one another's image, nothing sinks, rises above one dab's height,
// moves outside the brush or folds over, and the edge of the band is no rougher than without a mirror.
TEST(layer_mirror_invariant_on_a_dense_sphere) {
    const Mesh& ball = geom::denseSphereFixture().mesh;
    const std::vector<glm::vec3> before = ball.positions, normals = ball.normals;
    const std::vector<uint32_t> map = geom::mirrorMapX(ball);
    const float edge = geom::meanEdge(ball);
    for (const float pen : {0.05f, 0.40f / 3.0f, 0.25f}) {
        How h;
        h.pen = pen, h.strength = 1.0f;
        std::vector<glm::vec3> centers[2]; // (without the mirror; with it)
        for (float y = -0.40f; y <= 0.40f; y += 0.15f * h.radius)
            for (const float side : {1.0f, -1.0f}) {
                const glm::vec3 c(side * pen, y, std::sqrt(1.0f - pen * pen - y * y));
                centers[1].push_back(c);
                if (side > 0.0f) centers[0].push_back(c);
            }
        const auto lay = [&](bool mirror, bool together) {
            Document d = geom::denseSphere();
            How one = h;
            one.sym = Symmetry{mirror, false, false}, one.together = together;
            stroke(d, one);
            return d;
        };
        const Document now = lay(true, true), turn = lay(true, false), off = lay(false, true);
        const float height = 0.08f * h.radius; // (Layer's at full strength)
        const float apart = geom::symmetryError(now.mesh, map), was = geom::symmetryError(turn.mesh, map), most = geom::maxMove(before, now.mesh);
        const geom::EdgeReport rim = geom::edgeOutliers(now.mesh, before, centers[1], h.radius, edge), rimOff = geom::edgeOutliers(off.mesh, before, centers[0], h.radius, edge);
        std::printf("LAYER on a dense sphere, pen %.3f: halves apart %.6f (in turn %.6f), highest %.5f of %.5f, edge of the band %.3f edges (no mirror %.3f)\n", double(pen), double(apart), double(was), double(most), double(height),
                    double(rim.worst), double(rimOff.worst));
        CHECK(was > 0.05f * height); // (the test sees the fault)
        CHECK(apart <= 0.001f * height);
        CHECK(most > 0.95f * height && most <= 1.001f * height);
        CHECK(geom::maxSink(before, now.mesh, normals) <= 1e-6f);
        CHECK(geom::maxMoveOutside(before, now.mesh, centers[1], h.radius + height) == 0.0f);
        CHECK(geom::nonFinite(now.mesh) == 0 && geom::flippedFaces(before, now.mesh) == 0);
        CHECK(rim.worst <= 1.25f * rimOff.worst);
    }
}

TEST(layer_mirror_pen_on_the_line_as_before) {
    const Head head(100'000);
    for (const float strength : {0.35f, 1.0f}) {
        How h;
        h.pen = 0.0f, h.strength = strength;
        const Result now = after(head, h);
        h.together = false;
        const Result turn = after(head, h);
        float off = 0.0f;
        for (size_t v = 0; v < now.at.size(); ++v) off = std::max(off, glm::distance(now.at[v], turn.at[v]));
        h.sym = Symmetry{false, false, false};
        const Result alone = after(head, h);
        float free = 0.0f;
        for (size_t v = 0; v < now.at.size(); ++v) free = std::max(free, glm::distance(now.at[v], alone.at[v]));
        std::printf("LAYER on the line, strength %.2f: at most %.2f %% of the height from the same stroke without a mirror\n", double(strength), double(100.0f * free / alone.height));
        CHECK(free <= 0.03f * alone.height);
        std::printf("LAYER on the line, strength %.2f: at most %.2f %% of the height from before\n", double(strength), double(100.0f * off / turn.height));
        CHECK(off <= 0.03f * turn.height);
    }
}

// The same bits: no mirror, copies clear of each other, several planes, radial, and every other brush.
TEST(layer_mirror_leaves_the_rest_alone) {
    const Head head(100'000);
    std::vector<How> hows(5);
    hows[0].sym = Symmetry{false, false, false};
    hows[1].radius = 0.10f, hows[1].pen = 0.25f;
    hows[2].sym = Symmetry{true, true, false};
    hows[3].sym = Symmetry{false, false, false}, hows[3].sym.radial = 6;
    hows[4] = hows[1], hows[4].viewFalloff = true; // (a cylinder along the view, and still no vertex in both)
    for (const BrushType t : {BrushType::Standard, BrushType::Clay, BrushType::ClayBlock, BrushType::Crease, BrushType::SharpCrease, BrushType::Pinch, BrushType::Flatten, BrushType::Trim, BrushType::Inflate, BrushType::Nudge, BrushType::Smooth}) hows.emplace_back(), hows.back().type = t;
    for (How h : hows) {
        const Result now = after(head, h);
        h.together = false;
        CHECK(now.height > 0.0f);
        CHECK(sameBits(now.at, after(head, h).at));
    }
}

TEST(layer_mirror_mask_and_undo) {
    const Head head(100'000);
    Document d;
    d.setMesh(head.mesh);
    d.syncBvh();
    d.mesh.mask.assign(d.mesh.vertexCount(), 0.0f);
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v)
        if (d.mesh.positions[v].y > 0.0f) d.mesh.mask[v] = 1.0f;
    stroke(d, How{});
    bool held = true, moved = false;
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const bool same = d.mesh.positions[v] == head.mesh.positions[v];
        held = held && (same || head.mesh.positions[v].y <= 0.0f), moved = moved || !same;
    }
    CHECK(held);
    CHECK(moved);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(sameBits(d.mesh.positions, head.mesh.positions));
}

// View falloff and a Stencil across the line: the two halves alike there too (the Stencil's picture is its own mirror image).
TEST(layer_mirror_view_falloff_and_stencil) {
    const Head head(100'000);
    How h;
    h.viewFalloff = true;
    const Result view = after(head, h);
    h.viewFalloff = false;
    auto image = std::make_shared<Image>();
    image->width = image->height = 64;
    image->rgba.assign(64 * 64 * 4, 255);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            for (int c = 0; c < 3; ++c) image->rgba[size_t(y * 64 + x) * 4 + size_t(c)] = uint8_t(std::min(x, 63 - x) * 8);
    Stencil st;
    st.image = image, st.size = 1.0f;
    const StencilView sv{&st, glm::ortho(-2.0f, 2.0f, -2.0f, 2.0f, -10.0f, 10.0f), 1.0f};
    const Result plain = after(head, h);
    h.stencil = &sv;
    const Result seen = after(head, h);
    std::printf("LAYER view falloff: apart %.2f %%; stencil: apart %.2f %%\n", double(view.apart), double(seen.apart));
    CHECK(view.height > 0.0f && view.apart <= 1.0f);
    CHECK(seen.height > 0.0f && seen.apart <= 1.0f);
    CHECK(!sameBits(seen.at, plain.at)); // (the Stencil was at work)
}

// With Dynamic on the copies stay one after the other, to the bit as before (points added mid-stroke are raised again, and joining made that worse); what
// counts is Dynamic at the stroke's start, not in its middle.
TEST(layer_mirror_with_dynamic_as_before) {
    const Mesh levels = makeBenchHead(20'000);
    Mesh plain; // (the head has subdivision levels, which Dynamic leaves alone: its shape without them)
    plain.positions = levels.positions, plain.triangles = levels.triangles;
    plain.rebuildTopology();
    plain.recomputeAllNormals();
    const auto lay = [&](How h, bool together) {
        Document d;
        d.setMesh(plain);
        d.syncBvh();
        d.sculptor.dyntopo.enabled = true;
        d.sculptor.dyntopo.detail = 1.0f; // (edges of 0.04 radii, finer than the head's)
        h.together = together;
        stroke(d, h);
        const std::vector<glm::vec3> at = d.mesh.positions;
        const std::vector<glm::uvec3> triangles(d.mesh.triangles.begin(), d.mesh.triangles.end());
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(sameBits(d.mesh.positions, plain.positions));
        return std::make_pair(at, triangles);
    };
    for (const bool mirror : {true, false})
        for (const float pen : {0.40f / 3.0f, 0.0f, 0.45f})
            for (const int offAt : {-1, 5}) {
                How h;
                h.sym = Symmetry{mirror, false, false}, h.pen = pen, h.dynamicOffAt = offAt;
                const auto now = lay(h, true), before = lay(h, false);
                CHECK(now.first.size() > plain.vertexCount()); // (it was remeshed)
                CHECK(now.second == before.second);
                CHECK(sameBits(now.first, before.first));
            }
}

// The pen's own copy finds no surface at first (it is cut away there), its mirror copy does: the mirror copy's directions stay its own, so what it alone
// reaches moves as in the same stroke with Symmetry off.
TEST(layer_mirror_first_copy_reaches_nothing_at_first) {
    const Head head(300'000);
    constexpr float kPen = 0.20f, kRadius = 0.40f; // (wide: the surface turns well within one reach, so a direction taken late or from the other copy shows)
    Mesh cut;
    std::vector<uint32_t> slot(head.mesh.vertexCount(), ~0u);
    const auto gone = [&](uint32_t v) { return head.mesh.positions[v].y < 0.0f && head.mesh.positions[v].x > -0.21f; }; // (all the pen's copy could reach down there)
    for (const glm::uvec3& t : head.mesh.triangles) {
        if (gone(t.x) || gone(t.y) || gone(t.z)) continue;
        glm::uvec3 n;
        for (int k = 0; k < 3; ++k) {
            if (slot[t[k]] == ~0u) slot[t[k]] = uint32_t(cut.positions.size()), cut.positions.push_back(head.mesh.positions[t[k]]);
            n[k] = slot[t[k]];
        }
        cut.triangles.push_back(n);
    }
    cut.rebuildTopology();
    cut.recomputeAllNormals();
    // The stroke's places, from the whole head: up the front, the first of them over the hole.
    Document whole;
    whole.setMesh(head.mesh);
    whole.syncBvh();
    std::vector<DabParams> dabs;
    for (float y = -0.80f; y <= 0.20f; y += 0.15f * kRadius) { // (below -0.4 the pen's copy finds nothing)
        RayHit hit;
        if (!whole.bvh.raycast(whole.mesh, glm::vec3(kPen, y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit)) continue;
        DabParams p;
        p.center = hit.position, p.pickNormal = glm::normalize(hit.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
        p.radius = kRadius, p.strength = 1.0f;
        dabs.push_back(p);
    }
    const auto lay = [&](bool mirror) {
        Document d;
        d.setMesh(cut);
        d.syncBvh();
        d.sculptor.beginStroke(d.mesh, "stroke");
        for (DabParams p : dabs) {
            if (!mirror) p.center.x = -p.center.x, p.pickNormal.x = -p.pickNormal.x; // (the mirror copy's side)
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Layer, p, Symmetry{mirror, false, false});
        }
        d.sculptor.endStroke();
        return d.mesh.positions;
    };
    const std::vector<glm::vec3> both = lay(true), alone = lay(false);
    CHECK(both.size() == alone.size() && both.size() == cut.positions.size());
    float most = 0.0f, off = 0.0f;
    size_t count = 0;
    for (size_t v = 0; v < both.size(); ++v) {
        most = std::max(most, glm::distance(alone[v], cut.positions[v]));
        if (cut.positions[v].x > kPen - 1.02f * kRadius || alone[v] == cut.positions[v]) continue; // (the pen's copy reaches it, or neither)
        ++count, off = std::max(off, glm::distance(both[v], alone[v]));
    }
    std::printf("LAYER over a hole: %zu vertices only the mirror copy reaches, at most %.2f %% of the height from Symmetry off\n", count, double(100.0f * off / most));
    CHECK(count > 100);
    CHECK(off <= 0.03f * most); // (the copies see each other's raised surface, so not to the bit)
}

// Copies that cannot meet work out their moves alone, the others are joined: one rule, so a stroke that comes from clear of the line to its middle, or
// leaves it, crosses it, or comes and goes back, ends to the bit where it does with every dab joined.
TEST(layer_mirror_apart_or_joined_is_one_rule) {
    const Head head(300'000);
    struct Way { float pen, slant; bool back; };
    for (const Way& w : {Way{0.55f, 0.0f, false}, Way{0.55f, -0.55f, false}, Way{0.0f, 0.55f, false}, Way{0.45f, -0.90f, false}, Way{0.55f, -0.50f, true}})
        for (const float strength : {0.35f, 1.0f}) {
            How h;
            h.radius = 0.25f, h.pen = w.pen, h.slant = w.slant, h.back = w.back, h.strength = strength;
            const Result now = after(head, h);
            h.asks = false;
            const Result joined = after(head, h);
            float off = 0.0f;
            for (size_t v = 0; v < now.at.size(); ++v) off = std::max(off, glm::distance(now.at[v], joined.at[v]));
            std::printf("LAYER pen %.2f, %.2f to the side%s, strength %.2f: apart %.2f %%, step %.2f %%, at most %.5f %% of the height from every dab joined\n", double(w.pen), double(w.slant), w.back ? " and back" : "", double(strength), double(now.apart),
                        double(now.step), double(100.0f * off / now.height));
            CHECK(now.height > 0.0f && now.apart <= 1.0f);
            CHECK(sameBits(now.at, joined.at));
        }
}

// An alpha's stamp footprint gathers a cylinder along the view, whose far edge lies 1.41 reaches from its centre: two copies 2.2 reaches apart share points
// where the ground is steep to the view, and each point must still rise once.
TEST(layer_mirror_stamp_footprint_reaches_farther) {
    constexpr float kRadius = 0.30f, kAt = 1.1f * 1.4143f * kRadius; // (each copy's distance from the line; an alpha's reach is 1.4143 radii)
    Mesh ground = makePlane(240);
    for (glm::vec3& p : ground.positions) { // (facing +z; level by the line, a slope of 50 degrees under each centre)
        p = glm::vec3(p.x, -p.z, p.y);
        const float u = std::abs(p.x) - kAt, t = std::clamp(1.0f - std::abs(u) / (1.25f * kRadius), 0.0f, 1.0f);
        p.z = 1.19f * u * std::min(1.0f, 4.0f * t) * (t > 0.0f ? 1.0f : 0.0f);
    }
    ground.rebuildTopology();
    ground.recomputeAllNormals();
    BrushAlpha alpha;
    alpha.width = alpha.height = 16;
    alpha.values.assign(16 * 16, 1.0f);
    const auto lay = [&](bool mirror, bool asks, float side) {
        Document d;
        d.setMesh(ground);
        d.syncBvh();
        d.sculptor.layerAsksOverlap = asks;
        d.sculptor.beginStroke(d.mesh, "stroke");
        DabParams p;
        p.center = glm::vec3(side * kAt, 0.0f, 0.0f);
        p.pickNormal = glm::normalize(glm::vec3(side * -1.19f, 0.0f, 1.0f));
        p.viewDir = p.pickDir = glm::normalize(glm::vec3(-side, 0.0f, -1.0f));
        p.alpha = &alpha, p.alphaUp = glm::normalize(glm::vec3(side, 1.0f, 0.0f)); // (a corner towards the line)
        p.stampFootprint = true, p.focal = -1.0f;                                  // (full to the corners)
        p.radius = kRadius, p.strength = 1.0f;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Layer, p, Symmetry{mirror, false, false});
        d.sculptor.endStroke();
        return d.mesh.positions;
    };
    const std::vector<glm::vec3> right = lay(false, true, 1.0f), left = lay(false, true, -1.0f), now = lay(true, true, 1.0f), joined = lay(true, false, 1.0f);
    size_t shared = 0, moved = 0;
    float most = 0.0f, high = 0.0f;
    for (size_t v = 0; v < now.size(); ++v) {
        const glm::vec3& was = ground.positions[v];
        moved += now[v] != was;
        shared += right[v] != was && left[v] != was;
        most = std::max({most, glm::distance(right[v], was), glm::distance(left[v], was)});
        high = std::max(high, glm::distance(now[v], was));
    }
    std::printf("LAYER stamp footprint, copies 2.2 reaches apart: %zu points moved, %zu shared by both; highest %.4f, one copy alone %.4f\n", moved, shared, double(high), double(most));
    CHECK(shared > 0); // (else this ground does not show it)
    CHECK(sameBits(now, joined));
    CHECK(high <= 1.001f * most);
}
