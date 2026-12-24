// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Python.h"
#include "app/Bench.h"
#include "app/Calibration.h"
#include "app/HidProbe.h"
#include "app/CrashLog.h"
#include "app/OptimisticBench.h"
#include "app/StartupSplashWindow.h"
#include "app/UserData.h"
#include "core/UiTestSeed.h"
#include "app/UiServe.h"
#include "ai/AiPolicy.h"
#include "core/BenchPack.h"
#include "core/BuildStamp.h"
#include "core/UpdateCheck.h"
#include "core/Benchmark.h"
#include "core/DataDir.h"
#include "core/DriverEnv.h"
#include "core/Utf8Path.h"
#include "core/ExitWatchdog.h"
#include "core/Wavelet.h"
#include "core/FocusDetail.h"
#include "core/Pack.h"
#include "core/SingleInstance.h"
#include "core/StudioProfile.h"
#include "core/ThreadPool.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <unistd.h> // execv (--cli)
#include <csignal>  // kill (--crash-test kill)

#ifndef SCULPTFORGE_VERSION
#define SCULPTFORGE_VERSION "unknown" // (the build sets it: CMakeLists.txt)
#endif
#endif

#if defined(_WIN32)
// Hybrid-graphics laptops (Intel + NVIDIA / AMD): the drivers read these exports when the program loads and then run
// OpenGL on the discrete card, with no Settings > Graphics entry needed. Preferences > Performance > Graphics card
// (app/Calibration.cpp: applyCachedGpuChoice) still sets the per-app Windows preference on top of them.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

void usage() {
    std::puts(
        "Usage: sculptforge [model / splats / image file] [options]\n"
        "\n"
        "  --run \"<commands>\"     Run commands at start-up (see sculptforge-cli --list)\n"
        "  --render out.png         Render headless and exit (thumbnails, review sheets)\n"
        "  --turntable N            With --render: N frames around the model (out_000.png ...)\n"
        "  --still-samples N        With --render: Still Render, N frames added up (clean edges, soft shadows from the\n"
        "                           environment light; out.exr writes an EXR). --still-lights K, --still-shadows S, --still-dof\n"
        "                           (--still-aperture A, --still-focus F). Pair with --run \"viewport_shading mode=pbr\"\n"
        "  --size WxH               Render size (default 1024x1024)\n"
        "  --measure-idle S         Sit idle, print the frames drawn per second over S seconds, exit\n"
        "                           (SF_CONTINUOUS_REDRAW=1 draws every frame, as before 0.9.5)\n"
        "  --measure-key-nav        Tap and hold each pan / zoom key (default and rebound) in the interactive loop; exit 1 if the view stays\n"
        "  --measure-stroke S[,R]   Draw a fast scripted circle stroke for S seconds (brush radius R px),\n"
        "                           e.g. after --run \"new_sphere\"; print how far the dabs left the circle and the frame times, exit\n"
        "                           (SF_STROKE_IMMEDIATE=1 places every dab at once, as before 0.9.6)\n"
        "  --view YAW,PITCH         Camera angles in degrees (default -30,-15)\n"
        "  --zoom F                 Move the camera F times closer than the framed view (default 1)\n"
        "  --wireframe              Render with wireframe overlay\n"
        "  --facegroups             Render with face group colours\n"
        "  --hide-mesh              Render only the Gaussian splats\n"
        "  --demo NAME              Play a scripted demo (sculpt, image-to-3d, brush-lab, game-ready, splats)\n"
        "  --record out.mp4         Record the demo offscreen to a video (needs ffmpeg) and exit; with --ui-test, a small\n"
        "                           clip of every frame of the test (bug before/after clips; --fps sets the rate)\n"
        "  --demo-asset FILE        Image or model the demo opens\n"
        "  --demo-output FILE       Save the demo's result (e.g. creature.glb)\n"
        "  --fps N                  Recording frame rate (default 30)\n"
        "  --supersample N          Render recordings N times larger and downsample (sharper, allows zoom-ins)\n"
        "  --ui-test FILE.sfui      Run a UI test script headless and exit (0 = pass); settings are isolated\n"
        "  --ui-out DIR             Where UI tests save screenshots\n"
        "  --ui-record out.mp4      Also record the UI test, every frame in real time with the pointer drawn (needs ffmpeg)\n"
        "  --ui-serve [--threads N] Warm UI test server: one window, then one test per stdin line (tools/test/warm_ui.py)\n"
        "  --fullscreen             Start filling the screen (F11 toggles)\n"
        "  --reset-layout           Start with the standard layout, every panel back in the main window\n"
        "  --no-ai                  Start with every AI feature off and locked (as SF_AI=off)\n"
        "  --no-packs               Safe mode: start without any installed pack (Library > Packs)\n"
        "  --studio FILE            Start in studio mode with this studio profile (studio.json; docs/studios.md)\n"
        "  --offline                Studio mode without a profile: no outside connection at all\n"
        "  --blender                Load what the Blender add-on sent (it starts SculptForge this way)\n"
        "  --bench                  Run the performance benchmark (with GPU upload and orbit timings) and exit\n"
        "  --bench-sizes 4,16,32    Benchmark sizes in millions of triangles\n"
        "  --bench-dabs N           Dabs per benchmark stroke (default 40)\n"
        "  --bench-brushes TEXT     Only the benchmark brushes whose name contains TEXT (e.g. large)\n"
        "  --bench-no-project       Skip the project save / open (it needs twice the memory)\n"
        "  --bench-view             Benchmark only what the viewport costs (uploads, orbit)\n"
        "  --bench-dyntopo          Benchmark dynamic topology strokes (e.g. --bench-sizes 0.25,1,4)\n"
        "  --bench-dyntopo-uvs      The same on a painted Part (UVs and a texture): what keeping them costs\n"
        "  --bench-micro            Benchmark micro-displacement levels (sizes = micro triangles, e.g. 33,100,300)\n"
        "  --bench-micro-level N    Micro level for --bench-micro (default 4: 256 per base triangle)\n"
        "  --bench-out FILE         Write the benchmark report (Markdown) to FILE\n"
        "  --calibrate              Measure this computer (GPU, CPU, memory; about 2-3 s), print the hardware\n"
        "                           profile as JSON and save it (add --calibrate-quick, --calibrate-no-save)\n"
        "  --splash-shot out.png    The start-up splash as a PNG (size from --size, default 1440x810) and exit\n"
        "  --splash-selftest        Open the splash by each way the window system allows, check its picture, exit\n"
        "  --portable-selftest [V]  Say where this copy keeps its data (portable: a portable.txt or data/ folder beside\n"
        "                           the program), save V there if given, print what is saved, exit\n"
        "  --hid-probe [vid:pid]    macOS: 10 s of raw SpaceMouse input reports (shared, read only) beside what SDL sees; paste the text\n"
        "                           (vid:pid, hex like 256f:c635, limits it to one SpaceMouse; none = every one found)\n"
        "  --version                Print the version (a developer's build adds \"dev <commit>\"), exit\n"
        "  --acp-selftest           Windows: check the process code page is UTF-8 (0 = it is), exit\n"
        "  --python-selftest        Start the Python scripting runtime, run a few lines, exit (0 = it works)\n"
        "  --timelapse out.mp4      Render the opened project's history (saved beside it as .sfhist) as a\n"
        "                           turntable timelapse and exit (--size 3840x2160 for 4K, --fps N)\n"
        "  --timelapse-seconds S    Length of the timelapse (default 20)\n"
        "  --benchmark              Proof mode: a scripted stroke on 5M / 20M / 33M (and 100M when memory\n"
        "                           allows) triangle meshes through the input handlers, with a live HUD; writes a\n"
        "                           JSON result and an MP4 of the run and exits (docs/benchmark.md)\n"
        "  --benchmark standard-15m The standard scene: a 15M triangle head, Clay S/M/L, Move, Smooth and a 240 px\n"
        "                           brush (standard-33m: 33M; standard-100m: 104M, needs ~16 GB free; standard: 15M + 33M). The numbers on sculptforge.app/benchmarks\n"
        "  --benchmark standard-1b  Experimental Focus Detail: a billion micro triangle head streamed from disk\n"
        "  --benchmark core-200m    Research: a 200 million micro triangle head in memory (open, strokes, orbit)\n"
        "  --benchmark core-<N>m    The same head at N million micro triangles (core-100m, core-400m, core-800m: 805M, about 4.2 GB of\n"
        "                           memory and a 0.6 GB scene file, written once; too little of either is a message and exit 1)\n"
        "  --benchmark-file PATH    Open the project PATH, then the same strokes and orbit\n"
        "  --benchmark-pack DIR     The scene pack (the folder with pack.json, from sculptforge.app/benchmarks): its scenes\n"
        "                           from the entry level up, the standard strokes on each; add --out results.json (no video\n"
        "                           unless --benchmark-video)\n"
        "  --benchmark-script T.sfui  Play a take (a UI test script's strokes, orbits, keys and waits) in real time\n"
        "                           with the HUD; writes an MP4 and a per-frame CSV (frame ms, stroke lag) and exits.\n"
        "                           A project to open goes after it: --benchmark-script take.sfui head.sfproj\n"
        "  --focus-detail FILE      Experimental: open a Focus Detail file (.sfdetail)\n"
        "  --benchmark-sizes 5,20   Proof mode mesh sizes in millions of triangles\n"
        "  --benchmark-out FILE     Where the JSON result goes (default: sculptforge-benchmark-<time>.json here); --out is the same\n"
        "  --benchmark-video FILE   Where the MP4 goes; --benchmark-no-video records none\n"
        "  --benchmark-vsync        Keep vertical sync on (default off: frame times are not capped)\n"
        "  --benchmark-seconds S    Length of each scripted stroke (default 6)\n"
        "  --log-dir DIR            Write sculptforge.log to DIR instead of the user data folder\n"
        "  --crash-test KIND        Crash on purpose (segv, abort, throw, exit, stall or kill) to test the crash note in the log");
}

// UI tests must never read or change the user's real settings, recent files or
// autosaves: point the per-user data directories at a fresh temporary folder.
std::filesystem::path g_isolatedDir; // isolateSettings' folder, removed when the run ends well

void isolateSettings() {
    if (!g_isolatedDir.empty()) return; // (once: --run with --measure-stroke asks twice)
    std::error_code ec;
    const auto dir = std::filesystem::temp_directory_path(ec) /
                     ("sculptforge-ui-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir, ec);
    g_isolatedDir = dir;
    const std::string d = dir.string();
#if defined(_WIN32)
    _putenv_s("APPDATA", d.c_str());
    _wputenv_s(L"SF_USER_DATA_DIR", dir.c_str()); // (SDL_GetPrefPath ignores APPDATA: app/UserData.h; wide, any name)
    _putenv_s("SF_AI_LIVE_DIR", d.c_str());       // live mode's pipe (link/AiLink.h): never the user's window's
#else
    setenv("XDG_DATA_HOME", d.c_str(), 1);
    setenv("XDG_CONFIG_HOME", d.c_str(), 1);
    setenv("SF_USER_DATA_DIR", d.c_str(), 1);   // (a portable copy's data/ folder gives way to it: core/DataDir.h)
    setenv("HOST_XDG_DATA_HOME", d.c_str(), 1); // in a Flatpak, the Blender bridge folder (io/BlenderBridge.h)
    setenv("SF_AI_LIVE_DIR", d.c_str(), 1);     // live mode's socket (link/AiLink.h): never the user's window's
#if defined(__APPLE__)
    setenv("HOME", d.c_str(), 1);
#endif
#endif
    for (const char* key : {"ANTHROPIC_API_KEY", "OPENAI_API_KEY", "HF_TOKEN", "HUGGING_FACE_HUB_TOKEN", "FAL_KEY", "MESHY_API_KEY"}) {
#if defined(_WIN32)
        _putenv_s(key, "");
#else
        unsetenv(key);
#endif
    }
}

// Runs by an agent or a script (SDL_APP_ID=sculptforge-agent, as ~/Work/CLAUDE.md asks for agent windows, or a
// Claude Code shell) never touch the user's settings, log or hardware profile: a benchmark or render started there
// wrote into the user's sculptforge.log and pushed the session's log to sculptforge-previous.log.
// SF_ISOLATE=1 isolates any run, SF_ISOLATE=0 none of the automatic ones.
bool automatedRun() {
    const char* force = std::getenv("SF_ISOLATE");
    if (force && *force) return *force != '0';
    const char* appId = std::getenv("SDL_APP_ID");
    const char* claude = std::getenv("CLAUDECODE");
    return (appId && std::string(appId) == "sculptforge-agent") || (claude && *claude);
}

int finishIsolated(int code) {
    // The isolated folder (settings, the log, autosaves: a benchmark's 33M mesh is over a gigabyte) goes with a run
    // that passed; a failed one keeps it, log included, to look at.
    if (g_isolatedDir.empty()) return code;
    std::error_code ec;
    if (code == 0) {
        std::filesystem::remove_all(g_isolatedDir, ec);
        if (ec) std::fprintf(stderr, "sculptforge: couldn't remove the test folder %s: %s\n", g_isolatedDir.string().c_str(), ec.message().c_str());
    } else {
        std::fprintf(stderr, "sculptforge: exit %d, test folder kept for a look: %s\n", code, g_isolatedDir.string().c_str());
    }
    return code;
}

} // namespace

// --crash-test: crash the way real bugs do, after the log has started.
[[noreturn]] static void crashOnPurpose(const std::string& kind) {
    sf::crashlog::quietSystemCrashDialog();
    sf::crashlog::action("crash_test " + kind);
    if (kind == "abort") std::abort();
    if (kind == "exit") std::exit(3); // a library quitting on its own: the log says it left through exit()
    if (kind == "stall") { // the frame loop stops turning (SF_STALL_SECONDS=1): the log says STALL, with the main thread's stack
        sf::crashlog::beat();
        std::this_thread::sleep_for(std::chrono::milliseconds(3500));
        std::abort();
    }
    if (kind == "throw") throw std::runtime_error("crash test");
#ifndef _WIN32
    if (kind == "kill") { // a plain kill, as another process sends one (si_code 0)
        ::kill(::getpid(), SIGABRT);
        std::this_thread::sleep_for(std::chrono::seconds(2)); // (another thread may take the signal)
    }
#endif
    volatile int* nowhere = nullptr;
    *nowhere = 1;
    std::abort();
}

static bool g_uiServe = false; // --ui-serve: runMain runs once per script in one process

// --portable-selftest [VALUE]: the data folder this run uses (tests/portable_data.cmake starts the real program from a
// folder with spaces, moves the folder and starts it again), a value kept in it across runs.
static int portableSelfTest(const char* value) {
    const sf::DataLocation& loc = sf::dataLocation();
    const std::string dir = sf::userDataDir();
    if (dir.empty()) {
        std::fprintf(stderr, "portable-selftest: no data folder\n");
        return 1;
    }
    const std::filesystem::path file = std::filesystem::path(std::u8string(dir.begin(), dir.end())) / "portable-selftest.txt";
    if (value && *value) std::ofstream(file, std::ios::binary | std::ios::trunc) << value;
    std::ifstream in(file, std::ios::binary);
    const std::string kept((std::istreambuf_iterator<char>(in)), {});
    char report[2048];
    std::snprintf(report, sizeof report, "portable=%d\nread-only=%d\ndata=%s\nvalue=%s\n", loc.portable ? 1 : 0, loc.readOnly ? 1 : 0, dir.c_str(),
                  kept.c_str());
    // SF_SELFTEST_OUT names a file for the same report: the Windows program has no console (GUI subsystem), and a test
    // that read its stdout through two process launches saw it empty now and then (retro 104).
    if (const char* out = std::getenv("SF_SELFTEST_OUT"); out && *out) {
        std::ofstream f(std::filesystem::path(std::u8string(out, out + std::strlen(out))), std::ios::binary | std::ios::trunc);
        f << report;
    }
    std::fputs(report, stdout);
    std::fflush(stdout);
    return 0;
}

// A portable copy (a portable.txt or data/ folder beside the program: core/DataDir.h) on a computer that has SculptForge
// settings of its own: once, before anything reads or writes its data folder, ask whether to copy them in. A copy,
// never a move, and nothing is written to the computer's own folder. Windowed runs only (the dialog stays out of tests,
// renders and agents); the answer, either way, is remembered in data/.import-offered.
static void offerPortableImport() {
    if (!sf::importAvailable()) return;
    const int answer = sf::dialogs::choose(
        "SculptForge (portable)",
        "This is a portable copy: its settings, brushes and layouts stay in the data folder next to the program.\n\n"
        "SculptForge found settings on this computer. Copy them into the portable copy? Your installed copy is not changed.",
        "Import my settings and brushes", "Start fresh", nullptr);
    if (answer < 0) return; // (no dialog could be shown: ask again on a run that can)
    if (answer == 1) {
        std::string summary, error;
        if (sf::importInstalledData(summary, error)) std::fprintf(stderr, "sculptforge: %s\n", summary.c_str());
        else std::fprintf(stderr, "sculptforge: import failed: %s\n", error.c_str());
    }
    sf::markImportOffered();
}

// A second launch: SculptForge is open already, so this copy hands over (the file to open, if one was given) and quits
// instead of starting a second window that would offer to Restore the first one's autosave (core/SingleInstance.h).
// The running copy answers within a fraction of a second; one that doesn't in a few seconds is stuck, and said so.
#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall AllowSetForegroundWindow(unsigned long processId); // user32 (windows.h stays out of main)
#endif
static int handOverToRunningCopy(const std::string& openPath) {
#if defined(_WIN32)
    AllowSetForegroundWindow(0xFFFFFFFFul); // ASFW_ANY (the running copy may bring its window to the front for this launch)
#endif
    const std::string dir = sf::userDataDir();
    if (sf::single_instance::sendRequest(dir, openPath)) {
        for (int waited = 0; waited < 100; ++waited) { // 100 x 50 ms
            if (!sf::single_instance::requestPending(dir)) return 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::string ignored;
        sf::single_instance::takeRequest(dir, ignored); // (not left for a copy that starts later)
    }
    sf::dialogs::message(SDL_MESSAGEBOX_WARNING, "SculptForge",
                         "SculptForge is already open but is not answering.\n\nGive it a moment, or close it (Task Manager / Activity "
                         "Monitor / kill) and start it again.", nullptr);
    return 1;
}

// One run of the app: the whole of main, also each script of the warm UI test server (--ui-serve, UiServe.cpp).
static int runMain(int argc, char** argv) {
    sf::AppOptions options;
    std::string logDir, crashTest;
    bool sizeGiven = false;
    sf::BenchCommandLine bench;
    bool optimistic = false; // --bench-optimistic (research, docs/design/core-200m.md N1)
    sf::OptimisticBenchOptions optimisticOptions;
    bool calibrate = false, calibrateQuick = false, calibrateSave = true;
    std::string studioProfile;
    bool offline = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        if (sf::parseBenchArg(argc, argv, i, bench)) continue;
        if (sf::parseOptimisticBenchArg(argc, argv, i, optimistic, optimisticOptions)) continue;
        if (std::string(argv[i]) == "--bench-wavelet") { // research (docs/design/core-200m.md N2), CPU only
            const std::string out = i + 1 < argc && argv[i + 1][0] != '-' ? argv[++i] : std::string();
            return sf::runWaveletBench(out);
        }
        if (a == "--calibrate") calibrate = true;
        else if (a == "--calibrate-quick") calibrate = calibrateQuick = true;
        else if (a == "--calibrate-no-save") calibrateSave = false;
        else if (a == "--run") options.script += next() + "\n";
        else if (a == "--render") options.renderPath = next();
        else if (a == "--turntable") options.turntable = std::atoi(next().c_str());
        else if (a == "--still-samples") options.stillSamples = std::atoi(next().c_str());
        else if (a == "--still-lights") options.stillLights = std::atoi(next().c_str());
        else if (a == "--still-shadows") options.stillShadows = float(std::atof(next().c_str()));
        else if (a == "--still-dof") options.stillDof = true;
        else if (a == "--still-aperture") options.stillAperture = float(std::atof(next().c_str()));
        else if (a == "--still-focus") options.stillFocus = float(std::atof(next().c_str()));
        else if (a == "--size") sizeGiven = std::sscanf(next().c_str(), "%dx%d", &options.width, &options.height) == 2;
        else if (a == "--view") std::sscanf(next().c_str(), "%f,%f", &options.yawDegrees, &options.pitchDegrees);
        else if (a == "--zoom") options.zoom = std::max(0.05f, float(std::atof(next().c_str())));
        else if (a == "--wireframe") options.wireframe = true;
        else if (a == "--facegroups") options.facegroups = true;
        else if (a == "--hide-mesh") options.hideMesh = true;
        else if (a == "--demo") options.demo = next();
        else if (a == "--record") options.recordPath = next();
        else if (a == "--demo-asset") options.demoAsset = next();
        else if (a == "--demo-output") options.demoOutput = next();
        else if (a == "--fps") options.fps = std::atoi(next().c_str());
        else if (a == "--supersample") options.supersample = std::clamp(std::atoi(next().c_str()), 1, 4);
        else if (a == "--ui-test") options.uiTest = next();
        else if (a == "--fullscreen") options.fullscreen = true;
        else if (a == "--reset-layout") options.resetLayout = true; // the way out of a layout that cannot be used
        else if (a == "--no-ai") sf::ai::setAiForcedOff(true); // as SF_AI=off (ai/AiPolicy.h)
        else if (a == "--no-packs") sf::setPacksSafeMode(true); // safe mode: no installed pack is loaded
        else if (a == "--studio") studioProfile = next();             // core/StudioProfile.h
        else if (a == "--offline") offline = true;
        else if (a == "--blender") options.blender = true;
        else if (a == "--ui-out") options.uiOutDir = next();
        else if (a == "--ui-record") options.uiRecordPath = next();
        else if (a == "--log-dir") logDir = next();
        else if (a == "--crash-test") crashTest = next();
        else if (a == "--measure-idle") options.measureIdle = std::max(0.5f, float(std::atof(next().c_str())));
        else if (a == "--measure-key-nav") options.measureKeyNav = true;
        else if (a == "--measure-stroke") {
            const std::string v = next(); // S or S,RADIUS
            options.measureStroke = std::max(0.5f, float(std::atof(v.c_str())));
            if (const size_t comma = v.find(','); comma != std::string::npos)
                options.measureStrokeRadius = float(std::atof(v.c_str() + comma + 1));
        }
        else if (a == "--splash-shot") options.splashShotPath = next();
        else if (a == "--hid-probe") return sf::runHidProbe(i + 1 < argc && argv[i + 1][0] != '-' ? argv[i + 1] : "");
        else if (a == "--portable-selftest") return portableSelfTest(i + 1 < argc ? argv[i + 1] : nullptr);
        else if (a == "--splash-selftest") return sf::splash::selfTest(); // (SDL_VIDEO_DRIVER=dummy in the test run)
        else if (a == "--version") { std::printf("SculptForge %s\n", sf::shownVersion(SCULPTFORGE_VERSION, SCULPTFORGE_PRERELEASE, sf::devCommit()).text().c_str()); return 0; }
        else if (a == "--acp-selftest") return sf::utf8CodePageSelfTest(); // (core/Utf8Path.h: Windows' manifest code page)
        else if (a == "--python-selftest") return sf::pythonSelfTest(); // (app/Python.h: the shipped Python starts)
        else if (a == "--timelapse") options.timelapsePath = next();
        else if (a == "--timelapse-seconds") options.timelapseSeconds = std::max(2.0f, float(std::atof(next().c_str())));
        else if (a == "--benchmark") {
            options.benchmark = true;
            // An optional scene name: sculptforge --benchmark standard-15m
            if (i + 1 < argc && (std::string(argv[i + 1]).rfind("standard", 0) == 0 || std::string(argv[i + 1]).rfind("core-", 0) == 0)) {
                options.benchmarkScene = argv[++i];
                if (options.benchmarkScene != "standard" && options.benchmarkScene != "standard-15m" &&
                    options.benchmarkScene != "standard-33m" && options.benchmarkScene != "standard-100m" && options.benchmarkScene != "standard-1b" &&
                    sf::coreSceneMillions(options.benchmarkScene) == 0) {
                    std::fprintf(stderr, "Unknown benchmark scene %s (standard-15m, standard-33m, standard-100m, standard, standard-1b, core-100m, core-200m, core-400m, core-800m or core-<N>m)\n", argv[i]);
                    return 1;
                }
            }
        }
        else if (a == "--focus-detail") options.openPath = next(); // a .sfdetail file (prototype)
        else if (a == "--benchmark-file") { // a project from disk, the scoreboard's strokes (docs/design/perf-scoreboard.md)
            options.benchmark = true;
            options.benchmarkScene = "file:" + next();
        }
        else if (a == "--benchmark-pack") { // the downloadable scene pack (docs/benchmark.md "The scene pack")
            options.benchmark = true;
            options.benchmarkScene = "pack:" + next();
        }
        else if (a == "--benchmark-script") { // a take in real time (BenchTake.cpp)
            options.benchmark = true;
            options.benchmarkScript = next();
        }
        else if (a == "--benchmark-sizes") options.benchmarkSizes = next();
        else if (a == "--benchmark-out" || a == "--out") options.benchmarkOut = next();
        else if (a == "--benchmark-video") options.benchmarkVideo = next();
        else if (a == "--benchmark-no-video") options.benchmarkNoVideo = true;
        else if (a == "--benchmark-vsync") options.benchmarkVsync = true;
        else if (a == "--benchmark-seconds") options.benchmarkStrokeSeconds = std::max(1.0f, float(std::atof(next().c_str())));
        else if (a == "-h" || a == "--help") {
            usage();
            return 0;
        } else if (!a.empty() && a[0] != '-') options.openPath = a;
        else {
            std::fprintf(stderr, "Unknown option %s\n", a.c_str());
            usage();
            return 1;
        }
    }
    if (!options.splashShotPath.empty()) { // the start-up splash as a picture, to check it by eye
        std::string error;
        if (!sf::splash::writeShot(options.splashShotPath, sizeGiven ? options.width : 1440, sizeGiven ? options.height : 810,
                                   sf::App::splashVersionLine(), error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        return 0;
    }
    g_isolatedDir.clear(); // (the warm server's last script's folder)
    if (automatedRun()) isolateSettings();
    if (bench.run) return finishIsolated(sf::runAppBenchmark(bench));
    if (optimistic) return finishIsolated(sf::runOptimisticBench(optimisticOptions));
    if (calibrate) return finishIsolated(sf::runCalibrateCommandLine(calibrateQuick, calibrateSave));
    if (!options.uiTest.empty()) {
        if (!sizeGiven) options.width = 1600, options.height = 960;
        if (!options.recordPath.empty() && options.uiRecordPath.empty()) { // --ui-test x.sfui --record out.mp4: a bug clip
            options.uiRecordPath = std::move(options.recordPath);
            options.recordPath.clear();
            options.uiRecordClip = true;
        }
        isolateSettings();
        // "# prefs: {...}" in the script: the settings the test starts from, written only into the isolated profile
        // (core/UiTestSeed.h refuses anything else, so a script can never touch a real user's settings).
        if (const std::string why = sf::uitest::seedPrefs(options.uiTest, g_isolatedDir.string(), sf::userDataDir(), std::getenv("SF_ISOLATE"),
                                                           SCULPTFORGE_VERSION);
            !why.empty() && why != "none")
            std::fprintf(stderr, "ui-test: '# prefs:' %s\n", why.c_str());
        // What's New shows a fixed release's cards in every UI test, so a new release's notes can't break one (0.16.20's stage).
        // A script names another with "env SF_WHATS_NEW_VERSION 0.13.8", or this build's own with "current" (whats_new_fresh.sfui).
        if (!std::getenv("SF_WHATS_NEW_VERSION")) {
#if defined(_WIN32)
            _putenv_s("SF_WHATS_NEW_VERSION", "0.12.0");
#else
            setenv("SF_WHATS_NEW_VERSION", "0.12.0", 1);
#endif
        }
    }
    // The floor tier's threads before a scene below is written on the pool (the first standard-1b run of an install
    // wrote its asset on every core, and then sculpted on all 12 of the PC's threads: 2x the later runs, on 4).
    if (sf::App::usesProfileThreads(options)) sf::applyFloorThreadCount();
    if (options.benchmarkScene == "standard-1b") { // the asset first (written once, a few seconds), before any window
        std::string error;
        if (sf::focusStandard1bPath(error, [](const std::string& s) { std::fprintf(stderr, "%s\n", s.c_str()); }).empty()) {
            std::fprintf(stderr, "standard-1b: %s\n", error.c_str());
            return 1;
        }
    }
    if (options.benchmarkScene.rfind("pack:", 0) == 0) { // the pack first: a missing or damaged one is a message, not a window
        sf::BenchPack pack;
        std::string error;
        if (!sf::loadBenchPack(options.benchmarkScene.substr(5), pack, error)) {
            std::fprintf(stderr, "--benchmark-pack: %s\n", error.c_str());
            return 1;
        }
    }
    if (const int millions = sf::coreSceneMillions(options.benchmarkScene)) { // research: micro triangles in memory, the project written once
        std::string error;
        if (sf::core200mScenePath(error, [](const std::string& s) { std::fprintf(stderr, "%s\n", s.c_str()); }, millions).empty()) {
            std::fprintf(stderr, "%s\n", error.c_str()); // (it names the scene itself: too little memory or disk is a message, not a crash)
            return 1;
        }
    }
    if (options.benchmark && !sizeGiven) options.width = 1920, options.height = 1080;
    if (options.benchmark || !options.timelapsePath.empty()) isolateSettings(); // the user's settings and files untouched
    if (!options.timelapsePath.empty() && !sizeGiven) options.width = 1920, options.height = 1080;
    if (options.measureIdle > 0.0f || options.measureStroke > 0.0f || options.measureKeyNav) isolateSettings(); // a fresh start, no restore prompt, the user's files untouched
    if (!options.recordPath.empty() && options.supersample > 1) { // the app renders large; the video keeps --size
        options.width *= options.supersample;
        options.height *= options.supersample;
    }
    const bool windowedStart = options.renderPath.empty() && options.recordPath.empty() && options.uiTest.empty() &&
                               options.timelapsePath.empty() && !options.benchmark && options.demo.empty() && crashTest.empty() &&
                               !automatedRun();
    // One copy per data folder (isolated runs have their own folder): a second launch hands over to the first.
    // The restart of an in-app update is the exception: the old version holds the lock while it waits for this one to say it
    // is up, so handing over would end this start at once and the old version would roll the update back. This copy starts
    // without the lock and takes it when the old one has gone (App::pollInstanceRequest; nothing is saved until then).
    if (windowedStart && !sf::single_instance::acquire(sf::userDataDir())) {
        if (!sf::App::isUpdateRestartLaunch()) return handOverToRunningCopy(options.openPath);
        options.lockLater = true;
    }
    if (windowedStart) offerPortableImport();
    sf::crashlog::start(logDir); // after isolateSettings: a UI test logs into its own folder
    { // studio mode: the network policy, brush shares and packs (after isolateSettings: tests install into their folder)
        const char* base = SDL_GetBasePath();
        const sf::StudioStart& studio = sf::startStudioMode(base ? base : "", studioProfile, offline);
        sf::ai::setStudioAiAllowed(studio.profile.ai);
        for (const std::string& m : studio.messages) SDL_Log("%s", m.c_str());
        if (studio.active) SDL_Log("Studio mode%s: no outside connections", studio.profile.name.empty() ? "" : (" (" + studio.profile.name + ")").c_str());
    }
    if (!crashTest.empty()) crashOnPurpose(crashTest);
    // The saved thread count before the App exists: its Document builds the built-in stamps on the shared pool, which
    // takes its size at first use (#184: a count set after that stayed at 16 on a 48-thread machine).
    if (sf::App::usesProfileThreads(options)) sf::applyCachedThreadCount();
    options.throwawayProfile = !g_isolatedDir.empty();
    auto app = std::make_unique<sf::App>();
    if (!app->init(options)) {
        // A double-clicked app that can't start says why (#109: on a laptop it just vanished, not even in the
        // Task Manager). Tests, renders and benchmarks keep failing quietly with their log.
        const bool interactive = options.renderPath.empty() && options.recordPath.empty() && options.uiTest.empty() &&
                                 options.timelapsePath.empty() && !options.benchmark && options.demo.empty() &&
                                 !automatedRun();
        app->closeSplash(); // (the message must not sit behind it)
        if (interactive) {
#ifdef __ANDROID__ // (the driver comes with the system there: nobody can update it alone)
            const char* const help = "SculptForge needs OpenGL ES 3.2. A system update of this device may bring it; without one, SculptForge "
                                     "can't run here. Your projects are not touched.";
#elif defined(SF_IOS)
            const char* const help = "Restart the iPad and try again. If this stays, install the newest iPadOS.";
#else
            const char* const help = "Updating the graphics driver (from the PC or GPU maker) usually fixes this.";
#endif
            std::string text = "SculptForge could not start.\n\n" +
                               (app->startError().empty() ? std::string("See the log for details.") : app->startError()) + "\n\n" + help;
            if (!sf::crashlog::path().empty()) text += "\n\nLog: " + sf::crashlog::path();
            sf::dialogs::message(SDL_MESSAGEBOX_ERROR, "SculptForge", text.c_str(), nullptr);
        }
        app->shutdown();
        sf::crashlog::stop();
        return 1;
    }
    SDL_Log("Threads: pool of %d (hardware %u)", sf::ThreadPool::shared().threads(), std::thread::hardware_concurrency()); // (bug reports: #184)
    const auto runStart = std::chrono::steady_clock::now();
    int code = app->run();
    const auto runEnd = std::chrono::steady_clock::now();
    // Quitting always ends the process, even if a driver or thread stalls the teardown or the exit (core/ExitWatchdog.h).
    // --ui-serve runs the next script in this process: never there.
    if (!g_uiServe) sf::armExitWatchdog(app->solverStuck() ? 3000 : 15000, code); // (a dab that never ends holds the teardown)
    app->shutdown();
    const size_t stuck = app->networkWorkersLeft();
    app.reset();
    if (std::getenv("SF_STARTUP_TIMES"))
        std::fprintf(stderr, "run %.1f ms, shutdown %.1f ms\n", std::chrono::duration<double, std::milli>(runEnd - runStart).count(),
                     std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - runEnd).count());
    sf::crashlog::stop();
    if (stuck) { // a network request that didn't stop: no exit cleanup under it (static destructors, TLS's atexit)
        const int result = finishIsolated(code);
        std::fflush(nullptr);
        std::_Exit(result);
    }
    return finishIsolated(code);
}

#if !defined(_WIN32) && !defined(SF_IOS) // (no other programs on the iPad)
// --cli ARGS...: runs sculptforge-cli beside this program with ARGS. An AppImage has one entry point, so this is how an
// MCP client starts its server ("SculptForge.AppImage --cli --mcp", Help > Connect an AI tool). Only our own program.
static int execCli(int argc, char** argv) {
    const char* base = SDL_GetBasePath();
    const std::string cli = std::string(base ? base : "") + "sculptforge-cli";
    std::vector<char*> args{const_cast<char*>(cli.c_str())};
    for (int i = 2; i < argc; ++i) args.push_back(argv[i]);
    args.push_back(nullptr);
    execv(cli.c_str(), args.data());
    std::fprintf(stderr, "sculptforge: couldn't start %s\n", cli.c_str());
    return 127;
}
#endif

#ifdef __ANDROID__
// Android: no HOME or XDG folders, and the working directory is "/". The app's own storage stands in for them, so
// settings, the log, autosaves and the brush library land where the desktop code already looks (app/UserData.h).
static void androidEnvironment() {
    const std::string internal = SDL_GetAndroidInternalStoragePath() ? SDL_GetAndroidInternalStoragePath() : "";
    if (internal.empty()) return;
    setenv("HOME", internal.c_str(), 1);
    setenv("XDG_DATA_HOME", (internal + "/share").c_str(), 1);
    setenv("XDG_CONFIG_HOME", (internal + "/config").c_str(), 1);
    if (const char* cache = SDL_GetAndroidCachePath()) setenv("TMPDIR", cache, 1);
    std::error_code ec;
    std::filesystem::current_path(sf::dialogs::androidProjectsDir(), ec);
}
#endif

#ifdef SF_IOS
// iPad: HOME is the app's container already (settings, the log and autosaves go to its Library, as on a Mac); a project
// saved or opened by a bare name lands in Documents, which the Files app shows.
static void iosEnvironment() {
    std::error_code ec;
    std::filesystem::current_path(sf::dialogs::iosDocumentsDir(), ec);
}
#endif

int main(int argc, char** argv) {
    sf::driverenv::applyBeforeGl(); // before any OpenGL context (Mesa over D3D12: core/DriverEnv.h)
#ifdef __ANDROID__
    androidEnvironment();
#endif
#ifdef SF_IOS
    iosEnvironment();
#endif
#if !defined(_WIN32) && !defined(SF_IOS)
    if (argc >= 2 && std::string(argv[1]) == "--cli") return execCli(argc, argv);
#endif
    if (argc >= 2 && std::string(argv[1]) == "--ui-serve") {
        g_uiServe = true;
        return sf::runUiServer(argc - 1, argv + 1, runMain);
    }
    return runMain(argc, argv);
}
