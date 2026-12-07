// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// `sculptforge --hid-probe [vid:pid]` (#110): ten seconds of raw HID input reports from a SpaceMouse through a shared
// IOHIDManager, beside what SDL's joystick API reports for it. Read only, by design:
//   - opened with kIOHIDOptionsTypeNone (shared), never kIOHIDOptionsTypeSeizeDevice: other programs keep the device;
//   - input reports only: no IOHIDDeviceSetReport / GetReport, no output or feature report is ever sent;
//   - the report buffers are fixed arrays, report bytes are only copied into core/HidProbe.h's bounded log.
// No vendor framework is loaded. The text is built by core/HidProbe.cpp (tested without a device).
#include "app/HidProbe.h"

#include "core/BuildStamp.h"
#include "core/HidProbe.h"
#include "core/UpdateCheck.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>
#endif

namespace sf {

#if !(defined(__APPLE__) && TARGET_OS_OSX)

int runHidProbe(const char*) {
    std::puts("hid-probe: not available on this OS (macOS only)");
    return 0;
}

#else

namespace {

constexpr int kMaxDevices = 8;
constexpr size_t kReportBuffer = 64; // bytes per device; a longer report arrives cut to this

struct Probe {
    HidProbeResult result;
    uint8_t buffers[kMaxDevices][kReportBuffer] = {};
};

void onReport(void* context, IOReturn, void*, IOHIDReportType type, uint32_t reportId, uint8_t* report, CFIndex length) {
    auto* p = static_cast<Probe*>(context);
    if (type != kIOHIDReportTypeInput || !report || length < 0) return;
    p->result.log.add(uint8_t(reportId & 0xff), report, size_t(std::min<CFIndex>(length, CFIndex(kReportBuffer))));
}

int numberProperty(IOHIDDeviceRef d, CFStringRef key) {
    CFTypeRef v = IOHIDDeviceGetProperty(d, key);
    int out = 0;
    if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue(static_cast<CFNumberRef>(v), kCFNumberIntType, &out);
    return out;
}

std::string stringProperty(IOHIDDeviceRef d, CFStringRef key) {
    CFTypeRef v = IOHIDDeviceGetProperty(d, key);
    char buf[64] = {};
    if (v && CFGetTypeID(v) == CFStringGetTypeID()) CFStringGetCString(static_cast<CFStringRef>(v), buf, sizeof buf, kCFStringEncodingUTF8);
    return buf;
}

CFMutableDictionaryRef matching(int page, int usage, int vendor, int product) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    auto put = [&](CFStringRef key, int v) {
        CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &v);
        CFDictionarySetValue(d, key, n);
        CFRelease(n);
    };
    if (page) put(CFSTR(kIOHIDDeviceUsagePageKey), page);
    if (usage) put(CFSTR(kIOHIDDeviceUsageKey), usage);
    if (vendor) put(CFSTR(kIOHIDVendorIDKey), vendor);
    if (product) put(CFSTR(kIOHIDProductIDKey), product);
    return d;
}

} // namespace

int runHidProbe(const char* match) {
    uint16_t vid = 0, pid = 0;
    if (match && *match && !parseVidPid(match, vid, pid)) {
        std::fprintf(stderr, "hid-probe: expected vid:pid in hex, e.g. 256f:c635\n");
        return 2;
    }
    Probe probe;
    HidProbeResult& r = probe.result;
    r.version = shownVersion(SCULPTFORGE_VERSION, SCULPTFORGE_PRERELEASE, devCommit()).text();
    r.os = "macOS";

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); // no window here
    const bool sdlOk = SDL_InitSubSystem(SDL_INIT_JOYSTICK);

    IOHIDManagerRef mgr = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    // Multi-axis controllers (usage page 1, usage 8: what a SpaceMouse says) or the given ids; never keyboards.
    CFMutableArrayRef criteria = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    if (vid || pid) {
        CFMutableDictionaryRef d = matching(0, 0, vid, pid);
        CFArrayAppendValue(criteria, d);
        CFRelease(d);
    } else {
        CFMutableDictionaryRef a = matching(0x01, 0x08, 0, 0), b = matching(0, 0, 0x256F, 0);
        CFArrayAppendValue(criteria, a);
        CFArrayAppendValue(criteria, b);
        CFRelease(a);
        CFRelease(b);
    }
    IOHIDManagerSetDeviceMatchingMultiple(mgr, criteria);
    CFRelease(criteria);
    IOHIDManagerScheduleWithRunLoop(mgr, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    r.managerOpen = int(IOHIDManagerOpen(mgr, kIOHIDOptionsTypeNone)); // shared, never kIOHIDOptionsTypeSeizeDevice

    std::vector<IOHIDDeviceRef> opened; // (retained by the manager until it is released below)
    CFSetRef set = IOHIDManagerCopyDevices(mgr);
    if (set) {
        const CFIndex n = CFSetGetCount(set);
        std::vector<const void*> items(size_t(std::max<CFIndex>(n, 0)));
        if (n > 0) CFSetGetValues(set, items.data());
        for (CFIndex i = 0; i < n && int(r.devices.size()) < kMaxDevices; ++i) {
            IOHIDDeviceRef dev = (IOHIDDeviceRef)items[size_t(i)];
            HidProbeDevice d;
            d.vendor = uint16_t(numberProperty(dev, CFSTR(kIOHIDVendorIDKey)));
            d.product = uint16_t(numberProperty(dev, CFSTR(kIOHIDProductIDKey)));
            d.usagePage = numberProperty(dev, CFSTR(kIOHIDPrimaryUsagePageKey));
            d.usage = numberProperty(dev, CFSTR(kIOHIDPrimaryUsageKey));
            d.name = stringProperty(dev, CFSTR(kIOHIDProductKey));
            d.deviceOpen = int(IOHIDDeviceOpen(dev, kIOHIDOptionsTypeNone));
            const size_t slot = r.devices.size();
            IOHIDDeviceRegisterInputReportCallback(dev, probe.buffers[slot], CFIndex(kReportBuffer), onReport, &probe);
            IOHIDDeviceScheduleWithRunLoop(dev, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
            r.devices.push_back(d);
            opened.push_back(dev);
        }
        CFRelease(set);
    }

    // Ten seconds: SDL's view of the same device is sampled every pass; the run loop delivers the raw reports.
    std::vector<SDL_Joystick*> sticks;
    const Uint64 start = SDL_GetTicks();
    bool listed = false;
    while (SDL_GetTicks() - start < Uint64(r.seconds) * 1000) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.005, false);
        if (!sdlOk) continue;
        SDL_UpdateJoysticks();
        if (!listed && SDL_GetTicks() - start > 500) { // (SDL finds devices asynchronously)
            listed = true;
            int count = 0;
            SDL_JoystickID* ids = SDL_GetJoysticks(&count);
            for (int i = 0; ids && i < count && r.sdl.size() < 3; ++i) {
                const uint16_t v = SDL_GetJoystickVendorForID(ids[i]), p = SDL_GetJoystickProductForID(ids[i]);
                if ((vid || pid) ? (v != vid || p != pid) : v != 0x256F) continue;
                HidProbeSdl s;
                const char* name = SDL_GetJoystickNameForID(ids[i]);
                s.name = name ? name : "?";
                s.vendor = v;
                s.product = p;
                SDL_Joystick* j = SDL_OpenJoystick(ids[i]);
                if (j) {
                    s.opened = true;
                    s.axes = SDL_GetNumJoystickAxes(j);
                    s.buttons = SDL_GetNumJoystickButtons(j);
                } else {
                    s.error = SDL_GetError();
                }
                sticks.push_back(j);
                r.sdl.push_back(s);
            }
            SDL_free(ids);
        }
        for (size_t k = 0; k < sticks.size(); ++k) {
            if (!sticks[k]) continue;
            HidProbeSdl& s = r.sdl[k];
            for (int a = 0; a < 6 && a < s.axes; ++a) {
                const int v = SDL_GetJoystickAxis(sticks[k], a);
                s.minAxis[size_t(a)] = std::min(s.minAxis[size_t(a)], v);
                s.maxAxis[size_t(a)] = std::max(s.maxAxis[size_t(a)], v);
            }
        }
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN) {
                for (size_t k = 0; k < sticks.size(); ++k)
                    if (sticks[k] && SDL_GetJoystickID(sticks[k]) == e.jbutton.which) ++r.sdl[k].buttonPresses;
            }
        SDL_Delay(1);
    }
    for (SDL_Joystick* j : sticks)
        if (j) SDL_CloseJoystick(j);
    for (IOHIDDeviceRef dev : opened) { // let go in the order we took them
        IOHIDDeviceRegisterInputReportCallback(dev, probe.buffers[0], CFIndex(kReportBuffer), nullptr, nullptr); // (no callback: unregistered)
        IOHIDDeviceUnscheduleFromRunLoop(dev, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        IOHIDDeviceClose(dev, kIOHIDOptionsTypeNone);
    }
    IOHIDManagerUnscheduleFromRunLoop(mgr, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDManagerClose(mgr, kIOHIDOptionsTypeNone);
    CFRelease(mgr);
    if (sdlOk) SDL_QuitSubSystem(SDL_INIT_JOYSTICK);

    std::puts(formatHidProbe(r).c_str());
    return 0;
}

#endif

} // namespace sf
