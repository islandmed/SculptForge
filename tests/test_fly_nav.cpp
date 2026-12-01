// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// Fly navigation (src/app/FlyNav.h): the keys move the view along its own axes, the mouse turns it about the eye, the
// distance stays, and the wheel's speed is clamped. The keys and the mode's switches run in tests/ui/fly_nav.sfui.
#include "TestHarness.h"

#include "app/FlyNav.h"

using namespace sf;

namespace {
Camera viewed(float yawDeg, float pitchDeg) {
    Camera c;
    c.target = glm::vec3(1.0f, 2.0f, 3.0f);
    c.distance = 4.0f;
    c.yaw = glm::radians(yawDeg);
    c.pitch = glm::radians(pitchDeg);
    return c;
}
bool near(const glm::vec3& a, const glm::vec3& b, float e = 1e-4f) { return glm::length(a - b) < e; }
} // namespace

TEST(fly_forward_goes_where_the_view_looks) {
    Camera c = viewed(30.0f, -20.0f);
    const glm::vec3 eye = c.position(), look = c.forward();
    FlyAxes in;
    in.forward = 1.0f;
    flyMove(c, in, 0.5f, 1.0f, false); // half a second at one view distance a second: half the distance (2 units)
    CHECK(near(c.position() - eye, look * 2.0f));
    CHECK(near(c.forward(), look)); // the direction is untouched
    CHECK(std::abs(c.distance - 4.0f) < 1e-6f);
    in.forward = -1.0f;
    flyMove(c, in, 0.5f, 1.0f, false);
    CHECK(near(c.position(), eye)); // and back
}

TEST(fly_sideways_and_vertical_axes) {
    Camera c = viewed(90.0f, 35.0f);
    const glm::vec3 eye = c.position(), right = c.orientation() * glm::vec3(1, 0, 0);
    FlyAxes in;
    in.right = 1.0f;
    flyMove(c, in, 1.0f, 0.25f, false); // a quarter of the distance
    CHECK(near(c.position() - eye, right));
    CHECK(std::abs((c.position() - eye).y) < 1e-4f); // (the right axis of a tilted view is still level)
    const glm::vec3 eye2 = c.position();
    in = FlyAxes();
    in.up = -1.0f; // Q: the world's down, whatever the pitch
    flyMove(c, in, 1.0f, 0.25f, false);
    CHECK(near(c.position() - eye2, glm::vec3(0.0f, -1.0f, 0.0f)));
}

TEST(fly_shift_is_faster_and_a_diagonal_is_not) {
    Camera a = viewed(0.0f, 0.0f), b = a, d = a;
    FlyAxes fwd;
    fwd.forward = 1.0f;
    flyMove(a, fwd, 0.1f, 1.0f, false);
    flyMove(b, fwd, 0.1f, 1.0f, true);
    CHECK(std::abs(glm::length(b.target - glm::vec3(1, 2, 3)) / glm::length(a.target - glm::vec3(1, 2, 3)) - kFlyFastFactor) < 1e-3f);
    FlyAxes diag;
    diag.forward = 1.0f;
    diag.right = 1.0f;
    flyMove(d, diag, 0.1f, 1.0f, false);
    CHECK(std::abs(glm::length(d.target - glm::vec3(1, 2, 3)) - glm::length(a.target - glm::vec3(1, 2, 3))) < 1e-4f);
}

TEST(fly_no_keys_or_orthographic_stays_put) {
    Camera c = viewed(10.0f, 10.0f);
    const glm::vec3 t = c.target;
    flyMove(c, FlyAxes(), 1.0f, 1.0f, false);
    CHECK(near(c.target, t));
    FlyAxes in;
    in.forward = 1.0f;
    c.ortho = true;
    flyMove(c, in, 1.0f, 1.0f, false);
    flyLook(c, 50.0f, 20.0f);
    CHECK(near(c.target, t) && c.yaw == glm::radians(10.0f));
}

TEST(fly_look_turns_about_the_eye) {
    Camera c = viewed(20.0f, 5.0f);
    const glm::vec3 eye = c.position();
    flyLook(c, 100.0f, -40.0f);
    CHECK(near(c.position(), eye, 1e-3f)); // the eye did not move
    CHECK(std::abs(c.distance - 4.0f) < 1e-6f);
    CHECK(c.yaw < glm::radians(20.0f)); // the mouse to the right turns the view to the right
    CHECK(c.pitch > glm::radians(5.0f)); // the mouse up looks up
    flyLook(c, 0.0f, -100000.0f); // far past the pole: stops short of it, the view stays upright
    CHECK(c.pitch < glm::radians(89.5f) && c.roll == 0.0f);
    CHECK(near(c.position(), eye, 1e-3f));
}

TEST(fly_look_from_a_rolled_view_stands_upright_about_the_eye) {
    Camera c = viewed(0.0f, 0.0f);
    c.setOrientation(glm::angleAxis(0.7f, glm::normalize(glm::vec3(1, 1, 0))) * c.orientation()); // as free orbiting leaves it
    const glm::vec3 eye = c.position();
    flyLook(c, 3.0f, 3.0f);
    CHECK(near(c.position(), eye, 1e-3f) && c.roll == 0.0f);
}

TEST(fly_wheel_speed_is_scaled_and_clamped) {
    CHECK(std::abs(flySpeedAfterWheel(1.0f, 1.0f) - kFlyWheelStep) < 1e-6f);
    CHECK(std::abs(flySpeedAfterWheel(1.0f, -1.0f) - 1.0f / kFlyWheelStep) < 1e-6f);
    CHECK(flySpeedAfterWheel(1.0f, 1000.0f) == kFlySpeedMax);
    CHECK(flySpeedAfterWheel(1.0f, -1000.0f) == kFlySpeedMin);
}
