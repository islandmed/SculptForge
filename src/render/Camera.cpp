// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>

#include <algorithm>
#include <cmath>

namespace sf {

glm::quat Camera::orientation() const {
    return glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch, glm::vec3(1, 0, 0)) *
           glm::angleAxis(roll, glm::vec3(0, 0, 1));
}

glm::vec3 Camera::rotate(const glm::vec3& v) const {
    const glm::vec3 r = orientation() * v;
    return mirrored ? glm::vec3(-r.x, r.y, r.z) : r;
}

glm::vec3 Camera::position() const { return target + rotate(glm::vec3(0, 0, distance)); }

glm::vec3 Camera::forward() const { return rotate(glm::vec3(0, 0, -1)); }

glm::mat4 Camera::view() const {
    // The inverse of translate(position) * rotate(orientation), written out (no general 4x4 inverse and its
    // rounding: at extreme zoom the view and the brush's rays, screenRay, agree to a fraction of a pixel).
    const glm::quat q = glm::normalize(orientation());
    if (!mirrored) return glm::translate(glm::mat4_cast(glm::conjugate(q)), -position());
    // Mirrored space: the proper view of the flipped point (flip local x first, then the ordinary view).
    const glm::vec3 p = position();
    return glm::translate(glm::mat4_cast(glm::conjugate(q)), -glm::vec3(-p.x, p.y, p.z)) * glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f));
}

glm::mat4 Camera::projection() const {
    // The lens shift moves the image in clip space (scaled by w, so by `shift` after the divide).
    glm::mat4 lens(1.0f);
    lens[3] = glm::vec4(shift, 0.0f, 1.0f);
    if (!ortho) return lens * glm::perspective(fovY, aspect, nearPlane(), farPlane());
    // As tall as the perspective view at the target; the depth range reaches behind the eye, as in Blender, so
    // zooming in never clips the model.
    const float h = distance * std::tan(fovY * 0.5f);
    return lens * glm::ortho(-h * aspect, h * aspect, -h, h, -farPlane(), farPlane());
}

void Camera::orbit(float dx, float dy) {
    if (roll != 0.0f) { // coming from free orbiting: stand the view upright again
        const glm::vec3 f = forward();
        yaw = std::atan2(-f.x, -f.z);
        pitch = std::asin(std::clamp(f.y, -1.0f, 1.0f));
        roll = 0.0f;
    }
    yaw -= dx * 0.008f;
    pitch = std::clamp(pitch - dy * 0.008f, -glm::radians(89.0f), glm::radians(89.0f));
}

void Camera::orbitFree(float dx, float dy) {
    // Turning the camera about its own up and right axes: the model follows the cursor on screen.
    setOrientation(orientation() * glm::angleAxis(-dx * 0.008f, glm::vec3(0, 1, 0)) *
                   glm::angleAxis(-dy * 0.008f, glm::vec3(1, 0, 0)));
}

void Camera::orbitAbout(const glm::vec3& worldAxis, float dx, float dy, float rollRadians) {
    // Free orbiting turns the camera by (-dy, -dx, 0) * 0.008 about its own axes: only its part along the locked
    // axis (in camera space) is kept, and the roll for the part pointing out of the screen.
    const glm::vec3 axis = glm::normalize(worldAxis);
    const glm::quat q = glm::normalize(orientation());
    const glm::vec3 a = glm::conjugate(q) * axis;
    const float angle = -(dy * a.x + dx * a.y) * 0.008f - rollRadians * a.z;
    setOrientation(glm::angleAxis(angle, axis) * q);
}

void Camera::setOrientation(const glm::quat& q) {
    glm::extractEulerAngleYXZ(glm::mat4_cast(glm::normalize(q)), yaw, pitch, roll);
    if (std::abs(roll) < 1e-6f) roll = 0.0f;
}

void Camera::turnAbout(const glm::quat& q, const glm::vec3& pivot) {
    const glm::quat before = glm::normalize(orientation());
    const glm::vec3 eye = position();
    setOrientation(q);
    const glm::quat after = glm::normalize(orientation()); // (as stored: through yaw / pitch / roll)
    target = pivot + after * (glm::conjugate(before) * (eye - pivot)) - after * glm::vec3(0, 0, distance);
}

void Camera::targetDepthOf(const glm::vec3& point) {
    if (ortho) return; // (the distance sets an orthographic view's size)
    const glm::vec3 eye = position(), f = forward();
    const float depth = glm::dot(point - eye, f);
    if (!(depth > nearPlane()) || !std::isfinite(depth)) return; // behind or at the eye
    distance = depth;
    target = eye + f * depth;
}

glm::quat Camera::snapped(const glm::quat& q) {
    auto nearestAxis = [](const glm::vec3& v, const glm::vec3* avoid) {
        glm::vec3 best(0.0f);
        float bestDot = -2.0f;
        for (int axis = 0; axis < 3; ++axis)
            for (float sign : {1.0f, -1.0f}) {
                glm::vec3 a(0.0f);
                a[axis] = sign;
                if (avoid && std::abs(glm::dot(a, *avoid)) > 0.5f) continue;
                if (glm::dot(v, a) > bestDot) bestDot = glm::dot(v, a), best = a;
            }
        return best;
    };
    const glm::vec3 back = nearestAxis(q * glm::vec3(0, 0, 1), nullptr); // camera +Z points away from the view
    const glm::vec3 up = nearestAxis(q * glm::vec3(0, 1, 0), &back);
    return glm::quat_cast(glm::mat3(glm::cross(up, back), up, back));
}

void Camera::pan(float dx, float dy, float viewportHeight) {
    float scale = 2.0f * distance * std::tan(fovY * 0.5f) / std::max(viewportHeight, 1.0f);
    glm::quat q = orientation();
    target += q * glm::vec3(-dx * scale, dy * scale, 0.0f);
}

void Camera::zoom(float steps) { distance = std::clamp(distance * std::pow(0.88f, steps), 1e-4f, 1e6f); }

void Camera::frame(const AABB& box, const glm::vec4& area, float pad) {
    if (!box.valid()) return;
    frameSphere(box.center(), glm::length(box.extent()) * 0.5f, area, pad);
}

void Camera::frameSphere(const glm::vec3& centre, float radius, const glm::vec4& area, float margin) {
    target = centre;
    radius = std::max(radius, 1e-4f);
    // The area's share of the view's height, or of its width if that is the tighter (in heights); the whole view
    // in a landscape window is 1, as before.
    const float x0 = std::clamp(area.x, 0.0f, 1.0f), y0 = std::clamp(area.y, 0.0f, 1.0f);
    const float x1 = std::clamp(area.z, x0, 1.0f), y1 = std::clamp(area.w, y0, 1.0f);
    float fit = std::min(y1 - y0, (x1 - x0) * std::max(aspect, 1e-3f));
    if (area == glm::vec4(0.0f, 0.0f, 1.0f, 1.0f)) fit = std::min(1.0f, std::max(aspect, 1e-3f)); // the whole view: its height, or its width in a portrait window
    fit = std::max(fit, 0.05f);
    const float half = std::atan(fit * std::tan(fovY * 0.5f));
    distance = radius / std::sin(half) * margin;
    shift = glm::vec2(x0 + x1 - 1.0f, 1.0f - (y0 + y1));
}

Camera Camera::turntable(const AABB& box, float aspect, float yaw, float pitch) {
    Camera cam;
    cam.aspect = std::max(aspect, 1e-3f);
    cam.yaw = yaw;
    cam.pitch = std::clamp(pitch, -glm::radians(60.0f), glm::radians(60.0f));
    if (!box.valid()) return cam;
    const glm::vec3 half = box.extent() * 0.5f;
    cam.target = box.center();
    // Turning the camera about the centre's vertical axis sweeps each box corner round a circle: the top and the bottom
    // rims of the cylinder (radius R) that holds the box. Fit those, not the sphere round the box.
    const float rim = std::max(std::hypot(half.x, half.z), 1e-4f), height = half.y;
    const float radius = std::max(glm::length(half), 1e-4f);
    Camera at = cam;
    at.yaw = 0.0f;
    auto fits = [&](float d) {
        at.distance = d;
        const glm::mat4 vp = at.projection() * at.view();
        for (int i = 0; i < 48; ++i) {
            const float a = 6.2831853f * float(i) / 48.0f;
            for (float y : {-height, height}) {
                const glm::vec4 p = vp * glm::vec4(cam.target + glm::vec3(rim * std::cos(a), y, rim * std::sin(a)), 1.0f);
                if (!(p.w > 0.05f * d) || std::abs(p.x) > 0.94f * p.w || std::abs(p.y) > 0.94f * p.w) return false;
            }
        }
        return true;
    };
    // The sphere round the box always fits: start there, then close in as far as the rims allow.
    const float tanHalf = std::tan(cam.fovY * 0.5f) * std::min(1.0f, cam.aspect);
    float hi = radius / std::sin(std::atan(tanHalf)) / 0.94f * 1.02f, lo = hi * 0.2f;
    for (int i = 0; i < 4 && !fits(hi); ++i) hi *= 1.5f;
    for (int i = 0; i < 30; ++i) (fits(0.5f * (lo + hi)) ? hi : lo) = 0.5f * (lo + hi);
    cam.distance = std::clamp(hi, 1e-4f, 1e6f);
    return cam;
}

Camera::SilhouetteFit::SilhouetteFit(const Camera& cam, const glm::vec4& area, float margin) {
    const glm::quat q = cam.orientation();
    origin_ = cam.target;
    right_ = q * glm::vec3(1, 0, 0);
    up_ = q * glm::vec3(0, 1, 0);
    fwd_ = q * glm::vec3(0, 0, -1);
    ortho_ = cam.ortho;
    const float x0 = std::clamp(area.x, 0.0f, 1.0f), y0 = std::clamp(area.y, 0.0f, 1.0f);
    const float x1 = std::clamp(area.z, x0, 1.0f), y1 = std::clamp(area.w, y0, 1.0f);
    const float t = std::tan(cam.fovY * 0.5f), keep = 1.0f - std::clamp(margin, 0.0f, 0.2f);
    a_ = t * std::max(cam.aspect, 1e-3f) * std::max(x1 - x0, 0.05f) * keep;
    b_ = t * std::max(y1 - y0, 0.05f) * keep;
    shift_ = glm::vec2(x0 + x1 - 1.0f, 1.0f - (y0 + y1)); // as frame()
}

void Camera::SilhouetteFit::add(const glm::vec3& p) {
    const glm::vec3 d = p - origin_;
    const float x = glm::dot(d, right_), y = glm::dot(d, up_), z = glm::dot(d, fwd_);
    if (!std::isfinite(x + y + z)) return;
    any_ = true;
    maxXm_ = std::max(maxXm_, x - a_ * z);
    minXp_ = std::min(minXp_, x + a_ * z);
    maxYm_ = std::max(maxYm_, y - b_ * z);
    minYp_ = std::min(minYp_, y + b_ * z);
    minX_ = std::min(minX_, x), maxX_ = std::max(maxX_, x);
    minY_ = std::min(minY_, y), maxY_ = std::max(maxY_, y);
    minZ_ = std::min(minZ_, z), maxZ_ = std::max(maxZ_, z);
}

bool Camera::SilhouetteFit::apply(Camera& cam) const {
    if (!any_) return false;
    const float zc = 0.5f * (minZ_ + maxZ_), depth = maxZ_ - minZ_;
    glm::vec3 at; // the view axis's point at the model's middle depth
    float dist;
    if (ortho_) { // the same size at every depth: the outline's own box
        dist = std::max(0.5f * (maxX_ - minX_) / a_, 0.5f * (maxY_ - minY_) / b_); // (the view is `distance` x a_ half wide)
        at = origin_ + right_ * (0.5f * (minX_ + maxX_)) + up_ * (0.5f * (minY_ + maxY_)) + fwd_ * zc;
    } else {
        // Eye (ex, ey, ez) in the view's axes: every point needs |x - ex| <= a (z - ez) and |y - ey| <= b (z - ez).
        // Both sides are linear in the eye, so the closest depth that still fits is closed form, and the eye sits
        // midway in each of the two feasible ranges.
        float ez = std::min((minXp_ - maxXm_) / (2.0f * a_), (minYp_ - maxYm_) / (2.0f * b_));
        ez = std::min(ez, minZ_ - std::max(0.02f * depth, 1e-4f)); // never into the model
        const float ex = 0.5f * (maxXm_ + minXp_), ey = 0.5f * (maxYm_ + minYp_);
        dist = std::max(zc - ez, 1e-4f);
        at = origin_ + right_ * ex + up_ * ey + fwd_ * zc; // (the view axis meets the middle depth at (ex, ey))
    }
    if (!std::isfinite(dist) || !std::isfinite(at.x + at.y + at.z)) return false;
    cam.target = at;
    cam.distance = std::clamp(dist, 1e-4f, 1e6f);
    cam.shift = shift_;
    return true;
}

void Camera::screenRay(float x, float y, float width, float height, glm::vec3& origin, glm::vec3& dir) const {
    // From the camera's own axes rather than by inverting projection * view: the same ray, without the matrix
    // inverse's rounding, so the brush lands under the cursor to a fraction of a pixel at any zoom.
    const float nx = 2.0f * x / std::max(width, 1e-6f) - 1.0f - shift.x;
    const float ny = 1.0f - 2.0f * y / std::max(height, 1e-6f) - shift.y;
    const float t = std::tan(fovY * 0.5f);
    if (!ortho) {
        origin = position() + rotate(glm::vec3(nx * t * aspect, ny * t, -1.0f) * nearPlane()); // on the near plane
        dir = glm::normalize(rotate(glm::vec3(nx * t * aspect, ny * t, -1.0f)));
        return;
    }
    const float h = distance * t; // projection(): the depth range starts behind the eye
    origin = position() + rotate(glm::vec3(nx * h * aspect, ny * h, farPlane()));
    dir = forward();
}

Camera Camera::inSpaceOf(const glm::mat4& place) const {
    if (place == glm::mat4(1.0f)) return *this;
    const float s = glm::length(glm::vec3(place[0]));
    if (!(s > 0.0f) || !std::isfinite(s)) return *this;
    // A reflection: split it as (a proper placement) * flip-x, and look through the proper one with `mirrored` set.
    const bool reflects = glm::determinant(glm::mat3(place)) < 0.0f;
    const glm::mat3 r = (reflects ? glm::mat3(place) * glm::mat3(glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f))) : glm::mat3(place)) / s;
    Camera c = *this;
    c.mirrored = reflects;
    c.target = glm::vec3(glm::inverse(place) * glm::vec4(target, 1.0f));
    c.distance = distance / s;
    c.setOrientation(glm::quat_cast(glm::transpose(r)) * orientation());
    return c;
}

float Camera::worldPerPixel(const glm::vec3& point, float viewportHeight) const {
    if (ortho) return 2.0f * distance * std::tan(fovY * 0.5f) / std::max(viewportHeight, 1.0f);
    float depth = std::max(glm::dot(point - position(), forward()), nearPlane());
    return 2.0f * depth * std::tan(fovY * 0.5f) / std::max(viewportHeight, 1.0f);
}

} // namespace sf
