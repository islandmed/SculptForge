// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fly navigation (the Fly action, App::setFly in FlyNav.cpp): the camera flies instead of orbiting. W / S go forward and
// back along the view, A / D sideways, E / Q up and down the world's vertical, the mouse turns the view about the eye,
// the wheel sets the speed and Shift is faster. Pure functions here so tests/test_fly_nav.cpp covers the maths.
//
// The camera stays an orbit camera underneath (target + distance), so flying moves the target and the eye together
// and the distance is kept: when the flight ends, orbiting turns about the point the view now looks at.
#pragma once

#include "render/Camera.h"

#include <algorithm>
#include <cmath>

namespace sf {

constexpr float kFlySpeedDefault = 0.6f; // view distances per second
constexpr float kFlySpeedMin = 0.03f;
constexpr float kFlySpeedMax = 30.0f;
constexpr float kFlyFastFactor = 4.0f; // Shift
constexpr float kFlyWheelStep = 1.2f;  // one wheel notch scales the speed by this

// Keys held, as -1 / 0 / +1 along each axis: right, up (world), forward.
struct FlyAxes {
    float right = 0.0f, up = 0.0f, forward = 0.0f;
    bool any() const { return right != 0.0f || up != 0.0f || forward != 0.0f; }
};

inline float flySpeedAfterWheel(float speed, float steps) {
    return std::clamp(speed * std::pow(kFlyWheelStep, steps), kFlySpeedMin, kFlySpeedMax);
}

// One frame of flight: speed (view distances per second) times the distance, a diagonal no faster than a straight line.
inline void flyMove(Camera& c, const FlyAxes& in, float dt, float speed, bool fast) {
    if (!in.any() || c.ortho) return;
    glm::vec3 dir = c.orientation() * glm::vec3(in.right, 0.0f, 0.0f) + glm::vec3(0.0f, in.up, 0.0f) +
                    c.forward() * in.forward;
    const float len = glm::length(dir);
    if (!(len > 1e-6f)) return;
    if (len > 1.0f) dir /= len;
    c.target += dir * (c.distance * std::clamp(speed, kFlySpeedMin, kFlySpeedMax) * (fast ? kFlyFastFactor : 1.0f) * dt);
}

// The view turns about the eye, which stays where it is (a turntable's angles: no roll, the pitch short of the poles).
inline void flyLook(Camera& c, float dxPixels, float dyPixels) {
    if (c.ortho) return;
    const glm::vec3 eye = c.position();
    c.orbit(dxPixels, dyPixels);
    c.target = eye + c.forward() * c.distance;
}

} // namespace sf
