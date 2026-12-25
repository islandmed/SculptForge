// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A dab's pick, whole: from where the pen is on the canvas to the place, the size and the scale its dab gets. App::dabAt and App::frontRaycast call
// this, on the frame loop and on the solver thread; there is no other writing of it. No window and no GL: tests use it as the app does.
#pragma once

#include "core/BVH.h"
#include "core/Precision.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "render/Camera.h"

#include <glm/glm.hpp>

#include <algorithm>

namespace sf {

// Where the pen is and what it draws with, all of it known when the dab is queued.
struct DabPickFrom {
    Camera camera;
    glm::vec4 canvas{0.0f}; // x, y, width, height
    float x = 0.0f, y = 0.0f;
    float radiusPx = 60.0f, worldRadius = 0.0f; // the brush's Size; World Size (0: Size in pixels)
    float scale = 1.0f;    // this dab's own (Spray's)
    float pressed = 1.0f;  // the pen's pressure on the size
    bool culling = false;  // Backface culling (#68): faces turned away aren't drawn, so they are looked through (off, as in Preferences: the first face)
};

struct DabPick {
    glm::vec3 at{0.0f}, normal{0.0f}; // the place, filtered; the normal of the triangle hit
    float baseRadius = 0.0f;          // the brush in model units, from the hit itself
    float raw = 0.0f, filtered = 0.0f; // the hit's distance along the ray, before and after the filter
    bool measured = false;            // (there was a distance to filter)
};

// The first triangle along the ray that faces the eye (all of them without `culling`). cast(origin, dir, hit): the nearest of any.
template <class Cast>
bool castFront(Cast&& cast, const glm::vec3& origin, const glm::vec3& dir, bool culling, RayHit& hit) {
    if (!cast(origin, dir, hit)) return false;
    if (!culling) return true;
    glm::vec3 o = origin;
    for (int i = 0; i < 16 && glm::dot(hit.normal, dir) > 0.0f; ++i) {
        const glm::vec3 d = glm::normalize(dir);
        o = hit.position + d * std::max(1e-6f, 1e-5f * glm::distance(origin, hit.position)); // just past it
        if (!cast(o, dir, hit)) return false;
    }
    return glm::dot(hit.normal, dir) <= 0.0f;
}

// castAt(canvas x, y, hit): the surface under a point of the canvas. False: nothing within the brush's circle either (pickNearCursor).
// `smoother`: the stroke's filter on the hit's distance, fed once a dab in dab order (null: not filtered).
template <class CastAt>
bool pickDabAt(const DabPickFrom& f, CastAt&& castAt, PickSmoother* smoother, DabPick& out) {
    RayHit hit;
    if (!pickNearCursor(f.x, f.y, f.radiusPx * f.scale, castAt, hit)) return false;
    const Camera& cam = f.camera;
    out.baseRadius = f.worldRadius > 0.0f ? f.worldRadius : f.radiusPx * cam.worldPerPixel(hit.position, f.canvas.w);
    out.measured = false;
    // The hit's distance along the ray, filtered: on dense meshes it jitters with every tiny bump (Precision.cpp)
    const glm::vec3 eye = cam.position();
    const glm::vec3 ray = cam.ortho ? cam.forward() : hit.position - eye;
    const float len = glm::length(ray);
    if (smoother && len > 1e-9f) {
        const glm::vec3 dir = ray / len;
        const glm::vec3 from = cam.ortho ? hit.position - dir * glm::dot(hit.position - eye, dir) : eye;
        out.raw = glm::dot(hit.position - from, dir);
        out.filtered = smoother->filter(out.raw, out.baseRadius * 0.5f);
        out.measured = true;
        hit.position = from + dir * out.filtered;
    }
    out.at = hit.position;
    out.normal = glm::length(hit.normal) > 0.0f ? glm::normalize(hit.normal) : glm::vec3(0.0f);
    return true;
}

// What the dab takes from its pick.
inline void applyPick(const DabPickFrom& f, const DabPick& pick, DabParams& p) {
    const Camera& cam = f.camera;
    p.center = pick.at;
    p.viewDir = cam.forward();
    p.eye = cam.position(), p.hasEye = !cam.ortho;
    p.pickDir = cam.ortho ? cam.forward() : pick.at - cam.position();
    p.pickNormal = pick.normal;
    p.radius = pick.baseRadius * f.pressed * f.scale;
    // (the view's scale at the dab, kept with a Forge Ink dab record: detail depth is picked from it, never re-derived)
    const float wpp = cam.worldPerPixel(pick.at, f.canvas.w);
    p.pxPerUnit = wpp > 0.0f ? 1.0f / wpp : 0.0f;
}

// Both, with the camera's own rays: `cast`(origin, dir, hit) asks the surface.
template <class Cast>
bool pickDabAgain(const DabPickFrom& f, const Cast& cast, PickSmoother* smoother, DabParams& p) {
    const auto castAt = [&](float x, float y, RayHit& h) {
        glm::vec3 origin, dir;
        f.camera.screenRay(x - f.canvas.x, y - f.canvas.y, f.canvas.z, f.canvas.w, origin, dir);
        return castFront(cast, origin, dir, f.culling, h);
    };
    DabPick pick;
    if (!pickDabAt(f, castAt, smoother, pick)) return false;
    applyPick(f, pick, p);
    return true;
}

} // namespace sf
