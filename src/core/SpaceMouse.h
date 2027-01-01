// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// 3Dconnexion SpaceMouse navigation (#6), independent of SDL so it can be unit
// tested: which USB devices are SpaceMice, the settings (Preferences > Input >
// SpaceMouse) and the mapping from the six axes to a camera move for one frame.
// The device is read through SDL's joystick API (no 3Dconnexion SDK); the app
// side is src/app/SpaceMouse.cpp, the user guide docs/guide/navigation.md.
#pragma once

#include "core/Json.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// The six axes in the order the device reports them (USB HID: X Y Z Rx Ry Rz). With the cable at the back:
// X is a push to the right, Y a pull towards you, Z a push down; Rx tilts the cap towards you, Ry rolls it to the
// left, Rz twists it clockwise (seen from above).
enum SpaceMouseAxis { kSmTx, kSmTy, kSmTz, kSmRx, kSmRy, kSmRz, kSmAxes };

// True for a 3Dconnexion 6-DoF device: vendor 0x256F (3Dconnexion) or one of the older ones sold under Logitech's
// vendor id 0x046D (SpaceNavigator, SpacePilot, SpaceExplorer...). SDL itself has no list of them (its
// controller_list.h only knows gamepads), so this is ours, from the ids spacenavd and Linux's hid-ids.h use.
// The CadMouse and the 3Dconnexion keyboards / numpads share the vendor id but are not SpaceMice.
// `name` is the device's name: a Logitech-id or vendor-0 device with an unknown product counts when it calls itself
// a SpaceMouse (SpaceNavigator...), any vendor when the name says 3Dconnexion (#104).
bool isSpaceMouseDevice(uint16_t vendor, uint16_t product, const std::string& name = {});

// A SpaceMouse the system lists but SDL cannot open (3DxWare holds it) is tried again this often (#110).
constexpr float kSpaceMouseRetrySeconds = 3.0f;

constexpr int kSpaceMouseButtonSlots = 8; // buttons whose action Preferences lists (an Enterprise has 31)

// The SpaceMouse Pro's fifteen keys by what is printed on them. The device numbers its buttons with gaps (bit 1 is Fit,
// bit 12 is key 1); where the raw reports are read (Windows, app/SpaceMouseRaw.h) each key is known for certain.
// `action`: an action id, or one of the kSm... below, which are not actions of the app.
struct SpaceMouseProButton {
    int bit;
    const char* label;
    const char* action; // the default
};
constexpr const char* kSmKeyEscape = "key.escape"; // these four are the keyboard's keys, held as long as the button is
constexpr const char* kSmKeyAlt = "key.alt";
constexpr const char* kSmKeyShift = "key.shift";
constexpr const char* kSmKeyCtrl = "key.ctrl";
constexpr const char* kSmLockRotation = "spacemouse.lock_rotation"; // turns SpaceMouseSettings::lockRotation on and off
constexpr const char* kSmRollView = "spacemouse.roll_view";         // a quarter turn clockwise on screen
constexpr int kSpaceMouseProButtons = 15;
extern const std::array<SpaceMouseProButton, kSpaceMouseProButtons> kSpaceMousePro;
// The index in kSpaceMousePro of the button the device numbers `bit`, -1 for none.
int spaceMouseProIndex(int bit);
// True for a model with the Pro's keys: the Pro, the Pro Wireless, and the Universal Receiver one may be paired with (a
// smaller SpaceMouse behind it has the first two keys only).
bool isSpaceMousePro(uint16_t vendor, uint16_t product);

struct SpaceMouseSettings {
    bool enabled = true;
    float speed = 1.0f;     // 0.1 .. 4
    float deadZone = 0.08f; // fraction of the full deflection ignored around the rest position (0 .. 0.5)
    std::array<bool, kSmAxes> invert{};
    bool turntable = false; // lock rotation to a turntable: no roll, the world's up stays up
    bool lockRotation = false; // the cap only pans and zooms (the Pro's rotation lock key)
    bool dominant = false;  // only the axis pushed furthest moves the view (no accidental diagonal moves)
    // While a pen or mouse stroke runs the view holds still and the buttons do nothing, so a hand on the cap (or a
    // noisy cap) never moves the model under the pen (phoenix, Discord 11-05). Off: the view turns mid-stroke.
    bool holdWhileStroking = true;
    // Some older models (SpaceExplorer, 046d:c627; Discord) never send the all-zero report when the cap
    // is let go, so the last push stays latched and the view drifts on. On: a cap whose six axes have not changed at
    // all for kSpaceMouseReportTimeout counts as let go. A hand never holds all six still that long (see ReportWatch).
    bool releaseTimeout = true;
    // The action each button runs ("" = nothing): the two side buttons default to Frame and Front view.
    std::array<std::string, kSpaceMouseButtonSlots> buttons{"view.frame", "view.front"};
    // The same for a SpaceMouse Pro's keys, in the order of kSpaceMousePro.
    std::array<std::string, kSpaceMouseProButtons> proButtons = defaultProButtons();
    static std::array<std::string, kSpaceMouseProButtons> defaultProButtons();
};

Json toJson(const SpaceMouseSettings& s);
void fromJson(const Json& j, SpaceMouseSettings& s);

// One frame's camera move.
struct SpaceMouseMotion {
    // Rotation in radians, in "the model follows the cap" terms: spin > 0 turns the model's front to the right
    // (like dragging right), tip > 0 brings its top towards you (like dragging down), roll > 0 turns it clockwise
    // on screen.
    float spin = 0.0f, tip = 0.0f, roll = 0.0f;
    // Pan in viewport heights: > 0 moves the model right / down on screen (like a pan drag).
    float panX = 0.0f, panY = 0.0f;
    float zoom = 0.0f; // Camera::zoom steps: > 0 moves closer
    bool any() const { return spin != 0.0f || tip != 0.0f || roll != 0.0f || panX != 0.0f || panY != 0.0f || zoom != 0.0f; }
};

// Full deflection, at speed 1, per second.
constexpr float kSpaceMouseTurnRate = 2.0f;  // radians
constexpr float kSpaceMousePanRate = 1.0f;   // viewport heights
constexpr float kSpaceMouseZoomRate = 6.0f;  // Camera::zoom steps (x0.46 of the distance)
constexpr float kSpaceMouseMaxStep = 0.1f;   // seconds: a stalled frame doesn't throw the view

// A SpaceMouse driver that doesn't know the app (3DxWare's defaults) scrolls the wheel and moves the system pointer
// from the cap's first stir, well inside our dead zone, and its last scroll events may come just after the cap is
// let go: a slow tilt zoomed the view away (fenix, Discord 11-06). The cap counts as stirred past half the dead
// zone (a cap that rests a little off centre has its dead zone raised, so its own noise never counts): pointer and
// wheel events from anything but the pen are the driver's echo meanwhile, the wheel also for this long after.
// Short: a real wheel turned this soon after the cap is dropped too (SDL gives the driver's scroll and the mouse's the
// same id). Longer only if a real driver's scroll is seen to go on after the cap rests.
constexpr float kSpaceMouseEchoHold = 0.3f; // seconds
bool spaceMouseStirred(const std::array<float, kSmAxes>& axes, const SpaceMouseSettings& s);

// How long all six axes may stay bit-identical before the cap counts as let go. A hand holding the cap steadily still
// jitters at least one count of the sensor well within this; 0.3 s is far longer than any gap between real reports.
constexpr float kSpaceMouseReportTimeout = 0.3f; // seconds
// An axis this far out is at its stop, where a hard push may stand perfectly still: it is trusted for as long as it stands.
constexpr float kSpaceMouseFullPush = 0.999f;
// The most one frame adds to that time: one long hitch (a remesh) says nothing about the hand on the cap.
constexpr float kSpaceMouseStillStep = 0.1f; // seconds

// Finds a latched cap: a device that never reports its release leaves SDL showing the last push for ever. Fed the axes
// as read each frame; once they have not changed for the timeout, each pushed axis reads zero until that axis changes
// again (a new push, or a real zero report). Axis by axis: older models report the slide and the twist apart, so a twist
// must not bring back a slide that was let go.
class SpaceMouseReportWatch {
public:
    // The axes the frame should use: `axes`, or zeros when they have been still too long. `dt` seconds since the last call.
    std::array<float, kSmAxes> update(const std::array<float, kSmAxes>& axes, float dt, bool timeoutOn);
    // The same without moving the clock: what update() would give for `axes` now (a read between two frames).
    std::array<float, kSmAxes> peek(const std::array<float, kSmAxes>& axes, bool timeoutOn) const;
    bool latched() const; // the last update() took a pushed axis as let go
    void reset() { *this = SpaceMouseReportWatch(); }

private:
    std::array<float, kSmAxes> last_{};
    float still_ = 0.0f;
    std::array<bool, kSmAxes> gone_{}; // axes taken as let go: zero until that very axis changes
};

// The state of the cap and the buttons from a device's raw input reports, as Windows Raw Input hands them over: the
// report id first, then the payload, padded to the device's longest report. Two layouts exist: slide (id 1) and turn
// (id 2) apart, or, in newer models, all six in report 1. Never reads past `len`.
class SpaceMouseReports {
public:
    bool feed(const uint8_t* data, size_t len); // true when it was a report of the cap or the buttons
    std::array<float, kSmAxes> axes() const;    // -1 .. 1
    uint32_t buttons() const { return buttons_; }
    void release() { raw_ = {}, buttons_ = 0; } // as if everything were let go

private:
    std::array<int, kSmAxes> raw_{};
    uint32_t buttons_ = 0;
    bool turnsApart_ = false; // report 2 has been seen: what follows the slide in report 1 is padding
};
constexpr float kSpaceMouseFullScale = 350.0f; // what the cap reports at its stop

// An axis value (-1 .. 1) after the dead zone: 0 inside it, rescaled so the rest of the travel still reaches 1.
float spaceMouseDeadZone(float value, float deadZone);

// The move for `dt` seconds with the axes held at `axes` (-1 .. 1, the device's raw directions). Rates are per
// second, so the same deflection turns the view as far at 30 fps as at 144 fps. With turntable on, roll is 0.
SpaceMouseMotion spaceMouseMotion(const std::array<float, kSmAxes>& axes, float dt, const SpaceMouseSettings& s);

} // namespace sf
