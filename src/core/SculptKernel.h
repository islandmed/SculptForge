// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The brushes whose offset depends only on where a vertex is (and the dab's frame on the surface): one formula
// shared by the per-dab path (Sculptor::dabSingle) and the fused batches of big brushes (SculptBatch.cpp), so the
// two can't drift apart.
#pragma once

#include "core/Sculpt.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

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

struct PlaneKernel {
    BrushType type = BrushType::Standard;
    glm::vec3 center{0.0f}, viewDir{0.0f, 0.0f, -1.0f};
    glm::vec3 areaNormal{0.0f, 0.0f, 1.0f}, areaCenter{0.0f}, strokeDir{0.0f};
    float r = 0.1f, s = 0.5f, sign = 1.0f, focal = 0.0f;
    bool invert = false, viewFalloff = false;

    static glm::vec3 flat(const glm::vec3& v, const glm::vec3& n) { return v - n * glm::dot(v, n); } // onto the plane

    // A dab's frame on the surface from the sums over the points it reaches, each weighed by the falloff there (w): the sum of
    // normal * w, of position * w, and of w (> 0). Whatever the points are (every vertex, an even sample of them, a coarser
    // level's points weighed by the vertices each stands for), the frame is made from their sums here.
    static void frameFromSums(const glm::dvec3& normalSum, const glm::dvec3& centerSum, double weight, const glm::vec3& viewDir,
                              glm::vec3& areaNormal, glm::vec3& areaCenter) {
        areaNormal = glm::vec3(normalSum), areaCenter = glm::vec3(centerSum);
        areaCenter /= float(weight);
        const float nlen = glm::length(areaNormal);
        areaNormal = nlen > 1e-12f ? areaNormal / nlen : -viewDir;
    }
    // The kernel of one dab with that frame: strength x pressure, the sign, the stroke's direction. The dab-by-dab path, the fused
    // batches and anything that shows a dab before it is solved make theirs here, so they are one formula.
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
            const float h = glm::dot(x - areaCenter, areaNormal);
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
                const float h = glm::dot(x - areaCenter, areaNormal);
                return -areaNormal * (s * (invert ? -0.5f : 1.0f) * (f * glm::dot(areaNormal, tv) + h * gf));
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
    // One dab: the offset at x and the normal n after it (offsetAndCarry with fresh tangents).
    glm::vec3 offsetAndNormal(const glm::vec3& x, const glm::vec3& n, float k, glm::vec3& d) const {
        glm::vec3 t1, t2;
        tangents(n, t1, t2);
        if (!offsetAndCarry(x, k, d, t1, t2)) return n;
        return carriedNormal(t1, t2, n);
    }
};

} // namespace sf
