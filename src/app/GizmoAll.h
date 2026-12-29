// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Transform gizmo's All mode (Shift+W; fenix on Discord's idea): move, rotate and scale handles at once. Where the
// handles sit, in arrow lengths from the pivot, and which one a point on screen picks. The look follows fenix's design
// (separated handles, clean rings and arrows, nothing piled on the centre): each axis is a thin shaft with its scale
// ball part way out and the move cone at its end, well inside the rings (hidden while the axis points at the viewer);
// the plane squares between the shafts; four small corner triangles on the screen diagonals, inside the rings, that move
// freely in the view plane (fenix's zeta gizmo: the arrows move along their axes, the corners move in space); then the
// rings, the view ring, and outermost a thin full ring that scales evenly (four tabs on the screen diagonals until
// 0.16.16). With "Arrows outside" the arrow heads stand beyond that outer ring too, as in fenix's design. Nothing
// overlaps at any zoom or UI scale. Pure arithmetic (no ImGui), so the priorities can be
// unit tested.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sf {

namespace gizmo_all {

constexpr float kShaftLo = 0.16f, kShaftHi = 0.66f; // the arrows (their heads go on, on screen; the rings are at 1)
constexpr float kShaftHiOut = 1.5f; // ("Arrows outside": the heads start past the outer ring at kTabs, tips ~1.64)
constexpr float kHeadPx = 15.0f;
constexpr float kPlaneLo = 0.26f, kPlaneHi = 0.4f;  // the plane squares, between the arrows
constexpr float kBall = 0.42f;                      // the scale balls, on the shafts before the heads
constexpr float kBallMin = 0.6f;                    // ...shown while the axis is at least this long on screen
constexpr float kBallPx = 6.0f;                     // radius
constexpr float kViewRing = 1.3f;
constexpr float kTabs = 1.44f;                      // the outer even-scale ring's radius
constexpr float kCentrePx = 12.0f;                  // the free-move centre
constexpr float kCorner = 0.86f, kCornerPx = 11.0f; // the free-move corner triangles: radius (inside the rings), pick radius
constexpr float kPickPx = 8.0f;
// Pick clarity: a ring seen (nearly) edge-on is a bar across the centre that the arrows, balls and squares lie over,
// and an arrow pointing (nearly) at the viewer is a stub on the centre. Neither is a good target, so they step back:
// the ring fades and cannot be picked within kRingFadeDeg of edge-on, picks only by its rim (beyond the arrow heads
// and their pick distance) up to kRingRimDeg, and the arrow fades within kArrowFadeDeg of the view direction. (Rotate
// about a faded ring's axis with the Rotate tool, or turn the view a little.)
constexpr float kRingFadeDeg = 15.0f, kRingRimDeg = 35.0f, kArrowFadeDeg = 12.0f;
constexpr float kHintMinR = 0.8f, kHintMaxR = 1.12f; // a faded ring's hint zone: its end, from here to there (in rings' radii)
constexpr float kRimMin = 0.9f; // the rim: ring points this far (in rings' radii) from the centre on screen; the heads end at ~0.8
// An axis pointing at the viewer (every orthographic Front / Side / Top view has one) has no arrow direction on screen: its
// arrow and scale ball stand on a fixed screen diagonal instead (dragging along it moves or scales along the view). A ring
// seen edge-on (two in each of those views) gets a grab dot at each end of its line. Neither ever vanishes.
constexpr float kCapAt = 0.93f, kCapPx = 6.5f; // the ring's grab dots: radii from the centre, pick radius
constexpr float kCapAtOut = 1.7f;              // (arrows outside: past the arrow tips at ~1.64, so the dots never steal a head)

// The handles, numbered as App::GizmoHandle.
enum Handle {
    None, MoveX, MoveY, MoveZ, PlaneYZ, PlaneXZ, PlaneXY, MoveView, RotateX, RotateY, RotateZ, RotateView,
    ScaleX, ScaleY, ScaleZ, ScaleUniform
};

// The gizmo as the view shows it, in pixels (screen y grows downwards).
struct Screen {
    glm::vec2 centre{0.0f};
    float unit = 105.0f; // one arrow length on screen, face-on (the rings' radius)
    float scale = 1.0f;  // the UI scale
    bool outside = false; // the move arrows' heads stand outside the rings (layout's last argument)
    glm::vec2 corner[4];  // the free-move triangles, on the screen diagonals (0 upper right, then counter-clockwise)
    struct Axis {
        bool arrow = false;      // false: too short on screen, or faded
        bool arrowFaded = false; // pointing (nearly) at the viewer: drawn faint, never picked (its ball goes with it)
        glm::vec2 from{0.0f}, tip{0.0f};
        float depth = 0.0f;      // toward the viewer: the arrow (and ball) in front draws over the others
        float planeDepth = 0.0f; // the same for the plane square
        bool ball = false;
        glm::vec2 ballAt{0.0f};
        bool plane = false; // the square in the plane across this axis (false: seen edge-on)
        glm::vec2 quad[4];
        std::vector<glm::vec2> ring; // the ring about this axis, closed
        std::vector<bool> ringFront; // per point: on the half facing the viewer
        enum RingPick { RingFull, RingRim, RingFaded } ringPick = RingFull; // by how edge-on it is
        bool depthArrow = false;     // arrowFaded: the arrow and ball it stands in for (dFrom -> dTip, dBallAt)
        glm::vec2 dFrom{0.0f}, dTip{0.0f}, dBallAt{0.0f};
        bool capped = false;         // a faded ring: grab dots at both ends of its line
        glm::vec2 cap[2];
    } axis[3];
};

// How a ring about an axis is seen: sinEdge = |axis . toEye| is the sine of its angle from edge-on.
inline Screen::Axis::RingPick ringPickFor(float sinEdge) {
    const float deg = std::asin(std::clamp(sinEdge, 0.0f, 1.0f)) * 57.29578f;
    return deg < kRingFadeDeg ? Screen::Axis::RingFaded : deg < kRingRimDeg ? Screen::Axis::RingRim : Screen::Axis::RingFull;
}

// Whether the ring point at screen position p can be picked (the rim only, while the ring is rather edge-on).
inline bool ringPointPicks(const Screen& s, const Screen::Axis& a, glm::vec2 p) {
    if (a.ringPick == Screen::Axis::RingFull) return true;
    return a.ringPick == Screen::Axis::RingRim && glm::length(p - s.centre) >= kRimMin * s.unit;
}

inline float segmentDistance(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 v = b - a;
    const float l2 = glm::dot(v, v);
    const float t = l2 > 0.0f ? std::clamp(glm::dot(p - a, v) / l2, 0.0f, 1.0f) : 0.0f;
    return glm::length(p - (a + v * t));
}

inline bool insideQuad(glm::vec2 p, const glm::vec2 q[4]) {
    bool in = false;
    for (int i = 0, j = 3; i < 4; j = i++)
        if ((q[i].y > p.y) != (q[j].y > p.y) && p.x < (q[j].x - q[i].x) * (p.y - q[i].y) / (q[j].y - q[i].y) + q[i].x)
            in = !in;
    return in;
}

// A point on the outer ring at screen diagonal k (0 upper right, then counter-clockwise): where UI tests grab it.
inline glm::vec2 tabPoint(const Screen& s, int k) {
    const float t = 0.7853982f + float(k) * 1.5707963f, r = kTabs * s.unit;
    return s.centre + glm::vec2(r * std::cos(t), -r * std::sin(t));
}

// The free-move corner triangle at screen diagonal k (0 upper right, then counter-clockwise).
inline glm::vec2 cornerPoint(const Screen& s, int k) {
    const float t = 0.7853982f + float(k) * 1.5707963f, r = kCorner * s.unit;
    return s.centre + glm::vec2(r * std::cos(t), -r * std::sin(t));
}

// The gizmo at pivot c with axes f (columns), L world units to an arrow's length, as `project` (world point ->
// pixels, false behind the camera) shows it; toEye points at the viewer. An axis pointing at the viewer hides its
// arrow and its ball (they would sit on the centre). outside: the arrows run on to the rings and their heads stand beyond
// them (default off: the look is as it was).
template <class Project>
Screen layout(Project project, const glm::vec3& c, const glm::mat3& f, float L, const glm::vec3& toEye, float unit,
              float scale, bool outside = false) {
    Screen out;
    out.unit = unit;
    out.scale = scale;
    out.outside = outside;
    const float shaftHi = outside ? kShaftHiOut : kShaftHi;
    if (!project(c, out.centre)) return out;
    for (int k = 0; k < 4; ++k) out.corner[k] = cornerPoint(out, k);
    for (int i = 0; i < 3; ++i) {
        Screen::Axis& a = out.axis[i];
        a.depth = glm::dot(f[i], toEye);
        a.planeDepth = glm::dot(f[(i + 1) % 3] + f[(i + 2) % 3], toEye);
        glm::vec2 hi, end;
        const bool faded = std::abs(a.depth) > std::cos(kArrowFadeDeg * 0.01745329f);
        if (project(c + f[i] * (kShaftLo * L), a.from) && project(c + f[i] * (shaftHi * L), hi)) {
            const float len = glm::length(hi - a.from);
            a.arrow = !faded && len >= 10.0f * scale;
            a.arrowFaded = faded;
            if (a.arrow) a.tip = hi + (hi - a.from) / len * (kHeadPx * scale);
            else if (faded) a.tip = hi; // (no head: it may point exactly at the viewer, with no direction on screen)
        }
        a.ringPick = ringPickFor(std::abs(a.depth));
        a.ball = a.arrow && project(c + f[i] * L, end) && glm::length(end - out.centre) >= kBallMin * unit &&
                 project(c + f[i] * (kBall * L), a.ballAt);
        const glm::vec3 u = f[(i + 1) % 3], v = f[(i + 2) % 3];
        const float lo = kPlaneLo * L, top = kPlaneHi * L;
        a.plane = std::abs(glm::dot(f[i], toEye)) >= 0.15f && project(c + u * lo + v * lo, a.quad[0]) &&
                  project(c + u * top + v * lo, a.quad[1]) && project(c + u * top + v * top, a.quad[2]) &&
                  project(c + u * lo + v * top, a.quad[3]);
        for (int k = 0; k <= 64; ++k) {
            const float t = float(k) / 64.0f * 6.2831853f;
            const glm::vec3 r = u * std::cos(t) + v * std::sin(t);
            glm::vec2 p;
            if (!project(c + r * L, p)) continue;
            a.ring.push_back(p);
            a.ringFront.push_back(glm::dot(r, toEye) > -0.05f);
        }
        if (a.ringPick == Screen::Axis::RingFaded) { // grab dots on the line's two ends (where it is longest)
            float far = 0.0f;
            glm::vec2 dir(0.0f);
            for (const glm::vec2& p : a.ring)
                if (glm::length(p - out.centre) > far) {
                    far = glm::length(p - out.centre);
                    dir = (p - out.centre) / far;
                }
            a.capped = far > 4.0f * scale;
            for (int k = 0; k < 2; ++k) a.cap[k] = out.centre + dir * ((outside ? kCapAtOut : kCapAt) * unit * (k ? -1.0f : 1.0f));
        }
    }
    for (int i = 0; i < 3; ++i) { // an axis at the viewer: its arrow on the screen diagonal farthest from the other two
        Screen::Axis& a = out.axis[i];
        if (!a.arrowFaded) continue;
        glm::vec2 best(-0.70710678f, -0.70710678f);
        float bestGap = -1.0f;
        for (int q : {1, 3, 2, 0}) { // (upper left first: the Gizmo panel is at the lower left, the plane squares at the arrows' upper right)
            const float t = 0.7853982f + float(q) * 1.5707963f;
            const glm::vec2 d(std::cos(t), -std::sin(t));
            float gap = 2.0f; // (the smallest 1 - cos to a neighbour's line, either way)
            for (int j = 0; j < 3; ++j) {
                const glm::vec2 w = out.axis[j].tip - out.centre;
                if (j != i && out.axis[j].arrow && glm::length(w) > 1.0f) gap = std::min(gap, 1.0f - std::abs(glm::dot(d, glm::normalize(w))));
                if (out.axis[j].plane) { // ...and off the plane squares
                    const glm::vec2 m = (out.axis[j].quad[0] + out.axis[j].quad[2]) * 0.5f - out.centre;
                    if (glm::length(m) > 1.0f) gap = std::min(gap, 1.0f - glm::dot(d, glm::normalize(m)));
                }
            }
            if (gap > bestGap + 1e-4f) {
                bestGap = gap;
                best = d;
            }
        }
        a.depthArrow = true;
        a.dFrom = out.centre + best * (kShaftLo * unit);
        a.dTip = out.centre + best * (shaftHi * unit + kHeadPx * scale);
        a.dBallAt = out.centre + best * (kBall * unit);
    }
    return out;
}

// A faded (edge-on) ring is no handle, but the pointer resting on the end of its faint line (past the arrow heads, where
// the facing ring crosses it) is told why: its axis, or -1. That end is no handle at all (pick() leaves the facing ring's
// crossing there to the hint), so what is lit is never at odds with what the hint says.
inline int fadedRingAt(const Screen& s, glm::vec2 p) {
    const float r = glm::length(p - s.centre);
    if (r < kHintMinR * s.unit || r > kHintMaxR * s.unit) return -1;
    int axis = -1;
    float best = kPickPx * s.scale * 0.75f;
    for (int i = 0; i < 3; ++i) {
        const Screen::Axis& a = s.axis[i];
        if (a.ringPick != Screen::Axis::RingFaded) continue;
        for (size_t k = 1; k < a.ring.size(); ++k) {
            const float d = segmentDistance(p, a.ring[k - 1], a.ring[k]);
            if (d < best) {
                best = d;
                axis = i;
            }
        }
    }
    return axis;
}

// The handle under p, as the drawing stacks them: the centre and the scale balls each win anywhere on themselves;
// then an arrow on its line (over the outer ring where it crosses it); the corner triangles; the outer ring; a plane
// square anywhere inside it; an arrow within the pick distance;
// then the nearest ring (back halves count further away). Where two arrows or two squares cover each other (their
// axes in line on screen) the one in front, drawn on top, is picked.
inline Handle pick(const Screen& s, glm::vec2 p) {
    const float pickPx = kPickPx * s.scale;
    const float r = glm::length(p - s.centre);
    if (r < kCentrePx * s.scale) return MoveView;
    int ball = -1; // two balls in line on screen: the one in front, drawn on top
    for (int i = 0; i < 3; ++i) {
        const Screen::Axis& a = s.axis[i];
        const bool has = a.ball || a.depthArrow;
        if (has && glm::length(p - (a.depthArrow ? a.dBallAt : a.ballAt)) < (kBallPx + 3.0f) * s.scale &&
            (ball < 0 || a.depth > s.axis[ball].depth))
            ball = i;
    }
    if (ball >= 0) return Handle(ScaleX + ball);
    int arrow = -1;
    float arrowD = pickPx;
    for (int i = 0; i < 3; ++i) {
        if (!s.axis[i].arrow && !s.axis[i].depthArrow) continue;
        const bool dep = s.axis[i].depthArrow;
        const float d = segmentDistance(p, dep ? s.axis[i].dFrom : s.axis[i].from, dep ? s.axis[i].dTip : s.axis[i].tip);
        if (d < arrowD - 1.0f || (d < arrowD + 1.0f && arrow >= 0 && s.axis[i].depth > s.axis[arrow].depth)) {
            arrowD = std::min(d, arrowD);
            arrow = i;
        }
    }
    // On an arrow's own line the arrow wins, even where it crosses the outer ring (arrows outside: the head is past it);
    // the rest of the ring still scales evenly.
    if (arrow >= 0 && arrowD < pickPx * 0.5f) return Handle(MoveX + arrow);
    for (int i = 0; i < 3; ++i) // an edge-on ring's grab dots (past the heads with Arrows outside; an arrow's line over one wins)
        if (s.axis[i].capped)
            for (const glm::vec2& c : s.axis[i].cap)
                if (glm::length(p - c) < kCapPx * s.scale) return Handle(RotateX + i);
    for (const glm::vec2& c : s.corner) // the corner triangles: free move in the view plane, as the centre does
        if (glm::length(p - c) < kCornerPx * s.scale) return MoveView;
    if (std::abs(r - kTabs * s.unit) < pickPx * 0.75f) return ScaleUniform; // the outer ring, all the way round
    int plane = -1;
    for (int i = 0; i < 3; ++i)
        if (s.axis[i].plane && insideQuad(p, s.axis[i].quad) && (plane < 0 || s.axis[i].planeDepth > s.axis[plane].planeDepth))
            plane = i;
    if (plane >= 0) return Handle(PlaneYZ + plane);
    if (arrow >= 0) return Handle(MoveX + arrow);
    if (fadedRingAt(s, p) >= 0) return None; // the end of a faint edge-on ring: its hint, not a ring (see fadedRingAt)
    Handle best = None;
    float bestD = pickPx;
    auto consider = [&](Handle h, float d) {
        if (d < bestD) {
            bestD = d;
            best = h;
        }
    };
    for (int i = 0; i < 3; ++i) {
        const Screen::Axis& a = s.axis[i];
        for (size_t k = 1; k < a.ring.size(); ++k)
            if (ringPointPicks(s, a, a.ring[k]) && ringPointPicks(s, a, a.ring[k - 1]))
                consider(Handle(RotateX + i), segmentDistance(p, a.ring[k - 1], a.ring[k]) + (a.ringFront[k] ? 0.0f : pickPx * 0.6f));
    }
    consider(RotateView, std::abs(r - kViewRing * s.unit));
    return best;
}

// A point on axis i's faded ring where fadedRingAt says so (UI tests hover it); false when the ring is not faded.
inline bool fadedRingPoint(const Screen& s, int i, glm::vec2& out) {
    for (const glm::vec2& p : s.axis[i].ring) {
        if (glm::length(p - s.centre) < 0.95f * s.unit || fadedRingAt(s, p) != i) continue;
        if (pick(s, p) == None) {
            out = p;
            return true;
        }
    }
    return false;
}

} // namespace gizmo_all

} // namespace sf
