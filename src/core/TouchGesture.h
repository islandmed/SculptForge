// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Two-finger navigation on a touch screen or a trackpad (phoenix, Discord 11-05): which fingers are down and how
// a pair of them moved since the last event, as a pan, a pinch and a twist. Independent of SDL so it can be unit
// tested; the app side (finger and pinch events to the camera, one finger still sculpting) is src/app/Touch.cpp.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace sf {

// One move of a pair of fingers, in the coordinates the fingers were given in.
struct TwoFingerStep {
    glm::vec2 pan{0.0f}; // how far the point between the two fingers moved
    float scale = 1.0f;  // new distance between them / old distance (> 1: spread apart, zoom in)
    float angle = 0.0f;  // radians the line between them turned, -pi .. pi (> 0: clockwise with y down)
};

class TouchGesture {
public:
    static constexpr size_t kMaxFingers = 10;

    // A finger landed (an id already down moves there instead).
    void down(uint64_t id, glm::vec2 p);
    // A finger moved. True when two or more are down and the first two (in landing order) moved as a pair: `step`
    // says how. Unknown ids and non-finite positions are ignored.
    bool move(uint64_t id, glm::vec2 p, TwoFingerStep& step);
    void up(uint64_t id);
    // Only the fingers in `live` stay down: a finger whose lift never arrived (a window that lost focus, a rotation,
    // split screen) would keep every later touch a gesture. All lifted: the gesture is over.
    void retain(const std::vector<uint64_t>& live);
    void clear();
    int fingers() const { return int(fingers_.size()); }
    // The point between all the fingers down (0,0 with none).
    glm::vec2 centroid() const;
    // Two or more fingers have been down at once since the first one landed (until all are lifted): the touch is a
    // gesture, not a stroke.
    bool gesture() const { return gesture_; }

private:
    struct Finger {
        uint64_t id;
        glm::vec2 p;
    };
    std::vector<Finger> fingers_;
    bool gesture_ = false;
};

// Multi-finger taps (Android touch gestures, member request 11-30): two fingers tap = undo, three = redo, four =
// fullscreen. A tap is short (every finger down and lifted within kTapSeconds, all landing within kLandSeconds of the
// first) and still (no finger strays more than `slop` from where it landed), so it never mistakes a pan, pinch or twist
// for one. Seconds are any steady clock's; positions the fingers' own coordinates.
class MultiTap {
public:
    static constexpr double kTapSeconds = 0.35;
    static constexpr double kLandSeconds = 0.25; // (four fingers rarely land within 0.15 s: Android member report 11-30)
    static constexpr int kMaxTapFingers = 4; // a fifth finger is a hand resting
    float slop = 14.0f;                      // pixels

    void down(uint64_t id, glm::vec2 p, double now);
    void move(uint64_t id, glm::vec2 p);
    // A finger lifted. When it was the last: 2..4 for a tap of that many fingers, else 0.
    int up(uint64_t id, double now);
    // The touch could still turn out a tap (nothing strayed, not held too long, not too many fingers): the view's
    // pan and pinch hold still meanwhile, so a tap never nudges it.
    bool possible(double now) const { return ok_ && !fingers_.empty() && now - startAt_ <= kTapSeconds; }
    // Only the fingers in `live` stay down (a lift that was lost); the touch is then no tap.
    void retain(const std::vector<uint64_t>& live);
    void clear();

private:
    struct Finger {
        uint64_t id;
        glm::vec2 start;
    };
    std::vector<Finger> fingers_;
    bool ok_ = false;
    int most_ = 0;
    double startAt_ = 0.0;
};

// What a tap of `fingers` fingers (2 to 4) does. Four fingers fill the screen: on a desktop that is the window's
// fullscreen; on a phone or tablet the system already gives the app the whole screen (SDL's fullscreen changes nothing
// there), so it hides the panels instead (Clean view), and the same tap brings them back.
enum class TouchTapAction { None, Undo, Redo, Fullscreen, CleanView };
TouchTapAction touchTapAction(int fingers, bool handheld);

// Three fingers dragging: up and down changes the brush Size, left and right the Intensity. Once the fingers have
// moved `slop` pixels the drag locks to the way they went (whichever is further) and stays on it until they lift, so
// a slightly diagonal drag never changes both. The amount counts from the point it locked (no jump).
class BrushDrag {
public:
    enum class Axis { None, Size, Intensity };
    float slop = 14.0f; // pixels
    // The fingers (their centroid) are at `c`: a new drag from here. Call again whenever the finger count changes.
    void begin(glm::vec2 c) {
        origin_ = c;
        axis_ = Axis::None;
        along_ = 0.0f;
    }
    // Returns true while the drag is locked to an axis; along() then says how far.
    bool update(glm::vec2 c);
    Axis axis() const { return axis_; }
    // Pixels since it locked: up (Size) or right (Intensity) is positive.
    float along() const { return along_; }

private:
    glm::vec2 origin_{0.0f};
    Axis axis_ = Axis::None;
    float along_ = 0.0f;
};

// Intensity (0..1) after dragging `dx` pixels right from `start`: the whole range takes `fullPx` pixels.
float touchIntensityDrag(float start, float dx, float fullPx);

// Camera::zoom steps (x0.88 of the distance each) for a pinch that spread the fingers by `scale`: the model grows
// on screen by about the same factor. 0 for a scale that isn't finite and positive.
float pinchZoomSteps(float scale);

// Palm rejection: the hand holding a pen rests on the screen. A finger that lands while the pen is in range, or within
// kAfterPen seconds of its leaving, is a palm, not a gesture. Seconds are any steady clock's.
class PalmGuard {
public:
    static constexpr double kAfterPen = 0.3;
    // A pen in range sends hover events all the while; none for this long means it left without telling us (a driver
    // that never sends the proximity-out), and fingers count again.
    static constexpr double kSilent = 3.0;
    double afterPen = kAfterPen; // (a UI test stretches it: its frames run faster than the clock)
    double silent = kSilent;
    void pen(bool inRange, double now) { inRange_ = inRange; lastEvent_ = now; nearUntil_ = now + afterPen; } // any pen event
    bool active(double now) const { return (inRange_ && now < lastEvent_ + silent) || now < nearUntil_; }

private:
    bool inRange_ = false;
    double lastEvent_ = 0.0;
    double nearUntil_ = 0.0;
};

} // namespace sf
