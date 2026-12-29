// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// macOS only in effect: the 3Dconnexion client framework is loaded at runtime
// (dlopen) when present, so no proprietary header or library is needed to
// build, and a machine without the driver simply never starts this channel.
// The few declarations below mirror the driver's public client interface the
// way Blender's NDOF support does (struct layout and entry points only).
// Registration is TakeOver: the driver stops executing its own assignments
// for SculptForge and forwards the cap's axes and buttons to us, which then
// feed the same settings and actions as the SDL joystick reading (#110).
#include "app/SpaceMouseDriverMac.h"

#if defined(__APPLE__)

#include <SDL3/SDL.h>

#include <dlfcn.h>
#include <mutex>

namespace sf {
namespace {

// The driver's client interface, as much of it as we call.
using MessageHandler = void (*)(unsigned int productID, unsigned int messageType, void* messageArgument);
using DeviceHandler = void (*)(unsigned int productID);
using SetHandlersFn = int16_t (*)(MessageHandler, DeviceHandler, DeviceHandler, bool useSeparateThread);
using RegisterClientFn = uint16_t (*)(uint32_t signature, uint8_t* name, uint16_t mode, uint32_t mask);
using UnregisterClientFn = void (*)(uint16_t clientID);
using CleanupHandlersFn = void (*)();

constexpr uint32_t kClientWildcard = 0x2A2A2A2Au;   // '****': take over in this app, like Blender
constexpr uint16_t kClientModeTakeOver = 1;         // driver forwards everything, runs no assignments
constexpr uint32_t kMaskAll = 0x3FFFu;              // six axes + first eight buttons
constexpr unsigned int kMsgDeviceState = 0x33645352u; // '3dSR'
constexpr uint16_t kCmdHandleRawData = 1;
constexpr uint16_t kCmdHandleButtons = 2;
constexpr uint16_t kCmdHandleAxis = 3;

// The device-state record the driver forwards (packed to 2 bytes by the
// driver; only the processed axes and buttons are read).
#pragma pack(push, 2)
struct DriverDeviceState {
    uint16_t version;
    uint16_t client;
    uint16_t command;
    int16_t param;
    int32_t value;
    uint64_t time;
    uint8_t report[8];
    uint16_t buttons8;
    int16_t axis[6]; // x, y, z, rx, ry, rz
    uint16_t address;
    uint32_t buttons;
};
#pragma pack(pop)

std::mutex gMutex;
SpaceMouseDriverState gState;
uint16_t gClientId = 0;
void* gFramework = nullptr;
UnregisterClientFn gUnregister = nullptr;
CleanupHandlersFn gCleanup = nullptr;
uint32_t gWakeEvent = 0; // an SDL user event, so a push wakes the idle loop

void wake() {
    if (!gWakeEvent) return;
    SDL_Event e{};
    e.type = gWakeEvent;
    SDL_PushEvent(&e);
}

void onMessage(unsigned int /*productID*/, unsigned int messageType, void* messageArgument) {
    if (messageType != kMsgDeviceState || !messageArgument) return;
    const auto& s = *static_cast<const DriverDeviceState*>(messageArgument);
    {
        std::lock_guard<std::mutex> lock(gMutex);
        if (s.command == kCmdHandleAxis || s.command == kCmdHandleRawData) {
            std::array<int16_t, kSmAxes> raw{};
            for (int i = 0; i < kSmAxes; ++i) raw[size_t(i)] = s.axis[i];
            gState.axes = spaceMouseDriverAxes(raw);
        }
        if (s.command == kCmdHandleButtons || s.command == kCmdHandleRawData) gState.buttons = s.buttons;
        ++gState.reports;
    }
    wake();
}

void onAdded(unsigned int productID) {
    SDL_Log("SpaceMouse driver: device %04x added", productID);
    wake();
}

void onRemoved(unsigned int productID) {
    SDL_Log("SpaceMouse driver: device %04x removed", productID);
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gState.axes = {};
        gState.buttons = 0;
    }
    wake();
}

} // namespace

bool spaceMouseDriverStart() {
    if (gClientId) return true;
    gFramework = dlopen("/Library/Frameworks/3DconnexionClient.framework/3DconnexionClient", RTLD_LAZY | RTLD_LOCAL);
    if (!gFramework) {
        SDL_Log("SpaceMouse driver: 3DconnexionClient framework not present, keeping the joystick reading");
        return false;
    }
    const auto setHandlers = reinterpret_cast<SetHandlersFn>(dlsym(gFramework, "SetConnexionHandlers"));
    const auto registerClient = reinterpret_cast<RegisterClientFn>(dlsym(gFramework, "RegisterConnexionClient"));
    gUnregister = reinterpret_cast<UnregisterClientFn>(dlsym(gFramework, "UnregisterConnexionClient"));
    gCleanup = reinterpret_cast<CleanupHandlersFn>(dlsym(gFramework, "CleanupConnexionHandlers"));
    if (!setHandlers || !registerClient || !gUnregister || !gCleanup) {
        SDL_Log("SpaceMouse driver: framework without the client entry points, keeping the joystick reading");
        return false;
    }
    if (!gWakeEvent) gWakeEvent = SDL_RegisterEvents(1);
    setHandlers(&onMessage, &onAdded, &onRemoved, true); // its own thread; the state above is mutex-guarded
    gClientId = registerClient(kClientWildcard, reinterpret_cast<uint8_t*>(const_cast<char*>("SculptForge")),
                               kClientModeTakeOver, kMaskAll);
    if (!gClientId) {
        SDL_Log("SpaceMouse driver: registration refused (driver not running?), keeping the joystick reading");
        gCleanup();
        return false;
    }
    SDL_Log("SpaceMouse driver: registered with the 3Dconnexion driver (TakeOver, client %u)", unsigned(gClientId));
    return true;
}

void spaceMouseDriverStop() {
    if (!gClientId) return;
    gUnregister(gClientId);
    gClientId = 0;
    if (gCleanup) gCleanup();
    std::lock_guard<std::mutex> lock(gMutex);
    gState = {};
    SDL_Log("SpaceMouse driver: unregistered");
    // The framework stays loaded: its thread may still be winding down.
}

bool spaceMouseDriverActive() { return gClientId != 0; }

bool spaceMouseDriverPoll(SpaceMouseDriverState& out) {
    if (!gClientId) return false;
    std::lock_guard<std::mutex> lock(gMutex);
    out = gState;
    return true;
}

} // namespace sf

#else // not macOS: no driver channel, the SDL joystick reading is the only one

namespace sf {
bool spaceMouseDriverStart() { return false; }
void spaceMouseDriverStop() {}
bool spaceMouseDriverActive() { return false; }
bool spaceMouseDriverPoll(SpaceMouseDriverState&) { return false; }
} // namespace sf

#endif
