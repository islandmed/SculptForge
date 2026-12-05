// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The shape pack (core/PrimitiveKit.h): eighteen parametric kinds beside the first ten, from six builders: a profile
// revolved about +Y (rounded cylinder, dome, bowl, egg), the surface of a grid box moved onto a shape (rounded box,
// tapered box), a profile around the axis extruded (prism, star, gear, threaded rod), a tube swept along a curve
// (coil, knot, chain link), a rectangle swept along a path (arch) and a 2D region of cells extruded (stairs, I-beam,
// angle, channel). Every mesh is closed, faces out, is quads but for the fans of poles and cap centres, and has one
// face group per logical part.
#include "core/PrimitiveBuild.h"

#include <array>
#include <cstdint>
#include <functional>
#include <numeric>
#include <string>
#include <unordered_map>

namespace sf::primitive_detail {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// The outward direction at angle `a` of a profile normal (r, y) revolved about +Y (Lathe::ring's angles).
glm::vec3 revolved(const glm::vec2& n, float a) { return {n.x * std::cos(a), n.y, -n.x * std::sin(a)}; }

// One point of a revolved profile: radius, height, and the face group of the span from it to the next point.
struct ProfilePoint {
    float r, y;
    uint32_t group;
};

// Revolves `profile` (bottom to top, walking with the solid on its left in the (r, y) half plane) about +Y with n
// segments. A point on the axis is a pole (a fan); every other point is a ring. Returns each point's first index.
std::vector<uint32_t> revolve(Lathe& L, const std::vector<ProfilePoint>& profile, int n, float eps) {
    std::vector<uint32_t> idx;
    std::vector<bool> pole;
    for (const ProfilePoint& p : profile) {
        pole.push_back(p.r < eps);
        idx.push_back(pole.back() ? L.point({0.0f, p.y, 0.0f}) : L.ring(n, p.r, p.y));
    }
    for (size_t k = 0; k + 1 < profile.size(); ++k) {
        const glm::vec2 d(profile[k + 1].r - profile[k].r, profile[k + 1].y - profile[k].y);
        const glm::vec2 out(d.y, -d.x); // the solid's outside: the profile turned a quarter clockwise
        const uint32_t g = profile[k].group;
        for (int i = 0; i < n; ++i) {
            const uint32_t i1 = uint32_t((i + 1) % n);
            const glm::vec3 o = revolved(out, kTau * (float(i) + 0.5f) / float(n));
            if (pole[k]) L.tri(idx[k], idx[k + 1] + uint32_t(i), idx[k + 1] + i1, g, o);
            else if (pole[k + 1]) L.tri(idx[k + 1], idx[k] + uint32_t(i), idx[k] + i1, g, o);
            else L.quad(idx[k] + uint32_t(i), idx[k] + i1, idx[k + 1] + i1, idx[k + 1] + uint32_t(i), g, o);
        }
    }
    return idx;
}

// The fraction `t` (0..1) along a quarter turn, as an angle.
float quarter(float t) { return 0.5f * kPi * t; }

Mesh roundedCylinder(const PrimitiveSpec& s) {
    Lathe L;
    const int n = s.segments, steps = s.count;
    const float r = s.radius * s.size * 0.5f, h = s.height * s.size, y0 = -0.5f * h, y1 = 0.5f * h;
    const float b = s.amount * std::min(r, 0.5f * h); // the rounding's radius
    std::vector<uint32_t> rings;
    for (int i = 0; i <= steps; ++i) { // the bottom rounding, from the cap's rim out and up
        const float a = quarter(float(i) / float(steps));
        rings.push_back(L.ring(n, r - b + b * std::sin(a), y0 + b - b * std::cos(a)));
    }
    for (int k = 1; k <= s.rings; ++k) rings.push_back(L.ring(n, r, glm::mix(y0 + b, y1 - b, float(k) / float(s.rings))));
    for (int i = 1; i <= steps; ++i) { // the top rounding
        const float a = quarter(float(i) / float(steps));
        rings.push_back(L.ring(n, r - b + b * std::cos(a), y1 - b + b * std::sin(a)));
    }
    for (size_t k = 0; k + 1 < rings.size(); ++k) {
        const uint32_t g = k >= size_t(steps) && k < size_t(steps + s.rings) ? 2u : 4u; // the side, or a rounding
        for (int i = 0; i < n; ++i) {
            const uint32_t i1 = uint32_t((i + 1) % n);
            const glm::vec3 pa = L.m.positions[rings[k] + uint32_t(i)], pb = L.m.positions[rings[k + 1] + uint32_t(i)];
            const glm::vec2 d(glm::length(glm::vec2(pb.x, pb.z)) - glm::length(glm::vec2(pa.x, pa.z)), pb.y - pa.y);
            L.quad(rings[k] + uint32_t(i), rings[k] + i1, rings[k + 1] + i1, rings[k + 1] + uint32_t(i), g,
                   revolved({d.y, -d.x}, kTau * (float(i) + 0.5f) / float(n)));
        }
    }
    L.cap(rings.front(), n, r - b, y0, s.caps, s.quadCaps, 1, kDown);
    L.cap(rings.back(), n, r - b, y1, s.caps, s.quadCaps, 3, kUp);
    return L.finish();
}

Mesh dome(const PrimitiveSpec& s) {
    Lathe L;
    const int n = s.segments;
    const float r = s.radius * s.size * 0.5f, h = s.height * s.size, y0 = -0.5f * h;
    std::vector<ProfilePoint> profile;
    for (int i = 0; i <= s.rings; ++i) {
        const float a = quarter(float(i) / float(s.rings));
        profile.push_back({i == s.rings ? 0.0f : r * std::cos(a), y0 + h * std::sin(a), 2});
    }
    const std::vector<uint32_t> idx = revolve(L, profile, n, 1e-6f * s.size);
    L.cap(idx.front(), n, r, y0, s.caps, s.quadCaps, 1, kDown);
    return L.finish();
}

Mesh bowl(const PrimitiveSpec& s) {
    Lathe L;
    const float r = s.radius * s.size * 0.5f, h = s.height * s.size, top = 0.5f * h;
    const float wall = s.amount * std::min(r, h), ri = r - wall, hi = h - wall;
    std::vector<ProfilePoint> profile;
    for (int i = 0; i <= s.rings; ++i) { // outside: the bottom pole up to the rim
        const float a = quarter(float(i) / float(s.rings));
        profile.push_back({r * std::sin(a), top - h * std::cos(a), i == s.rings ? 2u : 1u});
    }
    for (int i = s.rings; i >= 0; --i) { // inside: from the rim down to the inner pole
        const float a = quarter(float(i) / float(s.rings));
        profile.push_back({ri * std::sin(a), top - hi * std::cos(a), 3});
    }
    revolve(L, profile, s.segments, 1e-6f * s.size);
    return L.finish();
}

Mesh egg(const PrimitiveSpec& s) {
    Lathe L;
    const float h = s.height * s.size, k = s.amount;
    auto width = [k](float t) { return std::sin(t) * (1.0f + k * std::cos(t)); }; // t = 0 the bottom (the fuller end)
    float widest = 0.0f;
    for (int i = 0; i <= 256; ++i) widest = std::max(widest, width(kPi * float(i) / 256.0f));
    const float scale = s.radius * s.size * 0.5f / widest;
    std::vector<ProfilePoint> profile;
    for (int i = 0; i <= s.rings; ++i) {
        const float t = kPi * float(i) / float(s.rings);
        profile.push_back({i == 0 || i == s.rings ? 0.0f : scale * width(t), -0.5f * h * std::cos(t), 1});
    }
    revolve(L, profile, s.segments, 1e-6f * s.size);
    return L.finish();
}

// Rings of n points (x, z) around +Y, extruded from y0 to y1 in `levels` spans: `at(i, k)` is point i of level k (in
// the order of increasing angle, as Lathe::ring). With a hole (its radius > 0) the ends are bands of quads out to a
// circle at the points' angles and the hole has its own wall; without, `caps` rings of the profile shrunk to the
// centre, then a fan. Groups: bottom 1, side 2, top 3, hole 4.
Mesh polarSolid(int n, int levels, float y0, float y1, const std::function<glm::vec2(int, int)>& at, float hole, int caps) {
    Lathe L;
    auto ringAt = [&](int k, float scale, float y) {
        const uint32_t first = uint32_t(L.m.positions.size());
        for (int i = 0; i < n; ++i) {
            const glm::vec2 p = at(i, k) * scale;
            L.m.positions.push_back({p.x, y, p.y});
        }
        return first;
    };
    auto holeAt = [&](int k, float y) { // the hole's circle, at the angles of the level's points
        const uint32_t first = uint32_t(L.m.positions.size());
        for (int i = 0; i < n; ++i) {
            const glm::vec2 p = at(i, k);
            const glm::vec2 d = p / std::max(glm::length(p), 1e-12f);
            L.m.positions.push_back({d.x * hole, y, d.y * hole});
        }
        return first;
    };
    auto levelY = [&](int k) { return glm::mix(y0, y1, float(k) / float(levels)); };
    std::vector<uint32_t> outer, inner;
    for (int k = 0; k <= levels; ++k) {
        outer.push_back(ringAt(k, 1.0f, levelY(k)));
        if (hole > 0.0f) inner.push_back(holeAt(k, levelY(k)));
    }
    auto edgeOut = [&](uint32_t a, uint32_t b) { return glm::cross(L.m.positions[b] - L.m.positions[a], kUp); };
    for (int k = 0; k < levels; ++k)
        for (int i = 0; i < n; ++i) {
            const uint32_t i1 = uint32_t((i + 1) % n), a = outer[size_t(k)] + uint32_t(i), b = outer[size_t(k)] + i1;
            L.quad(a, b, outer[size_t(k) + 1] + i1, outer[size_t(k) + 1] + uint32_t(i), 2, edgeOut(a, b));
            if (hole > 0.0f) {
                const uint32_t c = inner[size_t(k)] + uint32_t(i), d = inner[size_t(k)] + i1;
                L.quad(c, d, inner[size_t(k) + 1] + i1, inner[size_t(k) + 1] + uint32_t(i), 4, -edgeOut(c, d));
            }
        }
    for (int end = 0; end < 2; ++end) {
        const int k = end ? levels : 0;
        const float y = levelY(k);
        const glm::vec3 up = end ? kUp : kDown;
        const uint32_t g = end ? 3u : 1u;
        uint32_t ring = outer[size_t(k)];
        if (hole > 0.0f) {
            for (int c = 1; c <= caps; ++c) { // bands from the rim in to the hole
                uint32_t next = inner[size_t(k)];
                if (c < caps) {
                    next = uint32_t(L.m.positions.size());
                    const float t = float(c) / float(caps);
                    for (int i = 0; i < n; ++i)
                        L.m.positions.push_back(glm::mix(L.m.positions[outer[size_t(k)] + uint32_t(i)],
                                                         L.m.positions[inner[size_t(k)] + uint32_t(i)], t));
                }
                for (int i = 0; i < n; ++i) {
                    const uint32_t i1 = uint32_t((i + 1) % n);
                    L.quad(ring + uint32_t(i), ring + i1, next + i1, next + uint32_t(i), g, up);
                }
                ring = next;
            }
            continue;
        }
        for (int c = caps - 1; c >= 1; --c) {
            const uint32_t next = ringAt(k, float(c) / float(caps), y);
            for (int i = 0; i < n; ++i) {
                const uint32_t i1 = uint32_t((i + 1) % n);
                L.quad(ring + uint32_t(i), ring + i1, next + i1, next + uint32_t(i), g, up);
            }
            ring = next;
        }
        L.fan(ring, n, L.point({0.0f, y, 0.0f}), g, up);
    }
    return L.finish();
}

// Points of the closed polygon `corners` (in order of increasing angle), each edge cut into `cells`.
std::vector<glm::vec2> outline(const std::vector<glm::vec2>& corners, int cells) {
    std::vector<glm::vec2> pts;
    for (size_t c = 0; c < corners.size(); ++c)
        for (int j = 0; j < cells; ++j)
            pts.push_back(glm::mix(corners[c], corners[(c + 1) % corners.size()], float(j) / float(cells)));
    return pts;
}
glm::vec2 polar(float r, float a) { return {r * std::cos(a), -r * std::sin(a)}; } // (x, z), as Lathe::ring
// The nearest the outline `pts` comes to the axis (its edges included).
float innerReach(const std::vector<glm::vec2>& pts) {
    float best = 1e30f;
    for (size_t i = 0; i < pts.size(); ++i) {
        const glm::vec2 a = pts[i], b = pts[(i + 1) % pts.size()], d = b - a;
        const float t = std::clamp(-glm::dot(a, d) / std::max(glm::dot(d, d), 1e-20f), 0.0f, 1.0f);
        best = std::min(best, glm::length(a + d * t));
    }
    return best;
}

Mesh outlineSolid(const PrimitiveSpec& s, const std::vector<glm::vec2>& pts, float holeFraction) {
    const float h = s.height * s.size;
    const float hole = holeFraction > 0.0f ? holeFraction * innerReach(pts) : 0.0f;
    return polarSolid(int(pts.size()), s.rings, -0.5f * h, 0.5f * h, [&](int i, int) { return pts[size_t(i)]; }, hole, s.caps);
}

Mesh prism(const PrimitiveSpec& s) {
    const float r = s.radius * s.size * 0.5f;
    std::vector<glm::vec2> corners;
    for (int c = 0; c < s.count; ++c) corners.push_back(polar(r, kTau * float(c) / float(s.count)));
    return outlineSolid(s, outline(corners, s.segments), s.radius2);
}

Mesh star(const PrimitiveSpec& s) {
    const float r = s.radius * s.size * 0.5f;
    std::vector<glm::vec2> corners;
    for (int c = 0; c < 2 * s.count; ++c) corners.push_back(polar(c % 2 ? r * s.radius2 : r, kPi * float(c) / float(s.count)));
    return outlineSolid(s, outline(corners, s.segments), 0.0f);
}

Mesh gear(const PrimitiveSpec& s) {
    // Each tooth: `segments` points along the root, then as many along the tip, a little narrower (the flanks slope).
    const float tip = s.radius * s.size * 0.5f, root = tip * (1.0f - s.amount), pitch = kTau / float(s.count);
    std::vector<glm::vec2> pts;
    for (int t = 0; t < s.count; ++t)
        for (int j = 0; j < 2 * s.segments; ++j) {
            const bool top = j >= s.segments;
            const float u = float(top ? j - s.segments : j) / float(s.segments - 1); // (segments >= 2)
            const float a = top ? 0.5f + 0.08f + 0.26f * u : 0.08f + 0.26f * u; // the root from 0.08, the tip from 0.58
            pts.push_back(polar(top ? tip : root, pitch * (float(t) + a)));
        }
    return outlineSolid(s, pts, s.radius2);
}

Mesh thread(const PrimitiveSpec& s) {
    const int n = s.segments;
    const float r = s.radius * s.size * 0.5f, h = s.height * s.size, depth = s.amount * r;
    auto at = [&](int i, int k) {
        const float a = kTau * float(i) / float(n);
        const float f = float(s.count) * float(k) / float(s.rings) - a / kTau;
        const float tri = 1.0f - std::abs(2.0f * (f - std::floor(f)) - 1.0f); // 0 in the groove, 1 on the crest
        return polar(r - depth + depth * tri, a);
    };
    return polarSolid(n, s.rings, -0.5f * h, 0.5f * h, at, 0.0f, s.caps);
}

// A tube of radius `r`, m around, along the points `c` (closed: back to the first). Frames rotate as little as they
// can (parallel transport); a closed tube spreads the twist it gathers so the last frame meets the first. Open:
// a fan at each end. Groups: the tube 1, the start 2, the end 3.
Mesh sweepTube(const std::vector<glm::vec3>& c, bool closed, float r, int m) {
    Lathe L;
    const size_t count = c.size();
    std::vector<glm::vec3> tangent(count), normal(count);
    for (size_t k = 0; k < count; ++k) {
        const glm::vec3 a = closed ? c[(k + count - 1) % count] : c[k == 0 ? 0 : k - 1];
        const glm::vec3 b = closed ? c[(k + 1) % count] : c[std::min(k + 1, count - 1)];
        tangent[k] = glm::normalize(b - a);
    }
    glm::vec3 seed = std::abs(tangent[0].y) < 0.9f ? kUp : glm::vec3(1.0f, 0.0f, 0.0f);
    normal[0] = glm::normalize(seed - tangent[0] * glm::dot(seed, tangent[0]));
    for (size_t k = 1; k < count; ++k) {
        const glm::vec3 p = normal[k - 1] - tangent[k] * glm::dot(normal[k - 1], tangent[k]);
        normal[k] = glm::normalize(p);
    }
    if (closed) { // the twist between the last frame carried round and the first, spread along the tube
        glm::vec3 back = normal[count - 1] - tangent[0] * glm::dot(normal[count - 1], tangent[0]);
        back = glm::normalize(back);
        const float twist = std::atan2(glm::dot(glm::cross(back, normal[0]), tangent[0]), glm::dot(back, normal[0]));
        for (size_t k = 0; k < count; ++k) {
            const float a = twist * float(k) / float(count);
            const glm::vec3 b = glm::cross(tangent[k], normal[k]);
            normal[k] = normal[k] * std::cos(a) + b * std::sin(a);
        }
    }
    std::vector<uint32_t> loops;
    for (size_t k = 0; k < count; ++k) {
        loops.push_back(uint32_t(L.m.positions.size()));
        const glm::vec3 b = glm::cross(tangent[k], normal[k]);
        for (int j = 0; j < m; ++j) {
            const float a = kTau * float(j) / float(m);
            L.m.positions.push_back(c[k] + r * (std::cos(a) * normal[k] + std::sin(a) * b));
        }
    }
    const size_t spans = closed ? count : count - 1;
    // Wound by the frames (around, then along the tube: outwards), not by the shape, so a tight bend at an extreme
    // setting can't turn one quad over.
    for (size_t k = 0; k < spans; ++k) {
        const uint32_t ra = loops[k], rb = loops[(k + 1) % count];
        for (int j = 0; j < m; ++j) {
            const uint32_t j1 = uint32_t((j + 1) % m);
            L.quadAsIs(ra + uint32_t(j), ra + j1, rb + j1, rb + uint32_t(j), 1);
        }
    }
    if (!closed) {
        L.fan(loops.front(), m, L.point(c.front()), 2, -tangent.front());
        L.fan(loops.back(), m, L.point(c.back()), 3, tangent.back());
    }
    return L.finish();
}

Mesh coil(const PrimitiveSpec& s) {
    const float half = 0.5f * s.size, wire = s.radius2 * half, r = s.radius * half, h = s.height * s.size;
    const int points = s.count * s.segments;
    std::vector<glm::vec3> c;
    for (int k = 0; k <= points; ++k) {
        const float t = float(k) / float(points), a = kTau * float(s.count) * t;
        c.push_back({r * std::cos(a), -0.5f * h + wire + (h - 2.0f * wire) * t, -r * std::sin(a)});
    }
    return sweepTube(c, false, wire, s.rings);
}

Mesh knot(const PrimitiveSpec& s) {
    // A (p, q) torus knot: p times round the axis, q times through the hole; its centre line in the box less the tube.
    const float half = 0.5f * s.size, tube = s.radius2 * half, reach = half - tube;
    const float big = 0.62f * reach, small = 0.38f * reach;
    std::vector<glm::vec3> c;
    for (int k = 0; k < s.segments; ++k) {
        const float t = kTau * float(k) / float(s.segments);
        const float rr = big + small * std::cos(float(s.count2) * t);
        c.push_back({rr * std::cos(float(s.count) * t), -small * std::sin(float(s.count2) * t), -rr * std::sin(float(s.count) * t)});
    }
    return sweepTube(c, true, tube, s.rings);
}

Mesh link(const PrimitiveSpec& s) {
    // A stadium (two half circles joined by straights) in the XY plane, long along Y, swept with the wire.
    const float half = 0.5f * s.size, wire = s.radius2 * half;
    const float w = s.radius * half - wire, straight = std::max(0.0f, s.height * half - wire - w);
    const float around = kPi * w, total = 2.0f * around + 4.0f * straight;
    std::vector<glm::vec3> c;
    for (int k = 0; k < s.segments; ++k) {
        float d = total * float(k) / float(s.segments);
        glm::vec3 p;
        if (d < 2.0f * straight) p = {w, -straight + d, 0.0f};
        else if ((d -= 2.0f * straight) < around) p = {w * std::cos(d / w), straight + w * std::sin(d / w), 0.0f};
        else if ((d -= around) < 2.0f * straight) p = {-w, straight - d, 0.0f};
        else {
            d -= 2.0f * straight;
            p = {w * std::cos(kPi + d / w), -straight + w * std::sin(kPi + d / w), 0.0f};
        }
        c.push_back(p);
    }
    return sweepTube(c, true, wire, s.rings);
}

Mesh arch(const PrimitiveSpec& s) {
    // A rectangle (`rings` cells a side) swept up the right leg, over a half circle and down the left leg, in the XY
    // plane; the feet are grids. Groups: outside 1, inside 2, faces 3, feet 4.
    Lathe L;
    const float ro = s.radius * s.size * 0.5f, ri = ro * s.radius2, depth = s.height * s.size, leg = s.amount * ro;
    const float lift = -0.5f * (ro - leg); // centres the box from the feet to the crown
    const int k = s.rings;
    struct Station {
        glm::vec2 origin, dir; // the section's point at radius rho is origin + dir * rho
    };
    std::vector<Station> path;
    const float step = kPi * 0.5f * (ro + ri) / float(s.segments);
    const int legSpans = leg > 0.0f ? std::max(1, int(std::lround(leg / step))) : 0;
    for (int i = 0; i < legSpans; ++i) path.push_back({{0.0f, -leg + leg * float(i) / float(legSpans)}, {1.0f, 0.0f}});
    for (int i = 0; i <= s.segments; ++i) {
        const float a = kPi * float(i) / float(s.segments);
        path.push_back({{0.0f, 0.0f}, {std::cos(a), std::sin(a)}});
    }
    for (int i = 1; i <= legSpans; ++i) path.push_back({{0.0f, -leg * float(i) / float(legSpans)}, {-1.0f, 0.0f}});
    // The section, around: the back edge (z -depth/2) outwards, the outer edge, the front edge inwards, the inner.
    std::vector<glm::vec2> section; // (rho, z)
    for (int i = 0; i < k; ++i) section.push_back({glm::mix(ri, ro, float(i) / float(k)), -0.5f * depth});
    for (int i = 0; i < k; ++i) section.push_back({ro, glm::mix(-0.5f * depth, 0.5f * depth, float(i) / float(k))});
    for (int i = 0; i < k; ++i) section.push_back({glm::mix(ro, ri, float(i) / float(k)), 0.5f * depth});
    for (int i = 0; i < k; ++i) section.push_back({ri, glm::mix(0.5f * depth, -0.5f * depth, float(i) / float(k))});
    const int m = 4 * k;
    auto place = [&](const Station& st, const glm::vec2& rz) {
        const glm::vec2 p = st.origin + st.dir * rz.x;
        return glm::vec3(p.x, p.y + lift, rz.y);
    };
    std::vector<uint32_t> loops;
    for (const Station& st : path) {
        loops.push_back(uint32_t(L.m.positions.size()));
        for (const glm::vec2& rz : section) L.m.positions.push_back(place(st, rz));
    }
    for (size_t p = 0; p + 1 < path.size(); ++p) {
        const glm::vec3 dir(0.5f * (path[p].dir + path[p + 1].dir), 0.0f);
        for (int j = 0; j < m; ++j) {
            const int side = j / k; // 0 back, 1 outside, 2 front, 3 inside
            const glm::vec3 out = side == 0 ? glm::vec3(0.0f, 0.0f, -1.0f) : side == 1 ? dir : side == 2 ? glm::vec3(0.0f, 0.0f, 1.0f) : -dir;
            const uint32_t j1 = uint32_t((j + 1) % m), a = loops[p], b = loops[p + 1];
            L.quad(a + uint32_t(j), a + j1, b + j1, b + uint32_t(j), side == 1 ? 1u : side == 3 ? 2u : 3u, out);
        }
    }
    for (int end = 0; end < 2; ++end) { // the feet: a (k+1)^2 grid on the section, its border the loop
        const Station& st = end ? path.back() : path.front();
        const uint32_t loop = end ? loops.back() : loops.front();
        auto border = [&](int i, int j) -> int { // grid (i along rho, j along z) on the border: its loop index
            if (j == 0) return i;
            if (i == k) return k + j;
            if (j == k) return 2 * k + (k - i);
            return (3 * k + (k - j)) % m;
        };
        std::vector<uint32_t> grid(size_t((k + 1) * (k + 1)));
        for (int j = 0; j <= k; ++j)
            for (int i = 0; i <= k; ++i) {
                const bool onBorder = i == 0 || j == 0 || i == k || j == k;
                grid[size_t(j * (k + 1) + i)] =
                    onBorder ? loop + uint32_t(border(i, j))
                             : L.point(place(st, {glm::mix(ri, ro, float(i) / float(k)), glm::mix(-0.5f * depth, 0.5f * depth, float(j) / float(k))}));
            }
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < k; ++i)
                L.quad(grid[size_t(j * (k + 1) + i)], grid[size_t(j * (k + 1) + i + 1)], grid[size_t((j + 1) * (k + 1) + i + 1)],
                       grid[size_t((j + 1) * (k + 1) + i)], 4, kDown);
    }
    return L.finish();
}

// The surface of the box of grid lines xs x ys x zs (ascending), every point moved by `place`, wound to face out
// along its side of the box; `group(side, centre)` names each quad's face group (side 0..5: -X +X -Y +Y -Z +Z, centre
// the quad's middle on the grid box).
Mesh boxGrid(const std::array<std::vector<float>, 3>& g, const std::function<glm::vec3(const glm::vec3&)>& place,
             const std::function<uint32_t(int, const glm::vec3&)>& group) {
    Lathe L;
    const int nx = int(g[0].size()) - 1, ny = int(g[1].size()) - 1, nz = int(g[2].size()) - 1;
    std::vector<uint32_t> idx(size_t((nx + 1) * (ny + 1) * (nz + 1)), ~0u);
    auto at = [&](int i, int j, int k) {
        uint32_t& id = idx[size_t((k * (ny + 1) + j) * (nx + 1) + i)];
        if (id == ~0u) id = L.point(place({g[0][size_t(i)], g[1][size_t(j)], g[2][size_t(k)]}));
        return id;
    };
    const int n[3] = {nx, ny, nz};
    for (int axis = 0; axis < 3; ++axis) {
        const int u = (axis + 1) % 3, v = (axis + 2) % 3;
        for (int side = 0; side < 2; ++side) {
            glm::vec3 out(0.0f);
            out[axis] = side ? 1.0f : -1.0f;
            for (int a = 0; a < n[u]; ++a)
                for (int b = 0; b < n[v]; ++b) {
                    int c[4][3];
                    const int du[4] = {0, 1, 1, 0}, dv[4] = {0, 0, 1, 1};
                    for (int k = 0; k < 4; ++k) {
                        c[k][axis] = side ? n[axis] : 0;
                        c[k][u] = a + du[k];
                        c[k][v] = b + dv[k];
                    }
                    glm::vec3 mid;
                    mid[axis] = g[size_t(axis)][size_t(c[0][axis])];
                    mid[u] = 0.5f * (g[size_t(u)][size_t(a)] + g[size_t(u)][size_t(a + 1)]);
                    mid[v] = 0.5f * (g[size_t(v)][size_t(b)] + g[size_t(v)][size_t(b + 1)]);
                    uint32_t q[4]; // (made in order: the same indices from every compiler)
                    for (int k = 0; k < 4; ++k) q[k] = at(c[k][0], c[k][1], c[k][2]);
                    L.quad(q[0], q[1], q[2], q[3], group(axis * 2 + side, mid), out);
                }
        }
    }
    return L.finish();
}

// Grid lines from -e to e: `cells` even ones across the flat middle (-inner..inner), and `band` more on each side,
// spaced so that a point pushed out from the inner box onto the rounding is at even angles.
std::vector<float> roundedLines(float e, float inner, int cells, int band) {
    std::vector<float> lines;
    const float b = e - inner;
    for (int i = 0; i < band; ++i) lines.push_back(-(inner + b * std::tan(0.25f * kPi * float(band - i) / float(band))));
    for (int c = 0; c <= cells; ++c) lines.push_back(glm::mix(-inner, inner, float(c) / float(cells)));
    for (int i = band - 1; i >= 0; --i) lines.push_back(inner + b * std::tan(0.25f * kPi * float(band - i) / float(band)));
    lines.front() = -e; // (exactly: tan(pi/4) rounds)
    lines.back() = e;
    return lines;
}

// Cells across each side: `cells` across the longest, the others in proportion (at least one).
int cellsFor(float extent, float longest, int cells) { return std::max(1, int(std::lround(float(cells) * extent / std::max(longest, 1e-12f)))); }

Mesh roundedBox(const PrimitiveSpec& s) {
    const glm::vec3 e(0.5f * s.size, 0.5f * s.height * s.size, 0.5f * s.radius * s.size);
    const float b = s.amount * std::min({e.x, e.y, e.z});
    const glm::vec3 inner = e - glm::vec3(b);
    const float longest = std::max({inner.x, inner.y, inner.z});
    std::array<std::vector<float>, 3> g;
    for (int a = 0; a < 3; ++a) g[size_t(a)] = roundedLines(e[a], inner[a], cellsFor(inner[a], longest, s.rings), s.count);
    auto place = [&](const glm::vec3& p) {
        const glm::vec3 c = glm::clamp(p, -inner, inner);
        return c + glm::normalize(p - c) * b;
    };
    auto group = [&](int side, const glm::vec3& mid) -> uint32_t { // flat sides 1-6, the rounding 7
        const int axis = side / 2;
        for (int a = 0; a < 3; ++a)
            if (a != axis && std::abs(mid[a]) > inner[a]) return 7;
        return uint32_t(side + 1);
    };
    return boxGrid(g, place, group);
}

Mesh taperedBox(const PrimitiveSpec& s) {
    const glm::vec3 e(0.5f * s.size, 0.5f * s.height * s.size, 0.5f * s.radius * s.size);
    const float longest = std::max({e.x, e.y, e.z});
    std::array<std::vector<float>, 3> g;
    for (int a = 0; a < 3; ++a) {
        const int cells = cellsFor(e[a], longest, s.rings);
        for (int c = 0; c <= cells; ++c) g[size_t(a)].push_back(glm::mix(-e[a], e[a], float(c) / float(cells)));
    }
    auto place = [&](const glm::vec3& p) {
        const float k = glm::mix(1.0f, s.amount, (p.y + e.y) / (2.0f * e.y));
        return glm::vec3(p.x * k, p.y, p.z * k);
    };
    return boxGrid(g, place, [](int side, const glm::vec3&) { return uint32_t(side + 1); });
}

// The 2D region of cells (the grid of lines xs x ys, cell (i, j) in it when filled(i, j)) extruded along Z from
// -depth/2 to depth/2, every span cut into pieces about `edge` long. The region must be one piece whose cells never
// touch only at a corner. Groups: front 1, back 2, walls facing up 3, down 4, -X 5, +X 6.
Mesh cellSolid(const std::vector<float>& xs, const std::vector<float>& ys, const std::function<bool(int, int)>& filled,
               float depth, float edge) {
    Lathe L;
    auto refine = [edge](const std::vector<float>& lines, std::vector<int>& parent) {
        std::vector<float> out{lines.front()};
        for (size_t i = 0; i + 1 < lines.size(); ++i) {
            const int pieces = std::max(1, int(std::lround((lines[i + 1] - lines[i]) / edge)));
            for (int p = 1; p <= pieces; ++p) {
                out.push_back(glm::mix(lines[i], lines[i + 1], float(p) / float(pieces)));
                parent.push_back(int(i));
            }
        }
        return out;
    };
    std::vector<int> px, py;
    const std::vector<float> fx = refine(xs, px), fy = refine(ys, py);
    const int nx = int(fx.size()) - 1, ny = int(fy.size()) - 1;
    const int nz = std::max(1, int(std::lround(depth / edge)));
    auto in = [&](int i, int j) { return i >= 0 && j >= 0 && i < nx && j < ny && filled(px[size_t(i)], py[size_t(j)]); };
    std::unordered_map<uint64_t, uint32_t> ids;
    auto at = [&](int i, int j, int l) {
        const uint64_t key = (uint64_t(uint32_t(i)) << 40) | (uint64_t(uint32_t(j)) << 20) | uint64_t(uint32_t(l));
        auto [it, added] = ids.try_emplace(key, 0u);
        if (added) it->second = L.point({fx[size_t(i)], fy[size_t(j)], glm::mix(-0.5f * depth, 0.5f * depth, float(l) / float(nz))});
        return it->second;
    };
    // (Each quad's corners are made in order, so every compiler numbers the points the same.)
    auto quad = [&](const int (&c)[4][3], uint32_t group, const glm::vec3& out) {
        uint32_t q[4];
        for (int k = 0; k < 4; ++k) q[k] = at(c[k][0], c[k][1], c[k][2]);
        L.quad(q[0], q[1], q[2], q[3], group, out);
    };
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            if (!in(i, j)) continue;
            quad({{i, j, nz}, {i + 1, j, nz}, {i + 1, j + 1, nz}, {i, j + 1, nz}}, 1, {0.0f, 0.0f, 1.0f});
            quad({{i, j, 0}, {i + 1, j, 0}, {i + 1, j + 1, 0}, {i, j + 1, 0}}, 2, {0.0f, 0.0f, -1.0f});
            struct Wall {
                int di, dj;     // the neighbour
                int ai, aj, bi, bj; // the shared edge's ends, from (i, j)
                glm::vec3 out;
                uint32_t group;
            };
            const Wall walls[4] = {{0, 1, 0, 1, 1, 1, {0, 1, 0}, 3}, {0, -1, 0, 0, 1, 0, {0, -1, 0}, 4},
                                   {-1, 0, 0, 0, 0, 1, {-1, 0, 0}, 5}, {1, 0, 1, 0, 1, 1, {1, 0, 0}, 6}};
            for (const Wall& w : walls) {
                if (in(i + w.di, j + w.dj)) continue;
                for (int l = 0; l < nz; ++l)
                    quad({{i + w.ai, j + w.aj, l}, {i + w.bi, j + w.bj, l}, {i + w.bi, j + w.bj, l + 1}, {i + w.ai, j + w.aj, l + 1}},
                         w.group, w.out);
            }
        }
    return L.finish();
}

Mesh cellShape(const PrimitiveSpec& s) {
    const float size = s.size, w = s.radius * size, h = s.height * size, edge = size / float(s.segments);
    if (s.type == "stairs") { // steps rising to +X: column i is i + 1 steps tall
        std::vector<float> xs, ys;
        for (int i = 0; i <= s.count; ++i) {
            xs.push_back(glm::mix(-0.5f * size, 0.5f * size, float(i) / float(s.count)));
            ys.push_back(glm::mix(-0.5f * h, 0.5f * h, float(i) / float(s.count)));
        }
        return cellSolid(xs, ys, [](int i, int j) { return j <= i; }, w, edge);
    }
    const float t = s.amount * h;
    const float x0 = -0.5f * w, x1 = 0.5f * w, y0 = -0.5f * h, y1 = 0.5f * h;
    if (s.type == "ibeam") { // flanges top and bottom, a web between
        const float web = std::min(t, 0.8f * w);
        return cellSolid({x0, -0.5f * web, 0.5f * web, x1}, {y0, y0 + t, y1 - t, y1}, [](int i, int j) { return j != 1 || i == 1; },
                         size, edge);
    }
    if (s.type == "angle") { // an L: the foot along X, the upright at -X
        const float tx = std::min(t, 0.9f * w);
        return cellSolid({x0, x0 + tx, x1}, {y0, y0 + t, y1}, [](int i, int j) { return j == 0 || i == 0; }, size, edge);
    }
    // channel: a U open at the top
    const float tx = std::min(t, 0.45f * w);
    return cellSolid({x0, x0 + tx, x1 - tx, x1}, {y0, y0 + t, y1}, [](int i, int j) { return j == 0 || i != 1; }, size, edge);
}

// The pack's settings: which a kind uses, their names, ranges, and the Low-poly / Dense values.
struct Kind {
    const char* type;
    const char* label;
    const char* group;
};
const Kind kKinds[] = {
    {"roundedbox", "Rounded Box", "Rounded"},  {"roundedcylinder", "Rounded Cylinder", "Rounded"},
    {"dome", "Dome", "Rounded"},               {"bowl", "Bowl", "Rounded"},
    {"egg", "Egg", "Rounded"},                 {"taperedbox", "Tapered Box", "Hard surface"},
    {"prism", "Prism", "Hard surface"},        {"star", "Star", "Hard surface"},
    {"gear", "Gear", "Hard surface"},          {"arch", "Arch", "Hard surface"},
    {"stairs", "Stairs", "Hard surface"},      {"ibeam", "I-Beam", "Hard surface"},
    {"angle", "L-Beam", "Hard surface"},        {"channel", "U-Channel", "Hard surface"},
    {"thread", "Threaded Rod", "Curves"},      {"coil", "Coil", "Curves"},
    {"knot", "Knot", "Curves"},                {"link", "Chain Link", "Curves"},
};

const Kind* findKind(const std::string& type) {
    for (const Kind& k : kKinds)
        if (type == k.type) return &k;
    return nullptr;
}

bool cellKind(const std::string& t) { return t == "stairs" || t == "ibeam" || t == "angle" || t == "channel"; }

} // namespace

bool isPackType(const std::string& type) { return findKind(type) != nullptr; }

const char* packLabel(const std::string& type) {
    const Kind* k = findKind(type);
    return k ? k->label : "Primitive";
}

std::vector<PrimitiveGroup> packGroups() {
    std::vector<PrimitiveGroup> groups;
    for (const Kind& k : kKinds) {
        if (groups.empty() || std::string(groups.back().label) != k.group) groups.push_back({k.group, {}});
        groups.back().types.push_back(k.type);
    }
    return groups;
}

PrimitiveControls packControls(const std::string& t) {
    PrimitiveControls c;
    c.axis = true;
    c.radius = c.height = true;
    c.segmentsMin = 3;
    c.segmentsMax = 128;
    auto caps = [&c](bool quad) {
        c.caps = true;
        c.capsMin = 1;
        c.quadCaps = quad;
    };
    if (t == "roundedbox" || t == "taperedbox") {
        c.segments = false;
        c.rings = true;
        c.ringsLabel = "Cells %d";
        c.radiusLabel = "Depth %.2f";
        c.amount = true;
        if (t == "roundedbox") {
            c.count = true;
            c.countLabel = "Bevel steps %d";
            c.countMin = 1;
            c.countMax = 12;
            c.amountLabel = "Bevel %.2f";
            c.amountMin = 0.02f;
            c.amountMax = 0.9f;
        } else {
            c.amountLabel = "Top size %.2f";
            c.amountMin = 0.05f;
            c.amountMax = 1.0f;
        }
    } else if (t == "roundedcylinder") {
        c.rings = true;
        caps(true);
        c.count = true;
        c.countLabel = "Bevel steps %d";
        c.countMin = 1;
        c.countMax = 12;
        c.amount = true;
        c.amountLabel = "Bevel %.2f";
        c.amountMin = 0.02f;
        c.amountMax = 0.95f;
    } else if (t == "dome" || t == "bowl" || t == "egg") {
        c.rings = true;
        c.ringsMin = t == "egg" ? 3 : 2;
        if (t == "dome") caps(true);
        if (t != "dome") {
            c.amount = true;
            c.amountLabel = t == "bowl" ? "Wall %.2f" : "Taper %.2f";
            c.amountMin = t == "bowl" ? 0.02f : 0.0f;
            c.amountMax = t == "bowl" ? 0.5f : 0.6f;
        }
    } else if (t == "prism" || t == "star" || t == "gear") {
        c.segmentsLabel = "Cells %d";
        c.segmentsMin = t == "gear" ? 2 : 1;
        c.segmentsMax = t == "prism" ? 32 : t == "star" ? 16 : 8;
        c.rings = true;
        caps(false);
        c.count = true;
        c.countLabel = t == "prism" ? "Sides %d" : t == "star" ? "Points %d" : "Teeth %d";
        c.countMin = t == "gear" ? 6 : 3;
        c.countMax = t == "prism" ? 12 : t == "star" ? 16 : 48;
        c.radius2 = true;
        c.radius2Label = t == "star" ? "Inner radius %.2f" : "Hole %.2f";
        c.radius2Min = t == "star" ? 0.1f : 0.0f;
        c.radius2Max = t == "star" ? 0.95f : 0.9f;
        if (t == "gear") {
            c.amount = true;
            c.amountLabel = "Tooth depth %.2f";
            c.amountMin = 0.05f;
            c.amountMax = 0.5f;
        }
    } else if (t == "thread") {
        c.segmentsMin = 8;
        c.rings = true;
        c.ringsMin = 4;
        c.ringsMax = 256;
        caps(false);
        c.count = true;
        c.countLabel = "Turns %d";
        c.countMin = 1;
        c.countMax = 32;
        c.amount = true;
        c.amountLabel = "Thread depth %.2f";
        c.amountMin = 0.02f;
        c.amountMax = 0.4f;
    } else if (t == "coil" || t == "knot" || t == "link") {
        c.rings = true;
        c.ringsMin = 3;
        c.ringsMax = 32;
        c.radius2 = true;
        c.radius2Label = t == "knot" ? "Tube radius %.2f" : "Wire radius %.2f";
        c.radius2Min = t == "knot" ? 0.03f : 0.02f;
        c.radius2Max = t == "knot" ? 0.25f : 0.4f;
        if (t == "coil") {
            c.segmentsMin = 6;
            c.segmentsMax = 64;
            c.count = true;
            c.countLabel = "Turns %d";
            c.countMin = 1;
            c.countMax = 24;
        } else if (t == "knot") {
            c.radius = c.height = false;
            c.segmentsMin = 24;
            c.segmentsMax = 512;
            c.count = c.count2 = true;
            c.countLabel = "Loops %d";
            c.countMin = 2;
            c.countMax = 9;
            c.count2Label = "Twists %d";
            c.count2Min = 1;
            c.count2Max = 15;
        } else {
            c.segmentsMin = 8;
            c.radiusLabel = "Width %.2f";
            c.radiusMin = 0.1f;
            c.heightLabel = "Length %.2f";
            c.heightMin = 0.1f;
        }
    } else if (t == "arch") {
        c.segmentsMin = 4;
        c.rings = true;
        c.ringsLabel = "Cells %d";
        c.ringsMax = 16;
        c.radius2 = true;
        c.radius2Label = "Inner radius %.2f";
        c.radius2Min = 0.1f;
        c.radius2Max = 0.95f;
        c.heightLabel = "Depth %.2f";
        c.amount = true;
        c.amountLabel = "Legs %.2f";
        c.amountMin = 0.0f;
        c.amountMax = 1.0f;
    } else if (cellKind(t)) {
        c.segmentsLabel = "Cells %d";
        c.segmentsMin = 1;
        c.segmentsMax = 64;
        c.radiusLabel = "Width %.2f";
        if (t == "stairs") {
            c.count = true;
            c.countLabel = "Steps %d";
            c.countMin = 1;
            c.countMax = 32;
        } else {
            c.amount = true;
            c.amountLabel = "Thickness %.2f";
            c.amountMin = 0.05f;
            c.amountMax = 0.45f;
        }
    }
    return c;
}

void packDefaults(PrimitiveSpec& s, bool low) {
    const std::string& t = s.type;
    s.radius = 1.0f;
    s.radius2 = 0.0f;
    s.height = 1.0f;
    s.caps = 1;
    s.quadCaps = false;
    s.count = s.count2 = 0;
    s.amount = 0.0f;
    if (t == "roundedbox") {
        s.rings = low ? 1 : 16;
        s.count = low ? 2 : 6;
        s.amount = 0.25f;
    } else if (t == "taperedbox") {
        s.rings = low ? 1 : 24;
        s.amount = 0.5f;
    } else if (t == "roundedcylinder") {
        s.segments = low ? 12 : 48;
        s.rings = low ? 1 : 12;
        s.caps = low ? 1 : 4;
        s.quadCaps = low;
        s.count = low ? 2 : 6;
        s.amount = 0.3f;
        s.radius = 0.8f;
        s.height = 0.6f;
    } else if (t == "dome") {
        s.segments = low ? 12 : 48;
        s.rings = low ? 3 : 16;
        s.caps = low ? 1 : 4;
        s.quadCaps = low;
        s.height = 0.5f;
    } else if (t == "bowl") {
        s.segments = low ? 12 : 48;
        s.rings = low ? 3 : 16;
        s.height = 0.5f;
        s.amount = 0.1f;
    } else if (t == "egg") {
        s.segments = low ? 12 : 48;
        s.rings = low ? 6 : 32;
        s.radius = 0.7f;
        s.amount = 0.25f;
    } else if (t == "prism") {
        s.count = 6;
        s.segments = low ? 1 : 8;
        s.rings = low ? 1 : 16;
        s.caps = low ? 1 : 4;
        s.height = 0.6f;
    } else if (t == "star") {
        s.count = 5;
        s.radius2 = 0.5f;
        s.segments = low ? 1 : 4;
        s.rings = low ? 1 : 8;
        s.caps = low ? 1 : 4;
        s.height = 0.25f;
    } else if (t == "gear") {
        s.count = 16;
        s.amount = 0.15f;
        s.radius2 = 0.3f;
        s.segments = low ? 2 : 4;
        s.rings = low ? 1 : 6;
        s.caps = low ? 1 : 3;
        s.height = 0.3f;
    } else if (t == "thread") {
        s.count = 6;
        s.amount = 0.15f;
        s.segments = low ? 16 : 48;
        s.rings = low ? 24 : 96;
        s.caps = low ? 1 : 3;
        s.radius = 0.4f;
    } else if (t == "coil") {
        s.count = 5;
        s.segments = low ? 8 : 32;
        s.rings = low ? 6 : 12;
        s.radius = 0.75f;
        s.radius2 = 0.12f;
    } else if (t == "knot") {
        s.count = 2;
        s.count2 = 3;
        s.segments = low ? 64 : 256;
        s.rings = low ? 6 : 12;
        s.radius2 = 0.15f;
    } else if (t == "link") {
        s.segments = low ? 16 : 64;
        s.rings = low ? 6 : 16;
        s.radius = 0.6f;
        s.radius2 = 0.15f;
    } else if (t == "arch") {
        s.segments = low ? 8 : 48;
        s.rings = low ? 1 : 4;
        s.radius2 = 0.6f;
        s.height = 0.4f;
        s.amount = 0.5f;
    } else if (t == "stairs") {
        s.count = 5;
        s.segments = low ? 1 : 32;
        s.radius = 0.6f;
    } else if (cellKind(t)) {
        s.segments = low ? 1 : 32;
        s.radius = 0.6f;
        s.amount = 0.15f;
        if (t == "angle") s.height = 0.6f;
    }
}

void clampPack(PrimitiveSpec& s) {
    const PrimitiveControls c = packControls(s.type);
    auto fin = [](float v, float fallback) { return std::isfinite(v) ? v : fallback; };
    s.segments = std::clamp(s.segments, c.segmentsMin, c.segmentsMax);
    s.rings = std::clamp(s.rings, c.ringsMin, c.ringsMax);
    s.caps = std::clamp(s.caps, c.capsMin, 8);
    s.count = c.count ? std::clamp(s.count, c.countMin, c.countMax) : 0;
    s.count2 = c.count2 ? std::clamp(s.count2, c.count2Min, c.count2Max) : 0;
    s.amount = c.amount ? std::clamp(fin(s.amount, c.amountMin), c.amountMin, c.amountMax) : 0.0f;
    s.radius = std::clamp(fin(s.radius, 1.0f), c.radiusMin, 1.0f);
    s.radius2 = c.radius2 ? std::clamp(fin(s.radius2, c.radius2Min), c.radius2Min, c.radius2Max) : 0.0f;
    s.height = std::clamp(fin(s.height, 1.0f), c.heightMin, 1.0f);
    if (!c.quadCaps) s.quadCaps = false;
    if (s.quadCaps) s.segments = std::max(4, (s.segments + 2) / 4 * 4);
    if (s.type == "thread") s.rings = std::max(s.rings, std::min(c.ringsMax, 4 * s.count)); // enough rings to draw each turn
    if (s.type == "coil") { // turns apart (a gap between the wire's turns), round an open middle, inside the box
        s.radius2 = std::min(s.radius2, 2.0f * s.height / (2.0f + 2.2f * float(s.count)));
        s.radius2 = std::max(s.radius2, 0.005f);
        s.radius = std::clamp(s.radius, 1.5f * s.radius2, 1.0f - s.radius2);
    }
    if (s.type == "knot")
        while (std::gcd(s.count, s.count2) != 1) s.count2 = s.count2 >= c.count2Max ? 1 : s.count2 + 1; // one strand
    if (s.type == "link") {
        s.radius2 = std::min(s.radius2, 0.45f * s.radius); // an open middle
        s.height = std::max(s.height, s.radius);           // as long as it is wide, at least
    }
}

Mesh makePack(const PrimitiveSpec& s) {
    const std::string& t = s.type;
    if (t == "roundedbox") return roundedBox(s);
    if (t == "taperedbox") return taperedBox(s);
    if (t == "roundedcylinder") return roundedCylinder(s);
    if (t == "dome") return dome(s);
    if (t == "bowl") return bowl(s);
    if (t == "egg") return egg(s);
    if (t == "prism") return prism(s);
    if (t == "star") return star(s);
    if (t == "gear") return gear(s);
    if (t == "thread") return thread(s);
    if (t == "coil") return coil(s);
    if (t == "knot") return knot(s);
    if (t == "link") return link(s);
    if (t == "arch") return arch(s);
    return cellShape(s);
}

} // namespace sf::primitive_detail
