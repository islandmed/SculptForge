// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One dab of a brush with PlaneKernel's formula, in GLSL: the five numbers a, b, p, s, e are ScreenSculpt::packed()'s. Used by the strokes that
// wait for the mesh (Renderer.cpp, kWaitSH). Its CPU twin is ScreenSculpt::waitedMove:
// tests/test_screen_sculpt_waiting.cpp holds that against the brush itself.
#pragma once

#include "core/SculptKernel.h"

namespace sf {

static_assert(PlaneKernel::kStartDeep == 0.6f, "written out below: change both");
inline const char* kDabSH = R"(
vec3 waitCarry(vec3 t, vec3 N, vec3 S, vec3 q, float gf, float push, float pull, float steeper, float pinch, float f) {
    float up = dot(N, t);
    vec3 level = t - N * up;
    level -= S * dot(level, S);
    return t + N * (push * gf - pull * up - steeper * gf) + (q * gf - level * f) * pinch;
}
// The falloff along t, a direction on the surface (t0: the same as the stroke began). `by`: how much the place counts by where it began, and `byRise`.
float dabSlope(vec3 t, vec3 t0, vec3 o, vec3 back, float slope, float by, vec3 byRise) {
    return slope * dot(o, by == 0.0 ? t : t * (1.0 - by) + t0 * by + back * dot(byRise, t0));
}
// Moves `at`, and two directions on the surface there with it (their cross product stays its normal). from, f1, f2: all three before the stroke.
// False: out of reach.
bool dabMove(inout vec3 at, inout vec3 t1, inout vec3 t2, vec3 from, vec3 f1, vec3 f2, vec4 a, vec4 b, vec4 p, vec4 s, vec4 e) {
    vec3 o = at - a.xyz;
    float far = dot(o, o);
    if (!(far < a.w * a.w)) return false;
    vec3 N = b.xyz, S = s.xyz, away = o, back = from - at, byRise = vec3(0.0);
    float by = 0.0;
    if (p.w != 0.0 && e.w > 0.0 && e.z != 0.0) { // (Clay, far below its plane: PlaneKernel::byStart)
        float deep = dot(from - p.xyz, N), x = clamp((abs(deep) / a.w - 0.6) * 4.0, 0.0, 1.0);
        by = x * x * (3.0 - 2.0 * x);
        byRise = N * (24.0 * x * (1.0 - x) / a.w * sign(deep));
        away = o + back * by;
        far = dot(away, away);
    }
    float dist = sqrt(far), u = 1.0 - dist / a.w;
    if (!(u > 0.0)) return false;
    float g = e.x == 1.0 ? u : pow(u, e.x), f = g * g * (3.0 - 2.0 * g);
    float slope = dist > 1e-6 * a.w ? -6.0 * g * (1.0 - g) * (e.x * g / u) / (a.w * dist) : 0.0; // the falloff's, along `away`
    float share = abs(e.w), rise = e.y == 1.0 ? 1.0 : e.y == 2.0 ? f : f * f * f; // f^power = rise * f
    float h = dot(at - p.xyz, N), pull = 0.0, steeper = 0.0; // the share of the way to the plane, and by the falloff
    if (p.w != 0.0 && !(e.z * h < 0.0)) {
        float root = sqrt(f);
        if (e.w > 0.0) pull = p.w * f, steeper = p.w;
        else if (root * p.w < 1.0) pull = root * p.w, steeper = root > 1e-6 ? 0.5 * p.w / root : 0.0;
        else pull = 1.0;
        pull *= share;
        steeper *= share;
    }
    vec3 q = N * dot(o, N) - o;
    q -= S * dot(q, S);
    t1 = waitCarry(t1, N, S, q, dabSlope(t1, f1, away, back, slope, by, byRise), b.w * e.y * rise, pull, h * steeper, s.w, f);
    t2 = waitCarry(t2, N, S, q, dabSlope(t2, f2, away, back, slope, by, byRise), b.w * e.y * rise, pull, h * steeper, s.w, f);
    at += N * (b.w * rise * f - h * pull) + q * (s.w * f);
    return true;
}
// The next of a row of dabs (ScreenSculpt::packed; the stroke's number taken off e.y). An image that follows its own dab (`after`) goes from where that one
// went from (was, w1, w2), and both moves count: as on the mesh, neither side comes first.
bool dabNext(inout vec3 at, inout vec3 t1, inout vec3 t2, inout vec3 was, inout vec3 w1, inout vec3 w2, bool after, vec3 from, vec3 f1, vec3 f2,
             vec4 a, vec4 b, vec4 p, vec4 s, vec4 e) {
    bool image = e.y >= 8.0;
    if (image) e.y -= 8.0;
    if (!(image && after)) {
        was = at;
        w1 = t1;
        w2 = t2;
        return dabMove(at, t1, t2, from, f1, f2, a, b, p, s, e);
    }
    vec3 to = was, i1 = w1, i2 = w2;
    if (!dabMove(to, i1, i2, from, f1, f2, a, b, p, s, e)) return false;
    at += to - was;
    t1 += i1 - w1;
    t2 += i2 - w2;
    return true;
}
)";

} // namespace sf
