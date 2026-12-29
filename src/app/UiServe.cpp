// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sculptforge --ui-serve: see UiServe.h.
#include "app/UiServe.h"
#include "app/App.h"
#include "app/I18n.h"
#include "ai/AiPolicy.h"
#include "ai/Http.h"
#include "app/SoftKeyboard.h"
#include "core/Bake.h"
#include "core/LayerStack.h"
#include "core/LitSphere.h"
#include "core/Macro.h"
#include "core/MemoryGuard.h"
#include "core/Pack.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"
#include "render/GL.h"
#include "render/Renderer.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#define dup _dup
#define dup2 _dup2
#define close _close
#define fileno _fileno
#define fdopen _fdopen
#else
#include <unistd.h>
extern char** environ;
#endif
#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace sf {

namespace {

std::map<std::string, std::string> environment() {
    std::map<std::string, std::string> env;
#if defined(_WIN32)
    char** list = _environ;
#else
    char** list = environ;
#endif
    for (char** e = list; e && *e; ++e) {
        const std::string kv = *e;
        const size_t eq = kv.find('=', 1); // (Windows keeps "=C:=C:\..." entries)
        if (eq != std::string::npos) env[kv.substr(0, eq)] = kv.substr(eq + 1);
    }
    return env;
}

void setEnv(const std::string& name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name.c_str(), value.c_str());
#else
    setenv(name.c_str(), value.c_str(), 1);
#endif
}

void unsetEnv(const std::string& name) {
#if defined(_WIN32)
    _putenv_s(name.c_str(), "");
#else
    unsetenv(name.c_str());
#endif
}

// The threads this process has now (0 where we don't count them).
size_t threadCount() {
#if defined(__linux__)
    std::error_code ec;
    size_t n = 0;
    for (std::filesystem::directory_iterator it("/proc/self/task", ec), end; !ec && it != end; it.increment(ec)) ++n;
    return n;
#else
    return 0;
#endif
}

// Between two scripts, before the environment changes (the race of the `env` step, UiTest.cpp): a detached job of the
// last script may still be in getenv. Waits, at most 5 s, until the process is down to the threads the script before
// left (`level`; the pool's stay). Then says so and goes on: the next script must still run.
void waitForStragglers(size_t& level) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(level ? 5 : 1);
    while (threadCount() > level && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    if (level && threadCount() > level)
        std::fprintf(stderr, "ui-serve: %zu threads still run after 5 s (%zu after the script before)\n", threadCount(), level);
    level = threadCount();
}

// The environment as it was at `saved` (scripts' `env`, the request's -e, isolateSettings' XDG folders).
void restoreEnvironment(const std::map<std::string, std::string>& saved) {
    for (const auto& [name, value] : environment()) {
        const auto it = saved.find(name);
        if (it == saved.end()) unsetEnv(name);
        else if (it->second != value) setEnv(name, it->second);
    }
    for (const auto& [name, value] : saved)
        if (!std::getenv(name.c_str())) setEnv(name, value);
}

// The system clipboard is one per desktop (one X server under CI's xvfb-run), and clearing it takes it over. So on a
// shared desktop only a script that uses it clears it: ctest runs those one at a time (CMakeLists: the same regex,
// RESOURCE_LOCK sf_clipboard). Cleared before any script, a server emptied it between another server's copy and paste
// (brush_lab_touch_keyboard: "Paste" put nothing in). The offscreen and dummy drivers keep a clipboard per process.
bool mayClearClipboard(const std::vector<std::string>& args) {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver && (std::string(driver) == "offscreen" || std::string(driver) == "dummy")) return true;
    static const std::regex uses(R"(^[ \t]*((expect_)?clipboard[ \t]|key .*ctrl\+[cxv]|(click|touch_tap|pen_tap) .*(Copy|Paste)))");
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] != "--ui-test") continue;
        std::ifstream script(std::filesystem::path(std::u8string(args[i + 1].begin(), args[i + 1].end())));
        for (std::string line; std::getline(script, line);)
            if (std::regex_search(line, uses)) return true;
    }
    return false;
}

// Globals a run leaves set, back to a new process's values. App::init sets the rest again (the AI policy, the
// packs and macro folders, the bake listener and mesh map requester point at the App, hardware tier...).
void resetGlobals(const std::vector<std::string>& args) {
    setBakeListener({});
    setMeshMapRequester({});
    TierConfig fresh; // (the defaults with the SF_TIER_* overrides, as a new process starts)
    applyTierBudgetEnv(fresh.budgets);
    setCurrentTierConfig(fresh);
    setAvailableMemoryOverride(0);
    setLanguage(Language::English);
    setPacksSafeMode(false);
    setPacksRoot("");
    setUserMacroDir("");
    ai::setAiForcedOff(false);
    ai::setHttpTransportMissingForTests(false); // (a script's ui_no_http)
    softkb::setTestKeyboardTop(0.0f);           // (and its ui_soft_keyboard)
    ai::setAiEnabled(true);
    ai::resetHttpRequestCount();
    clearCustomLitSpheres();
    int joysticks = 0; // a script's virtual SpaceMouse (UiTest.cpp), which a process's end would take away
    if (SDL_JoystickID* ids = SDL_GetJoysticks(&joysticks)) {
        for (int i = 0; i < joysticks; ++i)
            if (SDL_IsJoystickVirtual(ids[i])) SDL_DetachVirtualJoystick(ids[i]);
        SDL_free(ids);
    }
    resetConfigGlobals();
    resetDemoGlobals();
    resetPickerGlobals();
    ui::resetUiGlobals();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    if (mayClearClipboard(args)) SDL_ClearClipboardData(); // a new process owns no clipboard
    std::srand(1);
}

// A file descriptor programs the scripts start (fake tools, a QRemesh worker) don't inherit.
int privateDup(int fd) {
    const int copy = dup(fd);
#if !defined(_WIN32)
    if (copy >= 0) fcntl(copy, F_SETFD, FD_CLOEXEC);
#endif
    return copy;
}

bool readLine(FILE* in, std::string& line) {
    line.clear();
    for (int c; (c = std::fgetc(in)) != EOF;) {
        if (c == '\n') return true;
        line += char(c);
    }
    return !line.empty();
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> out;
    size_t at = 0;
    for (;;) {
        const size_t tab = line.find('\t', at);
        out.push_back(line.substr(at, tab == std::string::npos ? std::string::npos : tab - at));
        if (tab == std::string::npos) return out;
        at = tab + 1;
    }
}

} // namespace

void syncSdlEnvironment() {
    SDL_Environment* sdl = SDL_GetEnvironment();
    const auto now = environment();
    if (char** vars = SDL_GetEnvironmentVariables(sdl)) {
        for (char** v = vars; *v; ++v) {
            const std::string kv = *v;
            const size_t eq = kv.find('=', 1);
            if (eq != std::string::npos && !now.count(kv.substr(0, eq))) SDL_UnsetEnvironmentVariable(sdl, kv.substr(0, eq).c_str());
        }
        SDL_free(vars);
    }
    for (const auto& [name, value] : now) SDL_SetEnvironmentVariable(sdl, name.c_str(), value.c_str(), true);
}

int runUiServer(int argc, char** argv, int (*runOne)(int argc, char** argv)) {
#if defined(__GLIBC__)
    // One malloc arena for every thread: each script's worker threads otherwise fill arenas of their own with free
    // holes the next script's threads can't use (RSS grew ~10 MB per script, to 7-8 GB after 150). Results don't depend on it.
    mallopt(M_ARENA_MAX, 1);
#endif
    int width = 1600, height = 960;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--size") std::sscanf(argv[++i], "%dx%d", &width, &height);
        // Servers side by side share the CPU: each pool spinning on every thread would only slow them all down.
        // (Results don't depend on the thread count: core/ThreadPool.h.)
        else if (a == "--threads") ThreadPool::setSharedThreadCount(std::atoi(argv[++i]));
    }
    // As App::init sets them for a UI test, before SDL starts.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_PEN_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_PEN_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    App::glWindowAttributes();
    SDL_Window* window = SDL_CreateWindow("SculptForge", width, height,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context) {
        std::fprintf(stderr, "No window or OpenGL 3.3 context: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_MakeCurrent(window, context);
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) {
        std::fprintf(stderr, "Missing OpenGL function: %s\n", missing);
        return 1;
    }
    App::shareWindow(window, context);
    Renderer::keepPrograms(true); // shaders compile once, not for every script

    // Requests come on the standard input we were given and answers go to its standard output, on private copies:
    // the scripts' programs get an empty input, and each script's own output goes to its log.
    std::fflush(stdout);
    const int answerFd = privateDup(fileno(stdout)), savedErr = privateDup(fileno(stderr)), requestFd = privateDup(fileno(stdin));
    FILE* answers = fdopen(answerFd, "w");
    FILE* requests = fdopen(requestFd, "r");
    if (!answers || !requests) return 1;
#if defined(_WIN32)
    const int empty = _open("NUL", _O_RDONLY);
#else
    const int empty = open("/dev/null", O_RDONLY);
#endif
    if (empty >= 0) {
        dup2(empty, fileno(stdin));
        close(empty);
    }
    const auto savedEnv = environment();
    std::error_code ec;
    const auto savedDir = std::filesystem::current_path(ec);
    std::fprintf(answers, "ready\n");
    std::fflush(answers);

    std::string line;
    size_t threadsAfter = 0;
    while (readLine(requests, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto f = splitTabs(line);
        if (f[0] == "quit") break;
        if (f[0] != "run" || f.size() < 3) {
            std::fprintf(answers, "error\tunknown request\n");
            std::fflush(answers);
            continue;
        }
        std::vector<std::string> args{"sculptforge"};
        for (size_t i = 2; i < f.size(); ++i) {
            if (f[i] == "-e" && i + 1 < f.size()) {
                const std::string& kv = f[++i];
                const size_t eq = kv.find('=');
                if (eq != std::string::npos) setEnv(kv.substr(0, eq), kv.substr(eq + 1));
            } else if (f[i] == "-C" && i + 1 < f.size()) {
                std::filesystem::current_path(std::filesystem::path(std::u8string(f[i + 1].begin(), f[i + 1].end())), ec);
                ++i;
            } else
                args.push_back(f[i]);
        }
        std::vector<char*> argvOne;
        for (auto& a : args) argvOne.push_back(a.data());
        argvOne.push_back(nullptr);

        resetGlobals(args);
        std::fflush(stdout);
        std::fflush(stderr);
#if defined(_WIN32)
        const int log = _open(f[1].c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, 0600);
#else
        const int log = open(f[1].c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
#endif
        if (log >= 0) {
            dup2(log, fileno(stdout));
            dup2(log, fileno(stderr));
            close(log);
        }
        const auto start = std::chrono::steady_clock::now();
        const int code = runOne(int(args.size()), argvOne.data());
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::fflush(stdout);
        std::fflush(stderr);
        dup2(savedErr, fileno(stdout)); // (not our answers: stray output from a straggling thread goes to stderr)
        dup2(savedErr, fileno(stderr));
        waitForStragglers(threadsAfter);
        restoreEnvironment(savedEnv);
        std::filesystem::current_path(savedDir, ec);
        // A script's worker threads leave free heap in their malloc arenas that the next script's threads don't
        // reuse: ~10 MB per script, 7-8 GB after 150 (not a leak: the same script repeated levels off). Give it back.
#if defined(__GLIBC__)
        malloc_trim(0);
#endif
        const bool healthy = gl::contextHealthy(); // (a script that made the GPU drop the device leaves the server unable to run any other)
        std::fprintf(answers, "done\t%d\t%.0f%s\n", code, ms, healthy ? "" : "\tlost");
        std::fflush(answers);
        if (!healthy) break;
    }
    App::shareWindow(nullptr, nullptr);
    Renderer::keepPrograms(false);
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace sf
