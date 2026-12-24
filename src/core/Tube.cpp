// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Tube.h"
#include "core/TubeSource.h"

#include "core/Arrangement.h"
#include "core/BVH.h"
#include "core/Commands.h"
#include "core/EdgeSelect.h"
#include "core/MeshBoolean.h"
#include "core/Multires.h"
#include "core/Parts.h"
#include "core/PathStroke.h"
#include "core/SurfaceQuery.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace sf {

using glm::vec3;

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kTurnPerRing = 10.0f * kPi / 180.0f; // a new ring at least every 10 degrees of bend
constexpr size_t kMaxRings = 200000;
constexpr int kMaxSides = 256;
constexpr float kMiterReach = 8.0f; // rings within this many radii of a sharp corner are kept from crossing its mitre plane
constexpr float kMiterLeast = 0.2f; // a mitre is stretched at most 5 times (a sharper turn pinches a little)
constexpr int kMaxCapRings = 64;
constexpr float kCurveWire = 0.2f; // a Curve Part's wire, in its points' radii

bool finite(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// The points without consecutive duplicates (which would give the spline a zero-length span).
std::vector<TubePoint> distinctPoints(const std::vector<TubePoint>& in) {
    std::vector<TubePoint> out;
    float rmax = 0.0f;
    for (const TubePoint& p : in) rmax = std::max(rmax, p.radius);
    const float eps = std::max(rmax, 1e-6f) * 1e-4f;
    for (const TubePoint& p : in) {
        if (out.empty() || glm::distance(out.back().position, p.position) > eps) out.push_back(p);
        else if (p.sharp) out.back().sharp = true; // (a corner stays one when its twin is dropped)
    }
    return out;
}

// A curve whose last point is its first (a loop, e.g. from a closed edge loop): its spline wraps round there, so the
// join is as smooth as the rest. Needs three distinct points besides.
bool closedPoints(const std::vector<TubePoint>& p) {
    if (p.size() < 4) return false;
    float rmax = 0.0f;
    for (const TubePoint& q : p) rmax = std::max(rmax, q.radius);
    return glm::distance(p.front().position, p.back().position) <= std::max(rmax, 1e-6f) * 1e-4f;
}

// Control point i of the spline through `p` (distinct points), with the phantom points past the ends: mirrored
// neighbours, or for a closed curve the points on the other side of the join.
TubePoint splinePoint(const std::vector<TubePoint>& p, bool closed, long i) {
    const long n = long(p.size());
    if (closed) {
        if (i < 0) return p[size_t(n - 2)];
        if (i >= n) return p[1];
    }
    if (i < 0) return {2.0f * p[0].position - p[1].position, p[0].radius};
    if (i >= n) return {2.0f * p[size_t(n - 1)].position - p[size_t(n - 2)].position, p[size_t(n - 1)].radius};
    return p[size_t(i)];
}

// True when the curve turns sharply at point i of `p` (distinct points): an inner point flagged sharp (a curve's ends are
// its ends; a loop's join is where it starts).
bool sharpAt(const std::vector<TubePoint>& p, size_t i) { return i > 0 && i + 1 < p.size() && p[i].sharp; }

// The spline's two control points beside span i (p[i] to p[i + 1]): the neighbours, except that a sharp end of the span has
// none on its far side (the curve starts or ends there as a curve's own end does, heading straight along the span's chord).
void spanNeighbours(const std::vector<TubePoint>& p, bool closed, size_t i, TubePoint& a, TubePoint& d) {
    const TubePoint &b = p[i], &c = p[i + 1];
    a = sharpAt(p, i) ? TubePoint{2.0f * b.position - c.position, b.radius} : splinePoint(p, closed, long(i) - 1);
    d = sharpAt(p, i + 1) ? TubePoint{2.0f * c.position - b.position, c.radius} : splinePoint(p, closed, long(i) + 2);
}

// Barry-Goldman evaluation of a centripetal Catmull-Rom span (p1 -> p2) at knot t in [t1, t2].
template <class V> V lerpKnots(const V& a, const V& b, float ta, float tb, float t) {
    const float d = tb - ta;
    return d > 0.0f ? a * ((tb - t) / d) + b * ((t - ta) / d) : a;
}
template <class V>
V catmullRom(const V& p0, const V& p1, const V& p2, const V& p3, float t0, float t1, float t2, float t3, float t) {
    const V a1 = lerpKnots(p0, p1, t0, t1, t), a2 = lerpKnots(p1, p2, t1, t2, t), a3 = lerpKnots(p2, p3, t2, t3, t);
    const V b1 = lerpKnots(a1, a2, t0, t2, t), b2 = lerpKnots(a2, a3, t1, t3, t);
    return lerpKnots(b1, b2, t1, t2, t);
}

// Any unit vector at right angles to `t`.
vec3 perpendicular(const vec3& t) {
    const vec3 a = std::abs(t.x) < 0.6f ? vec3(1, 0, 0) : std::abs(t.y) < 0.6f ? vec3(0, 1, 0) : vec3(0, 0, 1);
    return glm::normalize(a - t * glm::dot(a, t));
}

using Profile = TubeShape::Profile;

// The cross-section's outline, as (u, v) on the ring's (n, b) axes for a radius of 1 (half its width), at `s` (0..1)
// of the way round by length, counter-clockwise. Every outline is symmetric across its u axis (v -> -v), so the X
// mirror's sweep (roll negated) is the exact mirror image; corners fall on vertices when the sides are a multiple
// of profileStep.
struct ProfileParams {
    float thickness = 0.25f; // Ribbon
    float corner = 0.0f;     // Square: corner radius, a fraction of the half width
    int points = 5;          // Star
};
constexpr float kStarInner = 0.45f; // a star's valleys, as a fraction of its tips' reach
float starEdge(int n) { // one edge from a tip (1, 0) to the next valley
    const float a = kPi / float(n);
    return std::hypot(1.0f - kStarInner * std::cos(a), kStarInner * std::sin(a));
}
float profilePerimeter(Profile p, const ProfileParams& k) {
    switch (p) {
    case Profile::Square: return 8.0f - 8.0f * k.corner + 2.0f * kPi * k.corner;
    case Profile::Triangle: return 6.0f;
    case Profile::Ribbon: return 4.0f * (1.0f - k.thickness) + 2.0f * kPi * k.thickness;
    case Profile::Star: return 2.0f * float(k.points) * starEdge(k.points);
    case Profile::Round: case Profile::Rope: case Profile::Braid: case Profile::Sleeve: break;
    }
    return 2.0f * kPi;
}
int profileStep(Profile p, const ProfileParams& k) {
    return p == Profile::Square ? 4 : p == Profile::Triangle ? 6 : p == Profile::Star ? 2 * k.points : 2;
}
glm::vec2 profilePoint(Profile p, const ProfileParams& k, float s) {
    s -= std::floor(s);
    const float thickness = k.thickness;
    const auto along = [](const glm::vec2* corners, size_t n, float d) { // a polygon with sides 2 long
        const float e = d / 2.0f;
        const size_t i = std::min(size_t(e), n - 1);
        return glm::mix(corners[i], corners[(i + 1) % n], e - float(i));
    };
    static const glm::vec2 square[] = {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}}; // a flat side faces n
    static const float in = 1.0f / std::sqrt(3.0f); // centred on the centroid; a flat side faces n
    static const glm::vec2 triangle[] = {{in, -1}, {in, 1}, {-2.0f * in, 0}};
    switch (p) {
    case Profile::Square: {
        if (k.corner <= 0.0f) return along(square, 4, 8.0f * s);
        // Rounded: from the middle of the side facing n, a quarter at a time (side, corner arc, side), turned 90 degrees
        // for each quarter; symmetric across u, so the vertices mirror.
        const float r = k.corner, side = 1.0f - r, arc = 0.5f * kPi * r;
        const float quarter = 2.0f * side + arc;
        float d = s * 4.0f * quarter;
        const int turns = std::min(int(d / quarter), 3);
        d -= float(turns) * quarter;
        glm::vec2 q;
        if (d < side) q = {1.0f, d};
        else if ((d -= side) < arc) q = {side + r * std::cos(d / r), side + r * std::sin(d / r)};
        else q = {side - (d - arc), 1.0f};
        for (int t = 0; t < turns; ++t) q = {-q.y, q.x};
        return q;
    }
    case Profile::Triangle: return along(triangle, 3, 6.0f * s);
    case Profile::Ribbon: { // a flat stadium: thin along u, wide along v
        const float h = thickness, l = 1.0f - h;
        float d = s * profilePerimeter(p, k);
        const float arc = kPi * h;
        if (d < l) return {h, d};
        if ((d -= l) < arc) return {h * std::cos(d / h), l + h * std::sin(d / h)};
        if ((d -= arc) < 2.0f * l) return {-h, l - d};
        if ((d -= 2.0f * l) < arc) return {-h * std::cos(d / h), -l - h * std::sin(d / h)};
        return {h, -l + (d - arc)};
    }
    case Profile::Star: { // tips at radius 1 (one on +u), valleys between them; every edge the same length
        const int n = k.points, e = std::min(int(s * float(2 * n)), 2 * n - 1);
        const auto vertex = [&](int i) {
            const float a = kPi * float(i) / float(n), r = i % 2 ? kStarInner : 1.0f;
            return glm::vec2(r * std::cos(a), r * std::sin(a));
        };
        return glm::mix(vertex(e), vertex(e + 1), s * float(2 * n) - float(e));
    }
    case Profile::Round: case Profile::Rope: case Profile::Braid: case Profile::Sleeve: break;
    }
    return {std::cos(2.0f * kPi * s), std::sin(2.0f * kPi * s)};
}

struct Ring {
    vec3 center, n, b;
    float radius; // 0 = a pole (one vertex)
    int sides;
    uint32_t group; // of the band from this ring to the next
    float rollCos = 1.0f, rollSin = 0.0f; // the cross-section's turn about the curve at this ring
    float miter = 1.0f; // a sharp corner's mitre: the ring is stretched by this along miterDir
    vec3 miterDir{0.0f};
    // The mitre planes of the sharp corners either side of this ring: a vertex that has gone past one (the inside of a tight
    // bend, where the ring's wall reaches beyond the corner) is slid back along the ring's own tangent onto it, so the two
    // legs never overlap.
    int clips = 0;
    vec3 clipPoint[2], clipNormal[2], clipDir{0.0f};
};

// The length along `line` (from its start) nearest each control point, never going backwards (so a closed loop's last
// point is at the end, not back at the start).
std::vector<float> pointArcs(const TubeShape& shape, const std::vector<TubeSample>& line, const std::vector<float>& along) {
    std::vector<float> out(shape.points.size(), 0.0f);
    size_t from = 0;
    for (size_t i = 1; i < shape.points.size(); ++i) {
        const vec3 p = shape.points[i].position;
        const float chord = glm::distance(shape.points[i - 1].position, p);
        float best = std::numeric_limits<float>::infinity();
        size_t at = from;
        for (size_t k = from; k < line.size(); ++k) {
            const float d = glm::distance(line[k].position, p);
            if (d < best) best = d, at = k;
            else if (along[k] - along[from] > 2.0f * chord + best) break; // (the curve has gone past it)
        }
        from = at;
        // (between samples: the point's own place along the tangent there)
        out[i] = i + 1 == shape.points.size() ? along.back()
                                              : std::clamp(along[at] + glm::dot(p - line[at].position, line[at].tangent), 0.0f, along.back());
    }
    return out;
}

// Twist, Spin and Spread at each sample of the centre line: `turn` in degrees (on top of Turn), `spread` 0..1.
struct Spiral {
    std::vector<float> turn, spread;
};
Spiral spiralAlong(const TubeShape& shape, const std::vector<TubeSample>& line, const std::vector<float>& along, float mean) {
    const size_t n = line.size();
    Spiral out{std::vector<float>(n, 0.0f), std::vector<float>(n, std::clamp(shape.spread, 0.0f, 1.0f))};
    const float length = std::max(along.back(), 1e-12f), unit = std::max(mean, 1e-12f);
    if (shape.along == TubeShape::Along::Whole) {
        if (shape.twist != 0.0f || shape.spin != 0.0f)
            for (size_t i = 0; i < n; ++i) out.turn[i] = shape.twist * along[i] / length + shape.spin * along[i] / unit;
        return out;
    }
    struct Knot { float s, twist, spin, spread; };
    std::vector<Knot> knots;
    if (shape.along == TubeShape::Along::Ends) {
        knots = {{0.0f, shape.twist, shape.spin, shape.spread}, {length, shape.twistEnd, shape.spinEnd, shape.spreadEnd}};
    } else {
        const std::vector<float> at = pointArcs(shape, line, along);
        for (size_t i = 0; i < shape.points.size(); ++i) {
            const TubePoint& p = shape.points[i];
            knots.push_back({at[i], p.twist, p.spin, p.spread < 0.0f ? shape.spread : p.spread});
        }
    }
    size_t k = 0;
    float spun = 0.0f, lastSpin = knots.front().spin;
    for (size_t i = 0; i < n; ++i) {
        while (k + 2 < knots.size() && knots[k + 1].s < along[i]) ++k;
        const Knot &a = knots[k], &b = knots[std::min(k + 1, knots.size() - 1)];
        const float f = b.s > a.s ? std::clamp((along[i] - a.s) / (b.s - a.s), 0.0f, 1.0f) : 0.0f;
        const float spin = glm::mix(a.spin, b.spin, f);
        if (i > 0) spun += 0.5f * (spin + lastSpin) * (along[i] - along[i - 1]) / unit;
        lastSpin = spin;
        out.turn[i] = glm::mix(a.twist, b.twist, f) + spun;
        out.spread[i] = std::clamp(glm::mix(a.spread, b.spread, f), 0.0f, 1.0f);
    }
    return out;
}

// Builds the triangles of one or more tubes into the same arrays.
struct Builder {
    Mesh m;
    std::vector<uint32_t> groups;
    bool quads = true; // pair matching bands into quads (not for even-edge sweeps: triangles for dynamic topology)
    Profile profile = Profile::Round;
    ProfileParams pp;
    // A sweep that would make more than `budget` triangles stops before it allocates them (`overflow`): a stretched
    // or thickened point on a rope or braid (strands times rings times sides) once asked for tens of millions.
    size_t budget = kTubeMaxTriangles, planned = 0;
    float coarsen = 1.0f; // > 1 on a retry: a braid's strands turn in longer steps too (their turns don't shrink with the edge)
    bool overflow = false;
    bool charge(size_t triangles) {
        planned += triangles;
        if (planned > budget) overflow = true;
        return !overflow;
    }

    uint32_t addRing(const Ring& r) {
        const uint32_t first = uint32_t(m.positions.size());
        if (r.sides <= 1) {
            m.positions.push_back(r.center);
            return first;
        }
        const vec3 n = r.rollCos * r.n + r.rollSin * r.b, b = r.rollCos * r.b - r.rollSin * r.n;
        for (int j = 0; j < r.sides; ++j) {
            if (profile == Profile::Round && r.rollSin == 0.0f) { // (exactly as before profiles: saved tubes still match)
                const float a = 2.0f * kPi * float(j) / float(r.sides);
                m.positions.push_back(r.center + r.radius * (std::cos(a) * r.n + std::sin(a) * r.b));
                continue;
            }
            const glm::vec2 q = profilePoint(profile, pp, float(j) / float(r.sides));
            m.positions.push_back(r.center + r.radius * (q.x * n + q.y * b));
        }
        for (int c = 0; c < r.clips; ++c) {
            const float along = glm::dot(r.clipDir, r.clipNormal[c]);
            if (std::abs(along) < 1e-4f) continue; // (a ring never runs along the plane: that is a hairpin)
            for (size_t k = first; k < m.positions.size(); ++k)
                if (const float over = glm::dot(m.positions[k] - r.clipPoint[c], r.clipNormal[c]); over > 0.0f)
                    m.positions[k] -= r.clipDir * (over / along);
        }
        if (r.miter != 1.0f) // a mitre: the ring is stretched across the bend (an affine map in the ring's plane)
            for (size_t k = first; k < m.positions.size(); ++k) {
                const vec3 d = m.positions[k] - r.center;
                m.positions[k] += (r.miter - 1.0f) * glm::dot(d, r.miterDir) * r.miterDir;
            }
        return first;
    }
    void tri(uint32_t a, uint32_t b, uint32_t c, uint32_t g) {
        m.triangles.emplace_back(a, b, c);
        groups.push_back(g);
    }
    // Joins ring A (na vertices from a0) to ring B further along the curve: quads when they match, else a strip
    // walking both rings by angle. Outward winding: (A_j, A_j+1, B_j+1) faces away from the centre line.
    void stitch(uint32_t a0, int na, uint32_t b0, int nb, uint32_t g) {
        auto A = [&](int i) { return a0 + uint32_t(na <= 1 ? 0 : i % na); };
        auto B = [&](int j) { return b0 + uint32_t(nb <= 1 ? 0 : j % nb); };
        if (na == nb && na > 1) {
            for (int j = 0; j < na; ++j) {
                tri(A(j), A(j + 1), B(j + 1), g);
                tri(A(j), B(j + 1), B(j), g);
                if (quads) m.pairQuad(uint32_t(m.triangles.size() - 2), uint32_t(m.triangles.size() - 1));
            }
            return;
        }
        const int ea = na <= 1 ? 0 : na, eb = nb <= 1 ? 0 : nb; // edges along each ring
        int i = 0, j = 0;
        while (i < ea || j < eb) {
            const bool advanceA = j >= eb || (i < ea && float(i + 1) * float(eb) <= float(j + 1) * float(ea));
            if (advanceA) {
                tri(A(i), A(i + 1), B(j), g);
                ++i;
            } else {
                tri(A(i), B(j + 1), B(j), g);
                ++j;
            }
        }
    }

    // One tube of rings along `line` (taper already applied): `angle` is the cross-section's turn at each sample, in
    // degrees. `wall` given: a hollow sleeve (open ends, inner wall `wall[i]` of the radius thick at sample i) instead of capped ends.
    void sweepLine(const std::vector<TubeSample>& line, const std::vector<float>& angle, Profile prof, bool uniform, float edge,
                   uint32_t groupOffset, bool flat, const vec3& shapeUp, const std::vector<float>& wall) {
        profile = prof;
        const float perimeter = profilePerimeter(profile, pp);
        const int step = profileStep(profile, pp);
        auto multiple = [&](int n) { return profile == Profile::Round ? n : (n + step - 1) / step * step; };
        float rmax = 0.0f;
        for (const TubeSample& s : line) rmax = std::max(rmax, s.radius);
        const int leastBody = profile == Profile::Ribbon ? 12 : 6;
        int fixedSides = std::clamp(int(std::lround(perimeter * rmax / edge)), leastBody, kMaxSides);
        fixedSides = profile == Profile::Round ? fixedSides + (fixedSides & 1) : multiple(fixedSides);
        if (profile == Profile::Square && pp.corner > 0.0f) // (at least 4 segments round each corner, up to kMaxSides)
            fixedSides = std::max(fixedSides, multiple(std::min(int(std::ceil(8.0f * perimeter / (kPi * pp.corner))), 96)));
        auto sidesFor = [&](float radius, int least) {
            if (radius <= 0.0f) return 1;
            return uniform ? multiple(std::clamp(int(std::lround(perimeter * radius / edge)), least, kMaxSides)) : fixedSides;
        };
        auto turned = [&](Ring r, size_t i) {
            r.rollCos = std::cos(angle[i] * kPi / 180.0f);
            r.rollSin = angle[i] == 0.0f ? 0.0f : std::sin(angle[i] * kPi / 180.0f);
            return r;
        };

        vec3 up = shapeUp;
        if (glm::length(up) == 0.0f && profile != Profile::Round) // (unchanged by the X mirror)
            up = std::abs(line[0].tangent.z) < 0.9f ? vec3(0, 0, 1) : vec3(0, 1, 0);
        const std::vector<vec3> normals = tubeFrames(line, up);
        // The sharp corners (mitre rings) of the line, and for each ring the ones just before and after it.
        std::vector<size_t> corners;
        for (size_t i = 1; i + 1 < line.size(); ++i)
            if (line[i].miter != 1.0f) corners.push_back(i);
        auto clipped = [&](Ring r, size_t i) {
            if (corners.empty() || line[i].miter != 1.0f) return r;
            // (Only rings close to the corner and on the near side of its plane: a curve that loops back past its own corner
            // keeps its far rings as they are.)
            const auto close = [&](size_t corner, float side) {
                const vec3 n = side * line[corner].tangent;
                const vec3 d = line[i].position - line[corner].position;
                return glm::dot(d, n) <= 0.0f && glm::length(d) < kMiterReach * std::max(line[i].radius, line[corner].radius);
            };
            const auto next = std::upper_bound(corners.begin(), corners.end(), i);
            if (next != corners.end() && close(*next, 1.0f)) { // the corner ahead: nothing may pass its plane going forward
                r.clipPoint[r.clips] = line[*next].position;
                r.clipNormal[r.clips++] = line[*next].tangent;
            }
            if (next != corners.begin() && close(*(next - 1), -1.0f)) { // the corner behind: nothing may pass it going back
                r.clipPoint[r.clips] = line[*(next - 1)].position;
                r.clipNormal[r.clips++] = -line[*(next - 1)].tangent;
            }
            r.clipDir = line[i].tangent;
            return r;
        };

        if (!wall.empty()) { // outer wall, inner wall (facing the other way), and a rim at each end
            std::vector<Ring> outer;
            for (size_t i = 0; i < line.size(); ++i) {
                const TubeSample& s = line[i];
                outer.push_back(clipped(turned({s.position, normals[i], glm::cross(s.tangent, normals[i]), s.radius,
                                                sidesFor(s.radius, leastBody), groupOffset + kTubeBodyGroup, 1.0f, 0.0f, s.miter, s.miterDir}, i), i));
            }
            size_t ringSides = 0;
            for (const Ring& r : outer) ringSides += size_t(r.sides);
            if (!charge(4 * ringSides)) return;
            std::vector<uint32_t> o, in;
            for (size_t i = 0; i < outer.size(); ++i) {
                o.push_back(addRing(outer[i]));
                if (i) stitch(o[i - 1], outer[i - 1].sides, o[i], outer[i].sides, outer[i - 1].group);
            }
            for (size_t i = 0; i < outer.size(); ++i) {
                Ring r = outer[i];
                r.radius *= 1.0f - wall[std::min(i, wall.size() - 1)];
                in.push_back(addRing(r));
                if (i) stitch(in[i], r.sides, in[i - 1], outer[i - 1].sides, outer[i - 1].group);
            }
            stitch(in.front(), outer.front().sides, o.front(), outer.front().sides, groupOffset + kTubeStartCapGroup);
            stitch(o.back(), outer.back().sides, in.back(), outer.back().sides, groupOffset + kTubeEndCapGroup);
            return;
        }

        std::vector<Ring> rings;
        auto cap = [&](size_t at, bool start) {
            const TubeSample& s = line[at];
            const vec3 n = normals[at];
            const vec3 out = start ? -s.tangent : s.tangent;
            const vec3 b = glm::cross(s.tangent, n);
            const uint32_t g = groupOffset + (start ? kTubeStartCapGroup : kTubeEndCapGroup);
            const int k = flat ? std::clamp(int(std::lround(s.radius / edge)), 1, kMaxCapRings)
                               : std::clamp(int(std::lround(0.5f * kPi * s.radius / edge)), 2, kMaxCapRings);
            std::vector<Ring> part; // from the pole towards the body ring
            for (int i = 0; i < k; ++i) {
                Ring r;
                r.n = n;
                r.b = b;
                r.group = g;
                r.miter = s.miter, r.miterDir = s.miterDir; // (a flat strand's cap is flat too)
                if (flat) {
                    r.center = s.position;
                    r.radius = s.radius * float(i) / float(k);
                } else {
                    const float a = 0.5f * kPi * float(i) / float(k); // from the pole
                    r.center = s.position + out * (s.radius * std::cos(a));
                    r.radius = s.radius * std::sin(a);
                }
                r.sides = sidesFor(r.radius, profile == Profile::Round ? 3 : std::max(step, 4)); // (a 2-sided ring folds)
                part.push_back(turned(r, at));
            }
            if (start) rings.insert(rings.end(), part.begin(), part.end());
            else rings.insert(rings.end(), part.rbegin(), part.rend());
        };
        cap(0, true);
        for (size_t i = 0; i < line.size(); ++i) {
            const TubeSample& s = line[i];
            rings.push_back(clipped(turned({s.position, normals[i], glm::cross(s.tangent, normals[i]), s.radius, sidesFor(s.radius, leastBody),
                                            groupOffset + (i + 1 < line.size() ? kTubeBodyGroup : kTubeEndCapGroup), 1.0f, 0.0f, s.miter,
                                            s.miterDir}, i), i));
        }
        cap(line.size() - 1, false);

        size_t ringSides = 0;
        for (const Ring& r : rings) ringSides += size_t(r.sides);
        if (!charge(2 * ringSides)) return;
        uint32_t prev = addRing(rings[0]);
        for (size_t i = 1; i < rings.size(); ++i) {
            const uint32_t cur = addRing(rings[i]);
            stitch(prev, rings[i - 1].sides, cur, rings[i].sides, rings[i - 1].group);
            prev = cur;
        }
    }

    // `hand`: 1, or -1 for the mirror copy (a rope's lay turns the other way).
    void sweep(const TubeShape& shape, bool uniform, float edge, uint32_t groupOffset, float hand = 1.0f) {
        std::vector<TubeSample> line = tubeCenterline(shape, edge);
        if (line.empty()) return;
        quads = !uniform;
        const bool flat = shape.flatCaps && line.size() > 1;
        pp.thickness = std::clamp(shape.thickness, 0.05f, 1.0f);
        pp.corner = std::clamp(shape.corner, 0.0f, 1.0f);
        pp.points = std::clamp(shape.starPoints, 3, kTubeMaxStarPoints);
        float mean = 0.0f;
        for (const TubePoint& p : shape.points) mean += p.radius;
        mean /= float(shape.points.size());
        std::vector<float> along(line.size(), 0.0f);
        for (size_t i = 1; i < line.size(); ++i) along[i] = along[i - 1] + glm::distance(line[i - 1].position, line[i].position);
        const float length = std::max(along.back(), 1e-12f);
        if (line.size() > 1 && (shape.taperStart > 0.0f || shape.taperEnd > 0.0f)) {
            float ts = std::clamp(shape.taperStart, 0.0f, 1.0f), te = std::clamp(shape.taperEnd, 0.0f, 1.0f);
            if (ts + te > 1.0f) ts /= ts + te, te = 1.0f - ts;
            for (size_t i = 0; i < line.size(); ++i) {
                const float f = along[i] / length;
                float k = 1.0f;
                if (ts > 0.0f) k = std::min(k, f / ts);
                if (te > 0.0f) k = std::min(k, (1.0f - f) / te);
                line[i].radius *= 0.03f + 0.97f * std::clamp(k, 0.0f, 1.0f);
            }
        }
        // Turn at each sample: Turn, plus the Spiral's Twist and Spin there.
        const Spiral spiral = spiralAlong(shape, line, along, mean);
        std::vector<float> angle(line.size(), shape.roll);
        for (size_t i = 0; i < line.size(); ++i) angle[i] += spiral.turn[i];

        Profile prof = shape.profile;
        if (line.size() < 2 && (prof == Profile::Rope || prof == Profile::Braid || prof == Profile::Sleeve)) prof = Profile::Round;
        if (prof == Profile::Braid) {
            // A plait (plaitPoint). Braids saved before it are round strands twisted round the centre line like a double
            // helix (braidLayout). Refine the line first: a turn, or a pass over and under, needs rings of its own.
            const bool plait = shape.plait;
            const int count = std::clamp(shape.strands, 2, kTubeMaxStrands);
            float widest = 0.0f;
            for (const TubePoint& p : shape.points) widest = std::max(widest, p.radius);
            // Spread can differ along the tube: the layout is taken per sample, and the phase adds up along it.
            std::vector<BraidLayout> lays;
            lays.reserve(line.size());
            for (size_t i = 0; i < line.size(); ++i) lays.push_back((plait ? plaitLayout : braidLayout)(count, spiral.spread[i], std::max(widest, 1e-12f)));
            auto rateAt = [&](size_t i) { return 2.0f * kPi / lays[i].pitch * (plait ? 1.0f : hand); }; // phase per unit length
            const float phaseStep = plait ? kPi / (6.0f * float(count)) : kPi / 12.0f;
            auto stepsAt = [&](size_t i) {
                return i == 0 ? 1
                              : std::clamp(int(std::ceil(std::max(std::abs(rateAt(i)), std::abs(rateAt(i - 1))) * (along[i] - along[i - 1]) /
                                                         (coarsen * phaseStep))),
                                           1, 64);
            };
            size_t fineCount = 0;
            for (size_t i = 0; i < line.size(); ++i) fineCount += size_t(stepsAt(i));
            if (fineCount * size_t(count) * 12 > budget - std::min(planned, budget)) { // (at least 6 sides a ring, 2 triangles a side)
                overflow = true;
                planned += fineCount * size_t(count) * 12; // (sizes the longer edge)
                return;
            }
            std::vector<TubeSample> fine;
            std::vector<float> fineAngle, finePhase, fineOrbit, fineRadius;
            float phaseAlong = rateAt(0) * along[0], lastRate = rateAt(0), lastAlong = along[0];
            for (size_t i = 0; i < line.size(); ++i) {
                const int steps = stepsAt(i);
                for (int k = 1; k <= steps; ++k) {
                    const float f = float(k) / float(steps);
                    const size_t j = i == 0 ? 0 : i - 1;
                    TubeSample s = line[i];
                    float al = along[i], an = angle[i];
                    if (i > 0) {
                        s.position = glm::mix(line[j].position, line[i].position, f);
                        s.radius = glm::mix(line[j].radius, line[i].radius, f);
                        const vec3 t = glm::mix(line[j].tangent, line[i].tangent, f);
                        s.tangent = glm::length(t) > 1e-9f ? glm::normalize(t) : line[i].tangent;
                        al = glm::mix(along[j], along[i], f), an = glm::mix(angle[j], angle[i], f);
                    }
                    const float rate = i > 0 ? glm::mix(rateAt(j), rateAt(i), f) : rateAt(i);
                    phaseAlong += 0.5f * (rate + lastRate) * (al - lastAlong);
                    lastRate = rate, lastAlong = al;
                    fine.push_back(s), fineAngle.push_back(an), finePhase.push_back(phaseAlong);
                    fineOrbit.push_back(i > 0 ? glm::mix(lays[j].orbit, lays[i].orbit, f) : lays[i].orbit);
                    fineRadius.push_back(i > 0 ? glm::mix(lays[j].radius, lays[i].radius, f) : lays[i].radius);
                }
            }
            vec3 up = plait ? shape.up : vec3(0.0f); // (a plait lies flat towards the view it was drawn in, as a ribbon does)
            if (plait && glm::length(up) == 0.0f) up = std::abs(line[0].tangent.z) < 0.9f ? vec3(0, 0, 1) : vec3(0, 1, 0);
            const std::vector<vec3> normals = tubeFrames(fine, up);
            // The thin strands keep a round outline: about 12 sides each however much of the tube's radius they take.
            const float thinnest = *std::min_element(fineRadius.begin(), fineRadius.end());
            const float strandEdge = edge * thinnest / std::max(widest, 1e-12f) * (16.0f / 12.0f);
            for (int strand = 0; strand < count && !overflow; ++strand) {
                std::vector<TubeSample> sub(fine.size());
                for (size_t i = 0; i < fine.size(); ++i) {
                    const TubeSample& s = fine[i];
                    const float k = std::min(s.radius / std::max(widest, 1e-12f), 1.0f); // the layout scales with a tapered radius
                    const vec3 n = normals[i], b = glm::cross(s.tangent, n);
                    const float phase = 2.0f * kPi * float(strand) / float(count) + finePhase[i] + fineAngle[i] * kPi / 180.0f;
                    vec3 offset = fineOrbit[i] * (std::cos(phase) * n + std::sin(phase) * b);
                    if (plait) { // the band's width along b, over and under along n; Turn and Twist turn both
                        const glm::vec2 q = plaitPoint(count, 2.0f * kPi * float(strand) / float(count) + finePhase[i]);
                        const float c = std::cos(fineAngle[i] * kPi / 180.0f), sn = std::sin(fineAngle[i] * kPi / 180.0f);
                        offset = hand * q.x * fineOrbit[i] * (c * b - sn * n) + q.y * plaitLift(count) * fineRadius[i] * (c * n + sn * b);
                    }
                    sub[i] = {s.position + k * offset, k * fineRadius[i], s.tangent};
                }
                for (size_t i = 0; i < sub.size(); ++i) {
                    const vec3 d = sub[std::min(i + 1, sub.size() - 1)].position - sub[i ? i - 1 : 0].position;
                    if (glm::length(d) > 1e-12f) sub[i].tangent = glm::normalize(d);
                    if (plait && plaitWide(count) != 1.0f) { // flat strands: stretched across the band, in the ring's plane
                        const float c = std::cos(fineAngle[i] * kPi / 180.0f), sn = std::sin(fineAngle[i] * kPi / 180.0f);
                        const vec3 n = normals[i], over = c * n + sn * glm::cross(fine[i].tangent, n);
                        const vec3 across = glm::cross(over, sub[i].tangent);
                        if (glm::length(across) > 1e-6f) sub[i].miter = plaitWide(count), sub[i].miterDir = glm::normalize(across);
                    }
                }
                sweepLine(sub, std::vector<float>(sub.size(), 0.0f), Profile::Round, uniform, uniform ? edge : strandEdge, groupOffset, flat, vec3(0.0f), {});
            }
            return;
        }
        if (prof == Profile::Rope) {
            // Round strands wound round the centre line. One round strand is a spring.
            const int count = std::clamp(shape.strands, 1, kTubeMaxStrands);
            const float packing = count <= 2 ? 1.0f : std::sin(kPi / float(count)); // strands of one ring touch at spread 0.5
            const std::vector<vec3> normals = tubeFrames(line, vec3(0.0f));
            const float lay = 360.0f / (7.0f * mean) * hand; // degrees of strand phase per unit length
            for (int strand = 0; strand < count && !overflow; ++strand) {
                std::vector<TubeSample> sub(line.size());
                for (size_t i = 0; i < line.size(); ++i) {
                    const TubeSample& s = line[i];
                    const float k = 2.0f * spiral.spread[i];
                    const float rho = s.radius / (1.0f + k / packing), orbit = s.radius - rho;
                    const vec3 n = normals[i], b = glm::cross(s.tangent, n);
                    const float phase = 2.0f * kPi * float(strand) / float(count) + lay * along[i] * kPi / 180.0f + angle[i] * kPi / 180.0f;
                    sub[i] = {s.position + orbit * (std::cos(phase) * n + std::sin(phase) * b), rho, s.tangent};
                }
                for (size_t i = 0; i < sub.size(); ++i) {
                    const vec3 d = sub[std::min(i + 1, sub.size() - 1)].position - sub[i ? i - 1 : 0].position;
                    if (glm::length(d) > 1e-12f) sub[i].tangent = glm::normalize(d);
                }
                sweepLine(sub, std::vector<float>(sub.size(), 0.0f), Profile::Round, uniform, edge, groupOffset, flat, vec3(0.0f), {});
            }
            return;
        }
        std::vector<float> wall;
        if (prof == Profile::Sleeve)
            for (size_t i = 0; i < line.size(); ++i) wall.push_back(std::clamp(0.5f * spiral.spread[i], 0.03f, 0.9f));
        sweepLine(line, angle, prof == Profile::Sleeve ? Profile::Round : prof, uniform, edge, groupOffset, flat, shape.up, wall);
    }

    // Low-poly quads: `rings` bands of `segments` quads along the centre line, the rings evenly spaced by length (a closed
    // loop wraps round; an open tube keeps open ends so the quad count is rings x segments). One Face group per band.
    bool lowPoly(const TubeShape& shape, int rings, int segments, uint32_t groupOffset) {
        const bool closed = closedPoints(distinctPoints(shape.points));
        float mean = 0.0f, length = 0.0f;
        for (size_t i = 0; i < shape.points.size(); ++i) {
            mean += shape.points[i].radius;
            if (i) length += glm::distance(shape.points[i - 1].position, shape.points[i].position);
        }
        mean /= float(shape.points.size());
        std::vector<TubeSample> dense = tubeCenterline(shape, std::max(length / float(std::max(rings * 16, 256)), 1e-6f));
        if (dense.size() < 2) return false;
        std::vector<float> along(dense.size(), 0.0f);
        for (size_t i = 1; i < dense.size(); ++i) along[i] = along[i - 1] + glm::distance(dense[i - 1].position, dense[i].position);
        const float total = std::max(along.back(), 1e-12f);
        if (shape.taperStart > 0.0f || shape.taperEnd > 0.0f) {
            float ts = std::clamp(shape.taperStart, 0.0f, 1.0f), te = std::clamp(shape.taperEnd, 0.0f, 1.0f);
            if (ts + te > 1.0f) ts /= ts + te, te = 1.0f - ts;
            for (size_t i = 0; i < dense.size(); ++i) {
                const float f = along[i] / total;
                float k = 1.0f;
                if (ts > 0.0f) k = std::min(k, f / ts);
                if (te > 0.0f) k = std::min(k, (1.0f - f) / te);
                dense[i].radius *= 0.03f + 0.97f * std::clamp(k, 0.0f, 1.0f);
            }
        }
        Profile prof = shape.profile;
        if (prof == Profile::Rope || prof == Profile::Braid || prof == Profile::Sleeve) prof = Profile::Round;
        profile = prof;
        quads = true;
        pp.thickness = std::clamp(shape.thickness, 0.05f, 1.0f);
        pp.corner = std::clamp(shape.corner, 0.0f, 1.0f);
        pp.points = std::clamp(shape.starPoints, 3, kTubeMaxStarPoints);
        // The rings: evenly by length (the last on the end of an open tube; a loop's ring `rings` is ring 0 again).
        const int count = closed ? rings : rings + 1;
        const size_t nRings = size_t(count);
        std::vector<TubeSample> line(nRings);
        std::vector<float> at(nRings);
        size_t cur = 1;
        for (int i = 0; i < count; ++i) {
            const float d = total * float(i) / float(rings);
            while (cur + 1 < dense.size() && along[cur] < d) ++cur;
            const float span = std::max(along[cur] - along[cur - 1], 1e-12f);
            const float f = std::clamp((d - along[cur - 1]) / span, 0.0f, 1.0f);
            TubeSample q;
            q.position = glm::mix(dense[cur - 1].position, dense[cur].position, f);
            q.radius = glm::mix(dense[cur - 1].radius, dense[cur].radius, f);
            vec3 t = glm::mix(dense[cur - 1].tangent, dense[cur].tangent, f);
            q.tangent = glm::length(t) > 1e-9f ? glm::normalize(t) : dense[cur].tangent;
            line[size_t(i)] = q;
            at[size_t(i)] = d;
        }
        vec3 up = shape.up;
        if (glm::length(up) == 0.0f && prof != Profile::Round) up = std::abs(line[0].tangent.z) < 0.9f ? vec3(0, 0, 1) : vec3(0, 1, 0);
        const std::vector<vec3> normals = tubeFrames(line, up);
        // The Spiral is worked out on the dense line and read at each ring's length.
        const Spiral fineSpiral = spiralAlong(shape, dense, along, mean);
        Spiral spiral{std::vector<float>(nRings), {}};
        for (size_t i = 0, k = 1; i < nRings; ++i) {
            while (k + 1 < dense.size() && along[k] < at[i]) ++k;
            const float f = std::clamp((at[i] - along[k - 1]) / std::max(along[k] - along[k - 1], 1e-12f), 0.0f, 1.0f);
            spiral.turn[i] = glm::mix(fineSpiral.turn[k - 1], fineSpiral.turn[k], f);
        }
        if (!charge(size_t(2 * rings) * size_t(segments))) return false;
        std::vector<uint32_t> first(nRings);
        for (int i = 0; i < count; ++i) {
            const TubeSample& q = line[size_t(i)];
            const float angle = shape.roll + spiral.turn[size_t(i)];
            Ring r;
            r.center = q.position;
            r.n = normals[size_t(i)];
            r.b = glm::cross(q.tangent, r.n);
            r.radius = q.radius;
            r.sides = segments;
            r.group = groupOffset + 1 + uint32_t(std::min(i, rings - 1));
            r.rollCos = std::cos(angle * kPi / 180.0f);
            r.rollSin = angle == 0.0f ? 0.0f : std::sin(angle * kPi / 180.0f);
            first[size_t(i)] = addRing(r);
        }
        for (int i = 0; i < rings; ++i)
            stitch(first[size_t(i)], segments, first[size_t(closed ? (i + 1) % rings : i + 1)], segments, groupOffset + 1 + uint32_t(i));
        return true;
    }

    Mesh finish() {
        m.facegroups = std::move(groups);
        // pairQuad grows the pairs only up to the last quad; a shorter array would be dropped as stale.
        if (!m.quadPartners.empty()) m.quadPartners.resize(m.triangles.size(), Mesh::kNoQuad);
        m.rebuildTopology();
        m.recomputeAllNormals();
        return std::move(m);
    }
};

// The average edge length of a mesh, from up to ~3000 of its edges.
float averageEdge(const Mesh& m) {
    const size_t nt = m.triangleCount();
    if (nt == 0) return 0.0f;
    const size_t step = std::max<size_t>(1, nt / 1000);
    double sum = 0.0;
    size_t n = 0;
    for (size_t t = 0; t < nt; t += step)
        for (int k = 0; k < 3; ++k) {
            sum += glm::distance(m.positions[m.triangles[t][k]], m.positions[m.triangles[t][(k + 1) % 3]]);
            ++n;
        }
    return float(sum / double(n));
}

float averageRadius(const TubeShape& s) {
    double r = 0.0;
    for (const TubePoint& p : s.points) r += p.radius;
    return s.points.empty() ? 0.0f : float(r / double(s.points.size()));
}

std::string num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.4g", v);
    return b;
}

} // namespace

float plaitLift(int count) { return count == 3 ? 1.8f : 1.25f; }
float plaitWide(int count) { return count == 3 ? 1.6f : 1.0f; }

BraidLayout plaitLayout(int count, float spread, float radius) {
    const int n = std::clamp(count, 2, kTubeMaxStrands);
    const float wide = 1.0f + std::clamp(spread, 0.0f, 1.0f);
    // In strand radii (half a strand's thickness): half the band between the outer centre lines, and the length of one whole weave. With plaitLift these
    // keep the centre lines 2 radii apart, the band wider than it is deep and, for three strands, no gap seen end-on.
    const float half = n == 2 ? 1.4f : n == 3 ? 2.8f : (n <= 5 ? 0.95f : 1.1f) * float(n);
    const float length = n == 2 ? 5.4f : n == 3 ? 18.0f : (n <= 5 ? 4.7f : 5.0f) * float(n);
    BraidLayout out;
    out.radius = radius / (plaitWide(n) + half); // (half the thickness) Spread 0: the band is as wide as the tube
    out.orbit = half * out.radius * wide;
    out.pitch = length * out.radius * wide;
    return out;
}

glm::vec2 plaitPoint(int count, float phase) {
    const int n = std::clamp(count, 2, kTubeMaxStrands);
    // Strands meet (same place across the band) at the phases pi / 2 + d pi / n: there they sit one over, one under,
    // in turn along every strand; between two meetings the height eases from one to the other.
    const float x = std::asin(0.9f * std::sin(phase)) / std::asin(0.9f);
    // Three strands: the lift of a figure eight, so each strand crosses through the middle of the flat section.
    if (n == 3) return {x, std::sin(2.0f * phase)};
    float u = std::fmod((phase - 0.5f * kPi) * float(n) / kPi, float(2 * n));
    if (u < 0.0f) u += float(2 * n);
    const auto height = [n](int d) {
        const int k = ((d % (2 * n)) + 2 * n) % (2 * n);
        if (k % n == 0) return 0.0f; // (an edge of the band: nothing to pass there)
        return (k % 2 != 0) == (k < n) ? 1.0f : -1.0f;
    };
    int d0 = int(std::floor(u)), d1 = d0 + 1;
    if (height(d0) == 0.0f) --d0;
    if (height(d1) == 0.0f) ++d1;
    const float t = (u - float(d0)) / float(d1 - d0);
    const float y = glm::mix(height(d0), height(d1), 0.5f - 0.5f * std::cos(kPi * t));
    return {x, y};
}

BraidLayout braidLayout(int count, float spread, float radius) {
    const int n = std::clamp(count, 2, kTubeMaxStrands);
    const float s = std::clamp(spread, 0.0f, 1.0f);
    const float orbitPerRadius = ((n == 2 ? 1.08f : 1.18f) + 1.5f * s) / std::sin(kPi / float(n)); // 1 / sin(pi/n) strand radii is touching; a little more at s = 0 so the tilt of the turns still clears
    BraidLayout out;
    out.radius = radius / (1.0f + orbitPerRadius);
    out.orbit = orbitPerRadius * out.radius;
    // Shortest pitch at which a strand clears the next turn of its neighbours (their spacing across the helix is
    // 2 * radius), a little over so a tight braid nearly touches without cutting in; the looser, the longer.
    const float round = 2.0f * kPi * out.orbit, along = 2.0f * out.radius * float(n);
    const float least = along * round / std::sqrt(std::max(round * round - along * along, 0.01f * round * round));
    out.pitch = least * 1.15f * (1.0f + 2.0f * s);
    return out;
}

const char* tubeProfileName(TubeShape::Profile p) {
    switch (p) {
    case Profile::Square: return "square";
    case Profile::Triangle: return "triangle";
    case Profile::Ribbon: return "ribbon";
    case Profile::Rope: return "rope";
    case Profile::Braid: return "braid";
    case Profile::Sleeve: return "sleeve";
    case Profile::Star: return "star";
    case Profile::Round: break;
    }
    return "round";
}

bool parseTubeProfile(const std::string& name, TubeShape::Profile& out) {
    for (Profile p : {Profile::Round, Profile::Square, Profile::Triangle, Profile::Ribbon, Profile::Rope, Profile::Braid, Profile::Sleeve, Profile::Star})
        if (name == tubeProfileName(p)) {
            out = p;
            return true;
        }
    return false;
}

std::string tubeValidate(const TubeShape& s) {
    if (s.points.empty()) return "a tube needs at least one point";
    if (s.points.size() > kTubeMaxPoints) return "at most " + std::to_string(kTubeMaxPoints) + " points";
    for (const TubePoint& p : s.points) {
        if (!finite(p.position)) return "point positions must be finite";
        if (p.handles && !(finite(p.hin) && finite(p.hout))) return "point handles must be finite";
        if (!(p.radius > 0.0f) || !std::isfinite(p.radius)) return "radii must be above 0";
    }
    if (!(s.edge >= 0.0f) || !std::isfinite(s.edge)) return "edge length must be 0 (automatic) or more";
    if (!(s.thickness > 0.0f && s.thickness <= 1.0f)) return "thickness must be above 0 and at most 1";
    if (!(s.corner >= 0.0f && s.corner <= 1.0f)) return "corner must be from 0 to 1";
    if (s.starPoints < 3 || s.starPoints > kTubeMaxStarPoints) return "star points must be from 3 to " + std::to_string(kTubeMaxStarPoints);
    if (!std::isfinite(s.roll) || std::abs(s.roll) > 3600.0f) return "turn must be finite degrees";
    if (!finite(s.up)) return "up must be finite";
    if (!std::isfinite(s.twist) || std::abs(s.twist) > 36000.0f) return "twist must be finite degrees";
    if (!std::isfinite(s.spin) || std::abs(s.spin) > 36000.0f) return "spin must be finite degrees";
    if (!(s.spread >= 0.0f && s.spread <= 1.0f && s.spreadEnd >= 0.0f && s.spreadEnd <= 1.0f)) return "spread must be from 0 to 1";
    auto turns = [](float v) { return std::isfinite(v) && std::abs(v) <= 36000.0f; };
    if (!turns(s.twistEnd) || !turns(s.spinEnd)) return "twist and spin must be finite degrees";
    for (const TubePoint& p : s.points)
        if (!turns(p.twist) || !turns(p.spin) || !(p.spread <= 1.0f) || !std::isfinite(p.spread))
            return "a point's twist, spin or spread is out of range";
    if (s.subdiv < 0 || s.subdiv > kTubeMaxSubdiv) return "subdivide must be from 0 to " + std::to_string(kTubeMaxSubdiv);
    if (s.strands < 1 || s.strands > kTubeMaxStrands) return "strands must be from 1 to " + std::to_string(kTubeMaxStrands);
    if (!(s.taperStart >= 0.0f && s.taperStart <= 1.0f && s.taperEnd >= 0.0f && s.taperEnd <= 1.0f))
        return "taper must be from 0 to 1";
    return {};
}

float tubeEdgeLength(const TubeShape& s) {
    const float base = s.edge > 0.0f ? s.edge : 2.0f * kPi * averageRadius(s) / 16.0f;
    return std::max(base / float(1 << std::clamp(s.subdiv, 0, kTubeMaxSubdiv)), 1e-6f);
}

std::vector<TubePoint> tubeFromStroke(const std::vector<TubePoint>& samples, float smoothing, size_t maxPoints,
                                      float spacing) {
    std::vector<TubePoint> pts;
    float rmax = 0.0f; // a dab is a ball as big as the firmest touch, even one dropped as too close below
    for (const TubePoint& p : samples) {
        if (!finite(p.position) || !(p.radius > 0.0f) || !std::isfinite(p.radius)) continue;
        rmax = std::max(rmax, p.radius);
        if (pts.empty() || glm::distance(pts.back().position, p.position) >= 0.15f * std::min(p.radius, pts.back().radius))
            pts.push_back(p);
    }
    if (pts.size() == 1) pts[0].radius = rmax;
    if (pts.size() < 2) return pts;
    if (glm::distance(samples.back().position, pts.back().position) > 0.0f && finite(samples.back().position) &&
        samples.back().radius > 0.0f)
        pts.back() = samples.back(); // end where the pen lifted
    // Relax (Laplacian, the ends fixed).
    const int passes = int(std::lround(std::clamp(smoothing, 0.0f, 1.0f) * 24.0f));
    std::vector<TubePoint> tmp = pts;
    for (int k = 0; k < passes; ++k) {
        for (size_t i = 1; i + 1 < pts.size(); ++i) {
            tmp[i].position = 0.5f * pts[i].position + 0.25f * (pts[i - 1].position + pts[i + 1].position);
            tmp[i].radius = 0.5f * pts[i].radius + 0.25f * (pts[i - 1].radius + pts[i + 1].radius);
        }
        std::swap(tmp, pts);
    }
    // Resample along the length: `spacing` radii apart, at most maxPoints.
    std::vector<float> along(pts.size(), 0.0f);
    double rsum = 0.0;
    for (size_t i = 1; i < pts.size(); ++i) along[i] = along[i - 1] + glm::distance(pts[i - 1].position, pts[i].position);
    for (const TubePoint& p : pts) rsum += p.radius;
    const float length = along.back(), rmean = float(rsum / double(pts.size()));
    if (length < rmean) { // a dab: one ball
        TubePoint p = pts[pts.size() / 2];
        p.radius = rmax;
        return {p};
    }
    maxPoints = std::max<size_t>(maxPoints, 2);
    const float apart = std::max(std::clamp(spacing, kTubeSpacingMin, kTubeSpacingMax) * rmean, length / float(maxPoints - 1));
    const size_t count = std::clamp<size_t>(size_t(std::ceil(length / apart)) + 1, 2, maxPoints);
    std::vector<TubePoint> out;
    out.reserve(count);
    size_t seg = 0;
    for (size_t k = 0; k < count; ++k) {
        const float s = length * float(k) / float(count - 1);
        while (seg + 2 < pts.size() && along[seg + 1] < s) ++seg;
        const float d = along[seg + 1] - along[seg];
        const float f = d > 0.0f ? std::clamp((s - along[seg]) / d, 0.0f, 1.0f) : 0.0f;
        out.push_back({glm::mix(pts[seg].position, pts[seg + 1].position, f), glm::mix(pts[seg].radius, pts[seg + 1].radius, f)});
    }
    return out;
}

// The smooth curve through `p` (distinct points) on span i (from p[i] to p[i + 1]) at fraction f of its knot interval.
namespace {

// The two inner control points of the cubic that the smooth curve's span i (p[i] to p[i + 1]) is, from its own tangents
// (the centripetal Catmull-Rom's derivative at each end).
void autoControls(const std::vector<TubePoint>& p, bool closed, size_t i, vec3& c1, vec3& c2) {
    TubePoint na, nd;
    spanNeighbours(p, closed, i, na, nd);
    const vec3 a = na.position, b = p[i].position, c = p[i + 1].position, d = nd.position;
    const float t1 = std::max(std::sqrt(glm::distance(a, b)), 1e-6f);
    const float dt = std::max(std::sqrt(glm::distance(b, c)), 1e-6f);
    const float dd = std::max(std::sqrt(glm::distance(c, d)), 1e-6f);
    const vec3 m1 = (b - a) / t1 - (c - a) / (t1 + dt) + (c - b) / dt;
    const vec3 m2 = (c - b) / dt - (d - b) / (dt + dd) + (d - c) / dd;
    c1 = b + m1 * (dt / 3.0f);
    c2 = c - m2 * (dt / 3.0f);
}

bool customSpan(const std::vector<TubePoint>& p, size_t i) { return p[i].handles || p[i + 1].handles; }

// The control points of span i as drawn: a dragged handle where there is one.
void spanControls(const std::vector<TubePoint>& p, bool closed, size_t i, vec3& c1, vec3& c2) {
    autoControls(p, closed, i, c1, c2);
    if (p[i].handles) c1 = p[i].position + p[i].hout;
    if (p[i + 1].handles) c2 = p[i + 1].position + p[i + 1].hin;
}

vec3 bezier(const vec3& a, const vec3& b, const vec3& c, const vec3& d, float t) {
    const float u = 1.0f - t;
    return u * u * u * a + 3.0f * u * u * t * b + 3.0f * u * t * t * c + t * t * t * d;
}

// The two handle lengths that bring a Bezier span closest to the old line between samples `from` and `to`, with its
// directions at the ends held (least squares; each sample's place on the span is refined a few times).
std::pair<float, float> fitHandles(const std::vector<TubeSample>& line, const std::vector<double>& at, size_t from, size_t to,
                                   const vec3& p0, const vec3& t0, const vec3& p3, const vec3& t1) {
    const double arc = at[to] - at[from];
    double a = arc / 3.0, b = arc / 3.0;
    if (to < from + 3 || !(arc > 0.0)) return {float(a), float(b)};
    std::vector<float> u(to - from + 1);
    for (size_t j = from; j <= to; ++j) u[j - from] = float((at[j] - at[from]) / arc);
    for (int pass = 0; pass < 8; ++pass) {
        double c11 = 0, c12 = 0, c22 = 0, x1 = 0, x2 = 0;
        for (size_t j = from; j <= to; ++j) {
            const float t = u[j - from], s = 1.0f - t;
            const vec3 a1 = t0 * (3.0f * s * s * t), a2 = -t1 * (3.0f * s * t * t);
            const vec3 r = line[j].position - bezier(p0, p0, p3, p3, t);
            c11 += glm::dot(a1, a1), c12 += glm::dot(a1, a2), c22 += glm::dot(a2, a2);
            x1 += glm::dot(a1, r), x2 += glm::dot(a2, r);
        }
        const double det = c11 * c22 - c12 * c12;
        if (!(std::abs(det) > 1e-12 * std::max(c11 * c22, 1e-30))) break;
        const double na = (x1 * c22 - x2 * c12) / det, nb = (c11 * x2 - c12 * x1) / det;
        if (!(na > 0.0 && nb > 0.0 && na < arc && nb < arc)) break;
        a = na, b = nb;
        const vec3 c1 = p0 + t0 * float(a), c2 = p3 - t1 * float(b);
        for (size_t j = from + 1; j < to; ++j) { // (one Newton step towards the nearest place on the span)
            const float t = u[j - from], s = 1.0f - t;
            const vec3 d = bezier(p0, c1, c2, p3, t) - line[j].position;
            const vec3 d1 = 3.0f * (s * s * (c1 - p0) + 2.0f * s * t * (c2 - c1) + t * t * (p3 - c2));
            const vec3 d2 = 6.0f * (s * (c2 - 2.0f * c1 + p0) + t * (p3 - 2.0f * c2 + c1));
            const float below = glm::dot(d1, d1) + glm::dot(d, d2);
            if (std::abs(below) > 1e-12f) u[j - from] = std::clamp(t - glm::dot(d, d1) / below, 0.0f, 1.0f);
        }
    }
    return {float(a), float(b)};
}

} // namespace

static vec3 spanAt(const std::vector<TubePoint>& p, bool closed, size_t i, float f) {
    if (customSpan(p, i)) {
        vec3 c1, c2;
        spanControls(p, closed, i, c1, c2);
        return bezier(p[i].position, c1, c2, p[i + 1].position, f);
    }
    TubePoint na, nd;
    spanNeighbours(p, closed, i, na, nd);
    const vec3 a = na.position, b = p[i].position, c = p[i + 1].position, d = nd.position;
    const float t1 = std::max(std::sqrt(glm::distance(a, b)), 1e-6f);
    const float t2 = t1 + std::max(std::sqrt(glm::distance(b, c)), 1e-6f);
    const float t3 = t2 + std::max(std::sqrt(glm::distance(c, d)), 1e-6f);
    return catmullRom(a, b, c, d, 0.0f, t1, t2, t3, t1 + (t2 - t1) * f);
}

bool tubeHandles(const std::vector<TubePoint>& p, int i, vec3& in, vec3& out) {
    in = out = vec3(0.0f);
    const int n = int(p.size());
    if (i < 0 || i >= n) return false;
    const bool closed = closedPoints(p);
    const int before = i > 0 ? i - 1 : (closed ? n - 2 : -1); // (the span before: across the join on a loop)
    const int after = i + 1 < n ? i : (closed ? 0 : -1);
    // (on a loop the first and last point are one place, so each span's end is measured from its own point)
    vec3 c1, c2;
    if (before >= 0) {
        spanControls(p, closed, size_t(before), c1, c2);
        in = c2 - p[size_t(before) + 1].position;
    }
    if (after >= 0) {
        spanControls(p, closed, size_t(after), c1, c2);
        out = c1 - p[size_t(after)].position;
    }
    return true;
}

bool tubeSetHandle(std::vector<TubePoint>& p, int i, bool outSide, const vec3& to) {
    const int n = int(p.size());
    if (i < 0 || i >= n || n < 2) return false;
    const bool closed = closedPoints(p);
    if (!closed && (outSide ? i == n - 1 : i == 0)) return false;
    const bool join = closed && (i == 0 || i == n - 1); // (both places of a loop's join take the handles)
    vec3 in, out;
    tubeHandles(p, i, in, out);
    vec3& moved = outSide ? out : in;
    vec3& opposite = outSide ? in : out;
    moved = to;
    const bool sharp = !join && p[size_t(i)].sharp;
    if (const float len = glm::length(to); !sharp && len > 1e-12f) opposite = -to / len * glm::length(opposite);
    for (const int k : {i, join ? n - 1 - i : i}) {
        TubePoint& q = p[size_t(k)];
        q.handles = true;
        q.hin = in;
        q.hout = out;
    }
    return true;
}

void tubeAutoHandles(std::vector<TubePoint>& p, const std::vector<int>& indices) {
    const int n = int(p.size());
    const bool closed = closedPoints(p);
    for (const int i : indices) {
        if (i < 0 || i >= n) continue;
        for (const int k : {i, closed && (i == 0 || i == n - 1) ? n - 1 - i : i}) {
            p[size_t(k)].handles = false;
            p[size_t(k)].hin = p[size_t(k)].hout = vec3(0.0f);
        }
    }
}

std::vector<TubePoint> tubeResample(const std::vector<TubePoint>& points, size_t count, bool straight) {
    count = std::clamp<size_t>(count, 2, kTubeMaxPoints);
    TubeShape shape;
    shape.points = points;
    shape.straight = straight;
    double length = 0.0;
    for (size_t i = 1; i < points.size(); ++i) length += glm::distance(points[i - 1].position, points[i].position);
    if (points.size() < 2 || !(length > 0.0)) return {};
    // Along the smooth curve, densely: the points then lie on it (not on the corners between the old points).
    const float edge = float(length / double(std::max<size_t>(8 * std::max(count, points.size()), 64)));
    const std::vector<TubeSample> line = tubeCenterline(shape, edge);
    if (line.size() < 2) return {};
    std::vector<double> at(line.size(), 0.0);
    for (size_t i = 1; i < line.size(); ++i) at[i] = at[i - 1] + glm::distance(line[i - 1].position, line[i].position);
    std::vector<TubePoint> out;
    size_t seg = 0;
    for (size_t k = 0; k < count; ++k) {
        const double d = at.back() * double(k) / double(count - 1);
        while (seg + 2 < line.size() && at[seg + 1] < d) ++seg;
        const double span = at[seg + 1] - at[seg];
        const float t = span > 1e-20 ? float(std::clamp((d - at[seg]) / span, 0.0, 1.0)) : 0.0f;
        out.push_back({glm::mix(line[seg].position, line[seg + 1].position, t), glm::mix(line[seg].radius, line[seg + 1].radius, t)});
    }
    out.front() = points.front(); // the ends stay exactly where they were
    out.back() = points.back();
    // Sharp points stay corners: each goes to the new point nearest it along the line (the count is still exact).
    std::vector<char> taken(out.size(), 0);
    for (size_t i = 1; i + 1 < points.size(); ++i) {
        if (!points[i].sharp || count < 3) continue;
        size_t nearest = 0;
        float best = std::numeric_limits<float>::infinity();
        for (size_t k = 0; k < line.size(); ++k)
            if (const float d = glm::distance(line[k].position, points[i].position); d < best) best = d, nearest = k;
        const double d = at[nearest] / std::max(at.back(), 1e-30) * double(count - 1);
        size_t k = size_t(std::clamp(std::llround(d), 1ll, (long long)(count) - 2));
        for (size_t step = 0; step < count && taken[k]; ++step) { // (the nearest free one)
            const size_t up = k + 1, down = k - 1;
            if (up + 1 < count && !taken[up]) k = up;
            else if (down >= 1 && !taken[down]) k = down;
            else break;
        }
        if (taken[k]) continue;
        taken[k] = 1;
        out[k] = points[i];
    }
    // Shape: with the points' own tangents when they stay on the old line, else with handles taken along it.
    const bool custom = std::any_of(points.begin(), points.end(), [](const TubePoint& p) { return p.handles; });
    std::vector<TubePoint> plain = out;
    for (TubePoint& p : plain) p.handles = false, p.hin = p.hout = vec3(0.0f);
    if (straight) return plain;
    const auto drift = [&](const std::vector<TubePoint>& pts) {
        TubeShape s;
        s.points = pts;
        const std::vector<TubeSample> got = tubeCenterline(s, edge);
        // Both run the same way, so with many points each old sample looks only near the same fraction of the length
        // (all pairs took seconds at 2000 points).
        std::vector<double> run(got.size(), 0.0);
        for (size_t j = 1; j < got.size(); ++j) run[j] = run[j - 1] + double(glm::distance(got[j - 1].position, got[j].position));
        const double window = count > 64 ? 0.05 : 1.0;
        size_t first = 0;
        float worst = 0.0f;
        for (size_t i = 0; i < line.size(); ++i) {
            const TubeSample& a = line[i];
            const double f = at[i] / std::max(at.back(), 1e-30);
            while (first + 2 < got.size() && run[first + 1] < (f - window) * run.back()) ++first;
            float best = std::numeric_limits<float>::infinity();
            for (size_t j = first; j + 1 < got.size() && run[j] <= (f + window) * run.back(); ++j) {
                const vec3 o = got[j].position, d = got[j + 1].position - o;
                const float l2 = glm::dot(d, d);
                const float u = l2 > 0.0f ? std::clamp(glm::dot(a.position - o, d) / l2, 0.0f, 1.0f) : 0.0f;
                best = std::min(best, glm::distance(a.position, o + u * d));
            }
            worst = std::max(worst, best);
        }
        return worst;
    };
    const float plainDrift = custom ? 0.0f : drift(plain); // (a dragged curve always takes the fitted handles)
    if (!custom && plainDrift <= kTubeResampleDrift * float(at.back())) return plain;
    // Each new point's place along the old line (a corner's is where the old line passes it).
    std::vector<size_t> where(count, 0);
    for (size_t k = 0; k < count; ++k) {
        float best = std::numeric_limits<float>::infinity();
        for (size_t j = k ? where[k - 1] : 0; j < line.size(); ++j) {
            const float d = glm::distance(line[j].position, out[k].position);
            if (d < best) best = d, where[k] = j;
            if (at[j] > at.back() * double(k + 1) / double(count - 1)) break;
        }
    }
    where.back() = line.size() - 1;
    const auto direction = [&](size_t from, size_t to) {
        const vec3 d = line[to].position - line[from].position;
        return glm::length(d) > 1e-12f ? glm::normalize(d) : vec3(0.0f);
    };
    std::vector<vec3> leave(count, vec3(0.0f)), arrive(count, vec3(0.0f)); // unit directions of travel
    for (size_t k = 0; k < count; ++k) {
        const size_t j = where[k];
        const bool corner = taken[k] != 0;
        // (a corner leaves in another direction than it arrives: each side's own; elsewhere one tangent)
        arrive[k] = corner ? direction(j > 0 ? j - 1 : 0, j) : line[j].tangent;
        leave[k] = corner ? direction(j, std::min(j + 1, line.size() - 1)) : line[j].tangent;
        out[k].handles = true;
        out[k].hin = out[k].hout = vec3(0.0f);
    }
    for (size_t k = 0; k + 1 < count; ++k) {
        const auto [a, b] = fitHandles(line, at, where[k], where[k + 1], out[k].position, leave[k], out[k + 1].position, arrive[k + 1]);
        out[k].hout = leave[k] * a;
        out[k + 1].hin = -arrive[k + 1] * b;
    }
    return custom || drift(out) < plainDrift ? out : plain;
}

std::vector<TubePoint> tubeFit(const std::vector<TubePoint>& points, bool straight, float tolerance) {
    const std::vector<TubePoint> p = distinctPoints(points);
    const size_t n = p.size();
    if (n < 3 || !(tolerance > 0.0f) || !std::isfinite(tolerance)) return p;
    // The line to stay near: the points, and the middle of each span of the line now (straight or smooth).
    std::vector<vec3> target(2 * n - 1);
    {
        const bool closed = closedPoints(p);
        for (size_t i = 0; i < n; ++i) target[2 * i] = p[i].position;
        for (size_t i = 0; i + 1 < n; ++i)
            target[2 * i + 1] = straight ? 0.5f * (p[i].position + p[i + 1].position)
                                         : spanAt(p, closed, i, 0.5f);
    }
    // Kept points (indices into p): the ends, and for a loop the point halfway round, so it stays a loop.
    std::vector<size_t> keep{0, n - 1};
    if (closedPoints(p)) keep.insert(keep.begin() + 1, n / 2);
    for (size_t i = 1; i + 1 < n; ++i) // (a corner is a corner: it stays)
        if (p[i].sharp) keep.push_back(i);
    std::sort(keep.begin(), keep.end());
    keep.erase(std::unique(keep.begin(), keep.end()), keep.end());
    constexpr int kSteps = 24; // samples per span of the fitted curve
    for (;;) {
        std::vector<TubePoint> k;
        for (size_t i : keep) {
            k.push_back(p[i]);
            k.back().handles = false, k.back().hin = k.back().hout = vec3(0.0f); // (a fitted curve has its own tangents)
        }
        const bool closed = closedPoints(k);
        // Per kept span: the target sample farthest from the fitted span (the fitted points lie on it exactly).
        float worst = 0.0f;
        size_t insertAt = 0, insertPoint = 0;
        for (size_t j = 0; j + 1 < keep.size(); ++j) {
            std::vector<vec3> fitted(kSteps + 1);
            for (int s = 0; s <= kSteps; ++s) fitted[size_t(s)] = spanAt(k, closed, j, float(s) / float(kSteps));
            for (size_t t = 2 * keep[j] + 1; t < 2 * keep[j + 1]; ++t) {
                float d = std::numeric_limits<float>::infinity();
                for (int s = 0; s < kSteps; ++s) {
                    const vec3 a = fitted[size_t(s)], ab = fitted[size_t(s) + 1] - a;
                    const float l2 = glm::dot(ab, ab);
                    const float u = l2 > 0.0f ? std::clamp(glm::dot(target[t] - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
                    d = std::min(d, glm::distance(target[t], a + u * ab));
                }
                if (d > worst) {
                    // A point between the kept ones: the target point itself, or the nearer end of its span.
                    const size_t at = t % 2 == 0 ? t / 2 : (t / 2 == keep[j] ? t / 2 + 1 : t / 2);
                    if (at > keep[j] && at < keep[j + 1]) worst = d, insertAt = j + 1, insertPoint = at;
                }
            }
        }
        if (worst <= tolerance || insertAt == 0) return k;
        keep.insert(keep.begin() + long(insertAt), insertPoint);
    }
}

std::vector<TubePoint> tubeSimplify(const std::vector<TubePoint>& points, float keep, float tolerance) {
    std::vector<TubePoint> p = points;
    const size_t target = std::max<size_t>(2, size_t(std::lround(double(points.size()) * std::clamp(keep, 0.0f, 1.0f))));
    if (p.size() <= target) return p;
    std::vector<size_t> prev(p.size()), next(p.size());
    for (size_t i = 0; i < p.size(); ++i) prev[i] = i - 1, next[i] = i + 1;
    std::vector<char> gone(p.size(), 0);
    // What taking point i out changes: its distance from its neighbours' chord, and its radius from theirs.
    auto cost = [&](size_t i) {
        const TubePoint &a = p[prev[i]], &b = p[next[i]], &c = p[i];
        const vec3 ab = b.position - a.position;
        const float len2 = glm::dot(ab, ab);
        const float t = len2 > 0.0f ? std::clamp(glm::dot(c.position - a.position, ab) / len2, 0.0f, 1.0f) : 0.0f;
        const float off = glm::distance(c.position, a.position + t * ab);
        const float dr = std::abs(c.radius - glm::mix(a.radius, b.radius, t));
        return (off + dr) / std::max(c.radius, 1e-12f);
    };
    std::vector<float> costs(p.size(), 0.0f);
    for (size_t i = 1; i + 1 < p.size(); ++i) costs[i] = cost(i);
    size_t left = p.size();
    while (left > target) {
        size_t best = 0;
        for (size_t i = 1; i + 1 < p.size(); ++i)
            if (!gone[i] && !p[i].sharp && (best == 0 || costs[i] < costs[best])) best = i; // (corners stay)
        if (best == 0 || (tolerance > 0.0f && costs[best] > tolerance)) break;
        gone[best] = 1;
        --left;
        next[prev[best]] = next[best];
        prev[next[best]] = prev[best];
        if (prev[best] > 0) costs[prev[best]] = cost(prev[best]);
        if (next[best] + 1 < p.size()) costs[next[best]] = cost(next[best]);
    }
    std::vector<TubePoint> out;
    out.reserve(left);
    for (size_t i = 0; i < p.size(); ++i) {
        if (gone[i]) continue;
        out.push_back(p[i]);
        // (dragged handles reached the old neighbours: with one of those gone the point takes the curve's own again)
        if ((i > 0 && gone[i - 1]) || (i + 1 < p.size() && gone[i + 1])) out.back().handles = false, out.back().hin = out.back().hout = vec3(0.0f);
    }
    return out;
}

std::vector<TubeSample> tubeCenterline(const TubeShape& shape, float edge) {
    const std::vector<TubePoint> p = distinctPoints(shape.points);
    if (p.empty()) return {};
    if (p.size() == 1) return {{p[0].position, p[0].radius, vec3(0, 0, 1)}};
    edge = std::max(edge, 1e-6f);
    double length = 0.0;
    for (size_t i = 1; i < p.size(); ++i) length += glm::distance(p[i - 1].position, p[i].position);
    if (length / edge > double(kMaxRings)) edge = float(length / double(kMaxRings));

    // Dense samples along each span (centripetal knots; phantom ends mirror the neighbours, or wrap round a closed curve).
    const size_t n = p.size();
    const bool closed = closedPoints(p);
    std::vector<vec3> dp;
    std::vector<float> dr;
    std::vector<size_t> spanStart(n, 0); // where each control point's own sample is in dp
    for (size_t i = 0; i + 1 < n; ++i) {
        spanStart[i] = dp.size();
        TubePoint a, d;
        spanNeighbours(p, closed, i, a, d);
        const TubePoint b = p[i], c = p[i + 1];
        const float t0 = 0.0f;
        const float t1 = t0 + std::max(std::sqrt(glm::distance(a.position, b.position)), 1e-6f);
        const float t2 = t1 + std::max(std::sqrt(glm::distance(b.position, c.position)), 1e-6f);
        const float t3 = t2 + std::max(std::sqrt(glm::distance(c.position, d.position)), 1e-6f);
        const bool dragged = !shape.straight && customSpan(p, i);
        vec3 c1(0.0f), c2(0.0f);
        if (dragged) spanControls(p, closed, i, c1, c2);
        const float chord = dragged ? glm::distance(b.position, c1) + glm::distance(c1, c2) + glm::distance(c2, c.position)
                                    : glm::distance(b.position, c.position);
        const int m = std::clamp(int(std::ceil(chord / (0.25f * edge))), dragged ? 16 : 2, 512);
        const float lo = std::min(b.radius, c.radius), hi = std::max(b.radius, c.radius);
        for (int k = 0; k < m; ++k) {
            const float f = float(k) / float(m);
            if (shape.straight) { // a polyline: straight from b to c, the radius blended along it
                dp.push_back(glm::mix(b.position, c.position, f));
                dr.push_back(glm::mix(b.radius, c.radius, f));
                continue;
            }
            const float t = t1 + (t2 - t1) * f;
            dp.push_back(dragged ? bezier(b.position, c1, c2, c.position, f)
                                 : catmullRom(a.position, b.position, c.position, d.position, t0, t1, t2, t3, t));
            dr.push_back(std::clamp(catmullRom(a.radius, b.radius, c.radius, d.radius, t0, t1, t2, t3, t), lo, hi));
        }
    }
    spanStart[n - 1] = dp.size();
    dp.push_back(p.back().position);
    dr.push_back(p.back().radius);

    std::vector<vec3> dt(dp.size());
    for (size_t i = 0; i < dp.size(); ++i) {
        const vec3 d = dp[std::min(i + 1, dp.size() - 1)] - dp[i > 0 ? i - 1 : 0];
        dt[i] = glm::length(d) > 1e-12f ? glm::normalize(d) : (i > 0 ? dt[i - 1] : vec3(0, 0, 1));
    }
    if (closed && !shape.straight && !p.front().sharp && !p.back().sharp && dp.size() > 2) { // one tangent across the join
        const vec3 d = dp[1] - dp[dp.size() - 2];
        if (glm::length(d) > 1e-12f) dt.front() = dt.back() = glm::normalize(d);
    }
    // Rings: an edge length apart, closer where the curve turns. A polyline gets a ring on every corner (its tangent
    // halfway between the two spans: a mitre), whatever the spacing.
    // A sharp point's ring is the mitre of its two spans: the tangent is the bisector, and the ring is stretched across the
    // bend by 1 / cos(half the turn) so the tube keeps its width round the corner (no pinch).
    std::vector<char> corner(dp.size(), 0);
    std::vector<float> miter(dp.size(), 1.0f);
    std::vector<vec3> miterDir(dp.size(), vec3(0.0f));
    for (size_t i = 1; i + 1 < n; ++i) {
        const size_t at = spanStart[i];
        if (at == 0 || at + 1 >= dp.size()) continue;
        if (shape.straight) corner[at] = 1;
        if (!p[i].sharp) continue;
        corner[at] = 1;
        const vec3 in = dp[at] - dp[at - 1], outv = dp[at + 1] - dp[at];
        if (!(glm::length(in) > 1e-12f) || !(glm::length(outv) > 1e-12f)) continue;
        const vec3 u = glm::normalize(in), v = glm::normalize(outv), sum = u + v;
        if (glm::length(sum) < 1e-4f) continue; // (a hairpin has no mitre)
        dt[at] = glm::normalize(sum);
        const vec3 across = v - u;
        if (glm::length(across) < 1e-6f) continue; // (no turn)
        miter[at] = 1.0f / std::max(glm::dot(u, dt[at]), kMiterLeast);
        miterDir[at] = glm::normalize(across);
    }
    std::vector<TubeSample> out{{dp[0], dr[0], dt[0]}};
    float acc = 0.0f;
    vec3 last = dt[0];
    const float cosTurn = std::cos(kTurnPerRing);
    for (size_t i = 1; i + 1 < dp.size(); ++i) {
        acc += glm::distance(dp[i - 1], dp[i]);
        if (acc >= edge || corner[i] || glm::dot(dt[i], last) < cosTurn) {
            out.push_back({dp[i], dr[i], dt[i], miter[i], miterDir[i]});
            acc = 0.0f;
            last = dt[i];
        }
    }
    acc += glm::distance(dp[dp.size() - 2], dp.back());
    if (out.size() > 1 && acc < 0.3f * edge) out.back() = {dp.back(), dr.back(), dt.back()};
    else out.push_back({dp.back(), dr.back(), dt.back()});
    return out;
}

std::vector<vec3> tubeFrames(const std::vector<TubeSample>& line, const vec3& up) {
    // Rotation-minimizing frames by double reflection (Wang, Juttler, Zheng and Liu 2008).
    std::vector<vec3> normals(line.size());
    if (line.empty()) return normals;
    const vec3 t0 = line[0].tangent, u = up - t0 * glm::dot(up, t0);
    normals[0] = glm::length(u) > 1e-3f * glm::length(up) && glm::length(up) > 0.0f ? glm::normalize(u) : perpendicular(t0);
    for (size_t i = 0; i + 1 < line.size(); ++i) {
        const vec3 v1 = line[i + 1].position - line[i].position;
        const float c1 = glm::dot(v1, v1);
        vec3 r = normals[i];
        if (c1 > 1e-20f) {
            const vec3 rl = r - (2.0f / c1) * glm::dot(v1, r) * v1;
            const vec3 tl = line[i].tangent - (2.0f / c1) * glm::dot(v1, line[i].tangent) * v1;
            const vec3 v2 = line[i + 1].tangent - tl;
            const float c2 = glm::dot(v2, v2);
            r = c2 > 1e-20f ? rl - (2.0f / c2) * glm::dot(v2, rl) * v2 : rl;
        }
        const vec3 t = line[i + 1].tangent;
        r -= t * glm::dot(r, t);
        normals[i + 1] = glm::length(r) > 1e-12f ? glm::normalize(r) : perpendicular(t);
    }
    return normals;
}

TubeShape tubeMirrored(const TubeShape& shape) {
    TubeShape m = shape;
    for (TubePoint& p : m.points) p.position.x = -p.position.x, p.hin.x = -p.hin.x, p.hout.x = -p.hout.x;
    m.up.x = -m.up.x;
    m.roll = -m.roll;
    m.twist = -m.twist;
    m.spin = -m.spin;
    m.twistEnd = -m.twistEnd;
    m.spinEnd = -m.spinEnd;
    for (TubePoint& p : m.points) p.twist = -p.twist, p.spin = -p.spin;
    return m;
}

// What a Curve Part shows: its line as a thin round wire (the real radii wait in the points for Tube from curve).
static TubeShape curveWire(TubeShape w) {
    w.curve = false;
    w.profile = Profile::Round;
    w.roll = w.twist = w.spin = w.taperStart = w.taperEnd = 0.0f;
    w.along = TubeShape::Along::Whole;
    w.subdiv = 0;
    w.flatCaps = false;
    for (TubePoint& p : w.points) p.radius *= kCurveWire;
    return w;
}

Mesh tubeSweep(const TubeShape& shape_, bool uniform, float edge, size_t budget) {
    if (!tubeValidate(shape_).empty()) return {};
    const TubeShape shape = shape_.curve ? curveWire(shape_) : shape_;
    if (!(edge > 0.0f)) edge = tubeEdgeLength(shape_); // (a curve's wire is swept at its tube's edge length)
    float xmax = 0.0f, rmax = 0.0f;
    for (const TubePoint& p : shape.points) {
        xmax = std::max(xmax, std::abs(p.position.x));
        rmax = std::max(rmax, p.radius);
    }
    // Over budget: sweep again with longer edges (about the square root of the excess: triangles go as 1/edge^2).
    const float edge0 = edge;
    for (int attempt = 0; attempt < 12; ++attempt) {
        Builder b;
        b.budget = budget;
        b.coarsen = edge / edge0;
        b.sweep(shape, uniform, edge, 0);
        if (shape.mirrorX && !b.overflow && xmax > 1e-4f * rmax) // (not on the plane)
            b.sweep(tubeMirrored(shape), uniform, edge, kTubeEndCapGroup, -1.0f);
        if (!b.overflow) return b.finish();
        const float excess = float(b.planned) / float(std::max<size_t>(budget, 1));
        edge *= std::max(1.25f, 1.1f * (attempt < 3 ? std::sqrt(excess) : excess)); // (a runaway tube: straight to the size)
    }
    return {};
}

void tubeSetAlong(TubeShape& s, TubeShape::Along along) {
    using Along = TubeShape::Along;
    if (s.along == along) return;
    if (s.along == Along::Points && !s.points.empty()) { // to the ends first: the first and last points' values
        const TubePoint &a = s.points.front(), &b = s.points.back();
        s.twist = a.twist, s.twistEnd = b.twist, s.spinEnd = b.spin;
        s.spin = a.spin;
        s.spreadEnd = b.spread < 0.0f ? s.spread : b.spread;
        if (a.spread >= 0.0f) s.spread = a.spread;
        s.along = Along::Ends;
        if (along == Along::Ends) return;
    }
    if (along == Along::Whole) { // one value: the whole turn from the start to the end, the start's spin and spread
        s.twist = s.twistEnd - s.twist;
        s.along = along;
        return;
    }
    if (s.along == Along::Whole) { // the same look: no turn at the start, all of it at the end
        s.twistEnd = s.twist, s.spinEnd = s.spin, s.spreadEnd = s.spread;
        s.twist = 0.0f;
        s.along = Along::Ends;
    }
    if (along == Along::Points) {
        float length = 0.0f;
        std::vector<float> at(s.points.size(), 0.0f);
        for (size_t i = 1; i < s.points.size(); ++i) at[i] = length += glm::distance(s.points[i - 1].position, s.points[i].position);
        for (size_t i = 0; i < s.points.size(); ++i) {
            const float f = length > 0.0f ? at[i] / length : 0.0f;
            s.points[i].twist = glm::mix(s.twist, s.twistEnd, f);
            s.points[i].spin = glm::mix(s.spin, s.spinEnd, f);
            s.points[i].spread = glm::mix(s.spread, s.spreadEnd, f);
        }
        s.along = Along::Points;
    }
}

Mesh tubeBakeQuads(const TubeShape& shape_, int rings, int segments) {
    if (!tubeValidate(shape_).empty() || shape_.curve) return {};
    rings = std::clamp(rings, kTubeQuadRingsMin, kTubeQuadRingsMax);
    segments = std::clamp(segments, kTubeQuadSegmentsMin, kTubeQuadSegmentsMax);
    if (closedPoints(distinctPoints(shape_.points))) rings = std::max(rings, 3); // (a loop of fewer bands folds on itself)
    float xmax = 0.0f, rmax = 0.0f;
    for (const TubePoint& p : shape_.points) xmax = std::max(xmax, std::abs(p.position.x)), rmax = std::max(rmax, p.radius);
    Builder b;
    if (!b.lowPoly(shape_, rings, segments, 0)) return {};
    if (shape_.mirrorX && xmax > 1e-4f * rmax && !b.lowPoly(tubeMirrored(shape_), rings, segments, uint32_t(rings))) return {};
    return b.finish();
}

Mesh tubeMesh(const TubeShape& shape, size_t maxTriangles) {
    float edge = tubeEdgeLength(shape);
    if (maxTriangles > 0 && !shape.points.empty()) { // estimate: 2 triangles per side per ring
        float length = 0.0f, rmax = 0.0f;
        for (size_t i = 0; i < shape.points.size(); ++i) {
            rmax = std::max(rmax, shape.points[i].radius);
            if (i) length += glm::distance(shape.points[i - 1].position, shape.points[i].position);
        }
        const double sides = std::clamp(2.0 * kPi * rmax / edge, 6.0, double(kMaxSides));
        const double est = 2.0 * sides * (length / edge + 2.0 * kPi * rmax / edge) * (shape.mirrorX ? 2.0 : 1.0);
        if (est > double(maxTriangles)) edge *= float(std::sqrt(est / double(maxTriangles)));
    }
    Mesh m = tubeSweep(shape, false, edge);
    if (m.triangleCount() > 0) m.tube = shape;
    return m;
}

namespace {

// One tube (no mirror copy) carved out of `target`.
bool carveOne(const Mesh& target, const glm::mat4& placement, const TubeShape& shape, Mesh& out, std::string& error) {
    if (const std::string err = tubeValidate(shape); !err.empty()) {
        error = "Tube: " + err;
        return false;
    }
    if (shape.curve) {
        error = "Tube: a curve is only a guide line; make it a tube (tube_from_curve) to subtract";
        return false;
    }
    if (target.multires || target.micro || !target.layers.empty() || !target.forgespheres.empty()) {
        error = "Tube: the active Part has subdivision levels, a micro level, sculpt layers or Forge Spheres; draw the tube as a new Part";
        return false;
    }
    if (target.triangleCount() == 0) {
        error = "Tube: the active Part has no faces to carve";
        return false;
    }
    if (target.triangleCount() > kTubeSubtractMaxTriangles) {
        const auto millions = [](size_t n) { char t[32]; std::snprintf(t, sizeof t, "%.2f", double(n) / 1e6); return std::string(t); };
        error = "Tube Subtract can't cut here: this Part has " + millions(target.triangleCount()) + " million triangles, more than the " +
                millions(kTubeSubtractMaxTriangles) + " million it carves without stalling the window. Draw the tube as a new Part and use the Parts list's Subtract, or reduce the Part first";
        return false;
    }
    // The tube in the Part's own space (the Part may be moved, turned or scaled in the scene).
    TubeShape local = shape;
    if (placement != glm::mat4(1.0f)) {
        const glm::mat4 inv = glm::inverse(placement);
        const float scale = std::cbrt(std::abs(glm::determinant(glm::mat3(inv))));
        for (TubePoint& p : local.points) {
            p.position = glm::vec3(inv * glm::vec4(p.position, 1.0f));
            p.radius *= scale;
            p.hin = glm::mat3(inv) * p.hin;
            p.hout = glm::mat3(inv) * p.hout;
        }
        local.up = glm::vec3(inv * glm::vec4(local.up, 0.0f));
        if (glm::length(local.up) > 0.0f) local.up = glm::normalize(local.up);
    }
    const float own = averageEdge(target), r = averageRadius(local);
    const float edge = local.edge > 0.0f ? local.edge
                                         : std::clamp(own > 0.0f ? own : tubeEdgeLength(local), 2.0f * kPi * r / 48.0f,
                                                      2.0f * kPi * r / 8.0f);
    Mesh tube = tubeSweep(local, true, edge);
    if (tube.triangleCount() == 0) {
        error = "Tube: nothing to sweep";
        return false;
    }
    Mesh a;
    a.positions = target.positions;
    a.triangles = target.triangles;
    a.facegroups = target.facegroups;
    a.colors = target.colors;
    a.uvs = target.uvs;
    uint32_t top = 0;
    for (uint32_t g : a.facegroups) top = std::max(top, g);
    tube.facegroups.assign(tube.triangleCount(), a.facegroups.empty() ? 1u : top + 1); // what the cut leaves: its own group
    if (a.facegroups.empty()) a.facegroups.assign(a.triangleCount(), 0u);
    // Exact only: the voxel fallback would remesh the whole Part (flat facets, every triangle lost) from one stroke.
    BooleanOptions options;
    options.voxelFallback = false;
    std::string why;
    if (!booleanExact(a, tube, BooleanOp::Subtract, out, why, options)) {
        if (why.find("isn't closed") != std::string::npos)
            why = "this Part isn't closed (it has open borders or edges shared by more than two faces)";
        else if (why.find("runs through itself") != std::string::npos)
            why = "the tube crosses itself, or the Part does, where they meet";
        else if (why.rfind("Boolean: ", 0) == 0)
            why.erase(0, 9);
        error = "Tube Subtract can't cut here: " + why + ". It needs a closed Part and a stroke that doesn't cross itself (close the Part's holes first, or draw the tube as a new Part)";
        return false;
    }
    return true;
}

} // namespace

bool tubeCarveMesh(const Mesh& target, const glm::mat4& placement, const TubeShape& shape, Mesh& out, std::string& error) {
    if (!shape.mirrorX) return carveOne(target, placement, shape, out, error);
    // Symmetry X: the two copies cross at x = 0 (one mesh of them would run through itself), so each is carved in turn.
    TubeShape first = shape;
    first.mirrorX = false;
    float xmax = 0.0f, rmax = 0.0f; // (a tube on the plane has no mirror copy, as in tubeSweep)
    for (const TubePoint& p : first.points) {
        xmax = std::max(xmax, std::abs(p.position.x));
        rmax = std::max(rmax, p.radius);
    }
    if (!(xmax > 1e-4f * rmax)) return carveOne(target, placement, first, out, error);
    Mesh half;
    return carveOne(target, placement, first, half, error) && carveOne(half, placement, tubeMirrored(first), out, error);
}

CommandResult tubeSubtract(Document& doc, const TubeShape& shape, int* edited) {
    Mesh out;
    std::string error;
    const bool wasTube = !doc.mesh.tube.empty();
    if (!tubeCarveMesh(doc.mesh, doc.activePartInfo().transform, shape, out, error)) return {false, error};
    const size_t triangles = out.triangleCount();
    out.topologyDirty = true;
    doc.replaceMeshUndoable(std::move(out), "Tube Subtract");
    if (edited) *edited = doc.activePart;
    return {true, "Tube subtracted from \"" + doc.activePartInfo().name + "\": " + std::to_string(triangles) + " triangles" +
                      (wasTube ? " (that Part's own tube is baked now)" : "")};
}

CommandResult tubeCut(Document& doc, int target) {
    const int me = doc.activePart;
    if (doc.mesh.tube.empty()) return {false, "The active Part is not a Tube Part (tube_new makes one; a baked tube is a plain mesh)"};
    if (doc.mesh.tube.curve) return {false, "Tube: a curve is a guide line and cuts nothing; tube_from_curve makes it a tube first"};
    if (doc.mesh.triangleCount() == 0 || !arrange::closedMesh(doc.mesh))
        return {false, "Tube: this tube isn't a closed shape, so it can't be a cutter (change its Shape or Ends)"};
    auto usable = [&](int i) {
        const Part& p = doc.parts[size_t(i)];
        const Mesh& m = doc.partMesh(i);
        return i != me && p.visible && m.triangleCount() > 0 && m.tube.empty() && m.forgespheres.empty();
    };
    if (target >= 0 && (target >= doc.partCount() || !usable(target)))
        return {false, "Tube: the Part to cut must be another shown Part with a surface (not a tube or curve)"};
    const AABB cutter = doc.partBounds(me);
    if (target < 0) { // the shown Part the tube reaches most (a Part already in the Boolean first, then the nearer above it)
        double best = 0.0;
        for (int i = 0; i < doc.partCount(); ++i) {
            if (!usable(i)) continue;
            const AABB b = doc.partBounds(i);
            if (!b.valid()) continue;
            const glm::vec3 lo = glm::max(b.min, cutter.min), hi = glm::min(b.max, cutter.max);
            if (hi.x < lo.x || hi.y < lo.y || hi.z < lo.z) continue;
            const glm::vec3 d = glm::max(hi - lo, glm::vec3(1e-6f)); // (a flat overlap still counts)
            double score = double(d.x) * double(d.y) * double(d.z);
            if (doc.parts[size_t(i)].boolean != PartBoolean::None) score *= 4.0;
            if (i < me) score *= 1.5;
            if (score > best) best = score, target = i;
        }
        if (target < 0) return {false, "Tube: the tube doesn't reach any other shown Part; draw it over the Part to cut, or move it there"};
    }
    // The base is the first Part with a Boolean in list order, and a cutter cuts what is above it: the tube goes right below its target.
    int at = me;
    while (at < target && at + 1 < doc.partCount()) doc.movePart(at, 1), ++at;
    while (at > target + 1) doc.movePart(at, -1), --at;
    target = at - 1; // (a Part moved down past the target took its place)
    if (doc.parts[size_t(target)].boolean == PartBoolean::None) doc.parts[size_t(target)].boolean = PartBoolean::Add;
    doc.parts[size_t(at)].boolean = PartBoolean::Subtract;
    doc.modified = true;
    return {true, "\"" + doc.parts[size_t(at)].name + "\" cuts \"" + doc.parts[size_t(target)].name +
                      "\" (Boolean Subtract): edit the tube's points and the cut follows; Make Boolean Mesh keeps the result"};
}

CommandResult tubeAdd(Document& doc, const TubeShape& shape, bool merge, const std::string& name, int* edited, bool select) {
    if (const std::string err = tubeValidate(shape); !err.empty()) return {false, "Tube: " + err};
    if (merge && shape.curve) return {false, "Tube: a curve is only a guide line; make it a tube (tube_from_curve) to merge"};
    if (merge && (doc.mesh.multires || doc.mesh.micro))
        return {false, "Tube: the active Part has subdivision levels or a micro level; draw the tube as a new Part"};
    if (merge && doc.mesh.triangleCount() > 0) {
        const float r = averageRadius(shape);
        const float own = averageEdge(doc.mesh);
        const float edge = shape.edge > 0.0f ? shape.edge
                                             : std::clamp(own > 0.0f ? own : tubeEdgeLength(shape), 2.0f * kPi * r / 48.0f,
                                                          2.0f * kPi * r / 8.0f);
        const Mesh tube = tubeSweep(shape, true, edge);
        if (tube.triangleCount() == 0) return {false, "Tube: nothing to sweep"};
        const bool wasTube = !doc.mesh.tube.empty();
        Mesh merged = mergeMeshes({&doc.mesh, &tube});
        merged.tube = {};
        const size_t added = tube.triangleCount();
        doc.replaceMeshUndoable(std::move(merged), "Tube");
        if (edited) *edited = doc.activePart;
        return {true, "Tube merged into \"" + doc.activePartInfo().name + "\": " + std::to_string(added) + " triangles" +
                          (wasTube ? " (that Part's own tube is baked now)" : "")};
    }
    Mesh m = tubeMesh(shape);
    if (m.triangleCount() == 0) return {false, "Tube: nothing to sweep"};
    const size_t faces = m.triangleCount() - m.quadCount();
    const std::string partName = doc.uniquePartName(name.empty() ? (shape.curve ? "Curve" : "Tube") : name);
    const uint32_t returnTo = doc.activePartInfo().id;
    const int at = doc.addPart(std::move(m), partName, false, doc.activePart + 1);
    UndoRecord r; // undo takes the new Part out again
    r.label = shape.curve ? "Curve" : "Tube";
    r.part = std::make_shared<PartStep>();
    r.part->id = doc.parts[size_t(at)].id;
    r.part->at = at;
    if (select) { // in the new Part's own history, as a Boolean's result is: undo removes it and goes back
        r.part->returnTo = returnTo;
        doc.selectPart(at);
    }
    doc.undo.push(std::move(r));
    doc.modified = true;
    if (edited) *edited = at;
    return {true, std::string("Added ") + (shape.curve ? "Curve" : "Tube") + " Part \"" + partName + "\": " + std::to_string(shape.points.size()) + " points, " +
                      std::to_string(faces) + " faces"};
}

CommandResult curveFromEdges(Document& doc, float radius, bool straight, const std::string& name) {
    const Mesh& m = doc.mesh;
    if (m.triangleCount() == 0) return {false, "Curve from edges: the active Part has no faces"};
    if (subdivCurrentLevel(m) > 0)
        return {false, "Curve from edges: edges are selected on the base level (Level 1): step down with Lower Level first"};
    if (!std::isfinite(radius)) return {false, "Curve from edges: radius must be a number"};
    EdgeSelection& sel = doc.edgeSelection;
    const EdgeTopology& topo = sel.sync(m);
    if (sel.count == 0) return {false, "Curve from edges: no edges selected (Tool > Geometry > Edges, or edge_select)"};
    const std::vector<EdgeChain> chains = edgeChains(topo, sel.selected);
    if (chains.size() > kCurveFromEdgesMax)
        return {false, "Curve from edges: the selection is " + std::to_string(chains.size()) + " separate lines; at most " +
                           std::to_string(kCurveFromEdgesMax) + " (select whole loops, not scattered edges)"};
    const Part& me = doc.activePartInfo();
    auto placed = [&](uint32_t v) { return me.moved() ? vec3(me.transform * glm::vec4(m.positions[v], 1.0f)) : m.positions[v]; };
    if (!(radius > 0.0f)) { // half the selected edges' average length: a tube from it is about as thick as an edge is long
        double sum = 0.0;
        size_t edges = 0;
        for (const EdgeChain& c : chains)
            for (size_t i = 0; i + 1 < c.vertices.size() + c.closed; ++i, ++edges)
                sum += glm::distance(placed(c.vertices[i]), placed(c.vertices[(i + 1) % c.vertices.size()]));
        radius = edges ? float(0.5 * sum / double(edges)) : 0.0f;
        if (!(radius > 0.0f)) return {false, "Curve from edges: the selected edges have no length"};
    }
    std::vector<TubeShape> shapes;
    size_t resampled = 0;
    for (const EdgeChain& c : chains) {
        TubeShape s;
        s.curve = true;
        s.straight = straight;
        for (uint32_t v : c.vertices) s.points.push_back({placed(v), radius});
        if (c.closed) s.points.push_back(s.points.front());
        if (s.points.size() > kTubeMaxPoints) {
            s.points = tubeResample(s.points, kTubeMaxPoints, straight);
            ++resampled;
        }
        if (!tubeValidate(s).empty() || s.points.size() < 2) continue; // (degenerate: edges of no length)
        shapes.push_back(std::move(s));
    }
    if (shapes.empty()) return {false, "Curve from edges: the selected edges have no length"};
    // One line: the curve is made active (its step in its own history, as a drawn curve's: undo removes it and goes
    // back). Several: they stay in this Part's history, one undo (and redo) step together, and this Part stays active.
    UndoBatchScope batch;
    std::string first;
    const bool select = shapes.size() == 1;
    // Longest last: each new Part goes right after the active one, so the longest ends up first.
    for (size_t i = shapes.size(); i-- > 0;) {
        int at = -1;
        const CommandResult r = tubeAdd(doc, shapes[i], false, name.empty() ? "Curve" : name, &at, select);
        if (!r.ok) return r;
        if (i == 0) first = doc.parts[size_t(at)].name;
    }
    const TubeShape& s = shapes.front();
    const bool loop = s.points.size() > 3 && s.points.front().position == s.points.back().position;
    std::string out = shapes.size() == 1 ? "Curve from edges: \"" + first + "\", " + std::to_string(s.points.size()) + " points" + (loop ? " (a loop)" : "")
                                         : "Curve from edges: " + std::to_string(shapes.size()) + " Curve Parts, the longest \"" + first + "\" (" + std::to_string(s.points.size()) + " points)";
    if (resampled) out += "; " + std::to_string(resampled) + " resampled to " + std::to_string(kTubeMaxPoints) + " points";
    return {true, out};
}

namespace {

uint64_t hashBytes(uint64_t h, const void* data, size_t n) {
    const unsigned char* p = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
template <class T> uint64_t hashOf(uint64_t h, const T& v) { return hashBytes(h, &v, sizeof(T)); }
// A mesh by its size and about 64 of its vertices (enough to see a sculpt, a move or a remesh; far cheaper than all of them).
uint64_t hashMesh(uint64_t h, const Mesh& m) {
    h = hashOf(h, m.positions.size());
    h = hashOf(h, m.triangles.size());
    const size_t step = std::max<size_t>(1, m.positions.size() / 64);
    for (size_t i = 0; i < m.positions.size(); i += step) h = hashOf(h, m.positions[i]);
    return h;
}

// The curve in scene space (the Part's own placement applied: points moved, radii by its scale).
TubeShape sceneCurve(const Document& doc, int curvePart) {
    TubeShape shape = doc.partMesh(curvePart).tube;
    const Part& p = doc.parts[size_t(curvePart)];
    if (p.moved()) {
        const float k = glm::length(vec3(p.transform[0]));
        for (TubePoint& pt : shape.points) {
            pt.position = vec3(p.transform * glm::vec4(pt.position, 1.0f));
            pt.radius *= k;
            pt.hin = glm::mat3(p.transform) * pt.hin; // (dragged handles turn and scale with their point)
            pt.hout = glm::mat3(p.transform) * pt.hout;
        }
        if (glm::length(shape.up) > 0.0f) shape.up = glm::normalize(glm::mat3(p.transform) * shape.up); // (0: automatic)
    }
    return shape;
}

// What the copies of a link are laid from: the curve's points, the piece, the settings and, when they stand on the
// surface, the Parts they stand on.
uint64_t repeatInputs(const Document& doc, int curvePart, int sourcePart, const RepeatSpec& spec, int self) {
    uint64_t h = 1469598103934665603ull;
    const TubeShape& t = doc.partMesh(curvePart).tube;
    h = hashOf(h, t.straight);
    h = hashOf(h, t.up);
    h = hashOf(h, t.mirrorX);
    if (t.subdiv > 0) h = hashOf(h, t.subdiv);
    for (const TubePoint& pt : t.points) h = hashOf(hashOf(hashOf(h, pt.position), pt.radius), pt.sharp);
    for (const TubePoint& pt : t.points)
        if (pt.handles) h = hashOf(hashOf(h, pt.hin), pt.hout);
    h = hashOf(h, doc.parts[size_t(curvePart)].transform);
    h = hashMesh(h, doc.partMesh(sourcePart));
    h = hashOf(h, doc.parts[size_t(sourcePart)].transform);
    h = hashOf(h, spec);
    if (spec.surface > 0.0f)
        for (int i = 0; i < doc.partCount(); ++i)
            if (i != curvePart && i != self && doc.parts[size_t(i)].visible) h = hashOf(hashMesh(h, doc.partMesh(i)), doc.parts[size_t(i)].transform);
    return h;
}

struct RepeatResult {
    Mesh mesh;
    size_t copies = 0;
    std::string error;
};

// Whether the curve Part is mirrored across its own x = 0 (symmetry X), and the reflection in scene space if so. A curve on
// the plane has no mirror copy (as in tubeSweep).
bool curveMirror(const Document& doc, int curvePart, glm::mat4& reflect) {
    const TubeShape& t = doc.partMesh(curvePart).tube;
    if (!t.mirrorX) return false;
    float xmax = 0.0f, rmax = 0.0f;
    for (const TubePoint& p : t.points) xmax = std::max(xmax, std::abs(p.position.x)), rmax = std::max(rmax, p.radius);
    if (!(xmax > 1e-4f * rmax)) return false;
    const glm::mat4 T = doc.parts[size_t(curvePart)].transform;
    reflect = T * glm::scale(glm::mat4(1.0f), vec3(-1.0f, 1.0f, 1.0f)) * glm::inverse(T);
    return true;
}

// The copies of `placed` (the piece, in scene space) laid along `curve` (scene space) as one mesh. `skip`: Parts that are
// not the surface the copies stand on (the curve, the piece, the result itself).
// `mirror`: the curve has a mirror copy (symmetry X): every copy is laid again reflected through that plane (a matrix of the
// reflection in scene space), so the mirror curve carries the same copies, mirrored.
RepeatResult layCopies(const Document& doc, const TubeShape& curve, const Mesh& placed, const RepeatSpec& spec, const std::vector<int>& skip,
                       const glm::mat4* mirror = nullptr) {
    RepeatResult res;
    if (placed.triangleCount() == 0) { res.error = "Repeat: that Part is empty"; return res; }
    // The piece: its centre and three sides (longest, middle, shortest) as a right-handed frame.
    vec3 lo(1e30f), hi(-1e30f);
    for (const vec3& p : placed.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    const vec3 centre = 0.5f * (lo + hi), size = hi - lo;
    int order[3] = {0, 1, 2};
    std::sort(order, order + 3, [&](int a, int b) { return size[a] > size[b]; });
    vec3 axis[3];
    for (int k = 0; k < 3; ++k) axis[k] = vec3(order[k] == 0, order[k] == 1, order[k] == 2);
    if (glm::dot(glm::cross(axis[0], axis[1]), axis[2]) < 0.0f) axis[2] = -axis[2];
    const float pieceLength = size[order[0]];
    if (!(pieceLength > 1e-9f)) { res.error = "Repeat: that Part has no size"; return res; }

    // The curve by length: position, tangent, a normal carried along without twisting, and the radius.
    TubeShape wire = curve;
    wire.curve = false;
    const std::vector<TubeSample> line = tubeCenterline(wire, std::max(tubeEdgeLength(wire), 1e-6f));
    if (line.size() < 2) { res.error = "Repeat: the curve needs at least two distinct points"; return res; }
    const std::vector<vec3> normals = tubeFrames(line, wire.up);
    std::vector<float> along(line.size(), 0.0f);
    for (size_t i = 1; i < line.size(); ++i) along[i] = along[i - 1] + glm::distance(line[i - 1].position, line[i].position);
    const float length = along.back();
    if (!(length > 1e-9f)) { res.error = "Repeat: the curve has no length"; return res; }
    float meanRadius = 0.0f; // (by length: a long thin run counts for what it is)
    for (size_t i = 1; i < line.size(); ++i) meanRadius += 0.5f * (line[i - 1].radius + line[i].radius) * (along[i] - along[i - 1]);
    meanRadius = std::max(meanRadius / length, 1e-9f);

    size_t cursor = 1;
    const auto locate = [&](float s) { // the sample span `s` is in (calls go forwards along the curve, or restart)
        if (cursor >= line.size() || along[cursor - 1] > s) cursor = 1;
        while (cursor + 1 < line.size() && along[cursor] < s) ++cursor;
    };
    const auto fractionAt = [&](float s) {
        const float span = std::max(along[cursor] - along[cursor - 1], 1e-12f);
        return std::clamp((s - along[cursor - 1]) / span, 0.0f, 1.0f);
    };
    // The copies' size at length s, a multiple of spec.scale: the taper, and the curve's radius when it is followed.
    const auto sizeAt = [&](float s) {
        s = std::clamp(s, 0.0f, length);
        float f = glm::mix(1.0f, spec.endScale, s / length);
        if (spec.followRadius) {
            locate(s);
            f *= glm::mix(line[cursor - 1].radius, line[cursor].radius, fractionAt(s)) / meanRadius;
        }
        return std::max(f, 0.02f);
    };

    // March along the curve: each copy is as long as its size makes it, with `spacing` between centres; the whole run is
    // then stretched a little so the copies fill the curve (a last copy that would reach less than half way is dropped).
    std::vector<float> bounds{0.0f};
    while (bounds.back() < length) {
        const float b = bounds.back();
        const float guess = pieceLength * spec.scale * spec.spacing * sizeAt(b);
        const float step = pieceLength * spec.scale * spec.spacing * sizeAt(b + 0.5f * guess);
        bounds.push_back(b + step);
        if (bounds.size() > kRepeatMaxCopies + 1) break;
    }
    size_t copies = bounds.size() - 1;
    if (copies > 1 && bounds.back() - length > 0.5f * (bounds.back() - bounds[copies - 1])) --copies;
    if (copies > kRepeatMaxCopies) {
        res.error = "Repeat: that would make over " + std::to_string(kRepeatMaxCopies) + " copies; raise the spacing or the scale";
        return res;
    }
    if (copies * placed.triangleCount() * (mirror ? 2 : 1) > kRepeatMaxTriangles) {
        res.error = "Repeat: " + std::to_string(copies) + " copies would be over 4 million triangles; use a lighter Part or fewer copies";
        return res;
    }
    const float stretch = length / bounds[copies];

    Mesh base = placed; // (what each copy is made from: no layers, paint, levels or curve)
    base.layers.clear();
    base.paintLayers.clear();
    base.multires.reset();
    base.micro.reset();
    base.tube = {};
    Document& mutableDoc = const_cast<Document&>(doc); // (surface queries build a tree on first use)
    std::vector<AABB> boxes; // (a Part's bounds take a pass over its vertices: once, not once per copy)
    if (spec.surface > 0.0f)
        for (int i = 0; i < doc.partCount(); ++i) boxes.push_back(std::find(skip.begin(), skip.end(), i) != skip.end() ? AABB() : doc.partMesh(i).bounds());
    std::vector<Mesh> pieces(copies);
    std::vector<const Mesh*> pointers;
    pointers.reserve(copies);
    for (size_t c = 0; c < copies; ++c) {
        const float s = 0.5f * (bounds[c] + bounds[c + 1]) * stretch;
        locate(s);
        const float f = fractionAt(s);
        const vec3 position = glm::mix(line[cursor - 1].position, line[cursor].position, f);
        vec3 t = glm::mix(line[cursor - 1].tangent, line[cursor].tangent, f);
        t = glm::length(t) > 1e-9f ? glm::normalize(t) : line[cursor].tangent;
        vec3 n = glm::mix(normals[cursor - 1], normals[cursor], f);
        n = n - t * glm::dot(n, t);
        n = glm::length(n) > 1e-9f ? glm::normalize(n) : normals[cursor];
        vec3 b = glm::cross(t, n); // the piece's thinnest side
        if (spec.surface > 0.0f) {  // stand on the surface: it leans towards the normal there
            vec3 at, normal;
            if (surfaceClosestWorld(mutableDoc, position, 0.0f, skip, at, normal, &boxes)) {
                vec3 u = normal - t * glm::dot(normal, t);
                if (glm::dot(u, u) > 1e-8f) {
                    u = glm::normalize(u);
                    vec3 mixed = glm::mix(b, u, std::clamp(spec.surface, 0.0f, 1.0f));
                    mixed -= t * glm::dot(mixed, t);
                    if (glm::dot(mixed, mixed) > 1e-8f) {
                        b = glm::normalize(mixed);
                        n = glm::cross(b, t);
                    }
                }
            }
        }
        const float a = glm::radians(spec.turn * float(c) + spec.twist * s / length);
        vec3 nt = std::cos(a) * n + std::sin(a) * glm::cross(t, n);
        vec3 bt = glm::cross(t, nt);
        vec3 tt = t;
        {   // Rotate X / Y / Z: about the copy's own axes (X along the curve, Y and Z across), the angles fixed or ramping along it
            const float ramp = spec.vary ? std::clamp(s / length, 0.0f, 1.0f) : 0.0f;
            float r[3];
            bool any = false;
            for (int i = 0; i < 3; ++i) {
                r[i] = spec.vary ? glm::mix(spec.rot[i], spec.rotEnd[i], ramp) : spec.rot[i];
                any = any || r[i] != 0.0f;
            }
            if (any) {
                const glm::mat3 basis(t, nt, bt);
                const glm::mat3 R = glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(r[0]), vec3(1, 0, 0))) *
                                    glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(r[1]), vec3(0, 1, 0))) *
                                    glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(r[2]), vec3(0, 0, 1)));
                const glm::mat3 f = basis * R;
                tt = f[0], nt = f[1], bt = f[2];
            }
        }
        const float k = spec.scale * sizeAt(s);
        Mesh& piece = pieces[c];
        piece = base;
        for (vec3& p : piece.positions) {
            const vec3 d = p - centre;
            p = position + k * (glm::dot(d, axis[0]) * tt + glm::dot(d, axis[1]) * nt + glm::dot(d, axis[2]) * bt);
        }
        pointers.push_back(&piece);
    }
    std::vector<Mesh> reflected;
    if (mirror) {
        reflected.resize(copies);
        for (size_t c = 0; c < copies; ++c) {
            Mesh& m = reflected[c];
            m = pieces[c];
            for (vec3& p : m.positions) p = vec3(*mirror * glm::vec4(p, 1.0f));
            for (glm::uvec3& t : m.triangles) std::swap(t.y, t.z); // (a reflection turns the faces inside out)
            pointers.push_back(&m);
        }
    }
    res.mesh = mergeMeshes(pointers);
    res.mesh.recomputeAllNormals();
    res.mesh.topologyDirty = true;
    res.copies = copies;
    return res;
}

bool validRepeatSpec(const RepeatSpec& s, std::string& why) {
    if (!(s.spacing >= kRepeatSpacingMin && s.spacing <= kRepeatSpacingMax)) why = "Repeat: spacing must be from 0.1 to 4";
    else if (!(s.scale > 0.0f && s.scale <= 100.0f) || !(s.endScale > 0.0f && s.endScale <= 100.0f)) why = "Repeat: scale and end scale must be above 0 and at most 100";
    else if (!std::isfinite(s.turn) || !std::isfinite(s.twist)) why = "Repeat: turn and twist are finite degrees";
    else if (!(s.surface >= 0.0f && s.surface <= 1.0f)) why = "Repeat: surface must be from 0 to 1";
    else for (int i = 0; i < 3; ++i)
        if (!std::isfinite(s.rot[i]) || !std::isfinite(s.rotEnd[i])) why = "Repeat: the rotations are finite degrees";
    return why.empty();
}

} // namespace

CommandResult tubeRepeat(Document& doc, int source, const RepeatSpec& spec, bool live, int* made) {
    const TubeShape& curve = doc.mesh.tube;
    if (curve.empty()) return {false, "Repeat: the active Part is not a Tube or Curve Part (it needs a curve to follow)"};
    if (source < 0 || size_t(source) >= doc.parts.size()) return {false, "Repeat: no such Part to repeat"};
    if (source == doc.activePart) return {false, "Repeat: pick another Part than the curve itself"};
    std::string why;
    if (!validRepeatSpec(spec, why)) return {false, why};
    Mesh scratch;
    const Mesh& placed = partPlacedMesh(doc, source, scratch);
    const int curvePart = doc.activePart;
    glm::mat4 reflect;
    const bool mirrored = curveMirror(doc, curvePart, reflect);
    RepeatResult r = layCopies(doc, sceneCurve(doc, curvePart), placed, spec, {curvePart, source}, mirrored ? &reflect : nullptr);
    if (!r.error.empty()) return {false, r.error};
    const std::string srcName = doc.parts[size_t(source)].name;
    const int litsphere = doc.parts[size_t(source)].litsphere; // (copies of a Part keep its own material)
    const std::string name = doc.uniquePartName(srcName + " Repeat");
    const size_t tris = r.mesh.triangleCount();
    const size_t copies = r.copies;
    const uint64_t madeHash = hashMesh(1469598103934665603ull, r.mesh);
    const int at = doc.addPart(std::move(r.mesh), name, false, doc.activePart + 1);
    doc.parts[size_t(at)].litsphere = litsphere;
    if (live) {
        RepeatLink& link = doc.parts[size_t(at)].repeat;
        link.curve = doc.parts[size_t(curvePart)].id;
        link.source = doc.parts[size_t(source < at ? source : source + 1)].id;
        link.spec = spec;
        link.made = madeHash;
        link.inputs = repeatInputs(doc, doc.partIndex(link.curve), doc.partIndex(link.source), spec, at);
    }
    UndoRecord rec; // undo takes the new Part out again
    rec.label = "Repeat along curve";
    rec.part = std::make_shared<PartStep>();
    rec.part->id = doc.parts[size_t(at)].id;
    rec.part->at = at;
    doc.undo.push(std::move(rec));
    doc.modified = true;
    if (made) *made = at;
    return {true, "Repeated \"" + srcName + "\" " + std::to_string(copies) + " times along the curve as \"" + name + "\": " + std::to_string(tris) + " triangles" +
                      (live ? " (it follows the curve while it is edited; Stop following keeps it as it is)" : "")};
}

CommandResult tubeRepeat(Document& doc, int source, float spacing, float turn, float scale, int* made) {
    RepeatSpec spec;
    spec.spacing = spacing;
    spec.turn = turn;
    spec.scale = scale;
    return tubeRepeat(doc, source, spec, false, made);
}

int tubeRepeatRefresh(Document& doc, std::string* message) {
    int laid = 0;
    for (int i = 0; i < doc.partCount(); ++i) {
        RepeatLink& link = doc.parts[size_t(i)].repeat;
        if (link.curve == 0) continue;
        const int curvePart = doc.partIndex(link.curve), sourcePart = doc.partIndex(link.source);
        Mesh& mine = doc.partMesh(i);
        // The Part was sculpted or changed since: it is its own now.
        if (hashMesh(1469598103934665603ull, mine) != link.made) {
            link = {};
            if (message) *message = "Repeat: \"" + doc.parts[size_t(i)].name + "\" was changed by hand, so it no longer follows its curve";
            continue;
        }
        if (curvePart < 0 || sourcePart < 0 || doc.partMesh(curvePart).tube.empty()) { // curve or piece deleted: it stays as it is
            link = {};
            continue;
        }
        if (curvePart == i || sourcePart == i) { link = {}; continue; }
        const uint64_t inputs = repeatInputs(doc, curvePart, sourcePart, link.spec, i);
        if (inputs == link.inputs) continue;
        Mesh scratch;
        const Mesh& placed = partPlacedMesh(doc, sourcePart, scratch);
        glm::mat4 reflect;
        const bool mirrored = curveMirror(doc, curvePart, reflect);
        RepeatResult r = layCopies(doc, sceneCurve(doc, curvePart), placed, link.spec, {curvePart, sourcePart, i}, mirrored ? &reflect : nullptr);
        link.inputs = inputs; // (a curve that can't be laid now, too short or too many copies, keeps its last copies until it can)
        if (!r.error.empty() || r.mesh.triangleCount() == 0) continue;
        link.made = hashMesh(1469598103934665603ull, r.mesh);
        mine = std::move(r.mesh);
        mine.topologyDirty = true;
        if (doc.checkedOut(i)) doc.bvhDirty = true;
        else doc.parts[size_t(i)].data->bvhDirty = true;
        ++laid;
    }
    if (laid) doc.modified = true;
    return laid;
}

CommandResult tubeRepeatSet(Document& doc, int part, const RepeatSpec& spec) {
    if (part < 0 || size_t(part) >= doc.parts.size() || doc.parts[size_t(part)].repeat.curve == 0)
        return {false, "Repeat: that Part does not follow a curve (Repeat along curve makes one that does)"};
    std::string why;
    if (!validRepeatSpec(spec, why)) return {false, why};
    doc.parts[size_t(part)].repeat.spec = spec;
    std::string note;
    tubeRepeatRefresh(doc, &note);
    const RepeatLink& link = doc.parts[size_t(part)].repeat;
    if (link.curve == 0) return {false, note.empty() ? "Repeat: that Part no longer follows a curve" : note};
    return {true, "Repeat: \"" + doc.parts[size_t(part)].name + "\" laid again"};
}

CommandResult tubeRepeatStop(Document& doc, int part) {
    if (part < 0 || size_t(part) >= doc.parts.size() || doc.parts[size_t(part)].repeat.curve == 0)
        return {false, "Repeat: that Part does not follow a curve"};
    doc.parts[size_t(part)].repeat = {};
    return {true, "Repeat: \"" + doc.parts[size_t(part)].name + "\" stays as it is now (a plain Part)"};
}

bool tubeMatchesMesh(const Mesh& mesh) {
    if (mesh.tube.empty()) return false;
    const Mesh s = tubeSweep(mesh.tube);
    const size_t n = s.vertexCount();
    if (n != mesh.vertexCount() || s.triangleCount() != mesh.triangleCount() || n == 0) return false;
    float scale = 0.0f;
    for (const TubePoint& p : mesh.tube.points) scale = std::max(scale, p.radius);
    const float eps = 1e-4f * scale;
    const size_t step = std::max<size_t>(1, n / 64);
    for (size_t v = 0; v < n; v += step)
        if (glm::distance(s.positions[v], mesh.positions[v]) > eps) return false;
    return glm::distance(s.positions[n - 1], mesh.positions[n - 1]) <= eps;
}

bool surfaceClosestWorld(const Document& docConst, const vec3& world, float maxDistance, const std::vector<int>& skip, vec3& atWorld, vec3& normalWorld,
                         const std::vector<AABB>* boxes) {
    Document& doc = const_cast<Document&>(docConst); // (partBvh builds a tree on first use; nothing else changes)
    if (!finite(world)) return false;
    float best = maxDistance > 0.0f ? maxDistance : std::numeric_limits<float>::infinity();
    bool found = false;
    std::vector<uint32_t> tris;
    for (int i = 0; i < doc.partCount(); ++i) {
        if (!doc.parts[size_t(i)].visible || std::find(skip.begin(), skip.end(), i) != skip.end()) continue;
        const Mesh& m = doc.partMesh(i);
        if (m.triangleCount() == 0 || !m.tube.empty() || !m.forgespheres.empty()) continue; // (other curves are no surface to snap to)
        const Part& o = doc.parts[size_t(i)];
        const glm::mat4 inv = o.moved() ? glm::inverse(o.transform) : glm::mat4(1.0f);
        const vec3 q = o.moved() ? vec3(inv * glm::vec4(world, 1.0f)) : world;
        const AABB box = boxes ? (*boxes)[size_t(i)] : m.bounds();
        if (!box.valid()) continue;
        // Nearest triangle: the triangles whose boxes touch a sphere round q, the sphere doubled until one is found
        // (then the closest point within that radius is the closest there is; a bigger sphere adds nothing nearer).
        const float reach = glm::distance(q, box.center()) + glm::length(box.extent());
        const float rmin = std::max(1e-4f * glm::length(box.extent()), 1e-9f);
        float r = rmin;
        if (std::isfinite(best)) { // (not nearer than the best so far: that much is enough)
            const float scale = o.moved() ? glm::length(vec3(inv[0])) : 1.0f;
            const float gap = glm::length(glm::max(glm::max(box.min - q, q - box.max), vec3(0.0f))); // q to the box
            if (gap > best * scale) continue; // this Part can't be nearer than what is found already
            r = std::max(best * scale, rmin); // (never 0: the point may lie on the last Part exactly, reviewer 11-24)
        }
        const BVH& bvh = doc.partBvh(i);
        for (; r <= 2.0f * reach; r *= 2.0f) {
            bvh.queryTriangles(m, q, r, tris);
            float local = std::numeric_limits<float>::infinity();
            vec3 at(0.0f), nrm(0.0f);
            for (const uint32_t t : tris) {
                if (!m.hidden.empty() && m.hidden[t]) continue;
                const glm::uvec3& tri = m.triangles[t];
                vec3 bary;
                const vec3 c = closestPointOnTriangle(q, m.positions[tri.x], m.positions[tri.y], m.positions[tri.z], bary);
                const float d = glm::distance(q, c);
                if (d < local) {
                    local = d;
                    at = c;
                    const vec3 fn = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
                    nrm = glm::length(fn) > 1e-20f ? glm::normalize(fn) : vec3(0, 1, 0);
                }
            }
            if (!(local <= r)) continue; // (a box touched the sphere, its triangle did not: look wider)
            vec3 atW = at, nW = nrm; // back to the scene
            if (o.moved()) {
                atW = vec3(o.transform * glm::vec4(at, 1.0f));
                nW = glm::normalize(glm::mat3(glm::transpose(inv)) * nrm);
            }
            const float d = glm::distance(atW, world);
            if (d < best) {
                best = d;
                atWorld = atW;
                normalWorld = nW;
                found = true;
            }
            break;
        }
    }
    return found;
}

bool tubeClosestSurface(Document& doc, const vec3& p, float maxDistance, vec3& out, vec3& normal) {
    if (!finite(p)) return false;
    const Part& me = doc.activePartInfo();
    const vec3 world = me.moved() ? vec3(me.transform * glm::vec4(p, 1.0f)) : p;
    std::vector<int> skip; // (the curve itself, and Parts linked to it)
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.checkedOut(i)) skip.push_back(i);
    vec3 atW, nW;
    if (!surfaceClosestWorld(doc, world, maxDistance, skip, atW, nW)) return false;
    out = atW;
    normal = nW;
    if (me.moved()) { // back to the active Part's space
        out = vec3(glm::inverse(me.transform) * glm::vec4(atW, 1.0f));
        normal = glm::normalize(glm::mat3(glm::transpose(me.transform)) * nW);
    }
    return true;
}

CommandResult tubeSnapPoints(Document& doc, const std::vector<int>& indices, float sink, int* moved) {
    TubeShape s = doc.mesh.tube;
    if (s.empty()) return {false, "The active Part is not a Tube Part (tube_new makes one)"};
    if (!std::isfinite(sink)) return {false, "Tube: sink must be a number of radii"};
    std::vector<int> which = indices;
    if (which.empty())
        for (size_t i = 0; i < s.points.size(); ++i) which.push_back(int(i));
    int count = 0, missed = 0;
    float rmax = 0.0f;
    for (const TubePoint& p : s.points) rmax = std::max(rmax, p.radius);
    for (const int i : which) {
        if (i < 0 || size_t(i) >= s.points.size()) return {false, "Tube: index " + std::to_string(i) + " is not a point"};
        TubePoint& p = s.points[size_t(i)];
        vec3 on, nrm;
        if (!tubeClosestSurface(doc, p.position, 0.0f, on, nrm)) {
            ++missed;
            continue;
        }
        const vec3 to = on + nrm * (sink * p.radius);
        if (glm::distance(to, p.position) > 1e-6f * std::max(rmax, 1e-6f)) ++count;
        p.position = to;
    }
    if (moved) *moved = count;
    if (missed == int(which.size())) return {false, "Snap: no other visible Part to snap to (show or add one)"};
    if (count == 0) return {true, "Snap: the points already lie on the surface"};
    CommandResult r = tubeEdit(doc, std::move(s), "Snap curve to surface");
    if (r.ok) r.message = "Snapped " + std::to_string(count) + (count == 1 ? " point" : " points") + " to the surface";
    return r;
}

CommandResult tubeEdit(Document& doc, TubeShape shape, const std::string& label) {
    if (doc.mesh.tube.empty()) return {false, "The active Part is not a Tube Part (tube_new makes one)"};
    if (!tubeMatchesMesh(doc.mesh))
        return {false, "Tube: this Part was moved or changed since the tube was drawn, so its points no longer fit; "
                       "Bake keeps it as it is (or undo the change to edit the points)"};
    if (const std::string err = tubeValidate(shape); !err.empty()) return {false, "Tube: " + err};
    Mesh m = tubeMesh(shape);
    if (m.triangleCount() == 0) return {false, "Tube: too long or too fine to sweep; fewer points or a thicker radius"};
    m.tubeSource = doc.mesh.tubeSource; // (its kept curve stays: the tube stops following it once its own points change)
    doc.replaceMeshUndoable(std::move(m), label);
    return {true, label + "; " + std::to_string(shape.points.size()) + " points"};
}

Json tubeToJson(const TubeShape& s) {
    Json pts = Json::array();
    for (const TubePoint& p : s.points) {
        for (int k = 0; k < 3; ++k) pts.push(double(p.position[k]));
        pts.push(double(p.radius));
    }
    Json out = Json::object();
    out.set("points", std::move(pts));
    // Sharp corners: the indices of the points (absent when none, so a tube without any is saved as before, and an older
    // build opens a file with corners as a smooth curve rather than refusing it).
    Json sharp = Json::array();
    for (size_t i = 0; i < s.points.size(); ++i)
        if (s.points[i].sharp) sharp.push(double(i));
    if (sharp.size() > 0) out.set("sharp", std::move(sharp));
    // Dragged handles: index, in x y z, out x y z per point (absent when none; an older build draws the curve's own tangents).
    Json handles = Json::array();
    for (size_t i = 0; i < s.points.size(); ++i) {
        const TubePoint& p = s.points[i];
        if (!p.handles) continue;
        handles.push(double(i));
        for (int k = 0; k < 3; ++k) handles.push(double(p.hin[k]));
        for (int k = 0; k < 3; ++k) handles.push(double(p.hout[k]));
    }
    if (handles.size() > 0) out.set("handles", std::move(handles));
    if (s.flatCaps) out.set("flat_caps", true);
    if (s.mirrorX) out.set("mirror_x", true);
    if (s.edge > 0.0f) out.set("edge", double(s.edge));
    if (s.profile != Profile::Round) out.set("profile", std::string(tubeProfileName(s.profile)));
    if (s.profile == Profile::Ribbon) out.set("thickness", double(s.thickness));
    if (s.profile == Profile::Square && s.corner > 0.0f) out.set("corner", double(s.corner));
    if (s.profile == Profile::Star && s.starPoints != 5) out.set("star_points", double(s.starPoints));
    if (s.roll != 0.0f) out.set("roll", double(s.roll));
    if (s.twist != 0.0f) out.set("twist", double(s.twist));
    if (s.spin != 0.0f) out.set("spin", double(s.spin));
    if (s.spread != 0.5f) out.set("spread", double(s.spread));
    if (s.strands != 3) out.set("strands", double(s.strands));
    if (s.plait && s.profile == TubeShape::Profile::Braid) out.set("plait", true); // (absent on a braid: saved before the plait)
    if (s.subdiv > 0) out.set("subdiv", double(s.subdiv));
    if (s.along == TubeShape::Along::Ends) {
        out.set("along", std::string("ends"));
        out.set("twist_end", double(s.twistEnd));
        out.set("spin_end", double(s.spinEnd));
        out.set("spread_end", double(s.spreadEnd));
    } else if (s.along == TubeShape::Along::Points) {
        out.set("along", std::string("points"));
        Json each = Json::array();
        for (const TubePoint& p : s.points) {
            each.push(double(p.twist));
            each.push(double(p.spin));
            each.push(double(p.spread));
        }
        out.set("point_spiral", std::move(each));
    }
    if (s.curve) out.set("curve", true);
    if (s.straight) out.set("straight", true);
    if (s.placedLinear != glm::mat3(1.0f) || s.placedOrigin != vec3(0.0f)) {
        Json at = Json::array();
        for (int k = 0; k < 9; ++k) at.push(double(s.placedLinear[k / 3][k % 3]));
        for (int k = 0; k < 3; ++k) at.push(double(s.placedOrigin[k]));
        out.set("placed", std::move(at));
    }
    if (glm::length(s.up) > 0.0f) {
        Json up = Json::array();
        for (int k = 0; k < 3; ++k) up.push(double(s.up[k]));
        out.set("up", std::move(up));
    }
    if (s.taperStart > 0.0f) out.set("taper_start", double(s.taperStart));
    if (s.taperEnd > 0.0f) out.set("taper_end", double(s.taperEnd));
    return out;
}

TubeShape tubeFromJson(const Json& json) {
    TubeShape s;
    const Json& pts = json["points"];
    if (!pts.isArray() || pts.size() % 4 != 0) return {};
    for (size_t i = 0; i < pts.size(); i += 4)
        s.points.push_back({vec3(float(pts[i].asNumber(NAN)), float(pts[i + 1].asNumber(NAN)), float(pts[i + 2].asNumber(NAN))),
                            float(pts[i + 3].asNumber(NAN))});
    if (const Json& sharp = json["sharp"]; sharp.isArray())
        for (size_t i = 0; i < sharp.size(); ++i) {
            const double v = sharp[i].asNumber(-1.0);
            if (v >= 0.0 && v < double(s.points.size())) s.points[size_t(v)].sharp = true;
        }
    if (const Json& h = json["handles"]; h.isArray())
        for (size_t i = 0; i + 6 < h.size(); i += 7) {
            const double v = h[i].asNumber(-1.0);
            if (!(v >= 0.0 && v < double(s.points.size()))) continue;
            TubePoint& p = s.points[size_t(v)];
            p.handles = true;
            for (int k = 0; k < 3; ++k) {
                p.hin[k] = float(h[i + 1 + size_t(k)].asNumber(NAN));
                p.hout[k] = float(h[i + 4 + size_t(k)].asNumber(NAN));
            }
        }
    s.flatCaps = json["flat_caps"].asBool(false);
    s.mirrorX = json["mirror_x"].asBool(false);
    s.edge = float(json["edge"].asNumber(0.0));
    if (json["profile"].isString() && !parseTubeProfile(json["profile"].asString(), s.profile)) return {};
    s.thickness = float(json["thickness"].asNumber(0.25));
    s.corner = float(json["corner"].asNumber(0.0));
    s.starPoints = int(json["star_points"].asNumber(5.0));
    s.roll = float(json["roll"].asNumber(0.0));
    s.twist = float(json["twist"].asNumber(0.0));
    s.spin = float(json["spin"].asNumber(0.0));
    s.spread = float(json["spread"].asNumber(0.5));
    s.strands = int(json["strands"].asNumber(3.0));
    s.plait = json["plait"].asBool(false);
    s.subdiv = int(std::clamp(json["subdiv"].asNumber(0.0), 0.0, double(kTubeMaxSubdiv)));
    if (const Json& along = json["along"]; along.isString()) {
        if (along.asString() == "ends") s.along = TubeShape::Along::Ends;
        else if (along.asString() == "points") s.along = TubeShape::Along::Points;
    }
    s.twistEnd = float(json["twist_end"].asNumber(0.0));
    s.spinEnd = float(json["spin_end"].asNumber(0.0));
    s.spreadEnd = float(json["spread_end"].asNumber(0.5));
    if (const Json& each = json["point_spiral"]; each.isArray() && each.size() == 3 * s.points.size())
        for (size_t i = 0; i < s.points.size(); ++i) {
            s.points[i].twist = float(each[3 * i].asNumber(0.0));
            s.points[i].spin = float(each[3 * i + 1].asNumber(0.0));
            s.points[i].spread = float(each[3 * i + 2].asNumber(-1.0));
        }
    s.curve = json["curve"].asBool(false);
    s.straight = json["straight"].asBool(false);
    if (const Json& at = json["placed"]; at.isArray() && at.size() == 12) {
        float v[12];
        bool good = true;
        for (int k = 0; k < 12; ++k) {
            v[k] = float(at[size_t(k)].asNumber(NAN));
            good = good && std::isfinite(v[k]) && std::abs(v[k]) <= 1.0e9f;
        }
        if (good) {
            for (int k = 0; k < 9; ++k) s.placedLinear[k / 3][k % 3] = v[k];
            s.placedOrigin = vec3(v[9], v[10], v[11]);
        }
    }
    if (const Json& up = json["up"]; up.isArray() && up.size() == 3)
        s.up = vec3(float(up[0].asNumber(NAN)), float(up[1].asNumber(NAN)), float(up[2].asNumber(NAN)));
    s.taperStart = float(json["taper_start"].asNumber(0.0));
    s.taperEnd = float(json["taper_end"].asNumber(0.0));
    if (!tubeValidate(s).empty()) return {};
    return s;
}

bool parseTubePoints(const std::string& text, float radius, std::vector<TubePoint>& out, std::string& error) {
    out.clear();
    std::string t = text;
    for (char& c : t)
        if (c == ';' || c == '|') c = ' ';
    std::istringstream in(t);
    std::string tok;
    while (in >> tok) {
        std::vector<float> v;
        size_t start = 0;
        while (true) {
            const size_t end = tok.find(',', start);
            const std::string part = tok.substr(start, end == std::string::npos ? std::string::npos : end - start);
            char* stop = nullptr;
            const float x = std::strtof(part.c_str(), &stop);
            if (part.empty() || stop != part.c_str() + part.size()) v.clear(), v.resize(9);
            else v.push_back(x);
            if (end == std::string::npos || v.size() > 4) break;
            start = end + 1;
        }
        if (v.size() < 3 || v.size() > 4) {
            error = "bad point \"" + tok + "\": use x,y,z or x,y,z,radius";
            return false;
        }
        out.push_back({vec3(v[0], v[1], v[2]), v.size() == 4 ? v[3] : radius});
    }
    if (out.empty()) {
        error = "no points";
        return false;
    }
    return true;
}

namespace {

constexpr const char* kNotTube = "The active Part is not a Tube Part (tube_new makes one; a baked tube is a plain mesh)";

bool validPoint(const TubeShape& s, int i) { return i >= 0 && size_t(i) < s.points.size(); }

// Resampled points take the Spiral values of the old ones at the same share of the way along.
void carrySpiral(const std::vector<TubePoint>& was, TubeShape& s) {
    if (s.along != TubeShape::Along::Points || was.size() < 2 || s.points.size() < 2) return;
    std::vector<float> at(was.size(), 0.0f);
    for (size_t i = 1; i < was.size(); ++i) at[i] = at[i - 1] + glm::distance(was[i - 1].position, was[i].position);
    auto spreadOf = [&](const TubePoint& p) { return p.spread < 0.0f ? s.spread : p.spread; };
    for (size_t k = 0, i = 1; k < s.points.size(); ++k) {
        const float d = at.back() * float(k) / float(s.points.size() - 1);
        while (i + 1 < was.size() && at[i] < d) ++i;
        const float f = std::clamp((d - at[i - 1]) / std::max(at[i] - at[i - 1], 1e-12f), 0.0f, 1.0f);
        s.points[k].twist = glm::mix(was[i - 1].twist, was[i].twist, f);
        s.points[k].spin = glm::mix(was[i - 1].spin, was[i].spin, f);
        s.points[k].spread = glm::mix(spreadOf(was[i - 1]), spreadOf(was[i]), f);
    }
}

std::string applyOptions(TubeShape& s, const Args& a) {
    if (a.contains("caps")) s.flatCaps = argString(a, "caps") == "flat";
    const TubeShape::Profile was = s.profile;
    if (a.contains("profile") && !parseTubeProfile(argString(a, "profile"), s.profile))
        return "profile must be round, square, triangle, ribbon, rope, braid, sleeve or star";
    if (s.profile == TubeShape::Profile::Braid && was != s.profile) s.plait = true, s.spread = 0.0f; // (chosen now: a packed plait)
    else if (was == TubeShape::Profile::Braid && s.profile != was && s.spread == 0.0f) s.spread = 0.5f;
    if (a.contains("thickness")) s.thickness = float(argNumber(a, "thickness", 0.25));
    if (a.contains("corner")) s.corner = float(argNumber(a, "corner", 0.0));
    if (a.contains("star_points")) s.starPoints = int(std::lround(argNumber(a, "star_points", 5.0)));
    if (a.contains("turn")) s.roll = float(argNumber(a, "turn", 0.0));
    if (a.contains("twist")) s.twist = float(argNumber(a, "twist", 0.0));
    if (a.contains("spin")) s.spin = float(argNumber(a, "spin", 0.0));
    if (a.contains("spread")) s.spread = float(argNumber(a, "spread", 0.5));
    if (a.contains("along")) { // (first: the values given with it are the new way's)
        const std::string along = argString(a, "along");
        if (along != "whole" && along != "ends" && along != "points") return "along must be whole, ends or points";
        const float twist = s.twist, spin = s.spin, spread = s.spread;
        tubeSetAlong(s, along == "ends" ? TubeShape::Along::Ends : along == "points" ? TubeShape::Along::Points : TubeShape::Along::Whole);
        if (a.contains("twist")) s.twist = twist;
        if (a.contains("spin")) s.spin = spin;
        if (a.contains("spread")) s.spread = spread;
    }
    if (a.contains("twist_end")) s.twistEnd = float(argNumber(a, "twist_end", 0.0));
    if (a.contains("spin_end")) s.spinEnd = float(argNumber(a, "spin_end", 0.0));
    if (a.contains("spread_end")) s.spreadEnd = float(argNumber(a, "spread_end", 0.5));
    if (a.contains("subdiv")) s.subdiv = int(std::lround(argNumber(a, "subdiv", 0.0)));
    if (a.contains("strands")) s.strands = int(std::lround(argNumber(a, "strands", 3.0)));
    if (a.contains("taper_start")) s.taperStart = float(argNumber(a, "taper_start", 0.0));
    if (a.contains("taper_end")) s.taperEnd = float(argNumber(a, "taper_end", 0.0));
    if (a.contains("up") && !parseVec3(argString(a, "up"), s.up)) return "up must be \"x,y,z\"";
    if (a.contains("symmetry")) {
        const std::string sym = argString(a, "symmetry");
        s.mirrorX = sym.find('x') != std::string::npos || sym.find('X') != std::string::npos;
    }
    if (a.contains("edge")) s.edge = float(argNumber(a, "edge", 0.0));
    if (a.contains("straight")) s.straight = argBool(a, "straight", false);
    return {};
}

// The `indices` argument as text; a bare number (indices=2) is that one point, never "none" (which means every point).
std::string indicesArg(const Args& a) {
    const auto it = a.find("indices");
    if (it == a.end()) return {};
    if (const double* v = std::get_if<double>(&it->second)) {
        char b[32];
        std::snprintf(b, sizeof b, "%.17g", *v);
        return b;
    }
    if (std::holds_alternative<bool>(it->second)) return "?"; // (refused below)
    return argString(a, "indices");
}

// "1 3 5" (spaces, ',' or ';' between them) as point indices of `s`, each once, in order; empty text = none.
bool parseIndices(const std::string& text, const TubeShape& s, std::vector<int>& out, std::string& error) {
    out.clear();
    std::string t = text;
    for (char& c : t)
        if (c == ',' || c == ';') c = ' ';
    std::istringstream in(t);
    std::string tok;
    while (in >> tok) {
        char* stop = nullptr;
        errno = 0;
        const long v = std::strtol(tok.c_str(), &stop, 10);
        // (range-check before the int cast: a huge token must not wrap into a valid index)
        const bool inRange = errno == 0 && v >= 0 && v < long(s.points.size());
        if (stop != tok.c_str() + tok.size() || !inRange || !validPoint(s, int(v))) {
            error = "indices must be from 0 to " + std::to_string(s.points.size() - 1) + " (\"" + tok + "\")";
            return false;
        }
        if (std::find(out.begin(), out.end(), int(v)) == out.end()) out.push_back(int(v));
    }
    std::sort(out.begin(), out.end());
    return true;
}

} // namespace

void registerTubeCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    const ParamSpec capsParam{"caps", T::String, "Ends: \"round\" (default) or \"flat\".", false};
    const ParamSpec symParam{"symmetry", T::String, "\"x\" adds a mirror copy across x = 0; \"none\" removes it.", false};
    const ParamSpec edgeParam{"edge", T::Number, "Target edge length (0 = automatic, from the radius).", false};
    const std::vector<ParamSpec> shapeParams{
        {"profile", T::String,
         "Cross-section: \"round\" (default), \"square\", \"triangle\", \"ribbon\", \"rope\" or \"braid\" (three strands round the curve), \"sleeve\" (hollow, open ends) or \"star\" (a star-shaped section).",
         false},
        {"thickness", T::Number, "Ribbon: its thickness as a fraction of its width (0.05 to 1, default 0.25).", false},
        {"corner", T::Number, "Square: how round the corners are, as a fraction of the half width (0 sharp, the default; 1 a circle).", false},
        {"star_points", T::Number, "Star: how many points (3 to 12, default 5).", false},
        {"turn", T::Number, "Degrees the cross-section is turned about the curve (default 0).", false},
        {"twist", T::Number, "Degrees the cross-section turns from the start to the end of the tube (default 0).", false},
        {"spin", T::Number, "Degrees the cross-section turns per average radius of length (default 0).", false},
        {"spread", T::Number,
         "Rope and braid: how far apart the strands are (0 to 1, default 0.5: touching). Sleeve: how thick the wall is (0.5: a quarter of the radius).",
         false},
        {"along", T::String, "Where twist, spin and spread take their values: \"whole\" (one for the whole tube, default), \"ends\" (start and end) or \"points\" (each control point, tube_set_point). Changing it keeps the look.", false},
        {"twist_end", T::Number, "along=ends: the turn at the far end (twist is the start's).", false},
        {"spin_end", T::Number, "along=ends: the spin at the far end.", false},
        {"spread_end", T::Number, "along=ends: the spread at the far end.", false},
        {"subdiv", T::Number, "Subdivide the tube: its edges are halved this many times (0 to 3), before Bake too.", false},
        {"strands", T::Number, "Rope and braid: how many strands (1 to 8, default 3). A rope of one strand is a spring.", false},
        {"up", T::String, "\"x,y,z\": the direction the cross-section's first flat side faces (default: automatic).", false},
        {"taper_start", T::Number, "Fraction of the length (0 to 1) over which the start narrows to a point.", false},
        {"taper_end", T::Number, "Fraction of the length (0 to 1) over which the end narrows to a point.", false}};
    const auto withShape = [&](std::vector<ParamSpec> params) {
        params.insert(params.end(), shapeParams.begin(), shapeParams.end());
        return params;
    };
    reg.add({"tube_new",
             "Tube: sweep a clay tube along a smooth curve through 3D points (like drawing with a 3D pen). By default "
             "a new Tube Part whose points stay editable (tube_set_point, tube_insert_point, tube_delete_point) "
             "until tube_bake; with merge=true it goes into the active Part with even edge lengths (good for dynamic "
             "topology), or with subtract=true it is carved out of the active Part. One undo step either way.",
             withShape({{"points", T::String, "Points \"x,y,z[,radius] x,y,z[,radius] ...\" (spaces, ';' or '|' between them).", true},
              {"radius", T::Number, "Radius for points given without one (default 0.05).", false},
              {"smooth", T::Number,
               "0 (default): the points are the curve's control points. Above 0 (to 1): they are raw stroke samples, "
               "smoothed by this much and simplified to at most 500 control points.",
               false},
              {"spacing", T::Number, "With smooth: how far apart the control points are, in radii (0.5 to 8, default 1.25).", false},
              capsParam, symParam, edgeParam,
              {"merge", T::Bool, "Merge into the active Part instead of adding a Tube Part (default false).", false},
              {"subtract", T::Bool,
               "Carve the tube out of the active Part (a boolean subtract: a groove as deep as the tube's radius where it "
               "lies over the surface, a channel where it runs through); one undo step (default false).",
               false},
              {"curve", T::Bool,
               "true: add a Curve Part, only the guide line (a thin wire) to place, edit and tube_resample; tube_from_curve "
               "then makes the tube (default false).",
               false},
              {"straight", T::Bool,
               "true: a polyline, straight spans between the points with sharp corners (default false: a smooth curve "
               "through them). tube_set straight=false makes it smooth later; the points stay.",
               false},
              {"name", T::String, "Part name (default \"Tube\", or \"Curve\" for a curve).", false}}),
             [](Document& doc, const Args& a) -> CommandResult {
                 const float radius = float(argNumber(a, "radius", 0.05));
                 TubeShape s;
                 std::string err;
                 if (!parseTubePoints(argString(a, "points"), radius, s.points, err)) return {false, "Tube: " + err};
                 if (const float sm = float(argNumber(a, "smooth", 0.0)); sm > 0.0f) {
                     if (const std::string e = tubeValidate(s); !e.empty()) return {false, "Tube: " + e};
                     s.points = tubeFromStroke(s.points, sm, kTubeStrokePoints, float(argNumber(a, "spacing", 1.25)));
                 }
                 if (const std::string e = applyOptions(s, a); !e.empty()) return {false, "Tube: " + e};
                 s.curve = argBool(a, "curve", false);
                 if (argBool(a, "subtract", false)) return tubeSubtract(doc, s);
                 return tubeAdd(doc, s, argBool(a, "merge", false), argString(a, "name", s.curve ? "Curve" : "Tube"));
             }});
    reg.add({"tube_list", "List the active Tube Part's control points (index, position, radius) and options.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 const TubeShape& s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 std::string out = std::to_string(s.points.size()) + " points, " + (s.curve ? "a curve (tube_from_curve makes the tube), " : "") +
                                   (s.straight ? "straight spans (a polyline), " : "") +
                                   (s.strands != 3 ? std::to_string(s.strands) + " strands, " : std::string()) + (s.twist != 0.0f ? "twist " + num(s.twist) + ", " : "") + (s.spin != 0.0f ? "spin " + num(s.spin) + ", " : "") +
                                   (s.profile == Profile::Round ? std::string()
                                                                : std::string(tubeProfileName(s.profile)) + " profile" +
                                                                      (s.profile == Profile::Ribbon ? " (thickness " + num(s.thickness) + ")" : "") +
                                                                      (s.profile == Profile::Square && s.corner > 0.0f ? " (corner " + num(s.corner) + ")" : "") +
                                                                      (s.profile == Profile::Star ? " (" + std::to_string(s.starPoints) + " points)" : "") +
                                                                      (s.roll != 0.0f ? ", turned " + num(s.roll) + " degrees" : "") + ", ") +
                                   (s.flatCaps ? "flat" : "round") + " caps" + (s.mirrorX ? ", mirrored in X" : "") +
                                   (s.taperStart > 0.0f ? ", taper start " + num(s.taperStart) : "") +
                                   (s.taperEnd > 0.0f ? ", taper end " + num(s.taperEnd) : "") +
                                   (s.edge > 0.0f ? ", edge " + num(s.edge) : ", edge automatic");
                 for (size_t i = 0; i < s.points.size(); ++i) {
                     const TubePoint& p = s.points[i];
                     out += "\n" + std::to_string(i) + ": (" + num(p.position.x) + ", " + num(p.position.y) + ", " +
                            num(p.position.z) + ") radius " + num(p.radius) + (p.sharp ? " sharp" : "") + (p.handles ? " handles" : "");
                 }
                 return {true, out};
             }});
    reg.add({"tube_set_point", "Move and/or resize a control point of the active Tube Part, or resize several at once (indices + radius_scale).",
             {{"index", T::Number, "Point index (0 = the start).", false},
              {"position", T::String, "New position \"x,y,z\" (default: unchanged).", false},
              {"radius", T::Number, "New radius (default: unchanged); with `indices`, the same radius for all of them (Set).", false},
              {"indices", T::String, "Several points, \"1 3 5\", for radius or radius_scale (empty with radius_scale: every point).", false},
              {"radius_scale", T::Number, "Multiply the radius of every point in `indices` by this (the differences between them stay).", false},
              {"twist", T::Number, "This point's (or these points') turn in degrees; the Spiral then goes along each point.", false},
              {"spin", T::Number, "This point's (or these points') spin.", false},
              {"spread", T::Number, "This point's (or these points') spread, 0 to 1.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 if (a.contains("twist") || a.contains("spin") || a.contains("spread")) {
                     std::vector<int> which;
                     std::string err;
                     if (a.contains("indices") && !parseIndices(indicesArg(a), s, which, err)) return {false, "Tube: " + err};
                     if (a.contains("index")) {
                         const int one = int(argNumber(a, "index", -1));
                         if (!validPoint(s, one)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                         which.push_back(one);
                     }
                     if (which.empty())
                         for (size_t i = 0; i < s.points.size(); ++i) which.push_back(int(i));
                     tubeSetAlong(s, TubeShape::Along::Points);
                     for (const int i : which) {
                         TubePoint& p = s.points[size_t(i)];
                         if (a.contains("twist")) p.twist = float(argNumber(a, "twist", 0.0));
                         if (a.contains("spin")) p.spin = float(argNumber(a, "spin", 0.0));
                         if (a.contains("spread")) p.spread = std::clamp(float(argNumber(a, "spread", 0.5)), 0.0f, 1.0f);
                     }
                     return tubeEdit(doc, std::move(s), "Tube point spiral");
                 }
                 if (a.contains("indices") || a.contains("radius_scale") || (a.contains("radius") && !a.contains("index"))) {
                     std::vector<int> which;
                     std::string err;
                     if (a.contains("indices") && !parseIndices(indicesArg(a), s, which, err)) return {false, "Tube: " + err};
                     if (!a.contains("indices"))
                         for (size_t i = 0; i < s.points.size(); ++i) which.push_back(int(i));
                     if (a.contains("radius")) { // Set: one radius for all of them (an absolute value, not a factor)
                         const float r = float(argNumber(a, "radius", 0.0));
                         if (!(r > 0.0f) || !std::isfinite(r)) return {false, "radius must be above 0"};
                         for (const int i : which) s.points[size_t(i)].radius = std::max(r, 1e-5f);
                         return tubeEdit(doc, std::move(s), "Tube thickness");
                     }
                     const float k = float(argNumber(a, "radius_scale", 1.0));
                     if (!(k > 0.0f) || !std::isfinite(k)) return {false, "radius_scale must be above 0"};
                     for (const int i : which) s.points[size_t(i)].radius = std::max(s.points[size_t(i)].radius * k, 1e-5f);
                     return tubeEdit(doc, std::move(s), "Tube thickness");
                 }
                 const int i = int(argNumber(a, "index", -1));
                 if (!validPoint(s, i)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                 TubePoint& p = s.points[size_t(i)];
                 if (a.contains("position") && !parseVec3(argString(a, "position"), p.position))
                     return {false, "position must be \"x,y,z\""};
                 p.radius = float(argNumber(a, "radius", p.radius));
                 return tubeEdit(doc, std::move(s), "Tube point");
             }});
    reg.add({"tube_handle",
             "The Bezier handles of a point of a smooth Tube or Curve Part: drag one (index, side, position: where its end goes) "
             "so the curve leaves or arrives that way (the opposite handle stays in line unless the point is sharp), or give "
             "points the curve's own tangents again (auto=true). One undo step.",
             {{"index", T::Number, "The point.", false},
              {"side", T::String, "\"in\" (towards the point before) or \"out\" (towards the next).", false},
              {"position", T::String, "\"x,y,z\": the handle's end.", false},
              {"indices", T::String, "Several points, \"1 3 5\", for auto (default: index, or all).", false},
              {"auto", T::Bool, "true: the curve's own tangents again (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 const int i = int(argNumber(a, "index", -1));
                 if (argBool(a, "auto", false)) {
                     std::vector<int> which;
                     std::string err;
                     if (a.contains("indices") && !parseIndices(argString(a, "indices"), s, which, err)) return {false, "Tube: " + err};
                     if (which.empty() && a.contains("index")) {
                         if (!validPoint(s, i)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                         which.push_back(i);
                     }
                     if (which.empty())
                         for (size_t k = 0; k < s.points.size(); ++k) which.push_back(int(k));
                     tubeAutoHandles(s.points, which);
                     return tubeEdit(doc, std::move(s), "Tube auto handles");
                 }
                 if (!validPoint(s, i)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                 const std::string side = argString(a, "side");
                 if (side != "in" && side != "out") return {false, "side must be \"in\" or \"out\""};
                 glm::vec3 at;
                 if (!parseVec3(argString(a, "position"), at)) return {false, "position must be \"x,y,z\""};
                 if (s.straight) return {false, "Tube: a Straight line has no handles (tube_set straight=false)"};
                 if (!tubeSetHandle(s.points, i, side == "out", at - s.points[size_t(i)].position))
                     return {false, "Tube: an end of an open curve has one handle only"};
                 return tubeEdit(doc, std::move(s), "Tube handle");
             }});
    reg.add({"tube_corner",
             "Make control points of the active Tube or Curve Part sharp (a corner: the curve is smooth up to it, then leaves it in a "
             "new direction, and the tube is mitred there) or smooth again (the bend of a smooth curve). With no `sharp` the points "
             "toggle: all sharp when any is smooth, else all smooth. The ends of a curve have no corner. One undo step.",
             {{"indices", T::String, "Which points, \"1 3 5\" (or index).", false},
              {"index", T::Number, "One point (instead of indices).", false},
              {"sharp", T::Bool, "true: sharp, false: smooth (default: toggle).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 std::vector<int> which;
                 std::string err;
                 if (a.contains("indices")) {
                     if (!parseIndices(indicesArg(a), s, which, err)) return {false, "Tube: " + err};
                 } else {
                     const int i = int(argNumber(a, "index", -1));
                     if (!validPoint(s, i)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                     which.push_back(i);
                 }
                 // (the ends are ends, not corners)
                 which.erase(std::remove_if(which.begin(), which.end(), [&](int i) { return i == 0 || size_t(i) + 1 == s.points.size(); }), which.end());
                 if (which.empty()) return {false, "Tube: the ends of a curve have no corner (pick a point between them)"};
                 bool sharp = false;
                 if (a.contains("sharp")) sharp = argBool(a, "sharp", true);
                 else
                     for (const int i : which) sharp = sharp || !s.points[size_t(i)].sharp;
                 for (const int i : which) s.points[size_t(i)].sharp = sharp;
                 return tubeEdit(doc, std::move(s), sharp ? (which.size() > 1 ? "Tube sharp points" : "Tube sharp point")
                                                          : (which.size() > 1 ? "Tube smooth points" : "Tube smooth point"));
             }});
    reg.add({"tube_insert_point",
             "Insert a control point on the active Tube Part halfway between point `index` and the next one.",
             {{"index", T::Number, "The point before the new one.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 const int i = int(argNumber(a, "index", -1));
                 if (i < 0 || size_t(i) + 1 >= s.points.size())
                     return {false, s.points.size() < 2 ? "Tube: a one-point tube has no span to insert into"
                                                        : "index must be from 0 to " + std::to_string(s.points.size() - 2)};
                 const TubePoint& p = s.points[size_t(i)];
                 const TubePoint& q = s.points[size_t(i) + 1];
                 TubePoint mid{0.5f * (p.position + q.position), 0.5f * (p.radius + q.radius)};
                 if (!s.straight && (p.handles || q.handles)) { // dragged handles: the span is cut in two where it stands
                     glm::vec3 pin, pout, qin, qout;
                     tubeHandles(s.points, i, pin, pout);
                     tubeHandles(s.points, i + 1, qin, qout);
                     const glm::vec3 a = p.position, b = a + pout, c = q.position + qin, d = q.position;
                     const glm::vec3 ab = 0.5f * (a + b), bc = 0.5f * (b + c), cd = 0.5f * (c + d);
                     const glm::vec3 abc = 0.5f * (ab + bc), bcd = 0.5f * (bc + cd);
                     mid.position = 0.5f * (abc + bcd);
                     mid.handles = true;
                     mid.hin = abc - mid.position;
                     mid.hout = bcd - mid.position;
                     TubePoint& first = s.points[size_t(i)];
                     first.handles = true, first.hin = pin, first.hout = ab - a;
                     TubePoint& last = s.points[size_t(i) + 1];
                     last.handles = true, last.hin = cd - d, last.hout = qout;
                 }
                 mid.twist = 0.5f * (p.twist + q.twist);
                 mid.spin = 0.5f * (p.spin + q.spin);
                 if (p.spread >= 0.0f || q.spread >= 0.0f)
                     mid.spread = 0.5f * ((p.spread < 0.0f ? s.spread : p.spread) + (q.spread < 0.0f ? s.spread : q.spread));
                s.points.insert(s.points.begin() + i + 1, mid);
                 return tubeEdit(doc, std::move(s), "Tube insert point");
             }});
    reg.add({"tube_add_point",
             "Add a control point to the active Tube or Curve Part at a position: at the end (default), or after point "
             "`index` (-1: before the first). Drawing a polyline point by point; a point on another Part's surface with "
             "snap=true.",
             {{"position", T::String, "\"x,y,z\".", true},
              {"radius", T::Number, "Its radius (default: its neighbour's).", false},
              {"index", T::Number, "The point to add after (default: the last; -1: before the first).", false},
              {"snap", T::Bool, "Move it onto the nearest other Part's surface first (default false).", false},
              {"sink", T::Number, "With snap: how far below the surface, in radii (default 0 for a curve, 0.5 for a tube).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 if (s.points.size() >= kTubeMaxPoints) return {false, "Tube: at most " + std::to_string(kTubeMaxPoints) + " points"};
                 const int after = int(argNumber(a, "index", double(s.points.size()) - 1.0));
                 if (after < -1 || size_t(after + 1) > s.points.size())
                     return {false, "index must be from -1 to " + std::to_string(s.points.size() - 1)};
                 const TubePoint& nb = s.points[size_t(std::max(after, 0))]; // (its neighbour)
                 TubePoint p = nb;
                 p.radius = float(argNumber(a, "radius", double(nb.radius)));
                 p.sharp = false;
                 p.handles = false, p.hin = p.hout = vec3(0.0f);
                 if (!a.contains("position") || !parseVec3(argString(a, "position"), p.position)) return {false, "position must be \"x,y,z\""};
                 if (argBool(a, "snap", false)) {
                     vec3 on, nrm;
                     if (tubeClosestSurface(doc, p.position, 0.0f, on, nrm))
                         p.position = on + nrm * (float(argNumber(a, "sink", s.curve ? 0.0 : 0.5)) * p.radius);
                 }
                 s.points.insert(s.points.begin() + (after + 1), p);
                 return tubeEdit(doc, std::move(s), "Tube add point");
             }});
    reg.add({"tube_delete_point", "Delete control points of the active Tube Part (one point always stays).",
             {{"index", T::Number, "Point index.", false},
              {"indices", T::String, "Several points, \"1 3 5\" (instead of index).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 std::vector<int> gone;
                 std::string err;
                 if (a.contains("indices")) {
                     if (!parseIndices(indicesArg(a), s, gone, err)) return {false, "Tube: " + err};
                 } else {
                     const int i = int(argNumber(a, "index", -1));
                     if (!validPoint(s, i)) return {false, "index must be from 0 to " + std::to_string(s.points.size() - 1)};
                     gone.push_back(i);
                 }
                 if (gone.empty()) return {false, "Tube: no point to delete"};
                 if (gone.size() >= s.points.size()) return {false, "Tube: the last point stays (delete the Part instead)"};
                 for (auto it = gone.rbegin(); it != gone.rend(); ++it) s.points.erase(s.points.begin() + *it);
                 return tubeEdit(doc, std::move(s), gone.size() > 1 ? "Tube delete points" : "Tube delete point");
             }});
    reg.add({"tube_snap_points",
             "Put control points of the active Tube or Curve Part on the nearest surface of the other visible Parts "
             "(a curve lies on it, a tube half sunk in). One undo step.",
             {{"indices", T::String, "Which points, \"1 3 5\" (default: all).", false},
              {"sink", T::Number, "How far below the surface, in radii (default 0 for a curve, 0.5 for a tube).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const TubeShape& s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 std::vector<int> which;
                 std::string err;
                 if (a.contains("indices") && !parseIndices(indicesArg(a), s, which, err)) return {false, "Tube: " + err};
                 return tubeSnapPoints(doc, which, float(argNumber(a, "sink", s.curve ? 0.0 : 0.5)));
             }});
    reg.add({"tube_set", "Change the active Tube Part's cross-section, taper, ends, mirror copy, density, thickness or line (smooth / straight).",
             withShape({capsParam, symParam, edgeParam,
                        {"radius_scale", T::Number, "Multiply every point's radius by this (default 1).", false},
                        {"straight", T::Bool, "true: straight spans between the points (a polyline); false: a smooth curve through them. The points stay.", false}}),
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 if (const std::string e = applyOptions(s, a); !e.empty()) return {false, "Tube: " + e};
                 const float k = float(argNumber(a, "radius_scale", 1.0));
                 if (!(k > 0.0f) || !std::isfinite(k)) return {false, "radius_scale must be above 0"};
                 for (TubePoint& p : s.points) p.radius *= k;
                 return tubeEdit(doc, std::move(s), "Tube settings");
             }});
    reg.add({"tube_simplify",
             "Fewer control points on the active Tube Part: takes out the points whose removal changes the curve "
             "least (the ends stay), down to `keep` of them, or fewer than that while each change stays under "
             "`tolerance`. One undo step.",
             {{"keep", T::Number, "Fraction of the points to keep (default 0.66; at least 2 points stay).", false},
              {"tolerance", T::Number, "Stop before a point whose removal moves the curve more than this many radii (0 = no limit, the default).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 const size_t before = s.points.size();
                 s.points = tubeSimplify(s.points, float(argNumber(a, "keep", 0.66)), float(argNumber(a, "tolerance", 0.0)));
                 if (s.points.size() == before) return {false, "Tube: nothing to simplify (" + std::to_string(before) + " points)"};
                 CommandResult r = tubeEdit(doc, std::move(s), "Tube simplify");
                 if (r.ok) r.message = "Tube simplify: " + std::to_string(before) + " -> " + std::to_string(doc.mesh.tube.points.size()) + " points";
                 return r;
             }});
    reg.add({"tube_resample",
             "Resample the active Tube or Curve Part to exactly `count` control points, evenly spaced along its curve "
             "(the ends stay where they are, radii are blended). One undo step.",
             {{"count", T::Number, "Number of points (2 to 2000).", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 const double n = argNumber(a, "count", 0);
                 if (!(n >= 2.0 && n <= double(kTubeMaxPoints))) return {false, "count must be from 2 to " + std::to_string(kTubeMaxPoints)};
                 const size_t before = s.points.size();
                 const std::vector<TubePoint> was = s.points;
                 s.points = tubeResample(s.points, size_t(n), s.straight);
                 carrySpiral(was, s);
                 if (s.points.empty()) return {false, "Tube: a curve needs two points that differ to resample"};
                 CommandResult r = tubeEdit(doc, std::move(s), "Resample curve");
                 if (r.ok) r.message = "Resampled: " + std::to_string(before) + " -> " + std::to_string(doc.mesh.tube.points.size()) + " points";
                 return r;
             }});
    reg.add({"tube_fit",
             "Fit a smooth curve to the active Tube or Curve Part: the fewest of its points whose smooth curve stays within "
             "`tolerance` of its line now (a polyline from edges or clicks becomes a smooth curve that is easy to edit; "
             "the ends stay). One undo step.",
             {{"tolerance", T::Number, "How far the curve may move, in radii of its points (default 0.5).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty()) return {false, kNotTube};
                 const double tol = argNumber(a, "tolerance", 0.5);
                 if (!(tol > 0.0) || !std::isfinite(tol)) return {false, "tolerance must be above 0"};
                 const size_t before = s.points.size();
                 s.points = tubeFit(s.points, s.straight, float(tol) * averageRadius(s));
                 if (s.points.size() == before && !s.straight) return {false, "Tube: already as few points as fit (" + std::to_string(before) + ")"};
                 s.straight = false;
                 CommandResult r = tubeEdit(doc, std::move(s), "Fit curve");
                 if (r.ok) r.message = "Fit: " + std::to_string(before) + " -> " + std::to_string(doc.mesh.tube.points.size()) + " points, a smooth curve";
                 return r;
             }});
    reg.add({"curve_from_edges",
             "Curve from edges: a Curve Part along the selected edges of the active Part's base level (edge_select picks "
             "them, e.g. op=loop): its points are the edges' vertices, a closed loop stays closed. Separate lines of edges "
             "make one Curve Part each (one undo step; a single curve is made active). Resample, Fit and Tube from curve work on it. One undo step.",
             {{"radius", T::Number, "The curve's radius, the tube's thickness for Tube from curve (default: half the edges' average length).", false},
              {"straight", T::Bool, "true: straight spans between the vertices (the edges exactly); default false: a smooth curve through them.", false},
              {"name", T::String, "Part name (default \"Curve\").", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 return curveFromEdges(doc, float(argNumber(a, "radius", 0.0)), argBool(a, "straight", false), argString(a, "name", "Curve"));
             }});
    reg.add({"tube_from_curve",
             "Tube from curve: make the active Curve Part a tube (the Tube tool's sweep, with the options below). Without "
             "radius it keeps the radii the curve was drawn with. The curve is kept (keep_curve, default true) as a hidden Curve "
             "Part in the Curves folder: tube_edit_curve shows it, and editing it sweeps the tube again. One undo step.",
             withShape({capsParam, symParam, edgeParam,
                        {"radius", T::Number, "Set every point's radius to this (default: keep them).", false},
                        {"keep_curve", T::Bool, "Keep the curve as a hidden source the tube follows (default true).", false}}),
             [](Document& doc, const Args& a) -> CommandResult {
                 TubeShape s = doc.mesh.tube;
                 if (s.empty() || !s.curve) return {false, "The active Part is not a Curve Part (tube_new curve=true makes one)"};
                 if (const std::string e = applyOptions(s, a); !e.empty()) return {false, "Tube: " + e};
                 if (a.contains("radius")) {
                     const float r = float(argNumber(a, "radius", 0.05));
                     if (!(r > 0.0f) || !std::isfinite(r)) return {false, "radius must be above 0"};
                     for (TubePoint& p : s.points) p.radius = r;
                 }
                 s.curve = false;
                 const bool keep = argBool(a, "keep_curve", true);
                 UndoBatchScope batch; // (the kept curve and the tube are one undo step)
                 const std::string name = doc.activePartInfo().name;
                 s.placedLinear = doc.mesh.frame.linear;
                 s.placedOrigin = doc.mesh.frame.origin;
                 const uint32_t kept = keep ? tubeKeepCurve(doc, s, name + " source") : 0;
                 CommandResult r = tubeEdit(doc, s, "Tube from curve");
                 if (r.ok && kept) {
                     tubeSourceLink(doc, kept, false, false);
                     r.message += "; the curve is kept (hidden, in the Curves folder): Edit curve changes it and the tube follows";
                 }
                 return r;
             }});
    const std::vector<ParamSpec> repeatLook{
        {"spacing", T::Number, "How far apart the copies' centres are, in lengths of the piece (0.1 to 4, default 1: end to end; 0.8 overlaps like chain links).", false},
        {"turn", T::Number, "Degrees each copy is turned about the curve more than the one before (default 0; 90 for chain links).", false},
        {"scale", T::Number, "Size of the copies (default 1).", false},
        {"end_scale", T::Number, "Size at the end of the curve as a multiple of scale (default 1; 0.2 tapers to a fifth).", false},
        {"follow_radius", T::Bool, "Also size the copies with the curve's point radii, relative to their average (default false).", false},
        {"twist", T::Number, "Degrees the copies are turned in over the whole curve (default 0).", false},
        {"surface", T::Number, "0 to 1: how far the piece's thinnest side is turned to the surface normal under each copy (default 0; 1 stitches lie flat, rivets stand up).", false},
        {"rot_x", T::Number, "Degrees every copy is rotated about its own X axis (along the curve; default 0).", false},
        {"rot_y", T::Number, "Degrees every copy is rotated about its own Y axis (across the curve; default 0).", false},
        {"rot_z", T::Number, "Degrees every copy is rotated about its own Z axis (across the curve; default 0).", false},
        {"vary", T::Bool, "Vary along the curve: the rotation ramps from rot_x/y/z at the start to rot_end_x/y/z at the end (default false).", false},
        {"rot_end_x", T::Number, "With vary: the X rotation at the end of the curve (default: rot_x).", false},
        {"rot_end_y", T::Number, "With vary: the Y rotation at the end of the curve (default: rot_y).", false},
        {"rot_end_z", T::Number, "With vary: the Z rotation at the end of the curve (default: rot_z).", false}};
    const auto repeatSpec = [](const Args& a, RepeatSpec s) {
        s.spacing = float(argNumber(a, "spacing", s.spacing));
        s.turn = float(argNumber(a, "turn", s.turn));
        s.scale = float(argNumber(a, "scale", s.scale));
        s.endScale = float(argNumber(a, "end_scale", s.endScale));
        s.followRadius = argBool(a, "follow_radius", s.followRadius);
        s.twist = float(argNumber(a, "twist", s.twist));
        s.surface = float(argNumber(a, "surface", s.surface));
        const char* axes[3] = {"x", "y", "z"};
        for (int i = 0; i < 3; ++i) {
            const bool endWasRot = s.rotEnd[i] == s.rot[i]; // (an end not given follows the start)
            s.rot[i] = float(argNumber(a, (std::string("rot_") + axes[i]).c_str(), s.rot[i]));
            const std::string end = std::string("rot_end_") + axes[i];
            s.rotEnd[i] = a.contains(end) ? float(argNumber(a, end.c_str(), s.rotEnd[i])) : endWasRot ? s.rot[i] : s.rotEnd[i];
        }
        s.vary = argBool(a, "vary", s.vary);
        return s;
    };
    const auto findPartArg = [](Document& doc, const Args& a) {
        const std::string which = argString(a, "part");
        int part = which.empty() ? int(argNumber(a, "part", -1.0)) : doc.findPart(which);
        if (part < 0 && !which.empty()) {
            char* end = nullptr;
            const long v = std::strtol(which.c_str(), &end, 10);
            if (end != which.c_str() && *end == 0) part = int(v);
        }
        return part;
    };
    std::vector<ParamSpec> repeatParams{{"part", T::String, "The Part to repeat (name or index from part_list).", true}};
    repeatParams.insert(repeatParams.end(), repeatLook.begin(), repeatLook.end());
    repeatParams.push_back({"live", T::Bool, "Keep following the curve while its points are edited (default true; false makes plain copies).", false});
    reg.add({"tube_repeat",
             "Repeat a Part along the active Tube or Curve Part's curve as a new Part (a chain of links, beads, scales, stitches, rivets): "
             "the piece's longest side lies along the curve; each copy is turned a set number of degrees more than the "
             "one before, and sized, twisted and leaned to the surface as asked. The new Part follows the curve while its points are edited, "
             "until tube_repeat_stop. One undo step; the curve and the piece stay as they are.",
             repeatParams,
             [=](Document& doc, const Args& a) -> CommandResult {
                 return tubeRepeat(doc, findPartArg(doc, a), repeatSpec(a, RepeatSpec{}), argBool(a, "live", true));
             }});
    reg.add({"tube_cut",
             "Cut with tube: make the active Tube Part a Boolean Subtract cutter of another Part (the scene's Boolean, part_boolean). "
             "The view shows that Part with the tube carved out and follows every edit of the tube's points, radii and profile; "
             "make_boolean_mesh keeps the result as a new Part. The tube goes right below the Part it cuts in the list. Not for a "
             "curve.",
             {{"target", T::String, "The Part to cut: its name or list index. Default: the shown Part the tube reaches most.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 int target = -1;
                 if (a.contains("target")) {
                     const std::string v = argString(a, "target");
                     target = !v.empty() && std::all_of(v.begin(), v.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })
                                  ? std::atoi(v.c_str())
                                  : doc.findPart(v);
                     if (target < 0 || target >= doc.partCount()) return {false, "Tube: no Part \"" + v + "\" to cut"};
                 }
                 return tubeCut(doc, target);
             }});
    std::vector<ParamSpec> repeatSetParams{{"part", T::String, "The Repeat Part (name or index from part_list).", true}};
    repeatSetParams.insert(repeatSetParams.end(), repeatLook.begin(), repeatLook.end());
    reg.add({"tube_repeat_set",
             "Change the settings of a Part made by tube_repeat that still follows its curve (the ones you leave out stay). It is laid again at once.",
             repeatSetParams,
             [=](Document& doc, const Args& a) -> CommandResult {
                 const int part = findPartArg(doc, a);
                 if (part < 0 || size_t(part) >= doc.parts.size()) return {false, "Repeat: no such Part"};
                 return tubeRepeatSet(doc, part, repeatSpec(a, doc.parts[size_t(part)].repeat.spec));
             }});
    reg.add({"tube_repeat_stop",
             "Stop a Part made by tube_repeat following its curve: it stays as it is, a plain Part you can sculpt.",
             {{"part", T::String, "The Repeat Part (name or index from part_list).", true}},
             [=](Document& doc, const Args& a) -> CommandResult { return tubeRepeatStop(doc, findPartArg(doc, a)); }});
    reg.add({"tube_bake",
             "Bake the active Tube Part into a plain, sculptable mesh (its points are no longer editable). "
             "uniform=true re-sweeps it with even edge lengths (triangles) for dynamic topology; else it keeps its quads. "
             "low_poly=true makes a coarse all-quad mesh instead: `rings` bands along the curve of `segments` quads round it (so rings x "
             "segments quads, open ends, a closed loop wraps round), one Face group per band, for blocking out and moving with the gizmo. "
             "The curve is kept (keep_curve, default true) as a hidden Curve Part in the Curves folder: tube_edit_curve shows it, "
             "and changing its points or Shape sweeps the tube again (until the tube is sculpted).",
             {{"uniform", T::Bool, "Even edge lengths (default false).", false},
              {"low_poly", T::Bool, "Low-poly quads: rings x segments (default false).", false},
              {"rings", T::Number, "Low-poly: quad bands along the curve (2 to 256, default 8).", false},
              {"segments", T::Number, "Low-poly: quads round the tube (3 to 64, default 8).", false},
              {"keep_curve", T::Bool, "Keep the curve as a hidden source (default true; a low-poly bake keeps none).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (doc.mesh.tube.empty()) return {false, kNotTube};
                 if (doc.mesh.tube.curve) return {false, "Tube: a curve is a guide line; tube_from_curve makes it a tube to bake"};
                 const bool lowPoly = argBool(a, "low_poly", false);
                 Mesh m = lowPoly ? tubeBakeQuads(doc.mesh.tube, int(argNumber(a, "rings", 8.0)), int(argNumber(a, "segments", 8.0)))
                                  : argBool(a, "uniform", false) ? tubeSweep(doc.mesh.tube, true) : doc.mesh;
                 const bool uniform = !lowPoly && argBool(a, "uniform", false);
                 TubeShape shape = doc.mesh.tube;
                 shape.placedLinear = doc.mesh.frame.linear; // (the kept curve follows the Part from here)
                 shape.placedOrigin = doc.mesh.frame.origin;
                 const uint32_t had = doc.mesh.tubeSource.curve;
                 m.tube = {};
                 m.tubeSource = {};
                 const size_t tris = m.triangleCount();
                 if (tris == 0) return {false, "Tube: too long or too fine to sweep; fewer points or a thicker radius"};
                 UndoBatchScope batch; // (the kept curve and the bake are one undo step)
                 const uint32_t kept = !lowPoly && argBool(a, "keep_curve", true) ? tubeKeepCurve(doc, shape, doc.activePartInfo().name + " source", had) : 0;
                 doc.replaceMeshUndoable(std::move(m), lowPoly ? "Tube bake (low-poly quads)" : "Tube bake");
                 if (kept) tubeSourceLink(doc, kept, true, uniform);
                 if (lowPoly) return {true, "Baked the tube as " + std::to_string(doc.mesh.quadCount()) + " quads: move its points with the gizmo, or sculpt"};
                 return {true, "Baked the tube: " + std::to_string(tris) + " triangles, ready to sculpt" +
                                   (kept ? "; its curve is kept (hidden, in the Curves folder): Edit curve changes it and the tube follows until you sculpt it" : "")};
             }});
}

} // namespace sf
