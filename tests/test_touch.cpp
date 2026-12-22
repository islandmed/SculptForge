// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Two-finger navigation (phoenix, Discord 11-05): the pairing of fingers into a pan, a pinch and a twist, and the
// pinch's zoom steps (core/TouchGesture.h).
#include "TestHarness.h"

#include "core/TouchGesture.h"
#include "render/Camera.h"

#include <cmath>
#include <limits>
#include <vector>

using namespace sf;

namespace {
bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }
} // namespace

TEST(touch_one_finger_is_not_a_gesture) {
    TouchGesture g;
    TwoFingerStep s;
    g.down(1, {100, 100});
    CHECK(g.fingers() == 1 && !g.gesture());
    CHECK(!g.move(1, {150, 120}, s)); // one finger: a stroke, not navigation
    CHECK(!g.move(7, {0, 0}, s));     // an id that never landed
    g.up(1);
    CHECK(g.fingers() == 0 && !g.gesture());
}

TEST(touch_pinch_pan_twist) {
    TouchGesture g;
    TwoFingerStep s;
    g.down(1, {100, 100});
    g.down(2, {200, 100});
    CHECK(g.gesture());
    // Spread: the second finger moves right by 100, the span doubles; the midpoint moves 50 right.
    CHECK(g.move(2, {300, 100}, s));
    CHECK(near(s.scale, 2.0f) && near(s.angle, 0.0f) && near(s.pan.x, 50.0f) && near(s.pan.y, 0.0f));
    // Both fingers slide down by 40 (two events): each half of a 40 px pan, no pinch or twist.
    CHECK(g.move(1, {100, 140}, s));
    CHECK(near(s.pan.y, 20.0f));
    CHECK(g.move(2, {300, 140}, s));
    CHECK(near(s.pan.y, 20.0f) && near(s.pan.x, 0.0f));
    // Twist clockwise (y down) by 90 degrees about the first finger.
    CHECK(g.move(2, {100, 340}, s));
    CHECK(near(s.angle, 3.14159265f / 2.0f) && near(s.scale, 1.0f));
    // Across -pi / pi: wraps to the short way round.
    TouchGesture w;
    w.down(1, {0, 0});
    w.down(2, {-100, 1});
    CHECK(w.move(2, {-100, -1}, s));
    CHECK(std::abs(s.angle) < 0.05f);
}

TEST(touch_third_finger_and_lifting) {
    TouchGesture g;
    TwoFingerStep s;
    g.down(1, {0, 0});
    g.down(2, {100, 0});
    g.down(3, {50, 50});
    CHECK(g.fingers() == 3);
    CHECK(!g.move(3, {60, 60}, s)); // the third finger doesn't steer
    g.up(1);                        // the pair is now 2 and 3
    CHECK(g.gesture());             // still a gesture until every finger lifts
    CHECK(g.move(3, {60, 0}, s));
    g.up(2);
    g.up(3);
    CHECK(!g.gesture() && g.fingers() == 0);
    // Two fingers on one spot, NaN positions: no pinch or twist from nothing.
    g.down(4, {10, 10});
    g.down(5, {10, 10});
    CHECK(g.move(5, {20, 10}, s));
    CHECK(near(s.scale, 1.0f) && near(s.angle, 0.0f));
    CHECK(!g.move(5, {std::numeric_limits<float>::quiet_NaN(), 0.0f}, s));
    g.clear();
    CHECK(g.fingers() == 0 && !g.gesture());
}

TEST(touch_pinch_zoom_steps) {
    CHECK(near(pinchZoomSteps(1.0f), 0.0f));
    CHECK(pinchZoomSteps(2.0f) > 0.0f && pinchZoomSteps(0.5f) < 0.0f);
    CHECK(near(pinchZoomSteps(0.0f), 0.0f) && near(pinchZoomSteps(-1.0f), 0.0f));
    CHECK(near(pinchZoomSteps(std::numeric_limits<float>::infinity()), 0.0f));
    // Spreading the fingers to twice their span halves the camera's distance (the model looks twice as big).
    Camera c;
    c.distance = 10.0f;
    c.zoom(pinchZoomSteps(2.0f));
    CHECK(near(c.distance, 5.0f, 1e-3f));
}

// A macOS pinch: SDL sends 1 + magnification per event, each the change since the last. The product of the scales is the
// fingers' spread; the camera's distance follows it 1:1 (the model's apparent size tracks the fingers), monotonic.
TEST(native_pinch_follows_the_fingers) {
    Camera c;
    c.distance = 10.0f;
    float spread = 1.0f, prev = c.distance;
    for (int i = 0; i < 40; ++i) {
        const float s = 1.0f + 0.02f + 0.01f * float(i % 3); // fingers spreading, unevenly
        spread *= s;
        c.zoom(pinchZoomSteps(pinchEventScale(s)));
        CHECK(c.distance < prev); // monotonic
        prev = c.distance;
    }
    CHECK(near(c.distance, 10.0f / spread, 1e-2f));
    for (int i = 0; i < 40; ++i) c.zoom(pinchZoomSteps(pinchEventScale(1.0f / (1.0f + 0.02f + 0.01f * float(i % 3)))));
    CHECK(near(c.distance, 10.0f, 1e-2f)); // pinching back returns to where it began (no compounding drift)
    // A stray event (a scale of 0, a negative magnification, a spike) never jumps the view.
    CHECK(pinchEventScale(0.0f) == 1.0f && pinchEventScale(-0.5f) == 1.0f);
    CHECK(pinchEventScale(1e6f) <= 1.25f && pinchEventScale(1e-6f) >= 0.8f);
    CHECK(pinchEventScale(std::numeric_limits<float>::quiet_NaN()) == 1.0f);
}

namespace {
// A macOS two-finger swipe: fractional deltas at 120 Hz while two fingers are down, then the system's momentum (a
// decaying tail) after they lift. Returns the camera distance after it, from 10.
float swipe(PreciseWheelZoom& z, double& t, float dir, int liveEvents, int momentumEvents, bool fingerEvents,
            float perEvent = 0.6f, std::vector<float>* trace = nullptr) {
    Camera c;
    c.distance = 10.0f;
    for (int i = 0; i < liveEvents; ++i, t += 1.0 / 120.0) {
        c.zoom(z.steps(dir * perEvent, t, fingerEvents ? 2 : -1));
        if (trace) trace->push_back(c.distance);
    }
    float m = perEvent * 1.5f; // (momentum starts at the swipe's speed and decays)
    for (int i = 0; i < momentumEvents; ++i, t += 1.0 / 120.0) {
        if (!fingerEvents && i == 0) m = perEvent * 0.4f; // (with no finger events: the tail is what tells)
        c.zoom(z.steps(dir * m, t, fingerEvents ? 0 : -1));
        if (trace) trace->push_back(c.distance);
        m *= 0.95f;
    }
    return c.distance;
}
} // namespace

TEST(precise_wheel_zooms_gently_and_in_proportion) {
    // A plain wheel's notch is a full step, as before.
    {
        PreciseWheelZoom z;
        CHECK(near(z.steps(1.0f, 0.0, -1), 1.0f) && near(z.steps(-3.0f, 0.1, -1), -3.0f) && !z.precise());
    }
    // A swipe zooms in, monotonically and boundedly: 30 events of 6 points (180 points, a firm swipe) stay well under what
    // the wheel would do with the same units (0.88^18: x0.1), and never pass through the model.
    PreciseWheelZoom z;
    double t = 0.0;
    std::vector<float> trace;
    const float d30 = swipe(z, t, 1.0f, 30, 0, true, 0.6f, &trace);
    CHECK(z.precise());
    for (size_t i = 1; i < trace.size(); ++i) CHECK(trace[i] <= trace[i - 1]);
    CHECK(d30 < 10.0f && d30 > 4.0f);
    // Proportional: half the distance scrolled is about half the zoom (in steps, i.e. log distance).
    t += 1.0;
    const float d15 = swipe(z, t, 1.0f, 15, 0, true);
    CHECK(std::abs(std::log(10.0f / d15) * 2.0f - std::log(10.0f / d30)) < 0.05f);
    // The other way zooms out by the same amount.
    t += 1.0;
    const float out = swipe(z, t, -1.0f, 30, 0, true);
    CHECK(near(std::log(out / 10.0f), std::log(10.0f / d30), 1e-3f));
    // One spike event (a fast flick's 50 points) is capped.
    t += 1.0;
    CHECK(z.steps(5.0f, t, 2) <= PreciseWheelZoom::kMaxStep);
}

TEST(precise_wheel_momentum_dies_fast) {
    // After the fingers lift, 120 momentum events (a second of the system's tail) add little and stop within the window.
    PreciseWheelZoom z;
    double t = 0.0;
    const float live = swipe(z, t, 1.0f, 30, 0, true);
    t = 0.0;
    PreciseWheelZoom z2;
    std::vector<float> trace;
    const float withMomentum = swipe(z2, t, 1.0f, 30, 120, true, 0.6f, &trace);
    CHECK(withMomentum <= live);
    CHECK(std::log(live / withMomentum) < 0.25f * std::log(10.0f / live)); // under a quarter more zoom
    for (size_t i = 1; i < trace.size(); ++i) CHECK(trace[i] <= trace[i - 1]); // monotonic
    const size_t still = 30 + size_t(PreciseWheelZoom::kMomentumWindow * 120.0) + 2;
    CHECK(trace.back() == trace[still]); // nothing moves after the window
    // Momentum that turns direction (the system's bounce, a new flick the other way before the stream ends) is ignored.
    PreciseWheelZoom z3;
    t = 0.0;
    swipe(z3, t, 1.0f, 20, 3, true);
    CHECK(z3.momentum());
    CHECK(z3.steps(-0.5f, t, 0) == 0.0f && z3.steps(0.5f, t + 0.01, 0) == 0.0f);
    // Fingers back on: a new live swipe zooms again.
    CHECK(z3.steps(0.5f, t + 0.02, 2) > 0.0f);
    // Without finger events (a Magic Mouse): the decaying tail is taken for momentum and fades too.
    PreciseWheelZoom z4;
    t = 0.0;
    trace.clear();
    const float m4 = swipe(z4, t, 1.0f, 30, 120, false, 0.6f, &trace);
    CHECK(z4.momentum());
    CHECK(std::log(10.0f / m4) < 1.3f * std::log(10.0f / live));
    for (size_t i = 1; i < trace.size(); ++i) CHECK(trace[i] <= trace[i - 1]);
}

// A Mac trackpad's fingers (SDL 3.2: no pinch events): a two-finger scroll's fingers drift apart a little, which zoomed on
// top of its wheel. A pinch zooms 1:1 with the spread; a scroll's spread never zooms.
TEST(trackpad_fingers_pinch_or_scroll_never_both) {
    auto spread = [](float s) { TwoFingerStep st; st.scale = s; return st; };
    // A pinch: the span grows, the midpoint stays. Nothing until kStart, then the whole spread so far, then each step.
    TrackpadPinchLock p;
    float total = 1.0f, applied = 1.0f;
    for (int i = 0; i < 30; ++i) {
        total *= 1.01f;
        applied *= p.step(spread(1.01f));
    }
    CHECK(p.state() == TrackpadPinchLock::State::Pinch);
    CHECK(near(applied, total, 1e-3f)); // 1:1 with the fingers
    // A scroll: the fingers travel together and drift apart by 8%; its wheel came first. Nothing zooms.
    TrackpadPinchLock s;
    s.scrolled(0.2f);
    s.scrolled(0.2f);
    CHECK(s.state() == TrackpadPinchLock::State::Scroll);
    float z = 1.0f;
    for (int i = 0; i < 30; ++i) {
        TwoFingerStep st = spread(1.0026f);
        st.pan = glm::vec2(0.0f, 0.01f);
        z *= s.step(st);
    }
    CHECK(z == 1.0f);
    // The same drift with no wheel yet (the first frames of a scroll): travel says it's no pinch.
    TrackpadPinchLock d;
    z = 1.0f;
    for (int i = 0; i < 30; ++i) {
        TwoFingerStep st = spread(1.0026f);
        st.pan = glm::vec2(0.0f, 0.01f);
        z *= d.step(st);
    }
    CHECK(z == 1.0f && d.state() == TrackpadPinchLock::State::Pending);
    // A locked pinch ignores later wheel (it stays a pinch); a stray tiny wheel doesn't make a pinch a scroll.
    p.scrolled(5.0f);
    CHECK(p.state() == TrackpadPinchLock::State::Pinch);
    TrackpadPinchLock q;
    q.scrolled(0.1f);
    for (int i = 0; i < 10; ++i) q.step(spread(1.02f));
    CHECK(q.state() == TrackpadPinchLock::State::Pinch);
    // Junk steps are ignored.
    TrackpadPinchLock j;
    CHECK(j.step(spread(std::numeric_limits<float>::quiet_NaN())) == 1.0f && j.step(spread(-1.0f)) == 1.0f);
}

TEST(precise_wheel_one_zoom_source_per_pinch) {
    // The scroll a pinch's fingers make as it ends doesn't zoom again; a moment later scrolling works.
    PreciseWheelZoom z;
    z.pinchEnded(5.0);
    CHECK(z.steps(0.3f, 5.05, 2) == 0.0f && z.steps(1.0f, 5.1, -1) == 0.0f);
    CHECK(z.steps(0.3f, 5.0 + PreciseWheelZoom::kAfterPinch + 0.01, 2) > 0.0f);
}

TEST(palm_guard_follows_the_pen) {
    PalmGuard g;
    CHECK(!g.active(0.0)); // no pen yet: fingers count
    g.pen(true, 10.0);
    CHECK(g.active(10.0) && g.active(10.0 + PalmGuard::kSilent - 0.1)); // in range: while it keeps sending
    g.pen(true, 500.0); // (hover, motion, a stroke: every pen event renews it)
    g.pen(false, 501.0);
    CHECK(g.active(501.0) && g.active(501.0 + PalmGuard::kAfterPen - 0.01)); // the hand is still there for a moment
    CHECK(!g.active(501.0 + PalmGuard::kAfterPen + 0.01)); // then fingers count again
    g.pen(true, 600.0);
    CHECK(g.active(600.0 + PalmGuard::kSilent - 0.1));
    // A pen that never says it left stops counting when it falls silent; any pen event renews it.
    CHECK(!g.active(600.0 + PalmGuard::kSilent + 0.1));
    g.pen(true, 700.0);
    CHECK(g.active(701.0));
}

TEST(touch_retain_drops_fingers_whose_lift_was_lost) {
    TouchGesture g;
    g.down(1, {10, 10});
    g.down(2, {50, 10});
    CHECK(g.gesture() && g.fingers() == 2);
    g.up(2);
    CHECK(g.gesture() && g.fingers() == 1); // (still a gesture until all lift)
    g.retain({}); // SDL has no finger down: the first one's lift was lost
    CHECK(g.fingers() == 0 && !g.gesture());
    g.down(3, {20, 20}); // the next touch is a plain press again
    CHECK(!g.gesture());
    g.down(4, {30, 20});
    g.retain({3, 4, 9}); // fingers SDL has down stay, unknown ids are not invented
    CHECK(g.fingers() == 2 && g.gesture());
    g.retain({4});
    CHECK(g.fingers() == 1 && g.gesture());
}

// ---- Multi-finger taps and the three-finger brush drag (Android touch gestures) ----

TEST(multitap_counts_the_fingers_of_a_short_still_touch) {
    for (int n = 2; n <= 4; ++n) {
        MultiTap t;
        for (int i = 0; i < n; ++i) t.down(uint64_t(i + 1), {100.0f + 60.0f * float(i), 200}, 1.0 + 0.01 * i);
        CHECK(t.possible(1.1));
        for (int i = 0; i < n - 1; ++i) CHECK(t.up(uint64_t(i + 1), 1.10 + 0.01 * i) == 0); // not the last
        CHECK(t.up(uint64_t(n), 1.20) == n);
    }
}

TEST(multitap_one_finger_is_not_a_tap) {
    MultiTap t;
    t.down(1, {10, 10}, 0.0);
    CHECK(t.up(1, 0.1) == 0);
}

TEST(multitap_moving_or_holding_is_not_a_tap) {
    MultiTap t;
    t.down(1, {100, 100}, 0.0);
    t.down(2, {200, 100}, 0.02);
    t.move(2, {205, 103}); // a tap's own wobble stays under the slop
    CHECK(t.possible(0.1));
    t.move(2, {240, 100}); // a pan or pinch: 40 px
    CHECK(!t.possible(0.1));
    CHECK(t.up(1, 0.15) == 0 && t.up(2, 0.16) == 0);
    // Held too long: a rest, not a tap.
    t.down(1, {100, 100}, 5.0);
    t.down(2, {200, 100}, 5.01);
    CHECK(!t.possible(5.5));
    CHECK(t.up(1, 5.5) == 0 && t.up(2, 5.51) == 0);
}

TEST(multitap_a_late_or_fifth_finger_spoils_it) {
    MultiTap t;
    t.down(1, {0, 0}, 0.0);
    t.down(2, {100, 0}, 0.30); // landed long after the first (kLandSeconds)
    CHECK(t.up(1, 0.31) == 0 && t.up(2, 0.32) == 0);
    MultiTap h;
    for (int i = 0; i < 5; ++i) h.down(uint64_t(i + 1), {float(i) * 50.0f, 0}, 0.0);
    for (int i = 0; i < 5; ++i) CHECK(h.up(uint64_t(i + 1), 0.1) == 0);
    // And a fresh touch afterwards starts clean.
    h.down(1, {0, 0}, 1.0);
    h.down(2, {50, 0}, 1.01);
    CHECK(h.up(1, 1.05) == 0 && h.up(2, 1.06) == 2);
}

TEST(multitap_four_fingers_may_land_a_fifth_of_a_second_apart) {
    // A hand's four fingers rarely land within 0.15 s (member report, Android 0.15.0: the four-finger tap did nothing).
    MultiTap t;
    for (int i = 0; i < 4; ++i) t.down(uint64_t(i + 1), {100.0f + 60.0f * float(i), 200}, 1.0 + 0.06 * i);
    CHECK(t.possible(1.25));
    for (int i = 0; i < 3; ++i) CHECK(t.up(uint64_t(i + 1), 1.25 + 0.01 * i) == 0);
    CHECK(t.up(4, 1.30) == 4);
}

TEST(touch_tap_action_four_fingers_fill_the_screen_the_way_the_device_can) {
    CHECK(touchTapAction(2, false) == TouchTapAction::Undo && touchTapAction(2, true) == TouchTapAction::Undo);
    CHECK(touchTapAction(3, false) == TouchTapAction::Redo && touchTapAction(3, true) == TouchTapAction::Redo);
    CHECK(touchTapAction(4, false) == TouchTapAction::Fullscreen); // a window on a desktop touch screen
    CHECK(touchTapAction(4, true) == TouchTapAction::CleanView);   // Android is fullscreen already: hide the panels
    CHECK(touchTapAction(1, true) == TouchTapAction::None && touchTapAction(5, true) == TouchTapAction::None);
}

TEST(multitap_ignores_nonfinite_input) {
    MultiTap t;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    t.down(1, {nan, 0}, 0.0);
    CHECK(!t.possible(0.0));
    t.down(1, {0, 0}, 0.0);
    t.down(2, {50, 0}, 0.01);
    t.move(2, {nan, nan});
    CHECK(t.possible(0.05));
    CHECK(t.up(2, nan) == 0); // (the last finger is still down)
    CHECK(t.up(1, 0.1) == 2); // (the bad move was ignored, so it still counts)
}

TEST(brush_drag_locks_to_the_dominant_axis) {
    BrushDrag d;
    d.begin({300, 300});
    CHECK(!d.update({305, 296})); // inside the slop: nothing yet
    CHECK(d.axis() == BrushDrag::Axis::None);
    // Up and a little sideways: Size, and the amount counts from where it locked.
    CHECK(d.update({310, 270}));
    CHECK(d.axis() == BrushDrag::Axis::Size && near(d.along(), 0.0f));
    CHECK(d.update({340, 220})); // sideways drift is ignored once locked
    CHECK(d.axis() == BrushDrag::Axis::Size && near(d.along(), 50.0f));
    CHECK(d.update({340, 290})); // down: negative
    CHECK(near(d.along(), -20.0f));
    // Sideways first: Intensity, right positive.
    d.begin({300, 300});
    CHECK(d.update({340, 310}));
    CHECK(d.axis() == BrushDrag::Axis::Intensity);
    CHECK(d.update({400, 330}));
    CHECK(near(d.along(), 60.0f));
    CHECK(d.update({300, 330}));
    CHECK(near(d.along(), -40.0f));
}

TEST(brush_drag_intensity_stays_in_range) {
    CHECK(near(touchIntensityDrag(0.5f, 150.0f, 300.0f), 1.0f));
    CHECK(near(touchIntensityDrag(0.5f, 75.0f, 300.0f), 0.75f));
    CHECK(near(touchIntensityDrag(0.5f, -900.0f, 300.0f), 0.0f));
    CHECK(near(touchIntensityDrag(0.5f, std::numeric_limits<float>::infinity(), 300.0f), 0.5f));
    CHECK(near(touchIntensityDrag(0.4f, 10.0f, 0.0f), 0.4f));
}

TEST(touch_centroid_is_the_middle_of_every_finger) {
    TouchGesture g;
    CHECK(near(g.centroid().x, 0.0f));
    g.down(1, {0, 0});
    g.down(2, {90, 0});
    g.down(3, {0, 90});
    CHECK(near(g.centroid().x, 30.0f) && near(g.centroid().y, 30.0f));
}

TEST(multitap_retain_drops_a_lost_lift) {
    MultiTap t;
    t.down(1, {0, 0}, 0.0);
    t.down(2, {50, 0}, 0.01);
    t.retain({2}); // finger 1's lift never arrived
    CHECK(!t.possible(0.02));
    CHECK(t.up(2, 0.05) == 0); // (not a tap: a finger was lost)
    t.down(1, {0, 0}, 3.0); // the next touch starts clean
    t.down(2, {50, 0}, 3.01);
    CHECK(t.up(1, 3.05) == 0 && t.up(2, 3.06) == 2);
}
