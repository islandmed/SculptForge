// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Dragging, joining and edge-snapping guides (core/GuideEdit.h).
#include "core/GuideEdit.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/Mesh.h"
#include "core/PathStroke.h"
#include "core/QRemeshGuides.h"
#include "core/Sculpt.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>

namespace sf {

namespace {

using glm::vec3;

constexpr uint32_t kNone = ~0u;
constexpr float kFar = std::numeric_limits<float>::max();

bool finite(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
float sizeOf(const Mesh& mesh) { return glm::length(mesh.bounds().extent()); }

// The nearest point of the visible surface within `reach`: `at` and its triangle (kNone: none, `at` = p).
uint32_t nearestOn(const Mesh& mesh, const BVH& bvh, const vec3 p, float reach, vec3& at, std::vector<uint32_t>& scratch) {
    at = p;
    for (float r = reach / 32.0f; r <= reach * 1.001f; r *= 2.0f) {
        bvh.queryTriangles(mesh, p, r, scratch);
        float best = r * r;
        uint32_t found = kNone;
        for (uint32_t t : scratch) {
            if (!mesh.hidden.empty() && mesh.hidden[t]) continue;
            const glm::uvec3 tri = mesh.triangles[t];
            vec3 bary;
            const vec3 q = closestPointOnTriangle(p, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], bary);
            const float d = glm::dot(q - p, q - p);
            if (d <= best) best = d, found = t, at = q;
        }
        if (found != kNone) return found;
    }
    return kNone;
}

float spacing(const QRemeshGuide& g) {
    const size_t n = g.points.size(), segs = g.closed ? n : n - 1;
    float len = 0.0f;
    for (size_t i = 0; i < segs; ++i) len += glm::length(g.points[(i + 1) % n] - g.points[i]);
    return n > 1 ? len / float(segs) : 0.0f;
}

// Keeps the points about `step` apart where a guide was stretched or squeezed: new ones on the surface in the wide gaps,
// crowded ones out. The others stay exactly where they are.
//
// `coarse` (at least `step`): gaps are only filled when wide by this, for a curve joined of a finely and a coarsely drawn
// stretch: each keeps its own detail. No guide gets more than kMostPoints.
constexpr size_t kMostPoints = 2000;

void evenOut(QRemeshGuide& g, const Mesh& mesh, const BVH& bvh, float step, float coarse = 0.0f) {
    if (!(step > 0.0f) || g.points.size() < 3) return;
    const float least = spacing(g) * float(g.points.size()) / float(kMostPoints);
    coarse = std::max({coarse, step, least});
    if (g.points.size() > kMostPoints) step = std::max(step, 3.0f * least); // (crowded: a third of this apart at the least)
    std::vector<uint32_t> scratch;
    std::vector<vec3> kept{g.points.front()};
    for (size_t i = 1; i < g.points.size(); ++i) {
        const bool end = !g.closed && i + 1 == g.points.size();
        if (glm::length(g.points[i] - kept.back()) >= 0.35f * step) kept.push_back(g.points[i]);
        else if (end && kept.size() > 1) kept.back() = g.points[i]; // (an end is where it was put)
    }
    if (g.closed && kept.size() > 3 && glm::length(kept.back() - kept.front()) < 0.35f * step) kept.pop_back();
    std::vector<vec3> out;
    const size_t n = kept.size(), segs = g.closed ? n : n - 1;
    for (size_t i = 0; i < n; ++i) {
        out.push_back(kept[i]);
        if (i >= segs) break;
        const vec3 a = kept[i], b = kept[(i + 1) % n];
        const float gap = glm::length(b - a);
        const int parts = std::min(int(std::lround(gap / coarse)), 256);
        if (gap < 1.6f * coarse) continue;
        for (int k = 1; k < parts; ++k) {
            vec3 q;
            nearestOn(mesh, bvh, glm::mix(a, b, float(k) / float(parts)), gap, q, scratch);
            out.push_back(q);
        }
    }
    if (out.size() >= 3) g.points = std::move(out);
}

float distanceTo(const vec3& p, const QRemeshGuide& g) {
    const size_t n = g.points.size(), segs = g.closed ? n : n - 1;
    float best = kFar;
    for (size_t i = 0; i < segs; ++i) {
        const vec3 a = g.points[i], d = g.points[(i + 1) % n] - a;
        const float l2 = glm::dot(d, d), t = l2 > 0.0f ? std::clamp(glm::dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, glm::length(a + d * t - p));
    }
    return best;
}

// True when `b` is `a` mirrored by `m`, both ways round (one curve lying along part of a longer one is not its image).
bool mirrorImage(const QRemeshGuide& a, const QRemeshGuide& b, const vec3& m, float tolerance) {
    if (a.closed != b.closed || a.fold != b.fold || a.points.size() < 2 || b.points.size() < 2) return false;
    float ab = 0.0f, ba = 0.0f;
    for (const vec3& p : a.points) ab += distanceTo(p * m, b);
    for (const vec3& p : b.points) ba += distanceTo(p * m, a);
    return ab / float(a.points.size()) < tolerance && ba / float(b.points.size()) < tolerance;
}

// What else moves when guides[which] is changed at its point `at`.
struct Mirrored {
    std::vector<std::pair<size_t, vec3>> own;    // points of the guide itself, which is its own mirror image
    std::vector<std::pair<size_t, vec3>> images; // other guides that are its mirror image
};

Mirrored mirroredBy(const std::vector<QRemeshGuide>& guides, size_t which, size_t at, const Symmetry& symmetry, float size, float tolerance) {
    Mirrored out;
    const QRemeshGuide& from = guides[which];
    for (const vec3& m : Sculptor::mirrors(symmetry)) {
        if (m == vec3(1.0f)) continue;
        if (mirrorImage(from, from, m, guideMirrorTolerance(from, m, size))) {
            size_t other = 0;
            for (size_t i = 1; i < from.points.size(); ++i)
                if (glm::length(from.points[i] - from.points[at] * m) < glm::length(from.points[other] - from.points[at] * m)) other = i;
            out.own.push_back({other, m});
            continue;
        }
        size_t best = guides.size();
        float nearest = kFar;
        for (size_t g = 0; g < guides.size(); ++g) {
            if (g == which || !mirrorImage(from, guides[g], m, tolerance)) continue;
            const float d = distanceTo(from.points[at] * m, guides[g]) + (guides[g].stroke == from.stroke ? 0.0f : tolerance);
            if (d < nearest) nearest = d, best = g;
        }
        if (best < guides.size()) out.images.push_back({best, m});
    }
    return out;
}

void copyToImages(std::vector<QRemeshGuide>& guides, size_t which, const Mirrored& mirrored, const Mesh& mesh, const BVH& bvh,
                  float reach, std::vector<size_t>* changed) {
    std::vector<uint32_t> scratch;
    if (changed) changed->push_back(which);
    for (const auto& [index, m] : mirrored.images) {
        QRemeshGuide& image = guides[index];
        image.points = guides[which].points;
        for (vec3& p : image.points) nearestOn(mesh, bvh, p * m, reach, p, scratch);
        if (changed) changed->push_back(index);
    }
}

// Draws each point towards the middle of its neighbours within `window` along the guide, by its weight (0: it stays). The
// window narrows towards the ends of an open guide, so they stay and it isn't pulled short.
void smoothPoints(QRemeshGuide& g, const Mesh& mesh, const BVH& bvh, const std::vector<float>& weight, float window, int passes) {
    const int n = int(g.points.size());
    const float step = spacing(g);
    if (n < 3 || !(step > 0.0f)) return;
    const int wide = std::clamp(int(std::lround(window / step)), 1, std::min(16, (n - 1) / 2));
    std::vector<uint32_t> scratch;
    std::vector<vec3> next = g.points;
    for (int pass = 0; pass < passes; ++pass) {
        for (int i = 0; i < n; ++i) {
            const int k = g.closed ? wide : std::min({wide, i, n - 1 - i});
            if (k < 1 || !(weight[size_t(i)] > 0.0f)) continue;
            vec3 sum(0.0f);
            for (int j = 1; j <= k; ++j) sum += g.points[size_t((i + j) % n)] + g.points[size_t((i - j + n) % n)];
            next[size_t(i)] = glm::mix(g.points[size_t(i)], sum / float(2 * k), 0.6f * weight[size_t(i)]);
        }
        g.points = next;
    }
    for (int i = 0; i < n; ++i)
        if (weight[size_t(i)] > 0.0f) nearestOn(mesh, bvh, g.points[size_t(i)], std::max(4.0f * window, 8.0f * step), g.points[size_t(i)], scratch);
    evenOut(g, mesh, bvh, step);
}

} // namespace

std::vector<float> guideFalloff(const QRemeshGuide& guide, size_t at, float falloff) {
    const size_t n = guide.points.size();
    std::vector<float> w(n, 1.0f);
    falloff = std::clamp(falloff, 0.0f, 1.0f);
    if (n < 2 || at >= n || falloff >= 0.999f) return w;
    std::vector<float> along(n, 0.0f);
    for (size_t i = 1; i < n; ++i) along[i] = along[i - 1] + glm::length(guide.points[i] - guide.points[i - 1]);
    const float total = along.back() + (guide.closed ? glm::length(guide.points.front() - guide.points.back()) : 0.0f);
    if (!(total > 0.0f)) return w;
    const float farthest = guide.closed ? 0.5f * total : std::max(along[at], total - along[at]);
    // The reach passes the far end as the falloff nears 1, so the slider goes smoothly into moving all of it.
    const float reach = std::max(farthest * falloff / (1.0f - falloff), 1.5f * total / float(n));
    const float round = std::clamp((falloff - 0.25f) / 0.5f, 0.0f, 1.0f); // a sharp V turned low, a round bend turned high
    for (size_t i = 0; i < n; ++i) {
        float d = std::abs(along[i] - along[at]);
        if (guide.closed) d = std::min(d, total - d);
        const float v = std::max(0.0f, 1.0f - d / reach);
        w[i] = glm::mix(v, v * v * (3.0f - 2.0f * v), round);
    }
    return w;
}

std::vector<QRemeshGuide> dragGuide(const std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, size_t which, size_t at,
                                    const vec3& move, float falloff, const Symmetry& symmetry, std::vector<size_t>* changed) {
    std::vector<QRemeshGuide> out = guides;
    if (changed) changed->clear();
    if (which >= guides.size() || at >= guides[which].points.size() || guides[which].points.size() < 3 || mesh.triangleCount() == 0 ||
        !finite(move) || !(glm::length(move) > 0.0f))
        return out;
    const QRemeshGuide& from = guides[which];
    const float size = sizeOf(mesh), step = spacing(from), tolerance = std::max(3.0f * step, 0.005f * size);

    const Mirrored mirrored = mirroredBy(guides, which, at, symmetry, size, tolerance);
    struct Pull {
        std::vector<float> weight;
        vec3 move;
    };
    std::vector<Pull> pulls{{guideFalloff(from, at, falloff), move}};
    for (const auto& [other, m] : mirrored.own) pulls.push_back({guideFalloff(from, other, falloff), move * m});

    // In short steps, each back onto the surface: a point walks over the model instead of jumping through it to
    // another limb.
    const int steps = std::clamp(int(std::ceil(glm::length(move) / (0.015f * size))), 1, 24);
    std::vector<uint32_t> scratch;
    QRemeshGuide& g = out[which];
    for (size_t i = 0; i < g.points.size(); ++i) {
        // Where two mirrored pulls overlap the nearer one leads, and right on the plane they cancel out across it.
        float most = 0.0f, sum = 0.0f;
        vec3 pull(0.0f);
        for (const Pull& p : pulls) {
            const float w = p.weight[i], lead = w * w * w * w;
            most = std::max(most, w);
            sum += lead;
            pull += lead * p.move;
        }
        if (!(sum > 0.0f)) continue;
        const vec3 by = pull * (most / sum) / float(steps);
        for (int s = 0; s < steps; ++s) nearestOn(mesh, bvh, g.points[i] + by, std::max(0.05f * size, 2.0f * glm::length(by)), g.points[i], scratch);
    }
    evenOut(g, mesh, bvh, step);
    copyToImages(out, which, mirrored, mesh, bvh, tolerance, changed);
    return out;
}

std::vector<QRemeshGuide> relaxGuide(const std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, size_t which, size_t at,
                                     float falloff, int passes, const Symmetry& symmetry, std::vector<size_t>* changed) {
    std::vector<QRemeshGuide> out = guides;
    if (changed) changed->clear();
    if (which >= guides.size() || at >= guides[which].points.size() || guides[which].points.size() < 3 || mesh.triangleCount() == 0 || passes < 1)
        return out;
    const QRemeshGuide& from = guides[which];
    const float size = sizeOf(mesh), step = spacing(from), tolerance = std::max(3.0f * step, 0.005f * size);
    const Mirrored mirrored = mirroredBy(guides, which, at, symmetry, size, tolerance);
    std::vector<float> weight = guideFalloff(from, at, falloff);
    for (const auto& [other, m] : mirrored.own) {
        const std::vector<float> w = guideFalloff(from, other, falloff);
        for (size_t i = 0; i < w.size(); ++i) weight[i] = std::max(weight[i], w[i]);
    }
    // (By the guide's length, not its points: one drawn close up has more of them for the same shake.)
    smoothPoints(out[which], mesh, bvh, weight, std::max(1.5f * step, 0.012f * step * float(from.points.size())), passes);
    copyToImages(out, which, mirrored, mesh, bvh, tolerance, changed);
    return out;
}

namespace {

// The surface cut across a guide at one of its points: a line that runs over the model to both sides, with where and how
// hard it bends.
struct Profile {
    std::vector<vec3> points;
    std::vector<float> along; // distance from the guide's point: below 0 to its left
    std::vector<float> bend;  // the turn at each point in radians, signed (a ridge and a groove differ)

    vec3 at(float s) const {
        if (points.empty()) return vec3(0.0f);
        if (s <= along.front()) return points.front();
        if (s >= along.back()) return points.back();
        const size_t i = size_t(std::upper_bound(along.begin(), along.end(), s) - along.begin());
        const float d = along[i] - along[i - 1];
        return d > 0.0f ? glm::mix(points[i - 1], points[i], (s - along[i - 1]) / d) : points[i];
    }
};

// Follows the plane (p, n) over the surface from triangle `t` out through its edge a-b, until `reach` or a hole.
void walkOut(const Mesh& mesh, uint32_t t, uint32_t a, uint32_t b, const vec3& p, const vec3& n, float reach, std::vector<vec3>& out) {
    auto side = [&](uint32_t v) { return glm::dot(mesh.positions[v] - p, n); };
    float gone = 0.0f;
    vec3 last = p;
    for (int guard = 0; guard < 4096; ++guard) {
        const uint32_t lo = std::min(a, b), hi = std::max(a, b);
        const float dl = side(lo), dh = side(hi);
        const vec3 q = glm::mix(mesh.positions[lo], mesh.positions[hi], std::clamp(dl / (dl - dh), 0.0f, 1.0f));
        gone += glm::length(q - last);
        last = q;
        out.push_back(q);
        if (gone >= reach) return;
        uint32_t next = kNone;
        for (uint32_t o : mesh.vertexTriangles(a)) {
            if (o == t || (!mesh.hidden.empty() && mesh.hidden[o])) continue;
            const glm::uvec3 ot = mesh.triangles[o];
            if (ot.x == b || ot.y == b || ot.z == b) {
                next = o;
                break;
            }
        }
        if (next == kNone) return;
        const glm::uvec3 tri = mesh.triangles[next];
        bool found = false;
        for (int k = 0; k < 3 && !found; ++k) {
            const uint32_t u = tri[k], v = tri[(k + 1) % 3];
            if ((side(u) >= 0.0f) == (side(v) >= 0.0f) || (u == a && v == b) || (u == b && v == a)) continue;
            a = u, b = v;
            found = true;
        }
        if (!found) return;
        t = next;
    }
}

// The cut through surface point p of triangle `t`, square to `n`; "right" is the way of `right`.
bool profileAt(const Mesh& mesh, uint32_t t, const vec3& p, const vec3& n, const vec3& right, float reach, Profile& out) {
    auto side = [&](uint32_t v) { return glm::dot(mesh.positions[v] - p, n) >= 0.0f; };
    auto cut = [&](uint32_t tri) {
        const glm::uvec3 c = mesh.triangles[tri];
        return side(c.x) != side(c.y) || side(c.y) != side(c.z);
    };
    if (!cut(t)) {
        uint32_t other = kNone;
        for (int k = 0; k < 3 && other == kNone; ++k)
            for (uint32_t o : mesh.vertexTriangles(mesh.triangles[t][k]))
                if (cut(o)) {
                    other = o;
                    break;
                }
        if (other == kNone) return false;
        t = other;
    }
    std::vector<vec3> way[2];
    int ways = 0;
    const glm::uvec3 tri = mesh.triangles[t];
    for (int k = 0; k < 3 && ways < 2; ++k) {
        const uint32_t u = tri[k], v = tri[(k + 1) % 3];
        if (side(u) != side(v)) walkOut(mesh, t, u, v, p, n, reach, way[ways++]);
    }
    if (ways < 2) return false;
    if (glm::dot(way[0].front() - way[1].front(), right) > 0.0f) std::swap(way[0], way[1]);
    out = {};
    for (size_t i = way[0].size(); i-- > 0;) out.points.push_back(way[0][i]);
    const size_t middle = out.points.size();
    // (p itself lies inside the triangle, on the straight line between the two: only its place on it matters.)
    out.points.insert(out.points.end(), way[1].begin(), way[1].end());
    out.along.assign(out.points.size(), 0.0f);
    float s = 0.0f;
    for (size_t i = middle; i < out.points.size(); ++i) out.along[i] = s += glm::length(out.points[i] - (i == middle ? p : out.points[i - 1]));
    s = 0.0f;
    for (size_t i = middle; i-- > 0;) out.along[i] = s -= glm::length(out.points[i] - (i + 1 == middle ? p : out.points[i + 1]));
    // The bends. Points closer together than a hair (the plane passing by a vertex) are taken as one.
    out.bend.assign(out.points.size(), 0.0f);
    const float hair = 1e-4f * reach;
    vec3 before(0.0f);
    for (size_t i = 1; i < out.points.size(); ++i) {
        const vec3 d = out.points[i] - out.points[i - 1];
        if (glm::length(d) <= hair) continue;
        const vec3 dir = glm::normalize(d);
        if (before != vec3(0.0f)) out.bend[i - 1] = std::atan2(glm::dot(glm::cross(before, dir), n), glm::dot(before, dir));
        before = dir;
    }
    return true;
}

constexpr int kSide = 16, kPlaces = 2 * kSide + 1; // places tried across the guide at each point

// One pass of guideToHardEdges.
int edgePass(QRemeshGuide& g, const Mesh& mesh, const BVH& bvh, float reach, float angle) {
    const int n = int(g.points.size());
    const float h = reach / float(kSide);
    std::vector<float> widths(static_cast<size_t>(n)); // how wide a bevel still counts as one edge
    std::vector<Profile> cuts(static_cast<size_t>(n));
    std::vector<std::array<float, kPlaces>> edge(static_cast<size_t>(n)); // the bend about each place
    std::vector<uint32_t> scratch;
    auto point = [&](int i) { return g.points[size_t(g.closed ? ((i % n) + n) % n : std::clamp(i, 0, n - 1))]; };
    bool any = false;
    for (int i = 0; i < n; ++i) {
        std::array<float, kPlaces>& e = edge[size_t(i)];
        e.fill(0.0f);
        const vec3 dir = point(i + 3) - point(i - 3); // (over a few points: a shaky line's own direction jumps about)
        vec3 p;
        const uint32_t t = nearestOn(mesh, bvh, g.points[size_t(i)], reach, p, scratch);
        if (t == kNone || !(glm::length(dir) > 0.0f)) continue;
        const glm::uvec3 tri = mesh.triangles[t];
        const vec3 up = glm::cross(mesh.positions[tri.y] - mesh.positions[tri.x], mesh.positions[tri.z] - mesh.positions[tri.x]);
        // Never narrower than the triangles: between two of them even a smooth surface has a corner.
        const float triangle = std::max({glm::length(mesh.positions[tri.y] - mesh.positions[tri.x]),
                                         glm::length(mesh.positions[tri.z] - mesh.positions[tri.y]),
                                         glm::length(mesh.positions[tri.x] - mesh.positions[tri.z])});
        const float width = widths[size_t(i)] = std::clamp(1.5f * triangle, 0.25f * reach, std::max(reach, 0.25f * reach));
        Profile& cut = cuts[size_t(i)];
        if (!profileAt(mesh, t, p, glm::normalize(dir), glm::cross(up, dir), reach + width, cut)) {
            cut = {};
            continue;
        }
        float all = 0.0f;
        for (float b : cut.bend) all += b;
        const float span = cut.along.back() - cut.along.front();
        for (int k = 0; k < kPlaces; ++k) {
            const float s = float(k - kSide) * h;
            if (s < cut.along.front() || s > cut.along.back()) continue;
            float sum = 0.0f, near = 0.0f;
            for (size_t j = 0; j < cut.bend.size(); ++j) {
                const float d = std::abs(cut.along[j] - s) / width;
                if (d >= 1.0f) continue;
                sum += cut.bend[j] * (1.0f - d);
                near += cut.bend[j];
            }
            // Less what the surface beside it turns over the same width: a round limb bends everywhere alike.
            const float beside = span - std::min(cut.along.back(), s + width) + std::max(cut.along.front(), s - width);
            if (beside > 0.1f * width) sum -= (all - near) * width / beside;
            sum = std::abs(sum);
            if (sum > angle) e[size_t(k)] = std::min(sum, 1.6f), any = true;
        }
    }
    if (!any) return 0;

    // The best line through them all: on edges, near where it was, without jumps. A loop is gone round three times and
    // the middle one taken, so its seam is a place like any other.
    const int laps = g.closed ? 3 : 1, rows = n * laps;
    std::vector<std::array<uint8_t, kPlaces>> came(static_cast<size_t>(rows));
    std::vector<int> place(static_cast<size_t>(n), kSide);
    auto fit = [&] {
        std::array<float, kPlaces> cost{}, next{};
        for (int row = 0; row < rows; ++row) {
            const int i = row % n;
            const float step = std::max(glm::length(point(i) - point(i - 1)), 0.5f * h);
            for (int k = 0; k < kPlaces; ++k) {
                const float off = float(k - kSide) / float(kSide);
                float best = row ? kFar : 0.0f;
                if (row)
                    for (int j = 0; j < kPlaces; ++j) {
                        const float slope = float(k - j) * h / step;
                        const float c = cost[size_t(j)] + 0.3f * slope * slope;
                        if (c < best) best = c, came[size_t(row)][size_t(k)] = uint8_t(j);
                    }
                next[size_t(k)] = best - edge[size_t(i)][size_t(k)] + 0.2f * off * off;
            }
            cost = next;
        }
        int k = int(std::min_element(cost.begin(), cost.end()) - cost.begin());
        for (int row = rows - 1; row >= 0; --row) {
            if (row / n == laps / 2) place[size_t(row % n)] = k;
            k = came[size_t(row)][size_t(k)];
        }
    };
    fit();
    // Touching an edge for a moment is a bump, not an edge to follow: those are left out, and the line fitted again.
    auto onEdge = [&](int i) { return edge[size_t(i)][size_t(place[size_t(i)])] > 0.0f; };
    const float step = spacing(g), whole = step * float(n);
    int start = 0; // a loop is read from a point off the edges, so no stretch is cut in two
    while (g.closed && start < n && onEdge(start)) ++start;
    std::vector<int> brief;
    for (int i = 0; i < n && start < n;) {
        int j = i;
        while (j < n && onEdge((start + j) % n)) ++j;
        const float length = float(j - i) * step;
        if (j > i && length < 2.0f * reach && length < 0.5f * whole)
            for (int q = i; q < j; ++q) brief.push_back((start + q) % n);
        i = std::max(j, i + 1);
    }
    if (!brief.empty()) {
        for (int i : brief) edge[size_t(i)].fill(0.0f);
        fit();
    }

    int on = 0;
    std::vector<float> soft(static_cast<size_t>(n), 0.0f); // moved, but not onto one sharp edge
    for (int i = 0; i < n; ++i) {
        const Profile& cut = cuts[size_t(i)];
        const float width = widths[size_t(i)];
        if (cut.points.empty()) continue;
        const int at = place[size_t(i)];
        float s = float(at - kSide) * h;
        if (at != kSide || edge[size_t(i)][size_t(at)] > 0.0f) soft[size_t(i)] = 1.0f;
        if (edge[size_t(i)][size_t(at)] > 0.0f) {
            ++on;
            // Exactly: on the one sharp bend here, or in the middle of a bevel's.
            size_t sharpest = 0;
            float total = 0.0f, middle = 0.0f;
            for (size_t j = 0; j < cut.bend.size(); ++j) {
                if (std::abs(cut.along[j] - s) > width) continue;
                if (std::abs(cut.bend[j]) > std::abs(cut.bend[sharpest]) || std::abs(cut.along[sharpest] - s) > width) sharpest = j;
                const float w = std::abs(cut.bend[j]);
                total += w;
                middle += w * cut.along[j];
            }
            if (total > 0.0f && std::abs(cut.bend[sharpest]) > std::max(0.55f * total, 0.44f)) { // (25 degrees at once)
                s = cut.along[sharpest];
                soft[size_t(i)] = 0.0f;
            } else if (total > 0.0f) {
                s = middle / total;
            }
        }
        g.points[size_t(i)] = cut.at(s);
    }
    // Where a soft crease has its middle differs from point to point with every bump of the surface.
    if (std::any_of(soft.begin(), soft.end(), [](float w) { return w > 0.0f; })) smoothPoints(g, mesh, bvh, soft, 0.5f * reach, 4);
    return on;
}

} // namespace

int guideToHardEdges(QRemeshGuide& guide, const Mesh& mesh, const BVH& bvh, float reach, float degrees) {
    if (guide.points.size() < 3 || mesh.triangleCount() == 0 || !(reach > 0.0f) || !std::isfinite(reach)) return 0;
    const float step = spacing(guide);
    if (!(step > 0.0f)) return 0;
    QRemeshGuide g = guide;
    const float angle = glm::radians(std::clamp(degrees, 2.0f, 85.0f)); // (a box's edge always counts)
    if (edgePass(g, mesh, bvh, reach, angle) == 0) return 0;
    evenOut(g, mesh, bvh, step);
    const int on = edgePass(g, mesh, bvh, 0.5f * reach, angle); // from there, square to the edge it found
    evenOut(g, mesh, bvh, step);
    if (g.points.size() < 3) return 0;
    guide = std::move(g);
    return on;
}

int eraseGuides(std::vector<QRemeshGuide>& guides, const vec3& at, float radius, const Symmetry& symmetry, bool fold) {
    if (!(radius > 0.0f) || !finite(at)) return 0;
    std::vector<vec3> centres;
    for (const vec3& m : Sculptor::mirrors(symmetry)) centres.push_back(at * m);
    auto rubbed = [&](const vec3& p) {
        return std::any_of(centres.begin(), centres.end(), [&](const vec3& c) { return glm::dot(p - c, p - c) < radius * radius; });
    };
    uint32_t last = 0;
    for (const QRemeshGuide& g : guides) last = std::max(last, g.stroke);
    std::map<std::pair<uint32_t, size_t>, uint32_t> numbers; // (the stroke cut, which piece of it) -> the piece's own
    std::vector<QRemeshGuide> out;
    int cut = 0;
    for (QRemeshGuide& g : guides) {
        const size_t n = g.points.size();
        float nearest = kFar;
        if (g.fold == fold && n >= 2)
            for (const vec3& c : centres) nearest = std::min(nearest, distanceTo(c, g));
        if (nearest >= radius) {
            out.push_back(std::move(g));
            continue;
        }
        ++cut;
        // A loop is read from a point that stays; without one it goes altogether.
        size_t start = 0;
        if (g.closed)
            while (start < n && rubbed(g.points[start])) ++start;
        std::vector<std::vector<vec3>> pieces;
        std::vector<vec3> piece;
        auto finish = [&] {
            pieces.push_back(std::move(piece));
            piece.clear();
        };
        if (start < n) {
            if (!rubbed(g.points[start])) piece.push_back(g.points[start]);
            for (size_t k = 1; k < (g.closed ? n + 1 : n); ++k) {
                const vec3 a = g.points[(start + k - 1) % n], b = g.points[(start + k) % n];
                // In short steps: the radius may be smaller than the gap between two points.
                const int steps = std::clamp(int(std::ceil(glm::length(b - a) / (0.4f * radius))), 1, 256);
                bool was = rubbed(a);
                for (int s = 1; s <= steps; ++s) {
                    const float t1 = float(s) / float(steps);
                    const bool is = rubbed(glm::mix(a, b, t1));
                    if (is != was) {
                        float lo = float(s - 1) / float(steps), hi = t1;
                        for (int halve = 0; halve < 12; ++halve) {
                            const float mid = 0.5f * (lo + hi);
                            (rubbed(glm::mix(a, b, mid)) == was ? lo : hi) = mid;
                        }
                        piece.push_back(glm::mix(a, b, is ? lo : hi));
                        if (is) finish();
                    }
                    was = is;
                }
                if (!was) piece.push_back(b);
            }
            finish();
        }
        if (g.closed && start < n) {
            if (pieces.size() < 2) { // (a graze too slight to cut)
                --cut;
                out.push_back(std::move(g));
                continue;
            }
            // The last piece runs into the first at the point the reading began.
            std::vector<vec3>& tail = pieces.back();
            tail.insert(tail.end(), pieces.front().begin() + 1, pieces.front().end());
            pieces.front() = std::move(tail);
            pieces.pop_back();
        }
        std::erase_if(pieces, [&](std::vector<vec3>& q) {
            float length = 0.0f;
            for (size_t i = 1; i < q.size(); ++i) length += glm::length(q[i] - q[i - 1]);
            if (q.size() == 2) q.insert(q.begin() + 1, 0.5f * (q[0] + q[1])); // (a guide has three)
            return q.size() < 3 || length < radius;
        });
        for (size_t k = 0; k < pieces.size(); ++k) {
            QRemeshGuide p;
            p.fold = g.fold;
            p.stroke = g.stroke;
            if (k > 0) {
                uint32_t& number = numbers[{g.stroke, k}];
                if (number == 0) number = ++last;
                p.stroke = number;
            }
            p.points = std::move(pieces[k]);
            out.push_back(std::move(p));
        }
    }
    guides = std::move(out);
    return cut;
}

void leadGuideEnd(QRemeshGuide& guide, const Mesh& mesh, const BVH& bvh, bool last, const vec3& to) {
    std::vector<vec3>& pts = guide.points;
    if (guide.closed || pts.size() < 2) return;
    if (!last) std::reverse(pts.begin(), pts.end());
    std::vector<uint32_t> scratch;
    const float step = spacing(guide);
    const vec3 gap = to - pts.back();
    const float span = std::max(6.0f * glm::length(gap), step);
    float back = 0.0f;
    for (size_t i = pts.size(); i-- > 0 && back < span;) {
        const vec3 old = pts[i];
        const float before = i ? glm::length(old - pts[i - 1]) : 0.0f, v = 1.0f - back / span;
        nearestOn(mesh, bvh, old + gap * (v * v * (3.0f - 2.0f * v)), std::max(2.0f * glm::length(gap), step), pts[i], scratch);
        back += before;
    }
    pts.back() = to;
    if (!last) std::reverse(pts.begin(), pts.end());
}

int joinGuides(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, std::vector<size_t> which, float reach, int ends) {
    if (!(reach > 0.0f)) return 0;
    std::vector<uint32_t> scratch;
    int joined = 0;
    std::vector<int> mayJoin(guides.size(), 0); // the ends of each that may still join, kept in step with `guides`
    for (size_t w : which)
        if (w < guides.size()) mayJoin[w] = ends;
    for (size_t turn = 0; turn < which.size(); ++turn) {
        for (;;) { // (both its ends may meet another)
            const size_t me = which[turn];
            if (me >= guides.size() || guides[me].closed || guides[me].points.size() < 3) break;
            QRemeshGuide& a = guides[me];
            const int open = mayJoin[me];
            size_t other = guides.size();
            bool myStart = false, itsEnd = false;
            float nearest = reach;
            for (size_t o = 0; o < guides.size(); ++o) {
                const QRemeshGuide& b = guides[o];
                if (o == me || b.closed || b.fold != a.fold || b.points.size() < 3) continue;
                for (int k = 0; k < 4; ++k) {
                    if (!(open & ((k & 1) ? kGuideStart : kGuideEnd))) continue;
                    const vec3 p = (k & 1) ? a.points.front() : a.points.back(), q = (k & 2) ? b.points.back() : b.points.front();
                    const float d = glm::length(p - q);
                    if (d < nearest) nearest = d, other = o, myStart = (k & 1) != 0, itsEnd = (k & 2) != 0;
                }
            }
            const float step = spacing(a);
            if (other < guides.size()) {
                if (myStart) std::reverse(a.points.begin(), a.points.end());
                std::vector<vec3> rest = guides[other].points;
                if (itsEnd) std::reverse(rest.begin(), rest.end());
                const float its = spacing(guides[other]);
                leadGuideEnd(a, mesh, bvh, true, rest.front());
                a.points.insert(a.points.end(), rest.begin() + 1, rest.end());
                evenOut(a, mesh, bvh, std::min(step, its), std::max(step, its));
                // It now begins with its other end, and ends with the far one of the curve it met (which may be its mirror image,
                // as free to join as itself).
                mayJoin[me] = ((open & (myStart ? kGuideEnd : kGuideStart)) ? kGuideStart : 0) |
                              ((mayJoin[other] & (itsEnd ? kGuideStart : kGuideEnd)) ? kGuideEnd : 0);
                mayJoin.erase(mayJoin.begin() + std::ptrdiff_t(other));
                guides.erase(guides.begin() + std::ptrdiff_t(other));
                std::erase(which, other);
                for (size_t& w : which) w -= w > other;
                turn = size_t(std::find(which.begin(), which.end(), me - (me > other)) - which.begin());
                ++joined;
                continue;
            }
            // Its own two ends: a loop (not a scribble no longer than the gap).
            const float length = step * float(a.points.size() - 1);
            if (open && length > 4.0f * reach && glm::length(a.points.front() - a.points.back()) < reach) {
                leadGuideEnd(a, mesh, bvh, true, a.points.front());
                a.points.pop_back();
                a.closed = true;
                evenOut(a, mesh, bvh, step);
                ++joined;
            }
            break;
        }
    }
    return joined;
}

void registerGuideEditCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"qremesh_guide_drag",
             "Quad Remesh Guides: pull the guide nearest `at` from there to `to` over the surface; the rest of it follows as far "
             "as the falloff reaches.",
             {{"at", T::String, "A point \"x,y,z\" on or near the guide.", true},
              {"to", T::String, "Where that point goes, \"x,y,z\".", true},
              {"falloff", T::Number, "0-100: how much of the guide follows (low: a V, 100: all of it). Default 35.", false},
              {"symmetry", T::String, "Move its mirror image across these planes too, e.g. \"x\". Default: none.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 vec3 at, to;
                 if (!parseVec3(argString(a, "at"), at) || !parseVec3(argString(a, "to"), to)) return {false, "at and to must be points \"x,y,z\""};
                 Symmetry s{false, false, false};
                 for (char c : argString(a, "symmetry")) {
                     if (c == 'x' || c == 'X') s.x = true;
                     else if (c == 'y' || c == 'Y') s.y = true;
                     else if (c == 'z' || c == 'Z') s.z = true;
                     else return {false, "symmetry takes the letters x, y and z"};
                 }
                 size_t which = doc.qremeshGuides.size(), point = 0;
                 float nearest = kFar;
                 for (size_t g = 0; g < doc.qremeshGuides.size(); ++g)
                     for (size_t i = 0; i < doc.qremeshGuides[g].points.size(); ++i)
                         if (const float d = glm::length(doc.qremeshGuides[g].points[i] - at); !doc.qremeshGuides[g].fold && d < nearest)
                             nearest = d, which = g, point = i;
                 if (which == doc.qremeshGuides.size()) return {false, "No Quad Remesh guides to move"};
                 doc.syncBvh();
                 std::vector<size_t> changed;
                 doc.qremeshGuides = dragGuide(doc.qremeshGuides, doc.mesh, doc.bvh, which, point, to - doc.qremeshGuides[which].points[point],
                                               float(std::clamp(argNumber(a, "falloff", 35.0), 0.0, 100.0) / 100.0), s, &changed);
                 if (changed.empty()) return {false, "The guide didn't move"};
                 doc.modified = true;
                 return {true, std::to_string(changed.size()) + " guides moved"};
             }});
    reg.add({"qremesh_guide_erase", "Quad Remesh Guides: rub out the stretches of guides within a radius of a point.",
             {{"at", T::String, "The point \"x,y,z\".", true},
              {"radius", T::Number, "In % of the Part's size (0.01-50). Default 1.", false},
              {"symmetry", T::String, "Also at its mirror images across these planes, e.g. \"x\". Default: none.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 vec3 at;
                 if (!parseVec3(argString(a, "at"), at)) return {false, "at must be a point \"x,y,z\""};
                 const double radius = argNumber(a, "radius", 1.0);
                 if (!(radius >= 0.01 && radius <= 50.0)) return {false, "radius must be 0.01 to 50"};
                 const std::string planes = argString(a, "symmetry");
                 if (planes.find_first_not_of("xyzXYZ") != std::string::npos) return {false, "symmetry takes the letters x, y and z"};
                 const Symmetry s{planes.find_first_of("xX") != std::string::npos, planes.find_first_of("yY") != std::string::npos,
                                  planes.find_first_of("zZ") != std::string::npos};
                 const int n = eraseGuides(doc.qremeshGuides, at, float(radius) * 0.01f * sizeOf(doc.mesh), s);
                 if (n == 0) return {false, "No guide there"};
                 doc.modified = true;
                 return {true, std::to_string(n) + (n == 1 ? " guide" : " guides") + " cut"};
             }});
    reg.add({"qremesh_guides_to_edges",
             "Quad Remesh Guides: push every guide of the active Part onto the hard edges (ridges and creases) beside it.",
             {{"reach", T::Number, "How far to look for an edge, in % of the Part's size (0.1-10). Default 1.", false},
              {"angle", T::Number, "How much the surface must turn at an edge, in degrees (2-85). Default 30.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const double reach = argNumber(a, "reach", 1.0), angle = argNumber(a, "angle", 30.0);
                 if (!(angle >= 2.0 && angle <= 85.0)) return {false, "angle must be 2 to 85"};
                 if (!(reach >= 0.1 && reach <= 10.0)) return {false, "reach must be 0.1 to 10"};
                 if (doc.qremeshGuides.size() == foldGuideCount(doc.qremeshGuides)) return {false, "No Quad Remesh guides to push"};
                 doc.syncBvh();
                 int moved = 0;
                 for (QRemeshGuide& g : doc.qremeshGuides)
                     if (!g.fold && guideToHardEdges(g, doc.mesh, doc.bvh, float(reach) * 0.01f * sizeOf(doc.mesh), float(angle)) > 0) ++moved;
                 if (moved == 0) return {false, "Push to Edges: no hard edge within reach of a guide"};
                 doc.modified = true;
                 return {true, std::to_string(moved) + (moved == 1 ? " guide" : " guides") + " pushed onto hard edges"};
             }});
    reg.add({"qremesh_guides_join", "Quad Remesh Guides: join guides whose ends meet into one curve, or a loop.",
             {{"reach", T::Number, "How near the ends must be, in % of the Part's size (0.01-10). Default 1.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const double reach = argNumber(a, "reach", 1.0);
                 if (!(reach >= 0.01 && reach <= 10.0)) return {false, "reach must be 0.01 to 10"};
                 std::vector<size_t> all;
                 for (size_t g = 0; g < doc.qremeshGuides.size(); ++g)
                     if (!doc.qremeshGuides[g].fold) all.push_back(g);
                 doc.syncBvh();
                 const int n = joinGuides(doc.qremeshGuides, doc.mesh, doc.bvh, all, float(reach) * 0.01f * sizeOf(doc.mesh));
                 if (n == 0) return {false, "No guide ends near enough to join"};
                 doc.modified = true;
                 return {true, std::to_string(n) + (n == 1 ? " join" : " joins") + " made"};
             }});
}

} // namespace sf
