// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The brushes whose offset depends only on where a vertex is (and the dab's frame on the surface): one formula
// shared by the per-dab path (Sculptor::dabSingle) and the fused batches of big brushes (SculptBatch.cpp), so the
// two can't drift apart.
#pragma once

#include "core/Sculpt.h"

#include <glm/glm.hpp>

#include <vector>

#include <algorithm>
#include <cmath>
#if defined(__SSE2__)
#include <emmintrin.h>
#elif defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace sf {

// Trim's gain on the height above its plane (Intensity x pressure `s`, 0..1): proportional to s below 0.5 (Intensity 1 is
// a light touch), 0.5 + s from there up, where it always was (the default and every higher setting are bit for bit as
// before). Continuous at 0.5. The kernel, the micro grid and tiles, the brush ghost and Renderer.cpp's GLSL share it.
inline float trimGain(float s) { return s < 0.5f ? 2.0f * s : 0.5f + s; }

// Standard, Clay, Flatten, Crease, Pinch, Sharp Crease and Trim: the offset of a point from its place alone.
// Fused batches take all but Trim (its crisp cut shows where a centre moved by a hair).
inline bool isPlaneKernelBrush(BrushType t) {
    return t == BrushType::Standard || t == BrushType::Clay || t == BrushType::Flatten || t == BrushType::Crease ||
           t == BrushType::Pinch || t == BrushType::SharpCrease || t == BrushType::Trim;
}

// Flatten carving pushes away from its plane, so every hair on it grows (flat ground scrubbed long became a hole). So it pushes nothing within
// kCarveNone of the plane (of the radius), in full from kCarveFull on, a smoothstep between. Returns the height it pushes by for a point `h`
// over the plane; `slope`: how that changes with h.
constexpr float kCarveNone = 0.0015f, kCarveFull = 0.0045f;
inline float carveHeight(float h, float r, float* slope = nullptr) {
    const float wide = (kCarveFull - kCarveNone) * r, x = std::clamp((std::abs(h) - kCarveNone * r) / wide, 0.0f, 1.0f);
    const float part = x * x * (3.0f - 2.0f * x);
    if (slope) *slope = part + std::abs(h) * 6.0f * x * (1.0f - x) / wide;
    return h * part;
}

struct PlaneKernel {
    BrushType type = BrushType::Standard;
    glm::vec3 center{0.0f}, viewDir{0.0f, 0.0f, -1.0f};
    glm::vec3 areaNormal{0.0f, 0.0f, 1.0f}, areaCenter{0.0f}, strokeDir{0.0f};
    float r = 0.1f, s = 0.5f, sign = 1.0f, focal = 0.0f;
    bool invert = false, viewFalloff = false;

    static glm::vec3 flat(const glm::vec3& v, const glm::vec3& n) { return v - n * glm::dot(v, n); } // onto the plane

    // A dab's frame on the surface from the sums over the points it reaches, each weighed by the falloff there (w): the sum of
    // normal * w, of position * w, and of w (> 0). Whatever the points are, the frame is made from their sums here.
    static void frameFromSums(const glm::dvec3& normalSum, const glm::dvec3& centerSum, double weight, const glm::vec3& viewDir,
                              glm::vec3& areaNormal, glm::vec3& areaCenter) {
        areaNormal = glm::vec3(normalSum), areaCenter = glm::vec3(centerSum);
        areaCenter /= float(weight);
        const float nlen = glm::length(areaNormal);
        areaNormal = nlen > 1e-12f ? areaNormal / nlen : -viewDir;
    }
    // The kernel of one dab with that frame: strength x pressure, the sign, the stroke's direction. The dab-by-dab path and the fused
    // batches make theirs here, so they are one formula.
    static PlaneKernel forDab(BrushType type, const DabParams& p, const glm::vec3& areaNormal, const glm::vec3& areaCenter) {
        PlaneKernel k;
        k.type = type;
        k.center = p.center;
        k.viewDir = p.viewDir;
        k.areaNormal = areaNormal;
        k.areaCenter = areaCenter;
        const float strokeLen = glm::length(p.strokeDelta);
        k.strokeDir = strokeLen > 1e-12f ? p.strokeDelta / strokeLen : glm::vec3(0.0f);
        k.r = p.radius;
        k.s = std::clamp(p.strength, 0.0f, 1.0f) * std::clamp(p.pressure, 0.0f, 1.0f);
        k.sign = p.invert ? -1.0f : 1.0f;
        k.focal = p.focal;
        k.invert = p.invert;
        k.viewFalloff = p.viewFalloff;
        return k;
    }

    // Clay's plane: `standoff` (r * 0.05 * s) above the area's centre, but never below the surface under the cursor,
    // and the factor `k` its pull gets. On a form that curves away faster than the plane stands off (a big brush on a
    // sphere: the middle of the dab is above the mean of the area) the middle was above the plane and stayed
    // untouched, the dab lifted a ring, and the plane's edge on the surface was a crease: one ring edge per dab along
    // a stroke (#196). Now the plane reaches the cursor, and the pull is scaled down by how much higher that is
    // (k = standoff / height), so the dab lifts its middle by what it does on a flat surface and no more.
    static glm::vec3 clayPlaneAt(const glm::vec3& areaCenter, const glm::vec3& areaNormal, const glm::vec3& center, float sign,
                                 float standoff, float& k) {
        const float up = std::max(standoff, sign * glm::dot(center - areaCenter, areaNormal));
        k = up > 1e-12f ? standoff / up : 1.0f;
        return areaCenter + areaNormal * (sign * up);
    }
    glm::vec3 clayPlane(float& k) const { return clayPlaneAt(areaCenter, areaNormal, center, sign, r * 0.05f * s, k); }

    // The offset of a point x with falloff f there.
    glm::vec3 offsetWith(const glm::vec3& x, float f) const {
        glm::vec3 d(0.0f);
        switch (type) {
        case BrushType::Standard:
            d = areaNormal * (sign * s * r * 0.06f * f);
            break;
        case BrushType::Flatten: {
            float h = glm::dot(x - areaCenter, areaNormal);
            if (invert) h = carveHeight(h, r);
            d = -areaNormal * (h * s * f * (invert ? -0.5f : 1.0f));
            break;
        }
        case BrushType::Clay: {
            // Raise a plane slightly above the surface and pull everything below up to it.
            float k;
            const glm::vec3 planePoint = clayPlane(k);
            const float h = glm::dot(x - planePoint, areaNormal);
            if (sign * h < 0.0f) d = -areaNormal * (h * f * clayPull(s) * k);
            break;
        }
        case BrushType::Crease: {
            // Carves a sharp valley by default (raises a ridge when inverted).
            const float sharp = f * f;
            d = areaNormal * (-sign * s * r * 0.05f * sharp);
            d += flat(center - x, areaNormal) * (0.25f * s * f);
            break;
        }
        case BrushType::Pinch:
            d = flat(center - x, areaNormal) * (sign * 0.2f * s * f);
            break;
        case BrushType::SharpCrease: {
            // Narrow, deep V-groove (a ridge when inverted); the sides are always
            // pinched in toward the stroke line, so the crease stays sharp.
            const float core = f * f * f * f;
            d = areaNormal * (-sign * s * r * 0.08f * core);
            glm::vec3 pull = flat(center - x, areaNormal);
            pull -= strokeDir * glm::dot(pull, strokeDir);
            d += pull * (0.3f * s * f);
            break;
        }
        case BrushType::Trim: {
            // Trim: a plane just below the area cuts off whatever sticks out
            // above it (fills up to it when inverted). sqrt falloff for a crisp edge.
            const glm::vec3 planePoint = areaCenter - areaNormal * (sign * r * 0.02f * s);
            const float h = glm::dot(x - planePoint, areaNormal);
            if (sign * h > 0.0f) d = -areaNormal * (h * std::min(1.0f, std::sqrt(f) * trimGain(s)));
            break;
        }
        default:
            break;
        }
        return d;
    }
    // ... with the round falloff (no alpha).
    glm::vec3 offset(const glm::vec3& x) const {
        return offsetWith(x, brushFalloff(brushDistance(x, center, viewDir, viewFalloff), r, focal));
    }
    // Inside the dab's reach (the falloff is 0 beyond it).
    bool reaches(const glm::vec3& x) const { return brushDistance(x, center, viewDir, viewFalloff) <= r; }

    // The offset at x (into d), and the surface's tangents t1, t2 there carried by the move: t + J t, J the
    // offset's derivative (worked out from the formulas above: one falloff slope, no extra offsets). Carried
    // through several dabs in turn, the moved surface's normal is cross(t1, t2) at the end (to first order in each
    // dab's slope, exact where it is constant). Not with viewFalloff. `k` = exp2(2 focal), the falloff's exponent.
    // False (d = 0, tangents as they were) outside the dab.
    bool offsetAndCarry(const glm::vec3& x, float k, glm::vec3& d, glm::vec3& t1, glm::vec3& t2) const {
        const glm::vec3 o = x - center;
        const float dist2 = glm::dot(o, o);
        if (dist2 >= r * r) {
            d = glm::vec3(0.0f);
            return false;
        }
        const float dist = std::sqrt(dist2);
        const float t = 1.0f - dist / r;
        const float g = focal != 0.0f ? std::pow(t, k) : t;
        const float f = g * g * (3.0f - 2.0f * g);
        d = offsetWith(x, f);
        // df/d(dist) = df/dg dg/dt dt/d(dist).
        const float dg = focal != 0.0f ? (t > 0.0f ? k * g / t : 0.0f) : 1.0f;
        const float slope = dist > 1e-12f ? -6.0f * g * (1.0f - g) * dg / r : 0.0f;
        const glm::vec3 grad = dist > 1e-12f ? o * (slope / dist) : glm::vec3(0.0f); // the falloff's gradient
        const auto carry = [&](const glm::vec3& tv) -> glm::vec3 { // J tv
            const float gf = glm::dot(grad, tv);
            const glm::vec3 tflat = tv - areaNormal * glm::dot(areaNormal, tv);
            switch (type) {
            case BrushType::Standard:
                return areaNormal * (sign * s * r * 0.06f * gf);
            case BrushType::Flatten: {
                float h = glm::dot(x - areaCenter, areaNormal), slope = 1.0f;
                if (invert) h = carveHeight(h, r, &slope);
                return -areaNormal * (s * (invert ? -0.5f : 1.0f) * (f * slope * glm::dot(areaNormal, tv) + h * gf));
            }
            case BrushType::Clay: {
                float k;
                const glm::vec3 planePoint = clayPlane(k);
                const float h = glm::dot(x - planePoint, areaNormal);
                if (!(sign * h < 0.0f)) return glm::vec3(0.0f);
                return -areaNormal * (clayPull(s) * k * (f * glm::dot(areaNormal, tv) + h * gf));
            }
            case BrushType::Crease: {
                const glm::vec3 q = flat(center - x, areaNormal);
                return areaNormal * (-sign * s * r * 0.05f * 2.0f * f * gf) + (q * gf - tflat * f) * (0.25f * s);
            }
            case BrushType::Pinch: {
                const glm::vec3 q = flat(center - x, areaNormal);
                return (q * gf - tflat * f) * (sign * 0.2f * s);
            }
            case BrushType::SharpCrease: {
                glm::vec3 q = flat(center - x, areaNormal);
                q -= strokeDir * glm::dot(q, strokeDir);
                const glm::vec3 dq = -(tflat - strokeDir * glm::dot(tflat, strokeDir));
                return areaNormal * (-sign * s * r * 0.08f * 4.0f * f * f * f * gf) + (q * gf + dq * f) * (0.3f * s);
            }
            case BrushType::Trim: {
                const glm::vec3 planePoint = areaCenter - areaNormal * (sign * r * 0.02f * s);
                const float h = glm::dot(x - planePoint, areaNormal);
                if (!(sign * h > 0.0f)) return glm::vec3(0.0f);
                const float gain = trimGain(s), sf = std::sqrt(f), w = sf * gain;
                if (w >= 1.0f) return -areaNormal * glm::dot(areaNormal, tv);
                const float dw = sf > 1e-12f ? gain * 0.5f / sf * gf : 0.0f;
                return -areaNormal * (w * glm::dot(areaNormal, tv) + h * dw);
            }
            default:
                return glm::vec3(0.0f);
            }
        };
        t1 += carry(t1);
        t2 += carry(t2);
        return true;
    }
    // A tangent pair for the normal n (cross(t1, t2) = n), to carry through offsetAndCarry.
    static void tangents(const glm::vec3& n, glm::vec3& t1, glm::vec3& t2) {
        t1 = glm::normalize(std::abs(n.x) < 0.9f ? glm::cross(n, glm::vec3(1, 0, 0)) : glm::cross(n, glm::vec3(0, 1, 0)));
        t2 = glm::cross(n, t1);
    }
    // The normal the carried tangents give, or n where they folded over (or collapsed).
    static glm::vec3 carriedNormal(const glm::vec3& t1, const glm::vec3& t2, const glm::vec3& n) {
        const glm::vec3 m = glm::cross(t1, t2);
        const float len = glm::length(m);
        return len > 1e-20f && glm::dot(m, n) > 0.0f ? m / len : n;
    }
    // Four vertices at once through the SAME operations in the same order as offsetAndNormal, so every result has its bits (the build
    // has no fused multiply-adds, and a vector's square root and division round as the scalar ones do): the big dab's loop spends
    // most of its arithmetic here. For the brushes and settings wide4() names; the others go one by one.
    bool wide4() const { return (type == BrushType::Standard || type == BrushType::Clay) && focal == 0.0f && kHasWide4; }
#if (defined(__GNUC__) || defined(__clang__)) && (defined(__SSE2__) || defined(__aarch64__))
#define SF_KERNEL_WIDE4 1
    static constexpr bool kHasWide4 = true;
    typedef float F4 __attribute__((vector_size(16)));
    typedef int I4 __attribute__((vector_size(16)));
    struct V4 {
        F4 x, y, z;
    };
    static F4 all4(float v) { return F4{v, v, v, v}; }
    static F4 root4(F4 v) {
#if defined(__SSE2__)
        return (F4)_mm_sqrt_ps((__m128)v);
#else
        return (F4)vsqrtq_f32((float32x4_t)v);
#endif
    }
    static F4 dot4(const V4& a, const V4& b) { return a.x * b.x + a.y * b.y + a.z * b.z; } // (as glm: (x + y) + z)
    static V4 cross4(const V4& a, const V4& b) { return {a.y * b.z - b.y * a.z, a.z * b.x - b.z * a.x, a.x * b.y - b.x * a.y}; } // (as glm)
    static bool all4Set(I4 m) { // every one of the four is true (all bits set)
#if defined(__SSE2__)
        return _mm_movemask_ps((__m128)m) == 15;
#else
        return vminvq_u32((uint32x4_t)m) != 0;
#endif
    }
    static V4 pick4(I4 m, const V4& a, const V4& b) { return {m ? a.x : b.x, m ? a.y : b.y, m ? a.z : b.z}; }
    // One dab's constants for the four-at-once pass, made once a dab (a group puts every vertex through all its dabs).
    struct Wide {
        V4 A, minusA, C, P; // the area normal, its negative, the dab's centre, Clay's plane point
        F4 r, r2, amount, pull, pullS, pullK, sgn;
        bool clay = false;
    };
    Wide wide() const {
        Wide w;
        const F4 zero = all4(0.0f);
        w.A = {all4(areaNormal.x), all4(areaNormal.y), all4(areaNormal.z)};
        w.minusA = {-w.A.x, -w.A.y, -w.A.z};
        w.C = {all4(center.x), all4(center.y), all4(center.z)};
        w.P = {zero, zero, zero};
        w.r = all4(r), w.r2 = all4(r * r), w.sgn = all4(sign);
        w.amount = w.pull = w.pullS = w.pullK = zero;
        w.clay = type == BrushType::Clay;
        if (w.clay) {
            float k;
            const glm::vec3 planePoint = clayPlane(k);
            w.P = {all4(planePoint.x), all4(planePoint.y), all4(planePoint.z)};
            w.pullS = all4(clayPull(s)), w.pullK = all4(k), w.pull = all4(clayPull(s) * k);
        } else {
            w.amount = all4(sign * s * r * 0.06f);
        }
        return w;
    }
    // tangents(): t1 = normalize(|n.x| < 0.9 ? cross(n, (1,0,0)) : cross(n, (0,1,0))), t2 = cross(n, t1).
    static void tangents4(const V4& N, V4& t1, V4& t2) {
        const F4 zero = all4(0.0f), one = all4(1.0f);
        const V4 ex{one, zero, zero}, ey{zero, one, zero};
        const I4 useX = (N.x < all4(0.9f)) & (N.x > all4(-0.9f));
        const V4 c = pick4(useX, cross4(N, ex), cross4(N, ey));
        const F4 inv = one / root4(dot4(c, c));
        t1 = {c.x * inv, c.y * inv, c.z * inv};
        t2 = cross4(N, t1);
    }
    // offsetAndCarry() for four. Returns which are outside the dab: there D is 0 and the tangents stay as they were.
    static I4 carry4(const Wide& w, const V4& X, V4& t1, V4& t2, V4& D) {
        const F4 zero = all4(0.0f), one = all4(1.0f);
        const V4& A = w.A;
        const V4 o{X.x - w.C.x, X.y - w.C.y, X.z - w.C.z};
        const F4 dist2 = dot4(o, o);
        const I4 outside = dist2 >= w.r2;
        if (all4Set(outside)) { // (as the one-by-one loop, which leaves a dab here: most of a group's dabs do not reach a given vertex)
            D = {zero, zero, zero};
            return outside;
        }
        const F4 dist = root4(dist2);
        const F4 t = one - dist / w.r;
        const F4 g = t; // (focal == 0)
        const F4 f = g * g * (all4(3.0f) - all4(2.0f) * g);
        const F4 slopeIn = all4(-6.0f) * g * (one - g) * one / w.r;
        const I4 away = dist > all4(1e-12f);
        const F4 slope = away ? slopeIn : zero;
        const F4 sd = slope / dist;
        const V4 grad = pick4(away, V4{o.x * sd, o.y * sd, o.z * sd}, V4{zero, zero, zero});
        const F4 gf1 = dot4(grad, t1), gf2 = dot4(grad, t2);
        V4 n1 = t1, n2 = t2;
        if (!w.clay) { // Standard
            const F4 m = w.amount * f;
            D = {A.x * m, A.y * m, A.z * m};
            const F4 w1 = w.amount * gf1, w2 = w.amount * gf2;
            n1 = {t1.x + A.x * w1, t1.y + A.y * w1, t1.z + A.z * w1};
            n2 = {t2.x + A.x * w2, t2.y + A.y * w2, t2.z + A.z * w2};
        } else {
            const V4 rel{X.x - w.P.x, X.y - w.P.y, X.z - w.P.z};
            const F4 h = dot4(rel, A);
            const I4 below = w.sgn * h < zero;
            const V4& minusA = w.minusA;
            const F4 m = h * f * w.pullS * w.pullK;
            D = pick4(below, V4{minusA.x * m, minusA.y * m, minusA.z * m}, V4{zero, zero, zero});
            const F4 w1 = w.pull * (f * dot4(A, t1) + h * gf1), w2 = w.pull * (f * dot4(A, t2) + h * gf2);
            const V4 c1 = pick4(below, V4{minusA.x * w1, minusA.y * w1, minusA.z * w1}, V4{zero, zero, zero});
            const V4 c2 = pick4(below, V4{minusA.x * w2, minusA.y * w2, minusA.z * w2}, V4{zero, zero, zero});
            n1 = {t1.x + c1.x, t1.y + c1.y, t1.z + c1.z};
            n2 = {t2.x + c2.x, t2.y + c2.y, t2.z + c2.z};
        }
        t1 = pick4(outside, t1, n1);
        t2 = pick4(outside, t2, n2);
        D = pick4(outside, V4{zero, zero, zero}, D);
        return outside;
    }
    // carriedNormal() for four.
    static V4 normal4(const V4& t1, const V4& t2, const V4& N) {
        const V4 m = cross4(t1, t2);
        const F4 len = root4(dot4(m, m));
        const I4 turned = (len > all4(1e-20f)) & (dot4(m, N) > all4(0.0f));
        return pick4(turned, V4{m.x / len, m.y / len, m.z / len}, N);
    }
    static V4 load4(const glm::vec3* v[4]) {
        return {F4{v[0]->x, v[1]->x, v[2]->x, v[3]->x}, F4{v[0]->y, v[1]->y, v[2]->y, v[3]->y}, F4{v[0]->z, v[1]->z, v[2]->z, v[3]->z}};
    }
    void offsetAndNormal4(const glm::vec3* x[4], const glm::vec3* n[4], glm::vec3* nOut[4], glm::vec3* d[4]) const {
        const V4 X = load4(x), N = load4(n);
        const Wide w = wide();
        V4 t1, t2, D;
        tangents4(N, t1, t2);
        const I4 outside = carry4(w, X, t1, t2, D);
        const V4 out = pick4(outside, N, normal4(t1, t2, N));
        for (int i = 0; i < 4; ++i) {
            *nOut[i] = glm::vec3(out.x[i], out.y[i], out.z[i]);
            *d[i] = glm::vec3(D.x[i], D.y[i], D.z[i]);
        }
    }
#else
    static constexpr bool kHasWide4 = false;
    void offsetAndNormal4(const glm::vec3* x[4], const glm::vec3* n[4], glm::vec3* nOut[4], glm::vec3* d[4]) const {
        for (int i = 0; i < 4; ++i) *nOut[i] = offsetAndNormal(*x[i], *n[i], 1.0f, *d[i]);
    }
#endif
    // One dab: the offset at x and the normal n after it (offsetAndCarry with fresh tangents).
    glm::vec3 offsetAndNormal(const glm::vec3& x, const glm::vec3& n, float k, glm::vec3& d) const {
        glm::vec3 t1, t2;
        tangents(n, t1, t2);
        if (!offsetAndCarry(x, k, d, t1, t2)) return n;
        return carriedNormal(t1, t2, n);
    }
};

// (Tests.) Every pairing of these positions and normals, mixed four to a group so the lanes take different branches: how many
// come out of offsetAndNormal4 with other bits than offsetAndNormal's. Compiled with the brushes (core/Sculpt.cpp), so under the
// build's float rules whatever the caller's are.
size_t wideKernelMismatches(const PlaneKernel& k, const std::vector<glm::vec3>& xs, const std::vector<glm::vec3>& ns);

} // namespace sf
