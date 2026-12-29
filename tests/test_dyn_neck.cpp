// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dynamic + Smooth over a neck that thins to nothing (Discord #ideas, tpqz.draw: "when Smooth thins a section to nothing, split it
// cleanly"). A dense capsule is pinched at its middle to a hair-thin neck (and to a neck of zero width: two lobes touching at one
// ring of points), then Smooth strokes cross the neck with Dynamic on. Promised after every pass: the mesh is valid and closed
// (every edge in two triangles, no repeated corner), no vertex has gone not-a-number, no spike stands out of the lobes, no sliver
// is left at the neck; and the result is clean either way it goes: one body with an open neck, or two closed bodies (a cut)
// with the volume split between them.
#include "GeomInvariants.h"

#include "core/SurfaceQuery.h"

#include <cstdio>
#include <functional>
#include <unordered_map>

using namespace sf;
using namespace sf::geom;

namespace {

struct Neck {
    size_t bad = 0;       // edges not in exactly two triangles (one each way), repeated corners
    size_t pieces = 0;    // connected components (by shared vertices)
    size_t slivers = 0;   // triangles with an aspect quality under 0.05 near the neck
    size_t spikes = 0;    // vertices further than 2.5 mean edges from their neighbours' centre
    size_t tris = 0;
    double volume = 0.0;
    double smallest = 0.0; // volume of the smaller piece
    size_t nonFinite = 0;
    double start = 0.0;    // volume before the strokes
};

size_t manifoldProblems(const Mesh& m) {
    std::unordered_map<uint64_t, int> directed;
    size_t bad = 0;
    for (const glm::uvec3& t : m.triangles) {
        if (t.x == t.y || t.y == t.z || t.z == t.x) ++bad;
        for (int c = 0; c < 3; ++c) ++directed[(uint64_t(t[c]) << 32) | t[(c + 1) % 3]];
    }
    for (const auto& [e, n] : directed) {
        const uint64_t rev = (e << 32) | (e >> 32);
        auto it = directed.find(rev);
        if (n != 1 || it == directed.end() || it->second != 1) ++bad;
    }
    return bad;
}

Neck measure(const Mesh& m) {
    Neck r;
    r.tris = m.triangleCount();
    r.nonFinite = sf::geom::nonFinite(m);
    r.bad = manifoldProblems(m);
    // components by triangle connectivity through shared vertices (union-find)
    std::vector<uint32_t> up(m.vertexCount());
    for (uint32_t i = 0; i < up.size(); ++i) up[i] = i;
    auto find = [&](uint32_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    };
    for (const glm::uvec3& t : m.triangles) up[find(t.y)] = find(t.x), up[find(t.z)] = find(t.x);
    std::unordered_map<uint32_t, double> vol;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        vol[find(t.x)] += double(glm::dot(a, glm::cross(b, c))) / 6.0;
    }
    r.pieces = vol.size();
    r.smallest = 1e30;
    for (const auto& [k, v] : vol) r.volume += v, r.smallest = std::min(r.smallest, v);
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        if (std::abs(a.y) > 0.35f && std::abs(b.y) > 0.35f && std::abs(c.y) > 0.35f) continue; // (near the neck)
        const float l2 = glm::dot(b - a, b - a) + glm::dot(c - b, c - b) + glm::dot(a - c, a - c);
        const float area = 0.5f * glm::length(glm::cross(b - a, c - a));
        if (l2 <= 0.0f || 4.0f * 1.7320508f * area / l2 < 0.05f) ++r.slivers;
    }
    // spikes: a vertex far from its ring's centre, in mean edges
    const float edge = meanEdge(m);
    std::vector<glm::vec3> sum(m.vertexCount(), glm::vec3(0.0f));
    std::vector<int> cnt(m.vertexCount(), 0);
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) sum[t[k]] += m.positions[t[(k + 1) % 3]] + m.positions[t[(k + 2) % 3]], cnt[t[k]] += 2;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (cnt[v] && glm::length(m.positions[v] - sum[v] / float(cnt[v])) > 2.5f * edge) ++r.spikes;
    return r;
}

// A capsule along Y (length 2, radius 0.5), pinched at y = 0: every vertex's x, z scaled to `neck` of itself over a band `width` wide.
Mesh pinched(int segments, float neck, float width) {
    Mesh m = makeCapsule(segments);
    for (glm::vec3& p : m.positions) {
        const float u = std::min(1.0f, std::abs(p.y) / width);
        const float k = neck + (1.0f - neck) * u * u * (3.0f - 2.0f * u);
        p.x *= k, p.z *= k;
    }
    m.recomputeAllNormals();
    return m;
}

Neck run(float neck, float width, float radius, int passes, bool print, bool* undone = nullptr) {
    const Mesh original = pinched(96, neck, width);
    Document d = makeDoc(original);
    d.sculptor.dyntopo.enabled = true;
    const Symmetry sym{false, false, false};
    Neck last = measure(d.mesh);
    const double startVolume = last.volume;
    if (print) std::printf("    start: %zu tris, %zu pieces, bad %zu\n", last.tris, last.pieces, last.bad);
    for (int pass = 0; pass < passes; ++pass) {
        // Smooth strokes the way the app places dabs (every 0.15 radii), crossing the neck along Y on the front, then across it.
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius, p.strength = 1.0f, p.pressure = 1.0f;
        const int steps = std::max(1, int(1.2f / (radius * 0.15f)));
        p.strokeDelta = glm::vec3(0.0f, -1.2f / float(steps), 0.0f);
        for (int i = 0; i <= steps; ++i) {
            const glm::vec3 from(0.0f, 0.6f + p.strokeDelta.y * float(i), 3.0f);
            RayHit hit;
            if (!surfaceRaycast(d.mesh, d.bvh, from, glm::vec3(0, 0, -1), hit)) continue;
            p.center = hit.position;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        last = measure(d.mesh);
        last.start = startVolume;
        if (print && std::getenv("SF_NECK_DIAG") && pass + 1 == passes) {
            const Mesh& m = d.mesh;
            const float tiny = 0.1f * meanEdge(m);
            size_t shortEdges = 0, tinyTris = 0;
            std::unordered_map<uint32_t, int> v;
            for (const glm::uvec3& t : m.triangles) {
                const float e[3] = {glm::length(m.positions[t.y] - m.positions[t.x]), glm::length(m.positions[t.z] - m.positions[t.y]), glm::length(m.positions[t.x] - m.positions[t.z])};
                int sh = 0;
                for (float x : e) sh += x < tiny;
                shortEdges += size_t(sh);
                if (sh == 3) ++tinyTris;
                if (sh >= 1 && std::abs(m.positions[t.x].y) < 0.3f) {
                    std::printf("      tri (%u %u %u) y=%.3f r=%.4f edges %.4f %.4f %.4f\n", t.x, t.y, t.z, m.positions[t.x].y,
                                std::hypot(m.positions[t.x].x, m.positions[t.x].z), e[0], e[1], e[2]);
                }
            }
            std::printf("    diag: mean edge %.4f, short edge slots %zu, tiny tris %zu\n", meanEdge(m), shortEdges, tinyTris);
        }
        if (print)
            std::printf("    pass %2d: %zu tris, %zu pieces (smaller %.4f of %.4f), bad %zu, slivers %zu, spikes %zu, nan %zu\n", pass + 1, last.tris,
                        last.pieces, last.smallest, last.volume, last.bad, last.slivers, last.spikes, last.nonFinite);
    }
    if (undone) { // Ctrl+Z through every stroke (a cut neck included) brings back the starting mesh, bit for bit
        while (d.undo.canUndo()) d.undo.undo(d.mesh, d.bvh);
        *undone = d.mesh.triangles == original.triangles && d.mesh.positions == original.positions;
    }
    return last;
}

} // namespace

TEST(dyn_neck_invariant_smooth_over_a_thinning_neck_leaves_a_clean_mesh) {
    for (float neck : {0.08f, 0.02f, 0.0f})
        for (float radius : {0.12f, 0.3f}) {
            std::printf("  neck %.2f smooth radius %.2f\n", neck, radius);
            bool undone = false;
            const Neck r = run(neck, 0.4f, radius, 6, true, &undone);
            CHECK(undone);
            CHECK(r.nonFinite == 0);
            CHECK(r.bad == 0);          // closed, consistently wound, no repeated corner
            CHECK(r.spikes == 0);
            CHECK(r.slivers == 0);
            CHECK(r.pieces == 1 || r.pieces == 2);
            if (r.pieces == 2) CHECK(r.smallest > 0.2 * r.start); // a cut: two real bodies, not a crumb
            CHECK(std::abs(volumeChange(r.start, r.volume)) < 0.2); // (smoothing a pinched shape gives some volume away; a cut loses none)
        }
}

namespace {

// The strand: the longest edge of a sliver (quality under 0.05), in units of the target edge length would hide it; so in model units.
struct Strand {
    size_t slivers = 0;
    float longest = 0.0f;
};
// Only within `reach` of a neck (`at`): a brush's rim, away from it, may keep a thin triangle at a mirror plane, cut or no cut.
Strand strandOf(const Mesh& m, const std::vector<glm::vec3>& at, float reach) {
    Strand s;
    for (const glm::uvec3& t : m.triangles) {
        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
        const glm::vec3 g = (a + b + c) / 3.0f;
        if (std::none_of(at.begin(), at.end(), [&](const glm::vec3& o) { return glm::distance(g, o) < reach; })) continue;
        const float l2 = glm::dot(b - a, b - a) + glm::dot(c - b, c - b) + glm::dot(a - c, a - c);
        const float area = 0.5f * glm::length(glm::cross(b - a, c - a));
        if (l2 > 0.0f && 4.0f * 1.7320508f * area / l2 >= 0.05f) continue;
        ++s.slivers;
        s.longest = std::max({s.longest, glm::distance(a, b), glm::distance(b, c), glm::distance(c, a)});
    }
    return s;
}

// A set of cylinders (radius 0.6, height 22), each `at` its place, along Y or X, as one mesh.
Mesh cylinders(const std::vector<glm::vec3>& at, bool alongX = false) {
    Mesh one = makeCylinder(48), all;
    for (const glm::vec3& o : at) {
        const uint32_t base = uint32_t(all.positions.size());
        for (glm::vec3 p : one.positions) {
            p.y *= 11.0f;
            if (alongX) p = {p.y, -p.x, p.z};
            all.positions.push_back(p + o);
        }
        for (const glm::uvec3& t : one.triangles) all.triangles.push_back(t + base);
    }
    all.rebuildTopology();
    all.recomputeAllNormals();
    return all;
}

// How far the farthest vertex's mirror image is from the nearest vertex (0: the sides are alike).
float symmetryGap(const Mesh& m, const Symmetry& sym) {
    float worst = 0.0f;
    for (const SymCopy& s : symmetryCopies(sym))
        for (const glm::vec3& p : m.positions) {
            const glm::vec3 q = s.point(p);
            float best = 1e30f;
            for (const glm::vec3& r : m.positions) best = std::min(best, glm::dot(r - q, r - q));
            worst = std::max(worst, best);
        }
    return std::sqrt(worst);
}

// The same for the shape alone: how far a vertex's mirror image is from the surface (the sides may be cut into other triangles).
float shapeGap(const Mesh& m, const Symmetry& sym) {
    float worst = 0.0f;
    for (const SymCopy& s : symmetryCopies(sym))
        for (const glm::vec3& p : m.positions) {
            const glm::vec3 q = s.point(p);
            float best = 1e30f;
            for (const glm::uvec3& t : m.triangles) {
                glm::vec3 bary;
                const glm::vec3 c = closestPointOnTriangle(q, m.positions[t.x], m.positions[t.y], m.positions[t.z], bary);
                best = std::min(best, glm::dot(c - q, c - q));
            }
            worst = std::max(worst, best);
        }
    return std::sqrt(worst);
}

struct NeckCase {
    const char* name;
    Symmetry sym;
    std::vector<glm::vec3> at;  // the cylinders
    glm::vec3 stroke{0.0f};     // where the pen works
    size_t pieces = 2;          // what is left
    bool alongX = false;
    float along = 0.0f; // over 0: the pen scrubs this far up and down the neck instead of circling on it
    int sweep = 0;      // 1 or -1: each stroke is one sweep only, up and down in turn, the first one up (1) or down (-1)
    float keep = 0.5f;  // the Smooth remesh setting (1: the default, Simplify)
    float wear = 0.0f;     // over 0: once it is cut the strokes go on this far up the neck, on the loose end
    bool untilCut = false; // stop at the stroke that cuts it, as a person does: nothing smooths the ends over afterwards
};

// How much of the form's height (along Y, the caps left out) holds a hair or a thorn: cut across there, one of the pieces is under 0.2
// wide both ways, wherever it stands (the form is 1.2 wide). Each piece on its own: two whiskers side by side are not one wide form.
float hairLength(const Mesh& m) {
    constexpr float kStep = 0.02f;
    float length = 0.0f;
    for (float y = -9.0f; y < 9.0f; y += kStep) {
        struct Piece {
            uint64_t up;
            glm::vec2 lo, hi;
        };
        std::unordered_map<uint64_t, Piece> at; // (a mesh edge the cut goes through; the triangles join them into outlines)
        std::function<uint64_t(uint64_t)> root = [&](uint64_t k) { return at[k].up == k ? k : (at[k].up = root(at[k].up)); };
        for (const glm::uvec3& t : m.triangles) {
            uint64_t cut[2];
            int n = 0;
            for (int c = 0; c < 3; ++c) {
                const uint32_t i = t[c], j = t[(c + 1) % 3];
                const glm::vec3 a = m.positions[i], b = m.positions[j];
                if ((a.y < y) == (b.y < y)) continue;
                const uint64_t key = uint64_t(std::min(i, j)) << 32 | std::max(i, j);
                const glm::vec3 q = a + (b - a) * ((y - a.y) / (b.y - a.y));
                at.emplace(key, Piece{key, {q.x, q.z}, {q.x, q.z}});
                cut[n++] = key;
            }
            if (n < 2) continue;
            const uint64_t a = root(cut[0]), b = root(cut[1]);
            if (a == b) continue;
            Piece& to = at[a];
            const Piece& from = at[b];
            to.lo = glm::min(to.lo, from.lo), to.hi = glm::max(to.hi, from.hi);
            at[b].up = a;
        }
        for (const auto& [key, piece] : at)
            if (piece.up == key && std::max(piece.hi.x - piece.lo.x, piece.hi.y - piece.lo.y) < 0.2f) {
                length += kStep;
                break;
            }
    }
    return length;
}

// The member's own case (tpqz.draw's clip, still so in 0.16.21): the Cylinder primitive made long, Dynamic on, Detail 74, Keep 0.50,
// Smooth at Intensity 100 and Falloff -17 with a brush 2.5 times the cylinder's radius (1.5 here), X symmetry on (the default), the pen moved about
// the middle. It necked down and stayed joined by a long hair-thin strand at every symmetry setting but none.
Mesh neckCase(const NeckCase& c, float radius, float wobble, int strokes = 3) { // (returns what the strokes left)
    std::printf("  %s, brush %.1f, wobble %.2f\n", c.name, radius, wobble);
    const Mesh original = cylinders(c.at, c.alongX);
    Document d = makeDoc(original);
    d.sculptor.dyntopo.enabled = true;
    d.sculptor.dyntopo.detail = 0.74f;
    d.sculptor.dyntopo.smoothRemesh = c.keep;
    const Neck start = measure(d.mesh);
    std::vector<glm::vec3> necks{c.stroke};
    for (const SymCopy& copy : symmetryCopies(c.sym)) necks.push_back(copy.point(c.stroke));
    Neck last;
    float gap = 0.0f, gapAtCut = -1.0f; // (shapeGap now, and right after the dab that cut the neck)
    for (int stroke = 0; stroke < strokes; ++stroke) {
        bool cutNow = false; // (in this stroke)
        const glm::vec3 on = c.stroke + glm::vec3(0.0f, gapAtCut < 0.0f ? 0.0f : c.wear, 0.0f);
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = radius, p.strength = 1.0f, p.pressure = 1.0f, p.focal = -0.17f;
        glm::vec3 at = on + glm::vec3(0.0f, 0.0f, 1.0f);
        for (int i = 0; i < 120; ++i) {
            const float a = 0.35f * float(i);
            glm::vec3 to(on.x + 0.6f * wobble * std::cos(a * 0.7f), on.y + wobble * std::sin(a), at.z);
            if (c.along > 0.0f) to = {on.x + wobble, on.y + c.along * (std::abs(float(i % 60) / 15.0f - 2.0f) - 1.0f), at.z};
            if (c.sweep != 0) {
                if (i >= 40) break;
                to.y = on.y + c.along * float(stroke % 2 == 0 ? c.sweep : -c.sweep) * (float(i) / 19.5f - 1.0f);
                if (i == 0) at.y = to.y;
            }
            p.strokeDelta = to - at;
            at = to;
            RayHit hit; // (off the surface, as when the neck is thinner than the pointer: the dab stays at the depth it was)
            if (surfaceRaycast(d.mesh, d.bvh, glm::vec3(at.x, at.y, on.z + 5.0f), glm::vec3(0, 0, -1), hit)) at.z = hit.position.z;
            p.center = at;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, c.sym);
            if (gapAtCut < 0.0f && measure(d.mesh).pieces == c.pieces) gapAtCut = shapeGap(d.mesh, c.sym), cutNow = true;
        }
        d.undo.push(d.sculptor.endStroke());
        last = measure(d.mesh);
        const Strand s = strandOf(d.mesh, necks, radius);
        const bool compare = cutNow || stroke == strokes - 1; // (slow, so only where it is checked)
        if (compare) gap = shapeGap(d.mesh, c.sym);
        std::printf("    stroke %d: %zu tris, %zu pieces (smallest %.2f of %.2f), bad %zu, strand slivers %zu longest %.3f, sides off by %.4f, shape %.4f (%.4f at the cut)%s\n", stroke + 1,
                    last.tris, last.pieces, last.smallest, last.volume, last.bad, s.slivers, s.longest, compare ? symmetryGap(d.mesh, c.sym) : 0.0f, gap, gapAtCut, compare ? "" : " (not compared)");
        if (c.untilCut && cutNow) break;
    }
    const Strand strand = strandOf(d.mesh, necks, radius);
    CHECK(last.nonFinite == 0);
    CHECK(last.bad == 0);
    CHECK(last.pieces == c.pieces);
    CHECK(last.smallest > 0.3 * start.volume / double(c.pieces)); // (real bodies, no crumb)
    CHECK(strand.slivers == 0);
    if (c.along > 0.0f) {
        const float hair = hairLength(d.mesh);
        std::printf("    hair left: %.2f\n", hair);
        CHECK(hair < 0.12f);
    }
    // The shape, not the vertices: Dynamic cuts the two sides into other triangles long before the neck closes (up to one edge apart).
    // Half an edge where the cut happens; what more dabs do to parts already apart is Smooth's drift (the most at the edge of the brush, far
    // from the cut, after a hundred of them), not the cut's: under an edge.
    if (symmetryGap(original, c.sym) < 1e-3f) { // (a one-sided form has no twin to match)
        const float edge = dyntopoEdgeLength(d.sculptor.dyntopo, radius, 0.0f);
        CHECK(gapAtCut < 0.5f * edge);
        CHECK(gap < edge);
    }
    const Mesh left = d.mesh;
    if (const char* out = std::getenv("SF_NECK_OUT")) { // SF_NECK_OUT=folder: each result as an .obj, to look at
        static int n = 0;
        const std::string f = std::string(out) + "/case" + std::to_string(n++);
        std::FILE* o = std::fopen((f + ".obj").c_str(), "w");
        for (const glm::vec3& q : left.positions) std::fprintf(o, "v %.7f %.7f %.7f\n", q.x, q.y, q.z);
        for (const glm::uvec3& t : left.triangles) std::fprintf(o, "f %u %u %u\n", t.x + 1, t.y + 1, t.z + 1);
        std::fclose(o);
        std::printf("    OUT %s = %s wobble %.2f brush %.1f\n", f.c_str(), c.name, wobble, radius);
    }
    while (d.undo.canUndo()) d.undo.undo(d.mesh, d.bvh);
    CHECK(d.mesh.triangles == original.triangles && d.mesh.positions == original.positions);
    return left;
}

Symmetry turns(int n, int axis, bool x = false) {
    Symmetry s{x, false, false};
    s.radialEnabled = true, s.radial = n, s.radialAxis = axis;
    return s;
}

constexpr glm::vec3 kMiddle{0.0f};

} // namespace

TEST(dyn_neck_invariant_member_cylinder_smoothed_through_is_two_parts) {
    for (const NeckCase& c : {NeckCase{"no symmetry", {false, false, false}, {kMiddle}}, NeckCase{"X, the neck in the plane", {true, false, false}, {kMiddle}}})
        for (float radius : {1.5f, 2.0f, 2.5f})
            for (float wobble : {0.15f, 0.8f}) neckCase(c, radius, wobble, 6);
}

// The neck in a mirror plane, across one, on the turning axis, and all of them at once.
TEST(dyn_neck_invariant_symmetry_planes_through_the_neck) {
    for (const NeckCase& c :
         {NeckCase{"Y, the neck across the plane", {false, true, false}, {kMiddle}}, NeckCase{"Z, in the plane", {false, false, true}, {kMiddle}},
          NeckCase{"X + Z", {true, false, true}, {kMiddle}}, NeckCase{"X + Y + Z", {true, true, true}, {kMiddle}},
          NeckCase{"radial 6 round the neck", turns(6, 1), {kMiddle}}, NeckCase{"radial 4 + X round the neck", turns(4, 1, true), {kMiddle}},
          NeckCase{"radial 2 across the neck", turns(2, 0), {kMiddle}}})
        for (float wobble : {0.15f, 0.8f}) neckCase(c, 2.5f, wobble);
}

// The pen scrubbing up and down along the neck, from one thick part to the other (it left a whisker on one of the halves, with no
// symmetry too, that no more smoothing took away).
TEST(dyn_neck_invariant_strokes_along_the_neck_leave_no_whisker) {
    for (const Symmetry& sym : {Symmetry{false, false, false}, Symmetry{true, false, false}, Symmetry{false, true, false}})
        for (float along : {1.2f, 2.0f})
            for (float radius : {1.5f, 1.7f})
                for (float aside : {0.0f, 0.15f}) {
                    NeckCase c{sym.x ? "X, along" : sym.y ? "Y, along" : "no symmetry, along", sym, {kMiddle}};
                    c.along = along;
                    std::printf("  scrubbing %.1f each way, %.2f aside\n", along, aside);
                    neckCase(c, radius, aside, 10);
                }
}

// The same with a pen lifted at each end: one sweep a stroke, 39 or 40 of them. Where the last ones start decides which stump they
// draw out: one more or one less left a thorn (three points round, an edge wide, off the middle) that no tiny edge gives away.
TEST(dyn_neck_invariant_single_sweeps_along_the_neck_leave_no_thorn) {
    for (const Symmetry& sym : {Symmetry{false, false, false}, Symmetry{true, false, false}})
        for (float along : {2.0f, 3.0f})
            for (int sweep : {1, -1})
                for (int strokes : {39, 40}) {
                    NeckCase c{sym.x ? "X, sweeps" : "no symmetry, sweeps", sym, {kMiddle}};
                    c.along = along, c.sweep = sweep;
                    std::printf("  %d sweeps of %.1f each way, the first %s\n", strokes, along, sweep > 0 ? "up" : "down");
                    neckCase(c, 1.5f, 0.0f, strokes);
                }
}

// The app's own settings (Simplify), the pen lifted at each end, and no stroke after the one that cuts it: a neck that tapers when it
// comes apart left its taper on one stump, a thorn as long as the form is wide.
TEST(dyn_neck_invariant_the_stroke_that_cuts_leaves_no_thorn) {
    for (const Symmetry& sym : {Symmetry{false, false, false}, Symmetry{true, false, false}})
        for (float along : {1.6f, 1.7f, 1.8f, 1.9f, 2.0f})
            for (int sweep : {1, -1}) {
                NeckCase c{sym.x ? "X, until cut" : "no symmetry, until cut", sym, {kMiddle}};
                c.along = along, c.sweep = sweep, c.keep = 1.0f, c.untilCut = true;
                std::printf("  sweeps of %.1f each way, the first %s\n", along, sweep > 0 ? "up" : "down");
                neckCase(c, 1.5f, 0.0f, 40);
            }
}

// The strokes go on over one of the loose ends: Smooth wears it down to a hair that has a free end, longer than the brush, and that goes too.
TEST(dyn_neck_invariant_an_end_worn_down_after_the_cut_leaves_no_hair) {
    for (const Symmetry& sym : {Symmetry{false, false, false}, Symmetry{true, false, false}, Symmetry{true, true, false}})
        for (float wear : {2.5f, 4.0f})
            for (int sweep : {1, -1}) {
                NeckCase c{sym.y ? "X + Y, worn" : sym.x ? "X, worn" : "no symmetry, worn", sym, {kMiddle}};
                c.along = 1.8f, c.sweep = sweep, c.keep = 1.0f, c.wear = wear;
                std::printf("  sweeps of %.1f each way, then %.1f up, the first %s\n", c.along, wear, sweep > 0 ? "up" : "down");
                neckCase(c, 1.45f, 0.0f, 20);
            }
}

// The ends of a cut are remembered from stroke to stroke, on that surface only: another Part or another mesh starts with none.
TEST(dyn_neck_invariant_cut_ends_are_kept_for_their_part_only) {
    const auto cut = [](Document& d) {
        for (int stroke = 0; stroke < 3; ++stroke) {
            d.sculptor.beginStroke(d.mesh, "Smooth");
            DabParams p;
            p.viewDir = glm::vec3(0, 0, -1);
            p.radius = 1.5f, p.strength = 1.0f, p.pressure = 1.0f;
            for (int i = 0; i < 60; ++i) {
                p.center = glm::vec3(0.0f, 0.15f * std::sin(0.35f * float(i)), 0.0f);
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{});
            }
            d.undo.push(d.sculptor.endStroke());
        }
        CHECK(measure(d.mesh).pieces == 2);
        return d.sculptor.dynamicTopology().cutEnds();
    };
    Document d = makeDoc(cylinders({kMiddle}));
    d.sculptor.dyntopo.enabled = true;
    d.sculptor.dyntopo.detail = 0.74f;
    CHECK(d.sculptor.dynamicTopology().cutEnds() == 0);
    CHECK(cut(d) > 0);
    d.addPart(cylinders({kMiddle}), "other");
    CHECK(d.sculptor.dynamicTopology().cutEnds() == 0);
    CHECK(cut(d) > 0);
    d.selectPart(0);
    CHECK(d.sculptor.dynamicTopology().cutEnds() == 0);
    d.selectPart(1);
    d.replaceActiveMesh(cylinders({kMiddle}));
    CHECK(cut(d) > 0);
    d.setMesh(cylinders({kMiddle}));
    CHECK(d.sculptor.dynamicTopology().cutEnds() == 0);
}

// Detail somebody sculpted is no leftover: a claw (it tapers to its point) or a finger (as thick all along) thinner than an edge, touched
// by Smooth with a big brush, is the same with the cut and without it, and one light tap leaves it whole.
TEST(dyn_neck_invariant_a_thin_claw_and_a_thin_finger_stay_whole) {
    constexpr int kSides = 8;
    auto detail = [&](float radius, bool taper) {
        std::vector<glm::vec2> outline; // radius, height: a round body, the claw or finger standing on it
        for (int i = 1; i <= 8; ++i) outline.push_back({1.5f * std::sin(0.36f * float(i)), -1.5f * std::cos(0.36f * float(i))});
        for (float y = 1.55f; y < 2.5f; y += 0.1f) outline.push_back({taper ? radius * (2.7f - y) / 1.15f : radius, y});
        Mesh m;
        m.positions.push_back({0.0f, -1.5f, 0.0f});
        for (const glm::vec2& o : outline)
            for (int k = 0; k < kSides; ++k) {
                const float a = 6.2831853f * float(k) / float(kSides);
                m.positions.push_back({o.x * std::cos(a), o.y, o.x * std::sin(a)});
            }
        m.positions.push_back({0.0f, 2.6f, 0.0f});
        const uint32_t top = uint32_t(m.positions.size()) - 1, rings = uint32_t(outline.size());
        for (uint32_t k = 0; k < kSides; ++k) {
            const uint32_t n = (k + 1) % kSides;
            m.triangles.push_back({0u, 1 + k, 1 + n});
            for (uint32_t i = 0; i + 1 < rings; ++i) {
                const uint32_t a = 1 + i * kSides + k, b = 1 + i * kSides + n;
                m.triangles.push_back({a, a + kSides, b});
                m.triangles.push_back({b, a + kSides, b + kSides});
            }
            m.triangles.push_back({1 + (rings - 1) * kSides + k, top, 1 + (rings - 1) * kSides + n});
        }
        m.rebuildTopology();
        m.recomputeAllNormals();
        return m;
    };
    auto smoothed = [&](const Mesh& start, const Symmetry& sym, float strength, int dabs, const char* off) {
        DynamicTopology::disableGuardsForTests(off);
        Document d = makeDoc(start);
        d.sculptor.dyntopo.enabled = true;
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = 0.85f, p.strength = strength, p.pressure = 1.0f;
        for (int i = 0; i < dabs; ++i) {
            p.center = {0.0f, 2.55f - 0.05f * float(i), 0.0f};
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        DynamicTopology::disableGuardsForTests("");
        return d.mesh;
    };
    for (const Symmetry& sym : {Symmetry{false, false, false}, Symmetry{true, false, false}})
        for (bool taper : {true, false})
            for (float radius : {0.06f, 0.1f})
                for (int dabs : {1, 6}) {
                    const float strength = dabs == 1 ? 0.01f : 0.2f; // (one light tap, or a short stroke)
                    const Mesh start = detail(radius, taper);
                    const Mesh with = smoothed(start, sym, strength, dabs, ""), without = smoothed(start, sym, strength, dabs, "neck");
                    float top = -9.0f;
                    for (const glm::vec3& q : with.positions) top = std::max(top, q.y);
                    std::printf("  %s %.2f, %d dabs at %.2f%s: top %.3f of 2.600, %zu tris (%zu before)\n", taper ? "claw" : "finger", radius, dabs, strength,
                                sym.x ? ", X" : "", top, with.triangles.size(), start.triangles.size());
                    CHECK(measure(start).bad == 0);
                    CHECK(with.positions == without.positions && with.triangles == without.triangles);
                    if (dabs == 1) CHECK(top > 2.5f); // (it stands 1.1 out of the body)
                }
}

// The neck off the plane: its copies come apart with it. Eight cases in three tests (4 + 2 + 2): one took 20 minutes in the sanitizer build.
void offThePlane(const NeckCase& c) {
    for (float wobble : {0.15f, 0.8f}) neckCase(c, 2.5f, wobble);
}

TEST(dyn_neck_invariant_symmetry_copies_off_the_plane) {
    const glm::vec3 r(9.0f, 0.0f, 0.0f);
    offThePlane(NeckCase{"X, one each side", {true, false, false}, {r, -r}, r, 4});
    offThePlane(NeckCase{"X, one side only", {true, false, false}, {r}, r, 2});
}

TEST(dyn_neck_invariant_symmetry_copies_off_the_plane_radial) {
    const glm::vec3 r(9.0f, 0.0f, 0.0f), z(0.0f, 0.0f, 9.0f);
    offThePlane(NeckCase{"radial 4, one each turn", turns(4, 1), {r, -r, z, -z}, z, 8});
}

TEST(dyn_neck_invariant_symmetry_copies_off_the_plane_two_necks_on_one_form) {
    offThePlane(NeckCase{"X, two necks on one form", {true, false, false}, {kMiddle}, {5.5f, 0.0f, 0.0f}, 3, true});
}

// The check above can fail: one vertex on one side pushed out by 0.6 of an edge is over its limit (half an edge).
TEST(dyn_neck_invariant_shape_check_sees_one_side_out_by_half_an_edge) {
    const Symmetry x{true, false, false};
    Mesh m = neckCase(NeckCase{"X, then one side bent", x, {kMiddle}}, 2.5f, 0.8f);
    DyntopoSettings settings;
    settings.detail = 0.74f;
    const float edge = dyntopoEdgeLength(settings, 2.5f, 0.0f), before = shapeGap(m, x);
    uint32_t v = 0; // (the vertex farthest out on the right: on the side wall, where a push along X moves the shape)
    for (uint32_t i = 1; i < m.vertexCount(); ++i)
        if (m.positions[i].x > m.positions[v].x) v = i;
    m.positions[v].x += 0.6f * edge;
    std::printf("    one side bent by 0.6 of an edge: shape gap %.2f -> %.2f edges\n", before / edge, shapeGap(m, x) / edge);
    CHECK(before < 0.5f * edge);
    CHECK(shapeGap(m, x) >= 0.5f * edge);
}
