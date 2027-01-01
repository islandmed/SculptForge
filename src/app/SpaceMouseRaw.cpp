// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SpaceMouseRaw.h: a SpaceMouse through Windows Raw Input.
#include "app/SpaceMouseRaw.h"

#include "core/SpaceMouse.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <tlhelp32.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>
#endif

namespace sf::rawspacemouse {

#if !defined(_WIN32)

bool start() { return false; }
void stop() {}
SDL_JoystickID joystick() { return 0; }
uint32_t reports() { return 0; }
bool key(const char*, bool) { return false; }

#else

namespace {

constexpr USHORT kPageGenericDesktop = 0x01, kUsageMultiAxis = 0x08;
constexpr int kButtons = 32;
constexpr const wchar_t* kWindowClass = L"SculptForgeSpaceMouse";

struct Device {
    HANDLE handle = nullptr;
    uint16_t vendor = 0, product = 0;
    SpaceMouseReports state;
};

HWND window = nullptr;
std::vector<Device> devices;
SDL_JoystickID id = 0;
SDL_Joystick* handle = nullptr;
uint16_t shownVendor = 0, shownProduct = 0; // the ids the virtual joystick was made with
uint32_t arrived = 0, shownButtons = 0;

const char* modelName(uint16_t vendor, uint16_t product) {
    if (vendor == 0x046D) {
        switch (product) {
        case 0xC626: return "SpaceNavigator";
        case 0xC627: return "SpaceExplorer";
        case 0xC628: return "SpaceNavigator for Notebooks";
        case 0xC629: return "SpacePilot Pro";
        case 0xC62B: return "SpaceMouse Pro";
        default: return "SpaceMouse";
        }
    }
    switch (product) {
    case 0xC62E:
    case 0xC62F: return "SpaceMouse Wireless";
    case 0xC631:
    case 0xC632:
    case 0xC638: return "SpaceMouse Pro Wireless";
    case 0xC633: return "SpaceMouse Enterprise";
    case 0xC635: return "SpaceMouse Compact";
    case 0xC636: return "SpaceMouse Module";
    case 0xC652: return "SpaceMouse (Universal Receiver)";
    default: return "SpaceMouse";
    }
}

void detach() {
    if (handle) SDL_CloseJoystick(handle);
    if (id) SDL_DetachVirtualJoystick(id);
    handle = nullptr;
    id = 0;
    shownVendor = shownProduct = 0;
    shownButtons = 0;
}

void show(const std::array<float, kSmAxes>& axes, uint32_t buttons) {
    if (!handle) return;
    for (int i = 0; i < kSmAxes; ++i) SDL_SetJoystickVirtualAxis(handle, i, Sint16(std::lround(axes[size_t(i)] * 32767.0f)));
    if (buttons == shownButtons) return;
    shownButtons = buttons;
    for (int b = 0; b < kButtons; ++b) SDL_SetJoystickVirtualButton(handle, b, (buttons >> b & 1u) != 0);
    SDL_UpdateJoysticks(); // (now: a key tapped between two frames is let go again before SDL would look)
}

// The virtual joystick for what is plugged in now: a device of its own before the receiver, which stays plugged in when
// the SpaceMouse behind it hangs on its cable.
void present() {
    const Device* best = nullptr;
    for (const Device& d : devices)
        if (!best || (best->product == 0xC652 && d.product != 0xC652)) best = &d;
    if (!best) {
        detach();
        return;
    }
    if (id && shownVendor == best->vendor && shownProduct == best->product) return;
    detach();
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN; // (no gamepad)
    desc.vendor_id = best->vendor;
    desc.product_id = best->product;
    desc.naxes = kSmAxes;
    desc.nbuttons = kButtons;
    desc.name = modelName(best->vendor, best->product);
    id = SDL_AttachVirtualJoystick(&desc);
    if (id) handle = SDL_OpenJoystick(id); // (the app opens it too; SDL counts)
    if (!handle) {
        SDL_Log("SpaceMouse: no virtual joystick for Raw Input: %s", SDL_GetError());
        detach();
        return;
    }
    shownVendor = best->vendor;
    shownProduct = best->product;
}

void add(HANDLE h) {
    if (std::any_of(devices.begin(), devices.end(), [&](const Device& d) { return d.handle == h; })) return;
    RID_DEVICE_INFO info{};
    info.cbSize = sizeof info;
    UINT size = sizeof info;
    if (GetRawInputDeviceInfoW(h, RIDI_DEVICEINFO, &info, &size) == UINT(-1) || info.dwType != RIM_TYPEHID) return;
    if (info.hid.usUsagePage != kPageGenericDesktop || info.hid.usUsage != kUsageMultiAxis) return;
    Device d;
    d.handle = h;
    d.vendor = uint16_t(info.hid.dwVendorId);
    d.product = uint16_t(info.hid.dwProductId);
    if (!isSpaceMouseDevice(d.vendor, d.product)) return;
    SDL_Log("SpaceMouse: %s (%04x:%04x) through Raw Input", modelName(d.vendor, d.product), d.vendor, d.product);
    devices.push_back(d);
}

void scan() {
    UINT n = 0;
    if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || n == 0) return;
    std::vector<RAWINPUTDEVICELIST> list(n + 8); // (one may be plugged in between the two calls)
    n = UINT(list.size());
    const UINT got = GetRawInputDeviceList(list.data(), &n, sizeof(RAWINPUTDEVICELIST));
    if (got == UINT(-1)) return;
    for (UINT i = 0; i < got; ++i)
        if (list[i].dwType == RIM_TYPEHID) add(list[i].hDevice);
}

// Reports arrive whichever program is in front (see start); the cap is ours only while one of our windows is.
bool inFront() {
    DWORD pid = 0;
    const HWND w = GetForegroundWindow();
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

void input(HRAWINPUT raw) {
    UINT size = 0;
    if (GetRawInputData(raw, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) != 0) return;
    if (size < offsetof(RAWINPUT, data.hid.bRawData) || size > 4096) return;
    alignas(RAWINPUT) uint8_t buffer[4096];
    if (GetRawInputData(raw, RID_INPUT, buffer, &size, sizeof(RAWINPUTHEADER)) != size) return;
    const RAWINPUT* in = reinterpret_cast<const RAWINPUT*>(buffer);
    if (in->header.dwType != RIM_TYPEHID) return;
    auto dev = std::find_if(devices.begin(), devices.end(), [&](const Device& d) { return d.handle == in->header.hDevice; });
    if (dev == devices.end()) return;
    const size_t each = in->data.hid.dwSizeHid, count = in->data.hid.dwCount;
    const size_t room = size - offsetof(RAWINPUT, data.hid.bRawData);
    if (each == 0 || count > room / each) return;
    const bool ours = inFront();
    for (size_t i = 0; i < count; ++i) {
        if (!dev->state.feed(in->data.hid.bRawData + i * each, each)) continue;
        ++arrived;
        if (ours) show(dev->state.axes(), dev->state.buttons());
    }
    if (!ours) show({}, 0);
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INPUT) {
        input(reinterpret_cast<HRAWINPUT>(lp));
    } else if (msg == WM_INPUT_DEVICE_CHANGE) {
        const HANDLE h = reinterpret_cast<HANDLE>(lp);
        if (wp == GIDC_ARRIVAL) add(h);
        else if (wp == GIDC_REMOVAL) {
            const size_t before = devices.size();
            std::erase_if(devices, [&](const Device& d) { return d.handle == h; });
            if (devices.size() != before) show({}, 0); // (it may have gone with the cap pushed)
        }
        present();
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp); // (WM_INPUT too: the system frees the report there)
}

bool driverRunning() {
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    bool found = false;
    for (BOOL ok = Process32FirstW(snap, &e); ok && !found; ok = Process32NextW(snap, &e))
        found = _wcsicmp(e.szExeFile, L"3DxService.exe") == 0;
    CloseHandle(snap);
    return found;
}

} // namespace

bool start() {
    if (window) return true;
    const HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    window = CreateWindowExW(0, kWindowClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst, nullptr);
    if (!window) return false;
    // To a window of our own whichever of the app's windows has the focus (panels have theirs), which takes
    // RIDEV_INPUTSINK; SDL's own Raw Input (mouse, keyboard) registers other usages and is not touched.
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = kPageGenericDesktop;
    rid.usUsage = kUsageMultiAxis;
    rid.dwFlags = RIDEV_INPUTSINK | RIDEV_DEVNOTIFY;
    rid.hwndTarget = window;
    if (!RegisterRawInputDevices(&rid, 1, sizeof rid)) {
        SDL_Log("SpaceMouse: Raw Input is not available (error %lu)", static_cast<unsigned long>(GetLastError()));
        DestroyWindow(window);
        window = nullptr;
        return false;
    }
    scan();
    present();
    return true;
}

void stop() {
    if (!window) return;
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = kPageGenericDesktop;
    rid.usUsage = kUsageMultiAxis;
    rid.dwFlags = RIDEV_REMOVE;
    RegisterRawInputDevices(&rid, 1, sizeof rid);
    DestroyWindow(window);
    window = nullptr;
    devices.clear();
    detach();
}

SDL_JoystickID joystick() { return id; }
uint32_t reports() { return arrived; }

bool key(const char* what, bool down) {
    WORD vk = 0;
    if (std::strcmp(what, kSmKeyEscape) == 0) vk = VK_ESCAPE;
    else if (std::strcmp(what, kSmKeyAlt) == 0) vk = VK_LMENU;
    else if (std::strcmp(what, kSmKeyShift) == 0) vk = VK_LSHIFT;
    else if (std::strcmp(what, kSmKeyCtrl) == 0) vk = VK_LCONTROL;
    if (!vk) return false;
    if (vk == VK_ESCAPE && down && driverRunning()) return true;
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = WORD(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    return SendInput(1, &in, sizeof in) == 1;
}

#endif

} // namespace sf::rawspacemouse
