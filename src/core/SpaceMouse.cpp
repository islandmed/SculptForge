// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/SpaceMouse.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace sf {

namespace {

constexpr uint16_t kVendor3Dconnexion = 0x256F;
constexpr uint16_t kVendorLogitech = 0x046D;

// 3Dconnexion devices sold under Logitech's vendor id (spacenavd's device list, Linux hid-ids.h).
constexpr uint16_t kLogitechSpaceMice[] = {
    0xC603, // SpaceMouse Plus XT
    0xC605, // CADman
    0xC606, // SpaceMouse Classic
    0xC621, // SpaceBall 5000
    0xC623, // SpaceTraveler
    0xC625, // SpacePilot
    0xC626, // SpaceNavigator
    0xC627, // SpaceExplorer
    0xC628, // SpaceNavigator for Notebooks
    0xC629, // SpacePilot Pro
    0xC62B, // SpaceMouse Pro
};

// Under 3Dconnexion's own id every SpaceMouse counts (Wireless C62E / C62F, Pro Wireless C631 / C632, Enterprise
// C633, Compact C635, Module C636, the Universal Receiver C652, and models newer than this list) except these,
// which have no 6-DoF cap. The app also wants six axes before it takes a device.
constexpr uint16_t kNot6Dof[] = {
    0xC650, // CadMouse
    0xC651, // CadMouse Wireless
    0xC654, // CadMouse Pro Wireless
    0xC655, // CadMouse Compact
    0xC664, // Keyboard Pro
    0xC665, // Numpad Pro
};

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

bool isSpaceMouseDevice(uint16_t vendor, uint16_t product, const std::string& name) {
    if (vendor == kVendor3Dconnexion) return std::find(std::begin(kNot6Dof), std::end(kNot6Dof), product) == std::end(kNot6Dof);
    if (vendor == kVendorLogitech &&
        std::find(std::begin(kLogitechSpaceMice), std::end(kLogitechSpaceMice), product) != std::end(kLogitechSpaceMice))
        return true;
    // By name (#104): a Logitech-id model missing above; a device whose vendor id the system could not read (0,
    // seen over Bluetooth); any other id when the name says 3Dconnexion (a driver's virtual device). Never the
    // CadMouse or the keyboards.
    const std::string n = lower(name);
    for (const char* word : {"cadmouse", "keyboard", "numpad"})
        if (n.find(word) != std::string::npos) return false;
    if (n.find("3dconnexion") != std::string::npos) return true;
    if (vendor == kVendorLogitech || vendor == 0) {
        for (const char* word : {"spacemouse", "space mouse", "spacenavigator", "space navigator", "spacepilot",
                                 "spaceexplorer", "spaceball", "spacetraveler"})
            if (n.find(word) != std::string::npos) return true;
    }
    return false;
}

Json toJson(const SpaceMouseSettings& s) {
    Json j = Json::object();
    j.set("enabled", s.enabled);
    j.set("speed", double(s.speed));
    j.set("deadZone", double(s.deadZone));
    Json invert = Json::array();
    for (bool b : s.invert) invert.push(b);
    j.set("invert", invert);
    j.set("turntable", s.turntable);
    j.set("dominant", s.dominant);
    j.set("holdWhileStroking", s.holdWhileStroking);
    j.set("releaseTimeout", s.releaseTimeout);
    Json buttons = Json::array();
    for (const std::string& b : s.buttons) buttons.push(b);
    j.set("buttons", buttons);
    return j;
}

void fromJson(const Json& j, SpaceMouseSettings& s) {
    if (!j.isObject()) return;
    s.enabled = j["enabled"].asBool(s.enabled);
    const float speed = float(j["speed"].asNumber(s.speed));
    if (std::isfinite(speed)) s.speed = std::clamp(speed, 0.1f, 4.0f);
    const float dead = float(j["deadZone"].asNumber(s.deadZone));
    if (std::isfinite(dead)) s.deadZone = std::clamp(dead, 0.0f, 0.5f);
    if (const Json& inv = j["invert"]; inv.isArray())
        for (size_t i = 0; i < s.invert.size() && i < inv.size(); ++i) s.invert[i] = inv[i].asBool(s.invert[i]);
    s.turntable = j["turntable"].asBool(s.turntable);
    s.dominant = j["dominant"].asBool(s.dominant);
    s.holdWhileStroking = j["holdWhileStroking"].asBool(s.holdWhileStroking);
    s.releaseTimeout = j["releaseTimeout"].asBool(s.releaseTimeout);
    if (const Json& b = j["buttons"]; b.isArray())
        for (size_t i = 0; i < s.buttons.size() && i < b.size(); ++i)
            if (b[i].isString()) s.buttons[i] = b[i].asString();
}

namespace {
// A cap pushed to its stop: the pushed axis stands at its maximum and the others may read exact zeros, so all six can stand still
// under a hand. That never counts as let go.
bool atItsStop(const std::array<float, kSmAxes>& axes) {
    return std::any_of(axes.begin(), axes.end(), [](float v) { return std::abs(v) >= kSpaceMouseFullPush; });
}
} // namespace

std::array<float, kSmAxes> SpaceMouseReportWatch::update(const std::array<float, kSmAxes>& axes, float dt, bool timeoutOn) {
    if (axes != last_) {
        for (int i = 0; i < kSmAxes; ++i)
            if (axes[i] != last_[i]) gone_[i] = false; // (this axis reports again; one that was let go and stands still stays let go)
        last_ = axes;
        still_ = 0.0f;
    } else if (dt > 0.0f && std::isfinite(dt)) {
        still_ = std::min(still_ + std::min(dt, kSpaceMouseStillStep), 1e6f);
    }
    if (!timeoutOn) gone_ = {};
    else if (still_ > kSpaceMouseReportTimeout && !atItsStop(peek(axes, true)))
        for (int i = 0; i < kSmAxes; ++i) gone_[i] = axes[i] != 0.0f;
    return peek(axes, timeoutOn);
}

std::array<float, kSmAxes> SpaceMouseReportWatch::peek(const std::array<float, kSmAxes>& axes, bool timeoutOn) const {
    std::array<float, kSmAxes> out = axes;
    for (int i = 0; i < kSmAxes; ++i)
        if (timeoutOn && gone_[i] && axes[i] == last_[i]) out[i] = 0.0f;
    return out;
}

bool SpaceMouseReportWatch::latched() const {
    return std::any_of(gone_.begin(), gone_.end(), [](bool g) { return g; });
}

float spaceMouseDeadZone(float value, float deadZone) {
    if (!std::isfinite(value)) return 0.0f;
    value = std::clamp(value, -1.0f, 1.0f);
    deadZone = std::clamp(deadZone, 0.0f, 0.95f);
    const float a = std::abs(value);
    if (a <= deadZone) return 0.0f;
    return std::copysign((a - deadZone) / (1.0f - deadZone), value);
}

bool spaceMouseStirred(const std::array<float, kSmAxes>& axes, const SpaceMouseSettings& s) {
    if (!s.enabled) return false;
    const float threshold = std::max(s.deadZone * 0.5f, 0.01f);
    for (float a : axes)
        if (std::abs(a) > threshold) return true;
    return false;
}

void SpaceMouseEchoHold::axis(int i, float value, double at, const SpaceMouseReportWatch& watch, const SpaceMouseSettings& s) {
    if (i < 0 || i >= kSmAxes) return;
    const bool before = spaceMouseStirred(watch.peek(axes_, s.releaseTimeout), s);
    axes_[size_t(i)] = value;
    if (before || spaceMouseStirred(watch.peek(axes_, s.releaseTimeout), s)) stirred(at);
}

SpaceMouseMotion spaceMouseMotion(const std::array<float, kSmAxes>& axes, float dt, const SpaceMouseSettings& s) {
    SpaceMouseMotion m;
    if (!s.enabled || !(dt > 0.0f)) return m;
    dt = std::min(dt, kSpaceMouseMaxStep);
    std::array<float, kSmAxes> v{};
    for (int i = 0; i < kSmAxes; ++i) v[i] = spaceMouseDeadZone(axes[i], s.deadZone) * (s.invert[i] ? -1.0f : 1.0f);
    if (s.turntable) v[kSmRy] = 0.0f; // (a roll can't win the dominant axis either)
    if (s.dominant) {
        int best = 0;
        for (int i = 1; i < kSmAxes; ++i)
            if (std::abs(v[i]) > std::abs(v[best])) best = i;
        for (int i = 0; i < kSmAxes; ++i)
            if (i != best) v[i] = 0.0f;
    }
    const float k = s.speed * dt;
    // "Object mode": the model moves the way the cap is pushed. X right -> right on screen; Z down -> down on screen;
    // Y towards you -> closer. Rx tilts the cap's top towards you, Rz twists clockwise from above (the model's front
    // goes left), Ry rolls the cap's top to the left (anticlockwise on screen).
    m.panX = v[kSmTx] * kSpaceMousePanRate * k;
    m.panY = v[kSmTz] * kSpaceMousePanRate * k;
    m.zoom = v[kSmTy] * kSpaceMouseZoomRate * k;
    m.tip = v[kSmRx] * kSpaceMouseTurnRate * k;
    m.spin = -v[kSmRz] * kSpaceMouseTurnRate * k;
    m.roll = -v[kSmRy] * kSpaceMouseTurnRate * k;
    return m;
}

} // namespace sf
