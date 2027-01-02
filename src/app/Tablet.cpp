// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Graphics tablets: pen pressure through the global curve, the eraser end,
// the pen's side buttons, and Preferences > Tablet (device, live pressure,
// draw-test area, curve editor, mappings). SDL3 reports pens the same way on
// Windows (Windows Ink), macOS, Wayland and X11 and also turns the tip into
// left mouse button events (SDL_PEN_MOUSEID), which the canvas and the UI use
// like a mouse. The settings live in UiPrefs::tablet (saved automatically);
// the math is in core/Tablet.h. User guide: docs/tablet.md.
#include "app/App.h"
#include "app/PopupLog.h"
#include "app/OsModifiers.h"
#include "app/Ui.h"
#include "app/I18n.h"

#include <IconsLucide.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace sf {

namespace {

ImVec4 col(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

constexpr const char* kButtonNames[kPenButtons] = {"Lower button", "Upper button", "Third button"};

} // namespace

// The pen tip works the panels and the canvas as a left mouse button (SDL_PEN_MOUSEID). SDL 3.2 makes those mouse
// events itself, but keeps one "a pen is touching" flag for all pens: on Windows, a pen SDL drops while it touches
// (WM_POINTERCAPTURECHANGED, e.g. when a drag captures the mouse) leaves the flag set, and from then on no pen gets
// a mouse event, while its own events still come. The pen sculpted once, then could neither pick a second brush nor
// sculpt again (#95, Huion Kamvas, display tablets, Wacom with Windows Ink on or off). So SDL's pen mouse events are
// off (SDL_HINT_PEN_MOUSE_EVENTS) and ignored should a system SDL send them anyway, its clicks for the side buttons
// included (those depend on the SDL version; Preferences > Tablet maps the buttons, see penButton). penMouseEvents
// makes the tip's events from the pen's own, in SDL's order, and lets go of the button whenever the pen goes.
bool App::dropPenMouseEvent(const SDL_Event& e) const {
    if (penMouseSending_) return false;
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION: return e.motion.which == SDL_PEN_MOUSEID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: return e.button.which == SDL_PEN_MOUSEID;
    case SDL_EVENT_MOUSE_WHEEL: return e.wheel.which == SDL_PEN_MOUSEID;
    default: return false;
    }
}

void App::sendPenMouse(SDL_EventType type, float x, float y, SDL_WindowID window, Uint64 timestamp) {
    SDL_Event m{};
    m.type = type;
    m.common.timestamp = timestamp; // (the pen sample's time: the pen predictor reads it)
    if (type == SDL_EVENT_MOUSE_MOTION) {
        m.motion.windowID = window;
        m.motion.which = SDL_PEN_MOUSEID;
        m.motion.state = penMouseDown_ ? SDL_BUTTON_LMASK : 0;
        m.motion.x = x;
        m.motion.y = y;
        m.motion.xrel = x - penMouseX_;
        m.motion.yrel = y - penMouseY_;
    } else {
        m.button.windowID = window;
        m.button.which = SDL_PEN_MOUSEID;
        m.button.button = SDL_BUTTON_LEFT;
        m.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        m.button.clicks = 1;
        m.button.x = x;
        m.button.y = y;
    }
    penMouseX_ = x;
    penMouseY_ = y;
    penMouseSending_ = true;
    dispatchEvent(m);
    penMouseSending_ = false;
}

// Every platform's SDL sends a pen sample as its motion, then its axes (Wayland: a tablet frame's motion, touch, then
// pressure and tilt). The stroke moves with the tip's mouse motion, so it took the pressure of the sample before:
// one sample late all along the stroke, and at a press or a lift the dab where the pressure changed got the old one.
// The tip's mouse motion now waits until the same pen's axes that follow it are in (handleEvent), and goes out at
// the next other event or when the batch of events ends (the main loop, keepImGuiOnPen).
void App::flushPenMotion() {
    if (!penMotionHeld_) return;
    penMotionHeld_ = false;
    const bool noise = penNoise_;
    penNoise_ = heldPenNoise_; // (whether that motion was a resting pen's noise)
    penMouseEvents(heldPenMotion_, false);
    penNoise_ = noise;
}

// A tap on a panel's button and the next stroke can arrive in one frame (a heavy model): the button only acts when the interface
// draws, so the stroke would still be the old brush's. The landing then waits for that frame, and every input after it waits behind
// it. They go on as they came: in order, each with its own time, place and pressure.
bool App::holdPenLanding(const SDL_Event& e) {
    const bool input = (e.type >= SDL_EVENT_KEY_DOWN && e.type <= SDL_EVENT_MOUSE_WHEEL && e.type != SDL_EVENT_TEXT_EDITING &&
                        e.type != SDL_EVENT_TEXT_INPUT && e.type != SDL_EVENT_TEXT_EDITING_CANDIDATES) || // (text: SDL's own memory)
                       (e.type >= SDL_EVENT_PEN_PROXIMITY_IN && e.type <= SDL_EVENT_PEN_AXIS) ||
                       (e.type >= SDL_EVENT_FINGER_DOWN && e.type <= SDL_EVENT_FINGER_CANCELED);
    if (heldLanding_.empty()) {
        if (e.type != SDL_EVENT_PEN_DOWN || !penPressOnPanel_ || !ui::LeftButtonWaiting()) return false;
        flushPenMotion(); // (it came before)
    } else if (!input) {
        // Focus lost, the app put in the background: nothing held may be left over behind it.
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WILL_ENTER_BACKGROUND || e.type == SDL_EVENT_DID_ENTER_BACKGROUND)
            replayPenLanding(true);
        return false;
    }
    heldLanding_.push_back(e);
    redrawIn(0.0);
    return true;
}

void App::replayPenLanding(bool now) {
    if (heldLanding_.empty() || (!now && ui::LeftButtonWaiting())) return;
    std::vector<SDL_Event> held;
    held.swap(heldLanding_);
    if (now) penPressOnPanel_ = false; // (so none of them waits again)
    for (const SDL_Event& e : held) handleEvent(e); // (a tap and a landing among them: the rest waits again, still in order)
}

// before: called ahead of the pen event (a pen leaving, or coming back without having left: let go first);
// otherwise after it, as SDL orders them (the pen's touch, then the mouse's button).
void App::penMouseEvents(const SDL_Event& e, bool before) {
    if (before) {
        if ((e.type == SDL_EVENT_PEN_PROXIMITY_OUT || e.type == SDL_EVENT_PEN_PROXIMITY_IN) && penMouseDown_) {
            penMouseDown_ = false;
            sendPenMouse(SDL_EVENT_MOUSE_BUTTON_UP, penMouseX_, penMouseY_, e.pproximity.windowID, e.common.timestamp);
        }
        return;
    }
    switch (e.type) {
    case SDL_EVENT_PEN_DOWN:
        if (penMouseDown_) break; // another pen already touches
        sendPenMouse(SDL_EVENT_MOUSE_MOTION, e.ptouch.x, e.ptouch.y, e.ptouch.windowID, e.common.timestamp);
        penMouseDown_ = true;
        penMouseOwner_ = e.ptouch.which;
        sendPenMouse(SDL_EVENT_MOUSE_BUTTON_DOWN, e.ptouch.x, e.ptouch.y, e.ptouch.windowID, e.common.timestamp);
        break;
    case SDL_EVENT_PEN_UP:
        if (!penMouseDown_ || e.ptouch.which != penMouseOwner_) break;
        penMouseDown_ = false;
        sendPenMouse(SDL_EVENT_MOUSE_BUTTON_UP, e.ptouch.x, e.ptouch.y, e.ptouch.windowID, e.common.timestamp);
        break;
    case SDL_EVENT_PEN_MOTION:
        if (penMouseDown_ && e.pmotion.which != penMouseOwner_) break;
        if (penNoise_ && mouseSincePen_) break; // a resting pen doesn't pull the cursor back from the mouse
        sendPenMouse(SDL_EVENT_MOUSE_MOTION, e.pmotion.x, e.pmotion.y, e.pmotion.windowID, e.common.timestamp);
        if (!penMouseDown_) {
            // A hovering pen presses nothing. Should the UI still hold a left button (a driver's press whose
            // release never came), let go of it: the pen's next tap is a click again.
            ImGuiIO& io = ImGui::GetIO();
            if (io.MouseDown[ImGuiMouseButton_Left] && !(SDL_GetGlobalMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) {
                if (popupOpenNow()) popuplog::note("a hovering pen lets go of a held left button");
                io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            }
        }
        break;
    default:
        break;
    }
}

// Windows Ink and some tablet drivers (Ugee on X11, #7; Huion) send mouse events of their own beside the pen's, often
// at an old position (where the pen last touched). Following those made the brush ring flick between two places,
// the view shake, and the UI see the cursor jump: a click landed somewhere else, a drag on the Move button threw the
// model off the canvas (#13). So while the pen is in range (heard from in the last second) only the pen moves the
// cursor, for the canvas and the UI alike. The left button too while the pen touches (or just touched or lifted):
// a driver's own press beside the pen's, whose release may never come, left the panels holding a button, and the
// pen's next taps were not clicks (#95). A mouse click while the pen only hovers still counts.
bool App::strayMouseMotion(const SDL_Event& e) const {
    const bool motion = e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which != SDL_PEN_MOUSEID;
    const bool left = (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
                      e.button.which != SDL_PEN_MOUSEID && e.button.button == SDL_BUTTON_LEFT;
    if (!motion && !left) return false;
    if (dragFromPen_ && drag_ != Drag::None) return true;
    // A drag the mouse began (its press got through: the pen had been still for 0.1 s) is the mouse's to the end, so a
    // fast flick right after a pen stroke keeps every sample of its path, not only the press and the release (#195).
    if (drag_ != Drag::None) return false;
    if (left) return penInProximity_ && (penTouching_ || clickClockNs() - lastPenTouchNs_ < 100000000ull);
    return penInProximity_ && clickClockNs() - lastPenNs_ < 1000000000ull;
}

// ImGui's SDL backend also reads the system cursor every frame while no button is held (the cursor minus the window
// position, on Windows, macOS and X11). With a pen that cursor can be stale or elsewhere (and in Mouse mode it is
// somewhere else by design), so ImGui's mouse would jump between it and the pen each frame: put it back on the pen.
void App::keepImGuiOnPen() {
    flushPenMotion(); // (the scripted and recording loops: the frame's last pen motion)
    if (popuplog::enabled()) { // (opt-in pop-up log: when one opens and closes, and the pen's and the focus's state then)
        static int was = 0;
        const int now = pickerOpen() ? 1 : quickMenu_.open ? 2 : strokePopup_.open ? 3 : radial_.menu >= 0 ? 4 : popupOpenNow() ? 5 : 0;
        if (now != was) {
            static const char* const names[] = {"none", "size/intensity slider", "Quick Menu", "stroke popup", "radial menu", "menu or list"};
            popuplog::note("pop-up %s %s (pen in range %d, touching %d, window focused %d)", now ? "opened:" : "closed:", names[now ? now : was],
                           int(penInProximity_), int(penTouching_), int(windowFocused_));
            was = now;
        }
    }
    ImGuiIO& io = ImGui::GetIO();
    // A finger has no hover: once it has lifted (and the press has been handled, a few frames on) the pointer leaves, so no tooltip or
    // hover highlight stays on what the finger last touched (ImGui keeps the last position; the SDL backend only clears it when the
    // pointer leaves the window). The next touch sends its position before it presses.
    if (io.MouseSource == ImGuiMouseSource_TouchScreen) {
        if (io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2]) touchIdleFrames_ = 0;
        else if (touchIdleFrames_ < 3 && ++touchIdleFrames_ == 3) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    } else {
        touchIdleFrames_ = 0;
    }
    const bool soft = penSoftCursor();
    io.MouseDrawCursor = soft && !viewportCursorWanted(); // over the view the brush ring is the cursor
    if (!soft && (!penInProximity_ || clickClockNs() - lastPenNs_ >= 1000000000ull)) return;
    io.AddMousePosEvent(mouseX_, mouseY_);
}

// Mouse mode with the pen in range: the system arrow is wherever the driver puts it (where the pen is on the
// tablet, with the driver in pen mode), not where the pen's relative movement took the cursor. It is hidden and
// the panels draw their arrow at the cursor instead, so the arrow, the brush and the clicks agree (#72). (A pen
// resting still in range sends nothing, so this lasts until it leaves or the mouse moves, not a second.)
bool App::penSoftCursor() const { return uiPrefs_.tablet.mouseMode && penInProximity_; }

// A pen moving in range, tip up, that has not touched in the last 0.15 s (a quick tap can be over before the frame that reads
// its click): a pop-up is not closed or confirmed by what a driver sends beside a hovering pen (gh: the S pop-up closing on a
// Wacom on macOS). Not with Windows Ink off (wintabPen_): there the pen's own tap is a mouse click. Only a touch, a real click with the pen away, Esc or a pick closes one.
bool App::penHoveringNow() const {
    const Uint64 now = clickClockNs();
    return !wintabPen_ && penInProximity_ && !penTouching_ && now - lastPenNs_ < 300000000ull && now - lastPenTouchNs_ >= 150000000ull;
}

bool App::popupOpenNow() const {
    return pickerOpen() || quickMenu_.open || strokePopup_.open || radial_.menu >= 0 ||
           ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel); // (context menus, combo lists, the long-press Add to menu)
}

// Mouse mode (Preferences > Tablet): the pen reports where it is on the tablet, but the cursor moves by how far it
// moves, like a mouse: lifting it and putting it down elsewhere leaves the cursor where it was (#54). Every pen
// position, the pen's own events and its mouse events, goes through penCursor_ before anything reads it, and
// the mouse moving the cursor in between moves where the pen carries on from. Only the pen's movement counts, not
// the system cursor: with the tablet driver in pen mode that is where the pen is, which made Mouse mode the same as
// Pen mode (#72, 0.10.8); the arrow follows the cursor instead (penSoftCursor).
void App::mapPenPosition(SDL_Event& e) {
    penCursor_.mouseMode = uiPrefs_.tablet.mouseMode;
    const Uint64 now = SDL_GetTicksNS();
    if (e.type >= SDL_EVENT_PEN_PROXIMITY_IN && e.type <= SDL_EVENT_PEN_AXIS) { // (palmGuard, Touch.cpp)
        palm_.pen(e.type != SDL_EVENT_PEN_PROXIMITY_OUT, double(now) * 1e-9);
        if (e.type == SDL_EVENT_PEN_PROXIMITY_IN || e.type == SDL_EVENT_PEN_DOWN) uiPrefs_.penEverSeen = true; // (Fingers navigate: Touch.cpp)
    }
    switch (e.type) {
    case SDL_EVENT_PEN_PROXIMITY_IN:
    case SDL_EVENT_PEN_PROXIMITY_OUT: penCursor_.proximity(); break;
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_UP: penCursor_.map(e.ptouch.x, e.ptouch.y, now); break;
    case SDL_EVENT_PEN_MOTION: penCursor_.map(e.pmotion.x, e.pmotion.y, now); break;
    case SDL_EVENT_PEN_AXIS: penCursor_.map(e.paxis.x, e.paxis.y, now); break;
    case SDL_EVENT_PEN_BUTTON_DOWN:
    case SDL_EVENT_PEN_BUTTON_UP: penCursor_.map(e.pbutton.x, e.pbutton.y, now); break;
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which == SDL_PEN_MOUSEID) penCursor_.map(e.motion.x, e.motion.y, now);
        else penCursor_.cursorAt(e.motion.x, e.motion.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.which == SDL_PEN_MOUSEID) penCursor_.map(e.button.x, e.button.y, now);
        break;
    default:
        break;
    }
}

// A pen resting in range (laid on the tablet, or held still above it) keeps sending events: tilt and rotation that
// change by a hair, and motion of a fraction of a pixel. Each of them used to count as the pen in use, so for as
// long as it lay there the mouse and trackpad could neither move the cursor nor click (strayMouseMotion, a second
// after the last pen event): with a Wacom, a SpaceMouse and a trackpad on a Mac, the window seemed frozen and the
// mirror's X out of reach (phoenix, Discord 11-05). Now only touching, buttons, coming into range, pressure and
// motion of more than kRestPx count; the rest is noise.
bool App::penRestNoise(const SDL_Event& e) {
    constexpr float kRestPx = 1.5f;
    switch (e.type) {
    case SDL_EVENT_PEN_AXIS: return !(penTouching_ && e.paxis.axis == SDL_PEN_AXIS_PRESSURE);
    case SDL_EVENT_PEN_MOTION:
        // (Whether or not the mouse took the cursor since: that ends the pen's proximity, onMouseMove.)
        if (!penTouching_ && std::hypot(e.pmotion.x - penActiveX_, e.pmotion.y - penActiveY_) < kRestPx)
            return true;
        penActiveX_ = e.pmotion.x;
        penActiveY_ = e.pmotion.y;
        return false;
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_UP:
        penActiveX_ = e.ptouch.x;
        penActiveY_ = e.ptouch.y;
        return false;
    default: return false;
    }
}

// SDL's X11 and Wayland pens lose a sample's pressure (core/Tablet.h); not with Classic pen timing.
void App::holdLostPressure() {
#if defined(__linux__)
    penTracker_.holdLostZero = !uiPrefs_.tablet.classicTiming;
#endif
}

void App::handlePenEvent(const SDL_Event& e) {
    if (!penNoise_) {
        lastPenNs_ = clickClockNs(); // (UI tests: the script's time, as the 1 s rules below count it)
        mouseSincePen_ = false;
    }
    switch (e.type) {
    case SDL_EVENT_PEN_MOTION: penButtonsSync(e.pmotion.pen_state); break;
    case SDL_EVENT_PEN_AXIS: penButtonsSync(e.paxis.pen_state); break;
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_UP: penButtonsSync(e.ptouch.pen_state); break;
    default: break;
    }
    switch (e.type) {
    case SDL_EVENT_PEN_PROXIMITY_IN:
        ++penDiag_.proximity;
        // A pen coming into range while a pen drag is still open: it left without saying so (some drivers never
        // do). End that first, with the buttons it held, instead of carrying the drag on from somewhere else.
        if (penInProximity_ || (dragFromPen_ && drag_ != Drag::None)) penLeft();
        penSeen_ = penInProximity_ = true;
        penJump_ = true;
        penId_ = e.pproximity.which;
        if (const TabletHotplug::Note note = tabletHotplug_.penIn(uint32_t(e.pproximity.which)); note != TabletHotplug::Note::None)
            tabletNote(note, {});
        if (penName_.empty()) detectPenName();
        break;
    case SDL_EVENT_PEN_PROXIMITY_OUT:
        ++penDiag_.proximity;
        penLeft();
        break;
    case SDL_EVENT_PEN_DOWN:
        ++penDiag_.down;
        penDiag_.touchDown();
        penSeen_ = penInProximity_ = penTouching_ = true;
        penId_ = e.ptouch.which;
        penEraser_ = e.ptouch.eraser;
        holdLostPressure();
        penTracker_.touchDown(); // SDL's left button down follows and starts the stroke
        lastPenTouchNs_ = clickClockNs();
        break;
    case SDL_EVENT_PEN_UP:
        // End the stroke here rather than waiting for SDL's mouse button up: the pen may leave
        // proximity right after, and some drivers then never send it.
        // The same for a tip drag on the background (rotate / pan / zoom); a side button's view drag goes on.
        // (A press still waiting for the last stroke has no drag yet: its release waits with it.)
        // A tap whose pressure was lost gets its dab now (core/Tablet.h, #280).
        penTracker_.lifting();
        if (drag_ == Drag::Stroke && dragFromPen_ && firstDabPending_ && penTracker_.pressureLost()) firstDab(lastX_, lastY_);
        if (drag_ == Drag::Stroke && dragFromPen_ && penTracker_.pressureLost()) ++penDiag_.lostStrokes; // (not a tap in a menu)
        if (((drag_ != Drag::None && dragFromPen_) || (holdingPointer_ && lastInputPen_)) && !penNavButton_) onMouseUp();
        ++penDiag_.up;
        penTouching_ = penEraser_ = false;
        penTracker_.touchUp();
        lastPenTouchNs_ = clickClockNs();
        break;
    case SDL_EVENT_PEN_MOTION:
        ++penDiag_.motion;
        if (!penNoise_) penSeen_ = penInProximity_ = true; // (a resting pen doesn't take the cursor back)
        penId_ = e.pmotion.which;
        penTracker_.motion();
        break;
    case SDL_EVENT_PEN_AXIS:
        if (e.paxis.axis == SDL_PEN_AXIS_PRESSURE) {
            ++penDiag_.pressure;
            if (penMotionHeld_) penDiag_.axesAfterMotion = true;
            holdLostPressure();
            if (!penTracker_.sample(e.paxis.value)) ++penDiag_.lostSamples;
            penDiag_.sampled(penTracker_.raw(), penTouching_);
            if (drag_ == Drag::Stroke && firstDabPending_ && penTracker_.readyForFirstDab()) firstDab(lastX_, lastY_);
            // (a waiting press: its first pressure arrives after it, keep it with the press)
            if (holdingPointer_ && !heldPointer_.empty() && heldPointer_.back().kind != HeldPointer::Up && penTracker_.readyForFirstDab() &&
                !heldPointer_.back().pen.readyForFirstDab())
                heldPointer_.back().pen = penTracker_;
        } else {
            ++penDiag_.otherAxes;
            if (e.paxis.axis == SDL_PEN_AXIS_DISTANCE) {
                penTracker_.distance(e.paxis.value);
                if (penTouching_ && e.paxis.value > 0.0f) ++penDiag_.touchDistance;
            }
            if (e.paxis.axis == SDL_PEN_AXIS_XTILT || e.paxis.axis == SDL_PEN_AXIS_YTILT) {
                (e.paxis.axis == SDL_PEN_AXIS_XTILT ? penTiltX_ : penTiltY_) = e.paxis.value;
                penTiltSeen_ = penTiltSeen_ || e.paxis.value != 0.0f;
            }
        }
        break;
    case SDL_EVENT_PEN_BUTTON_DOWN:
    case SDL_EVENT_PEN_BUTTON_UP:
        ++penDiag_.buttons;
        penButton(e.pbutton.button, e.pbutton.down, e.pbutton.x, e.pbutton.y);
        break;
    default:
        break;
    }
}

// A side button's press starts the drag (or the radial menu) where the app's cursor is, which the pen's own motion has
// kept current (the cursor is mouse-mode mapped there, too): the position in the button event is SDL's last one for the
// pen, stale before the first motion since the pen came into range and not the cursor's after the mouse moved it. Taking
// it as the drag's start made the first pen motion a jump of the view across the screen (#216, Wacom on Wayland).
// penJump_ keeps the first motion after coming into range from moving a drag.
void App::penButton(int button, bool down, float x, float y) {
    if (button < 1 || button > 31) return;
    const uint32_t bit = 1u << button;
    if (((penButtons_ & bit) != 0) == down) return;
    penButtons_ = down ? penButtons_ | bit : penButtons_ & ~bit;
    penSeen_ = true;
    if (!canvasRect().contains(mouseX_, mouseY_) && canvasRect().contains(x, y)) mouseX_ = x, mouseY_ = y; // (nothing moved yet)
    x = mouseX_;
    y = mouseY_;
    if (radialPenButton(button, down, x, y)) return; // a radial menu's button (RadialMenu.cpp)
    // Invert and Smooth need nothing here: inputMods() reports them as Alt / Shift while held.
    const PenAction a = penButtonAction(button);
    if (a != PenAction::RotateView && a != PenAction::PanView && a != PenAction::ZoomView && a != PenAction::RightClick) return;
    ImGuiIO& io = ImGui::GetIO();
    if (a == PenAction::RightClick) { // context menus and right-click items in the UI
        io.AddMouseSourceEvent(ImGuiMouseSource_Pen);
        io.AddMouseButtonEvent(ImGuiMouseButton_Right, down);
    }
    if (down) {
        // A pen drag whose end never came (the tip's lift lost, a window that took the pen): end it, the press is a new one.
        if (drag_ != Drag::None && dragFromPen_ && !penTouching_ && !penNavButton_) onMouseUp();
        if (drag_ != Drag::None || io.WantCaptureMouse || !canvasRect().contains(x, y)) return;
        lastInputPen_ = true;
        if (a == PenAction::RightClick) {
            onMouseDown(x, y, SDL_BUTTON_RIGHT); // drag to rotate (Shift: pan), as with the mouse
        } else {
            drag_ = a == PenAction::RotateView ? Drag::Orbit : a == PenAction::PanView ? Drag::Pan : Drag::Zoom;
            dragFromPen_ = true;
        }
        if (drag_ != Drag::None) penNavButton_ = button;
    } else if (penNavButton_ == button) {
        if (a == PenAction::RightClick) rightClickRelease(); // a tap of the button: the QuickMenu, as the mouse's
        // (The way the mouse's release ends it: the orbit's start state, the pivot it picked and the right click's
        // slop are let go too. Without that the next orbit began from the view as this one began, or turned about
        // its pivot: the view shifted and zoomed with the ring elsewhere, #216.)
        if (drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom) onMouseUp();
        penNavButton_ = 0;
    }
}

// Every pen event carries the buttons SDL holds for it. A button the app holds and SDL does not is one whose release the
// app never got (the pen left or the window lost focus with it down, a pop-up took the release): let go of it, or its
// view drag goes on and the tip's next press only navigates (#216, "the stylus stops responding").
void App::penButtonsSync(SDL_PenInputFlags state) {
    for (int b = 1; b <= 5; ++b)
        if ((penButtons_ & (1u << b)) && !(state & (1u << b))) penButton(b, false, mouseX_, mouseY_);
}

void App::penLeft() {
    // A pen lifted out of range mid-stroke: finish the stroke (one undo step) instead of leaving it open.
    if (radial_.hold == RadialHold::Pen) closeRadialMenu(); // a pen button held a radial menu open
    if (drag_ != Drag::None && dragFromPen_) onMouseUp();
    ImGuiIO& io = ImGui::GetIO();
    if (penTouching_) io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    for (int b = 1; b <= kPenButtons; ++b)
        if ((penButtons_ & (1u << b)) && penButtonAction(b) == PenAction::RightClick)
            io.AddMouseButtonEvent(ImGuiMouseButton_Right, false);
    penInProximity_ = penTouching_ = penEraser_ = false;
    penButtons_ = 0;
    penNavButton_ = 0;
    firstDabPending_ = false;
    penTracker_.touchUp();
    penJump_ = true;
    lastInputPen_ = false; // whatever moves the cursor next is a mouse until the pen says otherwise
}

// A tablet plugged in after launch works without a restart (SDL finds its pens as they come into range); this
// forgets what the last one did (its name, pressure, held buttons) and says so in the status bar.
void App::tabletDeviceEvent(const SDL_Event& e) {
    if (e.type == SDL_EVENT_MOUSE_ADDED) {
        wintab_.open(window_); // Windows: a tablet without Windows Ink plugged in after launch
        const char* name = SDL_GetMouseNameForID(e.mdevice.which);
        const std::string n = name ? name : "";
        tabletNote(tabletHotplug_.mouseAdded(uint32_t(e.mdevice.which), n), n);
    } else if (e.type == SDL_EVENT_MOUSE_REMOVED) {
        tabletNote(tabletHotplug_.mouseRemoved(uint32_t(e.mdevice.which)), {});
    }
}

void App::tabletNote(TabletHotplug::Note note, const std::string& name) {
    if (note == TabletHotplug::Note::None) return;
    if (note == TabletHotplug::Note::Disconnected) {
        if (penInProximity_ || penButtons_ || (dragFromPen_ && drag_ != Drag::None)) penLeft(); // no Alt left held
        penTracker_.reset();
        wintabPen_ = wintabTip_ = false;
        status_ = "Tablet disconnected";
        return;
    }
    penTracker_.reset(); // a new pen: whether it has pressure is its own
    penTiltSeen_ = false;
    if (note == TabletHotplug::Note::NewPen) return;
    if (!name.empty()) penName_ = name;
    else detectPenName();
    status_ = penName_.empty() ? std::string("Tablet connected") : "Tablet connected: " + penName_;
}

const char* App::pressureStatus() const {
    if (!penSeen_) return "Pressure: no pen seen yet";
    if (penTracker_.hasPressure()) return "Pressure: on";
    if (penTracker_.noPressure() || penTracker_.everSampled()) return "Pressure: not detected";
    return "Pressure: touch the tablet to check";
}

void App::drawPressureStatus(const char* scope) {
    ImGui::PushID(scope);
    const bool ok = penSeen_ && penTracker_.hasPressure();
    ImGui::TextColored(col(ok ? ui::color::accent : ui::color::textDim), "%s", tr(pressureStatus()));
    // Troubleshooting beside it, or on its own line where it would run past the panel (200% UI scale, narrow trays).
    const char* help = tr(ICON_LC_CIRCLE_HELP "  Troubleshooting##pressure_help");
    const ImGuiStyle& st = ImGui::GetStyle();
    const float helpW = ImGui::CalcTextSize(help, nullptr, true).x + st.FramePadding.x * 2.0f;
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < helpW) ImGui::NewLine();
    if (ImGui::SmallButton(help))
        guide_.open("troubleshooting.md#pen-tablets");
#if defined(_WIN32)
    ui::HelpText("Pressure", nullptr,
                 "No pressure? In Wacom Tablet Properties > Mapping, switch \"Use Windows Ink\" (on for most tablets, "
                 "off for some older drivers), then bring the pen back. Without pressure the pen draws at full "
                 "strength.",
                 "Preferences > Tablet");
#else
    ui::HelpText("Pressure", nullptr,
                 "Whether the pen reports pressure. Without it the pen draws at full strength; check the tablet in "
                 "your desktop's tablet settings.",
                 "Preferences > Tablet");
#endif
    ImGui::PopID();
}

// Windows with "Use Windows Ink" off in the tablet driver: no SDL pen events, the driver moves the mouse, and the
// pressure comes from Wintab. While Windows Ink speaks (SDL pen events in the last second) it is the one source.
void App::wintabEvent(const SDL_Event& e) {
    const bool mouse = (e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which != SDL_PEN_MOUSEID) ||
                       ((e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
                        e.button.which != SDL_PEN_MOUSEID);
    if (!mouse || !wintab_.isOpen()) return;
    const Uint64 now = SDL_GetTicksNS();
    if (penInProximity_ && clickClockNs() - lastPenNs_ < 1000000000ull) return; // Windows Ink is on: SDL's pen events count
    WintabPressure::Sample s;
    if (wintab_.poll(s)) {
        wintabNs_ = now;
        if (!wintabPen_) {
            wintabPen_ = penSeen_ = true;
            if (penName_.empty()) penName_ = "Tablet (Wintab)";
        }
        if (s.tip != wintabTip_) {
            wintabTip_ = s.tip;
            if (s.tip) penTracker_.touchDown();
            else penTracker_.touchUp();
        }
        penTracker_.sample(s.pressure);
        if (s.tip) penTracker_.motion();
        penEraser_ = s.tip && s.eraser;
    } else if (wintabPen_ && now - wintabNs_ > 250000000ull) {
        wintabPen_ = wintabTip_ = penEraser_ = false; // the mouse itself: full pressure
        penTracker_.touchUp();
    }
}

float App::strokePressure() const {
    if (!lastInputPen_ && !wintabPen_) return 1.0f; // the mouse always presses fully
    return uiPrefs_.tablet.curve.apply(penTracker_.pressure()); // a pen without pressure: full
}

SDL_Keymod App::inputMods(bool latch) const {
    SDL_Keymod mods = keyMods();
    for (int b = 1; b <= kPenButtons; ++b) {
        if (!(penButtons_ & (1u << b))) continue;
        const PenAction a = penButtonAction(b);
        if (a == PenAction::Invert) mods |= SDL_KMOD_LALT;
        else if (a == PenAction::Smooth) mods |= SDL_KMOD_LSHIFT;
    }
    if (latch) { // the stroke popup's Smooth / Mask / Select (StrokePopup.cpp)
        const StrokeLatchKeys k = strokeLatchKeys(strokeLatch());
        // Mask latched: the mask is what a plain drag does, so a held Ctrl unmasks (as Ctrl+Alt; Discord 11-03).
        if (k.ctrl && !k.shift && (mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && !(mods & SDL_KMOD_SHIFT)) mods |= SDL_KMOD_LALT;
        if (k.shift) mods |= SDL_KMOD_LSHIFT;
        if (k.ctrl) mods |= SDL_KMOD_LCTRL;
    }
    return mods;
}

SDL_Keymod App::keyMods() const {
    SDL_Keymod mods = SDL_GetModState();
    if (blenderStyle()) mods = blenderMods(mods); // Blender's Ctrl inverts, its Mask brush masks (Input.cpp)
    if (mayaStyle()) { // Maya: Ctrl inverts (as the classic Alt), Ctrl+Alt masks (as the classic Ctrl)
        const bool ctrl = (mods & SDL_KMOD_CTRL) != 0, alt = (mods & SDL_KMOD_ALT) != 0, shift = (mods & SDL_KMOD_SHIFT) != 0;
        // Ctrl+Alt+Shift erases the mask (#32): the classic Ctrl+Alt, not Ctrl+Shift (visibility).
        if (ctrl && alt && shift) mods = SDL_Keymod((mods & ~SDL_KMOD_SHIFT) | SDL_KMOD_LCTRL | SDL_KMOD_LALT);
        else if (ctrl && alt) mods = SDL_Keymod((mods & ~SDL_KMOD_ALT) | SDL_KMOD_LCTRL);
        else if (ctrl && !shift) mods = SDL_Keymod((mods & ~SDL_KMOD_CTRL) | SDL_KMOD_LALT);
    }
    return mods;
}

void App::syncModifiersFromOs() {
    const SDL_Keymod sdl = SDL_GetModState();
    if (!(sdl & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))) return; // nothing held as far as SDL knows: nothing to clear, no system call
    // (A scripted run, UI tests and demo recordings, sets the held keys itself: the real keyboard reports none of them.)
    const int os = osModsOverride_ >= 0 ? osModsOverride_ : demo_ ? -1 : osModifiers();
    const SDL_Keymod fixed = modsWithStaleCleared(sdl, os);
    if (fixed == sdl) return;
    SDL_SetModState(fixed);
    // What SDL let go as far as we are concerned, ImGui and the held-key list must forget as well (as a modifier's key-up does).
    ImGuiIO& io = ImGui::GetIO();
    const SDL_Keymod gone = SDL_Keymod(sdl & ~fixed);
    if (gone & SDL_KMOD_SHIFT) io.AddKeyEvent(ImGuiMod_Shift, false);
    if (gone & SDL_KMOD_CTRL) io.AddKeyEvent(ImGuiMod_Ctrl, false);
    if (gone & SDL_KMOD_ALT) io.AddKeyEvent(ImGuiMod_Alt, false);
    if (gone & SDL_KMOD_GUI) io.AddKeyEvent(ImGuiMod_Super, false);
    keysDown_.clear();
}

bool App::erasing() const { return (lastInputPen_ || wintabPen_) && penEraser_; }

void App::firstDab(float x, float y) {
    if (lastInputPen_ && !penTracker_.readyForFirstDab()) {
        firstDabPending_ = true; // strokeTo / the next pressure sample places it
        return;
    }
    firstDabPending_ = false;
    lastStrokePressure_ = strokePressure();
    if (strokeMask_ && (strokeType_ == StrokeType::DragRect || strokeType_ == StrokeType::DragDot)) {
        beginMaskStamp(x, y); // the stamp types of a mask stroke (PanelMasking.cpp)
        return;
    }
    if (rollStroke_) rollTiler_.begin(x, y, lastStrokePressure_); // Roll: the strip begins here (core/RollStroke.h)
    else if (asyncStroke_) queueDab({x, y, lastStrokePressure_, true}); // the solver thread places it (AsyncStroke.cpp)
    else dabAt(x, y, lastStrokePressure_, true);
}

// SDL has no pen names, so on Linux read the kernel's input device list; elsewhere the pen stays unnamed.
void App::detectPenName() {
#if defined(__linux__)
    std::ifstream f("/proc/bus/input/devices");
    std::string line, fallback;
    auto has = [](std::string s, const char* what) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return s.find(what) != std::string::npos;
    };
    while (std::getline(f, line)) {
        if (line.rfind("N: Name=\"", 0) != 0) continue;
        std::string name = line.substr(9);
        if (!name.empty() && name.back() == '"') name.pop_back();
        if (has(name, "pen") || has(name, "stylus")) {
            penName_ = name;
            return;
        }
        if (fallback.empty() && (has(name, "wacom") || has(name, "huion") || has(name, "xp-pen") || has(name, "tablet") ||
                                 has(name, "gaomon") || has(name, "ugee")))
            fallback = name;
    }
    penName_ = fallback;
#endif
}

// ---------------------------------------------------------------------------
// Preferences > Tablet
// ---------------------------------------------------------------------------

void App::drawTabletSection() {
    TabletSettings& t = uiPrefs_.tablet;
    const float s = ImGui::GetFontSize() / 15.0f;
    const float width = ImGui::GetContentRegionAvail().x;
    const char* path = "Preferences > Tablet";

    // --- Device ---
    if (!penSeen_) {
        ImGui::TextUnformatted(tr(ICON_LC_PEN_LINE "  No pen seen yet"));
        ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::textDim));
        ImGui::PushTextWrapPos(0.0f);
#if defined(_WIN32)
        ImGui::TextUnformatted(tr("Bring the pen close to the tablet. Wacom: turn on \"Use Windows Ink\" in Wacom Tablet "
                               "Properties > Mapping; Huion / XP-Pen: enable Windows Ink in the driver."));
#else
        ImGui::TextUnformatted(tr("Bring the pen close to the tablet. Pressure works through the system's tablet driver."));
#endif
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    } else {
        ImGui::TextColored(col(ui::color::accent), ICON_LC_PEN_LINE);
        ImGui::SameLine();
        ImGui::TextUnformatted(tr(penName_.empty() ? "Pen detected" : penName_.c_str()));
        ui::HelpText("Pen", nullptr, "The pen SculptForge last saw, and whether it is in range or touching.", path);
        std::string info = penTouching_ ? (penEraser_ ? "eraser touching" : "touching") : penInProximity_ ? "in range" : "away";
        const char* sep = " \xc2\xb7 "; // middle dot
#if SDL_VERSION_ATLEAST(3, 4, 0)
        const SDL_PenDeviceType type = SDL_GetPenDeviceType(penId_);
        if (type == SDL_PEN_DEVICE_TYPE_DIRECT) info += std::string(sep) + "pen display";
        else if (type == SDL_PEN_DEVICE_TYPE_INDIRECT) info += std::string(sep) + "tablet";
#endif
        if (const char* driver = SDL_GetCurrentVideoDriver()) info += sep + std::string(driver);
        ImGui::TextColored(col(ui::color::textDim), "%s", info.c_str());
    }

    drawPressureStatus("tablet");

    // --- Pen or mouse mode (#54) ---
    ImGui::Checkbox(tr("Mouse mode (relative)##tablet_mouse_mode"), &t.mouseMode);
    ui::HelpText("Mouse mode", nullptr,
                 "Turn on if the tablet driver is set to Mouse mode: the pen moves the cursor by how far it moves, and "
                 "lifting it and putting it down elsewhere leaves the cursor where it was. Off (Pen mode): the cursor "
                 "is where the pen is.",
                 path);
    ImGui::Checkbox(tr("Ignore fingers while the pen is near##tablet_palm"), &t.palmRejection);
    ui::HelpText("Palm rejection", nullptr,
                 "A hand resting on the screen while you draw is not a touch: fingers that land while the pen is in range, "
                 "and for a moment after it leaves, do nothing. A trackpad is never ignored. On by default on Android.",
                 path);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ui::SliderInside("##tablet_view_speed", &t.viewSpeed, 0.1f, 2.0f, "View speed %.2f");
    ui::HelpText("View speed", nullptr,
                 "How far the pen turns, pans and zooms the view, against the mouse's 1.00. A tablet spreads its "
                 "whole area over the screen, so a short pen movement crosses many pixels: if the view spins too "
                 "fast with the pen, turn this down.",
                 path);

    // --- Live pressure ---
    const float raw = penTracker_.raw(), curved = t.curve.apply(raw);
    char overlay[64];
    std::snprintf(overlay, sizeof overlay, "Pressure %.2f  " ICON_LC_ARROW_RIGHT "  %.2f", raw, curved);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, col(ui::color::accent));
    ImGui::ProgressBar(penSeen_ ? curved : 0.0f, ImVec2(-FLT_MIN, 0), tr(penSeen_ ? overlay : "Pressure -"));
    ImGui::PopStyleColor();
    ui::HelpText("Pressure meter", nullptr,
                 "The pen's pressure as the tablet reports it, and after the pressure curve below (what brushes get).", path);
    if (penTiltSeen_) {
        ImGui::Text(tr("Tilt  X %+.0f" "\xc2\xb0" "   Y %+.0f" "\xc2\xb0"), penTiltX_, penTiltY_);
        ui::HelpText("Tilt", nullptr, "The pen's tilt, as the tablet reports it (brushes don't use it yet).", path);
    } else if (penSeen_) {
        ImGui::TextColored(col(ui::color::textDim), "%s", tr("Tilt: not reported by this pen"));
    }

    // --- Draw-test area: the stroke's width follows the pressure, the line along the bottom plots it ---
    const ImVec2 area(width, 86.0f * s);
    const ImVec2 a0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##tablet_test", area);
    ui::HelpText("Pressure test", nullptr,
                 "Draw here with the pen: the stroke is as thick as the brush pressure, and the line at the bottom plots "
                 "it along the stroke.",
                 path);
    if (ImGui::IsItemActivated()) tabletTest_.clear();
    if (ImGui::IsItemActive()) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        const ImVec2 rel(std::clamp(m.x - a0.x, 0.0f, area.x), std::clamp(m.y - a0.y, 0.0f, area.y));
        const float p = strokePressure();
        if (tabletTest_.empty() || std::abs(tabletTest_.back().at.x - rel.x) + std::abs(tabletTest_.back().at.y - rel.y) > 0.5f ||
            std::abs(tabletTest_.back().pressure - p) > 0.01f)
            if (tabletTest_.size() < 4000) tabletTest_.push_back({rel, lastInputPen_ ? raw : 1.0f, p});
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a1(a0.x + area.x, a0.y + area.y);
    dl->AddRectFilled(a0, a1, IM_COL32(0x18, 0x18, 0x1a, 0xff), 3.0f * s);
    dl->AddRect(a0, a1, ImGui::IsItemHovered() ? ui::color::accent : ui::color::border, 3.0f * s);
    if (tabletTest_.empty()) {
        const char* hint = "Draw here to test the pressure";
        const ImVec2 ts = ImGui::CalcTextSize(hint);
        dl->AddText(ImVec2(a0.x + (area.x - ts.x) * 0.5f, a0.y + (area.y - ts.y) * 0.5f), ui::color::textDim, hint);
    } else {
        dl->PushClipRect(a0, a1, true);
        for (size_t i = 0; i < tabletTest_.size(); ++i) {
            const TabletTestSample& q = tabletTest_[i];
            const ImVec2 p(a0.x + q.at.x, a0.y + q.at.y);
            const float r = 0.75f * s + q.pressure * 9.0f * s;
            if (i > 0) {
                const TabletTestSample& prev = tabletTest_[i - 1];
                dl->AddLine(ImVec2(a0.x + prev.at.x, a0.y + prev.at.y), p, ui::color::accent, 2.0f * r);
            }
            dl->AddCircleFilled(p, r, ui::color::accent, 12);
        }
        // Pressure along the stroke (left to right = first to last sample).
        const float plotH = 26.0f * s, n = float(std::max<size_t>(tabletTest_.size() - 1, 1));
        for (size_t i = 1; i < tabletTest_.size(); ++i) {
            auto at = [&](size_t k) {
                return ImVec2(a0.x + 4.0f * s + (area.x - 8.0f * s) * float(k) / n, a1.y - 3.0f * s - plotH * tabletTest_[k].pressure);
            };
            dl->AddLine(at(i - 1), at(i), IM_COL32(255, 255, 255, 170), 1.5f * s);
        }
        dl->PopClipRect();
    }

    // --- Global pressure curve ---
    ImGui::Spacing();
    ImGui::TextColored(col(ui::color::textDim), "%s", tr("Pressure curve (all brushes)"));
    const float graphW = width, graphH = 96.0f * s;
    const ImVec2 g0 = ImGui::GetCursorScreenPos(), g1(g0.x + graphW, g0.y + graphH);
    ImGui::Dummy(ImVec2(graphW, graphH));
    ui::HelpText("Pressure curve", nullptr,
                 "How pen pressure (left to right) becomes brush pressure (bottom to top), before each brush's own curve. "
                 "The dot is the pen right now.",
                 path);
    dl->AddRectFilled(g0, g1, IM_COL32(0x18, 0x18, 0x1a, 0xff), 3.0f * s);
    for (int i = 1; i < 4; ++i) {
        const float fx = g0.x + graphW * float(i) / 4.0f, fy = g0.y + graphH * float(i) / 4.0f;
        dl->AddLine(ImVec2(fx, g0.y), ImVec2(fx, g1.y), IM_COL32(255, 255, 255, 18));
        dl->AddLine(ImVec2(g0.x, fy), ImVec2(g1.x, fy), IM_COL32(255, 255, 255, 18));
    }
    dl->AddLine(ImVec2(g0.x, g1.y), ImVec2(g1.x, g0.y), IM_COL32(255, 255, 255, 40)); // linear reference
    ImVec2 pts[49];
    for (int i = 0; i <= 48; ++i) {
        const float x = float(i) / 48.0f;
        pts[i] = ImVec2(g0.x + x * graphW, g1.y - t.curve.apply(x) * graphH);
    }
    dl->AddPolyline(pts, 49, ui::color::accent, 0, 2.0f * s);
    if (penSeen_) dl->AddCircleFilled(ImVec2(g0.x + raw * graphW, g1.y - curved * graphH), 4.0f * s, IM_COL32(255, 255, 255, 230));
    dl->AddRect(g0, g1, ui::color::border, 3.0f * s);

    // Presets, then the numbers.
    struct Preset {
        const char* label;
        PressureCurve curve;
        const char* help;
    };
    const Preset presets[] = {{"Soft", PressureCurve::soft(), "A light touch already gives a strong stroke."},
                              {"Linear", PressureCurve::linear(), "Brush pressure equals pen pressure."},
                              {"Firm", PressureCurve::firm(), "Press harder for a strong stroke; fine control when light."}};
    const float bw = (width - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        const PressureCurve& c = presets[i].curve;
        const bool on = std::abs(t.curve.gamma - c.gamma) < 1e-3f && t.curve.minOut == c.minOut && t.curve.maxOut == c.maxOut &&
                        t.curve.threshold == c.threshold && t.curve.fullAt == c.fullAt;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, col(ui::color::accent));
        if (ImGui::Button((std::string(presets[i].label) + "##tablet_curve").c_str(), ImVec2(bw, 0))) t.curve = c;
        if (on) ImGui::PopStyleColor();
        ui::HelpText((std::string(presets[i].label) + " pressure").c_str(), nullptr, presets[i].help, path);
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ui::SliderInside("##tablet_gamma", &t.curve.gamma, 0.25f, 4.0f, "Curve %.2f", ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Curve", nullptr, "Below 1: soft, a light touch gives a lot. Above 1: firm, press harder.", path);
    const float half = (width - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##tablet_min", &t.curve.minOut, 0.0f, 1.0f, "Min %.2f");
    ui::HelpText("Minimum", nullptr, "Brush pressure at the lightest touch.", path);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##tablet_max", &t.curve.maxOut, 0.0f, 1.0f, "Max %.2f");
    ui::HelpText("Maximum", nullptr, "Brush pressure when pressing fully.", path);
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##tablet_threshold", &t.curve.threshold, 0.0f, 0.5f, "Threshold %.2f");
    ui::HelpText("Threshold", nullptr, "Pen pressure below this counts as the lightest touch (ignores a resting hand).",
                 path);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##tablet_full", &t.curve.fullAt, 0.3f, 1.0f, "Full at %.2f");
    ui::HelpText("Full pressure at", nullptr, "Pen pressure that already counts as pressing fully (for a light hand).",
                 path);
    t.curve.fullAt = std::max(t.curve.fullAt, t.curve.threshold + 0.05f);

    // --- The current brush's own curve (after the one above; Brush Lab shows the same) ---
    ImGui::Spacing();
    drawPressureCurveEditor("prefs_brush_curve", width);

    // --- Pressure > Strength / Size: the same toggles as the top shelf ---
    ImGui::Spacing();
    const float tw = (width - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ui::ActionButton(*this, "draw.pressure_strength", ImVec2(tw, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "draw.pressure_size", ImVec2(tw, 0));
    drawPenPressureSwitches("prefs_pen"); // the current brush's own, over the two above (#122)

    // --- Eraser and side buttons ---
    ImGui::Spacing();
    drawPenActionRow(tr("Eraser"), t.eraser, {PenAction::Invert, PenAction::Smooth, PenAction::EraseMask, PenAction::None},
                     "What the pen's eraser end does. Invert: brushes subtract, like holding Alt (with Ctrl it erases mask). "
                     "Erase mask: removes mask wherever it draws.",
                     path, width);
    for (int b = 0; b < kPenButtons; ++b) drawPenButtonRow(b, path, width);
    if (ImGui::SmallButton(tr(ICON_LC_ROTATE_CCW "  Tablet defaults"))) {
        const PressureCurve keep = t.curve;
        const bool mouseMode = t.mouseMode; // (follows the driver's setting, not a preference)
        t = TabletSettings();
        t.curve = keep;
        t.mouseMode = mouseMode;
    }
    ui::HelpText("Tablet defaults", nullptr, "Eraser: Invert; lower button: Right-click; upper button: Invert (Alt); third "
                                             "button: Pan view; View speed 1.00. The curve and Mouse mode stay.", path);
    ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::textDim));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(tr("These settings save themselves."));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();

    ImGui::Spacing();
    drawTabletDiagnostics();
}

// One pen mapping row (Preferences > Tablet, and the side buttons again in Preferences > Navigation): the label, then
// a combo of what the eraser or that button does. `width`: the row's width (the combo starts at 42 % of it).
void App::drawPenActionRow(const char* label, PenAction& value, std::initializer_list<PenAction> choices, const char* help,
                           const char* path, float width) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(width * 0.42f);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo((std::string("##") + label).c_str(), tr(penActionLabel(value)))) {
        for (PenAction a : choices)
            if (ImGui::Selectable((std::string(tr(penActionLabel(a))) + "##" + label).c_str(), a == value)) value = a;
        ImGui::EndCombo();
    }
    ui::HelpText(label, nullptr, help, path);
}

// Side button B (0 lower, 1 upper, 2 third): Right-click, Invert, Smooth, Rotate / Pan / Zoom view or Nothing.
void App::drawPenButtonRow(int b, const char* path, float width) {
    static const char* kButtonHelp[kPenButtons] = {
        "The side button nearer the tip. Right-click: drag to rotate the view (Shift: pan) and open context menus.",
        "The side button further from the tip. Invert (Alt): brushes subtract while it is held.",
        "A third button, on pens that have one (e.g. Wacom Pro Pen 3D)."};
    if (b < 0 || b >= kPenButtons) return;
    ImGui::PushID(path); // (Preferences > Tablet and > Navigation both draw these: one ID scope each)
    drawPenActionRow(kButtonNames[b], uiPrefs_.tablet.buttons[size_t(b)],
                     {PenAction::RightClick, PenAction::Invert, PenAction::Smooth, PenAction::RotateView, PenAction::PanView,
                      PenAction::ZoomView, PenAction::None},
                     kButtonHelp[b], path, width);
    ImGui::PopID();
}

// What a bug report about the pen needs (Preferences > Tablet > Troubleshooting details, Copy details): which SDL
// and display system the app runs on, how it was installed, and the pen's events as the app saw them.
std::string App::tabletReport() const {
    std::vector<std::pair<std::string, std::string>> facts;
    auto env = [](const char* name) {
        const char* v = std::getenv(name);
        return std::string(v && *v ? v : "-");
    };
    facts.push_back({"SculptForge", SCULPTFORGE_VERSION});
    const int linked = SDL_GetVersion();
    char sdl[96];
    std::snprintf(sdl, sizeof sdl, "%d.%d.%d (built with %d.%d.%d)", SDL_VERSIONNUM_MAJOR(linked),
                  SDL_VERSIONNUM_MINOR(linked), SDL_VERSIONNUM_MICRO(linked), SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
                  SDL_MICRO_VERSION);
    facts.push_back({"SDL", sdl});
    const char* driver = SDL_GetCurrentVideoDriver();
    facts.push_back({"Video driver", driver ? driver : "-"});
#if defined(__linux__)
    facts.push_back({"Session", env("XDG_SESSION_TYPE") + " / " + env("XDG_CURRENT_DESKTOP")});
    facts.push_back({"Package", std::getenv("FLATPAK_ID") ? "Flatpak" : std::getenv("APPIMAGE") ? "AppImage"
                                                                                            : "tarball or system package"});
#endif
    facts.push_back({"Pen", penName_.empty() ? std::string(penSeen_ ? "unnamed" : "none seen") : penName_});
    std::string status = pressureStatus();
    if (status.rfind("Pressure: ", 0) == 0) status.erase(0, 10);
    facts.push_back({"Pressure", status}); // "on", "not detected" ...
    std::string tablets;
    int n = 0;
    if (SDL_MouseID* mice = SDL_GetMice(&n)) {
        for (int i = 0; i < n; ++i)
            if (const char* name = SDL_GetMouseNameForID(mice[i]); name && looksLikeTablet(name))
                tablets += (tablets.empty() ? "" : ", ") + std::string(name);
        SDL_free(mice);
    }
    facts.push_back({"Tablet devices", tablets.empty() ? "-" : tablets});
    std::string touch;
    if (SDL_TouchID* ids = SDL_GetTouchDevices(&n)) { // a tablet's touch surface shows up here too (#216)
        static const char* const kinds[] = {"invalid", "touch screen", "trackpad", "trackpad (relative)"};
        for (int i = 0; i < n; ++i) {
            const char* name = SDL_GetTouchDeviceName(ids[i]);
            const int t = int(SDL_GetTouchDeviceType(ids[i])) + 1;
            touch += (touch.empty() ? "" : ", ") + std::string(name ? name : "?") + " (" + kinds[t >= 0 && t < 4 ? t : 0] + ")";
        }
        SDL_free(ids);
    }
    facts.push_back({"Touch devices", touch.empty() ? "-" : touch});
    facts.push_back({"Palm rejection", uiPrefs_.tablet.palmRejection ? "on" : "off"});
    facts.push_back({"Mouse mode", uiPrefs_.tablet.mouseMode ? "on" : "off"});
    facts.push_back({"Classic pen timing", uiPrefs_.tablet.classicTiming ? "on" : "off"});
    return penReport(facts, penDiag_);
}

void App::drawTabletDiagnostics() {
    if (!ImGui::TreeNodeEx(tr("Troubleshooting details##tablet_diag"), ImGuiTreeNodeFlags_SpanAvailWidth)) return;
    ImGui::Checkbox(tr("Classic pen timing##tablet_classic_timing"), &uiPrefs_.tablet.classicTiming);
    ui::HelpText("Classic pen timing", nullptr,
                 "The pen as in SculptForge 0.11.15 and before: strokes move without waiting for each pen sample's "
                 "pressure, and a pressure sample the system lost is not held. Turn on only if pressure got worse "
                 "with your tablet since 0.11.16, and tell us (Copy details below).",
                 "Preferences > Tablet");
    const std::string report = tabletReport();
    ImGui::PushStyleColor(ImGuiCol_Text, col(ui::color::textDim));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(report.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    if (ImGui::SmallButton(tr(ICON_LC_COPY "  Copy details##tablet_diag"))) {
        SDL_SetClipboardText(report.c_str());
        status_ = "Tablet details copied: paste them into your bug report";
    }
    ui::HelpText("Copy details", nullptr,
                 "Copies the lines above for a bug report about the pen: the SDL version, the display system, how "
                 "SculptForge was installed and the pen's events.",
                 "Preferences > Tablet");
#if defined(__linux__)
    // SDL runs on XWayland when the compositor lacks the fifo-v1 protocol (Hyprland, KDE and GNOME have it now).
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver && std::strcmp(driver, "x11") == 0 && std::getenv("WAYLAND_DISPLAY")) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(col(ui::color::textDim), "%s",
                           tr("Running through XWayland. If the pen's pressure is poor, start SculptForge with "
                              "SDL_VIDEO_DRIVER=wayland to use Wayland directly."));
        ImGui::PopTextWrapPos();
    }
#endif
    ImGui::TreePop();
}

} // namespace sf
