// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Touch screens and trackpads (phoenix, Discord 11-05: pinch and two-finger rotate did nothing on macOS). SDL sends
// a finger event for each finger on a touch screen, and on macOS and Windows for each finger on a trackpad too; SDL
// 3.4 adds pinch events (a macOS trackpad's pinch). Two fingers that land over the 3D view navigate it:
//   touch screen: the point between them pans, spreading them zooms, twisting them rolls the view;
//   trackpad: spreading zooms and twisting rolls (two-finger scrolling stays the wheel, as before).
// One finger on a touch screen still sculpts through the mouse events SDL makes from it; its press waits kTouchHold
// (or until the finger moves) for a second finger, so starting a pinch never drops a dab. The pairing math is in
// core/TouchGesture.h. User guide: docs/guide/navigation.md.
#include "app/App.h"
#include "app/Shell.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

constexpr float kTouchTwistStart = 0.17f; // radians (10 degrees) of twist before it rolls: a pinch alone doesn't
constexpr float kTouchPinchStart = 0.05f; // log scale a trackpad pinch must reach before its scroll is dropped
constexpr float kTrackpadAspect = 1.5f;   // a trackpad's width over its height (its coordinates are 0..1 each way;
                                          // Demo touch_pinch assumes the same)

double now() { return double(SDL_GetTicksNS()) * 1e-9; }

constexpr float kTouchTapSlopPx = 14.0f;      // a tap's fingers may drift this far (times the UI scale)
constexpr float kTouchIntensityFullPx = 300.0f; // pixels of three-finger drag for the whole Intensity range (times the UI scale)

} // namespace

// SDL stamps every event with the clock SDL_GetTicksNS reads; a scripted touch (UI tests) stamps its own frame time.
double App::touchTime(const SDL_Event& e) const {
    return e.common.timestamp != 0 ? double(e.common.timestamp) * 1e-9 : now();
}

// Fingers navigate and the pen sculpts: chosen in Preferences > Input, else on once a pen has come near the window on
// this machine (SDL can't list pens, they show themselves with their first event: remembered in the preferences).
// Android's finger sculpts; its default stays.
bool App::touchFingersNavigate() const {
    if (uiPrefs_.touchFingerNav >= 0) return uiPrefs_.touchFingerNav == 1;
#ifdef __ANDROID__
    return false;
#else
    return penSeen_ || uiPrefs_.penEverSeen;
#endif
}

bool App::touchTapGesturesOn() const {
    return touchFingersNavigate() || uiPrefs_.touchTapUndo || uiPrefs_.touchTapRedo || uiPrefs_.touchTapFullscreen;
}

void App::touchEvent(const SDL_Event& e) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
    if (e.type == SDL_EVENT_PINCH_BEGIN || e.type == SDL_EVENT_PINCH_UPDATE || e.type == SDL_EVENT_PINCH_END) {
        touchNativePinch_ = true;
        if (e.type == SDL_EVENT_PINCH_BEGIN) ++penDiag_.pinches;
        if (e.type == SDL_EVENT_PINCH_UPDATE && !ImGui::GetIO().WantCaptureMouse &&
            canvasRect().contains(mouseX_, mouseY_)) {
            camera_.zoom(pinchZoomSteps(e.pinch.scale));
            touchPinching_ = true;
        }
        if (e.type == SDL_EVENT_PINCH_END) touchPinching_ = false;
        return;
    }
#endif
    const SDL_TouchFingerEvent& f = e.tfinger;
    if (f.touchID == SDL_MOUSE_TOUCHID) return; // SDL's touches made from the mouse
    if (f.touchID == SDL_PEN_TOUCHID) { // ... and from the pen (off, SDL_HINT_PEN_TOUCH_EVENTS; a system SDL may not be)
        ++penDiag_.penTouchEvents;
        return;
    }
    if (e.type == SDL_EVENT_FINGER_DOWN) ++penDiag_.fingers;
    if (e.type == SDL_EVENT_FINGER_DOWN && palmGuard()) { // a palm (palmGuard): never part of a gesture
        // ... unless it's a trackpad's: that is never a palm (pen in one hand, trackpad in the other)
        const SDL_TouchDeviceType t = f.touchID == kUiTestTrackpad ? SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE
                                                                  : SDL_GetTouchDeviceType(f.touchID);
        if (t != SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE && t != SDL_TOUCH_DEVICE_INDIRECT_RELATIVE) return;
    }
    if (e.type == SDL_EVENT_FINGER_DOWN && touch_.fingers() > 0) {
        // A finger SDL no longer has down (its lift was lost) isn't one: it would keep this touch a gesture, and a
        // gesture's touches never reach the canvas or the panels. (Scripted touches have no device to ask.)
        int n = 0;
        if (SDL_Finger** live = SDL_GetTouchFingers(f.touchID, &n)) {
            std::vector<uint64_t> ids{uint64_t(f.fingerID)};
            for (int i = 0; i < n; ++i) ids.push_back(uint64_t(live[i]->id));
            SDL_free(live);
            touch_.retain(ids);
            touchTap_.retain(ids);
            if (touch_.fingers() == 0) touchReset();
        }
    }
    if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
        // A tap's last finger lifts: its action runs (a cancelled touch is never a tap).
        int tapped = 0;
        if (e.type == SDL_EVENT_FINGER_UP) tapped = touchTap_.up(f.fingerID, touchTime(e));
        else touchTap_.clear();
        touch_.up(f.fingerID);
        if (touchBrushFingers_ != touch_.fingers()) touchBrushFingers_ = 0; // (the drag starts over with the count)
        if (tapped >= 2 && touchNavigates_ && touchDirect_) touchRunTap(tapped);
        if (e.type == SDL_EVENT_FINGER_CANCELED) touchPalm_ = false; // (no mouse release comes for it)
        if (touch_.fingers() == 0) {
            touchTwisting_ = touchPinching_ = false;
            touchTwistSum_ = touchZoomSum_ = 0.0f;
            touchSwallowMouse_ = false; // (its mouse release came first; this one is for a release SDL never sent)
        }
        return;
    }
    glm::vec2 p;
    if (e.type == SDL_EVENT_FINGER_DOWN && touch_.fingers() == 0) {
        const SDL_TouchDeviceType t = f.touchID == kUiTestTrackpad ? SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE
                                                                  : SDL_GetTouchDeviceType(f.touchID);
        touchDirect_ = t != SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE && t != SDL_TOUCH_DEVICE_INDIRECT_RELATIVE;
    }
    if (touchDirect_) { // window coordinates, as the mouse's
        int w = 0, h = 0;
        SDL_GetWindowSize(window_, &w, &h);
        p = glm::vec2(f.x * float(w), f.y * float(h));
    } else {
        p = glm::vec2(f.x * kTrackpadAspect, f.y);
    }
    if (e.type == SDL_EVENT_FINGER_DOWN) {
        if (touch_.fingers() == 0) { // the first finger decides whether this touch is the view's
            const glm::vec2 at = touchDirect_ ? p : glm::vec2(mouseX_, mouseY_);
            touchNavigates_ = !ImGui::GetIO().WantCaptureMouse && canvasRect().contains(at.x, at.y);
        }
        const bool wasGesture = touch_.gesture();
        if (touchDirect_) { // (a trackpad's taps are the system's)
            if (touch_.fingers() == 0) touchUndoDepth_ = doc_.undo.undoCount();
            touchTap_.slop = kTouchTapSlopPx * uiScale_;
            touchTap_.down(f.fingerID, p, touchTime(e));
        }
        touch_.down(f.fingerID, p);
        if (touchDirect_ && touch_.fingers() == 3 && touchNavigates_) { // three fingers: a brush drag may begin
            touchBrush_.slop = kTouchTapSlopPx * uiScale_;
            touchBrush_.begin(touch_.centroid());
            touchBrushFingers_ = 3;
        } else {
            touchBrushFingers_ = 0;
        }
        if (touch_.gesture() && !wasGesture && touchNavigates_) {
            SDL_Log("touch: two-finger %s gesture", touchDirect_ ? "touch screen" : "trackpad");
            if (touchDirect_) {
                // The first finger's press never reaches the canvas; a stroke it already began ends here.
                touchPress_.held = false;
                touchSwallowMouse_ = true;
                if (drag_ != Drag::None) onMouseUp();
            }
        }
        return;
    }
    if (e.type == SDL_EVENT_FINGER_MOTION) {
        if (touchDirect_) touchTap_.move(f.fingerID, p);
        TwoFingerStep step;
        const bool pair = touch_.move(f.fingerID, p, step);
        if (touchDirect_ && touchNavigates_ && touchBrushDragOn() && touch_.fingers() == 3) {
            touchBrushUpdate(); // three fingers drag the brush, they don't steer the view
            return;
        }
        if (!pair || !touchNavigates_) return;
        // A touch that may still be a tap keeps the view still: its fingers wobble a little (MultiTap::slop).
        if (touchDirect_ && touchTapGesturesOn() && touchTap_.possible(touchTime(e))) return;
        touchApply(step);
    }
}

// A tap of `fingers` fingers (2 to 4) on the 3D view ended: the gesture it is, when its setting is on.
void App::touchRunTap(int fingers) {
    const bool on = fingers == 2 ? uiPrefs_.touchTapUndo || touchFingersNavigate() : fingers == 3 ? uiPrefs_.touchTapRedo
                    : fingers == 4 ? uiPrefs_.touchTapFullscreen : false;
    if (!on) return;
    SDL_Log("touch: %d-finger tap", fingers);
    ++touchTapsRun_[fingers];
    // A second finger that landed after the first one's press went through left a dab behind: it is no part of
    // what the tap undoes (and having cleared the redo steps, it leaves a redo nothing to do).
    size_t stray = 0;
    if (doc_.undo.undoCount() > touchUndoDepth_) stray = doc_.undo.undoCount() - touchUndoDepth_;
    for (size_t i = 0; i < stray; ++i) runCommand("undo");
    if (fingers == 2) runCommand("undo");
    else if (fingers == 3 && stray == 0) runCommand("redo");
    else if (fingers == 4) {
#ifdef __ANDROID__
        constexpr bool handheld = true;
#else
        constexpr bool handheld = false;
#endif
        if (touchTapAction(4, handheld) == TouchTapAction::CleanView) setCleanView(!cleanView_);
        else runCommand("view.fullscreen");
    }
}

// Three fingers moved: up and down is the brush Size, left and right the Intensity (each only while its setting is on).
void App::touchBrushUpdate() {
    if (touchBrushFingers_ != 3) return;
    const bool locked = touchBrush_.axis() != BrushDrag::Axis::None;
    if (!touchBrush_.update(touch_.centroid())) return;
    if (!locked) { // the moment it locked: what it counts from
        touchBrushSize0_ = radiusPx_;
        touchBrushIntensity0_ = heldIntensity();
    }
    if (touchBrush_.axis() == BrushDrag::Axis::Size) {
        if (!uiPrefs_.touchDragSize) return;
        radiusPx_ = drawSizeScrub(touchBrushSize0_, touchBrush_.along());
        toastInViewport(drawSizeStatus(), 1.0);
    } else {
        if (!uiPrefs_.touchDragIntensity) return;
        float& v = heldIntensity();
        v = std::max(0.01f, touchIntensityDrag(touchBrushIntensity0_, touchBrush_.along(), kTouchIntensityFullPx * uiScale_));
        toastInViewport(tr(heldIntensityName().c_str()) + std::string(" ") + std::to_string(int(std::lround(v * 100.0f))), 1.0);
    }
}

void App::touchApply(const TwoFingerStep& step) {
    if (touchDirect_ && (step.pan.x != 0.0f || step.pan.y != 0.0f)) {
        const float h = canvasHeight();
        camera_.pan(step.pan.x, step.pan.y, h);
    }
    if (step.scale != 1.0f && (touchDirect_ || !touchNativePinch_)) {
        camera_.zoom(pinchZoomSteps(step.scale));
        touchZoomSum_ += std::log(step.scale);
    }
    // A twist rolls the view once it is clearly meant (a pinch's fingers turn a little on their own): then the
    // whole twist so far, so the view stays under the fingers.
    // A rotation lock (Turntable, X or Z axis) keeps the view upright about its axis: a twist would tilt it, so it
    // is ignored (one finger's orbit stays turntable yaw).
    const bool locked = forceTurntable_ || uiPrefs_.orbitLock != 0;
    float roll = 0.0f;
    if (!locked) {
        touchTwistSum_ += step.angle;
        if (touchTwisting_) roll = step.angle;
        else if (std::abs(touchTwistSum_) > kTouchTwistStart) {
            touchTwisting_ = true;
            roll = touchTwistSum_;
        }
    }
    if (roll != 0.0f) {
        if (autoOrtho_) { // an axis view turned: back to perspective, as when orbiting with the mouse
            camera_.ortho = false;
            autoOrtho_ = false;
        }
        // The fingers turn clockwise on screen (y down, step.angle > 0): the camera turns counterclockwise about its
        // view axis, so the model follows them clockwise (Invert twist: the other way).
        camera_.setOrientation(camera_.orientation() * glm::angleAxis(uiPrefs_.invertTwist ? -roll : roll, glm::vec3(0, 0, 1)));
        orbitStarted_ = false;
    }
    if (!touchDirect_ && (touchTwisting_ || std::abs(touchZoomSum_) > kTouchPinchStart)) touchPinching_ = true;
}

// Fingers that were down when the window lost focus, rotated or resized never report their lift here.
void App::touchReset() {
    touch_.clear();
    touchTwisting_ = touchPinching_ = false;
    touchTwistSum_ = touchZoomSum_ = 0.0f;
    touchSwallowMouse_ = false;
    touchPalm_ = false;
    touchPress_.held = false;
    touchTap_.clear();
    touchBrushFingers_ = 0;
}

bool App::palmGuard() const {
    return (uiPrefs_.tablet.palmRejection || touchFingersNavigate()) && palm_.active(double(SDL_GetTicksNS()) * 1e-9);
}

// A palm's touch: its mouse events never reach the canvas or the UI (App::dispatchEvent asks first), press to release.
bool App::palmMouseEvent(const SDL_Event& e) {
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which == SDL_TOUCH_MOUSEID && palmGuard()) touchPalm_ = true;
    if (touchPalm_ && (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_MOTION ||
                       e.type == SDL_EVENT_MOUSE_BUTTON_UP)) {
        const SDL_MouseID which = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.which : e.button.which;
        if (which == SDL_TOUCH_MOUSEID) {
            if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) touchPalm_ = false;
            return true;
        }
    }
    return false;
}

// An edge swipe (owner 12-10, "edge-swipe to open on touch"): a finger lands in the outer strip of the window (kTouchEdgeZone logical
// px) on the side where a shelf is folded and slides inward kTouchEdgeSwipe px: that shelf opens, like its pill. A tap on the pill
// itself is not a swipe. Pens and mice never come here (SDL_TOUCH_MOUSEID only).
bool App::touchEdgeEvent(const SDL_Event& e) {
    const float s = uiScale_;
    switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.which != SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT) return false;
        touchEdge_ = {};
        if (!touchLayout() || !shell_.shelves || layout_.customize || touchSwallowMouse_ || touch_.gesture() ||
            ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
            return false;
        const float W = ImGui::GetIO().DisplaySize.x, x = e.button.x, y = e.button.y;
        const bool left = x < shell::kTouchEdgeZone * s, right = x > W - shell::kTouchEdgeZone * s;
        if (!left && !right) return false;
        for (const int k : {kShelfLeft, kShelfRight}) {
            const CanvasRect& h = shell_.shelfHandle[k]; // (a folded shelf's pill; w 0 = the shelf is shown)
            if (!(h.w > 0.0f && h.h > 0.0f) || h.contains(x, y)) continue;
            if ((h.x + h.w * 0.5f < W * 0.5f) != left) continue;
            touchEdge_ = {true, false, k, x};
            return true; // (held back from the canvas: a swipe is not a stroke)
        }
        return false;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        if (e.motion.which != SDL_TOUCH_MOUSEID || !touchEdge_.held) return false;
        const float inward = (touchEdge_.x0 < ImGui::GetIO().DisplaySize.x * 0.5f) ? e.motion.x - touchEdge_.x0 : touchEdge_.x0 - e.motion.x;
        if (!touchEdge_.opened && inward >= shell::kTouchEdgeSwipe * s) {
            touchEdge_.opened = true;
            setShelfHidden(touchEdge_.shelf, false);
            layout_.handleHintSeen = layout_.sculptHintSeen = true; // (it found the way: the bubbles have no more to say)
            noteLayoutChanged();
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which != SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT || !touchEdge_.held) return false;
        touchEdge_ = {};
        return true;
    default:
        return false;
    }
}

bool App::touchMouseEvent(const SDL_Event& e) {
    if (touchEdgeEvent(e)) return true;
    switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.which != SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT) return false;
        if (touchSwallowMouse_ || touch_.gesture()) return true;
        if (ImGui::GetIO().WantCaptureMouse || !canvasRect().contains(e.button.x, e.button.y)) return false;
        touchPress_ = {true, e.button.x, e.button.y, e.button.clicks, now()};
        mouseX_ = e.button.x;
        mouseY_ = e.button.y;
        redrawIn(kTouchHold); // (the loop wakes to let it through: touchTick)
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which != SDL_TOUCH_MOUSEID) return false;
        if (touchSwallowMouse_ || touch_.gesture()) return true;
        if (touchPress_.held) {
            const float slop = 10.0f * uiScale_;
            if (std::hypot(e.motion.x - touchPress_.x, e.motion.y - touchPress_.y) < slop) return true;
            touchFlushPress(); // moving: a stroke, the motion follows
        }
        return false;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which != SDL_TOUCH_MOUSEID || e.button.button != SDL_BUTTON_LEFT) return false;
        if (touchSwallowMouse_) {
            touchSwallowMouse_ = false;
            if (drag_ != Drag::None) onMouseUp();
            return true;
        }
        if (touchPress_.held) touchFlushPress(); // a tap: one dab
        return false;
    default:
        return false;
    }
}

void App::touchFlushPress() {
    if (!touchPress_.held) return;
    touchPress_.held = false;
    lastInputPen_ = false;
    mouseClicks_ = touchPress_.clicks;
    touchOrbitPress_ = touchFingersNavigate();
    onMouseDown(touchPress_.x, touchPress_.y, SDL_BUTTON_LEFT);
    touchOrbitPress_ = false;
    mouseClicks_ = 1;
}

void App::touchTick() {
    if (touchPress_.held && now() - touchPress_.at >= kTouchHold) touchFlushPress();
}

} // namespace sf
