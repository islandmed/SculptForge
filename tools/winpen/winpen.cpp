// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_winpen: the Windows pen and touch lane (tests/winpen, tools/winpen/README.md). It starts the real app with a UI test script
// (SF_UITEST_REAL_INPUT=1: the window is shown and the OS's own events reach the app), then drives that window through
// InjectSyntheticPointerInput: a synthetic pen or touch device, so every event takes the path a tablet's does: the Windows
// pointer stack, WM_POINTER, SDL's pen and touch code, the app. The script's own checks (expect_value, shots) judge the result.
// It runs only on CI's throwaway Windows runner; nothing here is built or run anywhere else.
//
//   sf_winpen --app sculptforge.exe --script tests/winpen/NAME.sfui --scenario NAME --out DIR [--timeout S]
//
// Handshake with the script (files beside the script's copy in DIR/work, shots in DIR/shots; the app is slow on a runner without
// a GPU, so nothing is timed, everything waits on the other side):
//   script: ... `shot ready`          the scene is set up: the helper starts injecting
//   helper: writes cp_NAME            a checkpoint (a stroke held mid-way, say); the script `wait_file cp_NAME`, checks, `shot ack_NAME`
//   helper: waits for ack_NAME.png    then goes on
//   helper: writes go                 the scenario is over; the script `wait_file go`, makes its final checks and ends
// The script copy gets {{W}} {{H}} (the window's size, logical px) and {{X:f[:d]}} / {{Y:f[:d]}} (f of the width / height, plus d).
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

[[noreturn]] void die(const std::string& why, int code = 2) {
    std::fprintf(stderr, "sf_winpen: %s\n", why.c_str());
    std::fflush(stderr);
    std::exit(code);
}

std::string lastError(const char* what) {
    return std::string(what) + " (Windows error " + std::to_string(GetLastError()) + ")";
}

// Brings the window to the front: a background process is refused SetForegroundWindow, a pressed Alt key (the usual way round it) lets it through.
void focusWindow(HWND h) {
    keybd_event(VK_MENU, 0, 0, 0);
    SetForegroundWindow(h);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
}

void sleepMs(int ms) { Sleep(DWORD(std::max(ms, 0))); }

struct Pt {
    double x, y; // fractions of the window's client area
};

// The app's window: found by its process, placed by its client area on the screen (physical pixels: this process is per-monitor DPI aware).
struct Window {
    HWND hwnd = nullptr;
    RECT client{}; // screen coordinates
    int width() const { return client.right - client.left; }
    int height() const { return client.bottom - client.top; }
    POINT at(Pt p) const { return POINT{LONG(std::lround(client.left + p.x * (width() - 1))), LONG(std::lround(client.top + p.y * (height() - 1)))}; }
    bool refresh() {
        RECT c{};
        if (!GetClientRect(hwnd, &c)) return false;
        POINT tl{0, 0};
        ClientToScreen(hwnd, &tl);
        client = RECT{tl.x, tl.y, tl.x + c.right, tl.y + c.bottom};
        return c.right > 0 && c.bottom > 0;
    }
};

// A synthetic pen (Windows Ink): hover, contact, tilt, pressure, the barrel button, the eraser end, leaving range.
class Pen {
public:
    ~Pen() {
        if (dev_) DestroySyntheticPointerDevice(dev_);
    }
    bool open() {
        dev_ = CreateSyntheticPointerDevice(PT_PEN, 1, POINTER_FEEDBACK_DEFAULT);
        return dev_ != nullptr;
    }
    struct State {
        double pressure = 0.0;
        int tiltX = 0, tiltY = 0; // degrees, -90..90
        bool barrel = false, eraser = false;
    };
    State s;
    bool hover(POINT p) { return send(p, POINTER_FLAG_INRANGE | (inRange_ ? POINTER_FLAG_UPDATE : POINTER_FLAG_NEW), false); }
    bool down(POINT p) { return send(p, POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT | POINTER_FLAG_FIRSTBUTTON | POINTER_FLAG_DOWN, true); }
    bool move(POINT p) { return send(p, POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT | POINTER_FLAG_FIRSTBUTTON | POINTER_FLAG_UPDATE, true); }
    bool up(POINT p) { return send(p, POINTER_FLAG_INRANGE | POINTER_FLAG_UP, false); }
    bool leave(POINT p) { return send(p, POINTER_FLAG_UPDATE, false); } // out of range: the pen is gone
    bool inRange() const { return inRange_; }

private:
    bool send(POINT p, UINT32 flags, bool contact) {
        POINTER_TYPE_INFO info{};
        info.type = PT_PEN;
        POINTER_PEN_INFO& pen = info.penInfo;
        pen.pointerInfo.pointerType = PT_PEN;
        pen.pointerInfo.pointerId = 0;
        pen.pointerInfo.pointerFlags = flags;
        pen.pointerInfo.ptPixelLocation = p;
        pen.penMask = PEN_MASK_PRESSURE | PEN_MASK_TILT_X | PEN_MASK_TILT_Y;
        pen.pressure = contact ? UINT32(std::lround(std::clamp(s.pressure, 0.0, 1.0) * 1024.0)) : 0;
        pen.tiltX = s.tiltX;
        pen.tiltY = s.tiltY;
        if (s.barrel) pen.penFlags |= PEN_FLAG_BARREL;
        if (s.eraser) pen.penFlags |= PEN_FLAG_INVERTED | (contact ? PEN_FLAG_ERASER : 0);
        if (!InjectSyntheticPointerInput(dev_, &info, 1)) {
            std::fprintf(stderr, "sf_winpen: pen injection failed (flags 0x%x): %s\n", unsigned(flags), lastError("InjectSyntheticPointerInput").c_str());
            return false;
        }
        inRange_ = (flags & POINTER_FLAG_INRANGE) != 0;
        return true;
    }
    HSYNTHETICPOINTERDEVICE dev_ = nullptr;
    bool inRange_ = false;
};

// A synthetic touch screen: up to two fingers at once.
class Touch {
public:
    ~Touch() {
        if (dev_) DestroySyntheticPointerDevice(dev_);
    }
    bool open() {
        dev_ = CreateSyntheticPointerDevice(PT_TOUCH, 2, POINTER_FEEDBACK_DEFAULT);
        return dev_ != nullptr;
    }
    bool down(const std::vector<POINT>& at) { return send(at, POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT); }
    bool move(const std::vector<POINT>& at) { return send(at, POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT); }
    bool up(const std::vector<POINT>& at) { return send(at, POINTER_FLAG_UP); }

private:
    bool send(const std::vector<POINT>& at, UINT32 flags) {
        std::vector<POINTER_TYPE_INFO> infos(at.size());
        for (size_t i = 0; i < at.size(); ++i) {
            POINTER_TYPE_INFO& info = infos[i];
            std::memset(&info, 0, sizeof info);
            info.type = PT_TOUCH;
            POINTER_TOUCH_INFO& t = info.touchInfo;
            t.pointerInfo.pointerType = PT_TOUCH;
            t.pointerInfo.pointerId = UINT32(i);
            t.pointerInfo.pointerFlags = flags;
            t.pointerInfo.ptPixelLocation = at[i];
            t.touchFlags = TOUCH_FLAG_NONE;
            t.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
            t.rcContact = RECT{at[i].x - 3, at[i].y - 3, at[i].x + 3, at[i].y + 3};
            t.orientation = 90;
            t.pressure = 32000;
        }
        if (!InjectSyntheticPointerInput(dev_, infos.data(), UINT32(infos.size()))) {
            std::fprintf(stderr, "sf_winpen: touch injection failed (flags 0x%x): %s\n", unsigned(flags), lastError("InjectSyntheticPointerInput").c_str());
            return false;
        }
        return true;
    }
    HSYNTHETICPOINTERDEVICE dev_ = nullptr;
};

struct Ctx {
    Window win;
    Pen pen;
    Touch touch;
    fs::path work, shots;
    HANDLE process = nullptr;
    int timeoutS = 240;

    POINT at(double x, double y) const { return win.at(Pt{x, y}); }
    void need(bool ok, const char* what) {
        if (!ok) die(std::string("scenario failed at ") + what);
    }
    bool appAlive() const { return WaitForSingleObject(process, 0) == WAIT_TIMEOUT; }
    bool waitFile(const fs::path& f, int seconds) const {
        for (int waited = 0; waited < seconds * 20; ++waited) {
            std::error_code ec;
            if (fs::exists(f, ec) && fs::file_size(f, ec) > 0) return true;
            if (!appAlive()) return false;
            sleepMs(50);
        }
        return false;
    }
    // A checkpoint: the pointer stays where it is while the script checks the app (the events injected so far have been taken in:
    // the script waits a few frames after the file shows) and takes the shot named ack_NAME.
    void checkpoint(const std::string& name) {
        sleepMs(400);
        std::ofstream(work / ("cp_" + name)) << "1";
        if (!waitFile(shots / ("ack_" + name + ".png"), timeoutS)) die("the script never took the checkpoint " + name + " (is the app still running?)");
        sleepMs(300); // (the shot's file is written in the background)
    }
};

// ---- Scenarios: each one is the script of the same name in tests/winpen ----

// A stroke whose pressure rises 0.1 -> 1.0, held half way (0.55) and at the end (1.0).
void pressureRamp(Ctx& c) {
    const int n = 60;
    c.need(c.pen.hover(c.at(0.35, 0.5)), "hover");
    sleepMs(60);
    c.pen.s.pressure = 0.1;
    c.need(c.pen.down(c.at(0.35, 0.5)), "down");
    for (int i = 1; i <= n; ++i) {
        const double f = double(i) / n;
        c.pen.s.pressure = 0.1 + 0.9 * f;
        c.need(c.pen.move(c.at(0.35 + 0.30 * f, 0.5)), "move");
        sleepMs(8);
        if (i == n / 2) c.checkpoint("mid");
    }
    c.checkpoint("peak");
    c.need(c.pen.up(c.at(0.65, 0.5)), "up");
    c.pen.leave(c.at(0.65, 0.5));
}

// The pen tilted while hovering and while drawing (x 30, y -20).
void tilt(Ctx& c) {
    c.pen.s.tiltX = 30;
    c.pen.s.tiltY = -20;
    c.need(c.pen.hover(c.at(0.4, 0.5)), "hover");
    for (int i = 0; i < 10; ++i) c.need(c.pen.hover(c.at(0.4 + 0.01 * i, 0.5)), "hover move"), sleepMs(8);
    c.checkpoint("hover");
    c.pen.s.pressure = 0.6;
    c.need(c.pen.down(c.at(0.5, 0.5)), "down");
    for (int i = 1; i <= 30; ++i) c.need(c.pen.move(c.at(0.5 + 0.1 * i / 30, 0.5)), "move"), sleepMs(8);
    c.checkpoint("stroke");
    c.need(c.pen.up(c.at(0.6, 0.5)), "up");
    c.pen.leave(c.at(0.6, 0.5));
}

// A pen in range moving over the model without touching: it draws nothing, and the cursor follows it.
void hover(Ctx& c) {
    for (int i = 0; i <= 40; ++i) c.need(c.pen.hover(c.at(0.3 + 0.2 * i / 40, 0.45)), "hover"), sleepMs(8);
    c.checkpoint("a");
    for (int i = 0; i <= 40; ++i) c.need(c.pen.hover(c.at(0.5 + 0.2 * i / 40, 0.55)), "hover"), sleepMs(8);
    c.checkpoint("b");
    c.pen.leave(c.at(0.7, 0.55));
    sleepMs(100);
}

// The barrel (side) button pressed while hovering and released; then pressed while drawing.
void barrel(Ctx& c) {
    c.need(c.pen.hover(c.at(0.45, 0.5)), "hover");
    sleepMs(40);
    c.pen.s.barrel = true;
    for (int i = 0; i < 6; ++i) c.need(c.pen.hover(c.at(0.45, 0.5)), "hover barrel"), sleepMs(8);
    c.checkpoint("down");
    c.pen.s.barrel = false;
    for (int i = 0; i < 6; ++i) c.need(c.pen.hover(c.at(0.45, 0.5)), "hover release"), sleepMs(8);
    c.checkpoint("up");
    c.pen.leave(c.at(0.45, 0.5));
}

// A stroke with the tip, then the eraser end (the sculpt is undone-able and the pen's state follows the end in use).
void eraser(Ctx& c) {
    c.pen.s.pressure = 0.7;
    c.need(c.pen.hover(c.at(0.35, 0.5)), "hover");
    c.need(c.pen.down(c.at(0.35, 0.5)), "down");
    for (int i = 1; i <= 30; ++i) c.need(c.pen.move(c.at(0.35 + 0.3 * i / 30, 0.5)), "move"), sleepMs(8);
    c.need(c.pen.up(c.at(0.65, 0.5)), "up");
    c.pen.leave(c.at(0.65, 0.5));
    c.checkpoint("tip");
    c.pen.s.eraser = true;
    c.need(c.pen.hover(c.at(0.35, 0.5)), "hover eraser");
    c.need(c.pen.down(c.at(0.35, 0.5)), "down eraser");
    for (int i = 1; i <= 30; ++i) c.need(c.pen.move(c.at(0.35 + 0.3 * i / 30, 0.5)), "move eraser"), sleepMs(8);
    c.checkpoint("eraser");
    c.need(c.pen.up(c.at(0.65, 0.5)), "up eraser");
    c.pen.leave(c.at(0.65, 0.5));
    c.pen.s.eraser = false;
    c.need(c.pen.hover(c.at(0.5, 0.5)), "hover tip");
    c.checkpoint("back");
    c.pen.leave(c.at(0.5, 0.5));
}

// The window loses focus mid-stroke (minimised, as Alt+Tab or a notification would take it), the pen lifts, the window comes back
// and the next stroke works: nothing stays stuck.
void focusLoss(Ctx& c) {
    c.pen.s.pressure = 0.6;
    c.need(c.pen.hover(c.at(0.35, 0.5)), "hover");
    c.need(c.pen.down(c.at(0.35, 0.5)), "down");
    for (int i = 1; i <= 15; ++i) c.need(c.pen.move(c.at(0.35 + 0.15 * i / 15, 0.5)), "move"), sleepMs(8);
    c.checkpoint("stroking");
    ShowWindow(c.win.hwnd, SW_MINIMIZE);
    for (int i = 0; i < 100 && !IsIconic(c.win.hwnd); ++i) sleepMs(20);
    sleepMs(300);
    c.checkpoint("lost");
    c.pen.up(c.at(0.5, 0.5)); // (the lift goes to whatever is under the pen now)
    c.pen.leave(c.at(0.5, 0.5));
    ShowWindow(c.win.hwnd, SW_RESTORE);
    focusWindow(c.win.hwnd);
    for (int i = 0; i < 100 && IsIconic(c.win.hwnd); ++i) sleepMs(20);
    sleepMs(300);
    c.need(c.win.refresh(), "window back");
    c.checkpoint("back");
    c.need(c.pen.hover(c.at(0.4, 0.5)), "hover again");
    c.need(c.pen.down(c.at(0.4, 0.5)), "down again");
    for (int i = 1; i <= 20; ++i) c.need(c.pen.move(c.at(0.4 + 0.2 * i / 20, 0.5)), "move again"), sleepMs(8);
    c.checkpoint("again");
    c.need(c.pen.up(c.at(0.6, 0.5)), "up again");
    c.pen.leave(c.at(0.6, 0.5));
}

// The pen drawing a stroke and the pen and hover over the UI scale of a window the app believes is 2x (pixel_density in the script;
// the runner's own monitor is 100%; the helper prints the window's real DPI). The pointer must land where the pen is.
void hidpi(Ctx& c) {
    std::printf("sf_winpen: window DPI %u\n", unsigned(GetDpiForWindow(c.win.hwnd)));
    c.need(c.pen.hover(c.at(0.3, 0.5)), "hover");
    sleepMs(40);
    c.checkpoint("a");
    c.need(c.pen.hover(c.at(0.6, 0.5)), "hover b");
    sleepMs(40);
    c.checkpoint("b");
    c.pen.s.pressure = 0.6;
    c.need(c.pen.down(c.at(0.4, 0.5)), "down");
    for (int i = 1; i <= 30; ++i) c.need(c.pen.move(c.at(0.4 + 0.2 * i / 30, 0.5)), "move"), sleepMs(8);
    c.need(c.pen.up(c.at(0.6, 0.5)), "up");
    c.pen.leave(c.at(0.6, 0.5));
}

// Two fingers spread to twice their distance: the view zooms in.
void touchPinch(Ctx& c) {
    const double cx = 0.5, cy = 0.5;
    const double span0 = 60.0, span1 = 150.0; // half the distance between the fingers, px
    const double w = double(c.win.width()), h = double(c.win.height());
    auto fingers = [&](double span) {
        return std::vector<POINT>{c.at(cx - span / w, cy), c.at(cx + span / w, cy)};
    };
    (void)h;
    c.need(c.touch.down(fingers(span0)), "touch down");
    sleepMs(60);
    c.checkpoint("down");
    const int n = 30;
    for (int i = 1; i <= n; ++i) {
        c.need(c.touch.move(fingers(span0 + (span1 - span0) * i / n)), "touch move");
        sleepMs(12);
    }
    c.checkpoint("spread");
    c.need(c.touch.up(fingers(span1)), "touch up");
}

// One finger across the model.
void touchStroke(Ctx& c) {
    c.need(c.touch.down({c.at(0.35, 0.5)}), "touch down");
    for (int i = 1; i <= 30; ++i) c.need(c.touch.move({c.at(0.35 + 0.3 * i / 30, 0.5)}), "touch move"), sleepMs(10);
    c.checkpoint("held");
    c.need(c.touch.up({c.at(0.65, 0.5)}), "touch up");
}

// A fast stroke that stops abruptly and overshoots, then the pen leaves range while still touching (a tablet driver that drops the
// lift): the stroke must end, and the next one must work.
void abruptLeave(Ctx& c) {
    c.pen.s.pressure = 0.8;
    c.need(c.pen.hover(c.at(0.3, 0.5)), "hover");
    c.need(c.pen.down(c.at(0.3, 0.5)), "down");
    for (int i = 1; i <= 12; ++i) c.need(c.pen.move(c.at(0.3 + 0.35 * i / 12, 0.5)), "move"), sleepMs(4); // (fast)
    c.need(c.pen.move(c.at(0.66, 0.5)), "overshoot");
    c.need(c.pen.move(c.at(0.66, 0.5)), "stop");
    c.checkpoint("held");
    c.need(c.pen.leave(c.at(0.66, 0.5)), "leave while touching"); // (no lift: out of range)
    sleepMs(100);
    c.checkpoint("left");
    c.need(c.pen.hover(c.at(0.4, 0.55)), "hover again");
    c.need(c.pen.down(c.at(0.4, 0.55)), "down again");
    for (int i = 1; i <= 20; ++i) c.need(c.pen.move(c.at(0.4 + 0.2 * i / 20, 0.55)), "move again"), sleepMs(8);
    c.checkpoint("again");
    c.need(c.pen.up(c.at(0.6, 0.55)), "up again");
    c.pen.leave(c.at(0.6, 0.55));
}

struct Scenario {
    const char* name;
    void (*run)(Ctx&);
    bool touch;
};
const Scenario kScenarios[] = {
    {"pressure_ramp", pressureRamp, false}, {"tilt", tilt, false},       {"hover", hover, false},
    {"barrel", barrel, false},             {"eraser", eraser, false},   {"focus_loss", focusLoss, false},
    {"hidpi", hidpi, false},               {"touch_pinch", touchPinch, true}, {"touch_stroke", touchStroke, true},
    {"abrupt_leave", abruptLeave, false},
};

// ---- Plumbing ----

// {{W}} {{H}} {{X:f[:d]}} {{Y:f[:d]}} in the script.
std::string fillTokens(const std::string& text, int w, int h) {
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const size_t open = text.find("{{", i);
        if (open == std::string::npos) {
            out.append(text, i, std::string::npos);
            break;
        }
        const size_t close = text.find("}}", open);
        if (close == std::string::npos) die("unclosed {{ in the script");
        out.append(text, i, open - i);
        const std::string tok = text.substr(open + 2, close - open - 2);
        std::vector<std::string> part;
        std::stringstream ss(tok);
        for (std::string p; std::getline(ss, p, ':');) part.push_back(p);
        long v = 0;
        if (part.size() == 1 && part[0] == "W") v = w;
        else if (part.size() == 1 && part[0] == "H") v = h;
        else if (!part.empty() && (part[0] == "X" || part[0] == "Y") && part.size() >= 2)
            v = std::lround(std::atof(part[1].c_str()) * (part[0] == "X" ? w : h) + (part.size() > 2 ? std::atof(part[2].c_str()) : 0.0));
        else die("unknown token {{" + tok + "}} in the script");
        out += std::to_string(v);
        i = close + 2;
    }
    return out;
}

struct Find {
    DWORD pid;
    HWND found = nullptr;
};
BOOL CALLBACK findWindow(HWND h, LPARAM lp) {
    Find* f = reinterpret_cast<Find*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    char title[256] = {}; // ("Name — SculptForge 0.16.17": the document first)
    GetWindowTextA(h, title, sizeof title);
    if (pid == f->pid && IsWindowVisible(h) && std::strstr(title, "SculptForge") != nullptr) {
        f->found = h;
        return FALSE;
    }
    return TRUE;
}

std::string quote(const std::string& s) { return "\"" + s + "\""; }

} // namespace

int main(int argc, char** argv) {
    std::string app, script, scenarioName, out;
    int timeoutS = 240;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) die("missing value after " + a);
            return argv[++i];
        };
        if (a == "--app") app = next();
        else if (a == "--script") script = next();
        else if (a == "--scenario") scenarioName = next();
        else if (a == "--out") out = next();
        else if (a == "--timeout") timeoutS = std::atoi(next().c_str());
        else die("unknown argument " + a);
    }
    if (app.empty() || script.empty() || scenarioName.empty() || out.empty()) die("usage: sf_winpen --app EXE --script FILE --scenario NAME --out DIR [--timeout S]");
    const Scenario* scenario = nullptr;
    for (const Scenario& s : kScenarios)
        if (scenarioName == s.name) scenario = &s;
    if (!scenario) die("unknown scenario " + scenarioName);

    // Physical pixels everywhere: the pointer is placed on the screen, not in a scaled space.
    if (auto setCtx = reinterpret_cast<BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT)>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext")))
        setCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    timeBeginPeriod(1);

    Ctx c;
    c.timeoutS = timeoutS;
    c.work = fs::absolute(fs::path(out) / "work");
    c.shots = fs::absolute(fs::path(out) / "shots");
    std::error_code ec;
    fs::remove_all(fs::path(out), ec);
    fs::create_directories(c.work, ec);
    fs::create_directories(c.shots, ec);

    // The window fits the screen (the runner's desktop can be 1024x768): at most 1280x720, clear of the taskbar and the title bar.
    const int w = std::min(1280, GetSystemMetrics(SM_CXSCREEN) - 24), h = std::min(720, GetSystemMetrics(SM_CYSCREEN) - 90);
    {
        std::ifstream in(script, std::ios::binary);
        if (!in) die("cannot read " + script);
        std::stringstream text;
        text << in.rdbuf();
        std::ofstream(c.work / "winpen.sfui", std::ios::binary) << fillTokens(text.str(), w, h);
    }

    // The input devices first: a runner without an interactive desktop fails here, with the reason.
    if (scenario->touch) c.need(c.touch.open(), "CreateSyntheticPointerDevice(PT_TOUCH)");
    else c.need(c.pen.open(), "CreateSyntheticPointerDevice(PT_PEN)");

    SetEnvironmentVariableA("SF_UITEST_REAL_INPUT", "1");
    std::string cmd = quote(fs::absolute(app).string()) + " --ui-test " + quote((c.work / "winpen.sfui").string()) + " --ui-out " +
                      quote(c.shots.string()) + " --size " + std::to_string(w) + "x" + std::to_string(h);
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::vector<char> line(cmd.begin(), cmd.end());
    line.push_back('\0');
    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) die(lastError("CreateProcess"));
    c.process = pi.hProcess;
    std::printf("sf_winpen: %s on a %dx%d window\n", scenario->name, w, h);
    std::fflush(stdout);

    auto finish = [&](int code) {
        if (c.appAlive()) TerminateProcess(pi.hProcess, 3);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        std::fflush(stdout);
        return code;
    };
    // The scene is set up when the script's `shot ready` has been written.
    if (!c.waitFile(c.shots / "ready.png", timeoutS)) {
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        if (!c.appAlive()) {
            std::fprintf(stderr, "sf_winpen: the app ended before the scene was ready (exit %lu)\n", code);
            return finish(code ? int(code) : 2);
        }
        std::fprintf(stderr, "sf_winpen: the scene was not ready after %d s\n", timeoutS);
        return finish(2);
    }
    sleepMs(300);
    Find f{pi.dwProcessId};
    for (int i = 0; i < 100 && !f.found; ++i) {
        EnumWindows(findWindow, reinterpret_cast<LPARAM>(&f));
        if (!f.found) sleepMs(50);
    }
    if (!f.found) {
        std::fprintf(stderr, "sf_winpen: the app's window is not on screen\n");
        return finish(2);
    }
    c.win.hwnd = f.found;
    if (!c.win.refresh()) {
        std::fprintf(stderr, "sf_winpen: the app's window has no client area\n");
        return finish(2);
    }
    std::printf("sf_winpen: window at %ld,%ld, %dx%d px on screen\n", c.win.client.left, c.win.client.top, c.win.width(), c.win.height());
    focusWindow(c.win.hwnd);
    sleepMs(200);

    scenario->run(c);
    std::ofstream(c.work / "go") << "1";

    // The script's last checks: its exit code is the test's.
    for (int waited = 0; waited < timeoutS * 20; ++waited) {
        if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
            DWORD code = 1;
            GetExitCodeProcess(pi.hProcess, &code);
            std::printf("sf_winpen: the app ended with %lu\n", code);
            return finish(int(code));
        }
    }
    std::fprintf(stderr, "sf_winpen: the script did not end within %d s\n", timeoutS);
    return finish(2);
}
