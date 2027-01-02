// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include <csignal>
#include "core/MemoryGuard.h"
#include "core/FrameSpans.h"
#include "core/Units.h"
#include "app/MacCtrlClick.h"
#include "core/CutterPresets.h"
#include "core/FaceGroups.h"
#include "core/DataDir.h"
#include "core/DriverEnv.h"
#include "core/ExitWatchdog.h"
#include "core/LoadedValues.h"
#include "app/FlyNav.h"
#include "app/App.h"
#include "app/DabPick.h"
#include "app/SoftKeyboard.h"
#include "ai/Http.h"
#include "app/PopupLog.h"
#include "app/Python.h"
#include "app/BooleanPreview.h"
#include "app/NativeDialog.h"
#include "core/FocusDetail.h"
#include "app/Pickers.h"
#include "app/BrandMark.h"
#include "io/BridgeProtocol.h"
#include "core/ThreadPool.h"
#include "core/LayerStack.h"
#include "core/HardwareProfile.h"
#include "app/SpaceCamera.h"
#include "app/IconsUsed.h"
#include "app/UiScale.h"
#include "app/AirStroke.h"
#include "app/I18n.h"
#include "app/StartupSplash.h"
#include "app/WindowVisibility.h"
#include "app/StartupSplashWindow.h"
#include "app/AsyncStroke.h"
#include "app/Calibration.h"
#include "app/CrashLog.h"
#include "core/PerfTrace.h"

#include "ai/AiCommands.h"
#include "ai/Oidc.h"
#include "ai/VideoEncoder.h"
#include "ai/Secrets.h"
#include "core/AuditLog.h"
#include "core/Keychain.h"
#include "core/ManagedPolicy.h"
#include "ai/Hyper3D.h"
#include "ai/SpaceHealth.h"
#include "ai/Tripo.h"
#include "ai/Providers.h"
#include "app/Demo.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/ItemNotes.h"
#include "app/ValueReset.h"
#include "core/BuildStamp.h"
#include "app/Ui.h"
#include "app/UserGlyphs.h"
#include "app/MacAppMenu.h"
#include "app/StartupTimes.h"
#include "app/UiServe.h"
#include "app/UserData.h"

#include <IconsLucide.h>

#include <imgui_internal.h>
#include <fstream>
#include "ai/Generator3D.h"
#include "core/Micro.h"
#include "core/VertexPaint.h"
#include "core/EnginePresets.h"
#include "link/UnrealLink.h"
#include "core/BrushLibrary.h"
#include "core/Benchmark.h"
#include "core/Decimate.h"
#include "io/ObjIO.h"
#include "core/ImageTo3D.h"
#include "core/Project.h"
#include "core/Script.h"
#include "core/TierConfig.h"
#include "core/Tube.h"
#include "io/BlenderBridge.h"
#include "render/GL.h"
#include "render/MicroFocus.h"
#include "render/StillImage.h"
#include "core/Utf8Path.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <algorithm>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>
#include <utility>

namespace sf {

namespace assets {
extern const unsigned char fontRegular[];
extern const unsigned long long fontRegular_size;
extern const unsigned char fontLucide[];
extern const unsigned long long fontLucide_size;
extern const unsigned char fontSemiBold[];
extern const unsigned long long fontSemiBold_size;
extern const unsigned char fontMono[];
extern const unsigned long long fontMono_size;
extern const unsigned char fontMonoBold[];
extern const unsigned long long fontMonoBold_size;
extern const unsigned char fontCjk[];
extern const unsigned long long fontCjk_size;
extern const unsigned char fontCjkSc[];
extern const unsigned long long fontCjkSc_size;
extern const unsigned char fontCjkJp[];
extern const unsigned long long fontCjkJp_size;
extern const unsigned char fontCjkKo[];
extern const unsigned long long fontCjkKo_size;
extern const unsigned char appIcon[];
extern const unsigned long long appIcon_size;
extern const unsigned char appIconSmall[];
extern const unsigned long long appIconSmall_size;
} // namespace assets

namespace {

const SDL_DialogFileFilter kObjFilters[] = {{"Wavefront OBJ", "obj"}, {"All files", "*"}};
const SDL_DialogFileFilter kGlbFilters[] = {{"glTF binary", "glb"}, {"All files", "*"}};
const SDL_DialogFileFilter kBrushFilters[] = {{"SculptForge brush", "sfbrush"}, {"All files", "*"}};
const SDL_DialogFileFilter kModelFilters[] = {{"Projects, models and splats", "sfproj;sfdetail;obj;fbx;glb;gltf;ply;stl;" SF_BRIDGE_MESH_EXTS ";splat;usda;usd;usdz"}, {"All files", "*"}};
const SDL_DialogFileFilter kFbxFilters[] = {{"FBX", "fbx"}, {"All files", "*"}};
const SDL_DialogFileFilter kUsdFilters[] = {{"USDZ package", "usdz"}, {"USD text", "usda"}};
const SDL_DialogFileFilter kSplatFilters[] = {{"Gaussian splats (PLY)", "ply"}, {"glTF splats", "glb"}, {"OpenUSD", "usda;usdz"}};
const SDL_DialogFileFilter kImageFilters[] = {{"Images", "png;jpg;jpeg;bmp;tga;psd;gif"}, {"All files", "*"}};
const SDL_DialogFileFilter kWorkflowFilters[] = {{"ComfyUI API workflow", "json"}, {"All files", "*"}};

const char* kExamplePrompts[] = {
    "Sharp wrinkles that fade out at the ends",
    "Overlapping dragon scales",
    "Weathered, chipped stone edges",
    "Dry cracked mud",
    "Soft clay built up like a thumb smear",
};

bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; }

} // namespace

App::App() = default;
App::~App() {
    lifecycleWatchStart(false); // (an init that failed half-way: no shutdown)
    dialogs::setSaveNamer(nullptr, nullptr);
}

bool App::usesProfileThreads(const AppOptions& options) {
    const bool recording = !options.recordPath.empty() || !options.uiTest.empty();
    const bool headless = !options.renderPath.empty() || recording || !options.timelapsePath.empty();
    return !headless && options.demo.empty();
}

bool App::init(const AppOptions& options) {
    ui::CapturePristine(this, sizeof(App)); // (what the members hold before anything is loaded: Reset to default, ValueReset.h)
    options_ = options;
    instanceLockWaiting_ = options.lockLater;
    instanceLockSince_ = double(SDL_GetTicksNS()) * 1e-9;
    ai::resumeHttp(); // (--ui-serve: the previous script's app cancelled its requests when it quit)
    ai::setTestOffline(!options.uiTest.empty()); // UI tests use no network: only this machine's stand-ins answer
    startedAt_ = std::chrono::steady_clock::now();
    const bool recording = !options.recordPath.empty() || !options.uiTest.empty();
    const bool headless = !options.renderPath.empty() || recording || !options.timelapsePath.empty();
    // UI tests run in a hidden window that never has focus; SDL drops joystick input without focus otherwise, and
    // the scripted SpaceMouse is a virtual joystick (UiTest.cpp).
    if (!options.uiTest.empty()) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    // The pen tip's mouse events come from the app, not SDL (App::penMouseEvents, #95), and no touch events either:
    // SDL's touch made from the pen counted as a finger, and a finger beside it as a two-finger gesture that ended
    // the stroke (pen displays with touch).
    SDL_SetHint(SDL_HINT_PEN_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_PEN_TOUCH_EVENTS, "0");
#if defined(__APPLE__) && !defined(SF_IOS) && SDL_VERSION_ATLEAST(3, 4, 0)
    // A macOS trackpad's pinch comes as SDL's pinch events: its fingers' spread never zooms as well, not even before the
    // first pinch event (the fingers move before the system calls it a pinch: the first pinch zoomed twice).
    touchNativePinch_ = SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 0);
#endif
    // Full screen on one monitor stays up when the pointer clicks on another (Windows multi-monitor, Discord).
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    // The graphics card chosen in Preferences > Performance, before the GL context (a failed start falls back).
    std::string gpuNotice;
    if (!headless && options.demo.empty() && !sharedWindow_) gpuNotice = applyCachedGpuChoice();
    if (sharedWindow_) syncSdlEnvironment(); // (what SDL_Init would have read)
    else if (startup::reached("SDL video"); !SDL_Init(SDL_INIT_VIDEO)) { // (named before it starts)
        startError_ = std::string("The window system did not start: ") + SDL_GetError();
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    startup::reached("splash, menu");
    // The start-up splash (StartupSplash.h): the main window starts hidden, and shows after its first frame. Never for
    // tests, renders, recordings, benchmarks or a window system that draws nowhere (SDL_VIDEO_DRIVER=offscreen).
    {
        splash::Setting setting;
        setting.interactive = !headless && options.demo.empty() && !sharedWindow_ && !options.benchmark &&
                              options.benchmarkScript.empty() && options.measureIdle <= 0.0f && options.measureStroke <= 0.0f && !options.measureKeyNav;
        const char* off = std::getenv("SF_STARTUP_SPLASH"); // SF_STARTUP_SPLASH=0: not this run (comparisons, bug reports)
        if (off && *off == '0' && !splash::forcedFromEnv(std::getenv("SF_SPLASH"))) setting.interactive = false;
        const char* driver = SDL_GetCurrentVideoDriver();
        setting.videoDriver = driver ? driver : "";
        if (setting.interactive && !setting.videoDriver.empty()) { // (ui.json is read in full later: this is only the two settings)
            if (const std::string dir = userDataDir(); !dir.empty()) {
                std::ifstream in(std::filesystem::path(std::u8string(dir.begin(), dir.end())) / "ui.json", std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(in)), {});
                setting.preference = splash::preferenceFromUiJson(text);
                setLanguage(languageFromCode(splash::languageFromUiJson(text))); // (for the version line; applyLook sets it again)
            }
        }
        splashForced_ = splash::forcedFromEnv(std::getenv("SF_SPLASH")); // SF_SPLASH=1: to see it (StartupSplash.h)
        if (splashForced_) setting.preference = true;
        splashEnabled_ = splash::enabled(setting);
    }
    if (!headless) macmenu::install(); // SculptForge > Preferences... in the macOS app menu (#111)
    // Joysticks for a 3Dconnexion SpaceMouse (SpaceMouse.cpp). Not fatal: the app works without them.
    if (!headless || !options.uiTest.empty()) {
        startup::reached("joysticks");
        if (SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            startup::reached("SpaceMouse");
            spaceMouseScan();
        } else SDL_Log("SDL joystick init failed (no SpaceMouse): %s", SDL_GetError());
        // Game controllers for their buttons (Controller.cpp); also not fatal.
        startup::reached("gamepads");
        if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) controllerScan();
        else SDL_Log("SDL gamepad init failed (no controller buttons): %s", SDL_GetError());
    }

    startup::reached("window");
    glWindowAttributes();

    const SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                  ((headless || splashEnabled_) ? SDL_WINDOW_HIDDEN : 0) |
                                  (options.fullscreen && !headless ? SDL_WINDOW_FULLSCREEN : 0)
#ifdef SF_IOS
                                  | SDL_WINDOW_FULLSCREEN // (the iPad: the whole screen, no status bar)
#endif
        ;
    const bool sized = recording || options.benchmark; // proof mode: --size (1920x1080 by default)
    rememberWindow_ = !sized && !headless && options.demo.empty() && !options.fullscreen;
    const WindowState saved = rememberWindow_ ? loadWindowState() : WindowState{};
    const int winW = sized ? options.width : saved.w, winH = sized ? options.height : saved.h;
    if (sharedWindow_) { // --ui-serve: the server's window, at this script's size
        window_ = sharedWindow_;
        SDL_SetWindowSize(window_, winW, winH);
        SDL_SyncWindow(window_);
    } else
        window_ = SDL_CreateWindow("SculptForge", winW, winH, flags);
    if (!window_) {
        startError_ = std::string("The OpenGL 3.3 window could not be made: ") + SDL_GetError();
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    mainWindowHidden_ = splashEnabled_;
    wintab_.open(window_); // Windows: pressure from a tablet driver without Windows Ink (Wintab.h)
    // Focused from the start when the window system says so: the FOCUS_GAINED event can come before the loop runs.
    windowFocused_ = (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (rememberWindow_) { // #35: where and how big it was last time, inside the screen (#105)
        fitWindowToDisplay(saved);
        if (restoresFullscreen(saved.fullscreen)) SDL_SetWindowFullscreen(window_, true);
        // #41, #85: on macOS full screen is a Space of its own; entered at start-up (before the first frame, or right
        // after it) the menu bar and traffic lights couldn't be revealed. A window that was full screen comes back
        // filling the screen as a maximised window instead (the green button, or F11, takes it full screen again).
        else if (saved.maximized || saved.fullscreen) SDL_MaximizeWindow(window_);
    }
    {
        // The cube app icon, with its small cut as the alternate for small task bar and title bar icons.
        Image icon, small;
        std::string iconErr;
        if (Image::decode(assets::appIcon, size_t(assets::appIcon_size), icon, iconErr)) {
            if (SDL_Surface* surface = SDL_CreateSurfaceFrom(icon.width, icon.height, SDL_PIXELFORMAT_RGBA32, icon.rgba.data(),
                                                             icon.width * 4)) {
                SDL_Surface* alt = Image::decode(assets::appIconSmall, size_t(assets::appIconSmall_size), small, iconErr)
                                       ? SDL_CreateSurfaceFrom(small.width, small.height, SDL_PIXELFORMAT_RGBA32,
                                                               small.rgba.data(), small.width * 4)
                                       : nullptr;
                if (alt) SDL_AddSurfaceAlternateImage(surface, alt);
                SDL_SetWindowIcon(window_, surface);
                if (alt) SDL_DestroySurface(alt);
                SDL_DestroySurface(surface);
            }
        }
    }
    startup::reached("GL context");
    glContext_ = sharedContext_ ? sharedContext_ : SDL_GL_CreateContext(window_);
    if (!glContext_) {
#if defined(SF_IOS)
        startError_ = std::string("OpenGL ES 3.0 is not available: ") + SDL_GetError();
#elif defined(SF_GLES)
        startError_ = std::string("OpenGL ES 3.2 is not available: ") + SDL_GetError();
#else
        startError_ = std::string("OpenGL 3.3 is not available: ") + SDL_GetError();
#endif
        SDL_Log("OpenGL 3.3 context creation failed: %s", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(window_, glContext_);
    SDL_GL_SetSwapInterval(1);
#ifdef SF_IOS
    gl::setWindowFramebuffer(GLuint(SDL_GetNumberProperty(SDL_GetWindowProperties(window_),
                                                          SDL_PROP_WINDOW_UIKIT_OPENGL_FRAMEBUFFER_NUMBER, 0)));
#endif
    startup::reached("GL functions, renderer");
    splashCheckpoint();

    if (const char* missing = sharedContext_ ? nullptr // (loaded by the server)
                              : gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) {
        startError_ = std::string("The graphics driver lacks the OpenGL function ") + missing + ".";
        SDL_Log("Missing OpenGL function: %s", missing);
        return false;
    }
    if (!gl::GetString(GL_VERSION)) makeMainContextCurrent(true); // (#192: "OpenGL (null)" - nothing was current; one more try)
    if (!gl::GetString(GL_VERSION)) {
        startError_ = "The graphics driver has no current OpenGL context at start-up (try SF_STARTUP_SPLASH=0).";
        SDL_Log("%s", startError_.c_str());
        return false;
    }
    SDL_Log("OpenGL %s on %s", reinterpret_cast<const char*>(gl::GetString(GL_VERSION)),
            reinterpret_cast<const char*>(gl::GetString(GL_RENDERER)));
    crashlog::setGraphics(reinterpret_cast<const char*>(gl::GetString(GL_RENDERER)), reinterpret_cast<const char*>(gl::GetString(GL_VERSION)));
    if (!driverenv::applied().empty()) SDL_Log("Driver setting: %s", driverenv::applied().c_str()); // (core/DriverEnv.h)

    std::string err;
    if (!renderer_.init(err)) {
        startError_ = err;
        SDL_Log("%s", err.c_str());
        return false;
    }
    if (!headless && options.demo.empty() && !sharedWindow_) gpuChoiceStarted(); // (the chosen card works)
    if (!gpuNotice.empty()) status_ = gpuNotice;
    if (const std::string note = portableFallbackNote(); !note.empty()) { // a portable copy on a read-only stick: said once
        status_ = note;
        SDL_Log("%s", note.c_str());
    }
    startup::reached("ImGui, settings, fonts");
    splashCheckpoint();
    renderer_.setEnvironmentWake([] { wakeMainLoop(); }); // (PBR view: a new environment's lighting is ready)
    // Fill layers ask for Mesh Maps: the app bakes them on a worker thread (PanelFill.cpp, updateMeshMaps).
    setMeshMapRequester([this](Document&) { meshMapsWanted_ = true; });

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ui::InstallValueReset(wakeMainLoop); // right-click a slider: Reset to default (ValueReset.h)
    dialogs::setSaveNamer(&App::askSaveName, this); // (a phone or iPad asks a save's name in the app: PanelProject.cpp)
    ui::InstallItemNotes(); // the hover rings, My Panel's neighbour: ImGui's item callbacks, always on (ItemNotes.h)
    ImGuiIO& io = ImGui::GetIO();
    // ImGui's debug popups (conflicting IDs, error recovery) only in a developer's build or a UI test, never in a release (ItemNotes.h).
    const bool strictPopups = !options.uiTest.empty() || *devCommit() != '\0';
    ui::SetStrictDebugPopups(strictPopups);
    ui::ConfigureDebugPopups(io, strictPopups);
    ui::itemNotes().checkIds = !options.uiTest.empty(); // a UI test fails on an ID two items share (Demo::update)
    if (const std::string pref = userDataDir(); !pref.empty()) {
        iniPath_ = pref + "imgui.ini";
        io.IniFilename = iniPath_.c_str();
        aiSettingsPath_ = pref + "ai.json";
        aiSettings_ = ai::AiSettings::load(aiSettingsPath_);
    } else {
        io.IniFilename = nullptr;
    }
    if (!options.uiTest.empty()) policy::resetPolicyForTests(); // (a UI test's ui_policy never reaches the next one)
    if (!options.uiTest.empty()) ai::health::set({});          // (nor its ui_space_health)
    if (!options.uiTest.empty()) aiSettings_.sendAllowed.clear(); // UI tests: every online AI service asks first
    // Preferences > AI: tests, renders and videos start with AI on whatever this computer chose (SF_AI still wins).
    ai::setAiEnabled(ai::aiFeaturesAllowed(headless || !options.demo.empty() || aiSettings_.enabled));
    // AI keys and the studio sign-in are in the OS keychain (ai/Secrets.h, ai/Oidc.h), read on a worker so no frame
    // waits on an unlock prompt. Tests, renders and benchmarks never touch the user's keychain.
    audit::setClient("app");
    ai::secrets::setLazy(false);
    if (headless || !options.uiTest.empty() || !options.demo.empty() || options.benchmark) {
        keychain::useMemoryForTests(true);
    } else {
        std::thread([path = aiSettingsPath_] {
            std::string message;
            if (!path.empty()) ai::secrets::migrateLegacyKeys(path, message);
            if (!message.empty()) SDL_Log("%s", message.c_str());
            ai::secrets::preload();
            ai::oidc::loadSaved();
        }).detach();
    }
    ai::registerAiCommands(commands_, [this] { return aiSettings_; });
    registerPaintUiCommands();
    registerLightingCommands(); // lighting_preset (PanelLighting.cpp)
    registerViewUiCommands(); // light, xray, view_resolution, save_render (PanelView.cpp)
    std::snprintf(falKey_, sizeof falKey_, "%s", aiSettings_.falKey.c_str());
    std::snprintf(falModel_, sizeof falModel_, "%s", aiSettings_.falModel.c_str());
    std::snprintf(meshyKey_, sizeof meshyKey_, "%s", aiSettings_.meshyKey.c_str());
    std::snprintf(hfToken_, sizeof hfToken_, "%s", aiSettings_.hfToken.c_str());
    std::snprintf(comfyUrl_, sizeof comfyUrl_, "%s", aiSettings_.comfyUrl.c_str());
    initUiConfig(headless || !options.demo.empty()); // ui.json (layout, shortcuts, UI scale); never for tests and videos
    uiScale_ = targetUiScale(); // the style follows in applyLook below
    buildUiFonts(uiScale_);
#if defined(__ANDROID__) || defined(SF_IOS)
    logWindowGeometry();
#endif
    startup::reached("look, brush library");
    splashCheckpoint();
    if (recording || !options.benchmarkScript.empty()) { // (a benchmark take: the same scripts)
        ImGui::GetCurrentContext()->TestEngineHookItems = true; // lets the demo find buttons by label
        io.IniFilename = nullptr;                               // fixed, reproducible layout
    }
    applyLook(); // Preferences > Interface > Look (after the fonts it may switch to)
    ImGui_ImplSDL3_InitForOpenGL(window_, glContext_);
    softkb::install(ImGui::GetPlatformIO()); // iPadOS: the keyboard starts and stops with a field's focus only (SoftKeyboard.h)
#ifdef SF_GLES
    ImGui_ImplOpenGL3_Init("#version 300 es");
#else
    ImGui_ImplOpenGL3_Init("#version 330 core");
#endif

    for (int i = 0; i < int(FileAction::Count); ++i) dialogRequests_[i] = {this, FileAction(i)};
    initBrushLibrary(); // before a project can bring its own brushes
    startup::reached("project, actions, library");
    splashCheckpoint();
    initProject(); // before opening anything, so it lands in the recent files
    initActions(); // the default shortcuts and every command, for keys, help and the command palette
    actions_.setAloneHook([this](SDL_Keycode key, bool begin) { // a first key that waited: a pie menu on it holds open only while it is down
        if (!begin) keyDown_ = aloneSavedKey_;
        else {
            aloneSavedKey_ = keyDown_;
            keyDown_ = std::any_of(keysDown_.begin(), keysDown_.end(), [&](const auto& k) { return k.first == key; }) ? key : SDLK_UNKNOWN;
        }
    });
    BrushAlpha::setDeferCreature(true); // (Creature Skin alphas are made in the background: a pick never stalls a frame)
    initBrushSettings(); // each brush's own size, intensity, stroke and alpha (#78)
    loadBrushCurves(); // each brush's own pressure curve (Precision.cpp)
    initPhoneActions(); // File > Capture from phone (PanelPhone.cpp)
    initDeckActions();  // File > Forge Deck (PanelDeck.cpp)
    initLibraryBrowser();
    startup::reached("new sphere");
    splashCheckpoint();
    runCommand("new_sphere");
    startup::reached("opened file, hardware profile");
    splashCheckpoint();
    if (!options.openPath.empty()) {
        // (a run that goes on to work with the model, by a script or a measurement, has it loaded before that starts)
        const bool person = options.script.empty() && options.demo.empty() && options.uiTest.empty() && !options.benchmark &&
                            options.benchmarkScript.empty() && options.timelapsePath.empty() && options.renderPath.empty() &&
                            options.measureStroke <= 0.0f && options.measureIdle <= 0.0f && !options.measureKeyNav;
        if (person) openPathShown(options.openPath);
        else openPath(options.openPath);
    }
    if (!options.script.empty()) {
        std::vector<ScriptStatement> statements;
        std::string err;
        if (!parseScript(options.script, statements, err)) {
            SDL_Log("Script error: %s", err.c_str());
            return false;
        }
        for (const auto& st : statements) {
            CommandResult r = commands_.execute(doc_, st.command, st.args);
            SDL_Log("%s: %s", st.command.c_str(), r.message.c_str());
            if (!r.ok && headless) return false;
        }
        camera_.frame(sceneBounds());
        updateTitle();
    }
    if (!aiSettings_.generatorCommand.empty())
        std::snprintf(generatorCommand_, sizeof generatorCommand_, "%s", aiSettings_.generatorCommand.c_str());
    else if (const char* base = SDL_GetBasePath()) {
#if defined(_WIN32)
        const char* cliName = "sculptforge-cli.exe";
#else
        const char* cliName = "sculptforge-cli";
#endif
        std::snprintf(generatorCommand_, sizeof generatorCommand_, "%s",
                      ai::defaultGeneratorCommand(std::string(base) + cliName).c_str());
    }
    initHardwareProfile(); // the cached hardware profile, or calibration over the first frames (PanelPerformanceProfile.cpp)
    startup::reached("last settings");
    if (const char* v = std::getenv("SF_SPLIT_VIEW"); v && *v) // SF_SPLIT_VIEW=1 (beside) / 2 (below): split from the start (benchmarks, tests)
        splitSetMode(std::atoi(v));
    splashCheckpoint();
    sayPictureOff(); // (after the first model's own word)
    initialised_ = true;
    lifecycleWatchStart(true); // to the background and back: SDL tells watchers only (AppLifecycle.cpp; not before all is set up)
    return true;
}

void App::shutdown() {
    lifecycleWatchStart(false);
    // The network workers: cancelled now, joined at the end of the teardown (2 s at most), before anything they could
    // touch is gone. Detached, an update check still in a TLS handshake ran into the exit's cleanup (a crash on quit).
    ai::abortHttp();
    struct JoinWorkers {
        App& app;
        ~JoinWorkers() {
            app.networkWorkersLeft_ = app.httpWorkers_.stop();
            if (app.networkWorkersLeft_) // (stderr: SDL may be gone by now)
                std::fprintf(stderr, "SculptForge: %zu network request(s) didn't stop in time\n", app.networkWorkersLeft_);
        }
    } joinWorkers{*this};
    closeSplash(); // (before SDL_Quit)
    if (!initialised_) { // init stopped early (no window or no OpenGL): nothing but SDL to take down
        setProjectThumbnailProvider({}); // (as below)
        if (sharedWindow_) return; // --ui-serve: the server's window, context and SDL stay
        if (glContext_) SDL_GL_DestroyContext(glContext_);
        if (window_) SDL_DestroyWindow(window_);
        SDL_Quit();
        return;
    }
    // First: clears what Discord shows, then closes. Never made again: endStroke and the rest of the teardown
    // update the title, which used to start a new client that showed SculptForge again while quitting (@ebarranco).
    discordClosed_ = true;
    discordClient_.reset();
    saveWindowState();
    closePanelWindows(); // (panels.json keeps them for the next start)
    clearPerfTrial(); // a session that closes normally proves the experimental settings it ran with
    autosavePrefs(true); // a change still waiting for its moment
    settleStrokes(); // (a save asked during a stroke's end still happens, with the strokes before it)
    flushBrushEdits(); // (before the solver's join: a dab that never ends stays there until the exit watchdog)
    solver_.reset(); // (its thread uses the renderer)
    // The callback into this app goes with it (initLibraryBrowser), after the last save above (it has its picture): the
    // next app of a warm test server saves a project before it registers its own, and would call into this one, deleted.
    setProjectThumbnailProvider({});
    if (blenderInitialised_) writeBridgeHeartbeat(blenderExchangeRoot(), true); // the add-on starts a new one

    spaceMouseClose();
    controllerCloseAll();
    shutdownHardwareProfile(); // its timer queries need the GL context
    waitLastFrame();
    if (refTexture_) gl::DeleteTextures(1, &refTexture_);
    gallery_.reset(); // its preview textures need the GL context
    thumbs_.clear();
    shutdownRenderBridge(); // the still's texture
    shutdownStillRender();  // the Still Render's preview and shadow maps
    clearPartThumbnails();
    clearSilhouette();
    if (viewFigureTex_) gl::DeleteTextures(1, &viewFigureTex_);
    viewFigureTex_ = 0;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    for (SDL_Cursor*& c : cursors_) {
        if (c) SDL_DestroyCursor(c);
        c = nullptr;
    }
    glassBackdrop_.release();
    renderer_.shutdown();
    if (sharedWindow_) { // --ui-serve: the window, its context and SDL stay for the next script
        wintab_.close();
        return;
    }
#if defined(__linux__)
    // Closed with Alt+F4: the window stays until the keys are up (2 s at most). Gone while they were held, the repeat
    // or the release landed on the desktop behind it, where Alt+F4 can be Log out (#183: X11, GNOME).
    waitWhileHeld(
        [] {
            int n = 0;
            const bool* keys = SDL_GetKeyboardState(&n);
            auto down = [&](SDL_Scancode k) { return keys && int(k) < n && keys[k]; };
            return down(SDL_SCANCODE_F4) || down(SDL_SCANCODE_LALT) || down(SDL_SCANCODE_RALT);
        },
        2000, 10, [] { SDL_PumpEvents(); });
#endif
    if (glContext_) SDL_GL_DestroyContext(glContext_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
}

// The splash window system may leave another context current (#192): the main window's goes back after every splash step.
// `force`: SDL remembers which context it made current and skips a repeat, so after the splash's window opened or closed (its
// accelerated surface may have bound and released a context behind SDL's back) detach first, then bind again.
void App::makeMainContextCurrent(bool force) {
    if (!window_ || !glContext_) return;
    if (!force && SDL_GL_GetCurrentContext() == glContext_) return;
    if (force) SDL_GL_MakeCurrent(window_, nullptr);
    if (!SDL_GL_MakeCurrent(window_, glContext_)) SDL_Log("Could not make the OpenGL context current after the splash: %s", SDL_GetError());
}

void App::splashCheckpoint() {
    if (!splashEnabled_) return;
    if (splash_) {
        splash_->pump();
        makeMainContextCurrent();
        return;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - startedAt_).count();
    if (!splash::due(true, splashShown_)) return;
    splashShown_ = true; // (once: a window system that said no isn't asked again)
    auto window = std::make_unique<splash::Window>();
    if (window->open(splashVersionLine(), splash::pathFromEnv(std::getenv("SF_SPLASH_PATH")))) { // (SF_SPLASH_PATH: one way only, to check it)
        splash_ = std::move(window);
        splashOpenedAt_ = std::chrono::steady_clock::now();
        SDL_Log("Start-up splash shown after %.0f ms (%s)", ms,
                splash_->usedPath() == splash::Path::Surface ? "window surface" : splash_->usedPath() == splash::Path::Renderer ? "renderer" : "software renderer");
    } else
        SDL_Log("Start-up splash could not open after %.0f ms: %s", ms, SDL_GetError());
    makeMainContextCurrent(true);
}

void App::revealMainWindow() {
    mainWindowHidden_ = false;
    if (splash_) { // up for at least kMinVisibleMs, so it is seen (a start slower than that waits for nothing)
        const double visible = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - splashOpenedAt_).count();
        for (double left = splash::holdMs(visible); left > 0.0; left -= 16.0) {
            splash_->pump();
            SDL_Delay(16);
        }
    }
    if (window_) {
        SDL_ShowWindow(window_);
        SDL_RaiseWindow(window_);
    }
    activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 0.5); // (a few frames for the window system to map it)
    if (splash_) splash_->fadeOut(splash::kFadeMs); // (the main window is under it, already drawn: no black frame between)
    closeSplash();
}

std::string App::splashVersionLine() { return std::string(tr("Version")) + " " + appVersionLabel(); }

void App::closeSplash() {
    const bool wasOpen = splash_ != nullptr;
    if (wasOpen)
        SDL_Log("Start-up splash closed after %.0f ms on screen",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - splashOpenedAt_).count());
    splash_.reset();
    if (wasOpen) makeMainContextCurrent(true);
}

void App::glWindowAttributes() {
#ifdef SF_GLES
    // Android (SCULPTFORGE_GLES): OpenGL ES 3.2; render/GL.cpp compiles the shaders as GLSL ES 3.20. The iPad: ES 3.0, the
    // most iPadOS has (render/GL.h es30Tier).
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
#ifdef SF_IOS
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#endif
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    // No multisampling in the window: the 3D view antialiases in its own target (Renderer::drawView), so it can
    // draw with fewer samples while a huge scene moves (Preferences > Performance).
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
}

uint64_t App::nativeWindowHandle() const {
    if (!window_) return 0;
    const SDL_PropertiesID props = SDL_GetWindowProperties(window_);
    if (!props) return 0;
    if (void* p = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) return uint64_t(uintptr_t(p));
    if (void* p = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr)) return uint64_t(uintptr_t(p));
    return uint64_t(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
}

void App::shareWindow(SDL_Window* window, SDL_GLContext context) {
    sharedWindow_ = window;
    sharedContext_ = context;
}

int App::renderHeadless() {
    const int frames = std::max(1, options_.turntable);
    camera_.frame(options_.hideMesh && !doc_.splats.empty() ? doc_.splats.bounds(0.9f) : sceneBounds());
    camera_.aspect = float(options_.width) / float(std::max(options_.height, 1));
    camera_.pitch = glm::radians(options_.pitchDegrees);
    camera_.distance /= options_.zoom;
    renderSettings_.wireframe = renderSettings_.wireframe || options_.wireframe; // syncScene builds its edges
    applyViewEffects();
    RenderSettings settings = renderSettings_;
    settings.wireframe = options_.wireframe;
    settings.showFaceGroups = settings.showFaceGroups || options_.facegroups;
    settings.showMesh = !options_.hideMesh;
    settings.dimInactive = false; // a beauty shot: every Part at full brightness
    settings.fullDetail = true;   // (never the view's coarse levels: a turntable's frames all alike)
    syncScene();
    const std::filesystem::path out(std::u8string(options_.renderPath.begin(), options_.renderPath.end()));
    for (int f = 0; f < frames; ++f) {
        camera_.yaw = glm::radians(options_.yawDegrees + 360.0f * float(f) / float(frames));
        Image img;
        img.width = options_.width;
        img.height = options_.height;
        std::string err;
        // Focus Detail: frames for the detail to stream in where the camera looks (promotion, then GPU pages).
        if (doc_.mesh.micro && doc_.mesh.micro->focus)
            for (int k = 0; k < 16; ++k) {
                updateFocusDetail(float(img.height));
                syncScene();
                std::vector<uint8_t> warm;
                renderer_.renderToImage(camera_, img.width, img.height, settings, warm, err);
            }
        if (doc_.mesh.micro && doc_.mesh.micro->focus) {
            const FocusStats st = doc_.mesh.micro->focus->stats();
            SDL_Log("Focus Detail: %zu of %zu tiles full, GPU buffers %zu MB", st.fullTiles, st.tiles, renderer_.gpuBytes() >> 20);
        }
        std::vector<float> linear; // (a Still Render to .exr)
        if (options_.stillSamples > 0) { // Still Render: the frames added up (render/StillImage.h)
            StillSettings still;
            still.width = img.width;
            still.height = img.height;
            still.samples = options_.stillSamples;
            still.lights = options_.stillLights;
            still.shadowStrength = options_.stillShadows;
            still.depthOfField = options_.stillDof;
            still.aperture = options_.stillAperture;
            still.focus = options_.stillFocus;
            StillImage frame;
            if (!frame.begin(camera_, settings, still, sceneBounds(), false, false, err)) {
                SDL_Log("Still Render failed: %s", err.c_str());
                return 1;
            }
            const auto t0 = std::chrono::steady_clock::now();
            while (!frame.finished())
                if (!frame.pass(renderer_, err)) {
                    SDL_Log("Still Render failed: %s", err.c_str());
                    return 1;
                }
            renderer_.stillRelease();
            SDL_Log("Still Render: %d samples, %d lights, %dx%d in %.0f ms (%s, brightness x%.2f)", frame.done(), frame.settings().lights, img.width, img.height,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(),
                    frame.environmentLit() ? "environment light" : "key light", double(frame.brightnessGain()));
            frame.accumulator().resolve8(img.rgba);
            frame.accumulator().resolveFloat(linear);
        } else if (!renderer_.renderToImage(camera_, img.width, img.height, settings, img.rgba, err)) {
            SDL_Log("Render failed: %s", err.c_str());
            return 1;
        }
        std::string path = options_.renderPath;
        if (options_.turntable > 0) {
            char suffix[16];
            std::snprintf(suffix, sizeof suffix, "_%03d.png", f);
            auto stem = (out.parent_path() / out.stem()).u8string();
            path = std::string(stem.begin(), stem.end()) + suffix;
        }
        const bool exr = !linear.empty() && path.size() > 4 && path.compare(path.size() - 4, 4, ".exr") == 0;
        if (exr ? !saveStillExr(path, img.width, img.height, linear, err) : !img.savePng(path, err)) {
            SDL_Log("%s", err.c_str());
            return 1;
        }
        SDL_Log("Rendered %s", path.c_str());
    }
    return 0;
}

namespace {
// tests/e2e scripts: a `# xfail: BUG-ID what` line marks a bug whose fix isn't merged yet. The script is expected to
// fail (XFAIL, exit 0); once the fix lands it passes (XPASS, exit 0) and the line is deleted. Either way nothing blocks.
std::string xfailLine(const std::string& script) {
    std::ifstream in(script);
    std::string line;
    for (int n = 0; n < 40 && std::getline(in, line); ++n)
        if (line.rfind("# xfail:", 0) == 0) return line.substr(8);
    return {};
}
} // namespace

int App::runUiTest(int w, int h, int fps) {
    // Same frame loop as a recording, but frames are only read back for screenshots.
    std::vector<uint8_t> rgba;
    std::string err;
    const float dt = 1.0f / float(fps);
    int frames = 0;
    bool finalFrame = false;
    std::vector<std::future<void>> shotWrites;
    const bool timed = std::getenv("SF_STARTUP_TIMES") != nullptr; // the first frames' times (StartupTimes.h)
    double frameMs[4] = {}; // input and polls, ImGui backends' new frame, the UI, the scene
    auto lap = [last = std::chrono::steady_clock::now()](double& into) mutable {
        const auto now = std::chrono::steady_clock::now();
        into += std::chrono::duration<double, std::milli>(now - last).count();
        last = now;
    };
    // --ui-record: every frame to ffmpeg, paced to real time (background jobs run at their real speed in the video);
    // frames that take longer than 1/fps can't keep up, so the log says how much faster than real time the video ran.
    ai::VideoEncoder videoEncoder;
    ai::VideoEncoder* video = nullptr;
    if (!options_.uiRecordPath.empty()) {
        ai::VideoEncoderSpec spec;
        spec.output = options_.uiRecordPath;
        spec.width = w;
        spec.height = h;
        spec.fps = fps;
        spec.what = "recording";
        spec.outputArgs = {"-vf", "crop=trunc(iw/2)*2:trunc(ih/2)*2", "-c:v", "libx264", "-preset",
                           options_.uiRecordClip ? "veryfast" : "slow", "-crf", options_.uiRecordClip ? "23" : "16",
                           "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
        spec.log = [](const std::string& m) { SDL_Log("--ui-record: %s", m.c_str()); };
        std::string error;
        if (!videoEncoder.start(spec, error)) return 1; // (the cause is in the log, once)
        video = &videoEncoder;
    }
    const auto recordStart = std::chrono::steady_clock::now();
    int lateFrames = 0;
    bool videoBroken = false;
    while (frames < fps * 60 * 30) {
        if (timed && (frames == 1 || frames == 5 || frames == 20)) {
            std::fprintf(stderr, "frames to %2d: polls %.1f, new frame %.1f, UI %.1f, scene %.1f ms\n", frames, frameMs[0],
                         frameMs[1], frameMs[2], frameMs[3]);
            frameMs[0] = frameMs[1] = frameMs[2] = frameMs[3] = 0.0;
        }
        lap(frameMs[3]);
        SDL_Event e;
        while (SDL_PollEvent(&e)) // the script provides all input (its SpaceMouse is a virtual joystick)
            if (e.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && e.type < SDL_EVENT_GAMEPAD_AXIS_MOTION) spaceMouseEvent(e);
            else if (e.type >= SDL_EVENT_GAMEPAD_AXIS_MOTION && e.type <= SDL_EVENT_GAMEPAD_REMAPPED) controllerEvent(e);
        lifecycleRun(); // (app_background / app_foreground go through SDL's own calls)
        if (demo_->finished()) {
            if (finalFrame) break;
            finalFrame = true; // one more frame, for a failure screenshot
        }
        trackModOrder(); // (the script's held keys of the last frame: Maya's Alt, then Ctrl, #134)
        demo_->update(dt);
        processPendingFiles();
        animateLayers(dt);
        // A members-only store build with its gate closed: nothing from outside (bridges, watch folders, the phone, AI live
        // control, generators) changes the scene; jobs the person started still finish (PanelStoreMembership.cpp, cto).
        const bool outsideIn = !storeGateBlocking();
        if (outsideIn) pollBrushRequest();
        if (outsideIn) pollUnreal();
        if (outsideIn) pollGenerator();
        pollSculptingBase();
        if (outsideIn) pollBlender(); // (demo recordings leave the user's Blender bridge alone)
        if (outsideIn) pollUsdWatch(); // (PanelUsdWatch.cpp)
        pollBridgeStrips(); // bridge strips follow their curves (core/CurveBridge.h)
        if (outsideIn) pollMaya(); // (tests and recordings never read the user's Maya folder: maya.json isn't loaded)
        if (outsideIn) pollMax();  // (nor the 3ds Max folder: max.json isn't loaded)
        if (outsideIn) pollPhone();
        if (outsideIn) pollAiLink(); // live mode (PanelAiLink.cpp)
        pollAutoUv();
        pollMakeBoolean();
        pollDrape(); // (PanelDrape.cpp)
        pollUvEditor();
        pollBake();
        pollQRemesh();
        pollSplatTrain();
        pollRenderBridge();
        pollStillRender();
        pollSculptable();
        pollCurveReapply(); // (a curve's stroke following its moved point: PanelTube.cpp)
        tickKeySequence(dt);
        updateCameraAspect();
        updateSpaceMouse(dt);
        updateKeyNav(dt);
        updateFly(dt);
        if (osModsEachFrame_) syncModifiersFromOs();
        touchTick(); // a finger's press that waited for a second finger long enough goes through
        if (interactiveStrokes_) { // (`interactive_strokes on`: what run() does each frame for a stroke's queued dabs)
            flushGrab();
            screenFirstHeld();
            if (drainNextFrame_ || queueLeftBehind()) {
                drainNextFrame_ = false;
                runDrainQueue();
            } else if (liveStepsLay(); asyncStroke_) pumpStroke();
            else drainStrokeDabs(0.010);
        }

        hardwareProfileFrameBegin(); // (only with SF_HW_PROFILE_IN_TESTS=1: tests use fixed settings)
        // Help > Record a performance trace: run()'s phases, roughly (no events, dabs or 3D view drawn here).
        double tracePhase[7] = {};
        const bool tracing = perftrace::on();
        if (tracing) tracePhase[0] = tracePhase[1] = tracePhase[2] = double(SDL_GetTicksNS()) * 1e-6;
        Demo::beginFrame();
        if (uiScaleDirty_ || glyphs::pending()) applyUiScale(); // (Preferences, a display-scale change: #87; typed text's glyphs)
        lap(frameMs[0]);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        lap(frameMs[1]);
        keepImGuiOnPen();
        if (testWindowW_ > 0) w = testWindowW_, h = testWindowH_; // (window_size: the frame is the turned window's from now on)
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(float(w), float(h));
        io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
        io.DeltaTime = dt;
        ImGui::NewFrame();
        ImGui::LogToBuffer(0); // capture every drawn string (0: don't auto-open tree nodes)
        drawUi();
        liftFieldOverKeyboard(); // (a floating window's field under the on-screen keyboard: SoftKeyboard.h)
        drawHardwareProfileOverlay();
        if (ImGuiContext* g = ImGui::GetCurrentContext()) demo_->setFrameText(g->LogBuffer.c_str());
        ImGui::LogFinish();
        if (video) demo_->drawOverlay(); // the pointer (and the script's fades), as a demo recording draws them
        ImGui::Render();
        if (std::exchange(heavyOpenDrawn_, false)) ++heavyOpenFrames_; // (nothing is swapped here: the rendered frame counts)
        whatsNewAfterRender();
        glyphs::endFrame();
        if (glyphs::pending()) redrawIn(0.0); // (the next frame draws them)
        lap(frameMs[2]);
        if (tracing) tracePhase[3] = double(SDL_GetTicksNS()) * 1e-6;
        updateMouseCursor();
        behindFollow();
        buildGhost(); // (the stroke preview, as run() draws it)

        prewarmTexturePaint(); // dense textured meshes: ready the area under the hovering Paint brush (PanelPbr.cpp)
        const auto syncStart = std::chrono::steady_clock::now();
        stepBrushList(); // (as run() does)
        updateFocusDetail(); // (a streamed micro level: promote what the camera and brush need, before the upload)
        syncScene();
        notePerformanceFrame(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - syncStart).count());
        viewSamples(); // keeps Fast Navigation's view of the camera current (UI tests read view_samples)
        if (testPicture_) { // (`interactive_strokes picture`: as run() does)
            screenFirstShow();
            renderer_.setPictureWanted(screenFirstOn());
            cardAheadSoon();
            renderer_.setPictureAhead(screenFirstAhead(), screenFirstSoon());
            screenFirstWaiting();
            applyViewEffects();
            noteDragTwice();
            drawSceneViews(w, h, 1);
            if (pictureFrame_ == PictureFrame::Asked) pictureFrame_ = PictureFrame::Drawn;
            pictureBackDrawn_ = true;
        } else if (afterLiftBusy()) afterLiftStep(); // (a Move's shares: nobody else steps them here)
        noteStillness();
        applyViewEffects();
        hardwareProfileFrameEnd();
        if (tracing) {
            tracePhase[4] = tracePhase[5] = tracePhase[6] = double(SDL_GetTicksNS()) * 1e-6;
            tracePerfFrame(tracePhase);
        }
        ++frames;
        const std::string shot = demo_->takeShotRequest();
        if (Image picture; !shot.empty() && testPicture_ && renderer_.readPicture(picture.rgba, picture.width, picture.height)) { // (the shot itself draws the scene)
            std::string error;
            picture.savePng(shot.substr(0, shot.rfind('.')) + "-picture.png", error);
        }
        if (shot.empty() && !video) continue;
        if (!renderer_.beginCapture(w, h, err)) {
            SDL_Log("%s", err.c_str());
            return 1;
        }
        drawSceneCapture(w, h);
        // (a streamed level's detail pages come a frame after the first draw that shows them: a shot waits as a window would)
        for (int k = 0; k < 24 && !shot.empty() && renderer_.microPendingPages() > 0; ++k) {
            syncScene();
            drawSceneCapture(w, h);
        }
        renderer_.captureViewDrawn();
        captureGlassBackdrop(w, h);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        renderer_.endCapture(rgba);
        if (video) {
            if (!video->write(rgba.data(), rgba.size()) && !videoBroken) {
                videoBroken = true; // (the verdict below says why, once, and fails the run)
                SDL_Log("Recording stopped at frame %d", frames);
            }
            if (!options_.uiRecordClip) { // (a bug clip runs as fast as the frames come, not paced to the clock)
                const auto due = recordStart + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                                   std::chrono::duration<double>(double(frames) * double(dt)));
                if (std::chrono::steady_clock::now() < due) std::this_thread::sleep_until(due);
                else ++lateFrames;
            }
        }
        if (shot.empty()) continue;
        Image img;
        img.width = w;
        img.height = h;
        img.rgba = rgba;
        for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = 255;
        demo_->setLastShot(img.rgba, w, h);
        // The PNG compresses on another thread while the script goes on (encoding was a fifth of the UI tests' time).
        if (shotWrites.size() >= 4) {
            shotWrites.front().get();
            shotWrites.erase(shotWrites.begin());
        }
        shotWrites.push_back(std::async(std::launch::async, [img = std::move(img), shot] {
            std::string error;
            if (!img.savePng(shot, error)) SDL_Log("%s", error.c_str());
        }));
        SDL_Log("Screenshot %s", shot.c_str());
    }
    for (auto& write : shotWrites) write.get(); // every screenshot on disk before the verdict
    if (video) {
        std::string videoError;
        const bool videoOk = video->finish(videoError); // (a failure is said once to the log)
        const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - recordStart).count();
        const double length = double(frames) * double(dt);
        SDL_Log("Recorded %d frames (%.1f s) to %s in %.1f s: background jobs play at %.2fx, %d frames late%s", frames,
                length, options_.uiRecordPath.c_str(), wall, wall / std::max(length, 1e-3), lateFrames,
                videoOk ? "" : " (ffmpeg failed)");
        if (!videoOk) return 1;
    }
    demo_->printProfile();
    if (const size_t wrong = renderer_.viewStoodWrong()) { // (SF_VIEW_STANDS=check, whatever the test is of; a take: BenchTake.cpp)
        std::fprintf(stderr, "FAIL %s: %zu of %zu views that stood were not the ones to draw\n", options_.uiTest.c_str(), wrong, renderer_.viewStood());
        return 1;
    }
    if (renderer_.viewStood()) SDL_Log("view: %zu times the one that stands, 0 of them wrong where checked", renderer_.viewStood());
    const std::string known = xfailLine(options_.uiTest);
    if (!known.empty()) {
        for (const auto& f : demo_->failures()) std::fprintf(stderr, "known failure: %s\n", f.c_str());
        if (demo_->failures().empty())
            std::printf("XPASS %s:%s: fixed, delete its `# xfail:` line\n", options_.uiTest.c_str(), known.c_str());
        else
            std::printf("XFAIL %s:%s (known bug, not fixed yet)\n", options_.uiTest.c_str(), known.c_str());
        return 0;
    }
    for (const auto& f : demo_->failures()) std::fprintf(stderr, "FAIL %s\n", f.c_str());
    if (demo_->failures().empty())
        std::printf("PASS %s (%d frames)\n", options_.uiTest.c_str(), frames);
    std::fflush(stdout); // (the verdict reaches a log file even if the exit is cut short)
    return demo_->failures().empty() ? 0 : 1;
}

namespace {

// Area-weighted resample of the rectangle (x0, y0, cw, ch) of `src` (w x h RGBA) to dw x dh: a box filter when
// shrinking (supersampled frames come out anti-aliased), linear interpolation when enlarging.
struct Taps {
    std::vector<int> first, count;
    std::vector<float> weights; // count[i] weights per output pixel, packed
};
Taps makeTaps(float origin, float extent, int out) {
    Taps t;
    const float step = extent / float(out), width = std::max(step, 1.0f);
    for (int i = 0; i < out; ++i) {
        const float c = origin + (float(i) + 0.5f) * step, a = c - width * 0.5f, b = c + width * 0.5f;
        const int lo = int(std::floor(a)), hi = int(std::ceil(b));
        t.first.push_back(lo);
        t.count.push_back(hi - lo);
        float sum = 0.0f;
        const size_t at = t.weights.size();
        for (int j = lo; j < hi; ++j) {
            const float wgt = std::max(0.0f, std::min(b, float(j + 1)) - std::max(a, float(j)));
            t.weights.push_back(wgt);
            sum += wgt;
        }
        for (size_t j = at; j < t.weights.size(); ++j) t.weights[j] /= sum > 0.0f ? sum : 1.0f;
    }
    return t;
}

void cropResample(const std::vector<uint8_t>& src, int w, int h, float x0, float y0, float cw, float ch, int dw, int dh,
                  std::vector<uint8_t>& dst) {
    const Taps tx = makeTaps(x0, cw, dw), ty = makeTaps(y0, ch, dh);
    const int rowLo = std::clamp(ty.first.front(), 0, h - 1);
    const int rowHi = std::clamp(ty.first.back() + ty.count.back(), 1, h);
    std::vector<float> rows(size_t(rowHi - rowLo) * size_t(dw) * 3);
    for (int y = rowLo; y < rowHi; ++y) { // horizontal pass over the rows the output needs
        const uint8_t* in = src.data() + size_t(y) * size_t(w) * 4;
        float* out = rows.data() + size_t(y - rowLo) * size_t(dw) * 3;
        size_t k = 0;
        for (int x = 0; x < dw; ++x) {
            float r = 0, g = 0, b = 0;
            for (int j = 0; j < tx.count[x]; ++j, ++k) {
                const int sx = std::clamp(tx.first[x] + j, 0, w - 1);
                const float wgt = tx.weights[k];
                r += wgt * in[sx * 4 + 0];
                g += wgt * in[sx * 4 + 1];
                b += wgt * in[sx * 4 + 2];
            }
            out[x * 3 + 0] = r, out[x * 3 + 1] = g, out[x * 3 + 2] = b;
        }
    }
    dst.assign(size_t(dw) * size_t(dh) * 4, 255);
    std::vector<float> acc(size_t(dw) * 3);
    size_t k = 0;
    for (int y = 0; y < dh; ++y) { // vertical pass
        uint8_t* out = dst.data() + size_t(y) * size_t(dw) * 4;
        std::fill(acc.begin(), acc.end(), 0.0f);
        for (int j = 0; j < ty.count[y]; ++j, ++k) {
            const int sy = std::clamp(ty.first[y] + j, rowLo, rowHi - 1);
            const float wgt = ty.weights[k];
            const float* in = rows.data() + size_t(sy - rowLo) * size_t(dw) * 3;
            for (int i = 0; i < dw * 3; ++i) acc[i] += wgt * in[i];
        }
        for (int x = 0; x < dw; ++x)
            for (int c = 0; c < 3; ++c) out[x * 4 + c] = uint8_t(std::clamp(acc[x * 3 + c] + 0.5f, 0.0f, 255.0f));
    }
}

} // namespace

int App::runRecording() {
    demo_ = std::make_unique<Demo>(*this);
    std::string err;
    const bool testing = !options_.uiTest.empty();
    forceTurntable_ = !testing; // demos' scripted camera moves are turntable orbits
    if (testing ? !demo_->loadScript(options_.uiTest, err)
                : !demo_->load(options_.demo.empty() ? "sculpt" : options_.demo, err)) {
        SDL_Log("%s", err.c_str());
        // A script that names a hook its unmerged fix adds doesn't parse yet: that is the known failure (see xfailLine).
        if (testing)
            if (const std::string known = xfailLine(options_.uiTest); !known.empty()) {
                std::printf("XFAIL %s:%s (known bug, not fixed yet: %s)\n", options_.uiTest.c_str(), known.c_str(), err.c_str());
                return 0;
            }
        return 1;
    }
    const int w = options_.width, h = options_.height, fps = std::max(options_.fps, 1);
    if (testing) return runUiTest(w, h, fps);
    // The video is --size; with --supersample the window renders larger and each frame is cropped to the demo's
    // virtual camera and downsampled.
    const int ss = std::max(options_.supersample, 1), ow = w / ss, oh = h / ss;
    // Frames go straight to ffmpeg as raw RGBA.
    ai::VideoEncoder encoder;
    {
        ai::VideoEncoderSpec spec;
        spec.output = options_.recordPath;
        spec.width = ow;
        spec.height = oh;
        spec.fps = fps;
        spec.what = "recording";
        spec.outputArgs = {"-vf", "crop=trunc(iw/2)*2:trunc(ih/2)*2", "-c:v", "libx264", "-preset", "slow", "-crf", "18",
                           "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
        spec.log = [](const std::string& m) { SDL_Log("--record: %s", m.c_str()); };
        std::string error;
        if (!encoder.start(spec, error)) return 1; // (the cause is in the log, once)
    }
    std::vector<uint8_t> rgba, frame;
    const float dt = 1.0f / float(fps);
    int frames = 0, written = 0;
    while (!demo_->finished() && frames < fps * 60 * 30) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
        } // the demo provides all input
        trackModOrder(); // (the script's held keys of the last frame: Maya's Alt, then Ctrl, #134)
        demo_->update(dt);
        processPendingFiles();
        animateLayers(dt);
        const bool outsideIn = !storeGateBlocking(); // (a closed members-only gate: nothing from outside; see the main loop)
        if (outsideIn) pollBrushRequest();
        if (outsideIn) pollUnreal();
        pollAutoUv();
        pollMakeBoolean();
        pollDrape(); // (PanelDrape.cpp)
        pollUvEditor();
        pollBake();
        pollQRemesh();
        pollSplatTrain();
        pollRenderBridge();
        pollStillRender();
        pollSculptable();
        pollCurveReapply(); // (a curve's stroke following its moved point: PanelTube.cpp)
        updateCameraAspect();

        Demo::beginFrame();
        if (uiScaleDirty_ || glyphs::pending()) applyUiScale(); // (Preferences, a display-scale change: #87; typed text's glyphs)
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        keepImGuiOnPen();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(float(w), float(h));
        io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
        io.DeltaTime = dt;
        ImGui::NewFrame();
        drawUi();
        liftFieldOverKeyboard(); // (a floating window's field under the on-screen keyboard: SoftKeyboard.h)
        demo_->drawOverlay();
        ImGui::Render();
        if (std::exchange(heavyOpenDrawn_, false)) ++heavyOpenFrames_; // (nothing is swapped here: the rendered frame counts)
        whatsNewAfterRender();
        glyphs::endFrame();
        if (glyphs::pending()) redrawIn(0.0); // (the next frame draws them)
        updateMouseCursor();
        behindFollow();
        buildGhost(); // (the stroke preview, as run() draws it)

        syncScene();
        applyViewEffects();
        ++frames;
        // While waiting on a model, keep only every Nth frame (marked on screen as sped up).
        if ((frames % demo_->frameStride()) != 0) continue;
        if (!renderer_.beginCapture(w, h, err)) {
            SDL_Log("%s", err.c_str());
            break;
        }
        drawSceneCapture(w, h);
        renderer_.captureViewDrawn();
        captureGlassBackdrop(w, h);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        renderer_.endCapture(rgba);
        ImVec2 vc;
        float vz;
        demo_->view(vc, vz);
        if (ss == 1 && vz <= 1.0f) {
            if (!encoder.write(rgba.data(), rgba.size())) break; // (finish below says why)
        } else {
            const float cw = float(w) / vz, ch = float(h) / vz;
            cropResample(rgba, w, h, vc.x - cw * 0.5f, vc.y - ch * 0.5f, cw, ch, ow, oh, frame);
            if (!encoder.write(frame.data(), frame.size())) break;
        }
        ++written;
    }
    std::string recordError;
    const bool recorded = encoder.finish(recordError); // (a failure is said once to the log)
    if (!status_.empty()) SDL_Log("Last status: %s", status_.c_str());
    if (recorded) SDL_Log("Recorded %d frames (%.1f s) to %s", written, float(written) / float(fps), options_.recordPath.c_str());
    return recorded ? 0 : 1;
}

namespace {

Uint32 g_wakeEvent = 0; // registered in App::run(); 0 before

constexpr int kIdleTickMs = 250;       // asleep: wake this often to run the pollers (the Blender bridge, autosave)
constexpr int kCaretTickMs = 530;      // a text field has the keyboard: redraw for the caret's blink
constexpr double kAfterChangeSeconds = 0.25; // a poller changed something: draw for this long
constexpr double kStrokeBudgetSeconds = 0.010; // a frame's share of placing a stroke's dabs; the rest waits for the next
constexpr float kRightClickSlop = 4.0f;        // pixels a right press may move and still be a click (#22)
constexpr size_t kStrokeBacklogMinDabs = 4;    // ... but never fewer dabs than this waiting
constexpr double kStrokeBacklogFloorSeconds = 0.15; // ... unless that is more than this much work (at least one)

} // namespace

void wakeMainLoop() {
    if (g_wakeEvent == 0) return;
    SDL_Event e{};
    e.type = g_wakeEvent;
    SDL_PushEvent(&e);
}

bool App::backgroundBusy(bool thumbnails, std::vector<const char*>* names) const {
    auto running = [](const auto& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) != std::future_status::ready; };
    bool any = false;
    // True ends the search at the first job that runs; when the names are asked for, all are looked at.
    auto found = [&](bool busy, const char* name) {
        if (!busy && !(busyHeld_ && std::strcmp(busyHeld_, name) == 0)) return false;
        any = true;
        if (names) names->push_back(name);
        return !names;
    };
    return found(running(pendingBrush_), "AI brush") || found(running(localProbe_), "local AI check") || found(running(pendingGenerator_), "AI generator") ||
           found(running(pendingBase_), "AI base mesh") || found(running(pendingModels_), "AI model list") || found(running(pendingUnreal_), "send to Unreal") ||
           found(running(pendingComfyCheck_), "ComfyUI check") || found(galleryBusy(), "brush gallery") || (thumbnails && found(thumbs_.busy(), "thumbnails")) ||
           found(libraryScanner_.busy(), "library scan") || found(bool(autoUv_), "Auto UV") || found(bool(generateCommand_), "generate command") ||
           found(bool(booleanMake_), "Boolean") || found(bakeBusy(), "bake") || found(bool(qremesh_), "QRemesh") || found(bool(voxelRemesh_), "remesh") ||
           found(bool(updateJob_), "update") || found(splatTrainBusy(), "splat training") || found(stillRenderBusy(), "still render") ||
           found(renderBridgeBusy(), "render bridge") || found(sculptableBusy(), "make sculptable") || found(phoneBusy(), "phone export") ||
           found(uvEditorBusy(), "UV editor") || found(renderer_.environmentPending(), "environment") || found(meshMapsBusy(), "mesh maps") || any;
}

void App::redrawIn(double seconds) {
    const double at = double(SDL_GetTicksNS()) * 1e-9 + seconds;
    redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, at) : at;
}

// With two screens the pointer often rests on the other one while the keyboard works here: no pointer events
// then, so nothing kept the frames coming and the app looked as if in the background until the pointer came back
// (Discord, Windows 11). Whether the app is in use follows the window's focus, never the pointer: while focused,
// it keeps drawing for a while after any input (keys included) and while a key is held.
bool App::focusKeepsDrawing(double now) const {
    if (!windowFocused_) return false;
    if (now - lastInputAt_ < kFocusedActiveSeconds) return true;
    int n = 0;
    const bool* keys = SDL_GetKeyboardState(&n);
    for (int i = 0; keys && i < n; ++i)
        if (keys[i]) return true;
    return false;
}

// How long a frame may work on the brush search's owner list, in ms (SF_BRUSH_LIST_MS: tests make it slowly, to begin a
// stroke over a half-made one).
static double brushListStepMs() {
    static const double ms = [] {
        const char* v = std::getenv("SF_BRUSH_LIST_MS");
        const double at = v ? std::atof(v) : 0.0;
        return at > 0.0 ? at : 4.0;
    }();
    return ms;
}

void App::stepBrushList() {
    if (solverBusy()) return; // (the stroke thread reads the list, or drops it: hands off, eyes too)
    if (perf_.movingNow || doc_.sculptor.strokeActive() || !dabQueue_.empty() || strokeFinishing_ || drag_ != Drag::None ||
        backgroundBusy() || commandRunning())
        return;
    const bool ready = doc_.bvh.hasVertexOwners();
    advanceBrushList(doc_.bvh, doc_.mesh, false, doc_.bvhDirty || doc_.sculptor.dyntopo.enabled, brushListStepMs());
    if (!ready && doc_.bvh.hasVertexOwners())
        SDL_Log("Brush search list ready: %zu triangles, %.0f ms in steps of at most %.2f ms", doc_.mesh.triangleCount(),
                doc_.bvh.vertexOwnersBuildMs(), doc_.bvh.vertexOwnersLongestMs());
}

bool App::wantsFrames(double now) const {
    return now < activeUntil_ || focusKeepsDrawing(now) || drag_ != Drag::None || ui::HoverAnimating() || // a hover ring easing in or out
           cameraMoving() || // the orientation widget's eased turn
           forgeNotes_.fly.active || (forgeNotes_.playing && !forgeNotes_.paused) || // Forge Notes flights and Play notes
           doc_.sculptor.strokeActive() ||
           proofRunning() || takeRunning() || // (not a keep-alive from the last frame: building a scene takes longer than any timeout)
           !dabQueue_.empty() || // a stroke's dabs still waiting (drainStrokeDabs) are placed a few each frame
           strokeFinishing_ || solverBusy() || // the solver thread is placing a stroke's dabs (AsyncStroke.cpp)
           backgroundBusy() || playingLayer_ >= 0 || faceTakePlaying_ ||
           timelapseBusy() || hardwareCalibrating() || // both render a step per frame: they stop when the frames do
           keyNavMoving() || // a held pan or zoom key sends no events after its first repeat
           flying_ || // Fly navigation: a held W A S D Q E key sends no events either (FlyNav.cpp)
           actions_.sequenceWaiting() || // a first key waiting for its second, then for its own action (Actions.cpp)
           spaceMouseMoving() || // a held SpaceMouse cap sends no events, but the view keeps moving (SpaceMouse.cpp)
           perf_.framesStill < 10 || // the view just moved: Fast Navigation's full-quality frame comes after it stops
           (perf_.proxyPrebuild && renderer_.proxiesPending()) || // motion proxies left to build, a few ms a frame
           brushListWanted(doc_.bvh, doc_.mesh, doc_.bvhDirty || doc_.sculptor.dyntopo.enabled) || // the brush search's owner list is still being made (core/BVH.h)
           renderer_.coarseStillWanted() || // coarse levels: the full-detail still frame comes once the view rests
           renderer_.textureMipsWantFrame() || // a 16K texture's mipmaps, rebuilt the frame after a stroke
           renderer_.microTilePagesWantFrame() || // Adaptive Detail tiles: pages for what came into view, on the next frame
           renderer_.cardWantsFrame() || // the room a drag on the card keeps its places in, taken once the view rests
           renderer_.strokeProgramsWantFrame() || // the shader programs a stroke or a big undo will want, made once the view rests
           renderer_.microPendingCoarse() > 0 || // a micro level's coarse shading still waits for a frame's budget (after a stroke)
           renderer_.microShadingWantsFrame() || // ... and without Focus Detail its patches' shading (a big stroke's backlog, #184)
           renderer_.microPendingPages() > 0; // a streamed level's pages still wait to be shaded (the fine detail on open)
}

uint64_t App::frameKey() const {
    uint64_t h = std::hash<std::string>{}(status_) ^ (std::hash<std::string>{}(updateStatus_) << 1);
    for (const uint64_t v : {uint64_t(doc_.undo.revision()), uint64_t(doc_.splatsVersion), uint64_t(doc_.modified),
                             uint64_t(doc_.partCount()), uint64_t(int64_t(doc_.activePart))})
        h = h * 1099511628211ull ^ v;
    return h;
}

// A frame whose UI went missing (seen on Windows: one frame of the 3D view alone, no trays, no pop-up): half the windows
// the last frame drew are gone, or the draw data holds nothing. The frames' own numbers are kept (the last 12); a drop logs one line for it (the size ImGui
// was given: 0 x 0 for a window the system calls minimised; the window's size and flags; the vertices drawn; the windows
// left) and the frames before it, so such a frame can be named from the log.
void App::logUiDrop(int fbW, int fbH) {
    struct Frame {
        double t;
        int frame, windows, lists, vertices, fbW, fbH;
        float displayW, displayH;
        unsigned long long flags;
        bool hidden;
    };
    static std::array<Frame, 12> ring;
    static int count = 0;
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    int active = 0;
    for (const ImGuiWindow* w : g.Windows) active += w->Active && !w->Hidden && !(w->Flags & ImGuiWindowFlags_ChildWindow) ? 1 : 0;
    const ImDrawData* data = ImGui::GetDrawData();
    const Frame now{double(SDL_GetTicksNS()) * 1e-9, g.FrameCount, active, data ? data->CmdListsCount : -1, data ? data->TotalVtxCount : -1, fbW, fbH,
                    g.IO.DisplaySize.x, g.IO.DisplaySize.y, window_ ? static_cast<unsigned long long>(SDL_GetWindowFlags(window_)) : 0ULL,
                    mainWindowHidden_};
    const int before = count > 0 ? ring[size_t((count - 1) % int(ring.size()))].windows : 0;
    // (also a frame the renderer has nothing to draw for: no draw lists or vertices, or a display of no size, which makes
    // ImGui_ImplOpenGL3_RenderDrawData return at once while every window is still there)
    const bool nothingDrawn = data && (data->CmdListsCount == 0 || data->TotalVtxCount == 0 || data->DisplaySize.x <= 0.0f ||
                                       data->DisplaySize.y <= 0.0f || data->FramebufferScale.x * data->DisplaySize.x < 1.0f);
    if ((before >= 4 && active * 2 < before) || (nothingDrawn && before >= 4)) {
        std::string left;
        for (const ImGuiWindow* w : g.Windows)
            if (w->Active && !w->Hidden && !(w->Flags & ImGuiWindowFlags_ChildWindow)) left += std::string(" ") + w->Name;
        SDL_Log("UI frame dropped (frame %d, %.3f s): %d windows after %d%s; windows left:%s", now.frame, now.t, active, before,
                nothingDrawn ? ", nothing to draw (no draw lists or vertices, or a display of no size)" : "", left.empty() ? " none" : left.c_str());
        auto line = [](const char* tag, const Frame& f) {
            SDL_Log("  %s frame %d %.3f s: %d windows, %d draw lists, %d vertices; ImGui display %.0fx%.0f, framebuffer %dx%d, window flags 0x%llx%s",
                    tag, f.frame, f.t, f.windows, f.lists, f.vertices, double(f.displayW), double(f.displayH), f.fbW, f.fbH, f.flags,
                    f.hidden ? ", main window still hidden" : "");
        };
        for (int i = std::max(0, count - 4); i < count; ++i) line("before", ring[size_t(i % int(ring.size()))]);
        line("dropped", now);
    }
    ring[size_t(count % int(ring.size()))] = now;
    ++count;
}

int App::run() {
    if (!options_.renderPath.empty()) return renderHeadless();
    if (!options_.recordPath.empty() || !options_.uiTest.empty()) return runRecording();
    if (!options_.timelapsePath.empty()) return runTimelapseCli(); // (PanelTimeline.cpp)
    if (!options_.benchmarkScript.empty()) { // a take, in real time in this loop (BenchTake.cpp)
        if (!startTake()) return 1;
    } else if (options_.benchmark) startProofMode(); // runs in this loop (ProofMode.cpp)
    if (!drawingThreadFirst()) SDL_Log("The drawing thread stays at the workers' priority: the system refuses more");
    if (g_wakeEvent == 0) g_wakeEvent = SDL_RegisterEvents(1);
    restorePanelWindows(); // the panels last session kept in windows of their own (PanelWindows.cpp)
    // Dabs are queued and placed within a time budget each frame (strokeTo). SF_STROKE_IMMEDIATE=1 places them all
    // as each pointer sample arrives, as before 0.9.6 (for comparison).
    const char* immediateEnv = std::getenv("SF_STROKE_IMMEDIATE");
    interactiveStrokes_ = !(immediateEnv && *immediateEnv && *immediateEnv != '0');
    if (const char* test = std::getenv("SF_SCREEN_FIRST"); test && *test == '1') symmetry_.x = symmetry_.y = symmetry_.z = symmetry_.radialEnabled = false; // (such a stroke takes no mirror: X turns it back on)
    // SF_CONTINUOUS_REDRAW=1 draws every frame as before 0.9.5 (for comparison, or a driver that misbehaves).
    const char* continuousEnv = std::getenv("SF_CONTINUOUS_REDRAW");
    const bool continuous = continuousEnv && *continuousEnv && *continuousEnv != '0';
    const bool logRedraw = std::getenv("SF_REDRAW_LOG") != nullptr; // why each frame is drawn (bug reports)
    // SF_FRAME_LOG=ms: every frame slower than that, with where its time went.
    const double frameLogMs = std::getenv("SF_FRAME_LOG") ? std::atof(std::getenv("SF_FRAME_LOG")) : -1.0;
    bool shadingWaits = false;
    double phase[10] = {};
    int phases = 0;
    const auto mark = [&] {
        if ((frameLogMs >= 0.0 || proof_ || perftrace::on()) && phases < 10) phase[phases++] = double(SDL_GetTicksNS()) * 1e-6;
    };
    auto seconds = [] { return double(SDL_GetTicksNS()) * 1e-9; };
    // --measure-idle: let start-up settle (first frames, the Library's thumbnails), then count.
    constexpr double kMeasureSettle = 3.0;
    const double started = seconds();
    uint64_t framesDrawn = 0, wakeUps = 0, framesAtMeasure = 0, wakesAtMeasure = 0;
    double cpuAtMeasure = 0.0; // processor time of every thread (the driver's included)
    // ...of which the frames drawn while measuring: the idle check is about the time between them (software OpenGL,
    // CI's Windows runners, spends about 0.4 s of processor time on one frame: two such frames were "10% idle CPU").
    double cpuInFrames = 0.0, cpuFrameStart = 0.0;
    bool measuring = false;
    // Input while measuring (a pointer crossing the window on a shared desktop) restarts the count once it has
    // passed: idle means no input. After kMeasureGiveUp seconds it counts whatever comes (the test's timeout).
    constexpr double kMeasureGiveUp = 40.0;
    double measureFrom = started + kMeasureSettle;
    int measureRestarts = 0;
    float lastMotionX = -1e9f, lastMotionY = -1e9f; // the mouse's last position, from its motion events
    Uint64 lastTicks = SDL_GetTicksNS();
    uint64_t lastKey = frameKey();
    bool draw = true;
    activeUntil_ = started + 1.0;
    // --measure-stroke: two turns of a circle over the model in S seconds. The pointer is read once per pass of the loop, as a busy program gets it (the window system hands
    // over only the latest position), so a pass that places many dabs makes the next gap longer.
    // The brush behind the pointer is measured twice: the surface (the last dab whose result is on the GPU) and
    // the preview (the predictive stroke's head, render/Ghost.h; the surface when there is none). Release is how
    // long letting go holds up the UI, then how long until the last dab is on screen.
    struct MeasureView {
        float distance, aspect, w, h;
        bool operator==(const MeasureView&) const = default;
    };
    struct StrokeMeasure {
        bool started = false, moving = false; // moving: the press's first frame is on screen, the pointer moves
        bool releasing = false;               // let go: waiting for the last dab to reach the screen
        double pressMs = 0.0, start = 0.0, lastFrame = 0.0, maxFrame = 0.0, sumFrames = 0.0, maxLag = 0.0, sumLag = 0.0;
        double pressAt = 0.0, firstSurfaceMs = 0.0, maxPreviewLag = 0.0, sumPreviewLag = 0.0;
        double releaseMs = 0.0, releaseAt = 0.0;
        uint64_t frames = 0, samples = 0, lagSamples = 0;
        float cx = 0.0f, cy = 0.0f, r = 0.0f;
        double angle = 0.0; // the pointer's angle round the circle (0 at the press, 4 pi at the end)
        std::vector<glm::vec2> dabs;
        MeasureView view{};     // the view before the stroke (it starts once this has held still for a second)
        double viewSince = 0.0;
        std::vector<double> frameTimes; // seconds, for the percentiles
        std::vector<float> radii;       // each dab's brush radius (px)
        // SF_MEASURE_VERIFY=1: the mesh before the stroke, to check undo and replay the dabs (verifyStroke).
        uint64_t before = 0;
        std::vector<glm::vec3> heldFrom; // SF_MEASURE_HELD=1: where every point was (verifyHeld)
        // SF_MEASURE_DRAIN=undo / stroke: right after the release, a Ctrl+Z (as the shortcut runs it) or a click on the
        // model while the solver is still placing the dabs: it must wait for them (no frame blocked on them) and then run.
        bool drainQueued = false, drainHeld = false;
        double drainWorstFrame = 0.0, drainLast = 0.0;
        // SF_MEASURE_SNAPSHOT=prefix: the canvas at a few points of the stroke, as prefix-N.png.
        int snapshots = 0;
    } sm;
    // SF_MEASURE_POP=1: how much the picture jumps when the solver's result replaces the preview (commitSolverBatch).
    const char* popEnv = std::getenv("SF_MEASURE_POP");
    popProbe_ = popEnv && *popEnv && *popEnv != '0';
    const char* verifyEnv = std::getenv("SF_MEASURE_VERIFY");
    const bool heldEnv = std::getenv("SF_MEASURE_HELD") != nullptr;
    const bool verify = verifyEnv && *verifyEnv && *verifyEnv != '0';
    const char* snapshotEnv = std::getenv("SF_MEASURE_SNAPSHOT");
    while (running_) {
        crashlog::beat(); // (CrashLog.h: a loop that stops turning is a hang, and the log says so)
        if (mainWindowHidden_) splashCheckpoint(); // (before the first frame: restoring panel windows and the first frame can be slow too)
        const double t0 = seconds();
        if (options_.measureIdle > 0.0f) {
            if (!measuring && t0 >= measureFrom) {
                measuring = true;
                framesAtMeasure = framesDrawn;
                wakesAtMeasure = wakeUps;
                cpuAtMeasure = processCpuSeconds();
                cpuInFrames = 0.0;
            } else if (measuring && t0 >= measureFrom + options_.measureIdle) {
                const double fps = double(framesDrawn - framesAtMeasure) / double(options_.measureIdle);
                const double cpuAll = 100.0 * (processCpuSeconds() - cpuAtMeasure) / double(options_.measureIdle);
                const double cpuFrames = 100.0 * cpuInFrames / double(options_.measureIdle);
                const double cpu = std::max(0.0, cpuAll - cpuFrames); // between frames
                std::printf("Idle: %llu frames, %llu wake-ups in %.1f s: %.2f fps, CPU %.1f%% of one core between frames"
                            " (+%.1f%% drawing them) (%s redraw)\n",
                            (unsigned long long)(framesDrawn - framesAtMeasure), (unsigned long long)(wakeUps - wakesAtMeasure),
                            double(options_.measureIdle), fps, cpu, cpuFrames, continuous ? "continuous" : "on-demand");
                if (measureRestarts > 0) std::printf("  (restarted %d times after input)\n", measureRestarts);
                std::fflush(stdout);
                // Idle is 0 fps; a pointer crossing the window draws about a second's worth. Every frame is 60+.
                // And near 0 CPU (a laptop's battery): SF_IDLE_CPU_MAX percent of one core, 2 unless set.
                const char* cpuMaxEnv = std::getenv("SF_IDLE_CPU_MAX");
                const double cpuMax = cpuMaxEnv && *cpuMaxEnv ? std::atof(cpuMaxEnv) : 2.0;
                if (!continuous && cpu > cpuMax) std::printf("Idle: CPU over %.1f%% of one core: something spins while idle\n", cpuMax);
                return continuous || (fps < 5.0 && cpu <= cpuMax) ? 0 : 1;
            }
        }
        // Nothing to draw: sleep until an event, or the next poller tick.
        const ImGuiIO& io = ImGui::GetIO();
        // Input keeps the frames coming a little while (hover highlights, tooltips after their delay); other
        // events (the window shown, moved, focused) need a frame or two.
        const auto onEvent = [&](const SDL_Event& ev) {
            if ((strokeProbe_ || takeRunning()) && ((ev.type >= SDL_EVENT_MOUSE_MOTION && ev.type <= SDL_EVENT_MOUSE_WHEEL) ||
                                                    (ev.type >= SDL_EVENT_PEN_PROXIMITY_IN && ev.type <= SDL_EVENT_PEN_AXIS)))
                return; // --measure-stroke, a take: the real pointer stays out of the scripted stroke
            // A panel in a window of its own (PanelWindows.cpp): hovering it redraws only that panel, not the view.
            if (const PanelEvent pe = panelWindowEvent(ev); pe != PanelEvent::None) {
                if (pe == PanelEvent::Main) {
                    draw = true;
                    activeUntil_ = std::max(activeUntil_, seconds() + 0.75);
                }
                return;
            }
            handleEvent(ev);
            if (ev.type == SDL_EVENT_KEYMAP_CHANGED || ev.type == SDL_EVENT_KEYBOARD_ADDED ||
                ev.type == SDL_EVENT_KEYBOARD_REMOVED || ev.type == SDL_EVENT_MOUSE_ADDED ||
                ev.type == SDL_EVENT_MOUSE_REMOVED || ev.type == SDL_EVENT_CLIPBOARD_UPDATE ||
                (ev.type == SDL_EVENT_JOYSTICK_AXIS_MOTION && !spaceMouseDeflected()) ||
                ev.type == SDL_EVENT_JOYSTICK_UPDATE_COMPLETE || ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ||
                ev.type == SDL_EVENT_GAMEPAD_UPDATE_COMPLETE)
                return; // nothing on screen changes (a hand resting on a SpaceMouse: inside its dead zone; a pad's sticks:
                        // its buttons and triggers ask for their frame themselves, controllerPress)
            // A mouse motion event that doesn't move the mouse: what a window system sends when the cursor's shape
            // changes or the window is refocused under a still pointer (the crosshair over the view, #73). Not input,
            // and nothing to draw: counting it would make setting the cursor wake the idle loop.
            if (ev.type == SDL_EVENT_MOUSE_MOTION && ev.motion.which != SDL_PEN_MOUSEID) {
                const bool still = ev.motion.x == lastMotionX && ev.motion.y == lastMotionY;
                lastMotionX = ev.motion.x;
                lastMotionY = ev.motion.y;
                if (still) return;
            }
            draw = true;
            if (logRedraw) SDL_Log("redraw: event 0x%x", unsigned(ev.type));
            const bool input = (ev.type >= SDL_EVENT_KEY_DOWN && ev.type < SDL_EVENT_JOYSTICK_AXIS_MOTION) ||
                               (ev.type >= SDL_EVENT_FINGER_DOWN && ev.type <= SDL_EVENT_FINGER_CANCELED) ||
                               (ev.type >= SDL_EVENT_PEN_PROXIMITY_IN && ev.type <= SDL_EVENT_PEN_AXIS) ||
                               ev.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                               ev.type == SDL_EVENT_DROP_FILE;
            const double t = seconds();
            activeUntil_ = std::max(activeUntil_, t + (input ? std::max(0.75, double(uiPrefs_.tooltipDelay) + 0.5) : 0.1));
            if (input && options_.measureIdle > 0.0f && t - started < kMeasureGiveUp) {
                if (measuring) ++measureRestarts;
                measuring = false;
                measureFrom = std::max(measureFrom, activeUntil_ + 0.5);
            }
        };
        SDL_Event e;
        if (!continuous && !draw) {
            int timeout = io.WantTextInput ? kCaretTickMs : kIdleTickMs;
            if (redrawAt_ > 0.0) timeout = std::clamp(int((redrawAt_ - t0) * 1000.0) + 1, 0, timeout);
            if (panelsActiveUntil_ > t0) timeout = std::min(timeout, 16); // a hovered panel window's tooltips
            if (double in = 0.0; python_ && python_->timerWake(in)) // a script's timer (sf.ui.timer)
                timeout = std::clamp(int(in * 1000.0) + 1, 0, timeout);
            if (SDL_WaitEventTimeout(&e, timeout)) {
                onEvent(e);
            } else if (io.WantTextInput) {
                draw = true; // the caret blinks
            }
            ++wakeUps;
        }
        phases = 0;
        framespans::frame.clear();
        framespans::depth = 0;
        mark();
        while (SDL_PollEvent(&e)) onEvent(e);
        if (lifecycleRun()) draw = true; // back in front (Android: AppLifecycle.cpp)
#ifdef SF_IOS
        if (inBackground_ || windowHidden_) { // (no GL calls until the app is in front again: the next event wakes the loop)
            if (SDL_WaitEvent(&e)) onEvent(e);
            continue;
        }
        fitViewToWindow();
        // The simulator job (tools/ci/ios-sim-shots.sh) turns the iPad once, 20 s in: SF_IOS_TURN=portrait|landscape.
        if (static bool turned = false; !turned && SDL_GetTicks() > 20000) {
            turned = true;
            if (const char* turn = std::getenv("SF_IOS_TURN"); turn && *turn) dialogs::iosRequestOrientation(window_, std::string(turn) == "portrait");
        }
#endif
        if (python_) python_->tickTimers(); // a script's due timers (what they change shows through frameKey)
        flushPenMotion(); // the batch's last pen motion, which waited for its pressure (Tablet.cpp)
        if (take_) { SF_SPAN("take: scripted input"); takeBeforeFrame(); } // a take's input since the last frame, at the wall clock's pace
        if (options_.measureKeyNav && t0 - started >= kMeasureSettle && !backgroundBusy())
            if (const int r = measureKeyNavStep(draw); r >= 0) return r; // (Input.cpp)
        mark();
        // (The window must have settled too: a window manager that maximises it late, on a busy machine, changes
        // the canvas and with it the brush's size in the world mid-stroke.)
        if (options_.measureStroke > 0.0f && !sm.started) {
            const CanvasRect c = canvasRect();
            const MeasureView v{camera_.distance, camera_.aspect, c.w, c.h};
            if (!(v == sm.view)) {
                sm.view = v;
                sm.viewSince = t0;
            }
        }
        // SF_BENCH_ONE_SIDE: 1, no mirror; 0, one, X (SF_SCREEN_FIRST=1 starts with none), and its stroke waits for the twins made at rest (45 s at most: on a
        // busy machine 15 were too few). Without them it isn't laid ahead, and the run would be of something else: it ends there, with that reason.
        static const char* const oneSide = std::getenv("SF_BENCH_ONE_SIDE");
        const bool noMirror = oneSide && *oneSide == '1', oneMirror = oneSide && *oneSide == '0';
        if (options_.measureStroke > 0.0f && !sm.started && oneMirror) symmetry_.y = symmetry_.z = symmetry_.radialEnabled = false, symmetry_.x = true;
        const bool twinsMade = !oneMirror || pictureTwins_;
        if (options_.measureStroke > 0.0f && !sm.started && !twinsMade && t0 - started >= kMeasureSettle + 45.0) {
            const PictureTwinsAhead& a = pictureTwinsAhead_;
            if (a.making.valid()) std::printf("Stroke: FAILED: not pressed, the mirrored points' list isn't there after 45 s (asked for %.1f s ago, its thread %s)\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - a.askedAt).count(),
                                              a.making.wait_for(std::chrono::seconds(0)) == std::future_status::ready ? "is through" : "still at it");
            else std::printf("Stroke: FAILED: not pressed, the mirrored points' list isn't there after 45 s (never asked for: %zu points copied)\n", a.positions.size());
            return 1;
        }
        if (options_.measureStroke > 0.0f && !sm.started && t0 - started >= kMeasureSettle && t0 - sm.viewSince >= 1.0 &&
            twinsMade && !backgroundBusy()) {
            const CanvasRect c = canvasRect();
            sm.cx = c.x + c.w * 0.5f;
            sm.cy = c.y + c.h * 0.5f;
            static const float circle = [] { // SF_MEASURE_CIRCLE: the circle's radius, a fraction of the view (a thin model)
                const char* v = std::getenv("SF_MEASURE_CIRCLE");
                return v && *v ? std::clamp(float(std::atof(v)), 0.01f, 0.45f) : 0.25f;
            }();
            sm.r = circle * std::min(c.w, c.h);
            sm.started = true;
            sm.start = sm.lastFrame = sm.pressAt = seconds();
            strokeProbe_ = &sm.dabs;
            strokeRadiusProbe_ = &sm.radii;
            if (noMirror) symmetry_.x = symmetry_.y = symmetry_.z = symmetry_.radialEnabled = false;
            if (options_.measureStrokeRadius > 0.0f) radiusPx_ = std::clamp(options_.measureStrokeRadius, 2.0f, 800.0f);
            if (const char* b = std::getenv("SF_MEASURE_BRUSH")) // e.g. KelvinGrab: measure another built-in brush
                if (BrushType t; brushFromName(b, t)) brush_ = t, doc_.activeBrush = -1;
            if (const char* v = std::getenv("SF_MEASURE_STRENGTH")) // e.g. 0.35: the Intensity (the preview's pull depends on it)
                strength_ = std::clamp(float(std::atof(v)), 0.0f, 1.0f);
            if (verify || heldEnv) sm.before = meshStateHash(doc_.mesh);
            if (heldEnv) sm.heldFrom = doc_.mesh.positions, heldThen_ = {doc_.mesh.mask, 0, doc_.undo.undoCount(), false};
            onMouseDown(sm.cx + sm.r, sm.cy, SDL_BUTTON_LEFT);
            if (drag_ != Drag::Stroke) {
                std::printf("Stroke: no stroke began (nothing to sculpt under the circle's start)\n");
                return 1;
            }
        } else if (sm.moving) {
            // The pointer follows the clock, but moves at most kMaxPointerStep per pass: the stroke follows the chords
            // between samples, and on a slow frame rate (software GL on a busy machine: 100 ms frames and more) the
            // chords would cut well inside the circle, or one long frame would skip the whole stroke. Above 30 fps
            // the clock alone sets it; below, the stroke takes longer and is checked just as strictly.
            constexpr double kMaxPointerStep = 0.25; // radians (a chord's middle 0.8% of the radius inside the circle)
            const double clock = std::min(1.0, (seconds() - sm.start) / double(options_.measureStroke)) * 4.0 * 3.14159265358979;
            const double a = std::min(clock, sm.angle + kMaxPointerStep);
            const double u = a / (4.0 * 3.14159265358979);
            sm.angle = a;
            // SF_MEASURE_RESIZE=1: the brush size changes every frame mid-stroke, as [ and ] would (the solver thread
            // must see each batch's own size: ui_stroke_resize, with verify).
            static const bool resize = std::getenv("SF_MEASURE_RESIZE") != nullptr;
            if (resize) radiusPx_ = std::clamp(options_.measureStrokeRadius > 0.0f ? options_.measureStrokeRadius : 60.0f, 2.0f, 800.0f) *
                                    (1.0f + 0.4f * float(std::sin(u * 40.0)));
            onMouseMove(sm.cx + sm.r * float(std::cos(a)), sm.cy + sm.r * float(std::sin(a)), 0.0f, 0.0f, false);
            ++sm.samples;
            if (u >= 1.0) {
                sm.releaseAt = seconds();
                onMouseUp(); // places the dabs still waiting (or, with predictive strokes, leaves them to the solver)
                sm.releaseMs = (seconds() - sm.releaseAt) * 1000.0;
                if (const char* then = std::getenv("SF_MEASURE_HELD_THEN"); heldEnv && then) changeMaskWhileStrokesWait(then, {sm.cx, sm.cy}, sm.r);
                const double actionAt = seconds();
                if (const char* drain = std::getenv("SF_MEASURE_DRAIN"); drain && *drain && strokeDraining()) {
                    if (std::string(drain) == "none") { // (the frames of a stroke's end alone, to compare)
                        sm.drainQueued = true;
                    } else if (std::string(drain) == "esc") { // Ctrl+Z, then Esc while it waits: the stroke stays
                        runInteractive([this] { runCommand("undo"); });
                        sm.drainQueued = !drainQueue_.empty();
                        onKey(SDLK_ESCAPE, SDL_KMOD_NONE, false);
                        sm.drainHeld = drainQueue_.empty(); // (cancelled)
                    } else if (std::string(drain) == "save") { // (Ctrl+S: the file must hold the finished stroke)
                        const std::string path = (std::filesystem::temp_directory_path() / "sf-measure-drain.sfproj").string();
                        runInteractive([this, path] { runCommand("save_project", {{"path", path}}); });
                    } else if (std::string(drain) == "stroke") {
                        onMouseDown(sm.cx + sm.r, sm.cy, SDL_BUTTON_LEFT); // (on the circle: on the model)
                        onMouseUp();
                        sm.drainHeld = holdingPointer_;
                    } else {
                        runInteractive([this] { runCommand("undo"); });
                    }
                    if (std::string(drain) != "none" && std::string(drain) != "esc") sm.drainQueued = !drainQueue_.empty();
                    sm.drainWorstFrame = seconds() - actionAt; // (the shortcut's own time: finishing the stroke here froze the window)
                }
                sm.moving = false;
                sm.releasing = true;
            }
        } else if (sm.releasing && (doc_.sculptor.strokeActive() || !drainQueue_.empty())) {
            const double t = seconds(); // (the frames while the stroke drains: from one to the next, the release's own included)
            sm.drainWorstFrame = std::max(sm.drainWorstFrame, t - (sm.drainLast > 0.0 ? sm.drainLast : sm.releaseAt));
            sm.drainLast = t;
        } else if (sm.releasing && !doc_.sculptor.strokeActive()) {
            {
                const double releaseDoneMs = (seconds() - sm.releaseAt) * 1000.0;
                const double releaseMs = sm.releaseMs;
                strokeProbe_ = nullptr;
                strokeRadiusProbe_ = nullptr;
                std::vector<float> off;
                for (const glm::vec2& d : sm.dabs) off.push_back(std::abs(std::hypot(d.x - sm.cx, d.y - sm.cy) - sm.r));
                std::sort(off.begin(), off.end());
                const auto pct = [&](double q) { return off.empty() ? 0.0f : off[std::min(off.size() - 1, size_t(q * off.size()))]; };
                const double frameMean = sm.frames ? sm.sumFrames / double(sm.frames) * 1000.0 : 0.0;
                std::sort(sm.frameTimes.begin(), sm.frameTimes.end());
                const auto framePct = [&](double q) {
                    return sm.frameTimes.empty() ? 0.0
                                                 : sm.frameTimes[std::min(sm.frameTimes.size() - 1, size_t(q * double(sm.frameTimes.size())))] * 1000.0;
                };
                std::printf("  frame percentiles: p50 %.1f ms, p95 %.1f ms, p99 %.1f ms\n", framePct(0.5), framePct(0.95), framePct(0.99));
                const double lagMean = sm.lagSamples ? sm.sumLag / double(sm.lagSamples) : 0.0;
                const double previewMean = sm.lagSamples ? sm.sumPreviewLag / double(sm.lagSamples) : 0.0;
                std::printf("Stroke (%s%s): %zu dabs from %llu pointer samples in %.1f s, circle radius %.0f px, brush radius %.0f px\n"
                            "  off the circle: median %.1f px, 95%% %.1f px, worst %.1f px\n"
                            "  press %.0f ms (first dab's surface on screen %.0f ms); then frames: %llu, mean %.1f ms, worst %.1f ms\n"
                            "  brush behind the pointer: surface mean %.0f px, worst %.0f px; preview mean %.0f px, worst %.0f px\n"
                            "  release %.0f ms (last dab on screen after %.0f ms)\n",
                            interactiveStrokes_ ? "queued" : "immediate", predictiveStrokes() ? ", predictive" : "", sm.dabs.size(),
                            (unsigned long long)sm.samples, sm.releaseAt - sm.start, double(sm.r), double(radiusPx_),
                            double(pct(0.5)), double(pct(0.95)), double(off.empty() ? 0.0f : off.back()), sm.pressMs,
                            sm.firstSurfaceMs, (unsigned long long)sm.frames, frameMean, sm.maxFrame * 1000.0, lagMean, sm.maxLag,
                            previewMean, sm.maxPreviewLag, releaseMs, releaseDoneMs);
                // tools/bench_strokes.sh reads this line.
                std::printf("bench: %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f\n", frameMean, sm.maxFrame * 1000.0, lagMean,
                            previewMean, sm.pressMs, sm.firstSurfaceMs, releaseMs, releaseDoneMs, framePct(0.95), framePct(0.99));
                if (popProbe_ && popCommits_ > 0)
                    std::printf("pop: when the solver's dabs replace their preview the view changes by %.3f on average "
                                "(worst %.3f); without the preview those dabs would change it by %.3f (%llu commits)\n",
                                popWith_ / double(popCommits_), popWorst_, popWithout_ / double(popCommits_),
                                (unsigned long long)popCommits_);
                std::fflush(stdout);
                if (heldEnv) return (std::getenv("SF_MEASURE_HELD_THEN") ? verifyHeldThen(sm.before, sm.heldFrom) : verifyHeld(sm.before, sm.heldFrom)) ? 0 : 1;
                const MeasureView now{camera_.distance, camera_.aspect, canvasRect().w, canvasRect().h};
                if (verify && !(now == sm.view))
                    std::printf("verify: skipped (the view changed during the stroke: distance %.3f -> %.3f, canvas %.0fx%.0f -> %.0fx%.0f)\n",
                                double(sm.view.distance), double(now.distance), double(sm.view.w), double(sm.view.h), double(now.w), double(now.h));
                else if (const char* drain = std::getenv("SF_MEASURE_DRAIN"); drain && *drain) {
                    // The queued Ctrl+Z took the whole stroke back; the held click became a stroke of its own after it.
                    const bool none = std::string(drain) == "none", save = std::string(drain) == "save", esc = std::string(drain) == "esc";
                    const bool undo = !none && !save && !esc && std::string(drain) != "stroke";
                    bool saved = true;
                    if (save) { // the saved file, opened again, is the finished stroke's mesh, bit for bit
                        Document reread;
                        std::string error;
                        const std::string path = (std::filesystem::temp_directory_path() / "sf-measure-drain.sfproj").string();
                        saved = loadProject(path, reread, error) && meshStateHash(reread.mesh) == meshStateHash(doc_.mesh);
                        if (!saved) std::printf("drain: the saved file differs from the mesh%s%s\n", error.empty() ? "" : ": ", error.c_str());
                        std::filesystem::remove(path);
                    }
                    // Saving never holds a frame up: no frame while the stroke drains is much slower than the stroke's
                    // own (50 ms, or 1.5x the stroke's p99 frame on a slow machine such as CI's software GL).
                    const double drainBound = std::max(0.05, 1.5 * framePct(0.99) / 1000.0);
                    const bool ok = sm.drainQueued && saved && (!save || sm.drainWorstFrame < drainBound) &&
                                    (!esc || (sm.drainHeld && meshStateHash(doc_.mesh) != sm.before)) && // (Esc: dropped, the stroke kept)
                                    (none || save || esc || (undo ? meshStateHash(doc_.mesh) == sm.before : !sm.drainHeld || !holdingPointer_));
                    std::printf("drain: %s %s while the stroke drained, worst frame meanwhile %.1f ms: %s\n",
                                none ? "nothing" : esc ? "Ctrl+Z then Esc" : save ? "Ctrl+S" : undo ? "Ctrl+Z" : "a click",
                                sm.drainQueued ? "waited" : "did NOT wait", sm.drainWorstFrame * 1000.0, ok ? "ok" : "FAILED");
                    if (!ok) return 1;
                } else if (verify && !verifyStroke(sm.before, sm.dabs, sm.radii)) return 1;
                // The test (ui_stroke_path, a light sphere): every dab placed, all of them on the circle.
                const float spacing = dabSpacingPx(radiusPx_, 0.15f);
                const double expected = 4.0 * 3.14159265358979 * double(sm.r) / double(spacing);
                if (std::getenv("SF_MEASURE_RESIZE")) return 0; // (the spacing changed with the size: verify checked it)
                const char* backlog = std::getenv("SF_STROKE_BACKLOG");
                const double wanted = (backlog && std::string_view(backlog) == "0" ? 0.98 : 0.9) * expected; // (0: none is left out to keep up, so none may be missing but what the chords between samples save)
                const bool enough = double(sm.dabs.size()) >= wanted, onCircle = !off.empty() && off.back() < spacing;
                if (!enough || !onCircle)
                    std::printf("Stroke check failed: %zu dabs placed (want %.0f or more of %.0f), %zu made, %zu left out to keep up, worst %.1f px off the circle (want under %.1f)\n",
                                sm.dabs.size(), wanted, expected, size_t(dabsMade_), dabsThinned_, double(off.empty() ? 0.0f : off.back()), double(spacing));
                return enough && onCircle ? 0 : 1;
            }
        }
        // The stroke's queued dabs: handed to the solver thread (predictive strokes, AsyncStroke.cpp), or placed here
        // for a limited time, then look at the pointer again.
        // Continuous (#31): a pointer held still keeps dabbing where it is, 30 times a second.
        if (strokeContinuous_ && drag_ == Drag::Stroke && !firstDabPending_ && dabQueue_.empty() &&
            strokeBrush_ != BrushType::Move && strokeBrush_ != BrushType::Tendril && strokeType_ != StrokeType::DragRect &&
            strokeType_ != StrokeType::DragDot) {
            const double nowS = double(SDL_GetTicksNS()) * 1e-9;
            if (nowS - strokeMovedAt_ > 0.05 && nowS - continuousDabAt_ > 1.0 / 30.0) {
                queueDab({lastX_, lastY_, lastStrokePressure_});
                continuousDabAt_ = nowS;
            }
        }
        // A stroke whose solver can't keep up: no overlap. The GPU drawing the last frame slows the solver (they share
        // the memory on Apple silicon: Lucy 28M stroke frame p99 31 -> 37 ms); light strokes keep overlapping.
        if (solverBound_ && (drag_ == Drag::Stroke || solverBusy())) waitLastFrame();
        flushGrab(); // Move: the pointer's moves since the last frame, as one
        flushGizmoDrag(); // a Gizmo drag: where the pointer is now
        flushForgeSphereDrag(); // a Forge Sphere drag: the same
        screenFirstHeld();
        if (drainNextFrame_ || queueLeftBehind()) { // (the stroke ended last frame: what waited for it runs now, its own frame)
            drainNextFrame_ = false;
            runDrainQueue();
        } else if (liveStepsLay(); asyncStroke_) pumpStroke();
        else drainStrokeDabs(kStrokeBudgetSeconds);
        mark();
        kelvinCatchUp(); // a long Kelvinlet move, a bounded part per frame (PanelKelvinlet.cpp)
        trackModOrder(); // (keys that change without an event of ours, e.g. a UI test's hold)
        Uint64 now = SDL_GetTicksNS();
        float dt = float(double(now - lastTicks) * 1e-9);
        lastTicks = now;
        if (!solverBusy()) { // (the solver thread owns the document's mesh until the stroke's end)
            SF_SPAN("polls while no stroke is laid");
            processPendingFiles();
            animateLayers(dt);
            // A members-only store build with its gate closed: nothing from outside (bridges, watch folders, the phone, AI live
            // control, generators) changes the scene; jobs the person started still finish (PanelStoreMembership.cpp, cto).
            const bool outsideIn = !storeGateBlocking();
            if (outsideIn) pollBrushRequest();
            if (outsideIn) pollGenerator();
            pollSculptingBase();
            if (outsideIn) pollUnreal();
            if (outsideIn) pollBridge();
            if (outsideIn) pollBlender();
            if (outsideIn) pollUsdWatch();
            pollBridgeStrips();
            if (outsideIn) pollMaya();
            if (outsideIn) pollMax();
            if (outsideIn) pollPhone();
            if (outsideIn) pollAiLink(); // live mode (PanelAiLink.cpp): an AI tool's next step
            pollAutoUv();
            pollMakeBoolean();
            pollDrape();
        pollDrape(); // (PanelDrape.cpp)
            pollUvEditor();
            pollBake();
            pollQRemesh();
            pollSplatTrain();
            pollRenderBridge();
            pollStillRender();
            pollSculptable();
            pollCurveReapply(); // (a curve's stroke following its moved point: PanelTube.cpp)
        }
        { SF_SPAN("autosave tick"); tickProject(dt); } // the title and autosave, asleep or not
        const double t = seconds();
        if (const uint64_t key = frameKey(); key != lastKey) { // a job finished, the Blender bridge sent a model...
            lastKey = key;
            draw = true;
            if (logRedraw) SDL_Log("redraw: changed (status \"%s\")", status_.c_str());
            activeUntil_ = std::max(activeUntil_, t + kAfterChangeSeconds);
        }
        if (redrawAt_ > 0.0 && t >= redrawAt_) {
            redrawAt_ = 0.0;
            draw = true;
        }
        // No frame: the update still ticks (drawUpdateBanner, on frames). After Restart to update this version hides
        // its window and draws nothing, yet must see the new version start (or its deadline) and quit; it never did,
        // and kept running hidden, "Playing SculptForge" on Discord (@ebarranco, 0.11.1 -> 0.11.10).
        if (!draw && !continuous && !wantsFrames(t)) {
            if (panelsDirty_ || t < panelsActiveUntil_) { // only a panel window changed (hover): just it
                drawPanelWindows(true);
                updateMouseCursor();
            }
            tickSelfUpdate();
            continue;
        }

        int fbW = 0, fbH = 0, winW = 0, winH = 0;
        SDL_GetWindowSizeInPixels(window_, &fbW, &fbH);
        SDL_GetWindowSize(window_, &winW, &winH);
        if (fbW <= 0 || fbH <= 0) {
            draw = false; // minimised: the next event (restore) draws again
            tickSelfUpdate();
            continue;
        }
        if (measuring) cpuFrameStart = processCpuSeconds();
        tickKeySequence(dt);
        updateCameraAspect();
        if (!startFrameChecked_) { // (the first frame that knows the 3D view's shape)
            startFrameChecked_ = true;
            fitStartView(false);
        }
        // The SpaceMouse moves the view by its held axes every frame (frame-rate independent); while it does,
        // spaceMouseMoving() is true and a loop that waits for events when idle must keep drawing.
        updateSpaceMouse(dt);
        updateKeyNav(dt); // the held pan and zoom keys (runUiTest calls it too)
        updateFly(dt);    // Fly navigation's held keys (the same)
        if (osModsEachFrame_) syncModifiersFromOs(); // a modifier's key-up the system took (OsModifiers.h)
        touchTick(); // a finger's press that waited for a second finger long enough goes through

        hardwareProfileFrameBegin(); // the frame governor's CPU and GPU timing
        if (uiScaleDirty_ || glyphs::pending()) applyUiScale(); // (Preferences, a display-scale change: #87; typed text's glyphs)
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        keepImGuiOnPen();
        ImGui::NewFrame();
        if (macmenu::takePreferencesRequest()) // the macOS app menu's Preferences... (MacAppMenu.h)
            if (const Action* a = actions().find("ui.palette.preferences"); a && a->run) {
                actions().touch(a->id);
                a->run();
            }
        drawUi();
        liftFieldOverKeyboard(); // (a floating window's field under the on-screen keyboard: SoftKeyboard.h)
        drawHardwareProfileOverlay();
        ImGui::Render();
        logUiDrop(fbW, fbH);
        whatsNewAfterRender();
        glyphs::endFrame();
        if (glyphs::pending()) redrawIn(0.0); // (the next frame draws them)
        updateMouseCursor();
        mark();

        behindFollow();
        buildGhost(); // the dabs not on the GPU yet, drawn as a preview (predictive strokes)
        screenFirstAgainFrame();
        screenFirstShow();
        // dense textured meshes: ready the area under the hovering Paint brush (PanelPbr.cpp); not while the solver
        // thread owns the mesh
        if (!solverBusy()) prewarmTexturePaint();
        const auto syncStart = std::chrono::steady_clock::now();
        // Still and not sculpting: bring the motion proxies a stroke made stale up to date, so the next orbit starts
        // with them (on slow cores building them as the orbit starts hitched it).
        perf_.proxyPrebuild = uiPrefs_.fastNavigation && !perf_.movingNow && !doc_.sculptor.strokeActive() &&
                              dabQueue_.empty() && !strokeFinishing_ && !solverBusy();
        renderer_.setProxyPrebuild(perf_.proxyPrebuild);
        stepBrushList(); // the brush search's owner list, 4 ms a frame while nothing else runs (core/BVH.h)
        updateFocusDetail(); // a streamed micro level: promote what the camera and brush need, before the upload
        const auto sceneStart = std::chrono::steady_clock::now();
        const size_t levelsBefore = renderer_.coarseMadeOnMain();
        syncScene();
        coarseUnderPen_ += picture_ && renderer_.coarseMadeOnMain() != levelsBefore;
        syncMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sceneStart).count();
        mark();
        notePerformanceFrame(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - syncStart).count());
        splitSync(); // Split view: fixed lenses hold, aspects follow the panes (before the view is compared for motion)
        const int samples = viewSamples();
        renderSettings_.motionProxy = perf_.proxyNow; // big meshes draw their lighter proxy while the view moves
        noteStillness();
        applyViewEffects();
        renderSettings_.materialTint = materialTintFor(doc_.paintColor); // (Color > Colour tints the material)
        renderSettings_.resolutionScale = float(uiPrefs_.viewResolution) / 100.0f; // (#80; only the window's view)
        renderSettings_.glassRefraction = uiPrefs_.glassRefraction;
        if (perf_.movingNow) // while the view moves, the floor tier draws fewer pixels; full resolution when it stops
            renderSettings_.resolutionScale = std::min(renderSettings_.resolutionScale, turbo_ ? std::min(motionResolution(), 0.75f) : motionResolution());
        hardwareProfileDrawStart();
        renderer_.setPictureWanted(screenFirstOn());
        cardAheadSoon();
        renderer_.setPictureAhead(screenFirstAhead(), screenFirstSoon());
        screenFirstWaiting();
        renderer_.setViewMayStand(!perf_.movingNow && (!pictureWaiting_.empty() || afterLiftBusy())); // (at rest, a stroke on its way: the frames go on for it alone)
        noteDragTwice();
        drawSceneViews(fbW, fbH, samples); // the view, or both panes of a split view (SplitView.cpp)
        undoFrameDrawn(fbW, fbH, samples);
        if (static const bool watch = std::getenv("SF_AFTER_LIFT_FRAMES") != nullptr; watch) afterLiftWatch();
        if (pictureFrame_ == PictureFrame::Asked) pictureFrame_ = PictureFrame::Drawn, redrawIn(0.0);
        pictureBackDrawn_ = true;
        if (std::exchange(viewShotAsked_, false))
            if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) screenFirstShot(to, 6);
        // (SF_PICTURE_SHOTS: the mesh once it has stood still for a while, then once more when the view has turned)
        if (screenFirstShots_ > 0 && screenFirst_ == ScreenFirst::Off) {
            const bool same = camera_.view() == screenFirstCamera_.view();
            if (screenFirstShots_ < 100 && same && ++screenFirstShots_ == 40) screenFirstShot(std::getenv("SF_PICTURE_SHOTS"), 2), screenFirstShots_ = 100;
            else if (screenFirstShots_ >= 100 && !same && ++screenFirstShots_ == 140) screenFirstShot(std::getenv("SF_PICTURE_SHOTS"), 3), screenFirstShots_ = 0;
            else if (screenFirstShots_ < 50 && !same && !pictureStrokes_.empty()) screenFirstShot(std::getenv("SF_PICTURE_SHOTS"), 4), screenFirstShots_ = 50; // (turned before the mesh has the strokes)
            else if (screenFirstShots_ >= 50 && screenFirstShots_ < 100 && !same && pictureStrokes_.empty() && ++screenFirstShots_ == 90) screenFirstShot(std::getenv("SF_PICTURE_SHOTS"), 5), screenFirstShots_ = 0;
        }
        if (snapshotEnv && *snapshotEnv && (sm.moving || sm.releasing)) {
            // Three points of the stroke, and the end (the frame the last dab reached the screen).
            const double u = sm.moving ? (seconds() - sm.start) / double(options_.measureStroke) : 2.0;
            const bool last = sm.releasing && !doc_.sculptor.strokeActive();
            if ((sm.snapshots < 3 && u >= 0.3 * (sm.snapshots + 1)) || (last && sm.snapshots < 4)) {
                sm.snapshots = last ? 4 : sm.snapshots + 1;
                const Renderer::Viewport v = canvasViewport(fbW, fbH);
                Image img;
                img.width = v.w > 0 ? v.w : fbW;
                img.height = v.h > 0 ? v.h : fbH;
                img.rgba.resize(size_t(img.width) * size_t(img.height) * 4);
                gl::ReadPixels(v.w > 0 ? v.x : 0, v.w > 0 ? v.y : 0, img.width, img.height, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
                for (int y = 0; y < img.height / 2; ++y) // (GL rows are bottom-up)
                    std::swap_ranges(img.rgba.begin() + std::ptrdiff_t(size_t(y) * img.width * 4),
                                     img.rgba.begin() + std::ptrdiff_t(size_t(y + 1) * img.width * 4),
                                     img.rgba.begin() + std::ptrdiff_t(size_t(img.height - 1 - y) * img.width * 4));
                std::string error;
                img.savePng(std::string(snapshotEnv) + "-" + std::to_string(sm.snapshots) + ".png", error);
            }
        }
        renderSettings_.motionProxy = false; // (other renders, e.g. project thumbnails, draw in full)
        renderSettings_.resolutionScale = 1.0f;
        mark();
        // SF_UI_PROBE=1, the first 20 s of a run: five pixels at the window's edges (where the shell draws) before and after the UI is
        // drawn. A frame in which the UI did not reach the screen (one frame of the 3D view alone, seen on Windows with no
        // sign in the draw data) shows them unchanged: logged with the framebuffer the UI went to.
        // (SF_UI_PROBE=1 only: ten reads of the frame buffer wait for the GPU, which the frame's timing must not pay by default)
        static const bool probeEnabled = std::getenv("SF_UI_PROBE") != nullptr;
        const bool probeUi = probeEnabled && SDL_GetTicks() < 20000 && fbW > 16 && fbH > 16;
        GLint readFboBefore = 0;
        const int probeAt[5][2] = {{3, fbH - 4}, {fbW - 4, fbH - 4}, {3, 3}, {fbW - 4, 3}, {fbW / 2, fbH - 4}};
        GLubyte probeBefore[5][4] = {}, probeAfter[5][4] = {};
        if (probeUi) {
            gl::GetIntegerv(0x8CAA, &readFboBefore); // (GL_READ_FRAMEBUFFER_BINDING: put back below)
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            for (int k = 0; k < 5; ++k) gl::ReadPixels(probeAt[k][0], probeAt[k][1], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeBefore[k]);
        }
        captureGlassBackdrop(fbW, fbH);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (probeUi) {
            for (int k = 0; k < 5; ++k) gl::ReadPixels(probeAt[k][0], probeAt[k][1], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeAfter[k]);
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(readFboBefore));
            bool unchanged = true;
            for (int k = 0; k < 5; ++k) unchanged = unchanged && std::memcmp(probeBefore[k], probeAfter[k], 4) == 0;
            constexpr GLenum kDrawFramebufferBinding = 0x8CA6, kViewport = 0x0BA2; // (GL_DRAW_FRAMEBUFFER_BINDING, GL_VIEWPORT)
            GLint drawFbo = -1, viewport[4] = {};
            gl::GetIntegerv(kDrawFramebufferBinding, &drawFbo);
            gl::GetIntegerv(kViewport, viewport);
            if (unchanged || drawFbo != 0) {
                const ImDrawData* dd = ImGui::GetDrawData();
                SDL_Log("UI not on the frame (frame %d, %.3f s): edge pixels unchanged by the UI draw %d, draw framebuffer %d, viewport %d,%d %dx%d, "
                        "window %dx%d, draw data: %d lists, %d vertices, display %.0fx%.0f, GL error 0x%x",
                        ImGui::GetFrameCount(), double(SDL_GetTicks()) * 1e-3, unchanged ? 1 : 0, int(drawFbo), viewport[0], viewport[1], viewport[2],
                        viewport[3], fbW, fbH, dd ? dd->CmdListsCount : -1, dd ? dd->TotalVtxCount : -1, dd ? double(dd->DisplaySize.x) : 0.0,
                        dd ? double(dd->DisplaySize.y) : 0.0, unsigned(gl::GetError()));
            }
        }
        hardwareProfileFrameEnd();
        if (proof_) proofBeforeSwap(fbW, fbH); // Help > Benchmark: timing, video capture, the scripted pointer
        if (take_) takeBeforeSwap(fbW, fbH);   // --benchmark-script: the same for a take
        // CPU and GPU overlap: the GPU draws this frame while the CPU builds the next. At most one frame in flight
        // (the input lag doesn't grow): the last frame's GPU work is done before this one is shown.
        waitLastFrame();
#ifdef SF_IOS
        // (iPadOS shows the renderbuffer bound at the swap: SDL's view's own, not a view target's the renderer left bound)
        gl::BindRenderbuffer(GL_RENDERBUFFER, GLuint(SDL_GetNumberProperty(SDL_GetWindowProperties(window_),
                                                                           SDL_PROP_WINDOW_UIKIT_OPENGL_RENDERBUFFER_NUMBER, 0)));
#endif
        SDL_GL_SwapWindow(window_);
        if (std::exchange(heavyOpenDrawn_, false)) ++heavyOpenFrames_;
        if (mainWindowHidden_) revealMainWindow(); // the first frame is on the window: show it, the splash goes
        lastFrameFence_ = gl::FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        gl::Flush(); // (to the GPU now: an offscreen swap sends nothing)
        drawPanelWindows(false); // panels in windows of their own (PanelWindows.cpp), after the main window's swap
        mark();
        if (phases == 7) // (Help > Benchmark splits each phase's frames by these)
            for (int k = 0; k < 6; ++k) frameSplitMs_[k] = phase[k + 1] - phase[k];
        if (frameLogMs >= 0.0) { // (a big undo, redo or Move: how long its shading took to follow)
            const bool waits = renderer_.microLiveClusters() > 0;
            if (std::exchange(shadingWaits, waits) && !waits)
                SDL_Log("shading caught up %.0f ms after the edit, in %zu frames", renderer_.microLiveWait().ms, renderer_.microLiveWait().frames);
        }
        if (phases == 7 && frameLogMs >= 0.0) {
            // A streamed Micro level (Focus Detail) adds its main-thread parts and the coarse shading still waiting (#184's
            // freeze: SF_FRAME_LOG=100 for the reporter's log). (Taken every frame, so a slow frame shows its own; not while
            // Help > Benchmark runs, which takes them itself.)
            double f[MicroFocus::kParts] = {};
            const bool focus = !proof_ && doc_.mesh.micro && doc_.mesh.micro->focus;
            if (focus) renderer_.takeFocusSplit(f);
            if (phase[6] - phase[0] > frameLogMs) {
                SDL_Log("frame %.1f ms: events %.1f, dabs %.1f, UI %.1f, ghost + sync %.1f, draw %.1f, UI draw + swap %.1f",
                        phase[6] - phase[0], phase[1] - phase[0], phase[2] - phase[1], phase[3] - phase[2], phase[4] - phase[3],
                        phase[5] - phase[4], phase[6] - phase[5]);
                for (const framespans::Entry& e : framespans::frame)
                    if (e.ms >= framespans::kLeast) SDL_Log("span %*s%s %.1f", 2 * e.depth, "", e.name, e.ms);
                if (focus)
                    SDL_Log("frame micro: promote %.1f, coarse %.1f, records %.1f, shade coarse %.1f, pages %.1f, shade pages %.1f, "
                            "whole %.1f ms; %zu tiles waiting for shading%s",
                            doc_.mesh.micro->focus->lastUpdateMs(), f[0], f[1], f[2], f[3], f[4], f[5], renderer_.microPendingCoarse(),
                            doc_.sculptor.strokeActive() ? ", stroking" : "");
            }
        }
        if (phases == 7 && perftrace::on()) tracePerfFrame(phase); // Help > Record a performance trace
        ++framesDrawn;
        if (measuring) cpuInFrames += processCpuSeconds() - cpuFrameStart;
        {
            const double frameNow = seconds();
            static double lastSwap = 0.0;
            if (lastSwap > 0.0) frameSeconds_ = frameSeconds_ * 0.9 + std::min(0.1, frameNow - lastSwap) * 0.1;
            lastSwap = frameNow;
        }
        if (sm.started && sm.firstSurfaceMs == 0.0 && !sm.dabs.empty()) sm.firstSurfaceMs = (seconds() - sm.pressAt) * 1000.0;
        if (sm.started && !sm.moving && !sm.releasing && sm.pressMs == 0.0) { // the press is on screen: start moving round the circle
            sm.moving = true;
            sm.pressMs = (seconds() - sm.start) * 1000.0;
            sm.start = sm.lastFrame = seconds();
        } else if (sm.moving) {
            const double now = seconds();
            sm.maxFrame = std::max(sm.maxFrame, now - sm.lastFrame);
            sm.sumFrames += now - sm.lastFrame;
            sm.frameTimes.push_back(now - sm.lastFrame);
            sm.lastFrame = now;
            ++sm.frames;
            if (!sm.dabs.empty()) { // how far round the circle the brush is behind the pointer, on screen now
                const double pointer = std::fmod(sm.angle, 2.0 * 3.14159265358979); // where the pointer was sent
                const glm::vec2 d = sm.dabs.back();
                double behind = pointer - std::atan2(double(d.y - sm.cy), double(d.x - sm.cx));
                behind = std::remainder(behind, 2.0 * 3.14159265358979);
                const double px = std::abs(behind) * double(sm.r);
                sm.maxLag = std::max(sm.maxLag, px);
                sm.sumLag += px;
                ++sm.lagSamples;
                const glm::vec2 h = ghostHeadValid_ ? ghostHead_ : d; // the preview's head (or the surface's)
                double ahead = pointer - std::atan2(double(h.y - sm.cy), double(h.x - sm.cx));
                const double hpx = std::abs(std::remainder(ahead, 2.0 * 3.14159265358979)) * double(sm.r);
                sm.maxPreviewLag = std::max(sm.maxPreviewLag, hpx);
                sm.sumPreviewLag += hpx;
            }
        }
        lastKey = frameKey(); // what this frame changed is on screen already
        draw = continuous || wantsFrames(seconds());
        if (logRedraw && draw && !continuous)
            SDL_Log("redraw: keep drawing (input %d, drag %d, busy %d, view moved %d)", int(seconds() < activeUntil_),
                    int(drag_ != Drag::None), int(backgroundBusy()), int(perf_.framesStill < 10));
    }
    finishProject();
    if (take_) return takeExitCode_;
    if (options_.benchmark && proofFailed()) return 1; // (--benchmark-pack: a scene that wouldn't build)
    return options_.benchmark && proofSkippedScenes() ? 2 : 0; // (--benchmark: a scene skipped for memory)
}

// #105: the window on its display's usable area at the display's scale. A Windows laptop at 150-200 % opened the
// 1600x960 window stored at 100 % (or by older versions) 800-1067 logical px wide, the shelves past its right edge.
void App::fitWindowToDisplay(const WindowState& saved) {
    const SDL_Point corner{saved.x + 100, saved.y + 10}; // (loadWindowState: a display shows this much of it)
    const SDL_DisplayID display = saved.placed ? SDL_GetDisplayForPoint(&corner) : SDL_GetDisplayForWindow(window_);
    SDL_Rect usable;
    if (!display || !SDL_GetDisplayUsableBounds(display, &usable)) return;
    const float scale = automaticUiScale(SDL_GetDisplayContentScale(display), SDL_GetWindowPixelDensity(window_), float(usable.w),
                                         float(usable.h));
    WindowBorders b;
    if (!SDL_GetWindowBordersSize(window_, &b.top, &b.left, &b.bottom, &b.right) || b.top <= 0)
        b = {int(32.0f * scale), 0, 0, 0}; // not shown yet (X11): about a title bar
    const WindowFit fit = fitWindow({saved.x, saved.y, saved.w, saved.h}, saved.stored, saved.placed, saved.scale,
                                    {usable.x, usable.y, usable.w, usable.h}, b, scale);
    SDL_SetWindowSize(window_, fit.rect.w, fit.rect.h);
    SDL_SetWindowPosition(window_, fit.rect.x, fit.rect.y);
    if (fit.maximize && !saved.fullscreen) SDL_MaximizeWindow(window_);
}

// The UI scale (Preferences > Interface > UI scale, #87). Automatic follows the window's display: on Windows
// (per-monitor DPI v2) and with X11's Xft.dpi that is the content scale, and moving the window to a monitor at another
// scale sends SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED. Tests and videos size the UI for their frame instead.
float App::baseUiScale() const {
    float automatic = 1.0f;
    if (displayScaleOverride_ > 0.0f) automatic = displayScaleOverride_; // UI tests: display_scale
    else if (!options_.recordPath.empty() || !options_.uiTest.empty()) automatic = float(options_.height) / 900.0f;
    else if (window_) {
        int pw = 0, ph = 0;
        SDL_GetWindowSizeInPixels(window_, &pw, &ph);
        automatic = automaticUiScale(SDL_GetWindowDisplayScale(window_), SDL_GetWindowPixelDensity(window_), float(pw), float(ph));
#if !defined(__ANDROID__) && !defined(SF_IOS)
        if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_))) { // the display's class (displayClassFactor)
            const float shortPx = float(std::min(mode->w, mode->h)) * (mode->pixel_density > 0.0f ? mode->pixel_density : 1.0f);
            const float content = SDL_GetWindowDisplayScale(window_);
            automatic *= displayClassFactor(shortPx / (content > 0.0f ? content : 1.0f));
        }
#endif
    }
    if (touchDisplay_.w > 0) { // UI tests (touch_display): an Android device's density and pixel size, whatever the window is
        automatic = touchUiScale(displayScaleOverride_ > 0.0f ? displayScaleOverride_ : 1.0f, float(touchDisplay_.w), float(touchDisplay_.h));
    }
    return resolveUiScale(uiScalePreference(), automatic);
}

// Menu size (owner 12-09, "people should be able to adjust the size of the menus"): the scale the UI is built at times the chosen 70-130 %.
// A phone (short side under kPhoneShortSide logical px at the base scale) tops out at 110 %.
bool App::menuSizeIsPhone() const {
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    return std::min(view.x, view.y) / std::max(baseUiScale(), 0.01f) < shell::kPhoneShortSide;
}
int App::menuSizeMax() const { return menuSizeIsPhone() ? kMenuSizePhoneMax : kMenuSizeMax; }
int App::menuSizePct() const {
    const int pct = uiPrefs_.menuSize > 0 ? uiPrefs_.menuSize : kMenuSizeNormal; // (the default for every screen class: Normal)
    return std::clamp(pct, kMenuSizeMin, menuSizeMax());
}
void App::setMenuSize(int pct) {
    uiPrefs_.menuSize = pct <= 0 || pct == kMenuSizeNormal ? 0 : std::clamp(pct, kMenuSizeMin, menuSizeMax());
    requestUiScale();
}
float App::targetUiScale() const {
    const float base = baseUiScale();
    const int pct = menuSizePct();
    return menuSizedScale(base, pct);
}

// The display's name and its size in physical pixels (its mode's size times its pixel density: 3840x2160 for a 4K
// monitor whether Windows runs it at 150 % or macOS at 2x), so the key is the monitor's, not the window's.
std::string App::displayScaleKey() const {
    if (!window_) return "";
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    if (!display) return "";
    int w = 0, h = 0;
    if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display); mode && mode->w > 0 && mode->h > 0) {
        const float d = mode->pixel_density > 0.0f && std::isfinite(mode->pixel_density) ? mode->pixel_density : 1.0f;
        w = int(std::lround(mode->w * d));
        h = int(std::lround(mode->h * d));
    } else {
        SDL_Rect bounds{};
        if (!SDL_GetDisplayBounds(display, &bounds)) return "";
        w = bounds.w;
        h = bounds.h;
    }
    return sf::displayScaleKey(SDL_GetDisplayName(display), w, h);
}

float App::uiScalePreference() const {
    const std::string key = displayScaleKey();
    return key.empty() ? uiPrefs_.uiScale : displayScaleFor(uiPrefs_.uiScaleByDisplay, key, uiPrefs_.uiScale);
}

void App::setUiScalePreference(float scale) {
    scale = scale > 0.0f ? std::clamp(scale, kMinUiScale, kMaxUiScale) : 0.0f;
    uiPrefs_.uiScale = scale;
    if (const std::string key = displayScaleKey(); !key.empty()) setDisplayScale(uiPrefs_.uiScaleByDisplay, key, scale);
    requestUiScale();
}

// Live, between frames (the atlas can't change inside one): the fonts rasterised again at the new size, the style
// rebuilt from scratch (applyLook), and the shell lays itself out at uiScale_ on the next frame.
void App::applyUiScale() {
    uiScaleDirty_ = false;
    const float scale = targetUiScale();
    if (fontsLanguage_ != language()) glyphs::discardPending(); // (its own glyphs come with the new atlas)
    const bool newGlyphs = glyphs::resolve(language() == Language::TraditionalChinese);
    const bool rescale = uiScaleChanged(uiScale_, scale);
    const bool redensity = uiScaleChanged(fontDensity_, targetFontDensity(scale)); // (a Retina display, or off it)
    if (!rescale && !redensity && !newGlyphs && fontsLanguage_ == language()) return;
    if (rescale) SDL_Log("UI scale %.0f%%", double(scale * 100.0f));
    uiScale_ = scale;
    ImGui::GetIO().Fonts->Clear();
    buildUiFonts(scale);
    if (ImGui::GetIO().BackendRendererUserData) ImGui_ImplOpenGL3_DestroyFontsTexture(); // the next NewFrame uploads it
    applyLook();
}

float App::targetFontDensity(float scale) const {
    float density = 1.0f;
    if (pixelDensityOverride_ > 0.0f) density = pixelDensityOverride_; // UI tests: pixel_density
    else if (window_) density = SDL_GetWindowPixelDensity(window_);
    return fontRasterDensity(scale, density);
}

// The window changed shape under the hands (an iPad or a tablet turned, split screen): what is bound to the old shape ends
// now. A stroke or a drag in flight finishes as a lift would (its undo step stays whole), the fingers and a held pop-up of
// the stroke are let go (their lifts may land in the new geometry as a different gesture), the system's framebuffer is read
// again (the drawable is rebuilt for the new size), and the UI scale is asked for again (it follows the window on a touch
// screen). The model, the camera, the undo history and any open window or pop-up stay.
void App::windowTurned() {
    if (drag_ != Drag::None) onMouseUp();
    if (strokePopup_.held) closeStrokePopup();
    if (radial_.hold != RadialHold::None) closeRadialMenu();
    touchReset();
#ifdef SF_IOS
    if (const Sint64 fb = SDL_GetNumberProperty(SDL_GetWindowProperties(window_), SDL_PROP_WINDOW_UIKIT_OPENGL_FRAMEBUFFER_NUMBER, 0))
        gl::setWindowFramebuffer(GLuint(fb));
#endif
    requestUiScale();
    logWindowGeometry();
    updateCameraAspect(); // (the turned view's shape, before the model is framed into it)
    fitStartView(true);
    redrawIn(0.0);
}

#ifdef SF_IOS
// The owner's iPad after minimising and coming back (IMG_0006): SDL had put its view at the portrait shape (1024x1366 pt) in the
// top-left of the landscape window, black to the right and the 3D view cut at the bottom (IosDocumentPicker.mm iosFitViewToWindow).
// Checked every frame and event: the view's size is the UIWindow's again, and the layout follows it like after a turn.
void App::fitViewToWindow() {
    if (window_ && !windowHidden_ && !inBackground_ && dialogs::iosFitViewToWindow(window_)) windowTurned();
}
#endif

// A floating window whose focused field the on-screen keyboard covers goes up until the field is clear of it (SDL no longer
// slides the whole view, which moved the safe area and made the shell flip panels: SoftKeyboard.h). Panels of the shell stay.
void App::liftFieldOverKeyboard() {
    const ImGuiContext& g = *GImGui;
    if (!g.PlatformImeData.WantVisible || !g.ActiveIdWindow) return;
    const float top = softkb::keyboardTop(window_);
    if (top <= 0.0f) return;
    ImGuiWindow* w = g.ActiveIdWindow->RootWindow;
    if (!w || (w->Flags & ImGuiWindowFlags_NoBringToFrontOnFocus)) return;
    float bottom = g.PlatformImeData.InputPos.y + g.PlatformImeData.InputLineHeight;
    if (signinTyping()) bottom = std::max(bottom, signinBoxBottom_); // (the member-code box: its button clears it too)
    const float lift = softkb::liftFor(bottom, top, 12.0f * uiScale_, w->Pos.y, safeInsets().t);
    if (lift < 0.5f) return;
    ImGui::SetWindowPos(w, ImVec2(w->Pos.x, w->Pos.y - lift));
    redrawIn(0.0);
}

void App::requestUiScale() {
    uiScaleDirty_ = true;
    redrawIn(0.0);
}

// Noto Sans CJK TC, SC, JP and KR (SIL OFL), each cut down to its table's characters (tools/i18n/subset_cjk_font.py), merged
// into the font added just before: in Traditional Chinese all of TC, in Simplified Chinese all of SC (mainland glyph
// shapes), in Japanese all of JP, in Korean all of KR. Otherwise only the languages' own names (繁體中文, 简体中文, 日本語,
// 한국어: the Preferences buttons) are merged, so the atlas stays Latin-sized. Russian needs no extra font: Inter has
// Cyrillic, merged from the same Inter (SemiBold for a bold font) in a Russian interface, and only the letters of
// Русский otherwise.
void App::mergeCjkFont(float px, bool bold) {
    // CJK punctuation, full-width forms and the unified ideographs; the subset has only what the table uses.
    static const ImWchar kCjkRanges[] = {0x2000, 0x206F, 0x3000, 0x30FF, 0x4E00, 0x9FFF, 0xFF00, 0xFFEF, 0};
    static const ImWchar kHangulRanges[] = {0x2000, 0x206F, 0x3000, 0x303F, 0x3130, 0x318F, 0xAC00, 0xD7AF, 0xFF00, 0xFFEF, 0};
    static const ImWchar kTraditionalName[] = {0x4E2D, 0x4E2D, 0x6587, 0x6587, 0x7E41, 0x7E41, 0x9AD4, 0x9AD4, 0}; // 中文繁體
    static const ImWchar kSimplifiedName[] = {0x4E2D, 0x4E2D, 0x4F53, 0x4F53, 0x6587, 0x6587, 0x7B80, 0x7B80, 0};  // 中体文简
    static const ImWchar kJapaneseName[] = {0x65E5, 0x65E5, 0x672C, 0x672C, 0x8A9E, 0x8A9E, 0};                     // 日本語
    static const ImWchar kKoreanName[] = {0xAD6D, 0xAD6D, 0xC5B4, 0xC5B4, 0xD55C, 0xD55C, 0};                       // 한국어
    static const ImWchar kCyrillic[] = {0x0400, 0x04FF, 0};
    static const ImWchar kRussianName[] = {0x0420, 0x0420, 0x0438, 0x043A, 0x0441, 0x0441, 0x0443, 0x0443, 0};     // Русский
    auto merge = [px](const unsigned char* data, unsigned long long size, const ImWchar* ranges) {
        ImFontConfig cjk;
        cjk.MergeMode = true;
        cjk.FontDataOwnedByAtlas = false;
        cjk.OversampleH = 1; // dense glyphs: oversampling only grows the atlas
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(data), int(size), px, &cjk, ranges);
    };
    {
        ImFontConfig cyr;
        cyr.MergeMode = true;
        cyr.FontDataOwnedByAtlas = false;
        cyr.OversampleH = 2; // the same as the Latin it sits beside
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char*>(bold ? assets::fontSemiBold : assets::fontRegular),
            int(bold ? assets::fontSemiBold_size : assets::fontRegular_size), px, &cyr,
            fontsLanguage_ == Language::Russian ? kCyrillic : kRussianName);
    }
    // The interface's own face first: a codepoint both have (中文) keeps the glyph merged first.
    const bool traditional = fontsLanguage_ == Language::TraditionalChinese;
    const bool simplified = fontsLanguage_ == Language::SimplifiedChinese;
    const bool japanese = fontsLanguage_ == Language::Japanese;
    const bool korean = fontsLanguage_ == Language::Korean;
    if (japanese) merge(assets::fontCjkJp, assets::fontCjkJp_size, kCjkRanges);
    if (simplified) merge(assets::fontCjkSc, assets::fontCjkSc_size, kCjkRanges);
    if (korean) merge(assets::fontCjkKo, assets::fontCjkKo_size, kHangulRanges);
    merge(assets::fontCjk, assets::fontCjk_size, traditional ? kCjkRanges : kTraditionalName);
    if (!simplified) merge(assets::fontCjkSc, assets::fontCjkSc_size, kSimplifiedName);
    if (!japanese) merge(assets::fontCjkJp, assets::fontCjkJp_size, kJapaneseName);
    if (!korean) merge(assets::fontCjkKo, assets::fontCjkKo_size, kKoreanName);
    glyphs::merge(px); // what people typed that the bundled fonts lack, from the system's fonts (UserGlyphs.h)
}

// Every font the UI uses, rasterised at `scale` for crisp text (Dear ImGui 1.91 has no dynamic font sizes).
void App::buildUiFonts(float scale) {
    ImGuiIO& io = ImGui::GetIO();
    fontsLanguage_ = language();
    { // the bundled fonts a typed character is looked for in first: the interface's Chinese face, then Inter
        const bool tc = fontsLanguage_ == Language::TraditionalChinese;
        const bool jp = fontsLanguage_ == Language::Japanese;
        const bool ko = fontsLanguage_ == Language::Korean;
        const glyphs::Embedded embedded[] = {{ko ? assets::fontCjkKo : jp ? assets::fontCjkJp : tc ? assets::fontCjk : assets::fontCjkSc,
                                              size_t(ko ? assets::fontCjkKo_size : jp ? assets::fontCjkJp_size : tc ? assets::fontCjk_size : assets::fontCjkSc_size)},
                                             {tc ? assets::fontCjkSc : assets::fontCjk, size_t(tc ? assets::fontCjkSc_size : assets::fontCjk_size)},
                                             {assets::fontRegular, size_t(assets::fontRegular_size)}};
        glyphs::install(embedded, 3, !options_.uiTest.empty());
    }
    const bool recording = !options_.recordPath.empty() || !options_.uiTest.empty();
    // Inter (SIL OFL), embedded in the binary. Rasterised at the final size for crisp text.
    ImFontConfig fontConfig;
    fontConfig.FontDataOwnedByAtlas = false;
    fontConfig.OversampleH = 2;
    fontRegular_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontRegular), int(assets::fontRegular_size),
                                                  15.0f * scale, &fontConfig);
    // Lucide icons (ISC/MIT) merged into the UI font, so ICON_LC_* strings work in any label.
    {
                ImFontConfig icons;
        icons.MergeMode = true;
        icons.PixelSnapH = true;
        icons.FontDataOwnedByAtlas = false;
        icons.GlyphMinAdvanceX = 15.0f * scale;
        icons.GlyphOffset = ImVec2(0, 2.0f * scale);
        io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontLucide), int(assets::fontLucide_size),
                                       15.0f * scale, &icons, kUsedIconRanges);
        mergeCjkFont(15.0f * scale);
    }
    // Shell fonts: 12 px captions and 10 px right-shelf labels (with icons), large shelf icons, SemiBold titles.
    {
        auto addIcons = [&](float size, bool bold = false) {
                        ImFontConfig icons;
            icons.MergeMode = true;
            icons.PixelSnapH = true;
            icons.FontDataOwnedByAtlas = false;
            icons.GlyphMinAdvanceX = size * scale;
            icons.GlyphOffset = ImVec2(0, size * 0.13f * scale);
            io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontLucide), int(assets::fontLucide_size),
                                           size * scale, &icons, kUsedIconRanges);
            mergeCjkFont(size * scale, bold);
        };
        fontSmall_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontRegular),
                                                    int(assets::fontRegular_size), 12.0f * scale, &fontConfig);
        addIcons(12.0f);
        fontTiny_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontRegular),
                                                   int(assets::fontRegular_size), 10.5f * scale, &fontConfig);
        mergeCjkFont(10.5f * scale);
        fontBold_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontSemiBold),
                                                   int(assets::fontSemiBold_size), 15.0f * scale, &fontConfig);
        addIcons(15.0f, true);
                ImFontConfig big;
        big.PixelSnapH = true;
        big.FontDataOwnedByAtlas = false;
        fontIcons_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontLucide), int(assets::fontLucide_size),
                                                    20.0f * scale, &big, kUsedIconRanges);
    }
    { // JetBrains Mono (SIL OFL) for the looks (Preferences > Interface > Look), with the icons and box drawing.
        static const ImWchar kMonoRanges[] = {0x0020, 0x00FF, 0x2010, 0x2027, 0x2190, 0x21FF, 0x2500, 0x259F, 0x25A0, 0x25FF, 0};
                auto addMono = [&](const unsigned char* data, unsigned long long size, float px) {
            ImFont* f = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(data), int(size), px * scale, &fontConfig, kMonoRanges);
            ImFontConfig icons;
            icons.MergeMode = true;
            icons.PixelSnapH = true;
            icons.FontDataOwnedByAtlas = false;
            icons.GlyphMinAdvanceX = px * scale;
            icons.GlyphOffset = ImVec2(0, px * 0.13f * scale);
            io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontLucide), int(assets::fontLucide_size), px * scale,
                                           &icons, kUsedIconRanges);
            mergeCjkFont(px * scale);
            return f;
        };
        fontMono_ = addMono(assets::fontMono, assets::fontMono_size, 15.0f);
        fontMonoSmall_ = addMono(assets::fontMono, assets::fontMono_size, 12.0f);
        fontMonoTiny_ = addMono(assets::fontMono, assets::fontMono_size, 10.5f);
        fontMonoBold_ = addMono(assets::fontMonoBold, assets::fontMonoBold_size, 15.0f);
        fontInterSmall_ = fontSmall_;
        fontInterTiny_ = fontTiny_;
        fontInterBold_ = fontBold_;
        theme::fonts = {fontMono_, fontMonoSmall_, fontMonoBold_};
    }
    { // The support card's display sizes (PanelSupportCard.cpp): Latin only, so the atlas grows by a few glyphs.
        static const ImWchar kCardRanges[] = {0x0020, 0x00FF, 0x2014, 0x2014, 0x2019, 0x2019, 0x2026, 0x2026, 0};
        fontCardTitle_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontSemiBold),
                                                        int(assets::fontSemiBold_size), 40.0f * scale, &fontConfig, kCardRanges);
        fontCardHead_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontSemiBold),
                                                       int(assets::fontSemiBold_size), 21.0f * scale, &fontConfig, kCardRanges);
        fontCardBody_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontRegular),
                                                       int(assets::fontRegular_size), 16.5f * scale, &fontConfig, kCardRanges);
    }
    addHelpFonts(scale); // Ctrl-help titles (Inter SemiBold) and the console (ProggyClean)
    guide_.addFonts(scale); // User Guide headings
    if (recording) { // the demo captions, sized for the video
        fontCaption_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontSemiBold),
                                                      int(assets::fontSemiBold_size), float(options_.height) * 0.042f,
                                                      &fontConfig);
        fontCaptionSub_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(assets::fontRegular),
                                                         int(assets::fontRegular_size), float(options_.height) * 0.024f,
                                                         &fontConfig);
    }
    // At the window's pixel density (Retina, a scaled Wayland output): the same sizes in logical px, the glyphs drawn
    // with as many texels as the screen has pixels. Every font above, the help, guide and typed-glyph ones included.
    fontDensity_ = targetFontDensity(scale);
    io.Fonts->Flags |= ImFontAtlasFlags_NoPowerOfTwoHeight; // (GL 3 takes any height; rounding up wasted up to half)
    for (ImFontConfig& src : io.Fonts->Sources) {
        src.RasterizerDensity = fontDensity_;
        if (fontDensity_ >= 2.0f) src.OversampleH = 1; // the density already places glyphs finely; 2x more only grows the atlas
    }
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

#ifdef SF_IOS
// The iPad's window minimised (the first swipe up: the card shrinks to the app switcher), hidden or with no pixels: no
// frames and no GL calls until it is shown again (WindowVisibility.h). It is no WILL_ENTER_BACKGROUND, but iPadOS ends an
// app that still draws then; the sculpt is saved like in the background.
void App::windowVisibilityEvent(const SDL_Event& event) {
    if (event.type < SDL_EVENT_WINDOW_FIRST || event.type > SDL_EVENT_WINDOW_LAST || !window_ ||
        event.window.windowID != SDL_GetWindowID(window_))
        return;
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    const bool away = (SDL_GetWindowFlags(window_) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) != 0;
    switch (visibility::afterWindowEvent(event.type, w, h)) {
    case visibility::Change::Hidden:
        if (!windowHidden_ && !inBackground_) saveForBackground();
        windowHidden_ = true;
        break;
    case visibility::Change::Shown:
        if (!away) {
            const bool back = windowHidden_;
            windowHidden_ = false;
            setPerfSessionAsleep(false);
            // Back in front (also from the App Store's own window). SDL hands DID_ENTER_FOREGROUND to event watchers only, never to
            // the queue our loop reads, so that case below is not reached here.
            if (back) storeForeground(true);
        }
        break;
    case visibility::Change::None:
        break;
    }
}
#endif

bool App::saveForBackground() {
    // Android and iPadOS may end a background app without a word: the sculpt and the preferences are saved now, not in
    // the next autosave interval (the restore offer brings the sculpt back at the next start).
    touchReset();
    bool done = true;
    if (strokesWaiting() || strokeInHand()) { // (tickProject skips an autosave during a stroke: here there may be no next one)
        const Uint64 start = SDL_GetTicksNS();
        done = settleStrokes();
        SDL_Log("To the background: %s for the strokes after %.0f ms", done ? "waited" : "gave up waiting", double(SDL_GetTicksNS() - start) * 1e-6);
    }
    autosaveTimer_ = std::max(autosaveTimer_, float(std::max(autosaveMinutes_, 1)) * 60.0f);
    autosaveRevision_ = ~uint64_t(0);
    tickProject(0.0f);
    setPerfSessionAsleep(true);
    autosavePrefs(true);
    // The marker lets the next start restore without a word, so only when the recovery file holds the work as it is now (written just
    // above: its revision is set). Else the older file there must be asked about: a stroke that never ended, a full disk, autosave off.
    const bool kept = done && (!doc_.dirty() || autosaveRevision_ != ~uint64_t(0));
    if (kept) markBackgroundSaved();
    else if (std::error_code ec; !prefDir_.empty()) std::filesystem::remove(pathFromUtf8(prefDir_ + "background_saved"), ec);
    return kept;
}

void App::handleEvent(const SDL_Event& event) {
    SF_SPAN("event");
#ifdef SF_IOS
    windowVisibilityEvent(event);
    fitViewToWindow(); // (the keyboard, a return from the app switcher, a turn: SDL may leave its view at a swapped size)
#endif
    if (dropPenMouseEvent(event)) return; // the pen's mouse events are made here, not by SDL (#95, Tablet.cpp)
    // A pen motion's mouse motion waits for the pressure that follows it (flushPenMotion, Tablet.cpp).
    if (penMotionHeld_ && !(event.type == SDL_EVENT_PEN_AXIS && event.paxis.which == heldPenMotion_.pmotion.which))
        flushPenMotion();
    penNoise_ = penRestNoise(event);      // a resting pen's tilt and jitter (Tablet.cpp)
    penMouseEvents(event, true);          // a pen leaving lets go of the tip's button first
    dispatchEvent(event);
    if (event.type == SDL_EVENT_PEN_MOTION && !uiPrefs_.tablet.classicTiming) { // (Classic pen timing: at once)
        heldPenMotion_ = event;
        heldPenNoise_ = penNoise_;
        penMotionHeld_ = true;
        return;
    }
    penMouseEvents(event, false);         // the tip's mouse events, after the pen's own
}

void App::dispatchEvent(const SDL_Event& event) {
    if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) && event.key.key == SDLK_AC_BACK) { // Android's Back
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) androidBack();
        return;
    }
    // An Alt+middle click (centreViewOnPointer) is over once anything moves the pointer past the slop: here, before a
    // pen in range makes the mouse's moves strays (strayMouseMotion) or a pointer drag drops the pen's samples
    // (onMouseMove), so whichever device carries the drag, a drag never ends in a centring (artist-qa 11-24).
    if (centreClick_.pending) {
        float px = 0.0f, py = 0.0f;
        bool moved = false;
        if (event.type == SDL_EVENT_MOUSE_MOTION) { px = event.motion.x; py = event.motion.y; moved = true; }
        else if (event.type == SDL_EVENT_PEN_MOTION) { px = event.pmotion.x; py = event.pmotion.y; moved = true; }
        if (moved && std::hypot(px - centreClick_.x, py - centreClick_.y) > kRightClickSlop) centreClick_.pending = false;
    }
    if (popuplog::enabled() && popupOpenNow()) popuplog::event(event); // (opt-in log of what happens around an open pop-up)
    // A click of a mouse device while the pen only hovers does not close or confirm an open pop-up (a driver's own click
    // beside a hovering pen). The release of a press dropped here is dropped too, and no other release: a press that got
    // through (the one that opens a radial menu never reaches ImGui) is let go whatever is open or hovering by then.
    if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) && event.button.which != SDL_PEN_MOUSEID &&
        (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
        const uint32_t bit = 1u << event.button.button;
        const bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        const bool drop = down ? popupOpenNow() && penHoveringNow() : (penGuardDropped_ & bit) != 0;
        penGuardDropped_ = down && drop ? penGuardDropped_ | bit : penGuardDropped_ & ~bit;
        if (drop) {
            popuplog::note("ignored mouse button %d %s: the pen is hovering", int(event.button.button), down ? "down" : "up");
            return;
        }
    }
    if (strayMouseMotion(event)) { // neither the canvas nor the UI follows a driver's stray mouse events
        ++penDiag_.strayMouse;
        return;
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.which != SDL_PEN_MOUSEID) mouseSincePen_ = true;
    if (sixDofPointerEvent(event)) return; // nor a SpaceMouse that also says it is a mouse (SpaceMouse.cpp)
    if (spaceMouseEcho(event)) return;     // nor the pointer a SpaceMouse driver moves while the cap is pushed
    if ((event.type >= SDL_EVENT_KEY_DOWN && event.type < SDL_EVENT_JOYSTICK_AXIS_MOTION &&
         event.type != SDL_EVENT_KEYMAP_CHANGED && event.type != SDL_EVENT_KEYBOARD_ADDED &&
         event.type != SDL_EVENT_KEYBOARD_REMOVED && event.type != SDL_EVENT_MOUSE_ADDED &&
         event.type != SDL_EVENT_MOUSE_REMOVED) ||
        (event.type >= SDL_EVENT_PEN_PROXIMITY_IN && event.type <= SDL_EVENT_PEN_AXIS) ||
        (event.type >= SDL_EVENT_FINGER_DOWN && event.type <= SDL_EVENT_FINGER_CANCELED))
        lastInputAt_ = double(SDL_GetTicksNS()) * 1e-9; // (focusKeepsDrawing)
    trackModOrder();    // (before the event: Maya's Alt, then Ctrl roll, #134)
    wintabEvent(event); // Windows Ink off: the tablet driver's pressure for its mouse events (Tablet.cpp)
    SDL_Event e = event;
    // A shortcut typed with a character the layout puts on another key's Shift level (Ctrl+Shift+/ on a Russian layout is the backslash
    // key): the key is the character it types, when the keycode itself has no action (Actions.h actionForTypedKey).
    if ((e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) && !ui::TextFieldFocused() && e.key.scancode != SDL_SCANCODE_UNKNOWN) {
        SDL_Keycode k = e.key.key;
        SDL_Keymod m = SDL_Keymod(e.key.mod);
        const SDL_Keycode typed = SDL_GetKeyFromScancode(e.key.scancode, SDL_Keymod(e.key.mod), false);
        const SDL_Keycode physical = usKeyForScancode(e.key.scancode); // (and where the key is: a layout the Ctrl+Shift just switched)
        const SDL_Keycode unshifted = SDL_GetKeyFromScancode(e.key.scancode, SDL_KMOD_NONE, false);
        if ((typed != k || physical != k || unshifted != k) && actions_.actionForTypedKey(k, typed, SDL_Keymod(e.key.mod), &k, &m, physical, unshifted)) {
            e.key.key = k;
            e.key.mod = m;
        }
    }
    mapPenPosition(e); // a tablet in mouse mode moves the cursor relatively (#54), for the canvas and the UI
    screencastEvent(e); // (every real press, before any card or the UI takes it; the privacy rule is in there)
    if (palmMouseEvent(e)) return; // a palm resting by the pen: not a click anywhere (Touch.cpp)
    // A members-only store build with its gate closed: every input goes to the gate screen (ImGui) and nothing else, no
    // card, menu, shortcut or canvas (PanelStoreMembership.cpp). One place, so no tool can be reached around it.
    if (storeGateEvent(e)) return;
    if (supportCardEvent(e)) return;  // the support card at launch takes clicks and keys while open
    if (whatsNewEvent(e)) return;     // so does What's New (WhatsNewPopup.cpp)
    if (radialMouseEvent(e)) return;  // clicks on an open radial menu, and the buttons that open one (RadialMenu.cpp)
    if (strokePopupMouseEvent(e)) return; // clicks on the open stroke popup (StrokePopup.cpp)
    if (tierCardEvent(e)) return;     // the first-run tier card's buttons and keys (PanelHardwareTier.cpp)
    startBarEvent(e);                 // Esc answers the first start's question as New (PanelStartBar.cpp); the key still does its job
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE && !e.key.repeat && !ui::TextFieldFocused() &&
        closeTopPopupOnEscape())
        return; // Esc closes the top context menu or combo list and nothing else sees it (#210; the Library's Esc would close it)
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which == SDL_PEN_MOUSEID) ui::PenLandedAt(ImVec2(e.button.x, e.button.y));
    pressSpent_ = closePopupsOnPressOutside(e); // a press outside open menus and popups acts, not only closes them (Shell.cpp)
    if (e.type == SDL_EVENT_MOUSE_MOTION) ui::NotePointerPen(e.motion.which == SDL_PEN_MOUSEID);
    else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) ui::NotePointerPen(e.button.which == SDL_PEN_MOUSEID);
    // Focus mode's key (Shift+Tab) is the app's, not ImGui's: forwarded, it would also move keyboard focus into an open pop-up's text field
    // and a second press would navigate instead of bringing the panels back. In a text field it stays text navigation (onKey skips it there too).
    const bool focusModeKey = e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB && !ui::TextFieldFocused() &&
                              [&] {
                                  const Action* a = actions_.actionForChord(chordFromEvent(e.key.key, SDL_Keymod(e.key.mod)));
                                  return a && a->id == "ui.focus_mode" && (!a->enabled || a->enabled());
                              }();
    if (!focusModeKey) {
        const MacCtrlClickGuard leftStaysLeft(e); // (Ctrl+click is no right click for ImGui either: MacCtrlClick.h)
        ImGui_ImplSDL3_ProcessEvent(&e);
    }
    const ImGuiIO& io = ImGui::GetIO();
    if (touchMouseEvent(e)) return; // a finger's press waits for a second finger; a gesture's stay off (Touch.cpp)

    switch (e.type) {
    case SDL_EVENT_QUIT:
        requestQuit();
        break;
#ifdef SF_IOS
    case SDL_EVENT_WILL_ENTER_BACKGROUND: // iPadOS ends an app that draws with OpenGL in the background: no frames until back
        inBackground_ = true;
        break;
    // (SDL queues none of these today, so the iPad goes by its window: windowVisibilityEvent. Android and the desktop: AppLifecycle.cpp)
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        saveForBackground();
        trimProcessMemory(); // (Play's memory vitals count the background app's resident memory: give the freed heap back)
        break;
    case SDL_EVENT_LOW_MEMORY: // iPadOS's memory warning
        trimProcessMemory();
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        setPerfSessionAsleep(false);
        inBackground_ = false;
        windowHidden_ = window_ && (SDL_GetWindowFlags(window_) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
        storeForeground(true); // (a Play build: the purchases may have changed meanwhile; PanelStoreMembership.cpp)
        break;
#endif
    case SDL_EVENT_JOYSTICK_ADDED:
    case SDL_EVENT_JOYSTICK_REMOVED:
    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP:
        spaceMouseEvent(e); // a SpaceMouse (SpaceMouse.cpp)
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        controllerEvent(e); // a game controller's buttons (Controller.cpp)
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        windowFocused_ = true;
        syncModifiersFromOs(); // (keys let go while another window had focus)
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_HIDDEN:
        if (window_ && e.window.windowID == SDL_GetWindowID(window_)) screenFirstAway();
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        windowFocused_ = false;
        syncModifiersFromOs(); // (SDL lets go of every key itself when no window has focus; this covers a handover)
        // A pen button or the tip let go in another window never reaches us: its view drag, held buttons and stroke end
        // here, or the pen's next press only navigates (#216).
        if (penInProximity_ || penButtons_ || (dragFromPen_ && drag_ != Drag::None)) penLeft();
        touchReset(); // (a lift in another window never reaches us)
        keysDown_.clear(); // a key let go in another window never reaches us: the pan and zoom keys stop
        actions_.dropSequence(); // a first key still waiting for its second does nothing, here or in the other window
        if (radial_.hold != RadialHold::None) closeRadialMenu(); // its key or button's release won't come here
        if (strokePopup_.held) closeStrokePopup();
        spaceHeld_ = selectSpace_ = false; // Space let go in another window never reaches us
        quickRemeshDragKey_ = SDLK_UNKNOWN; // (the same for the Quick Remesh drag key)
        navHoldKey_ = SDLK_UNKNOWN, navHoldMove_ = -1; // (and a Hold to orbit / pan / zoom key)
        setFly(false); // (a flight ends with the window's focus: its keys' releases won't come here)
        break;
#if defined(__ANDROID__) || defined(SF_IOS)
    case SDL_EVENT_WINDOW_RESIZED: // rotation, split screen, a free-form window: the geometry the touches map onto changed
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (e.window.windowID == SDL_GetWindowID(window_)) windowTurned();
        break;
#endif
#if defined(__ANDROID__) || defined(SF_IOS)
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED: // the home indicator or a cut-out moved with a turn: the shell reads it every frame
        if (e.window.windowID == SDL_GetWindowID(window_)) redrawIn(0.0);
        break;
#endif
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: // dragged to a monitor at another scale, or the system setting changed
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        if (e.window.windowID == SDL_GetWindowID(window_)) requestUiScale();
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (e.window.windowID == SDL_GetWindowID(window_)) requestQuit();
        break;
    case SDL_EVENT_PEN_PROXIMITY_IN:
    case SDL_EVENT_PEN_PROXIMITY_OUT:
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_UP:
    case SDL_EVENT_PEN_MOTION:
    case SDL_EVENT_PEN_AXIS:
    case SDL_EVENT_PEN_BUTTON_DOWN:
    case SDL_EVENT_PEN_BUTTON_UP:
        if (e.type == SDL_EVENT_PEN_DOWN) actions_.flushSequence(); // the pen starts a stroke: a first key waiting runs alone now
        handlePenEvent(e);
        break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
#if SDL_VERSION_ATLEAST(3, 4, 0)
    case SDL_EVENT_PINCH_BEGIN:
    case SDL_EVENT_PINCH_UPDATE:
    case SDL_EVENT_PINCH_END:
#endif
        touchEvent(e); // two fingers navigate (Touch.cpp)
        break;
    case SDL_EVENT_MOUSE_ADDED:
    case SDL_EVENT_MOUSE_REMOVED:
        sixDofMice_.erase(e.mdevice.which);
        tabletDeviceEvent(e); // a tablet plugged in or out (Tablet.cpp)
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        actions_.flushSequence(); // a click is not the second key: the first key runs alone before it
        if (flying_) { // a click lands the flight (it neither sculpts nor orbits)
            setFly(false);
            break;
        }
        lastInputPen_ = e.button.which == SDL_PEN_MOUSEID;
        // Strokes and navigation start only on the canvas, never on the shell around it.
        // (Nor under a floating window the pointer only now reached: ImGui's hover is a frame behind, #161.)
        // (Nor while the S / U / I / O pop-up follows the pointer: that click keeps or cancels the value.)
        if (!io.WantCaptureMouse && canvasRect().contains(e.button.x, e.button.y) &&
            !ui::FloatingWindowAt(ImVec2(e.button.x, e.button.y)) && !PickerUi::sliderFollowing(*this) && !PickerUi::sliderGrabsPress() && !pressSpent_) {
            mouseClicks_ = e.button.clicks;
            pointerEventNs_ = e.button.timestamp; // (the pen predictor's first sample)
            onMouseDown(e.button.x, e.button.y, e.button.button);
            pointerEventNs_ = 0;
            mouseClicks_ = 1;
        } else {
            screenFirstRestOver(); // (a slider, a button: what it changes shows at once)
            static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
            if (log)
                SDL_Log("press: at %.0f, %.0f went to the interface (wants the mouse %d, over the view %d, a window there %d, slider %d %d, spent %d, window under it '%s')", double(e.button.x), double(e.button.y),
                    io.WantCaptureMouse ? 1 : 0, canvasRect().contains(e.button.x, e.button.y) ? 1 : 0, ui::FloatingWindowAt(ImVec2(e.button.x, e.button.y)) ? 1 : 0, PickerUi::sliderFollowing(*this) ? 1 : 0,
                    PickerUi::sliderGrabsPress() ? 1 : 0, pressSpent_ ? 1 : 0, ImGui::GetCurrentContext()->HoveredWindow ? ImGui::GetCurrentContext()->HoveredWindow->Name : "");
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        // A right click that didn't drag: the QuickMenu (#22). (SDL's click for a pen button doesn't count: a pen
        // button opens it only when set to Right click, in penButton.)
        if (e.button.button == SDL_BUTTON_RIGHT && e.button.which != SDL_PEN_MOUSEID) rightClickRelease();
        centreClick_.release = e.button.button == SDL_BUTTON_MIDDLE; // (only its own release centres the view)
        centreClick_.upX = e.button.x; // (the event's own place: mouseX_ may be stale when a pen in range made the mouse's moves strays)
        centreClick_.upY = e.button.y;
        onMouseUp();
        centreClick_.release = false;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        pointerEventNs_ = e.motion.timestamp; // (the pen predictor's sample time: a batch is handled all at once)
        onMouseMove(e.motion.x, e.motion.y, e.motion.xrel, e.motion.yrel, e.motion.which == SDL_PEN_MOUSEID);
        pointerEventNs_ = 0;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        // (Not the scroll a trackpad sends during a pinch or twist: Touch.cpp zooms for that.)
        ++penDiag_.wheel;
        if (penInProximity_) ++penDiag_.wheelPenInRange;
        if (flyWheel(e.wheel.y)) break; // (flying: the wheel is the speed)
        if (uiPrefs_.splitView && drag_ == Drag::None && !io.WantCaptureMouse) { // (the wheel zooms the pane under the pointer)
            const int pane = splitPaneAt(e.wheel.mouse_x, e.wheel.mouse_y);
            if (pane >= 0) splitActivate(pane);
        }
        if (!touchDirect_ && touch_.fingers() >= 2) touchPadLock_.scrolled(e.wheel.y); // (the trackpad's fingers scroll: they don't pinch)
        if (!io.WantCaptureMouse && !touchPinching_ && canvasRect().contains(e.wheel.mouse_x, e.wheel.mouse_y) &&
            !ui::FloatingWindowAt(ImVec2(e.wheel.mouse_x, e.wheel.mouse_y))) {
            float steps = e.wheel.y;
            if (preciseWheelOn_) // a trackpad's precise scroll: gentle and proportional, its momentum fades (PreciseWheelZoom)
                steps = preciseWheel_.steps(e.wheel.y, touchTime(e), touchDirect_ ? -1 : int(touch_.fingers()));
            if (steps != 0.0f) wheelZoom(e.wheel.mouse_x, e.wheel.mouse_y, steps);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        screenFirstRestOver();
        // While a text field has the keyboard (live: io's flags are a frame behind) the keys are the field's alone: ImGui
        // has them, no shortcut, camera key or Space menu runs (Ctrl+A is Select All there, B types a B). The one key that
        // still works is the console's own, which closes it while typing (the console's field only filters it a few frames in).
        if (ui::TextFieldFocused()) {
            const Action* act = io.WantTextInput ? nullptr : actions_.actionForKey(e.key.key, e.key.mod);
            if (!(act && act->id == "ui.console" && layout_.consoleOpen && !e.key.repeat)) break;
        }
        if (!isModifierKey(e.key.key) && std::none_of(keysDown_.begin(), keysDown_.end(), [&](const auto& k) { return k.first == e.key.key; }))
            keysDown_.emplace_back(e.key.key, e.key.mod);
        if (flyKeyEvent(e.key)) break; // W A S D Q E, Esc and Enter while flying (FlyNav.cpp)
        if (!e.key.repeat && forgeNotesKey(int(e.key.key))) break; // arrows, Space, Esc while playing Forge Notes
        if (e.key.key == SDLK_SPACE && drag_ == Drag::Select && !io.WantTextInput) { // #214: slide the shape
            selectSpace_ = true; // (before the camera and the QuickMenu: Space mid-drag is only for this)
            break;
        }
        // A key bound to Hold to orbit / pan / zoom (Preferences > Navigation): held, the next press on the canvas moves the
        // camera. Before the Space branch below, so Space bound to one of them works with Hold Space on as well.
        if (!io.WantCaptureKeyboard && !e.key.repeat) navHoldKey(e.key.key, e.key.mod, true);
        if (e.key.key == SDLK_SPACE && !e.key.repeat && // hold Space and drag: the camera (#43; not while typing)
            spaceCameraKeyDown(uiPrefs_.spaceCamera, io.WantTextInput || io.WantCaptureKeyboard)) {
            spaceHeld_ = true;
            break;
        }
        if (!io.WantCaptureKeyboard && !e.key.repeat) quickRemeshKey(e.key.key, e.key.mod, true); // held: drag remeshes
        if (!io.WantCaptureKeyboard && !e.key.repeat) onKey(e.key.key, e.key.mod);
        else if (!io.WantCaptureKeyboard && brushSizeStep(actions_.actionForKey(e.key.key, e.key.mod)))
            onKey(e.key.key, e.key.mod, true); // held brush size keys repeat, whatever they are bound to
        break;
    case SDL_EVENT_KEY_UP:
        actions_.keyUp(e.key.key); // (a two-key shortcut's waiting key let go)
        flyKeyEvent(e.key);        // (a flight's key let go; a held Fly key ends it)
        std::erase_if(keysDown_, [&](const auto& k) { return k.first == e.key.key; });
        if (isModifierKey(e.key.key)) keysDown_.clear(); // Ctrl let go: a Ctrl chord's key stops (it must be pressed again)
        if (e.key.key == SDLK_SPACE) spaceHeld_ = selectSpace_ = false;
        quickRemeshKey(e.key.key, e.key.mod, false);
        navHoldKey(e.key.key, e.key.mod, false);
        if (e.key.key == SDLK_SPACE) quickMenuKeyUp(); // a held Space closes the QuickMenu when let go
        myPanelKeyUp(e.key.key);                       // a held My Panel key (popup mode), the same
        radialKeyUp(e.key.key);                        // a radial menu's held key: run the slot pointed at
        strokePopupKeyUp(e.key.key);                   // the stroke popup's held key: pick the item pointed at
        break;
    case SDL_EVENT_DROP_FILE:
        if (e.drop.data && !libraryBrowser_.takeDrop(*this, e.drop.x, e.drop.y, e.drop.data)) openPathConfirmed(e.drop.data);
        break;
    default:
        break;
    }
}

bool App::pick(float x, float y, RayHit& hit) const {
    if (!doc_.activePartInfo().visible) return false; // you can't sculpt what you can't see
    glm::vec3 origin, dir;
    partRay(x, y, origin, dir);
    return frontRaycast(origin, dir, renderSettings_.backfaceCulling, hit);
}

// The surface under a ray as drawn: with Backface culling on (#68) a back face isn't drawn, so the ray goes on
// through it to the next face it meets (a brush through the opening of an open mesh works on the far side).
bool App::frontRaycast(const glm::vec3& origin, const glm::vec3& dir, bool culling, RayHit& hit) const {
    return surfaceRaycast(doc_.mesh, doc_.bvh, origin, dir, hit, culling); // (the micro surface on a micro level)
}

// The crosshair (#73): over the 3D view, where a click sculpts, paints or masks, while a stroke runs (it may
// drag over a panel) and while the view turns, pans or zooms (#88: the arrow flashing in for every orbit was
// distracting). Not over the panels or windows floating above the view (ImGui has the pointer), a gizmo handle,
// or where ImGui asks for a cursor of its own (a resize handle on the edge).
bool App::viewportCursorWanted() const {
    if (uiPrefs_.viewportCursor != 0) return false;
    if (drag_ == Drag::Stroke || drag_ == Drag::MaskCanvas || drag_ == Drag::AirStroke) return true;
    if (drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom || drag_ == Drag::Roll) return true;
    if (drag_ != Drag::None) return false;
    if (ImGui::GetIO().WantCaptureMouse || !canvasRect().contains(mouseX_, mouseY_)) return false;
    if (ImGui::GetMouseCursor() != ImGuiMouseCursor_Arrow) return false;
    if (gizmoActive() && gizmo_.hover != GizmoHandle::None) return false;
    return true;
}

// The system cursor, set here rather than by ImGui's backend (which knows no crosshair, and would not put its own
// back after another was set): ImGui's choice, or the crosshair over the view. Decided after the frame's UI, from
// that frame's hover state, so a window floating over the view never makes it flicker. SDL_SetCursor runs only
// when the kind changes.
void App::updateMouseCursor() {
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    const ImGuiMouseCursor ui = ImGui::GetMouseCursor();
    // Over a panel in a window of its own: that panel's (PanelWindows.cpp; there is one system cursor).
    int panel = -2;
    if (SDL_Window* over = drag_ == Drag::None && !panelWindows_.empty() ? SDL_GetMouseFocus() : nullptr; over && over != window_)
        for (const PanelWindow& p : panelWindows_)
            if (p.window == over) panel = p.cursor == ImGuiMouseCursor_None ? kCursorHidden : p.cursor;
    // (Mouse mode with the pen: the system's would sit where the pen is on the tablet, not at the cursor.)
    cursorKind_ = panel != -2               ? panel
                  : penSoftCursor()         ? kCursorHidden
                  : viewportCursorWanted()  ? kCursorCrosshair
                  : ui == ImGuiMouseCursor_None || io.MouseDrawCursor ? kCursorHidden
                                                                      : int(ui);
    if (cursorKind_ == cursorShown_) return; // (the shape on screen already: nothing for the window system to do)
    const bool wasHidden = cursorShown_ == kCursorHidden || cursorShown_ == -2;
    cursorShown_ = cursorKind_;
    if (cursorKind_ == kCursorHidden) {
        SDL_HideCursor();
        return;
    }
    SDL_SystemCursor id = SDL_SYSTEM_CURSOR_DEFAULT;
    switch (cursorKind_) {
    case kCursorCrosshair: id = SDL_SYSTEM_CURSOR_CROSSHAIR; break;
    case ImGuiMouseCursor_TextInput: id = SDL_SYSTEM_CURSOR_TEXT; break;
    case ImGuiMouseCursor_ResizeAll: id = SDL_SYSTEM_CURSOR_MOVE; break;
    case ImGuiMouseCursor_ResizeNS: id = SDL_SYSTEM_CURSOR_NS_RESIZE; break;
    case ImGuiMouseCursor_ResizeEW: id = SDL_SYSTEM_CURSOR_EW_RESIZE; break;
    case ImGuiMouseCursor_ResizeNESW: id = SDL_SYSTEM_CURSOR_NESW_RESIZE; break;
    case ImGuiMouseCursor_ResizeNWSE: id = SDL_SYSTEM_CURSOR_NWSE_RESIZE; break;
    case ImGuiMouseCursor_Hand: id = SDL_SYSTEM_CURSOR_POINTER; break;
    case ImGuiMouseCursor_Wait: id = SDL_SYSTEM_CURSOR_WAIT; break;
    case ImGuiMouseCursor_Progress: id = SDL_SYSTEM_CURSOR_PROGRESS; break;
    case ImGuiMouseCursor_NotAllowed: id = SDL_SYSTEM_CURSOR_NOT_ALLOWED; break;
    default: break;
    }
    const size_t slot = size_t(id) < std::size(cursors_) ? size_t(id) : 0;
    if (!cursors_[slot]) cursors_[slot] = SDL_CreateSystemCursor(id);
    if (!cursors_[slot] && id != SDL_SYSTEM_CURSOR_DEFAULT) { // (a system without this one: the arrow)
        if (!cursors_[0]) cursors_[0] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
        if (cursors_[0]) SDL_SetCursor(cursors_[0]);
    } else if (cursors_[slot]) {
        SDL_SetCursor(cursors_[slot]);
    }
    if (wasHidden) SDL_ShowCursor();
}

BrushType App::activeBrush() const {
    // classic convention: holding Shift temporarily switches to Smooth.
    // The pen's eraser end can be set to smooth too (Preferences > Tablet).
    if (erasing() && eraserAction() == PenAction::Smooth) return BrushType::Smooth;
    // Shift+click / Ctrl+click on a shelf brush rebinds Shift / Ctrl (ModifierBrush.cpp).
    if (const ModifierSlot slot = heldSlot(); slot != ModifierSlot::None) return BrushType(uiPrefs_.modifierBrushes.brush(slot));
    // The Paint brush colours whatever brush was picked before it: Smooth picked, then Paint, painted nothing (a member's
    // strokes smoothed the shape for good). Only a held Shift smooths while painting.
    return (inputMods() & SDL_KMOD_SHIFT) ? BrushType::Smooth : paintMode_ && brush_ == BrushType::Smooth ? BrushType::Standard : brush_;
}

void App::onMouseDown(float x, float y, Uint8 button) {
    SF_SPAN("mouse down");
    if (!replayingHeld_) { // (a held press: from when it came. One that turned the view placed no dab)
        pressAt_ = button == SDL_BUTTON_LEFT ? SDL_GetTicksNS() : 0;
        pressIntoLevels_ = pressAt_ && renderer_.levelsBeingMade();
        if (pressAt_ && pictureLiftWaits_) testPictureDabHold_ = false; // (the press a UI test held that dab for is in)
    }
    if (screenFirstPress(x, y, button)) return; // (strokes on the picture still being laid: ScreenFirst.cpp)
    if (holdingPointer_ || strokeDraining() || !drainQueue_.empty()) { // the last stroke's dabs still being placed (or what waited for them): this press waits
        viewWhileHeld_ = false;
        holdPress(pressNow(x, y, button));
        mouseX_ = x;
        mouseY_ = y;
        status_ = drainStatus();
        return;
    }
    if (strokeFinishing_) endStroke(); // (a stroke ending on this thread)
    cancelCameraMove(); // the orientation widget's eased turn ends where it is: a stroke or drag never runs under a moving view
    mouseX_ = x;
    mouseY_ = y;
    if (uiPrefs_.splitView && drag_ == Drag::None && !ImGui::GetIO().WantCaptureMouse) { // (a press with no move before it: a tap)
        const int pane = splitPaneAt(x, y);
        if (pane >= 0) splitActivate(pane);
    }
    const SDL_Keymod mod = inputMods();
    const SDL_Keymod nav = inputMods(false); // (navigation ignores the stroke popup's latched Smooth / Mask / Select)
    // A pen button is already driving the view: touching down with the tip keeps navigating.
    if (penNavButton_ && (drag_ == Drag::Orbit || drag_ == Drag::Pan)) return;
    // The right button is already down and dragging the view: a driver's second press for the same button (beside a pen's
    // side button) is not a new click, which would arm the menu again in the middle of the drag.
    if (button == SDL_BUTTON_RIGHT && rightClick_.down && (drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom)) return;
    // A right / middle click the compositor's pointer sends for the pen's barrel buttons while the pen is sending samples
    // (KDE's tablet defaults) is the pen's drag: the pen is the one source that never lags, the pointer only shadows it, and
    // a drag the pointer owned ignored the pen's samples whenever the pointer had just moved and caught up after: the view
    // skipped (#216). One source for the whole drag, chosen here; the pointer's moves are strays until the release.
    constexpr Uint64 kPenActiveNs = 100000000ull;
    const bool penActive = button != SDL_BUTTON_LEFT && penInProximity_ && clickClockNs() - lastPenNs_ < kPenActiveNs;
    dragFromPen_ = lastInputPen_ || penActive;
    pointerDragMoved_ = false;
    doc_.syncBvh();
    if (button == SDL_BUTTON_LEFT && erasing() && eraserAction() != PenAction::Invert && eraserAction() != PenAction::Smooth) {
        // The eraser end set to Erase mask or Nothing (Preferences > Tablet).
        RayHit hit;
        if (eraserAction() == PenAction::EraseMask && previewLod_ < 0 && pick(x, y, hit)) beginMaskStroke(x, y);
        return;
    }
    // A right press with no keys held may be a click that opens the QuickMenu (rightClickRelease); it navigates
    // only once it moves past the slop.
    rightClick_.pending = button == SDL_BUTTON_RIGHT && uiPrefs_.rightClickQuickMenu &&
                          !(SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI));
    rightClick_.down = button == SDL_BUTTON_RIGHT;
    rightClick_.x = x;
    rightClick_.y = y;
    rightClick_.dx = rightClick_.dy = 0.0f;
    // Alt+middle click (no drag) centres the view on the pointer (centreViewOnPointer, every key style: an Alt+middle
    // drag still pans, or orbits with Blender keys, from the press on).
    centreClick_.pending = button == SDL_BUTTON_MIDDLE && (SDL_GetModState() & SDL_KMOD_ALT) &&
                           !(SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_GUI)) && previewLod_ < 0;
    centreClick_.x = x;
    centreClick_.y = y;
    centreClick_.dx = centreClick_.dy = 0.0f;
    zsMenu_.armed = false;
    figMenu_.armed = false;
    // A right click on the View Figure opens its menu: pick the figure in one click (also under Draw > Camera).
    if (button == SDL_BUTTON_RIGHT && viewFigureOn() && !cleanView_ && !ImGui::GetIO().WantCaptureMouse &&
        !(SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) &&
        glm::length(glm::vec2(x, y) - viewFigureCentre()) <= viewFigureRadius()) {
        figMenu_.armed = true;
        const glm::vec2 fc = viewFigureCentre(); // (the menu sits beside the figure, not over it)
        figMenu_.x = fc.x + 0.9f * viewFigureRadius();
        figMenu_.y = fc.y - 0.5f * viewFigureRadius();
        rightClick_.pending = true; // a click opens the menu; a drag past the slop still turns the view
    }
    // A right click on a Forge Sphere opens its menu (#8): Delete, Insert Between, Set as Root.
    if (button == SDL_BUTTON_RIGHT && forgesphereActive() && !doc_.mesh.forgespherePreview &&
        !(SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
        forgesphereRightDown(x, y);
    // A right click on a point of the active tube or curve opens its menu: Sharp or Smooth, Insert, Delete.
    if (button == SDL_BUTTON_RIGHT && !zsMenu_.armed && tubeActive() && !(SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
        tubeRightDown(x, y);
    // Preferences > Navigation: a Hold to orbit / pan / zoom key held, or a custom drag gesture (button + modifiers), in
    // every key style and with any button or the pen's tip (NavBindings.h). The drag goes on to the release, as Space's.
    if (const int move = navMoveForPress(button); move >= 0) {
        drag_ = move == 0 ? Drag::Orbit : move == 1 ? Drag::Pan : Drag::Zoom;
        rightClick_.pending = false;
        return;
    }
    if (spaceHeld_) { // Preferences > Input > Hold Space and drag to move the camera (#43)
        switch (spaceCameraMove(button, ctrlDown(SDL_GetModState()))) {
        case SpaceCameraMove::Orbit: drag_ = Drag::Orbit; break;
        case SpaceCameraMove::Pan: drag_ = Drag::Pan; break;
        case SpaceCameraMove::Zoom: drag_ = Drag::Zoom; break;
        case SpaceCameraMove::None: break;
        }
        if (drag_ != Drag::None) {
            rightClick_.pending = false;
            return;
        }
    }
    if (button == SDL_BUTTON_RIGHT && ctrlDown(SDL_GetModState()) && (SDL_GetModState() & SDL_KMOD_SHIFT) &&
        !(SDL_GetModState() & SDL_KMOD_ALT)) { // in every input style (Ctrl+right-drag still zooms)
        drag_ = Drag::SizeScrub; // Ctrl+Shift+right-drag: Size, finely (Precision.cpp)
        sizeScrubStart_ = radiusPx_;
        sizeScrubDx_ = 0.0f;
        rightClick_.pending = false;
        return;
    }
    if (button == SDL_BUTTON_LEFT && quickRemeshDragDown(x, y)) { // the Quick Remesh key held (#121, PanelRetopo.cpp)
        rightClick_.pending = false;
        return;
    }
    if (blenderStyle() && blenderNavigationDown(button)) return; // middle / Alt+left / right drags navigate
    if (mayaStyle() && mayaNavigationDown(button)) return;       // Alt+left / middle / right: orbit / pan / zoom
    if (button == SDL_BUTTON_LEFT) {
        if (cornerGizmoMouseDown(x, y)) return; // the axis gizmo's ends snap to a side view (#43); the orientation widget (CornerGizmo.cpp)
        if (eyedropperArmed_) { // the Eyedropper button: this press picks (a miss keeps it armed), the brush stays as it was
            eyedropperPress(x, y); // a press-drag: the colour shows live, letting go commits it
            rightClick_.pending = false;
            return;
        }
        if (touchOrbitPress_) { // a finger with Fingers navigate on: it turns the view, only the pen sculpts (Touch.cpp)
            drag_ = Drag::Orbit;
            rightClick_.pending = false;
            return;
        }
        flushCurveReapply(); // a curve's stroke waiting to follow its moved point: made now, before this press (PanelTube.cpp)
        if (forgesphereMouseDown(x, y, mod)) return; // a Forge Sphere Part takes clicks on it (PanelForge Spheres.cpp)
        if (tubeMouseDown(x, y, mod)) return;        // Draw Tube, a Tube Part's points (PanelTube.cpp)
        if (referenceMouseDown(x, y, nav)) return; // Adjust Reference: move, scale it (ReferenceImages.cpp)
        if (stencilMouseDown(x, y, nav)) return; // Adjust Stencil: move, scale, turn it (StencilOverlay.cpp)
        if (gradientMouseDown(x, y, nav)) return; // Line Gradient: a new line or an end handle (LineGradient.cpp)
        if (polyMouseDown(x, y, mod)) return;  // Polygon mode: clicks and boxes select points / edges / faces (PanelPolygon.cpp)
        if (edgesMouseDown(x, y, mod)) return; // Edges mode: clicks select edges (PanelEdges.cpp)
        if (loopPickMouseDown(x, y, mod)) return; // Hide / Show edge loop armed (PanelFaceGroups.cpp)
        if (facegroupMouseDown(x, y, mod)) return;
        if (maskSelectMouseDown(x, y, mod)) return;
        if (gizmoMouseDown(x, y, mod)) return; // Transform gizmo handles, pivot clicks (Gizmo.cpp)
        if (uvToolMouseDown(x, y, mod)) return; // the UV Editor's Seam / Select in 3D tool (PanelUvEditor.cpp)
        if (guideMouseDown(x, y, mod)) return; // the QRemesh Guides brush (PanelRetopo.cpp)
        if (faceMouseDown(x, y, mod)) return;  // placing facial landmarks (PanelFace.cpp)
        if (garmentPlaceMouseDown(x, y, mod)) return; // Garments > Place panels (PanelGarmentDrape.cpp)
        if (sculptableMouseDown(x, y)) return; // Make sculptable: landmarks, crop box (PanelSculptable.cpp)
        if (captureMouseDown(x, y)) return;    // Capture from view: the drag draws the square (PanelKelvinlet.cpp)
        // A triple-click on another Part makes it the active one and frames it (#43). (Its first two clicks
        // don't sculpt it: brushes work on the active Part only.)
        // Not from a pen: quick taps of a stippling pen counted as a triple-click and switched the Part. Nor while
        // a pen hovers: a Wacom side button set to Double Click (the Intuos 3 default) and a tap made one (Discord).
        const bool penNear = penInProximity_ && clickClockNs() - lastPenNs_ < 1000000000ull;
        if (mouseClicks_ >= 3 && !lastInputPen_ && !wintabPen_ && !penNear && !(mod & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) &&
            insertType_.empty() && doc_.partCount() > 1) {
            const int target = pickPartNear(x, y);
            if (target >= 0 && target != doc_.activePart) {
                runCommand("part_select", {{"index", double(target)}});
                partSelected("triple-click");
                frameActivePart();
                return;
            }
        }
        // Alt+click on another Part selects it; Alt+drag stays an inverted stroke or a pan.
        // Shift+Alt+click selects and frames it, the active one too.
        // Only the keyboard's Alt: a pen button set to Invert (Alt) is for subtracting, and a tap with it held
        // switched the Part without the user knowing why.
        const SDL_Keymod keys = keyMods();
        const bool frameClick = (keys & SDL_KMOD_ALT) && (mod & SDL_KMOD_SHIFT) && !ctrlDown(mod);
        if (!blenderStyle() && (keys & SDL_KMOD_ALT) && !ctrlDown(mod) && (frameClick || !(mod & SDL_KMOD_SHIFT)) &&
            (doc_.partCount() > 1 || frameClick)) {
            const int target = pickPartNear(x, y);
            partClickFrame_ = frameClick;
            if (target >= 0 && (target != doc_.activePart || frameClick)) {
                drag_ = Drag::PartClick;
                partClickTarget_ = target;
                partClickX_ = x;
                partClickY_ = y;
                partClickNs_ = clickClockNs();
                return;
            }
        }
        RayHit hit;
        const bool maskMod = ctrlDown(mod) && !(mod & SDL_KMOD_SHIFT) && heldSlot() != ModifierSlot::Ctrl; // (a Ctrl brush sculpts)
        if (!insertType_.empty() && !maskMod && previewLod_ < 0 && insertPick(x, y, hit, true)) { // Append > Insert (#34)
            drag_ = Drag::Insert;
            insertAt_ = hit.position;
            insertNormal_ = hit.normal;
            insertX_ = x;
            insertY_ = y;
            insertPx_ = 0.0f;
            return;
        }
        if (previewLod_ < 0 && pick(x, y, hit)) {
            if (maskMod) beginMaskStroke(x, y);
            else beginSurfaceStroke(x, y, hit, mod); // (the Face group brush: Shift+click picks a group, a drag paints one)
        } else if (notePressOnAnotherPart(x, y), airStrokeMouseDown(x, y, mod)) { // Start strokes off the model (#62, Input.cpp)
        } else if (blenderMaskMouseDown(x, y)) { // Blender keys: Ctrl+drag beside the model with a mask on (PanelMasking.cpp)
        } else if (blenderStyle()) {
            // Blender: a drag beside the model navigates as the middle button would (Shift pans, Ctrl zooms).
            const SDL_Keymod keys = SDL_GetModState();
            drag_ = (keys & SDL_KMOD_SHIFT) ? Drag::Pan : ctrlDown(keys) ? Drag::Zoom : Drag::Orbit;
        } else if (ctrlDown(nav) && !(nav & SDL_KMOD_SHIFT) && !(nav & SDL_KMOD_ALT) && previewLod_ < 0) {
            drag_ = Drag::MaskCanvas; // click inverts, drag draws a mask rectangle (PanelMasking.cpp)
            maskCanvasX_ = x;
            maskCanvasY_ = y;
            maskCanvasMoved_ = false;
        } else {
            // Dragging on empty space navigates.
            drag_ = (nav & SDL_KMOD_ALT) ? Drag::Pan : ctrlDown(nav) ? Drag::Zoom : Drag::Orbit;
            panFromAlt_ = drag_ == Drag::Pan;
            // Shift+click, let go of Shift, then drag turns the view about its own axis (Z).
            rollPending_ = drag_ == Drag::Orbit && (nav & SDL_KMOD_SHIFT);
            rollStartX_ = x;
            rollStartY_ = y;
        }
    } else if (button == SDL_BUTTON_RIGHT) {
        // the classic right-click navigation: rotate (Shift snaps), Alt pans (release Alt to zoom), Ctrl zooms.
        drag_ = (nav & SDL_KMOD_ALT) ? Drag::Pan : ctrlDown(nav) ? Drag::Zoom : Drag::Orbit;
        panFromAlt_ = (nav & SDL_KMOD_ALT) != 0;
    } else if (button == SDL_BUTTON_MIDDLE) {
        drag_ = (nav & SDL_KMOD_CTRL) ? Drag::Zoom : Drag::Pan;
    }
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log && drag_ != Drag::Stroke) SDL_Log("press: button %d at %.0f, %.0f began drag %d, no stroke", int(button), double(x), double(y), int(drag_));
}

// Blender: middle-drag orbits, Shift+middle pans, Ctrl+middle zooms; Alt+left-drag beside the model (anywhere with
// Emulate 3 Button Mouse) is the emulated middle button (pens, trackpads); the right button drags the same way. True
// when the press started navigating.
bool App::mayaNavigationDown(Uint8 button) {
    const SDL_Keymod keys = SDL_GetModState(); // the keyboard itself, before inputMods' Maya mapping
    // Alt held, then Ctrl added: a left drag rolls the view (#134). Ctrl first, or both at once, stays the Ctrl+Alt
    // mask gestures (on the model: mask; beside it: clear the mask).
    if (button == SDL_BUTTON_LEFT && altBeforeCtrl_ && (keys & SDL_KMOD_ALT) && (keys & SDL_KMOD_CTRL) &&
        !(keys & SDL_KMOD_SHIFT)) {
        drag_ = Drag::Roll;
        rollSideways_ = true;
        rightClick_.pending = false;
        return true;
    }
    if (!(keys & SDL_KMOD_ALT) || ctrlDown(keys) || (keys & SDL_KMOD_SHIFT)) return false; // Alt alone navigates
    if (button == SDL_BUTTON_LEFT) drag_ = Drag::Orbit;
    else if (button == SDL_BUTTON_MIDDLE) drag_ = Drag::Pan;
    else if (button == SDL_BUTTON_RIGHT) drag_ = Drag::Zoom;
    else return false;
    rightClick_.pending = false;
    return true;
}

bool App::blenderNavigationDown(Uint8 button) {
    const SDL_Keymod keys = SDL_GetModState(); // the keyboard itself: blenderMods turns Ctrl into the invert
    // Alt+left: Blender 5.1+ masks with it on the model (blenderMods, #77); beside the model, or always with
    // Preferences > Input > Emulate 3 Button Mouse, it is the emulated middle button.
    // Ctrl+Shift+Alt+left is the hide-inside / cut-the-other-side gesture (blenderMods), not the emulated button.
    if (button == SDL_BUTTON_LEFT && ctrlDown(keys) && (keys & SDL_KMOD_SHIFT) && !uiPrefs_.emulate3Button) return false;
    RayHit hit;
    const bool emulated = button == SDL_BUTTON_LEFT && (keys & SDL_KMOD_ALT) &&
                          (uiPrefs_.emulate3Button || (keys & SDL_KMOD_SHIFT) || previewLod_ >= 0 ||
                           !pick(mouseX_, mouseY_, hit)); // (Alt+Shift: unbound in Blender, pans here anywhere)
    if (button != SDL_BUTTON_MIDDLE && button != SDL_BUTTON_RIGHT && !emulated) return false;
    drag_ = (keys & SDL_KMOD_SHIFT) ? Drag::Pan : ctrlDown(keys) ? Drag::Zoom : Drag::Orbit;
    return true;
}

void App::onMouseMove(float x, float y, float dx, float dy, bool fromPen) {
    if (flying_) { // the mouse turns the view about the eye (Preferences > Input > Mouse orbit speed scales it)
        flyLook(camera_, dx * clampMouseOrbitSpeed(uiPrefs_.mouseOrbitSpeed), dy * clampMouseOrbitSpeed(uiPrefs_.mouseOrbitSpeed));
        activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 0.25);
        return;
    }
    if (holdingPointer_ && !viewWhileHeld_) { // (after a held press: it moves as it did once the stroke before is done)
        heldPointer_.push_back(heldNow(HeldPointer::Move, x, y, dx, dy, 0, fromPen));
        mouseX_ = x;
        mouseY_ = y;
        return;
    }
    // Split view: the pane the pointer moves into is the working view (not in the middle of a drag or stroke, nor over the UI).
    if (uiPrefs_.splitView && drag_ == Drag::None && !ImGui::GetIO().WantCaptureMouse) {
        const int pane = splitPaneAt(x, y);
        if (pane >= 0) splitActivate(pane);
    }
    // (A driver's stray mouse events beside the pen's never get here: strayMouseMotion.) A pen that went quiet
    // without saying it left (some drivers never do) hands the cursor back to the mouse.
    // A view drag a mouse button began (a compositor that maps the pen's barrel buttons to a right / middle click, KDE's
    // tablet defaults, sends the click as the pointer's) is the pointer's to the end once the pointer moves it, as
    // strayMouseMotion keeps a pen's drag the pen's: the pointer moves with the pen, so the pen's own samples between its
    // events were a second path for the same drag. Each one reset the right click's slop, and the drag never began or was
    // carried twice (#216). (A pointer that never moves, a driver's click only: the pen's samples are the drag.) The pen
    // is not gone for that pointer (it would let go of the side buttons held), the drag goes by the pointer's position,
    // not SDL's steps (which the pen's own mouse events may have moved on), and at the pen's view speed.
    const bool viewDrag = drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom || drag_ == Drag::Roll || drag_ == Drag::NavWidget;
    const bool pointerDrag = viewDrag && !dragFromPen_;
    const bool withPen = !fromPen && pointerDrag && penInProximity_ && clickClockNs() - lastPenNs_ < 1000000000ull;
    if (!fromPen && penInProximity_ && !withPen) penLeft();
    if (withPen) {
        dx = x - mouseX_;
        dy = y - mouseY_;
    }
    // (Only while the pointer keeps moving it: a compositor whose pointer sent one move after the click and then went quiet
    // while the cursor went on left the drag, and the ring that follows it, where the click began, #216. The pen's samples
    // carry it from the pointer's last place, as soon as the pointer has been still for kPointerDragNs.)
    constexpr Uint64 kPointerDragNs = 60000000ull;
    if (!fromPen && pointerDrag) {
        pointerDragMoved_ = true;
        pointerDragNs_ = clickClockNs();
    }
    if (fromPen && pointerDrag && pointerDragMoved_ && clickClockNs() - pointerDragNs_ < kPointerDragNs) return;
    if (fromPen) {
        // The pen moves by the distance from its last position taken here, not by SDL's xrel: SDL keeps one cursor
        // position for the pen and every mouse, so with a driver's stray mouse events in between (a Ugee pen on
        // X11, #7) each pen event's xrel jumped back from the stray position and the view shook instead of turning.
        dx = x - mouseX_;
        dy = y - mouseY_;
        // The pen's first position after coming into range, or after the mouse moved the cursor, is a jump from
        // wherever the cursor was, not a motion: it must not throw a drag (the view) across the screen.
        if (penJump_ || !lastInputPen_) {
            dx = dy = 0.0f;
            rightClick_.x = x; // a right click waiting starts over from here: the jump is no drag
            rightClick_.y = y;
            rightClick_.dx = rightClick_.dy = 0.0f;
        }
        penJump_ = false;
    }
    mouseX_ = x;
    mouseY_ = y;
    lastInputPen_ = fromPen;
    if (centreClick_.pending) { // an Alt+middle click so far (as the right click's slop below; the drag never waits)
        centreClick_.dx += dx;
        centreClick_.dy += dy;
        const float steps = std::hypot(centreClick_.dx, centreClick_.dy);
        const float away = std::hypot(x - centreClick_.x, y - centreClick_.y);
        if (std::max(steps, away) > kRightClickSlop) centreClick_.pending = false;
    }
    if (rightClick_.pending) { // a right click so far: the view waits until it is a drag
        // (By the motion's own steps, not the position: some input moves only relatively.) Past the slop, the
        // drag goes on by everything since the press, so it loses nothing.
        rightClick_.dx += dx;
        rightClick_.dy += dy;
        // The distance from the press counts too: input that moves with no steps of its own (a warped or relative
        // pointer, a pen's position only) was a click however far it went, and the menu opened after every drag.
        const float px = x - rightClick_.x, py = y - rightClick_.y;
        const float steps = std::hypot(rightClick_.dx, rightClick_.dy), away = std::hypot(px, py);
        if (std::max(steps, away) <= kRightClickSlop) return;
        rightClick_.pending = false;
        if (steps >= away) {
            dx = rightClick_.dx;
            dy = rightClick_.dy;
        } else {
            dx = px;
            dy = py;
        }
    }
    // start a pan with Alt, then let go of Alt while still dragging to zoom.
    if (drag_ == Drag::Pan && panFromAlt_ && !(inputMods(false) & SDL_KMOD_ALT)) drag_ = Drag::Zoom;
    // Shift+press on the background: letting go of Shift before the drag gets going rolls the view instead.
    if (rollPending_ && drag_ == Drag::Orbit) {
        if (!(inputMods(false) & SDL_KMOD_SHIFT)) {
            drag_ = Drag::Roll;
            rollPending_ = false;
        } else if (std::hypot(x - rollStartX_, y - rollStartY_) > 6.0f) {
            rollPending_ = false; // a Shift-snapped rotation after all
        } else {
            return;
        }
    }
    // Preferences > Tablet > View speed: the pen's view drags (tip or side button) by its own amount per pixel.
    if ((fromPen || withPen) && (drag_ == Drag::Orbit || drag_ == Drag::Pan || drag_ == Drag::Zoom)) {
        dx *= uiPrefs_.tablet.viewSpeed;
        dy *= uiPrefs_.tablet.viewSpeed;
    }
    switch (drag_) {
    case Drag::Stroke: strokeTo(x, y); break;
    case Drag::Orbit: orbitBy(x, y, dx, dy, !(fromPen || withPen)); break;
    case Drag::NavWidget: navWidgetMove(x, y, dx, dy, fromPen || withPen); break; // the orientation widget: a click until it moves
    case Drag::Roll:
        if (rollSideways_) camera_.setOrientation(camera_.orientation() * glm::angleAxis(dx * 0.008f, glm::vec3(0, 0, 1)));
        else rollBy(x, y, dx, dy);
        break;
    case Drag::Pan: camera_.pan(dx, dy, canvasHeight()); break;
    case Drag::Zoom: navLearned_ |= 2; camera_.zoom(zoomDragAmount(dx, dy)); break;
    case Drag::MaskCanvas: maskCanvasMove(x, y); break;
    case Drag::PartClick: partClickMove(x, y); break;
    case Drag::Select:
        if (!polyBackgroundOrbit(x, y, fromPen || withPen)) selectionMove(x, y); // (Polygon mode: empty space orbits)
        break;
    case Drag::Gizmo:
        if (interactiveStrokes_) gizmo_.pending = true, gizmo_.pendingAt = ImVec2(x, y); // (flushGizmoDrag, once a frame)
        else gizmoDragTo(x, y);
        break;
    case Drag::Guide: guideDragTo(x, y); break;
    case Drag::UvTool: uvToolDragTo(x, y); break;
    case Drag::Sculptable: sculptableMouseMove(x, y); break;
    case Drag::Capture: captureMouseMove(x, y); break;
    case Drag::Gradient: gradientMouseMove(x, y); break;
    case Drag::Stencil: stencilMouseMove(x, y); break;
    case Drag::Reference: referenceMouseMove(x, y); break;
    case Drag::ForgeSphere:
        if (interactiveStrokes_) zsDrag_.pendingMove = true, zsDrag_.atX = x, zsDrag_.atY = y; // (flushForgeSphereDrag)
        else forgesphereDragTo(x, y);
        break;
    case Drag::Tube: tubeDragTo(x, y); break;
    case Drag::AirStroke: airStrokeTo(x, y); break;
    case Drag::Eyedropper: eyedropperMove(); break;
    case Drag::QuickRemesh: break; // (remeshes when let go)
    case Drag::RefreshTopology: refreshTopologyTo(x, y); break; // (the drag key held, on the model: PanelRetopo.cpp)
    case Drag::SizeScrub:
        sizeScrubDx_ += dx;
        radiusPx_ = drawSizeScrub(sizeScrubStart_, sizeScrubDx_);
        break;
    case Drag::None: break;
    }
}

// How far a zoom drag zooms in (negative: out). dragging up (forward) zooms out; the SculptForge and
// Blender styles zoom in. Maya (#32): a drag to the right zooms in, as Maya's own dolly (Preferences > Input >
// Zoom drag can make it vertical). Invert zoom turns either around.
float App::zoomDragAmount(float dx, float dy) const {
    float a = mayaStyle() && uiPrefs_.mayaZoomHorizontal ? dx : classicStyle() ? dy : -dy;
    if (uiPrefs_.invertZoom) a = -a;
    return a * 0.05f;
}

void App::trackModOrder() {
    const SDL_Keymod now = SDL_GetModState();
    const bool alt = (now & SDL_KMOD_ALT) != 0, ctrl = (now & SDL_KMOD_CTRL) != 0;
    if (!alt || !ctrl) altBeforeCtrl_ = false;
    else if (!(modOrderLast_ & SDL_KMOD_CTRL)) altBeforeCtrl_ = (modOrderLast_ & SDL_KMOD_ALT) != 0; // Ctrl just went down
    modOrderLast_ = now;
}

// The mouse wheel: toward the view's centre, or (Preferences > Input > Wheel zooms toward the pointer, #134) toward
// the surface point under the pointer, which stays under it: the camera and its target scale about that point.
// Beside the model, the point at the target's depth under the pointer.
void App::wheelZoom(float x, float y, float steps) { zoomAt(x, y, steps, uiPrefs_.wheelZoomToPointer); }

void App::zoomAt(float x, float y, float steps, bool toPointer) {
    navLearned_ |= 2;
    const float before = camera_.distance;
    camera_.zoom(steps);
    if (!toPointer || before <= 0.0f) return;
    const float f = camera_.distance / before;
    glm::vec3 origin, dir;
    canvasRay(x, y, origin, dir);
    dir = glm::normalize(dir);
    const bool canPick = !solverBusy() && previewLod_ < 0; // (mid-stroke the solver thread owns the mesh)
    if (canPick) doc_.syncBvh();
    RayHit hit;
    glm::vec3 p;
    if (canPick && pick(x, y, hit)) {
        p = glm::vec3(doc_.activePartInfo().transform * glm::vec4(hit.position, 1.0f)); // (a moved linked copy, #94)
    } else {
        const glm::vec3 fwd = camera_.forward();
        const float along = glm::dot(dir, fwd);
        if (std::abs(along) < 1e-6f) return;
        p = origin + dir * (glm::dot(camera_.target - origin, fwd) / along);
    }
    camera_.target = p + (camera_.target - p) * f;
}

void App::resetView() {
    camera_.yaw = camera_.pitch = camera_.roll = 0.0f; // the view a new model opens with: from the front
    camera_.ortho = false;
    autoOrtho_ = false;
    frameView(sceneBounds());
    status_ = "View reset";
}

void App::orbitBy(float x, float y, float dx, float dy, bool mouse) {
    navLearned_ |= 1;
    // Split view: a pane with a fixed lens (Front, Right, Top) keeps its direction; the drag turns nothing (not even about a
    // pivot, which would slide the target).
    if (uiPrefs_.splitView && uiPrefs_.splitLens[splitActive_]) return;
    if (autoOrtho_) { // an axis view turned: back to perspective (Blender's Auto Perspective)
        camera_.ortho = false;
        autoOrtho_ = false;
    }
    if (!orbitPivotPicked_) { // once per drag, where it began: no readback while the view turns
        orbitPivotPicked_ = true;
        orbitPivot_ = orbitPivotAt(x - dx, y - dy);
        if (orbitPivot_) camera_.targetDepthOf(*orbitPivot_);
    }
    if (!orbitStarted_) {
        orbitRaw_ = camera_;
        orbitStarted_ = true;
    }
    const int lock = forceTurntable_ ? 1 : uiPrefs_.orbitLock;
    // Preferences > Input > Mouse orbit speed scales the angle per pixel in every input style; the pen's drags were
    // scaled by its own View speed already. The roll's sweep is an angle about the view's centre: scaled the same.
    const float speed = mouse && !forceTurntable_ ? clampMouseOrbitSpeed(uiPrefs_.mouseOrbitSpeed) : 1.0f;
    const float roll = (lock == 2 || lock == 3) ? rollSweep(x, y, dx, dy) : 0.0f;
    dx *= speed;
    dy *= speed;
    if (lock == 1) orbitRaw_.orbit(dx, dy);
    else if (lock == 2) orbitRaw_.orbitAbout(glm::vec3(1, 0, 0), dx, dy, roll * speed);
    else if (lock == 3) orbitRaw_.orbitAbout(glm::vec3(0, 0, 1), dx, dy, roll * speed);
    else orbitRaw_.orbitFree(dx, dy);
    // Holding Shift snaps to the nearest view along an axis; letting go continues from where the cursor took it.
    const glm::quat q = (inputMods(false) & SDL_KMOD_SHIFT) ? Camera::snapped(orbitRaw_.orientation()) : orbitRaw_.orientation();
    if (orbitPivot_) camera_.turnAbout(q, *orbitPivot_);
    else camera_.setOrientation(q);
}

// Orbit around the pointer: the nearest visible Part's surface under (x, y), in world space; none over the background,
// with the preference off, in demos (their scripted moves turn about the target), or while the mesh is busy
// (mid-stroke, a preview level). Another Part under the pointer counts as the background, so a reference model never moves
// the pivot, when Lock camera is on (Shift+L) or the Parts are in X-Ray (the others are see-through).
std::optional<glm::vec3> App::orbitPivotAt(float x, float y) {
    if (!uiPrefs_.orbitAtPointer || forceTurntable_ || solverBusy() || previewLod_ >= 0) return std::nullopt;
    doc_.syncBvh();
    RayHit hit;
    const int part = pickShown(x, y, &hit); // (what the view draws: not a hidden cutter, the Boolean result's own surface)
    if (part >= 0 && part != doc_.activePart && (uiPrefs_.airStrokes || renderSettings_.xray)) {
        if (renderSettings_.xray && pick(x, y, hit)) return hit.position; // (the active Part seen through the others)
        return backgroundOrbitPivot();
    }
    if (part < 0) return backgroundOrbitPivot();
    return hit.position;
}

// A rotation that starts over the background: when the view's middle is on the model, turning about it keeps the model
// near (as before); when it is on empty space (a small model panned aside), that swings the model off the screen. Then
// turn about where the last stroke landed if that is in view, else about the middle of the scene's box, or of what shows of it when that is off screen.
std::optional<glm::vec3> App::backgroundOrbitPivot() {
    const CanvasRect c = canvasRect();
    if (c.w <= 0.0f || c.h <= 0.0f) return std::nullopt;
    const float cx = c.x + c.w * 0.5f * (1.0f + camera_.shift.x), cy = c.y + c.h * 0.5f * (1.0f - camera_.shift.y);
    RayHit middle;
    if (pickShown(cx, cy, &middle) >= 0) return std::nullopt;
    const glm::mat4 vp = camera_.projection() * camera_.view();
    auto onScreen = [&](const glm::vec3& p, glm::vec2& out) {
        const glm::vec4 h = vp * glm::vec4(p, 1.0f);
        if (!(h.w > 0.0f)) return false;
        out = glm::vec2(c.x + (h.x / h.w * 0.5f + 0.5f) * c.w, c.y + (1.0f - h.y / h.w) * 0.5f * c.h);
        return std::isfinite(out.x) && std::isfinite(out.y);
    };
    glm::vec2 s;
    if (const auto last = lastStrokePoint(); last && onScreen(*last, s) && c.contains(s.x, s.y)) return last;
    const AABB b = sceneBounds();
    if (!b.valid()) return std::nullopt;
    if (onScreen(b.center(), s) && c.contains(s.x, s.y)) return b.center();
    glm::vec2 lo(1e30f), hi(-1e30f);
    for (int k = 0; k < 8; ++k) {
        if (!onScreen(glm::vec3((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z), s))
            return std::nullopt; // (reaches behind the eye: no sure middle)
        lo = glm::min(lo, s);
        hi = glm::max(hi, s);
    }
    lo = glm::max(lo, glm::vec2(c.x, c.y)); // what shows of it
    hi = glm::min(hi, glm::vec2(c.x + c.w, c.y + c.h));
    if (lo.x >= hi.x || lo.y >= hi.y) return std::nullopt;
    // The point on the ray through that middle at the depth of the box's centre.
    glm::vec3 o, d;
    canvasRay((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, o, d);
    const float along = glm::dot(d, camera_.forward());
    if (!(along > 1e-6f)) return std::nullopt;
    return o + d * (glm::dot(b.center() - o, camera_.forward()) / along);
}

void App::noteStrokePoint(const glm::vec3& local) {
    if (!std::isfinite(local.x + local.y + local.z)) return;
    lastStrokeLocal_ = local;
    lastStrokePart_ = doc_.activePart;
}

// The last stroke's place in the scene; none before the first stroke, or once its Part is gone or the spot is off it.
std::optional<glm::vec3> App::lastStrokePoint() const {
    const int i = lastStrokePart_;
    if (i < 0 || i >= doc_.partCount()) return std::nullopt;
    const AABB local = doc_.partMesh(i).bounds();
    if (!local.valid()) return std::nullopt;
    const glm::vec3 pad = local.extent() * 0.01f + glm::vec3(1e-4f);
    if (glm::any(glm::lessThan(lastStrokeLocal_, local.min - pad)) || glm::any(glm::greaterThan(lastStrokeLocal_, local.max + pad)))
        return std::nullopt;
    return glm::vec3(doc_.parts[size_t(i)].transform * glm::vec4(lastStrokeLocal_, 1.0f));
}

void App::rollBy(float x, float y, float dx, float dy) {
    camera_.setOrientation(camera_.orientation() * glm::angleAxis(-rollSweep(x, y, dx, dy), glm::vec3(0, 0, 1)));
}

float App::rollSweep(float x, float y, float dx, float dy) const {
    // The angle the cursor sweeps around the view's centre (near the centre, a sideways drag turns by its length):
    // where the target is on screen, off the canvas centre by the lens shift (Camera::frame).
    const CanvasRect c = canvasRect();
    const glm::vec2 centre(c.x + c.w * 0.5f * (1.0f + camera_.shift.x), c.y + c.h * 0.5f * (1.0f - camera_.shift.y));
    const glm::vec2 now(x, y), before(x - dx, y - dy);
    float angle = 0.0f;
    if (glm::length(now - centre) > 20.0f && glm::length(before - centre) > 20.0f) {
        const glm::vec2 a = before - centre, b = now - centre;
        angle = std::atan2(a.x * b.y - a.y * b.x, glm::dot(a, b));
    } else {
        angle = dx * 0.008f;
    }
    return angle;
}

void App::onMouseUp() {
    SF_SPAN("mouse up");
    if (holdingPointer_ && !std::exchange(viewWhileHeld_, false)) {
        heldPointer_.push_back(heldNow(HeldPointer::Up, mouseX_, mouseY_));
        return;
    }
    rollPending_ = false;
    rollSideways_ = false;
    rightClick_.pending = rightClick_.down = false;
    if (centreClick_.pending) { // Alt+middle click: pressed and let go without moving
        const bool fire = centreClick_.release; // another button's, a pen's or a touch's release only drops it
        centreClick_.pending = false;
        if (fire) centreViewOnPointer(centreClick_.upX, centreClick_.upY);
    }
    zsMenu_.armed = false;
    tubeMenu_.armed = false;
    orbitStarted_ = false;
    orbitPivotPicked_ = false;
    orbitPivot_.reset();
    panFromAlt_ = false;
    if (drag_ == Drag::Eyedropper) eyedropperRelease(); // commits the colour under the pointer
    if (drag_ == Drag::NavWidget) navWidgetRelease(); // the orientation widget: a click (turn there) or a double-click (frame)
    if (drag_ == Drag::Select) selectionMouseUp();
    if (drag_ == Drag::QuickRemesh) quickRemesh(RemeshTrigger::Quick);
    if (drag_ == Drag::RefreshTopology) refreshTopologyRelease();
    if (drag_ == Drag::Insert && !insertType_.empty()) {
        // The drag's length on screen, as a size at the surface point's depth (at least a small default).
        const float px = std::max(insertPx_, 12.0f * uiScale_);
        const float worldPerPx = insertWorldPerPx();
        if (insertType_ == "cutter") { // a cutter preset or a saved cutter (cutter_preset): the drag spans it
            glm::vec3 at = insertAt_, normal = insertNormal_;
            Args cutter{{"keep_active", true}, {"unit", std::string(lengthUnit().id)}};
            cutter[insertMeshKey_ == "file" ? "file" : "preset"] = insertMeshValue_;
            if (insertPx_ > 4.0f) {
                // A drag spans the cutter: its long side (a round one's diameter) runs from where it started to where it ended, on the
                // tangent plane there, centred on the surface under the middle of the drag.
                glm::vec3 origin, dir;
                partRay(mouseX_, mouseY_, origin, dir);
                const float facing = glm::dot(dir, insertNormal_);
                const float along = std::abs(facing) > 1e-4f ? glm::dot(insertAt_ - origin, insertNormal_) / facing : -1.0f;
                glm::vec3 across = along > 0.0f ? origin + dir * along - insertAt_ : glm::vec3(0.0f);
                across -= insertNormal_ * glm::dot(across, insertNormal_);
                const float span = glm::length(across);
                if (span > 1e-6f) {
                    RayHit middle;
                    if (pick((insertX_ + mouseX_) * 0.5f, (insertY_ + mouseY_) * 0.5f, middle)) {
                        at = middle.position;
                        normal = middle.normal;
                    } else {
                        at = insertAt_ + across * 0.5f;
                    }
                    const CutterPreset* preset = insertMeshKey_ == "file" ? nullptr : findCutterPreset(insertMeshValue_);
                    cutter["size"] = double(preset && preset->length > 0.0f ? span / preset->length : span);
                    cutter["dx"] = double(across.x);
                    cutter["dy"] = double(across.y);
                    cutter["dz"] = double(across.z);
                } else {
                    cutter["size"] = double(2.0f * px * worldPerPx);
                }
            } else if (cutterSize_ > 0.0f) {
                cutter["size"] = double(cutterSize_);
            }
            cutter["x"] = double(at.x);
            cutter["y"] = double(at.y);
            cutter["z"] = double(at.z);
            cutter["nx"] = double(normal.x);
            cutter["ny"] = double(normal.y);
            cutter["nz"] = double(normal.z);
            if (cutterDepth_ > 0.0f) cutter["depth"] = double(cutterDepth_);
            runCommand("cutter_preset", cutter);
        } else {
            Args args{{"x", double(insertAt_.x)}, {"y", double(insertAt_.y)},
                      {"z", double(insertAt_.z)}, {"nx", double(insertNormal_.x)},
                      {"ny", double(insertNormal_.y)}, {"nz", double(insertNormal_.z)},
                      {"size", double(2.0f * px * worldPerPx)},
                      // the drag's direction on screen turns it about the normal
                      {"twist", insertPx_ > 4.0f ? double(glm::degrees(std::atan2(mouseY_ - insertY_, mouseX_ - insertX_))) : 0.0}};
            args = withSymmetryArgs(std::move(args));
            styleInsertArgs(args);
            if (uiPrefs_.insertMask == 1) args["mask"] = true; // (Append > Insert on the model > Mask the inserted piece)
            else if (uiPrefs_.insertMask == 2 && !insertNewPart()) args["mask_original"] = true; // (... > Mask the original)
            static const char* const kPivots[] = {"base", "click", "centre"};
            args["pivot"] = std::string(kPivots[uiPrefs_.insertPivotAt]); // (read by afterCommand: where the Gizmo's pivot lands)
            if (insertNewPart()) args["new_part"] = true;
            if (insertType_ == "mesh") { // your own mesh: a Part's copy, a file or a set's item (insert_mesh)
                args[insertMeshKey_] = insertMeshValue_;
                if (insertMeshKey_ == "set") args["index"] = double(insertSet_.index);
                runCommand("insert_mesh", args);
            } else {
                args["type"] = insertType_;
                runCommand("insert_primitive", args);
            }
            if (lastCommandOk_ && args.contains("new_part")) chainInsertUndo();
            if (lastCommandOk_) advanceInsert();
        }
    }
    if (drag_ == Drag::Stroke && !maskClickPending_) steadyCatchUp(); // Steady Stroke: on to the pointer (Precision.cpp)
    if (drag_ == Drag::Stroke && haveLastDab_ && !asyncStroke_) noteStrokePoint(lastDabCentre_);
    if (drag_ == Drag::SizeScrub) status_ = drawSizeStatus();
    if (drag_ == Drag::Stroke && maskClickPending_) maskClickRelease(); // Ctrl+click: blur / sharpen the mask
    else if (drag_ == Drag::Stroke && screenFirst_ != ScreenFirst::Off && interactiveStrokes_ && screenFirstRelease(true)) {
        if (doc_.mesh.micro) screenFirstFlush(); // (now, in this frame: a Micro level is drawn from the very heights and points a lay moves)
    } else if (drag_ == Drag::Stroke && liveMoveRelease()) {
    } else if (drag_ == Drag::Stroke && asyncStroke_) {
        // Predictive strokes: letting go doesn't wait for the dabs still to place; the solver carries on and
        // pumpStroke ends the stroke once they are on screen (anything that needs the document first ends it).
        strokeFinishing_ = true;
        strokeEndWorkMs_ = 0.0;
        strokeFinalizeCount_ = 0;
        // (even with nothing left to place: the stroke's end work runs on the solver thread, pumpStroke)
    } else if (drag_ == Drag::Stroke) endStroke();
    if (drag_ == Drag::MaskCanvas) maskCanvasRelease();
    if (drag_ == Drag::PartClick) partClickRelease();
    if (drag_ == Drag::Guide) guideRelease();
    if (drag_ == Drag::UvTool) uvToolRelease();
    if (drag_ == Drag::Sculptable) sculptableMouseUp();
    if (drag_ == Drag::Capture) captureMouseUp();
    if (drag_ == Drag::Gradient) gradientMouseUp();
    if (drag_ == Drag::Stencil) stencilMouseUp();
    if (drag_ == Drag::Reference) referenceMouseUp();
    if (drag_ == Drag::ForgeSphere) forgesphereRelease();
    if (drag_ == Drag::Tube) tubeRelease();
    if (drag_ == Drag::AirStroke) airStrokeRelease();
    gizmoRelease();
    drag_ = Drag::None;
    dragFromPen_ = false;
    pointerDragMoved_ = false;
    penNavButton_ = 0;
}

void App::onKey(SDL_Keycode key, SDL_Keymod mod, bool repeat) {
    if (tubeKey(key, mod)) return;   // Esc / Undo / Redo during a tube stroke or point drag drop it (PanelTube.cpp)
    if (cutPolylineKey(key)) return; // Enter ends a Cut Polyline, Esc drops it (PanelCut.cpp)
    if (gradientKey(key)) return;    // Enter keeps a Line Gradient, Esc takes it back (LineGradient.cpp)
    if (referenceKey(key, mod)) return; // Adjust Reference's keys, Enter / Esc ends it (ReferenceImages.cpp)
    if (stencilKey(key, mod)) return; // Adjust Stencil's keys, Enter / Esc ends it (StencilOverlay.cpp)
    if (key == SDLK_ESCAPE && drag_ == Drag::Gizmo && gizmoCancel()) return; // a drag under way: put back (Gizmo.cpp)
    if (key == SDLK_ESCAPE && drag_ == Drag::Select && isCutShape(selectShape_)) { // a cut being drawn: nothing is cut (what waits already stays)
        drag_ = Drag::None;
        selectPath_.clear();
        selectSpace_ = false;
        status_ = "Cut dropped";
        return;
    }
    if (key == SDLK_ESCAPE && radial_.menu >= 0) {
        closeRadialMenu();
        return;
    }
    if (key == SDLK_ESCAPE && strokePopup_.open) { // one Esc: the popup closes and a latch it left on ends with it
        closeStrokePopup();
        if (strokeLatch() != StrokeLatch::None) setStrokeLatch(StrokeLatch::None);
        return;
    }
    if (key == SDLK_ESCAPE && strokeLatch() != StrokeLatch::None && drag_ == Drag::None) { // a latched Smooth / Mask / Select / shape off
        setStrokeLatch(StrokeLatch::None);
        return;
    }
    if (const int step = brushSizeStep(actions_.actionForKey(key, mod)); step && insertSetActive()) {
        // an insert set: the brush size keys ([ and ]) step through it (the drag sets the size, not the brush's)
        selectInsertSetItem(insertSet_.index + step);
        return;
    }
    if (key == SDLK_ESCAPE && eyedropperArmed_) { // the Eyedropper off
        eyedropperCancel();
        eyedropperArmed_ = false;
        status_ = "Eyedropper off";
        return;
    }
    if (key == SDLK_ESCAPE && guidesMode_ && drag_ != Drag::Guide) { // the QRemesh Guides brush off
        leaveGuides();
        status_ = "Quad Remesh Guides off";
        return;
    }
    if (key == SDLK_ESCAPE && faceGroupMode_ && drag_ != Drag::Stroke) { // the Face group brush off (PanelFaceGroupBrush.cpp)
        leaveFaceGroup();
        status_ = "Face group brush off";
        return;
    }
    if (key == SDLK_ESCAPE && polyMode_ && drag_ == Drag::None) { // Polygon mode off (PanelPolygon.cpp)
        setPolyMode(false);
        return;
    }
    if (key == SDLK_ESCAPE && drag_ == Drag::Insert) { // a drag placing a piece: Esc drops it, nothing was inserted (Insert stays on)
        drag_ = Drag::None;
        status_ = "Insert cancelled";
        return;
    }
    if (key == SDLK_ESCAPE &&
        (!insertType_.empty() || tubeDraw_ || curvePushMode_ || edgesMode_ || facePlacing_ || loopPick_ != LoopPick::Off)) { // Append > Insert
        const bool push = curvePushMode_, tube = tubeDraw_, insert = !insertType_.empty(), edges = edgesMode_, loop = loopPick_ != LoopPick::Off; // (#34), Draw Tube, Edges mode,
        leaveDrawModes();                                                            // Place Landmarks off
        status_ = tube ? "Tube: Draw Tube off" : push ? "Push along curve off" : insert ? "Insert off" : edges ? "Edges mode off" : loop ? "Edge loop pick off" : "Place Landmarks off";
        return;
    }
    if (key == SDLK_ESCAPE && forgesphereActive() && forgesphereReturnPart_ >= 0 && drag_ == Drag::None && !zsMenu_.open) {
        leaveDrawModesStatus(); // a new Forge Sphere Part: back to the Part before it
        return;
    }
    if (captureShortcutKey(key, mod)) return; // Ctrl+Alt+click a button, then press its new key
    if (uvEditorKey(key, mod)) return;        // keys over the UV Editor's view (PanelUvEditor.cpp)
    if (garmentKey(key, mod)) return;         // keys over the Pattern window (PanelGarments.cpp)
    if (key == SDLK_ESCAPE && capture_.armed) { // Capture from view waiting for its square (PanelKelvinlet.cpp)
        capture_.armed = false;
        status_ = "Capture cancelled";
        return;
    }
    if (libraryKey(key, mod)) return;        // , Library, B / M pickers, S / I pop-ups (Library.cpp)
    if (key == SDLK_ESCAPE && gizmoActive() && drag_ != Drag::Gizmo) { // Esc leaves Move / Scale / Rotate / All
        setGizmoMode(GizmoMode::Off);
        return;
    }
    // Esc leaves Clean view once nothing else wants it: no drag, and no menu, pop-up, picker or text field (each closes
    // itself on this same Esc when it is drawn, a frame later; the Quick Menu and the pickers are windows, not pop-ups).
    const bool escBusy = quickMenu_.open || pickerOpen() || palette_.isOpen() || zsMenu_.open || tubeMenu_.open ||
                         ui::TextFieldFocused() || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (key == SDLK_ESCAPE && cleanView_ && !(mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT | SDL_KMOD_GUI)) &&
        drag_ == Drag::None && !escBusy && !actions_.actionForKey(key, mod)) {
        setCleanView(false);
        return;
    }
    // Blender's Emulate Numpad: the number row works as the numpad, unless the key itself has an action.
    // (Ctrl+1..5 switch Benches elsewhere; here Ctrl+number stays Blender's Ctrl+numpad views, as Blender users know it.)
    auto benchKey = [](const Action* a) { return a && a->id.rfind("ui.bench.", 0) == 0; };
    if (blenderStyle() && uiPrefs_.emulateNumpad && key >= SDLK_0 && key <= SDLK_9 &&
        (!actions_.actionForChord(chordFromEvent(key, mod)) || benchKey(actions_.actionForChord(chordFromEvent(key, mod)))))
        key = key == SDLK_0 ? SDLK_KP_0 : SDL_Keycode(SDLK_KP_1 + (key - SDLK_1));
    keyDown_ = key; // a radial menu's key holds it open until this key is let go (RadialMenu.cpp)
    actions_.setSequenceWindow(uiPrefs_.twoKeyWindow);
    actions_.setTwoKeyShortcuts(uiPrefs_.twoKeyShortcuts);
    if (key == SDLK_ESCAPE && drainQueue_.empty() && moveSet_.waiting && !moveSet_.dropped) return moveSetDrop();
    if (key == SDLK_ESCAPE && !drainQueue_.empty()) { // Esc drops the commands waiting for the stroke
        const bool save = saveQueued();
        drainQueue_.clear();
        heldPointer_.clear();
        behindBack();
        holdingPointer_ = false;
        if (std::exchange(continueAfterSave_, false)) discardAction_ = nullptr; // (the Save that Open or Quit waited for)
        status_ = save ? "Not saved: cancelled" : "Finishing stroke (queued commands cancelled)";
        return;
    }
    // A Ctrl+Shift press that has not moved yet (a click that isolates, hides or shows) gives way to a shortcut typed meanwhile:
    // the key wins, and the release afterwards does not hide or show anything (no "Nothing visible inside the rectangle" for it).
    if (drag_ == Drag::Select && selectTarget_ == SelectTarget::Hide && !selectMoved_ && !isModifierKey(key) && actions_.actionForKey(key, mod)) {
        drag_ = Drag::None;
        selectPath_.clear();
    }
    ++interactiveCommand_;
    actions_.handleKey(key, mod, repeat);     // the shortcut map: Config.cpp initActions()
    --interactiveCommand_;
    keyDown_ = SDLK_UNKNOWN;
}

// ---------------------------------------------------------------------------
// Strokes
// ---------------------------------------------------------------------------

bool App::alongNormalBrush(BrushType t) const {
    return t == BrushType::Move || t == BrushType::Tendril || t == BrushType::KelvinSnake || t == BrushType::KelvinGrab;
}

// Along the normal (from the discussions): with the invert key held as the stroke begins (Preferences > Input >
// Along the normal), the grab slides along the average normal under the brush rather than across the view. These
// brushes don't use the invert key otherwise (Alt flips only Elastic Tendril's click-without-moving bump).
void App::beginAlongNormal(const RayHit& hit, float radius) {
    strokeAlongNormal_ = false;
    if (!alongNormalBrush(strokeBrush_) || uiPrefs_.alongNormal == 2) return;
    const bool key = (inputMods() & SDL_KMOD_ALT) != 0 || (erasing() && eraserAction() == PenAction::Invert);
    if (uiPrefs_.alongNormal == 0 && !key) return;
    glm::vec3 n = brushAreaNormal(doc_.mesh, doc_.bvh, hit.position, std::max(radius, 1e-6f), focalShift_);
    if (glm::length(n) < 0.5f) n = hit.normal;
    if (glm::length(n) < 0.5f) return;
    if (glm::dot(n, partCamera().forward()) > 0.0f && glm::dot(hit.normal, partCamera().forward()) < 0.0f) n = -n; // (outward, to the viewer)
    strokeAlongNormal_ = true;
    alongNormalDir_ = glm::normalize(n);
    alongNormalAnchor_ = hit.position;
    alongNormalStartY_ = lastY_;
    strokeInvert_ = invertToggle_; // (the key chose the direction, it doesn't invert the stroke)
    status_ = std::string(brushLabel(strokeBrush_)) + ": along the normal";
}

// The point on the normal line the cursor asks for: nearest the cursor's ray, or, when the normal points at the
// viewer (the cursor can't say how far along it), by how far the cursor went up since the press.
glm::vec3 App::alongNormalTarget(float x, float y) const {
    glm::vec3 origin, dir;
    partRay(x, y, origin, dir);
    float s = 0.0f;
    if (!lineRayClosest(alongNormalAnchor_, alongNormalDir_, origin, dir, s))
        s = (alongNormalStartY_ - y) * partCamera().worldPerPixel(alongNormalAnchor_, canvasHeight());
    return alongNormalAnchor_ + alongNormalDir_ * s;
}

std::shared_ptr<const PartBlendField> App::blendPartsAtStroke(float x, float y, RayHit& hit) {
    if (!uiPrefs_.blendParts || !strokeSculpt_ || doc_.partCount() < 2 || doc_.mesh.micro) return nullptr;
    if (!doc_.sculptor.dyntopo.enabled) {
        if (strokeBrush_ != BrushType::Smooth) return nullptr;
        return partBlendCache_ = partBlendField(doc_, partBlendCache_);
    }
    // (the brushes Dynamic remeshes under; not with subdivision levels)
    const BrushType b = strokeBrush_;
    if (b == BrushType::Move || b == BrushType::Morph || b == BrushType::Cloth || b == BrushType::Tendril || isKelvinletBrush(b) ||
        !dyntopoBlocker(doc_.mesh).empty())
        return nullptr;
    const glm::mat4& place = doc_.activePartInfo().transform;
    const glm::vec3 center = glm::vec3(place * glm::vec4(hit.position, 1.0f));
    const float scale = std::max({glm::length(glm::vec3(place[0])), glm::length(glm::vec3(place[1])), glm::length(glm::vec3(place[2]))});
    const float radius = radiusPx_ * partCamera().worldPerPixel(hit.position, canvasHeight()) * scale;
    if (!std::isfinite(radius) || !std::isfinite(center.x + center.y + center.z)) return nullptr;
    const std::vector<int> touched = partsTouching(doc_, center, radius);
    if (touched.empty()) return nullptr;
    const CommandResult r = blendPartsIntoActive(doc_, touched);
    status_ = r.message;
    if (!r.ok) return nullptr;
    clearLods();
    doc_.syncBvh();
    RayHit again;
    if (pick(x, y, again)) hit = again; // (the same surface, now the merged Part's)
    else hit = RayHit{0.0f, 0u, center, hit.normal}; // (the merged Part is in scene space: the press point, no triangle of the old mesh)
    return nullptr;
}

void App::beginStroke(float x, float y, const RayHit& pressHit) {
    if (pictureLiftWaits_) drainStrokeDabs(0.0); // (a stroke begun any other way than by a press: the one still catching up gets its dabs first, this one clears the queue)
    RayHit hit = pressHit; // (Blend across Parts may merge the Part first: the stroke then starts on the merged one)
    if (storeSculptLocked()) { // a members-only store build with its gate closed (PanelStoreMembership.cpp; normally no input gets here)
        drag_ = Drag::Orbit;
        return;
    }
    if (doc_.mesh.micro && !renderSettings_.showMicro) { // the strokes would land on detail that isn't drawn
        status_ = "Micro detail is hidden: show it (Micro in the right shelf) to sculpt on it";
        drag_ = Drag::Orbit;
        return;
    }
    refreshSymmetryPivot(); // (local symmetry: the active Part's centre as the stroke starts)
    strokeBrush_ = activeBrush();
    strokeSlot_ = heldSlot(); // a Shift / Ctrl brush: its own Intensity (ModifierBrush.cpp)
    strokeAlongNormal_ = false;
    straight_ = {};
    straight_.shiftAtStart = (inputMods() & SDL_KMOD_SHIFT) != 0;
    strokeAltSmooth_ = false;
    precision_.reset(glm::vec2(x, y)); // (Precision.cpp)
    dabAccuracy_ = {};
    precisionActive_ = false;
    steadyCursor_ = glm::vec2(x, y);
    grabScreen_ = glm::vec2(x, y);
    grabScreenOffset_ = glm::vec2(0.0f);
    pickSmoother_.reset();
    strokeInvert_ = invertToggle_ != (((inputMods() & SDL_KMOD_ALT) != 0) || (erasing() && eraserAction() == PenAction::Invert));
    // Shift with the Paint brush smooths the colour (vertex colours or texels) and never the shape; with a sculpt brush
    // (Rgb on) it still smooths the shape.
    strokeColourSmooth_ = strokeBrush_ == BrushType::Smooth && paintMode_;
    strokePaint_ = strokeColourSmooth_ || (strokeBrush_ != BrushType::Smooth && (paintMode_ || paintRgb_));
    strokeSculpt_ = !(strokePaint_ && paintMode_);
    if (strokeSculpt_) { // a coarse Part inside a much denser one (after a bake): say so, once per pair
        uint32_t denseId = 0;
        const std::string note = doc_.buriedPartNote(&denseId);
        if (!note.empty() && buriedHintShown_.insert({doc_.activePartInfo().id, denseId}).second) toastInViewport(note, 6.0);
    }
    const std::shared_ptr<const PartBlendField> blend = blendPartsAtStroke(x, y, hit);
    // Show SculptForge on Discord: a stroke counts as activity (Idle five minutes after the last input or stroke).
    // When it started, never where, what or on which file (PanelIntegrations.cpp).
    discordStrokeAt_ = double(SDL_GetTicksNS()) * 1e-9;
    const BrushRecipe* recipe = strokeRecipe();
    { // the brush's own pressure curve (Precision.cpp)
        const auto it = brushCurves_.find(pressureCurveKey(strokeBrush_, recipe));
        strokeCurve_ = it == brushCurves_.end() ? PressurePoints() : it->second;
    }
    haveLastDab_ = false;
    doc_.sculptor.draftStrokes = draftStrokes() && asyncStrokeAllowed(); // (AsyncStroke.cpp)
    doc_.sculptor.adaptiveDabs = fastBigBrushes();
    doc_.sculptor.keepEditable = doc_.mesh.micro && keepStrokesEditable(); // (Forge Ink: micro levels only)
    // Big brushes where the CPU has room: the exact normals the analytic ones defer land at the pen-up. On a 4-core
    // floor machine that cost more than it saved (E-core floor, 120 px release 0.5 -> 1.3 s), and at 120 px even on
    // the 3060 (release +190 ms for -45 ms lag); from 160 px on 6+ threads it wins (3060 240 px p50 428 -> 283 ms,
    // release +50). SF_ANALYTIC_NORMALS=0/1 forces it (A/B).
    static const int analyticNormals = [] {
        if (const char* e = std::getenv("SF_ANALYTIC_NORMALS")) return e[0] != '0' ? 1 : 0;
        return !simulatedFloorTier() && std::thread::hardware_concurrency() >= 6 ? -1 : 0; // -1: by brush size
    }();
    doc_.sculptor.analyticNormals = analyticNormals == 1 || (analyticNormals == -1 && radiusPx_ >= 160.0f);
    fusedDabs_ = 64.0;
    if (drape_) finishDrape(true); // (PanelDrape.cpp: the stroke sculpts the kept result)
    if (strokeSculpt_ && !recipe && strokeBrush_ == BrushType::Cloth) prepareClothColliders(); // (PanelCloth.cpp)
    BrushAlpha::finishCreature(doc_.brushAlpha, true); // (picked a moment ago: the full alpha, never its tile)
    meshReadOver(); // (its dabs go onto the mesh)
    if (!doc_.sculptor.beginStroke(doc_.mesh,
                                   !strokeSculpt_ ? std::string("Paint") : recipe ? recipe->name : brushLabel(strokeBrush_),
                                   strokeSculpt_ ? doc_.activeLayer : -1)) {
        status_ = "Active layer weight is 0 - raise it to sculpt into the layer";
        drag_ = Drag::Orbit;
        return;
    }
    drag_ = Drag::Stroke;
    ++strokesBegun_;
    doc_.sculptor.partBlend = blend; // (only once the stroke has begun: endStroke takes it away again)
    noteStrokePoint(hit.position); // (the first dab: where it began; the last dab replaces it as the stroke ends)
    playingLayer_ = -1;
    if (strokeType_ == StrokeType::DragRect || strokeType_ == StrokeType::DragDot) doc_.sculptor.holdTopology(); // (they re-stamp)
    // (Only when there are LODs: clearing forgets which mesh was shown, so the next frame sent the whole mesh
    // again, 0.3 s at 21M triangles before the first dab showed.)
    if (!lods_.empty() || previewLod_ >= 0) clearLods();
    beginPaintStroke();
    if (doc_.sculptor.dyntopo.enabled && strokeSculpt_ && !dyntopoBlocker(doc_.mesh).empty())
        status_ = "Dynamic is on, but this Part has subdivision levels: sculpting without remeshing (Draw > Freeze "
                  "Levels + Dynamic)";
    lastX_ = x;
    lastY_ = y;
    strokePath_.reset(x, y);
    rollTiler_ = RollTiler();
    rollStroke_ = alphaOptions_.roll && (strokeType_ == StrokeType::Dots || strokeType_ == StrokeType::LazyMouse);
    dabQueue_.clear();
    queuedViews_.clear();
    dabSeconds_ = prepSeconds_ = 0.0; // measured again: the mesh and the brush may have changed
    // Predictive strokes (AsyncStroke.cpp): the solver thread, the ghost's first estimate (the picked triangle);
    // the stroke's own copies of the recipe and the alpha, which the solver thread reads (DabSettings).
    screenFirstBegin(); // (ScreenFirst.cpp: off outside tests)
    asyncStroke_ = screenFirst_ == ScreenFirst::Off && asyncStrokeAllowed();
    strokeRecipe_ = asyncStroke_ && recipe ? std::make_shared<const BrushRecipe>(*recipe) : nullptr;
    strokeAlpha_ = nullptr;
    if (asyncStroke_ && !doc_.brushAlpha.empty()) // (a Creature Skin alpha is shared, not copied: 16 MB)
        if (!(strokeAlpha_ = BrushAlpha::shared(doc_.brushAlpha))) strokeAlpha_ = std::make_shared<const BrushAlpha>(doc_.brushAlpha);
    pointerLatest_ = glm::vec2(x, y);
    pointerLatestAt_ = pointerEventSeconds();
    penPredictor_.reset(pointerLatest_, pointerLatestAt_);
    {
        const glm::vec3 n = glm::dot(hit.normal, partCamera().forward()) > 0.0f ? -hit.normal : hit.normal;
        ghostFrame_ = {hit.position, glm::length(n) > 0.0f ? glm::normalize(n) : -partCamera().forward(), hit.position, true};
        const glm::uvec3 t = hit.triangle < doc_.mesh.triangles.size() ? doc_.mesh.triangles[hit.triangle] : glm::uvec3(0);
        const auto& P = doc_.mesh.positions;
        ghostCurvature_ = 0.0f;
        ghostEdge_ = (glm::distance(P[t.x], P[t.y]) + glm::distance(P[t.y], P[t.z]) + glm::distance(P[t.z], P[t.x])) / 3.0f;
    }

    if (strokeBrush_ == BrushType::Move && !recipe && strokeSculpt_) {
        // The grab region is fixed at the press, when a pen barely touches: Pressure > Size would shrink it to a
        // few percent (#122), so Move grabs with the full brush size.
        DabParams p;
        p.center = hit.position;
        p.viewDir = partCamera().forward();
        p.eye = partCamera().position(), p.hasEye = !partCamera().ortho;
        p.radius = radiusPx_ * partCamera().worldPerPixel(hit.position, canvasHeight());
        p.strength = strength_;
        p.focal = focalShift_;
        p.connectedOnly = uiPrefs_.connectedOnly;
        p.viewFalloff = uiPrefs_.viewFalloff;
        p.surfaceDistance = uiPrefs_.surfaceDistance;
        p.visibleOnly = uiPrefs_.visibleOnly;
        p.frontFacesOnly = frontFacesOnly_;
        p.autoMask = autoMask_.any() ? &autoMask_ : nullptr;
        grabPending_ = false;
        grabQueued_.clear();
        if (afterLiftBusy()) afterLiftFinish(); // (the last move's points first: its drag goes off here, and the card has room for one drag)
        liveMove_ = {};
        grabStill_ = false;
        moveSet_.waiting = moveSet_.dropped = moveSet_.early = false;
        grabLast_ = hit.position;
        beginAlongNormal(hit, p.radius); // (it reads the mesh: before the solver thread has it)
        if (moveSetBegin(p)) return;
        const Uint64 pressAt = SDL_GetTicksNS();
        doc_.sculptor.beginGrab(doc_.mesh, doc_.bvh, p, symmetry_);
        moveBegun(p, double(SDL_GetTicksNS() - pressAt) * 1e-6);
        if (liveMoveEnabled() && &displayedMesh() == &doc_.mesh) {
            if (liveMoveWeights()) liveMoveBegin(p);
            else grabStill_ = grabField_.still;
        }
        return;
    }
    if (kelvinStrokeBrush()) { // KelvinGrab / Twist / Scale (PanelKelvinlet.cpp)
        kelvinBegin(hit);
        if (strokeBrush_ == BrushType::KelvinGrab) beginAlongNormal(hit, kelvinRadius_);
        return;
    }
    lazyMouse_.reset(glm::vec2(x, y));
    if ((strokeBrush_ == BrushType::Tendril || strokeBrush_ == BrushType::KelvinSnake) && !recipe && strokeSculpt_) {
        grabLast_ = hit.position; // the pulled tip (see tendrilTo)
        beginAlongNormal(hit, radiusPx_ * partCamera().worldPerPixel(hit.position, canvasHeight()));
        return;
    }
    if (strokeType_ == StrokeType::DragRect || strokeType_ == StrokeType::DragDot) {
        stampJitter_ = alphaJitterAngle(alphaOptions_.jitter, stampSeed_);
        stampAlpha_ = alphaPool_ && !alphaPool_->empty() ? alphaPool_->pick(stampSeed_) : nullptr; // (one alpha per stamp)
        stampPressure_.reset();
        stampPlaced_ = false;
        slideTurn_.reset();
        slideKeysAtStart_ = inputMods();
    }
    if (strokeType_ == StrokeType::DragRect) {
        dragAnchor_ = glm::vec2(x, y);
        dragAnchorHit_ = hit.position;
        return; // the stamp appears once the drag gives it a size
    }
    if (strokeType_ == StrokeType::DragDot) {
        dragDotTo(x, y); // one stamp under the cursor, which follows it until release (PanelVdm.cpp)
        return;
    }
    firstDab(x, y);
}

// The direction the running stroke draws in: the live Alt (or the pen's Invert button or eraser) against the toggle, so
// it flips the moment the key goes down or up. Not for the strokes where Alt means something else once begun: the mask
// and Face group strokes (they Unmask / Take Back from the start), and the along-normal grabs.
bool App::strokeInvertLive() const {
    if (drag_ != Drag::Stroke || strokeMask_ || strokeFaceGroup_ || strokeAlongNormal_ || alongNormalBrush(strokeBrush_))
        return strokeInvert_;
    return invertToggle_ != (((inputMods() & SDL_KMOD_ALT) != 0) || (erasing() && eraserAction() == PenAction::Invert));
}

void App::strokeTo(float x, float y) {
    strokeMovedAt_ = double(SDL_GetTicksNS()) * 1e-9; // (Continuous dabs wait for the pointer to rest)
    if (asyncStroke_) {
        pointerLatest_ = glm::vec2(x, y);
        pointerLatestAt_ = pointerEventSeconds();
        penPredictor_.add(pointerLatest_, pointerLatestAt_);
    }
    // the classic alternate smooth (#40): Shift let go while the stroke it began goes on.
    if (!strokeColourSmooth_ && alternateSmoothStarts(strokeBrush_, straight_.shiftAtStart, strokeAltSmooth_, strokeMask_,
                                                      (inputMods() & SDL_KMOD_SHIFT) != 0)) {
        strokeAltSmooth_ = true;
        status_ = smoothKeepVolume_ ? "Smooth: plain (Shift let go)" : "Smooth: keeping volume (Shift let go)";
    }
    strokeInvert_ = strokeInvertLive(); // Alt pressed or let go mid-stroke flips add / subtract from the next dab on
    if (maskClickPending_) { // Ctrl+press on the model: a drag past the click slop paints the mask after all
        if (std::hypot(x - maskClickX_, y - maskClickY_) < 4.0f) return;
        maskClickPending_ = false;
        firstDab(maskClickX_, maskClickY_);
    }
    { // Shift+Alt held: the brush moves at a quarter of the pen's speed (Precision.cpp)
        precisionActive_ = precisionHeld();
        const glm::vec2 p = precision_.follow(glm::vec2(x, y), precisionActive_);
        x = p.x;
        y = p.y;
    }
    if (grabStroke()) { // by the pen's motion from the grabbed point (regrabAfterViewMove)
        grabScreen_ = glm::vec2(x, y);
        x += grabScreenOffset_.x;
        y += grabScreenOffset_.y;
    }
    const BrushRecipe* recipe = strokeRecipe();
    if (strokeBrush_ == BrushType::Move && !recipe && strokeSculpt_ && strokeAlongNormal_) {
        const glm::vec3 p = alongNormalTarget(x, y);
        if (moveSet_.dropped) {} // (taken back: the pen pulls nothing until it lifts)
        else if (moveSet_.waiting) moveSet_.delta += p - grabLast_, liveMove_.delta = moveSet_.delta;
        else if (liveMove_.active) liveMove_.delta += p - grabLast_;
        else queueGrab(p - grabLast_);
        grabLast_ = p;
        return;
    }
    if (strokeBrush_ == BrushType::Move && !recipe && strokeSculpt_) {
        glm::vec3 origin, dir;
        partRay(x, y, origin, dir);
        glm::vec3 n = partCamera().forward();
        float denom = glm::dot(dir, n);
        if (std::abs(denom) < 1e-6f) return;
        float t = glm::dot(grabLast_ - origin, n) / denom; // (the plane through the grabbed point, facing the view)
        glm::vec3 p = origin + dir * t;
        if (moveSet_.dropped) {}
        else if (moveSet_.waiting) moveSet_.delta += p - grabLast_, liveMove_.delta = moveSet_.delta;
        else if (liveMove_.active) liveMove_.delta += p - grabLast_;
        else queueGrab(p - grabLast_);
        grabLast_ = p;
        return;
    }
    if (kelvinStrokeBrush()) {
        kelvinTo(x, y);
        return;
    }
    if ((strokeBrush_ == BrushType::Tendril || strokeBrush_ == BrushType::KelvinSnake) && !recipe && strokeSculpt_) {
        tendrilTo(x, y);
        return;
    }
    if (steadyOn()) { // Steady Stroke, with every stroke type: the brush trails the pointer on a string
        steadyCursor_ = glm::vec2(x, y);
        const glm::vec2 lazy = lazyMouse_.follow(steadyCursor_);
        x = lazy.x;
        y = lazy.y;
    }
    if ((strokeType_ == StrokeType::DragRect || strokeType_ == StrokeType::DragDot) && !strokeFaceGroup_) { // (face group strokes paint dots)
        if (strokeMask_ && firstDabPending_) { // (a mask stamp's anchor is set by its first dab: the pen's pressure first)
            firstDab(x, y);
            if (firstDabPending_) return;
        }
        if (strokeType_ == StrokeType::DragRect) dragRectTo(x, y);
        else dragDotTo(x, y);
        return;
    }
    { // Shift pressed after the stroke began: a straight line
        const glm::vec2 c = constrainStroke(x, y);
        x = c.x;
        y = c.y;
    }

    if (firstDabPending_) {
        // The pen touched down without a real pressure yet: the stroke starts where it first presses
        // (a pen that has never reported pressure draws from its first motion).
        if (!penTracker_.readyForFirstDab() && penTracker_.everSampled()) {
            lastX_ = x;
            lastY_ = y;
            strokePath_.reset(x, y);
            return;
        }
        firstDabPending_ = false;
        lastStrokePressure_ = strokePressure();
        if (rollStroke_) rollTiler_.begin(lastX_, lastY_, lastStrokePressure_); // (Roll: the strip begins here; its tiles come with the path)
        else if (asyncStroke_ || screenFirst_ != ScreenFirst::Off) queueDab({lastX_, lastY_, lastStrokePressure_, true}); // (the solver thread places it)
        else dabAt(lastX_, lastY_, lastStrokePressure_, true);
    }

    // Place dabs at even screen-space spacing along the cursor path. Every input sample counts (pens
    // send 100-200+ a second, several per frame); the pressure is interpolated between samples.
    // The dabs are queued, not placed here: on a huge mesh one dab can cost more than a frame, and placing every
    // dab of a long gap before the next look at the pointer made the gaps longer still, until the stroke was one
    // straight line. The interactive loop works through the queue for a limited time per frame (drainStrokeDabs),
    // and a gap between samples that is long is drawn as a curve (core/StrokePath.h).
    // Roll: a mark every tile (the alpha's length), each pair of marks one tile (core/RollStroke.h).
    const bool rolling = rollStroke_ && rollTiler_.active();
    float spacing = rolling ? rollTilePx(radiusPx_) : dabSpacingPx(radiusPx_, recipe ? recipe->spacing : 0.15f); // (tiny brushes: closer)
    const float p0 = lastStrokePressure_, p1 = strokePressure();
    if (screenFirst_ == ScreenFirst::Waiting) { // (the picture or the mesh, and their steps differ: cut in drainStrokeDabs)
        waitingSamples_.push_back({x, y, p0, p1, spacing, interactiveStrokes_ && !straight_.active, dabQueue_.keeping()});
        lastX_ = x;
        lastY_ = y;
        lastStrokePressure_ = p1;
        if (!interactiveStrokes_) drainStrokeDabs(0.0);
        return;
    }
    strokeScratch_.clear();
    // (a Shift line stays straight: no curve through its corner)
    strokePath_.addSample(x, y, p0, p1, spacing, interactiveStrokes_ && !straight_.active, strokeScratch_, screenFirst_ == ScreenFirst::Painting ? pictureParts(spacing) : 1);
    if (rolling) {
        for (const PathDab& d : strokeScratch_) rollTiler_.mark(d, rollScratch_);
        for (const PathDab& d : rollScratch_) queueDab(d);
        rollScratch_.clear();
    } else {
        for (const PathDab& d : strokeScratch_) queueDab(d);
    }
    lastX_ = x;
    lastY_ = y;
    lastStrokePressure_ = p1;
    if (interactiveStrokes_) {
        // Too far behind the pointer: place every second waiting dab only (a wider spacing under load). The limit
        // is in time, not dabs: what the last dabs cost says how many are the tier's strokeBacklogMs of work, and never
        // fewer than kStrokeBacklogMinDabs. A light mesh places hundreds of dabs a frame, so a small brush moved
        // fast keeps its spacing (several input samples arrive before each frame); on a heavy mesh the brush stays
        // near the pointer (a floor of 24 dabs was a second of work behind it at 21M triangles, and releasing
        // placed all of them). SF_STROKE_BACKLOG=0 never drops dabs; a number is a fixed limit in dabs.
        static const long fixedLimit = [] {
            const char* env = std::getenv("SF_STROKE_BACKLOG");
            return env && *env ? std::max(0L, std::strtol(env, nullptr, 10)) : -1L;
        }();
        // Slow dabs keep a shorter floor: about kStrokeBacklogFloorSeconds of them (SF_BACKLOG_FLOOR_MS; 0 = always 4).
        static const double floorSeconds = [] {
            const char* env = std::getenv("SF_BACKLOG_FLOOR_MS");
            return env && *env ? std::max(0.0, std::strtod(env, nullptr)) / 1000.0 : kStrokeBacklogFloorSeconds;
        }();
        // (the queued work: the tier's stroke_backlog_ms, SF_TIER_STROKE_BACKLOG_MS; more for a large brush)
        const double backlogSeconds = strokeBacklogSecondsFor(radiusPx_, currentTierConfig().budgets.strokeBacklogMs / 1000.0);
        if (!rolling && screenFirst_ == ScreenFirst::Off) // (a thinned tile leaves a gap in the strip: Roll keeps every one)
            dabsThinned_ += dabQueue_.thin(strokeBacklogLimit(dabSeconds_, fixedLimit, backlogSeconds, kStrokeBacklogMinDabs, floorSeconds));
    } else {
        drainStrokeDabs(0.0); // scripts, UI tests and recordings place every dab at once, as before
    }
}

void App::notePressDab() {
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log && pressAt_) SDL_Log("press: first dab placed after %.1f ms, %.0f ms after the lift before it%s", double(SDL_GetTicksNS() - pressAt_) * 1e-6, liftAt_ && pressAt_ > liftAt_ ? double(pressAt_ - liftAt_) * 1e-6 : -1.0, pressIntoLevels_ ? ", coarse levels being made" : "");
    if (pictureWaited_) SDL_Log("press: waited %.1f ms to its first dab: %s", double(SDL_GetTicksNS() - pictureWaitedFrom_) * 1e-6, pictureWaited_);
    pressAt_ = 0, pictureWaited_ = nullptr;
}

int App::pictureParts(float spacing) const { return strokeType_ == StrokeType::Spray ? 1 : picturePartsOf(spacing); }

void App::cutWaitingSamples() {
    strokeScratch_.clear();
    for (const WaitingSample& s : waitingSamples_) {
        const size_t from = strokeScratch_.size();
        strokePath_.addSample(s.x, s.y, s.p0, s.p1, s.spacing, s.curved, strokeScratch_, screenFirst_ == ScreenFirst::Painting ? pictureParts(s.spacing) : 1);
        for (size_t i = from; i < strokeScratch_.size(); ++i) strokeScratch_[i].keep = s.keep;
    }
    waitingSamples_.clear();
    // The mesh takes it: from here on its dabs wait for the solver thread, the press too, and go by the view and the brush of now. (A held stroke is
    // replayed whole: right after it the view and the brush are what they were changed to meanwhile.)
    if (asyncStroke_ && !dabQueue_.empty())
        queuedViews_.emplace_back(dabQueue_.taken() + 1, std::make_shared<QueuedView>(QueuedView{partCamera(), canvasRect(), dabSettings()}));
    dabsMade_ += strokeScratch_.size(), dabsHandedOver_ += strokeScratch_.size();
    for (const PathDab& d : strokeScratch_) dabQueue_.push(d);
}

void App::drainStrokeDabs(double budgetSeconds) {
    SF_SPAN("place waiting dabs");
    if (dabQueue_.empty()) return;
    const bool waited = screenFirst_ == ScreenFirst::Waiting;
    if (!screenFirstReady(budgetSeconds <= 0.0)) return;
    if (waited) cutWaitingSamples();
    if (waited && asyncStroke_) return; // (no picture to be had: the solver thread places them, as any stroke's)
    if (screenFirst_ == ScreenFirst::Painting) { // (nothing below: the solver thread may own the mesh)
        // A frame places dabs for 12 ms, one at least, the rest the next frame: once a dab costs more than the pen brings, a frame that placed all that
        // waited grew longer than the one before. At the lift, and where there are no frames (scripts), all of them.
        constexpr uint64_t kPictureDabNs = 12'000'000;
        const uint64_t t0 = SDL_GetTicksNS();
        int placed = 0;
        const Camera now = camera_; // (the pen up: the dabs still waiting are on the view it was drawn on, whatever it has been turned to since)
        if (pictureLiftWaits_) camera_ = screenFirstCamera_;
        size_t folded = 0;
        const bool hold = testPictureDabHold_ && budgetSeconds > 0.0; // (a UI test's: the last dab stays)
        while (!dabQueue_.empty() && !(hold && dabQueue_.atLastDab()) && (!placed || budgetSeconds <= 0.0 || SDL_GetTicksNS() - t0 < kPictureDabNs))
            dabAt(dabQueue_.popFolded(folded)), ++placed;
        dabsRun_.fetch_add(folded, std::memory_order_relaxed); // (folded into the ones run: accounted for)
        camera_ = now;
        pictureDrainWorstDabs_ = std::max(pictureDrainWorstDabs_, placed);
        pictureDrainWorstMs_ = std::max(pictureDrainWorstMs_, double(SDL_GetTicksNS() - t0) * 1e-6);
        if (placed) notePressDab();
        if (pictureLiftWaits_ && dabQueue_.empty()) { // (the pen is up: that was its last dab)
            screenFirstRelease();
            if (!drainQueue_.empty()) pictureFrame_ = PictureFrame::Asked, redrawIn(0.0); // (a press held meanwhile: onto the picture once it is drawn)
        }
        return;
    }
    // A widen of a Micro level's range (MicroMesh::widen) that takes the frame's budget ends its frame's dabs, and the
    // next frame places none while the renderer re-sends the heights (resendLater, MicroRenderer::sync): the work spread
    // over two frames, not one (#184: 0.7-1 s mid-stroke on a 2.6M base). A quick widen re-sends in its own frame and the
    // dabs go on (holding them two frames was lag on a billion-triangle level). (Unbudgeted calls place every dab.)
    // A widen due within two dabs happens first, at the frame's start (MicroStroke::widenAhead).
    MicroMesh* const live = budgetSeconds > 0.0 && doc_.mesh.micro && doc_.mesh.micro->stroking ? doc_.mesh.micro.get() : nullptr;
    if (live && live->rescaled && live->resendLater) return;
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr; // per frame: dabs waiting, placed, ms
    // (SF_WIDEN_SPLIT_MS: the widen time from which it splits; tests set 0 to see the split on any computer)
    static const double splitMs = [] {
        const char* v = std::getenv("SF_WIDEN_SPLIT_MS");
        return v && *v ? std::max(0.0, std::strtod(v, nullptr)) : -1.0;
    }();
    auto slowWiden = [&] {
        if (log) SDL_Log("stroke: widen %.1f ms", double(live->widenMs));
        return double(live->widenMs) >= (splitMs >= 0.0 ? splitMs : budgetSeconds * 1000.0);
    };
    if (live && doc_.sculptor.microStroke().widenAhead(*live) && slowWiden()) {
        live->resendLater = true;
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    const size_t waiting = dabQueue_.size();
    const SculptTimings before = doc_.sculptor.timings;
    size_t placed = 0;
    doc_.sculptor.beginBatch(); // (a big brush's dabs wait and go through the vertices together: core/SculptBatch.cpp)
    while (!dabQueue_.empty()) {
        const PathDab d = dabQueue_.pop();
        const auto dabStart = std::chrono::steady_clock::now();
        const bool wasRescaled = live && live->rescaled;
        dabAt(d);
        ++placed;
        if (live && !wasRescaled && live->rescaled && slowWiden()) {
            live->resendLater = true;
            break;
        }
        if (doc_.sculptor.batchWaiting() > 0) continue; // (its cost shows when the batch is placed, below)
        // what a dab costs on this mesh with this brush (the backlog limit in strokeTo)
        const double cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - dabStart).count();
        dabSeconds_ = dabSeconds_ > 0.0 ? dabSeconds_ * 0.8 + cost * 0.2 : cost;
        if (budgetSeconds > 0.0 &&
            std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() >= budgetSeconds)
            break; // at least one dab per call, so a stroke always moves on
    }
    if (const size_t fused = doc_.sculptor.batchWaiting(); fused > 0) {
        const auto batchStart = std::chrono::steady_clock::now();
        doc_.sculptor.endBatch(doc_.mesh, doc_.bvh);
        const double cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - batchStart).count() / double(fused);
        dabSeconds_ = dabSeconds_ > 0.0 ? dabSeconds_ * 0.8 + cost * 0.2 : cost;
    } else {
        doc_.sculptor.endBatch(doc_.mesh, doc_.bvh);
    }
    // A slow remeshing frame says so in the log (Help > Copy log): a Dynamic dab used to stall for seconds with no trace.
    if (const double remeshMs = doc_.sculptor.timings.remeshMs - before.remeshMs; remeshMs > 150.0)
        SDL_Log("Dynamic: %llu dabs remeshed in %.0f ms (%llu triangles in the Part)", (unsigned long long)placed, remeshMs,
                (unsigned long long)doc_.mesh.triangleCount());
    if (log) {
        const SculptTimings& t = doc_.sculptor.timings;
        SDL_Log("stroke: %llu waiting, %llu placed in %.1f ms (kernel %.1f, normals %.1f, BVH %.1f, %llu vertices), %llu left",
                (unsigned long long)waiting, (unsigned long long)placed,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(),
                t.kernelMs - before.kernelMs, t.normalsMs - before.normalsMs, t.bvhMs - before.bvhMs,
                (unsigned long long)(t.vertices - before.vertices), (unsigned long long)dabQueue_.size());
    }
}

void App::dabAt(float x, float y, float pressure, bool stamp, bool roll, float rollAngle, float share) {
    // (tests: SF_DAB_DELAY_MS slows every dab, on the stroke thread too, so a stroke is still draining when the next input comes)
    static const int delayMs = [] {
        const char* v = std::getenv("SF_DAB_DELAY_MS");
        return v && *v ? std::max(0, std::atoi(v)) : 0;
    }();
    if (delayMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
    static const int hangAt = [] { // (tests: SF_DAB_HANG_AT=N, the N-th dab on the stroke thread never ends)
        const char* v = std::getenv("SF_DAB_HANG_AT");
        return v && *v ? std::atoi(v) : 0;
    }();
    if (static int dabs = 0; hangAt > 0 && dabView_ && ++dabs == hangAt)
        while (true) std::this_thread::sleep_for(std::chrono::seconds(1));
    if (dabView_ && testDabHang_.load() > 0 && testDabHang_.fetch_sub(1) == 1)
        while (testDabHang_.load() == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    // On the solver thread (predictive strokes) the dab sees the view and the brush settings as they were when its
    // batch began (DabSettings), and nothing the main thread changes meanwhile.
    const DabSettings live = dabView_ ? DabSettings() : dabSettings();
    const DabSettings& st = dabView_ ? dabView_->settings : live;
    if (dabView_) {
        if (dabView_->probe) dabView_->probe->emplace_back(x, y);
        if (dabView_->radiusProbe) dabView_->radiusProbe->push_back(st.radiusPx);
    } else if (strokeProbe_) {
        strokeProbe_->emplace_back(x, y);
        if (strokeRadiusProbe_) strokeRadiusProbe_->push_back(st.radiusPx);
    }
    std::vector<uint8_t>* hitProbe = dabView_ ? dabView_->hitProbe : strokeProbe_ ? strokeHitProbe_ : nullptr;
    if (hitProbe) hitProbe->push_back(1); // (0 below when the dab finds no surface)
    if (screenFirst_ == ScreenFirst::Painting) {
        pictureDabsAstray_ += dabView_ != nullptr;
        if (std::exchange(stampQueued_, false)) screenFirstStampDab(x, y, pressure);
        else if (!screenFirstDab(x, y, pressure, share) && hitProbe) hitProbe->back() = 0;
        return;
    }
    if (!dabView_ && std::exchange(stampQueued_, false)) return strokeType_ == StrokeType::DragRect ? dragRectTo(x, y) : dragDotTo(x, y); // (no picture was to be had: on the mesh)
    const Camera cam = dabView_ ? dabView_->camera : partCamera(); // (a moved linked copy: its own space)
    const glm::vec2 pathPoint(x, y); // (before any scatter: the rake follows the stroke itself)
    const BrushRecipe* recipe = st.recipe;
    if (recipe && recipe->jitter > 0.0f && !roll) { // (a rolled tile stays on the strip)
        // Deterministic per-stroke scatter (xorshift).
        auto rnd = [this] {
            jitterSeed_ ^= jitterSeed_ << 13;
            jitterSeed_ ^= jitterSeed_ >> 17;
            jitterSeed_ ^= jitterSeed_ << 5;
            return float(jitterSeed_ & 0xffff) / 65535.0f * 2.0f - 1.0f;
        };
        x += rnd() * recipe->jitter * st.radiusPx;
        y += rnd() * recipe->jitter * st.radiusPx;
    }
    dabRadiusScale_ = dabStrengthScale_ = 1.0f;
    dabAngle_ = 0.0f;
    if (st.strokeType == StrokeType::Spray) {
        const SprayDab s = spray_.next(st.radiusPx, st.sprayScatter);
        x += s.offset.x;
        y += s.offset.y;
        dabRadiusScale_ = s.scale;
        dabStrengthScale_ = s.strength;
        dabAngle_ = s.angle;
    }
    // The dab's place and size (DabPick.h). Off the surface but the brush still over it (sliding over a silhouette, #84): the nearest surface within it.
    const CanvasRect canvas = dabView_ ? dabView_->canvas : canvasRect();
    DabPickFrom from;
    from.camera = cam, from.canvas = glm::vec4(canvas.x, canvas.y, canvas.w, canvas.h);
    from.x = x, from.y = y, from.radiusPx = st.radiusPx, from.worldRadius = st.worldRadius, from.scale = dabRadiusScale_;
    from.culling = st.backfaceCulling;
    DabPick picked;
    if (!pickDabAt(from, [&](float cx, float cy, RayHit& h) { return dabView_ ? pickWith(*dabView_, cx, cy, h) : pick(cx, cy, h); }, &pickSmoother_, picked)) {
        if (hitProbe) hitProbe->back() = 0;
        return;
    }
    if (pressure < 0.0f) pressure = strokePressure();
    pressure = st.pressureCurve.apply(pressure); // the brush's own curve, after the tablet's
    // (a rolled tile keeps its whole length, one alpha per tile: pressure narrows the strip instead, Roll > Width)
    from.pressed = st.pressureSize && !roll ? std::max(pressure, 0.05f) : 1.0f;
    if (picked.measured && !dabView_) dabAccuracy_.add(picked.raw, picked.filtered, picked.baseRadius);
    if (!dabView_) { // where the dab's centre shows on screen, against where it was asked for (UI tests: sub-pixel)
        const CanvasRect& cr = canvas;
        const glm::vec4 clip = cam.projection() * cam.view() * glm::vec4(picked.at, 1.0f);
        if (clip.w != 0.0f) {
            const glm::vec2 ndc = glm::vec2(clip) / clip.w;
            const glm::vec2 shown(cr.x + (ndc.x + 1.0f) * 0.5f * cr.w, cr.y + (1.0f - ndc.y) * 0.5f * cr.h);
            dabAccuracy_.maxErrorPx = std::max(dabAccuracy_.maxErrorPx, glm::distance(shown, glm::vec2(x, y)));
        }
    }

    DabParams p;
    applyPick(from, picked, p);
    // Smooth keeps its own Intensity, whether picked or held with Shift.
    p.strength = (st.brush == BrushType::Smooth ? st.smoothStrength : st.strength) * dabStrengthScale_;
    p.keepVolume = st.brush == BrushType::Smooth && st.smoothKeepVolume;
    p.groupBorders = st.brush == BrushType::Smooth && st.smoothGroupBorders;
    p.accumulate = st.accumulate || st.recipe != nullptr; // (a custom brush's own engine has no such cap)
    p.pressure = st.pressureStrength ? pressure : 1.0f;
    p.invert = st.invert;
    p.frontFacesOnly = st.frontFacesOnly;
    p.connectedOnly = st.connectedOnly;
    p.viewFalloff = st.viewFalloff;
    p.surfaceDistance = st.surfaceDistance;
    p.contactFacing = st.contactFacing;
    p.visibleOnly = st.visibleOnly;
    p.facingAngle = st.facingAngle;
    p.autoMask = st.autoMask.any() ? &st.autoMask : nullptr;
    p.stampFootprint = stamp || benchStampFootprint_;
    p.focal = st.focal;
    if (!dabView_) { // (the solver's: when its batch is committed)
        lastDabScreen_ = glm::vec2(x, y);
        lastDabCentre_ = picked.at;
    } else {
        dabView_->lastHit = picked.at; // (the solver thread's: the main thread reads it as the batch is committed)
        dabView_->lastHitSeen = true;
    }
    if (st.faceGroup) { // the Face group brush (PanelFaceGroupBrush.cpp); invert (Alt) takes the group's border back
        faceGroupDab(doc_.sculptor, doc_.mesh, doc_.bvh, p, st.faceGroupId, st.invert, st.symmetry);
        return;
    }
    p.alpha = st.alpha;
    // Alpha options (#76): the fixed angle, the jitter and (Follow stroke direction) Blender's Rake, on top of
    // Spray's own turn. Custom and Community brushes get them too: dabRecipe turns their alpha by alphaUp.
    if (!haveLastDab_) {
        alphaRake_.reset(pathPoint);
        alphaSeed_ = 0x9e3779b9u + 0x632be5abu * ++alphaStrokeSerial_;
    }
    if (st.pool && !st.pool->empty()) p.alpha = st.pool->pick(alphaSeed_).get(); // (the stroke's pool keeps it alive)
    alphaRake_.update(pathPoint);
    if (roll) { // Roll (core/RollStroke.h): the alpha's top along the path, whole and square, as wide as pressure says (Width)
        dabAngle_ += rollAngle + glm::radians(st.alphaOptions.angle);
        p.focal = -1.0f; // (Falloff off: the tile fills its square to the corners, so the next one meets it with no gap)
        if (!p.alpha || p.alpha->empty()) { // (no alpha: a plain flat band)
            static const BrushAlpha band = BrushAlpha::band();
            p.alpha = &band;
        }
        if (st.alphaOptions.rollWidth) p.alphaWidth = rollWidthFor(pressure);
    } else
        dabAngle_ += alphaDabAngle(st.alphaOptions, alphaRake_, alphaSeed_);
    if (const AlphaDabJitter j = roll ? AlphaDabJitter() : alphaDabJitter(st.alphaOptions, alphaSeed_); j.scale != 1.0f || j.offset != glm::vec2(0.0f)) {
        p.radius *= j.scale;
        // Moved on the screen's plane, kept on the surface (along the tangent plane at the hit).
        glm::vec3 move = cam.rotate(glm::vec3(j.offset.x, j.offset.y, 0.0f)) * p.radius;
        if (glm::length(p.pickNormal) > 0.0f) move -= p.pickNormal * glm::dot(move, p.pickNormal);
        p.center += move;
    }
    lastDabAngle_ = dabAngle_;
    p.alphaUp = cam.rotate(glm::vec3(-std::sin(dabAngle_), std::cos(dabAngle_), 0.0f)); // screenUpVector
    if (st.mask) { // the mask stroke: the same alpha and its options, the Mask Strength for the weight
        p.strength = st.maskStrength;
        haveLastDab_ = true;
        doc_.sculptor.dabMask(doc_.mesh, doc_.bvh, p, st.symmetry);
        return;
    }
    p.vdm = st.vdm;
    if (st.stencil.active()) { // the Stencil (#155): each vertex takes the image where it shows in this view
        const CanvasRect& cr = canvas;
        p.stencil.stencil = &st.stencil;
        p.stencil.viewProj = cam.projection() * cam.view();
        p.stencil.canvasAspect = cr.h > 0.0f ? cr.w / cr.h : 1.0f;
        if (!haveLastDab_ && p.stencil.weight(p.center) < 0.05f) { // (a stroke that starts where the image is dark or off it)
            glm::vec2 at, uv;
            const bool off = !p.stencil.canvasAt(p.center, at) || !st.stencil.imageCoord(at, p.stencil.canvasAspect, uv);
            status_ = off ? "Stencil blocks outside: set to Sculpt"
                          : "Stencil on: only its light parts (X removes it)";
        }
    }
    p.strokeDelta = haveLastDab_ ? picked.at - lastDabHit_ : glm::vec3(0.0f);
    lastDabHit_ = picked.at;
    haveLastDab_ = true;
    if (st.paint) paintAt(p); // (never on the solver thread: painting strokes stay in the frame loop)
    if (!st.sculpt) return;
    if (recipe) {
        doc_.sculptor.dabRecipe(doc_.mesh, doc_.bvh, *recipe, p, st.symmetry);
        return;
    }
    doc_.sculptor.dab(doc_.mesh, doc_.bvh, st.brush, p, st.symmetry);
}

void App::queueGrab(const glm::vec3& delta) {
    if (grabStill_) return; // (all under the brush is masked: moving it by nothing sent its points to the card again in every frame, 60 ms at 28M)
    // Move followed every pointer sample with a whole move of its region (positions, normals, BVH): at 240 samples
    // a second on 33M triangles a frame did several, the next frame got more samples, and the view stalled for
    // seconds. The normals and the BVH, which depend only on where the vertices end up, follow once a frame
    // (flushGrab); in the app's loop so do the positions: a frame's samples move the region in one pass, each vertex
    // by each sample in turn (Sculptor::grabMoves: the same bits; 7M triangles at 240 px cost ~30 ms a sample, so
    // a slow frame took more samples and the next was slower). Scripts and recordings do it all at once.
    grabPending_ = true;
    if (interactiveStrokes_) {
        grabQueued_.push_back(delta);
        return;
    }
    doc_.sculptor.grabMove(doc_.mesh, delta);
    flushGrab();
}

void App::flushGrab() {
    if (!grabPending_) return;
    grabPending_ = false;
    doc_.sculptor.grabMoves(doc_.mesh, grabQueued_);
    grabQueued_.clear();
    doc_.sculptor.grabFinish(doc_.mesh, doc_.bvh);
    // A long pull with Front faces only holding part of the surface (a member's spikes): the held band stretches into a lip,
    // which the press hint (only when the press itself lands on held surface, once per brush a session) never explained.
    if (!frontHeldToasted_ && frontFacesOnly_ && doc_.sculptor.grabFrontHeld() && doc_.sculptor.grabPulled() > 1.2f * doc_.sculptor.grabRadius()) {
        frontHeldToasted_ = true;
        toastInViewport(tr("Front faces only is holding part of this surface still. Turn it off to pull it fully."), 5.0);
    }
}

void App::endStroke() {
    flushGrab(); // (Move: the last samples' move)
    if (rollTiler_.active()) { // Roll: the last tile, when half a tile or more is left (or the only one: a click)
        rollScratch_.clear();
        rollTiler_.end(lastX_, lastY_, lastStrokePressure_, rollTilePx(radiusPx_), rollScratch_);
        for (const PathDab& d : rollScratch_) queueDab(d);
        rollScratch_.clear();
    }
    rollStroke_ = false;
    if (screenFirst_ != ScreenFirst::Off || !pictureStrokes_.empty())
        if (screenFirstFlush()) return; // (strokes on the picture: all on the mesh, each its undo step)
    if (asyncStroke_) solverWait(); // (the dabs in flight; then the solver thread is idle)
    doc_.sculptor.microBaseFuse = true; // (big dabs on a micro level's base: these go through together)
    drainStrokeDabs(0.0); // the dabs still waiting belong to this stroke
    doc_.sculptor.microBaseFuse = false;
    if (stampPlaced_ && !strokeFaceGroup_ && doc_.sculptor.strokeActive()) { // Drag / Slide Stamp: the final stamp takes the footprint, once (#174)
        stampPlaced_ = false;
        if (strokeType_ == StrokeType::DragRect) dragRectTo(stampCursor_.x, stampCursor_.y, true);
        else if (strokeType_ == StrokeType::DragDot) dragDotTo(stampCursor_.x, stampCursor_.y, true);
    }
    doc_.sculptor.flushDetailClone(doc_.mesh, doc_.bvh, symmetry_); // a Detail Clone click
    kelvinFinish(); // the rest of a Kelvinlet move (PanelKelvinlet.cpp)
    // (a command can end a Ctrl+click before its release: finishStrokeNow clears the mask click too)
    finishStrokeNow(); // AsyncStroke.cpp
    doc_.sculptor.partBlend = nullptr; // (Blend across Parts: set again by the next stroke's start)
}

// ---------------------------------------------------------------------------
// Commands & files
// ---------------------------------------------------------------------------

void App::runCommand(const std::string& name, const Args& args) {
    screenFirstRestOver();
    dropPanelPreview(); // (Make panel's preview hides the region's faces on the Part: a command sees it as it is)
    // A Push along curve drag holds vertex indices of the Part and shows a preview on it: a command (a key, the AI link)
    // that lands mid-drag drops the drag first, so it never remeshes, switches or saves under it.
    if (tubeDrag_.pushing) tubeCancel();
    // A stroke not on the mesh yet goes at once, whoever asks, and comes back as it was: nobody waits for what is thrown away.
    if ((name == "undo" && screenFirstUndo()) || (name == "redo" && screenFirstRedo())) {
        crashlog::action(name);
        status_ = name == "undo" ? "Undone" : "Redone";
        lastCommandOk_ = true;
        return;
    }
    if (interactiveCommand_ > 0 && macros_.runDepth == 0 && commandSource_.empty() && (strokeDraining() || !drainQueue_.empty() || moveSet_.waiting)) {
        if (name == "undo" && drainQueue_.empty() && moveSet_.waiting && !moveSet_.dropped) { // (nothing of it is on the mesh: dropped, not laid and taken back)
            lastCommandOk_ = true;
            return moveSetDrop();
        }
        drainQueue_.emplace_back(name, args);
        status_ = drainStatus();
        lastCommandOk_ = true;
        return;
    }
    // Polygon mode: the selection has its own steps of undo (PolySelHistory), and Ctrl+Z takes whichever is newest.
    if ((name == "undo" || name == "redo") && polySelUndo(name == "redo")) return;
    if ((name == "poly_select" || name == "poly_mode") && polyMode_ && polySelDepth_ == 0 && macros_.runDepth == 0 &&
        commandSource_.empty()) {
        polySelStep([&] { runCommand(name, args); });
        return;
    }
    // In the app a macro asks before it first runs and a pack is reviewed before it's installed (PanelPacks.cpp),
    // whether they come from a button, a key, the console or a script.
    if (name == "macro_run" && macros_.runDepth == 0) {
        Macro m;
        std::string err;
        const std::string path = argString(args, "path");
        if (!(path.empty() ? findMacro(argString(args, "name"), &commands_, m, err)
                           : readMacroFile(path, &commands_, m, err))) {
            status_ = err;
            lastCommandOk_ = false;
            return;
        }
        lastCommandOk_ = true;
        requestMacroRun(m);
        return;
    }
    if (name == "forge_notes_import") { // the app's overlay, not a core command (PanelForgeNotes.cpp); UI tests and the console
        importForgeNotes(argString(args, "path"));
        return;
    }
    if (name == "forge_notes_play") {
        playForgeNotes(argBool(args, "on", true));
        lastCommandOk_ = forgeNotes_.playing == argBool(args, "on", true);
        return;
    }
    if (name == "pack_install") {
        reviewPackFile(argString(args, "path"));
        lastCommandOk_ = packs_.review != nullptr;
        return;
    }
    if (name == "open") { // a Focus Detail file is the app's (a streamed level), not the core command's
        const std::string path = argString(args, "path");
        std::string ext = extensionUtf8(path);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (ext == ".sfdetail") {
            lastCommandOk_ = openFocusDetail(path);
            return;
        }
    }
    // #173: these rebuild the Part's mesh, so a Part with subdivision levels loses them: ask first (Undo brings them back).
    // A running macro and the "keep original" / preview forms don't touch the levels.
    if (macros_.runDepth == 0) {
        const char* op = nullptr;
        if (name == "delete_masked") op = "Delete Masked";
        else if (name == "delete_hidden") op = "Remove Hidden";
        else if (name == "mirror") op = "Mirror";
        else if (name == "mirror_and_weld") op = "Make Symmetric";
        else if (name == "weld_points" && !argBool(args, "preview", false)) op = "Merge by Distance";
        else if ((name == "part_split_hidden" || name == "part_split_masked" || name == "part_split_unmasked") &&
                 !argBool(args, "keep", false))
            op = "Split";
        if (op && !levelsAllow(op, [this, name, args] { runCommand(name, args); })) {
            lastCommandOk_ = false;
            return;
        }
    }
    // A big mesh (Subdivide, Add Level, micro, remesh) asks first when it wouldn't fit the memory free now.
    if (!memoryAllows(name, args, [this, name, args] { runCommand(name, args); })) {
        lastCommandOk_ = false;
        return;
    }
    if (!settleStrokes()) { // (what waited, a stroke or a shortcut, was asked first: a save or an edit never sees a model half done)
        lastCommandOk_ = false;
        return;
    }
    if (drape_) finishDrape(true); // (a running Drape keeps where it got to first: undo, save... see a real step)
    if (name == "garment_drape") garmentDraped(); // (the placement preview would be a collider: it goes first)
    if (name == "save_project" || name == "save_visible_parts") storeProjectSettings(); // (the copy keeps the view's materials too)
    flushBrushEdits(); // commands may replace brushes: save edits first, then watch what's there afterwards
    crashlog::action(name); // (failures reach the log through SDL_Log below)
    const auto commandStart = std::chrono::steady_clock::now();
    const size_t trisBefore = name == "subdivide" ? doc_.mesh.triangleCount() : 0;
    const uint64_t importWas = name == "undo" || name == "redo" ? importStep(name == "redo") : 0; // PanelImportFit.cpp
    // OBJ and PLY have no units: read them in the Preferences > Interface > OBJ/PLY in unit unless the call says.
    Args withUnit;
    if ((name == "open" || name == "open_obj" || name == "part_append") && !args.contains("unit")) {
        const std::string path = argString(args, "path");
        std::string ext = path.size() >= 4 ? path.substr(path.size() - 4) : "";
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (ext == ".obj" || ext == ".ply") {
            withUnit = args;
            withUnit["unit"] = uiPrefs_.fileUnit;
        }
    }
    // Preferences > Interface > Fix triangle winding on import (off: the file's windings stay as they are).
    if ((name == "open" || name == "open_obj" || name == "part_append") && !uiPrefs_.fixImportWinding && !args.contains("keep_winding")) {
        if (withUnit.empty()) withUnit = args;
        withUnit["keep_winding"] = true;
    }
    // Auto UV unwraps on a worker (seconds on big meshes): the frame never waits for it. A running macro keeps the
    // synchronous command, as its next steps read the UVs at once.
    // Image / text to 3D waits on a hosted model (seconds to minutes): the same, the window never freezes.
    const bool generates = (name == "image_to_3d" || name == "text_to_3d") && macros_.runDepth == 0 && commands_.find(name);
    // Make Boolean Mesh with a blend: a worker with progress and Cancel (PanelParts.cpp); a sharp one stays synchronous.
    const bool makesBlended = name == "make_boolean_mesh" && macros_.runDepth == 0 && booleanMakeBlends();
    // Quad Remesh on a 600k-triangle Part takes minutes: on a worker with progress and Cancel, never a frozen window (12-12:
    // the live qremesh froze the app for five minutes and it was force-quit). A macro keeps the synchronous command.
    const bool remeshes = name == "qremesh" && macros_.runDepth == 0 && commands_.find(name);
    const crashlog::Busy holdsWindow; // (the log says so when a command keeps the window for long)
    CommandResult r = name == "uv_auto" && macros_.runDepth == 0 ? startAutoUvCommand(args)
                      : remeshes                                ? startQRemeshCommand(args)
                      : generates                               ? startGenerateCommand(name, args)
                      : makesBlended                            ? startMakeBooleanCommand(args)
                                                                : commands_.execute(doc_, name, withUnit.empty() ? args : withUnit);
    if (perftrace::on()) { // a command that held up the frames (remesh, Add Level, micro, open...)
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - commandStart).count();
        if (ms > perf_.traceLongMs) {
            char took[48];
            std::snprintf(took, sizeof took, " took %.1f ms%s | ", ms, r.ok ? "" : " (failed)");
            perftrace::line("command " + name + took + perfTraceScene());
        }
    }
    status_ = r.message;
    if (const size_t cleared = r.message.find("cleared: the mesh changed"); r.ok && cleared != std::string::npos) {
        const size_t dot = r.message.rfind(". ", cleared); // (Selection Sets the new mesh doesn't fit: the status line elides a note this long)
        toastInViewport(r.message.substr(dot == std::string::npos ? 0 : dot + 2), 5.0);
    }
    if (const size_t at = r.message.find(kRepairedProjectNote); r.ok && at != std::string::npos) {
        std::string said = r.message;
        said.replace(at, std::string_view(kRepairedProjectNote).size(), tr(kRepairedProjectNote));
        toastInViewport(tr(kRepairedProjectNote), 12.0); // (every way in comes through here; never waits for anything)
        status_ = said; // (the whole line, the note in the person's language)
    }
    if (name.rfind("uv_", 0) == 0 || name == "texture_create" || name == "texture_delete") uvEditorChanged();
    garmentsChanged(name.rfind("garment_", 0) == 0); // (the Pattern window re-reads the pattern)
    if (name == "garment_drape") garmentPreviewDirty_ = false; // (no preview over the Part it made)
    lastCommandOk_ = r.ok;
    if (r.ok && name == "brush_set_alpha") {
        rememberImportedAlpha(doc_.brushAlpha.path); // (an image alpha stays listed after the next pick)
        keepPickedAlpha();                           // ...and stays this brush's after a restart
    }
    if (r.ok && name != "export_glb" && name != "export_lods" && name != "export_usd" && name != "export_fbx" &&
        name != "export_unreal" && name.rfind("unreal_", 0) != 0 && name != "save_obj" && name != "save_project" &&
        name != "mesh_info" && name.rfind("brush_", 0) != 0 && name.rfind("splat_", 0) != 0 && name != "mesh_to_splats" &&
        name != "set_color" && name != "set_material" && name != "load_litsphere" && name != "set_shading" && name != "part_shading" &&
        name != "part_material" && name != "part_glass" &&
        name != "viewport_shading" && name.rfind("still_render", 0) != 0 &&
        name != "export_ply" && name != "face_weights" &&
        name != "face_preset" && name.rfind("face_take", 0) != 0 && name != "face_landmarks_detect" &&
        name.rfind("garment_", 0) != 0) {
        clearLods();
        playingLayer_ = -1;
    }
    if (r.ok && name == "splat_to_mesh") renderSettings_.showSplats = false; // the new Part shows; the splats stay
    if (r.ok && name == "save_obj" && !doc_.mesh.layers.empty())
        status_ += " (OBJ stores the current blend; export GLB to keep layers as blend shapes)";
    if (!r.ok) SDL_Log("%s failed: %s", name.c_str(), r.message.c_str());
    if (r.ok && name == "subdivide") // (a log that ends in a refusal shows what the presses before it made, and what they took)
        SDL_Log("subdivide: %zu -> %zu triangles, %.0f ms", trisBefore, doc_.mesh.triangleCount(),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - commandStart).count());
    if (r.ok && (name == "new_sphere" || name == "new_plane" || name == "new_head" || name == "new_starter_mesh" ||
                 name == "new_parametric_head" ||
                 name == "open_obj" || name == "open" || name == "image_relief" || name == "image_inflate" || name == "splat_to_mesh" ||
                 (name == "splat_transform" && args.contains("fit"))))
        frameView(sceneBounds()), recoveryName_.clear(), importViews_.clear(); // (another scene: the recovery copy's name goes with the old one)
    if (r.ok && name == "new_sphere" && doc_.partCount() == 1) { // (an import may put it away while nobody has touched it)
        startSphereId_ = doc_.parts[0].id;
        startSphereRevision_ = doc_.partUndo(0).revision();
        importFit_ = {};
    }
    if (r.ok && (name == "undo" || name == "redo")) followImportUndo(name == "redo", importWas);
    // A new Part lands beside the model: bring it into view only if it isn't already.
    if (r.ok && (name == "part_append" || name == "part_duplicate" || name == "part_duplicate_linked" || name == "part_mirror_copy") &&
        !onScreen(doc_.partBounds(doc_.activePart)))
        frameView(sceneBounds());
    afterCommand(name, args, r);
    afterVdmCommand(name, r); // the VDM brush after vdm_set / vdm_capture, the top view after vdm_new_plane
    watchActiveBrush();
    updateTitle();
    // The console shows every command as a script line (but not a live face feed, 30 times a second).
    if (name != "face_weights" || !r.ok) consoleEcho(name, args, r);
    if (r.ok && (name == "pack_remove" || name == "pack_enable" || name == "pack_disable")) refreshPacks();
    if (name == "plugin_run" || name == "plugin_enable") refreshPlugins(); // a run may turn one off
    // Macro > Record keeps what the user runs (not what a running macro runs).
    if (r.ok && macros_.recorder.active() && macros_.runDepth == 0 && name != "face_weights")
        macros_.recorder.record(name, args, macroProjectDir());
}

namespace {

void SDLCALL onFileChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    auto* req = static_cast<App::DialogRequest*>(userdata);
    req->app->queueFile(req->action, files[0]);
}

} // namespace

void App::queueFile(FileAction action, std::string path) {
    aiLinkPicked(path); // the user chose it: a connected AI tool may use it without asking (PanelAiLink.cpp)
    if (action != FileAction::OpenObj && action != FileAction::LoadBrush && action != FileAction::OpenImage &&
        action != FileAction::AppendPart && action != FileAction::ComfyWorkflow && action != FileAction::InsertMesh &&
        action != FileAction::InsertSet && action != FileAction::ViewFigure && action != FileAction::WatchUsd &&
        action != FileAction::ExportForgeNotes && action != FileAction::ImportForgeNotes && action != FileAction::ForgeNotesCompare && action != FileAction::ForgeNotesLogo &&
        !path.empty() &&
        std::filesystem::path(std::u8string(path.begin(), path.end())).extension().empty())
        path += action == FileAction::SaveObj      ? ".obj"
                : action == FileAction::SaveBrush  ? ".sfbrush"
                : action == FileAction::ExportUsd  ? ".usdz"
                : action == FileAction::SaveSplats ? ".ply"
                : action == FileAction::ExportUnreal || action == FileAction::ExportFbx ? ".fbx"
                : action == FileAction::SaveProject || action == FileAction::SaveVisibleParts ? ".sfproj"
                                                   : ".glb";
    else if ((action == FileAction::SaveProject || action == FileAction::SaveVisibleParts) && !path.empty() && !isProjectPath(path))
        path += kProjectExtension; // as save_project does, so the recent list gets the real name
    std::lock_guard lock(pendingMutex_);
    pendingFiles_.push_back({action, std::move(path)});
}

void App::loadLitSphereDialog() {
    static const SDL_DialogFileFilter kLitSphereFilters[] = {{"Lit Sphere images", "png;jpg;jpeg;exr"}, {"All files", "*"}};
    const std::string folder = litsphereFolder();
    sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::LoadLitSphere)], window_, kLitSphereFilters, 2,
                           folder.empty() ? nullptr : folder.c_str(), false);
}

void App::openFileDialog() {
    sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::OpenObj)], window_, kModelFilters, 2,
                           nullptr, false);
}

void App::openPathShown(const std::string& path) {
    std::string ext = extensionUtf8(path);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    static constexpr const char* kModels[] = {".obj", ".ply", ".stl", ".glb", ".gltf", ".fbx", ".usd", ".usda", ".usdz", ".sfproj", ".sculptforge"};
    const bool model = std::any_of(std::begin(kModels), std::end(kModels), [&](const char* e) { return ext == e; });
    if (model && !heavyOpen_.empty()) { // one waits for its card: this one comes after it, however small
        openAfter_.push_back(path);
        return;
    }
    // (150 MB of OBJ reads in a second or two; desktops offer to end a window after about five. SF_HEAVY_OPEN_MB: tests)
    const char* env = std::getenv("SF_HEAVY_OPEN_MB");
    const uintmax_t heavy = uintmax_t(env ? std::max(0, std::atoi(env)) : 150) * 1000000u;
    std::error_code ec;
    const uintmax_t bytes = model ? std::filesystem::file_size(std::filesystem::path(std::u8string(path.begin(), path.end())), ec) : 0;
    if (!model || ec || bytes < heavy) {
        openPath(path);
        return;
    }
    heavyOpen_ = path;
    char size[32];
    if (bytes >= 1000000000u) std::snprintf(size, sizeof size, " (%.1f GB)", double(bytes) / 1e9);
    else if (bytes >= 1000000u) std::snprintf(size, sizeof size, " (%.0f MB)", double(bytes) / 1e6);
    else std::snprintf(size, sizeof size, " (%.0f KB)", double(bytes) / 1e3);
    const std::u8string file = std::filesystem::path(std::u8string(path.begin(), path.end())).filename().u8string();
    heavyOpenName_ = std::string(file.begin(), file.end()) + size;
    heavyOpenFrames_ = 0;
    heavyOpenDrawn_ = false;
    heavyOpenSince_ = SDL_GetTicks();
    redrawIn(0.0);
}

// Opens models, brushes or reference images based on the file type.
void App::openPath(const std::string& path) {
    std::string ext = extensionUtf8(path);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (Image::isImagePath(path)) {
        if (takeReferenceDrop(path)) return; // View > Reference images showing: it becomes one (ReferenceImages.cpp)
        if (loadReferenceImage(path)) {
            if (ai::aiEnabled()) showImageTo3D_ = true;
            else status_ = "Image loaded: Relief, Inflate or Stamp it from Mesh > From Image";
        }
    } else if (ext == ".sfbrush") {
        installBrushFile(path);
    } else if (ext == kPackExtension) { // a pack: the review screen first, nothing is installed yet
        reviewPackFile(path);
    } else if (ext == ".sfdetail") { // Focus Detail (prototype): a streamed micro level
        openFocusDetail(path);
    } else if (ext == ".exr" || ext == ".sfvdm") { // a vector displacement map for the VDM brush
        runCommand("vdm_set", {{"path", path}, {"swap_yz", vdmImport_.swapYZ}, {"flip_x", vdmImport_.flipX},
                               {"flip_y", vdmImport_.flipY}, {"flip_z", vdmImport_.flipZ}, {"scale", double(vdmImport_.scale)}});
    } else {
        runCommand("open", {{"path", path}});
    }
}

void App::saveFileDialog(FileAction action) {
    const bool obj = action == FileAction::SaveObj;
    const SDL_DialogFileFilter* filters = obj                                  ? kObjFilters
                                          : action == FileAction::SaveBrush   ? kBrushFilters
                                          : action == FileAction::ExportUsd   ? kUsdFilters
                                          : action == FileAction::SaveSplats  ? kSplatFilters
                                          : action == FileAction::ExportUnreal || action == FileAction::ExportFbx ? kFbxFilters
                                                                              : kGlbFilters;
    const int count = action == FileAction::SaveSplats ? 3 : 2;
    // Suggest the document's name with .obj (not its .sfproj path, which save_obj refuses).
    std::string suggestion;
    if (obj && !doc_.path.empty()) {
        const std::u8string s = std::filesystem::path(std::u8string(doc_.path.begin(), doc_.path.end()))
                                    .replace_extension(".obj")
                                    .u8string();
        suggestion.assign(s.begin(), s.end());
    }
    sf::dialogs::saveFile(onFileChosen, &dialogRequests_[int(action)], window_, filters, count,
                           suggestion.empty() ? nullptr : suggestion.c_str());
}

bool App::onScreen(const AABB& box) const {
    if (!box.valid()) return true;
    const glm::mat4 viewProj = camera_.projection() * camera_.view();
    for (int i = 0; i < 8; ++i) {
        const glm::vec3 c((i & 1) ? box.max.x : box.min.x, (i & 2) ? box.max.y : box.min.y, (i & 4) ? box.max.z : box.min.z);
        const glm::vec4 p = viewProj * glm::vec4(c, 1.0f);
        if (p.w <= 0.0f || std::abs(p.x / p.w) > 0.95f || std::abs(p.y / p.w) > 0.95f) return false;
    }
    return true;
}

AABB App::sceneBounds() const {
    AABB b = doc_.visibleBounds(hiddenCutters()); // every Part that's shown (not the Boolean's cutters while they're not drawn)
    if (!b.valid()) b = doc_.mesh.bounds();
    if (!doc_.splats.empty() && renderSettings_.showSplats) b.expand(doc_.splats.bounds(0.9f));
    return b;
}

void App::updateFloorHeight() {
    if (!renderSettings_.floorGrid || uiPrefs_.floorGridFixed) {
        floorKey_ = 0; // (measured again when it is turned on, or set to follow the model again)
        if (uiPrefs_.floorGridFixed) renderSettings_.floorHeight = 0.0f; // View > Display > Floor grid at Y=0
        return;
    }
    if (renderSettings_.stroking || drag_ != Drag::None) return; // after the stroke or the drag, not during it
    // What the lowest point depends on: every Part's history, size and visibility (each history's revision moves
    // with every step, undo and redo; the size and the list catch a new or opened scene).
    uint64_t key = 1469598103934665603ull;
    auto mix = [&key](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
    mix(uint64_t(doc_.activePart));
    mix(doc_.undo.revision());
    for (int i = 0; i < doc_.partCount(); ++i) {
        const Part& p = doc_.parts[size_t(i)];
        mix(p.id);
        mix(p.visible);
        mix(doc_.partUndo(i).revision());
        mix(doc_.partMesh(i).vertexCount());
    }
    if (key == floorKey_) return;
    floorKey_ = key;
    float lowest = std::numeric_limits<float>::max();
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (!doc_.parts[size_t(i)].visible) continue;
        const auto& positions = doc_.partMesh(i).positions;
        const size_t block = 1 << 16;
        std::vector<float> low((positions.size() + block - 1) / block, std::numeric_limits<float>::max());
        poolFor(positions.size(), [&](size_t b, size_t e) {
            float m = std::numeric_limits<float>::max();
            for (size_t v = b; v < e; ++v) m = std::min(m, positions[v].y);
            low[b / block] = m;
        }, block);
        for (float m : low) lowest = std::min(lowest, m);
    }
    renderSettings_.floorHeight = lowest == std::numeric_limits<float>::max() ? 0.0f : lowest; // (no Part: the origin)
}

// The very large model openPathShown noted: loaded once its card has been on screen (drawProjectPopups draws it; the frame
// loops count it once it is out). Then the models asked for meanwhile, in order.
void App::loadHeavyOpen() {
    if (!heavyOpen_.empty()) { // its card is on screen (two presented frames: drawProjectPopups and the swap below): load
        const char* hold = std::getenv("SF_HEAVY_OPEN_FRAMES"); // (tests: the card stays long enough to be looked at)
        const char* limit = std::getenv("SF_HEAVY_OPEN_MS");
        // (or 5 s after it was asked for, whatever was presented: a minimized window or a hidden card must not hold the file back)
        if (heavyOpenFrames_ >= (hold && *hold ? std::atoi(hold) : 2) ||
            SDL_GetTicks() - heavyOpenSince_ > uint64_t(limit && *limit ? std::atoi(limit) : 5000)) {
            heavyOpenPresented_ = heavyOpenFrames_;
            gl::Finish(); // (the card's frame is drawn, not only queued, before the thread stops answering)
            const std::string path = std::exchange(heavyOpen_, {});
            openPath(path);
            while (heavyOpen_.empty() && !openAfter_.empty()) { // (a large one among them gets its own card)
                const std::string next = openAfter_.front();
                openAfter_.erase(openAfter_.begin());
                openPathShown(next);
            }
        }
        redrawIn(0.0);
    }
}

void App::processPendingFiles() {
    loadHeavyOpen();
    pollPackDialogs(); // Install Pack, New Pack's save and a macro's "?" files (PanelPacks.cpp)
    std::vector<PendingFile> files;
    {
        std::lock_guard lock(pendingMutex_);
        files.swap(pendingFiles_);
    }
    for (const auto& f : files) {
        if (f.action == FileAction::SaveObj || f.action == FileAction::ExportGlb || f.action == FileAction::ExportLods ||
            f.action == FileAction::ExportUsd || f.action == FileAction::ExportUnreal || f.action == FileAction::ExportFbx) {
            const auto folder = std::filesystem::path(std::u8string(f.path.begin(), f.path.end())).parent_path().u8string();
            lastExportFolder_.assign(folder.begin(), folder.end()); // baked maps go beside exports (PanelBake.cpp)
        }
        switch (f.action) {
        case FileAction::OpenObj: openPathShown(f.path); break;
        case FileAction::OpenImage: openPath(f.path); break;
        case FileAction::SaveObj: runCommand("save_obj", {{"path", f.path}, {"only_active", uiPrefs_.exportActivePartOnly}}); break;
        case FileAction::ExportGlb: runCommand("export_glb", {{"path", f.path}, {"only_active", uiPrefs_.exportActivePartOnly}}); break;
        case FileAction::ExportLods:
            runCommand("export_lods", {{"path", f.path}, {"levels", double(lodLevels_)}, {"ratio", double(lodRatio_)},
                                       {"only_active", uiPrefs_.exportActivePartOnly}});
            break;
        case FileAction::SaveBrush: runCommand("brush_save", {{"path", f.path}}); break;
        case FileAction::LoadBrush: installBrushFile(f.path); break;
        case FileAction::ExportUsd: runCommand("export_usd", {{"path", f.path}, {"only_active", uiPrefs_.exportActivePartOnly}}); break;
        case FileAction::SaveSplats: runCommand("splat_save", {{"path", f.path}}); break;
        case FileAction::ExportFbx: runCommand("export_fbx", {{"path", f.path}, {"only_active", uiPrefs_.exportActivePartOnly}}); break; // one model per Part, no LODs
        case FileAction::ExportUnreal: {
            auto p = std::filesystem::path(std::u8string(f.path.begin(), f.path.end()));
            auto folder = p.parent_path().u8string();
            auto stem = p.stem().u8string();
            runCommand("export_unreal", {{"folder", std::string(folder.begin(), folder.end())},
                                         {"name", std::string(stem.begin(), stem.end())},
                                         {"height_cm", double(unrealHeightCm_)},
                                         {"lods", double(lodLevels_)},
                                         {"ratio", double(lodRatio_)},
                                         {"only_active", uiPrefs_.exportActivePartOnly}});
            break;
        }
        case FileAction::SaveProject: saveProjectTo(f.path); break;
        case FileAction::SaveVisibleParts:
            if (!f.path.empty()) runCommand("save_visible_parts", {{"path", f.path}});
            if (!f.path.empty() && isRecoveryCopy(f.path)) saveVisiblePartsAs(); // (refused: ask for another name)
            break;
        case FileAction::AppendPart:
            appendModelFile(f.path, {{"at_origin", uiPrefs_.appendAtOrigin}});
            break;
        case FileAction::ComfyWorkflow: setComfyWorkflow(f.path, comfyPickingText_); break;
        case FileAction::LoadLitSphere: runCommand("load_litsphere", {{"path", f.path}}); break;
        case FileAction::InsertMesh: // Append > Insert on the model > From file (#34): the next drag inserts it
            insertType_ = "mesh";
            insertMeshKey_ = "file";
            insertMeshValue_ = f.path;
            status_ = "Insert " + fileNameUtf8(f.path) +
                      ": drag on the model to place it. Esc or a brush stops.";
            break;
        case FileAction::InsertSet: chooseInsertSet(f.path); break; // Insert on the model > Set (PanelParts.cpp)
        case FileAction::ViewFigure: { // Draw > Camera > View Figure > Choose OBJ...
            Mesh picked;
            std::string error;
            if (loadObj(f.path, picked, error)) setViewFigureFromMesh(picked);
            else status_ = "View Figure: " + (error.empty() ? std::string("that file could not be read") : error);
            break;
        }
        case FileAction::WatchUsd: watchUsdFile(f.path); break; // File > Watch USD file... (PanelUsdWatch.cpp)
        case FileAction::ExportForgeNotes: exportForgeNotesTo(f.path); break; // (PanelForgeNotes.cpp)
        case FileAction::ImportForgeNotes: importForgeNotes(f.path); break;
        case FileAction::ForgeNotesCompare: forgeNotes_.comparePath = f.path; break;
        case FileAction::ForgeNotesLogo: forgeNotes_.logoPath = f.path; break;
        case FileAction::Count: break;
        }
    }
}

// ---------------------------------------------------------------------------
// Sculpt layers & LODs
// ---------------------------------------------------------------------------

Mesh& App::displayedMesh() {
    return previewLod_ >= 0 && previewLod_ < int(lods_.size()) ? lods_[previewLod_] : doc_.mesh;
}

void App::syncScene() {
    SF_SPAN("sync scene");
    if (viewStamps_.empty()) {
        renderer_.setReferences(doc_.references); // View > Reference images (ReferenceImages.cpp; not the mesh: always)
    } else { // + View > Frozen views (the canvas edge's stack, laid out for this frame's canvas)
        const CanvasRect c = canvasRect();
        layoutViewStamps(viewStamps_, c.h > 1.0f ? c.w / c.h : 1.0f);
        std::vector<ReferenceImage> all = doc_.references;
        all.insert(all.end(), viewStamps_.begin(), viewStamps_.end());
        renderer_.setReferences(all);
    }
    if (solverBusy() || roundUnpacked()) return; // the solver thread is changing the mesh: the GPU keeps what it has (AsyncStroke.cpp)
    updateFloorHeight();
    // Fill layers: Mesh Maps bakes started and landed (live after sculpting), and a painted mask's tiles evaluated.
    updateMeshMaps();
    if (paintsTexture(doc_.mesh) && doc_.mesh.texture->fillRevision != doc_.mesh.texture->revision)
        updateFillLayers(doc_.mesh, mutableTexture(doc_.mesh));
    // The active Part's slot shows the LOD being previewed instead of the sculpt.
    Mesh& shown = displayedMesh();
    if (&shown != lastDisplayed_) shown.topologyDirty = true;
    lastDisplayed_ = &shown;
    { // Repeat Parts follow their curve as its points are dragged (core/Tube.h); before the upload, like the previews below
        std::string note;
        tubeRepeatRefresh(doc_, &note);
        if (!note.empty()) status_ = note;
    }
    updateBooleanPreview(); // (before the upload clears this frame's dirty marks: BooleanPreview.cpp)
    Mesh* booleanResult = booleanPreviewMesh();
    updateTubeCarvePreview();
    Mesh* tubeCarve = tubeCarvePreviewMesh(); // (Tube > Subtract while its stroke is drawn)
    updateNoisePreview();
    Mesh* noisePreview = tubeCarve ? nullptr : noisePreviewMesh(); // (the Noise window's preview: PanelNoise.cpp)
    updatePanelPreview();
    Mesh* panelPatch = tubeCarve || noisePreview ? nullptr : panel_.panel.get(); // (Make panel's preview: PanelExtract.cpp)
    updateCurveHidden(); // (Hide curve after apply: which curves' strokes are still on the surface)
    doc_.syncMirrors(); // (a Gizmo drag moves one end of a mirror pair a frame at a time: the other follows)
    std::vector<SceneMesh> scene;
    scene.reserve(doc_.parts.size() + 1);
    const std::vector<int> cutters = hiddenCutters(); // (BooleanPreview.cpp)
    const int ghost = booleanGhostPart(); // the picked cutter, drawn see-through over the result (BooleanPreview.cpp)
    for (int i = 0; i < doc_.partCount(); ++i) {
        Part& s = doc_.parts[size_t(i)];
        const bool active = i == doc_.activePart;
        Mesh* mesh = doc_.checkedOut(i) ? &shown : &s.data->mesh;
        // Solo channel view (channel_view): the texture's shown texels follow before the renderer uploads them.
        if (mesh->texture) syncChannelView(*mesh->texture, doc_.channelView);
        // Polygon mode (PanelPolygon.cpp): its Part is drawn with flat faces while the mode is on, so a cage's hard edges,
        // bevels and extrusions read as built instead of as smooth-shaded gradients and bands; display only, the Part's own
        // shading setting is untouched and comes back when the mode exits.
        const bool flat = s.shading == Shading::Flat || (s.shading == Shading::Default && renderSettings_.flatShading) ||
                          (polyMode_ && active);
        const uint32_t key = doc_.meshKey(i); // (linked Parts, #94: one GPU mesh, drawn where each is)
        scene.push_back({key, mesh, active, s.visible, bakeNormalMap(s.id, *mesh), renderSettings_.wireframe, flat});
        scene.back().litsphere = s.litsphere; // its own material (part_material), or the view's (kLitSphereScene)
        scene.back().model = gizmoDrawnTransform(i);
        scene.back().pbr = renderSettings_.pbr();
        scene.back().glass = s.glass;
        if (i == ghost) scene.back().ghost = kBooleanGhostOpacity;
        scene.back().hideMicro = !renderSettings_.showMicro;
        if (active && &shown == &doc_.mesh) scene.back().overlay = uvEditorOverlay(s.id); // the UV Editor's colours
        if (booleanResult && booleanPreviewDrawn(s.id)) scene.back().visible = false; // (the result stands in for it)
        if (std::find(cutters.begin(), cutters.end(), i) != cutters.end()) scene.back().visible = false; // (cutters stay out of the way of the base's work, even while the result is not shown)
        if (tubeCarve && active) scene.back().visible = false;                         // (so does the cut being drawn)
        if (noisePreview && active) scene.back().visible = false;                      // (and the noise preview)
        if (curveHiddenInView(i)) scene.back().visible = false; // (Hide curve after apply, up close: PanelTube.cpp)
        // Its array's copies (core/PartArray.h): the same GPU mesh drawn again at each place, like linked copies: not
        // active (no mask, face group colours or wireframe; dimmed with the other Parts). viewSamples counts them for
        // the light proxy while the view moves, as it counts linked Parts.
        if (s.array.active() && scene.back().visible) {
            const SceneMesh source = scene.back();
            const std::vector<glm::mat4> places = arrayPlacements(s.array);
            const size_t shown = size_t(partArrayShownItems(doc_, i));      // (kMaxArrayTriangles)
            const size_t glassItems = size_t(partArrayGlassItems(doc_, i)); // (the rest of a glass Part's copies draw solid)
            for (size_t k = 1; k < shown; ++k) {
                scene.push_back(source);
                scene.back().active = false;
                scene.back().overlay = nullptr;
                if (k >= glassItems) scene.back().glass = PartGlass();
                scene.back().model = places[k] * source.model; // (moves with the Part while the Gizmo drags it)
            }
        }
    }
    if (tubeCarve) {
        scene.push_back({kTubeCarveKey, tubeCarve, true, true, nullptr, renderSettings_.wireframe, renderSettings_.flatShading});
        scene.back().pbr = renderSettings_.pbr();
        scene.back().litsphere = doc_.activePartInfo().litsphere; // (a preview of the Part wears the Part's own material)
        scene.back().model = gizmoDrawnTransform(doc_.activePart); // (the Part's place; the cut is in its own space)
    }
    if (noisePreview) {
        const Part& p = doc_.parts[size_t(doc_.activePart)];
        scene.push_back({kNoisePreviewKey, noisePreview, true, p.visible, nullptr, renderSettings_.wireframe,
                         p.shading == Shading::Flat || (p.shading == Shading::Default && renderSettings_.flatShading)});
        scene.back().pbr = renderSettings_.pbr();
        scene.back().litsphere = p.litsphere;
        scene.back().hideMicro = !renderSettings_.showMicro;
        scene.back().model = gizmoDrawnTransform(doc_.activePart);
    }
    if (panelPatch && panel_.hiding()) {
        const Part& p = doc_.parts[size_t(doc_.activePart)];
        const bool flat = p.shading == Shading::Flat || (p.shading == Shading::Default && renderSettings_.flatShading);
        scene.push_back({kPanelPatchKey, panelPatch, true, p.visible, nullptr, renderSettings_.wireframe, flat});
        scene.back().pbr = renderSettings_.pbr();
        scene.back().litsphere = p.litsphere;
        scene.back().hideMicro = !renderSettings_.showMicro;
        scene.back().model = gizmoDrawnTransform(doc_.activePart);
    }
    if (booleanResult) {
        // Drawn as the active Part is when that is one of its sources (not dimmed), else like the others.
        const uint32_t activeId = doc_.activePartInfo().id;
        const bool activeSource = booleanPreviewDrawn(activeId) || (boolPreview_ && boolPreview_->rawPart == activeId);
        scene.push_back({BooleanPreviewState::kKey, booleanResult, activeSource, true, nullptr,
                         activeSource && renderSettings_.wireframe, renderSettings_.flatShading});
        scene.back().pbr = renderSettings_.pbr();
        // (one mesh: the base Part's material, as Apply leaves it on the base)
        if (const int base = boolPreview_ && !boolPreview_->shown.ids.empty() ? doc_.partIndex(boolPreview_->shown.ids.front()) : -1; base >= 0)
            scene.back().litsphere = doc_.parts[size_t(base)].litsphere;
    }
    screenFirstAheadGuard(); // (before the renderer clears the marks)
    renderer_.syncScene(scene);
    renderer_.syncSplats(doc_.splats, doc_.splatsVersion,
                         splatViewColorForced_ || currentTierConfig().hwTier != HwTier::Floor);
    // A texture the GPU cannot show on this model (renderer: past its limits): say so once, rather than leave a model
    // that paints nothing and no word why.
    {
        const bool rejected = hasTexture(doc_.mesh) && renderer_.textureRejected(doc_.meshKey(doc_.activePart));
        const bool notShown = rejected || (hasTexture(doc_.mesh) && renderer_.textureNotShown(doc_.meshKey(doc_.activePart)));
        if (rejected && !textureNoticeShown_)
            status_ = "This graphics chip rejected drawing the texture: painting goes into the texture (see the UV view); Help > Copy log to clipboard shows what failed";
        else if (notShown && !textureNoticeShown_)
            status_ = "This graphics chip can't show the texture on a model this dense: painting goes into the texture (see the UV view), lower the triangle count to see it";
        textureNoticeShown_ = notShown;
    }
    updateUndoNotice();
    if (partPanelShown_) updatePartThumbnails(); // from the buffers just synced (PanelParts.cpp)
    partPanelShown_ = false;
    if (showSilhouette_ && !cleanView_) updateSilhouette(); // (PanelSilhouette.cpp; nothing at all while it is closed)
    else if (silhouetteTex_ && !showSilhouette_) clearSilhouette();
}

bool App::modelMayChange(bool byHand) {
    if (drag_ != Drag::Stroke && !strokeInHand() && !strokesWaiting() && !solverBusy()) {
        if (byHand) meshReadOver();
        return byHand || meshMayWrite(); // (nobody waits for what works by itself: it asks again)
    }
    return byHand && settleStrokes();
}

void App::setLayerWeight(int index, float weight) {
    if (!modelMayChange(true)) return;
    doc_.mesh.setLayerWeight(index, weight);
    doc_.bvhDirty = true;
    doc_.modified = true;
    for (auto& lod : lods_) lod.setLayerWeight(index, weight); // LODs share the blend shapes
}

void App::animateLayers(float dt) {
    animateFaceTake(dt); // (PanelFace.cpp)
    animateCameraMove(dt); // the orientation widget's eased turn (CornerGizmo.cpp)
    updateForgeNotes(dt);  // Forge Notes camera flights and Play notes (PanelForgeNotes.cpp)
    if (playingLayer_ < 0 || playingLayer_ >= int(doc_.mesh.layers.size())) {
        playingLayer_ = -1;
        return;
    }
    if (!modelMayChange(false)) return;
    playTime_ += dt;
    setLayerWeight(playingLayer_, 0.5f - 0.5f * std::cos(playTime_ * 3.0f));
}

void App::generateLods() {
    if (!modelMayChange(true)) return;
    Uint64 start = SDL_GetTicksNS();
    lods_ = sf::generateLods(doc_.mesh, lodLevels_, lodRatio_);
    lastDisplayed_ = nullptr;
    previewLod_ = int(lods_.size()) - 1;
    status_ = "Generated " + std::to_string(lods_.size()) + " LODs in " +
              std::to_string(int(double(SDL_GetTicksNS() - start) * 1e-6)) + " ms";
}

void App::clearLods() {
    // The LODs go; the shown mesh changes only when one was previewed. Otherwise syncScene keeps sending just what
    // changed (an undo on a 6M triangle mesh was a full upload and proxy rebuild each, half a second, #181).
    const bool previewed = previewLod_ >= 0;
    lods_.clear();
    previewLod_ = -1;
    if (previewed) lastDisplayed_ = nullptr;
}

void App::updateUndoNotice() {
    size_t dropped = 0;
    bool over = false, poseLost = false;
    for (int i = 0; i < doc_.partCount(); ++i) {
        const UndoStack::Notice n = doc_.partUndo(i).takeNotice();
        dropped += n.dropped;
        over = over || n.lastStepOver;
        poseLost = poseLost || n.poseLost;
    }
    if (!dropped && !over) return;
    if (poseLost) { // (never silent: the pose's way back was "Ctrl+Z brings the pose back")
        status_ = tr("Undo memory was full: the oldest steps were removed, and Ctrl+Z can't bring the last pose back any more");
        return;
    }
    std::string msg;
    if (dropped) {
        char buf[160];
        std::snprintf(buf, sizeof buf, dropped == 1 ? tr("Oldest undo step removed to free memory") : tr("Oldest %d undo steps removed to free memory"),
                      int(dropped));
        msg = buf;
    }
    if (over) msg += (msg.empty() ? "" : ". ") + std::string(tr("The last step alone is over the undo budget, so it is kept"));
    status_ = msg;
}

void App::updateTitle() {
    std::string name = doc_.path.empty()
                           ? std::string("Untitled")
                           : fileNameUtf8(doc_.path);
    updateDiscordPresence(); // every frame: the switch and Sculpting / Painting / Idle (sends only on a change)
    // "Head.sfproj* — SculptForge 0.11.13": the document first (taskbars and Alt-Tab cut the end off), the version
    // last, so support screenshots show it.
    std::string title = name + (unsaved() ? "*" : "") + " — SculptForge " + appShownVersion().text();
    if (const StudioStart& studio = studioMode(); studio.active && !studio.profile.title.empty())
        title += " — " + studio.profile.title; // a studio build's own title
    if (title == windowTitle_) return; // called every frame
    windowTitle_ = title;
    SDL_SetWindowTitle(window_, title.c_str());
}

// ---------------------------------------------------------------------------
// UI
// ---------------------------------------------------------------------------

void App::drawUi() {
    SF_SPAN("draw UI");
    ui::SetTouchLayout(touchLayout());
    ui::HoldClosingTap(); // (touch: the tap that closes a menu does only that)
    // A press in the window a context menu or combo list came from, which ImGui left open: closed once the frame is drawn (#210).
    struct CloseAfter {
        App& app;
        ~CloseAfter() { app.closeParentPressPopup(); }
    } closeAfter{*this};
    // An Extract preview goes once its source changes or another Part is picked (strokes aren't commands).
    if (doc_.extractPreview.id && modelMayChange(false)) doc_.dropExtractPreview(true);
    drawProjectPopups();
    drawDynamicOffer();
    drawResetConfirm();
    drawForgeNotesOverlay(); // a client's markup over the model, in beauty shots too (PanelForgeNotes.cpp)
    if (hideUi_) return; // demos: clean beauty shots
    // Draw order (ui-spec §12): shells, Library, floating windows, then pop-ups and help.
    { SF_SPAN("shell"); drawShell(); }
    drawPreview2027(); // the 2027 preview's Tool Shelf and Stroke Dock (Ui2027.cpp); nothing while it is off
    drawLibraryBrowserUi(); // thumbnails, the Library over the canvas, pickers, size / strength pop-ups
    drawQuickMenu();  // Space (Input.cpp)
    drawRadialMenu(); // radial menus (RadialMenu.cpp)
    drawStrokePopup(); // the stroke popup and a latched modifier's label at the cursor (StrokePopup.cpp)
    drawPartPopups();
    if (!cleanView_) { // Clean view hides the floating windows and strips (they come back as they were)
        if (showBrushLab_) drawBrushLab();
        if (showSilhouette_) drawSilhouette();
        drawBrushGallery();
        if (showImageTo3D_ && ai::aiEnabled()) drawImageTo3D(); // (closed when AI goes off; never drawn while it is)
        drawPhoneWindow(); // File > Capture from phone (PanelPhone.cpp)
        drawDeckWindow();  // File > Forge Deck (PanelDeck.cpp)
        drawUvEditor();    // Tool > Texture Image > UV Editor (PanelUvEditor.cpp)
        drawGarments();    // Tool > Garments > Pattern (PanelGarments.cpp)
        drawNoiseWindow(); // Tool > Reshape > Noise > Make Noise (PanelNoise.cpp)
        drawDisplaceWindow(); // Tool > Reshape > Displacement Map (PanelDisplace.cpp)
        { SF_SPAN("timeline UI"); drawTimelineUi(); } // the Sculpt Timeline strip, timelapse, proof mode HUD (PanelTimeline.cpp, ProofMode.cpp)
        drawEdges(); // after the strips (the History strip's buttons stay over the top edge: Shell.cpp)
    }
    pollAlphaFile();
    BrushAlpha::finishCreature(doc_.brushAlpha, false); // a Creature Skin alpha made in the background since the pick
    if (BrushAlpha::takeMakeFailure()) toastInViewport(tr("Not enough free memory"), 6.0);
    pollStencilFile();
    pollReferenceFiles();
    keepAlphaOptions();  // Roll and the other alpha options stay with a kept picture
    syncBrushSettings(); // a brush switch brings back that brush's own settings (#78); before pollVdm's stroke
    syncWorldSize(); // World Size: the brush keeps its size on the surface as you zoom (Precision.cpp)
    pollVdm();
    if (previewLod_ >= 0) {
        const CanvasRect c = canvasRect();
        std::string banner = "Previewing LOD" + std::to_string(previewLod_) + "  -  " +
                             std::to_string(lods_[previewLod_].triangleCount()) + " tris  (sculpting paused)";
        drawViewportHint("lod_preview", banner.c_str(), IM_COL32(255, 190, 120, 255),
                         c.y + c.h - ImGui::GetFrameHeight() - 20.0f * uiScale_);
    }
    drawSymmetryOriginHint();
    drawSymmetryLine();
    const ImVec2 mouse(mouseX_, mouseY_);
    drawStencilOverlay(); // the Stencil and, in Adjust, its handles (StencilOverlay.cpp)
    drawReferenceOverlay(); // Adjust Reference's outlines and handles (ReferenceImages.cpp)
    drawGizmo(); // Transform gizmo handles and panel (Gizmo.cpp)
    drawQRemeshGuides(); // QRemesh Guides curves (PanelRetopo.cpp)
    syncFaceGroupMode(); // (a brush picked another way leaves the Face group brush)
    drawEdgeOverlay();   // Edges mode: the selected edges (PanelEdges.cpp)
    drawPolyOverlay();   // Polygon mode: the selected points / edges / faces (PanelPolygon.cpp)
    drawLoopPickPreview(); // the loop a click would hide or show
    drawFromMaskPreview(); // the faces From Mask would take, while its button is hovered (PanelFaceGroups.cpp)
    drawUvEditorOverlay(); // UV seams on the model, the Seam tool's cursor (PanelUvEditor.cpp)
    drawWeldPreviewOverlay(); // the points Merge by Distance would merge (PanelMeshCheck.cpp)
    drawForgeSphereOverlay(); // the sphere under the cursor (PanelForge Spheres.cpp)
    drawForgeSphereMenu();    // a right click on a sphere
    drawTubeMenu();           // a right click on a tube's point (PanelTube.cpp)
    drawViewFigureMenu();     // a right click on the View Figure
    // A brush picked any way (shelf, picker, Library, a key): Draw Tube and Insert end (PanelTube.cpp).
    const std::array<int, 4> brushNow{int(brush_), doc_.activeBrush, paintMode_ ? 1 : 0, (guidesMode_ ? 1 : 0) | (faceGroupMode_ ? 2 : 0)};
    if (brushNow != drawModesBrush_) {
        if (drawModesBrush_[0] >= 0 && drag_ != Drag::Tube && drag_ != Drag::Insert) leaveDrawModesStatus();
        drawModesBrush_ = brushNow;
    }
    drawTubeOverlay();        // Draw Tube's trail and cursor, a Tube Part's points (PanelTube.cpp)
    drawSkeletonOverlay();    // a skeleton's joints and bones (PanelSkeleton.cpp)
    drawFaceOverlay();   // facial landmarks (PanelFace.cpp)
    drawSplatTrainOverlay(); // splat training progress (PanelSplatTrain.cpp)
    drawRenderBridgeOverlay(); // the Render window, the render helper prompt (PanelRenderBridge.cpp)
    drawStillRenderOverlay();  // the Still Render window (PanelStillRender.cpp)
    drawTurntableUi();         // File > Export > Turntable video (PanelTurntable.cpp)
    drawSculptableOverlay(); // Make sculptable: crop box, face landmarks (PanelSculptable.cpp)
    drawCaptureOverlay();    // Capture from view: the square, the result window (PanelKelvinlet.cpp)
    drawGradientOverlay();   // Line Gradient: the line and its end handles (LineGradient.cpp)
    if (uiPrefs_.showAxes && !cleanView_ && !moreSpace2027()) drawCornerGizmo(); // X / Y / Z or the orientation widget in the canvas corner (#31, CornerGizmo.cpp)
    drawSplitViewUi();                        // the divider and the lens chips of a split view (SplitView.cpp)
    if (viewFigureOn() && !cleanView_ && !moreSpace2027()) drawViewFigure();
    else if (!cleanView_ && !moreSpace2027()) drawViewFigureShowButton();
    drawAirStrokeIndicator(); // Start strokes off the model is on (#62, Input.cpp)
    drawBenchHint();          // the first look at the Bench tabs (PanelBenches.cpp)
    drawFirstMovesHint();     // how to turn, zoom, move and undo, until the person has done it (Config.cpp)
    drawStartBar();           // the first start's interface choice, then its one question, just above it (PanelStartBar.cpp, PanelStartPick.cpp)
    if (const char* note = dialogs::takePickedNote()) toastInViewport(note, 10.0); // (what a file picked on a tablet became: PickedFile.h)
    drawViewportToast();
    drawUndoNote(); // "Material left the tray  Undo" and the like (Config.cpp)
    drawExportFormats(); // the Export action asked from elsewhere than the Tool panel (Palettes.cpp)
    drawScreencastKeys(); // pressed keys and buttons, off by default (ScreencastKeys.cpp)
    if (drag_ == Drag::Insert) { // the size the insert will get
        insertPx_ = std::hypot(mouse.x - insertX_, mouse.y - insertY_);
        if (insertType_ == "cutter") { // a cutter spans the drag: a line with a ring over it
            ImGui::GetForegroundDrawList()->AddLine(ImVec2(insertX_, insertY_), ImVec2(mouse.x, mouse.y), theme::u32(theme::accent), 2.0f * uiScale_);
            ImGui::GetForegroundDrawList()->AddCircle(ImVec2((insertX_ + mouse.x) * 0.5f, (insertY_ + mouse.y) * 0.5f), std::max(insertPx_ * 0.5f, 6.0f * uiScale_),
                                                      theme::u32(theme::accent), 48, 2.0f * uiScale_);
        } else {
            ImGui::GetForegroundDrawList()->AddCircle(ImVec2(insertX_, insertY_), std::max(insertPx_, 12.0f * uiScale_),
                                                      theme::u32(theme::accent), 48, 2.0f * uiScale_);
        }
    }
    drawInsertPreview(); // a ghost of the piece at the drop point (InsertPreview.cpp); returns at once with Insert off
    // In Gizmo mode (and with the QRemesh Guides brush) the brush ring shows only while Ctrl masks or Shift smooths.
    const bool ringOff = gizmoActive() || stencil_.adjust || (guidesMode_ && !(inputMods() & SDL_KMOD_SHIFT)) || sculptableHot() || forgesphereActive() ||
                         uvToolActive() || tubeDraw_ || tubeActive() || edgesMode_ || polyMode_ ||
                         loopPick_ != LoopPick::Off;
    // (The S / O pop-up holds the mouse, but its ring shows where it opened, #138.)
    ImVec2 sliderOpened;
    PickerUi::Slider sliderWhich;
    float sliderValue;
    const bool sliderRing = PickerUi::sliderPreview(*this, sliderOpened, sliderWhich, sliderValue) &&
                            canvasRect().contains(sliderOpened.x, sliderOpened.y);
    if (!sliderRing) sizeRingPreview_ = false;
    brushRingDrawn_ = false;
    if (((!ImGui::GetIO().WantCaptureMouse && !touchParked() && canvasRect().contains(mouse.x, mouse.y)) || drag_ == Drag::Stroke || sliderRing) && // (a lifted finger has no ring)
        !hideBrushCursor_ && radial_.menu < 0 && !strokePopup_.open && drag_ != Drag::Select && drag_ != Drag::Guide && // (no ring under a pie or the stroke popup)
        (!gradient_.armed || ctrlDown(inputMods()) || (inputMods() & SDL_KMOD_SHIFT)) && // (nor while a Line Gradient takes the drags)
        aiLinkStateValue() != 2 && aiLinkStateValue() != 4 && // (nor over a live-mode question: it is drawn above windows)
        (!ringOff || drag_ == Drag::Stroke || ctrlDown(inputMods())) &&
        (drag_ == Drag::Stroke || !overViewNavigator(mouse.x, mouse.y)) && // (nor over the corner axes: a click there navigates)
        drag_ != Drag::Eyedropper) // (the loupe is the cursor then)
        drawBrushCursor(), brushRingDrawn_ = true;
    drawMoveSetCursor();
    drawEyedropperLoupe();
    drawSizeSliderRing(); // a Size slider dragging (Precision.cpp)
    drawSelectionOverlay();
    drawBrushLibraryPopups();
    autosaveBrush();

    if (!legalText_.empty()) { // the licence text, scrolling (long lines scroll sideways: no wrapping of a 200 KB text each frame)
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowSize(ImVec2(size.x * 0.92f, size.y * 0.88f), ImGuiCond_Appearing);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        bool open = true;
        if (ImGui::Begin(legalTitle_.c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_HorizontalScrollbar))
            ImGui::TextUnformatted(legalText_.c_str(), legalText_.c_str() + legalText_.size());
        ImGui::End();
        if (!open) std::string().swap(legalText_);
    }
    if (showAbout_) {
        ImGui::SetNextWindowSize(ImVec2(460 * uiScale_, 0), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::Begin(tr("About SculptForge"), &showAbout_, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
            const float headerY = ImGui::GetCursorPosY();
            brand::bustItem(64.0f * uiScale_); // the bust; beside it the name, version and what it is
            ImGui::SameLine(0.0f, 12.0f * uiScale_);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (64.0f * uiScale_ - 2.0f * ImGui::GetTextLineHeightWithSpacing()) * 0.5f);
            ImGui::BeginGroup();
            ImGui::Text(tr("SculptForge %s"), appVersionLabel().c_str());
            ImGui::TextUnformatted(tr("Free and open-source digital sculpting."));
            ImGui::EndGroup();
            const float headerEnd = ImGui::GetCursorPosY();
            // the community icons, top right, level with the version line
            drawSocialRow("about", ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - socialRowWidth(),
                                          ImGui::GetWindowPos().y - ImGui::GetScrollY() + headerY +
                                              (64.0f * uiScale_ - 2.0f * ImGui::GetTextLineHeightWithSpacing()) * 0.5f +
                                              ImGui::GetTextLineHeight() * 0.5f));
            ImGui::SetCursorPosY(headerEnd);
            ImGui::Spacing();
            if (const StudioStart& studio = studioMode(); studio.active) { // a studio build: its logo and name
                const StudioProfile& p = studio.profile;
                if (!p.logo.empty())
                    if (const ImTextureID logo = thumbs_.file(p.logo)) ImGui::Image(logo, ImVec2(96 * uiScale_, 96 * uiScale_));
                if (p.name.empty()) ImGui::TextWrapped("%s", tr("Studio mode"));
                else ImGui::TextWrapped(tr("Studio build for %s"), p.name.c_str());
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped("%s", tr("Offline: no outside connections. Updates come only from your studio's channel."));
                ImGui::PopStyleColor();
                ImGui::Spacing();
            }
            ImGui::TextWrapped("%s", tr(ai::kPrivacyLine)); // also on the site (website/index.html) and in docs/ai-services.md
            ImGui::Spacing();
            ImGui::TextWrapped("%s", tr("Copyright (C) 2026 The SculptForge contributors. This program is free software: you can "
                               "redistribute it and/or modify it under the terms of the GNU General Public License, "
                               "version 3 or later. It comes with ABSOLUTELY NO WARRANTY."));
            ImGui::Spacing();
            ImGui::TextWrapped("%s", tr("Built with SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/public domain), ufbx (MIT/public "
                               "domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl (public domain), the "
                               "Lucide icons (ISC), the Inter, JetBrains Mono and Noto Sans CJK typefaces (SIL OFL 1.1) and the MIT-"
                               "licensed colours of the Forge Terminal look's schemes. Starter meshes: MakeHuman (CC0). Face "
                               "template: ICT-FaceKit (MIT). Environments: Poly Haven (CC0). Quad Remesh follows Instant Meshes "
                               "(BSD-3-Clause). The phone link uses QR Code generator (MIT), libdatachannel and libjuice (MPL-2.0), "
                               "usrsctp (BSD-3-Clause) and Mbed TLS (Apache-2.0). Plugins run in Wasmtime (Apache-2.0 with LLVM "
                               "exception) and scripts in CPython (PSF). Uses libcurl (curl license) where available."));
            ImGui::TextWrapped("%s", tr("Parametric Head: GNM Head by Google, Apache-2.0.")); // (THIRD_PARTY_NOTICES.md)
            ImGui::Spacing();
            // Android has the files in the APK (scripts/android-build.sh): read offline, in a window of our own. Elsewhere they
            // are the web page's.
            const auto legal = [&](const char* label, const char* file) {
                if (!ImGui::Button(label)) return;
#ifdef __ANDROID__
                size_t size = 0;
                if (void* data = SDL_LoadFile(file, &size)) {
                    legalTitle_ = label;
                    legalText_.assign(static_cast<const char*>(data), size);
                    SDL_free(data);
                    return;
                }
#endif
                sf::dialogs::openUrl((std::string("https://github.com/islandmed/SculptForge/blob/main/") + file).c_str());
            };
            legal(tr("License"), "LICENSE");
            ImGui::SameLine();
            legal(tr("Third-party notices"), "THIRD_PARTY_NOTICES.md");
            ImGui::SameLine();
            if (ImGui::Button(tr("AI services & privacy")))
                sf::dialogs::openUrl("https://github.com/islandmed/SculptForge/blob/main/docs/ai-services.md");
            ImGui::Spacing();
            { // SourceForge's award, a permanent line: their badge and the words, one click to the project's page
                const float badge = 48.0f * uiScale_;
                const ImVec2 at = ImGui::GetCursorScreenPos();
                brand::sourceforgeBadgeItem(badge);
                ImGui::SameLine(0.0f, 8.0f * uiScale_);
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (badge - ImGui::GetTextLineHeight()) * 0.5f);
                ImGui::TextUnformatted(tr("SourceForge Rising Star project"));
                const ImVec2 end = ImGui::GetItemRectMax();
                ImGui::SetCursorScreenPos(at);
                if (ImGui::InvisibleButton("##sfAward", ImVec2(end.x - at.x, badge)))
                    sf::dialogs::openUrl("https://sourceforge.net/projects/sculptforge/");
                if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            ImGui::Spacing();
            drawSupportersSection(); // PanelSupport.cpp
        }
        ImGui::End();
    }
    drawSupportUi(); // the first-run welcome, the one support reminder (PanelSupport.cpp)
    if (!panelDetached("guide")) guide_.draw(*this); // Help > User Guide (or in its own window: PanelWindows.cpp)
    drawFloatingPanels(); // palettes detached where there are no windows of their own (PanelWindows.cpp)
    drawMyPanelFloating(); // My Panel on its key (PanelMyPanel.cpp)
    drawBrushSetSave();  // Save Shelf as Brush Set, Delete Brush Set (PanelBrushSets.cpp)
    drawPacksUi();       // pack review, New Pack, macro confirmation and editor (PanelPacks.cpp)
    drawForgeNotesExport(); // File > Export Forge Notes and the Forge Notes panel (PanelForgeNotes.cpp)
    drawForgeNotesWindow();
    drawPluginWindow();  // a plugin's parameters, Apply / Add Part, Stop (PanelPlugins.cpp)
    drawMemoryConfirm(); // "Not enough free memory" before a big mesh (MemoryConfirm.cpp)
    drawUsdWatchConfirm(); // a watched USD file changed under Parts changed here (PanelUsdWatch.cpp)
    drawArtCraftWindow(); // File > ArtCraft > Open from ArtCraft (PanelArtCraft.cpp)
    drawVoxelHighResConfirm(); // Voxel Remesh above 512: what it will make, once (PanelRetopo.cpp)
    drawAiLink();        // live mode: Approve / Allow dialogs, the "AI connected" badge (PanelAiLink.cpp)
    drawMayaLinkDialog(); // the Maya Live link's warning (PanelMaya.cpp)
    drawConnectAi();     // Help > Connect an AI tool (PanelConnectAi.cpp)
    drawHelpConsoleUi(); // console, command palette, Controls (F1), Ctrl-hover help: last, on top
    drawWhatsNew();      // What's New after an update or from the Help menu (WhatsNewPopup.cpp)
    drawSupportCard();   // the support card at launch, over everything (PanelSupportCard.cpp)
    drawLaunchAppeal();  // the launch appeal, over everything (PanelLaunchAppeal.cpp)
}

void App::drawLayersContents() {
    const float scale = uiScale_;
    ImGui::TextDisabled("%s", tr("Sculpt expressions & correctives;\nexported as glTF morph targets."));

    if (ImGui::RadioButton(tr("Base mesh"), doc_.activeLayer < 0)) runCommand("layer_set_active", {{"index", -1.0}});
    constexpr const char* kLayersPath = "Tool > Layers";
    ui::HelpText("Base mesh", nullptr, "Strokes go into the base shape, not a layer.", kLayersPath);

    // What was clicked is done after the list: it ends a stroke still being placed, and an Undo waiting behind that may change the layers.
    enum class Do { Nothing, Select, Play, Stop, Weight, Remove } act = Do::Nothing;
    int at = -1;
    float weight = 1.0f;
    std::string name;
    const auto later = [&](Do what, int i) {
        act = what;
        at = i;
        name = doc_.mesh.layers[size_t(i)].name;
    };
    for (int i = 0; i < int(doc_.mesh.layers.size()); ++i) {
        SculptLayer& layer = doc_.mesh.layers[i];
        ImGui::PushID(i);
        ImGui::Separator();
        if (ImGui::RadioButton(layer.name.c_str(), doc_.activeLayer == i)) later(Do::Select, i);
        ui::HelpText(layer.name.c_str(), nullptr,
                     "Select to sculpt into this layer. With subdivision levels, record at any level: a "
                     "layer keeps its own detail on every level and follows Lower Level / Higher Level and Add Level.",
                     kLayersPath);
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 52 * scale);
        const bool playing = playingLayer_ == i;
        if (ImGui::SmallButton(tr(playing ? "Stop" : "Play"))) later(playing ? Do::Stop : Do::Play, i);
        ui::HelpText(playing ? "Stop" : "Play", nullptr, "Animate this blend shape 0 -> 1 -> 0 (Stop sets it back to 1).",
                     kLayersPath);
        ImGui::SameLine();
        if (ImGui::SmallButton("X")) later(Do::Remove, i);
        ui::HelpText("Delete layer", nullptr, "Delete this layer on every subdivision level (undoable).", kLayersPath);
        float w = layer.weight;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderFloat("##weight", &w, 0.0f, 1.0f, tr("weight %.2f"))) {
            later(Do::Weight, i);
            weight = w;
        }
        ui::HelpText("Weight", nullptr,
                     "How strongly the layer shows: 0 = off, 1 = as sculpted. One weight for every "
                     "subdivision level.",
                     kLayersPath);
        ImGui::PopID();
    }
    if (act != Do::Nothing && modelMayChange(true) && at < int(doc_.mesh.layers.size()) && doc_.mesh.layers[size_t(at)].name == name) {
        if (act == Do::Play) {
            playingLayer_ = at;
            playTime_ = 0.0f;
        } else if (act == Do::Select) {
            runCommand("layer_set_active", {{"index", double(at)}});
        } else {
            if (playingLayer_ == at) playingLayer_ = -1;
            if (act == Do::Remove) runCommand("layer_remove", {{"index", double(at)}});
            else setLayerWeight(at, act == Do::Stop ? 1.0f : weight);
        }
    }

    ImGui::Separator();
    ImGui::SetNextItemWidth(-ImGui::CalcTextSize(tr("+ Add")).x - ImGui::GetStyle().FramePadding.x * 2 -
                            ImGui::GetStyle().ItemSpacing.x);
    bool enter = ImGui::InputText("##newlayer", newLayerName_, sizeof newLayerName_,
                                  ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button(tr("+ Add")) || enter) runCommand("layer_add", {{"name", std::string(newLayerName_)}});
    ui::HelpText("+ Add", nullptr, "Add a sculpt layer with the name typed beside it; strokes go into it.", kLayersPath);
}

void App::sendToUnreal() {
    if (pendingUnreal_.valid()) return;
    if (!settleStrokes()) return;
    UnrealExportOptions o;
    o.heightCm = unrealHeightCm_;
    o.lods = lodLevels_;
    o.ratio = lodRatio_;
    o.activeOnly = uiPrefs_.exportActivePartOnly;
    o.folder = (std::filesystem::temp_directory_path() / "sculptforge_unreal").string();
    UnrealExportResult r;
    std::string err;
    if (!exportForUnreal(doc_, o, r, err)) {
        status_ = "Export failed: " + err;
        return;
    }
    link::UnrealImport import;
    import.fbxPath = r.path;
    import.destination = unrealDestination_;
    import.assetName = r.assetName;
    import.skeletal = r.skeletal;
    import.lods = r.lodCount > 1;
    import.normalMapPath = bakedNormalMapFile(import.normalMapDirectX); // Tool > Bake's last normal map, if it fits
    // A texture with material channels goes along as T_<name>_BC / _N / _ORM and a built M_<name> material.
    if (hasTexture(doc_.mesh) && !link::addUnrealMaterialMaps(*doc_.mesh.texture, o.folder, import, err)) {
        status_ = "Export failed: " + err;
        return;
    }
    status_ = "Sending " + r.assetName + " to Unreal...";
    auto promise = std::make_shared<std::promise<std::string>>();
    pendingUnreal_ = promise->get_future();
    std::thread([promise, import, network = unrealNetwork_] {
        std::string message;
        link::sendToUnreal(network ? link::UnrealEndpoint::network() : link::UnrealEndpoint(), import, message);
        promise->set_value(message);
    }).detach();
}

void App::pollUnreal() {
    if (!pendingUnreal_.valid() || pendingUnreal_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    status_ = pendingUnreal_.get();
}

void App::drawGameExportContents() {
    ImGui::PushItemWidth(-ImGui::CalcTextSize("Reduction").x - ImGui::GetStyle().ItemInnerSpacing.x);
    if (ImGui::SliderInt(tr("LODs"), &lodLevels_, 2, 6)) clearLods();
    ui::PinControl("LODs");
    if (ImGui::SliderFloat(tr("Reduction"), &lodRatio_, 0.1f, 0.9f, tr("x%.2f / level"))) clearLods();
    ui::PinControl("Reduction");
    ImGui::PopItemWidth();
    if (ImGui::Button(tr(lods_.empty() ? "Generate LOD chain" : "Regenerate"), ImVec2(-1, 0))) generateLods();
    ui::PinControl("Generate LOD chain");

    if (!lods_.empty()) {
        if (ImGui::BeginTable("lods", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Level");
            ImGui::TableSetupColumn("Triangles");
            ImGui::TableSetupColumn("Budget");
            ImGui::TableHeadersRow();
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable(tr("Sculpt"), previewLod_ < 0, ImGuiSelectableFlags_SpanAllColumns)) {
                previewLod_ = -1;
            }
            ImGui::TableNextColumn();
            ImGui::Text("%zu", doc_.mesh.triangleCount());
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", tr("editable"));
            for (int i = 0; i < int(lods_.size()); ++i) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                std::string label = "LOD" + std::to_string(i);
                if (ImGui::Selectable(label.c_str(), previewLod_ == i, ImGuiSelectableFlags_SpanAllColumns)) {
                    previewLod_ = i;
                    renderSettings_.wireframe = true;
                }
                ImGui::TableNextColumn();
                ImGui::Text("%zu", lods_[i].triangleCount());
                ImGui::TableNextColumn();
                ImGui::Text("%.1f%%", 100.0 * double(lods_[i].triangleCount()) / double(lods_[0].triangleCount()));
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("%s", tr("Click a level to inspect it in the viewport."));
    }

    ImGui::SeparatorText(tr("Unreal Engine"));
    ImGui::PushItemWidth(-ImGui::CalcTextSize("Folder").x - ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::InputText(tr("Folder"), unrealDestination_, sizeof unrealDestination_);
    if (unrealHeightCm_ <= 0.0f) unrealHeightCm_ = std::max(1.0f, doc_.mesh.bounds().extent().y * 100.0f);
    ImGui::DragFloat(tr("Height"), &unrealHeightCm_, 1.0f, 1.0f, 100000.0f, "%.0f cm");
    ui::PinControl("Unreal height");
    ImGui::PopItemWidth();
    ImGui::Checkbox(tr("Unreal is on another computer"), &unrealNetwork_);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tr("In Unreal: Project Settings > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, "
                          "Multicast Bind Address = 0.0.0.0"));
    ui::PinControl("Unreal is on another computer");
    if (pendingUnreal_.valid()) {
        ImGui::ProgressBar(-1.0f * float(ImGui::GetTime()), ImVec2(-1, 0), tr("Sending to Unreal..."));
    } else if (ImGui::Button(tr("Send to Unreal"), ImVec2(-1, 0))) {
        sendToUnreal();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tr("Imports (or updates) the asset in the open Unreal Editor.\nNeeds the Python Editor Script "
                          "Plugin and Project Settings > Python > Enable Remote Execution."));
    ui::PinControl("Send to Unreal");
    if (ImGui::Button(tr("Export FBX for Unreal..."), ImVec2(-1, 0))) saveFileDialog(FileAction::ExportUnreal);
    ui::PinControl("Export FBX for Unreal...");
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (doc_.mesh.layers.empty()) ImGui::TextWrapped(tr("Static mesh with %d LODs."), lodLevels_);
    else ImGui::TextWrapped(tr("Skeletal mesh with %zu morph targets."), doc_.mesh.layers.size());
    ImGui::PopStyleColor();

    ImGui::SeparatorText(tr("Export"));
    if (ImGui::Button(tr("GLB + blend shapes"), ImVec2(-1, 0))) saveFileDialog(FileAction::ExportGlb);
    ui::PinControl("GLB + blend shapes");
    if (ImGui::Button(tr("LOD chain (GLB per level)"), ImVec2(-1, 0))) saveFileDialog(FileAction::ExportLods);
    ui::PinControl("LOD chain (GLB per level)");
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", tr("Unreal, Unity, Godot, Blender, three.js"));
    ImGui::PopStyleColor();
}

// ---------------------------------------------------------------------------
// Brush Lab: describe a brush in words, get a recipe, tweak it with sliders
// ---------------------------------------------------------------------------

const BrushRecipe* App::activeRecipe() const {
    return doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size()) ? &doc_.brushes[doc_.activeBrush]
                                                                                  : nullptr;
}

std::string App::brushInHandName() const {
    const BrushRecipe* recipe = paintMode_ ? nullptr : activeRecipe();
    return recipe ? recipe->name : std::string(tr(brushLabel(brush_)));
}

ImTextureID App::brushInHandThumbnail() {
    const BrushRecipe* recipe = paintMode_ ? nullptr : activeRecipe();
    return recipe ? recipeThumbnail(*recipe) : brushThumbnail(int(brush_));
}

void App::sendBrushRequest(const std::string& text) {
    if (text.empty() || pendingBrush_.valid()) return;
    const bool noKey = aiSettings_.provider == ai::AiSettings::Provider::Anthropic && aiSettings_.resolvedKey().empty();
    if (ai::aiEnabled() && !noKey && !askToSend(ai::brushTarget(aiSettings_), SendPanel::BrushLab, [this, text] { sendBrushRequest(text); }))
        return; // the first-use notice: nothing sent before Allow
    refinedFrom_ = refineCurrent_ && activeRecipe() ? activeRecipe()->name : std::string();
    chat_.push_back(ai::composeUserMessage(text, refineCurrent_ ? activeRecipe() : nullptr));
    chatLog_.push_back({ChatLine::Kind::User, text});
    scrollChat_ = true;
    busyTime_ = 0.0f;

    if (!ai::aiEnabled()) return; // (the Brush Lab is closed then; requestBrush refuses too)
    // A network worker with its own copies: quitting cancels it and waits 2 s at most (ai/HttpWorkers.h).
    auto promise = std::make_shared<std::promise<BrushReply>>();
    pendingBrush_ = promise->get_future();
    httpWorkers_.start([promise, settings = aiSettings_, history = chat_] {
        BrushReply reply;
        reply.suggestion = ai::requestBrush(settings, history, &reply.raw);
        promise->set_value(std::move(reply));
    });
}

void App::pollBrushRequest() {
    if (!pendingBrush_.valid() || pendingBrush_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    BrushReply reply = pendingBrush_.get();
    scrollChat_ = true;
    if (!reply.suggestion.ok) {
        chat_.pop_back(); // keep the model's history to successful turns
        chatLog_.push_back({ChatLine::Kind::Error, reply.suggestion.error});
        return;
    }
    chat_.push_back({ai::ChatMessage::Role::Assistant, reply.raw, reply.suggestion.reply});
    flushBrushEdits();
    reply.suggestion.recipe.name = ai::nameForReply(doc_.brushes, reply.suggestion.recipe.name, refinedFrom_); // (never over the artist's own brush)
    doc_.activeBrush = doc_.addBrush(reply.suggestion.recipe);
    chatLog_.push_back({ChatLine::Kind::Assistant, "[" + reply.suggestion.recipe.name + "]  " + reply.suggestion.reply});
    status_ = "Brush '" + reply.suggestion.recipe.name + "' is ready - try it on the model";
    saveBrushEdits(doc_.activeBrush); // Brush Lab brushes go straight into the library (status says if that fails)
    watchActiveBrush();
}

void App::drawRecipeEditor(BrushRecipe& recipe) {
    ImGui::PushID("recipe"); // its own ID scope: "Front faces only" here and in the brush panel are two items (tpqz.draw, 0.14.5)
    char name[64];
    std::snprintf(name, sizeof name, "%s", recipe.name.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##name", name, sizeof name, ImGuiInputTextFlags_EnterReturnsTrue) && name[0] && recipe.name != name)
        pendingRename_ = name; // brush_rename after the panel: it renames the file and may add a brush
    ImGui::PushItemWidth(-ImGui::CalcTextSize("Pressure curve").x - ImGui::GetStyle().ItemInnerSpacing.x);
    for (const auto& p : recipeParams()) {
        switch (p.kind) {
        case RecipeParam::Kind::Float:
            ImGui::SliderFloat(p.label, recipe.field(p.key), p.min, p.max, "%.2f");
            break;
        case RecipeParam::Kind::Bool:
            ImGui::Checkbox(p.label, &recipe.frontFacesOnly);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", p.help);
            ImGui::Checkbox(tr("Connected only##recipe"), &recipe.connectedOnly); // (falloff options, not recipeParams)
            ImGui::Checkbox(tr("View falloff##recipe"), &recipe.viewFalloff);
            ImGui::Checkbox(tr("Lock plane##recipe"), &recipe.planeLock); // (hard-surface planes, not recipeParams)
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("Keep the plane the stroke starts on for the whole stroke."));
            ImGui::Checkbox(tr("Crisp edge##recipe"), &recipe.crispEdge);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("A hard, clean tip edge and a full plane pull, for hard-surface planes."));
            if (recipe.pinch != 0.0f && recipe.depth < 0.0f && (newerMenuRows() || !recipe.stopAtMeshDepth)) { // (a row after 0.13.14: Classic keeps its old rows unless asked)
                ImGui::Checkbox(tr("Stop at mesh depth##recipe"), &recipe.stopAtMeshDepth);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                    ImGui::SetTooltip("%s", tr("A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on."));
            }
            continue; // (each has its own tooltip)
        case RecipeParam::Kind::Enum: {
            int idx = recipe.enumIndex(p.key);
            if (ImGui::Combo(p.label, &idx, p.options.data(), int(p.options.size()))) recipe.setEnumIndex(p.key, idx);
            break;
        }
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", p.help);
    }
    ImGui::PopItemWidth();
    drawPressureCurveEditor("lab_brush_curve", ImGui::GetContentRegionAvail().x); // this brush's own (Precision.cpp)
    drawPenPressureSwitches("lab_pen"); // (#122, BrushSettingsUi.cpp)
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button(tr("Save .sfbrush..."), ImVec2(half, 0))) saveFileDialog(FileAction::SaveBrush);
    ImGui::SameLine();
    if (ImGui::Button(tr("Install .sfbrush..."), ImVec2(half, 0)))
        sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::LoadBrush)], window_, kBrushFilters, 2,
                               nullptr, false);
    ImGui::PopID();
}

bool App::beginPanel(const char* name, bool* open, float width) {
    // Auto-sized panels grow with their content (an opened section, a long chat):
    // never taller than the screen (they scroll instead), and never off its bottom edge.
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float margin = 6.0f * uiScale_;
    width = std::min(width, std::max(100.0f, vp->WorkSize.x - 2 * margin)); // (a phone: never wider than the screen)
    // Never over the bars below the canvas (the brush shelf, the timeline): the panel ends at the canvas and scrolls.
    const CanvasRect canvas = wholeCanvasRect();
    const float top = std::max(vp->WorkPos.y, vp->Pos.y + canvas.y) + margin; // (nor over the menu and top bars)
    // (a squeezed canvas, a touch window at a big scale: never less than 60% of the screen, or the panel's own controls scroll away)
    const float bottom = std::min(vp->WorkPos.y + vp->WorkSize.y,
                                  std::max(vp->Pos.y + canvas.y + canvas.h, top + 0.6f * vp->WorkSize.y)) - margin;
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, std::max(100.0f, bottom - top)));
    const bool visible = ImGui::Begin(name, open, ImGuiWindowFlags_AlwaysAutoResize);
    const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    const float left = vp->WorkPos.x + margin, right = vp->WorkPos.x + vp->WorkSize.x - margin;
    ImVec2 at = pos;
    if (pos.y + size.y > bottom) at.y = std::max(top, bottom - size.y);
    if (pos.x + size.x > right) at.x = right - size.x; // ...nor off a side (its title bar, close button and controls stay reachable)
    if (at.x < left) at.x = left;
    if (at.x != pos.x || at.y != pos.y) ImGui::SetWindowPos(at);
    return visible;
}

void App::drawAiSettings() {
    using P = ai::AiSettings::Provider;
    // Presets (ai/Providers.h): one click fills the endpoint and a model. A studio's policy may allow only some
    // (core/ManagedPolicy.h ai.providers): the others are greyed with "Managed by your studio".
    const std::string current = ai::providerId(aiSettings_);
    const ai::ProviderPreset* chosen = ai::findProviderPreset(current);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##provider", chosen ? tr(chosen->label) : current.c_str())) {
        for (const ai::ProviderPreset& p : ai::providerPresets()) {
            const bool allowed = policy::aiProviderAllowed(p.id);
            ImGui::BeginDisabled(!allowed);
            if (ImGui::Selectable(tr(p.label), current == p.id)) {
                // Only the brush provider changes; the image-to-3D settings stay.
                aiSettings_ = ai::withPreset(aiSettings_, p.id);
                modelsChecked_ = false;
            }
            ImGui::EndDisabled();
            if (!allowed && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", ui::ManagedByText().c_str());
        }
        ImGui::EndCombo();
    }
    if (!policy::current().aiProviders.empty()) ui::ManagedBadge();
    if (std::string why; !policy::aiProviderAllowed(current, &why)) { // (saved before the policy came)
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.6f, 0.4f, 1));
        ImGui::TextWrapped("%s", tr(policy::current().ai == policy::Lock::Off ? why : std::string("Your studio doesn't allow this provider: pick another")).c_str());
        ImGui::PopStyleColor();
    }
    if (chosen) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", tr(chosen->note));
        ImGui::PopStyleColor();
    }
    auto textField = [](const char* label, std::string& value, ImGuiInputTextFlags flags = 0) {
        char buf[512];
        std::snprintf(buf, sizeof buf, "%s", value.c_str());
        ImGui::SetNextItemWidth(-ImGui::CalcTextSize("Endpoint").x - ImGui::GetStyle().ItemInnerSpacing.x);
        if (ImGui::InputText(label, buf, sizeof buf, flags)) value = buf;
    };
    if (aiSettings_.provider == P::OpenAICompatible) {
        ImGui::BeginDisabled(pendingModels_.valid());
        if (ImGui::Button(pendingModels_.valid() ? tr("Checking...") : tr("Find models"), ImVec2(-1, 0)) &&
            askToSend(ai::brushTarget(aiSettings_), SendPanel::BrushLab, [] {})) {
            auto promise = std::make_shared<std::promise<ModelList>>();
            pendingModels_ = promise->get_future();
            httpWorkers_.start([promise, settings = aiSettings_] {
                ModelList list;
                list.models = ai::listModels(settings, list.error);
                promise->set_value(std::move(list));
            });
        }
        ImGui::EndDisabled();
        if (pendingModels_.valid() && pendingModels_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            localModels_ = pendingModels_.get();
            modelsChecked_ = true;
            if (!localModels_.models.empty() &&
                std::find(localModels_.models.begin(), localModels_.models.end(), aiSettings_.model) ==
                    localModels_.models.end())
                aiSettings_.model = localModels_.models.front();
        }
    }
    if (aiSettings_.provider != P::Free) {
        textField(tr("Endpoint"), aiSettings_.endpoint);
        if (std::string why; !aiSettings_.endpoint.empty() && !policy::aiEndpointAllowed(aiSettings_.endpoint, &why)) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.6f, 0.4f, 1));
            ImGui::TextWrapped("%s", tr(why).c_str());
            ImGui::PopStyleColor();
        }
        if (aiSettings_.provider == P::OpenAICompatible && modelsChecked_ && !localModels_.models.empty()) {
            ImGui::SetNextItemWidth(-ImGui::CalcTextSize("Endpoint").x - ImGui::GetStyle().ItemInnerSpacing.x);
            if (ImGui::BeginCombo(tr("Model"), aiSettings_.model.c_str())) {
                for (const auto& m : localModels_.models)
                    if (ImGui::Selectable(m.c_str(), m == aiSettings_.model)) aiSettings_.model = m;
                ImGui::EndCombo();
            }
        } else {
            textField(tr("Model"), aiSettings_.model);
        }
        if (ai::oidc::usesSignIn(aiSettings_.endpoint)) {
            // The studio gateway takes the studio sign-in instead of a key (ai/Oidc.h).
            ImGui::TextDisabled("%s", tr("Uses your studio sign-in (Preferences > AI > Studio sign-in)"));
        } else {
            textField(tr("API key"), aiSettings_.apiKey, ImGuiInputTextFlags_Password);
            const ai::ProviderPreset* p = ai::findProviderPreset(current);
            const char* env = p && *p->keyEnv ? p->keyEnv : nullptr;
            if (aiSettings_.apiKey.empty()) {
                const char* where = !ai::secrets::cached(ai::secrets::presetAccount(current)).empty()
                                        ? tr("Saved in your system keychain.")
                                    : env && std::getenv(env) ? tr("Using the key from the environment.")
                                                              : nullptr;
                if (where) ImGui::TextDisabled("%s", where);
            }
        }
    }
    if (aiSettings_.provider == P::OpenAICompatible && modelsChecked_) {
        const bool ok = localModels_.error.empty();
        ImGui::PushStyleColor(ImGuiCol_Text, ok ? ImVec4(0.45f, 0.8f, 0.5f, 1) : ImVec4(0.95f, 0.6f, 0.4f, 1));
        if (ok)
            ImGui::TextWrapped(tr(localModels_.models.size() == 1 ? "Connected - %d model installed" : "Connected - %d models installed"),
                               int(localModels_.models.size()));
        else
            ImGui::TextWrapped("%s", localModels_.error.c_str());
        ImGui::PopStyleColor();
    }
    if ((current == "ollama" || current == "lmstudio" || current == "openai-compatible") &&
        ImGui::TreeNode(tr("Run a model on this computer"))) {
        // Steps for the platform we're on; the guide covers the others.
#if defined(_WIN32)
        ImGui::TextWrapped("%s", tr("1. Install Ollama from ollama.com/download, or in PowerShell:\n"
                           "      winget install Ollama.Ollama\n"
                           "2. Download the model (in PowerShell):\n"
                           "      ollama pull qwen3:4b-instruct\n"
                           "3. Ollama runs in the system tray. Pick Ollama above, then Find models."));
#elif defined(__APPLE__)
        ImGui::TextWrapped("%s", tr("1. Install Ollama from ollama.com/download and drag it to Applications.\n"
                           "2. Download the model (in Terminal):\n"
                           "      ollama pull qwen3:4b-instruct\n"
                           "3. Ollama runs in the menu bar. Pick Ollama above, then Find models."));
#else
        ImGui::TextWrapped("%s", tr("1. Install Ollama (or use your package manager, e.g. sudo pacman -S ollama):\n"
                           "      curl -fsSL https://ollama.com/install.sh | sh\n"
                           "2. Start it if needed:\n"
                           "      sudo systemctl enable --now ollama\n"
                           "3. Download the model:\n"
                           "      ollama pull qwen3:4b-instruct\n"
                           "4. Pick Ollama above, then Find models."));
#endif
        ImGui::TextWrapped("%s", tr("The 2.5 GB model needs about 4 GB of free memory and works without a graphics card "
                           "(10-20 s per brush on a laptop CPU, a few seconds with a GPU)."));
        if (ImGui::SmallButton(tr("Full guide: Windows, macOS, Linux, LM Studio")))
            sf::dialogs::openUrl("https://github.com/islandmed/SculptForge/blob/main/docs/local-ai.md");
        ImGui::TreePop();
    }
    if (aiSettings_.provider == P::Anthropic) {
        const char* efforts[] = {tr("low"), tr("medium"), tr("high")};
        int e = aiSettings_.effort == "high" ? 2 : aiSettings_.effort == "medium" ? 1 : 0;
        ImGui::SetNextItemWidth(-ImGui::CalcTextSize("Endpoint").x - ImGui::GetStyle().ItemInnerSpacing.x);
        if (ImGui::Combo(tr("Effort"), &e, efforts, 3)) aiSettings_.effort = efforts[e];
    }
    if (ImGui::Button(tr("Save settings"), ImVec2(-1, 0))) {
        std::string err;
        status_ = aiSettingsPath_.empty() || !aiSettings_.save(aiSettingsPath_, err) ? "Could not save AI settings " + err
                                                                                     : "AI settings saved";
        storeAiKeys();
    }
    ui::PinControl("Save settings");
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (aiSettings_.provider == P::Free)
        ImGui::TextWrapped("%s", tr("Rate limited to a request every few seconds; if it can't be reached, a running "
                                    "Ollama is used instead."));
    else
        ImGui::TextWrapped("%s", tr("Requests go only to the endpoint above. Keys are kept in your system keychain "
                                    "(never in a settings file); leave empty to use the environment (ANTHROPIC_API_KEY, "
                                    "OPENAI_API_KEY). For private, offline use, pick Ollama or LM Studio."));
    ImGui::PopStyleColor();
}

void App::drawBrushLab() {
    const float scale = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // First use: the canvas's top-left corner, clear of the model.
    const CanvasRect canvas = wholeCanvasRect();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + canvas.x + 16 * scale, vp->Pos.y + canvas.y + 16 * scale), ImGuiCond_FirstUseEver);
    if (!beginPanel(tr("Brush Lab"), &showBrushLab_, 420 * scale)) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped("%s", tr("Describe a brush the way you'd describe it to another sculptor."));

    // Conversation: just a hint until there is one, then a box that grows with it and scrolls past ~8 lines.
    if (chatLog_.empty() && !pendingBrush_.valid()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", tr("Try an idea below, or ask for changes to the selected brush, like \"sharper\" or "
                           "\"less buildup\"."));
        ImGui::PopStyleColor();
    } else {
        ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, 150 * scale));
    }
    const bool showChat = !chatLog_.empty() || pendingBrush_.valid();
    if (showChat && ImGui::BeginChild("chat", ImVec2(-1, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
        for (const auto& line : chatLog_) {
            ImVec4 col = line.kind == ChatLine::Kind::User    ? ImVec4(1.0f, 0.70f, 0.45f, 1.0f)
                         : line.kind == ChatLine::Kind::Error ? ImVec4(1.0f, 0.45f, 0.45f, 1.0f)
                                                              : ImVec4(0.85f, 0.88f, 0.95f, 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            ImGui::TextWrapped("%s %s", line.kind == ChatLine::Kind::User ? ">" : " ", line.text.c_str());
            ImGui::PopStyleColor();
        }
        if (pendingBrush_.valid()) {
            busyTime_ += ImGui::GetIO().DeltaTime;
            int dots = int(busyTime_ * 3.0f) % 4;
            ImGui::TextDisabled(tr("  Designing brush%.*s"), dots, "...");
        }
        if (scrollChat_) {
            ImGui::SetScrollHereY(1.0f);
            scrollChat_ = false;
        }
    }
    if (showChat) ImGui::EndChild(); // always paired with BeginChild, whatever it returned

    // Starter ideas
    for (int i = 0; i < int(std::size(kExamplePrompts)); ++i) {
        float w = ImGui::CalcTextSize(kExamplePrompts[i]).x + ImGui::GetStyle().FramePadding.x * 2;
        if (i > 0 && ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w <
                         ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x)
            ImGui::SameLine();
        ImGui::BeginDisabled(pendingBrush_.valid());
        if (ImGui::SmallButton(kExamplePrompts[i])) sendBrushRequest(kExamplePrompts[i]);
        ImGui::EndDisabled();
    }

    // Input
    const char* sendLabel = "Create";
    const char* pasteLabel = "Paste##brushlab.prompt"; // (fingers: SDL's field on the iPad has no system Paste, ui::PasteButton)
    const float pasteW = ui::PasteButtonWidth(pasteLabel);
    ImGui::SetNextItemWidth(-ImGui::CalcTextSize(sendLabel).x - ImGui::GetStyle().FramePadding.x * 2 -
                            ImGui::GetStyle().ItemSpacing.x - (pasteW > 0.0f ? pasteW + ImGui::GetStyle().ItemSpacing.x : 0.0f));
    bool submit = ImGui::InputTextWithHint("##prompt", tr("e.g. bark of an old oak tree"), chatInput_, sizeof chatInput_,
                                           ImGuiInputTextFlags_EnterReturnsTrue);
    if (pasteW > 0.0f) {
        ImGui::SameLine();
        ui::PasteButton(pasteLabel, chatInput_, sizeof chatInput_);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(pendingBrush_.valid());
    submit |= ImGui::Button(sendLabel);
    ImGui::EndDisabled();
    if (submit && chatInput_[0] && !pendingBrush_.valid()) {
        sendBrushRequest(chatInput_);
        chatInput_[0] = '\0';
        ImGui::SetKeyboardFocusHere(-1);
    }
    drawSendNotice(SendPanel::BrushLab);
    ImGui::BeginDisabled(!activeRecipe());
    ImGui::Checkbox(tr("Refine the selected brush"), &refineCurrent_);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Clear chat"))) {
        chat_.clear();
        chatLog_.clear();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Paste brush"))) pasteBrush();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Install a brush someone shared: a brush code (sfbrush1:...) or .sfbrush text on the "
                          "clipboard (Ctrl+V in the viewport)"));

    if (BrushRecipe* recipe = doc_.activeBrush >= 0 ? &doc_.brushes[doc_.activeBrush] : nullptr) {
        if (ImGui::CollapsingHeader(("Recipe: " + recipe->name + "###recipe").c_str())) drawRecipeEditor(*recipe);
    }
    if (ImGui::CollapsingHeader(tr("AI provider"))) drawAiSettings();
    ImGui::End();
    if (!pendingRename_.empty()) {
        runCommand("brush_rename", {{"to", pendingRename_}});
        pendingRename_.clear();
    }
}

// ---------------------------------------------------------------------------
// Image to 3D
// ---------------------------------------------------------------------------

bool App::loadReferenceImage(const std::string& path) {
    Image img;
    std::string err;
    if (!Image::load(path, img, err)) {
        status_ = err;
        return false;
    }
    refImage_ = std::move(img);
    refImagePath_ = path;
    if (textMode_) selectImageTab_ = true; // (Generate 3D shows the picture it now has)
    { // does Generate 3D get a clean subject from this picture? (transparent, or a plain backdrop it can cut out)
        bool cut = false;
        refImage_.withoutPlainBackground(&cut);
        refImageBusyBackground_ = !cut && refImage_.transparentFraction() < 0.10f;
    }
    if (!refTexture_) gl::GenTextures(1, &refTexture_);
    gl::BindTexture(GL_TEXTURE_2D, refTexture_);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), refImage_.width, refImage_.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                   refImage_.rgba.data());
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    status_ = "Loaded image " + std::to_string(refImage_.width) + "x" + std::to_string(refImage_.height);
    return true;
}

void App::projectImageFromView() {
    if (refImage_.empty() || !modelMayChange(true)) return;
    if (!doc_.mesh.layerTakesOffsets(doc_.activeLayer)) {
        status_ = kProjectLayerOff;
        return;
    }
    const CanvasRect view = canvasRect();
    const AABB b = doc_.mesh.bounds();
    ProjectOptions o;
    o.depth = projectDepth_ * glm::length(b.extent());
    o.invert = projectInvert_;
    Mesh m = doc_.mesh;
    size_t n = projectImage(m, doc_.activeLayer, refImage_, partCamera().projection() * partCamera().view(),
                            view.w / std::max(view.h, 1.0f), partCamera().position(), o);
    if (n == 0) {
        status_ = "The image didn't land on the model - aim the view at it first";
        return;
    }
    doc_.replaceMeshUndoable(std::move(m), "Project Image");
    clearLods();
    status_ = "Stamped image onto " + std::to_string(n) + " vertices (Ctrl+Z to undo)";
    updateTitle();
}

void App::showHunyuanNoticeOnce() {
    if (aiSettings_.hunyuanNoticeShown) return;
    aiSettings_.hunyuanNoticeShown = true;
    openHunyuanNotice_ = true;
    if (aiSettingsPath_.empty()) return;
    // Only the flag: keys typed into the panel are saved when the user presses Save settings.
    ai::AiSettings saved = ai::AiSettings::load(aiSettingsPath_);
    saved.hunyuanNoticeShown = true;
    std::string err;
    saved.save(aiSettingsPath_, err);
}

void App::storeAiKeys() {
    // Into the keychain on a worker (an unlock prompt never holds up a frame); ai.json never has them.
    std::thread([settings = aiSettings_] {
        if (!ai::secrets::storeKeys(settings))
            SDL_Log("AI keys: no keychain on this computer, so they last until SculptForge quits (or set them in the environment)");
    }).detach();
}

void App::drawAiPrefsSection() {
    // The same field as Generate 3D's (one buffer): it applies on paste or Enter and says when the token is saved.
    ImGui::SetNextItemWidth(-ImGui::CalcTextSize(tr("Hugging Face token")).x - ImGui::GetStyle().ItemInnerSpacing.x);
    drawGenerateKey(tr("Hugging Face token"), hfToken_, sizeof hfToken_, aiSettings_.hfToken, ai::secrets::kHuggingFace,
                    aiSettings_.resolvedHfToken(), "HF_TOKEN", "https://huggingface.co/settings/tokens", true);
    ui::HelpText("Hugging Face token", nullptr,
                 "Free at huggingface.co/settings/tokens (read access). Raises the free daily allowance in "
                 "Generate 3D, and TRELLIS.2 needs it. Empty = the HF_TOKEN environment variable.",
                 "Preferences > AI");
}

std::string App::comfyDefaultWorkflow(bool text) {
    if (!comfyWorkflowsScanned_) {
        comfyWorkflows_ = ai::comfy::bundledWorkflows();
        comfyWorkflowsScanned_ = true;
    }
    for (const auto& w : comfyWorkflows_)
        if (w.kind == (text ? "text" : "image")) return w.path;
    return {};
}

void App::setComfyWorkflow(const std::string& path, bool text) {
    (text ? aiSettings_.comfyTextWorkflow : aiSettings_.comfyImageWorkflow) = path;
    comfyWorkflowError_.clear();
    Json workflow;
    if (!ai::comfy::loadWorkflow(path, workflow, comfyWorkflowError_)) return;
    const std::string kind = ai::comfy::workflowKind(workflow);
    if (!text && kind != "image")
        comfyWorkflowError_ = "This workflow has no Load Image node, so it can't take the picture - is it a text-to-3D workflow?";
    else if (text && kind == "image")
        comfyWorkflowError_ = "This workflow starts from a picture - use it from the From image tab";
}

void App::drawComfyUi() {
    auto hint = [](const char* text) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    };
    hint(tr("Runs a workflow on your own ComfyUI - this computer or a studio GPU server - with whatever models it has "
         "(Hunyuan3D, TRELLIS and more). Nothing goes anywhere else."));
    ImGui::InputText(tr("Server"), comfyUrl_, sizeof comfyUrl_);
    ImGui::BeginDisabled(pendingComfyCheck_.valid());
    if (ImGui::Button(tr(pendingComfyCheck_.valid() ? "Connecting..." : "Test connection"), ImVec2(-1, 0)) &&
        askToSend(ai::comfyTarget(comfyUrl_), SendPanel::Generate3D, [] {})) {
        auto promise = std::make_shared<std::promise<ComfyCheck>>();
        pendingComfyCheck_ = promise->get_future();
        httpWorkers_.start([promise, url = std::string(comfyUrl_)] {
            ComfyCheck check;
            ai::comfy::ServerInfo info;
            check.ok = ai::comfy::checkServer(url, info, check.message);
            if (check.ok) check.message = "Connected: " + info.summary();
            promise->set_value(std::move(check));
        });
    }
    ImGui::EndDisabled();
    if (pendingComfyCheck_.valid() && pendingComfyCheck_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        comfyCheck_ = pendingComfyCheck_.get();
        comfyChecked_ = true;
    }
    if (comfyChecked_) {
        ImGui::PushStyleColor(ImGuiCol_Text, comfyCheck_.ok ? ImVec4(0.45f, 0.8f, 0.5f, 1) : ImVec4(0.95f, 0.6f, 0.4f, 1));
        ImGui::TextWrapped("%s", comfyCheck_.message.c_str());
        ImGui::PopStyleColor();
    }

    // Workflow: a bundled one, or any API-format file.
    const std::string& chosen = textMode_ ? aiSettings_.comfyTextWorkflow : aiSettings_.comfyImageWorkflow;
    const std::string current = chosen.empty() ? comfyDefaultWorkflow(textMode_) : chosen;
    std::string preview = "Choose a workflow file...";
    if (!current.empty()) {
        const auto name = std::filesystem::path(std::u8string(current.begin(), current.end())).stem().u8string();
        preview.assign(name.begin(), name.end());
    }
    auto browse = [this] {
        comfyPickingText_ = textMode_;
        sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::ComfyWorkflow)], window_, kWorkflowFilters, 2,
                               nullptr, false);
    };
    if (ImGui::BeginCombo(tr("Workflow"), preview.c_str())) {
        for (const auto& w : comfyWorkflows_) {
            if (w.kind != (textMode_ ? "text" : "image")) continue;
            if (ImGui::Selectable((w.name + " (bundled)").c_str(), current == w.path)) setComfyWorkflow(w.path, textMode_);
        }
        if (ImGui::Selectable(tr("Other file (API format)..."))) browse();
        ImGui::EndCombo();
    }
    if (!comfyWorkflowError_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.6f, 0.4f, 1));
        ImGui::TextWrapped("%s", comfyWorkflowError_.c_str());
        ImGui::PopStyleColor();
    }
    if (!textMode_) { // the picture keeps its proportions; this is the longer side it is sent at
        int& side = aiSettings_.comfyMaxImageSide;
        char shown[16];
        std::snprintf(shown, sizeof shown, "%d px", side);
        if (ImGui::BeginCombo(tr("Image size"), shown)) {
            for (const int option : {1024, 1536, 2048}) {
                std::snprintf(shown, sizeof shown, "%d px", option);
                if (ImGui::Selectable(shown, side == option)) side = option;
            }
            ImGui::EndCombo();
        }
    }
    hint(tr(textMode_ ? "In ComfyUI use Workflow > Export (API). The node titled sf_prompt gets the description; the "
                     "first mesh it saves is imported. See docs/comfyui.md."
                   : "In ComfyUI use Workflow > Export (API). The Load Image node (title it sf_image) gets the picture; "
                     "the first mesh it saves is imported. See docs/comfyui.md."));
}

namespace {
// "TRELLIS.2 (Microsoft) - detailed, needs a key" -> {"TRELLIS.2 (Microsoft)", "Detailed, needs a key"}: a combo shows the
// model's name whole, the rest goes on a line under it (a narrow panel cut the label mid-word).
std::pair<std::string, std::string> splitModelLabel(const std::string& label) {
    size_t dash = label.find(" - "), skip = 3;
    if (const size_t colon = label.find(": "); colon != std::string::npos && colon < dash) dash = colon, skip = 2; // (es: "...: gratis")
    if (dash == std::string::npos) return {label, {}};
    std::string detail = label.substr(dash + skip);
    if (!detail.empty() && detail[0] >= 'a' && detail[0] <= 'z') detail[0] = char(detail[0] - 'a' + 'A');
    return {label.substr(0, dash), detail};
}
} // namespace

void App::drawImageTo3D() {
    const float scale = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const CanvasRect canvas = wholeCanvasRect(); // first use: the canvas's top-right corner
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + canvas.x + canvas.w - 306 * scale, vp->Pos.y + canvas.y + 16 * scale),
                            ImGuiCond_FirstUseEver);
    if (!beginPanel(tr("Generate 3D"), &showImageTo3D_, 290 * scale)) {
        ImGui::End();
        return;
    }
    auto hint = [](const char* text) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    };
    auto hunyuanLine = [&hint] { // one line; the whole licence note on hover (and once in a pop-up before the first run)
        hint(tr("Hunyuan3D licence: not for use in the EU, UK or South Korea."));
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", tr(ai::kHunyuanLicenceNote));
    };
    // The panel's fields are the settings: what is chosen applies at once, and is saved as it changes (keys into the
    // keychain, the rest into ai.json). There is no separate Save step.
    aiSettings_.falModel = falModel_;
    aiSettings_.generatorCommand = generatorCommand_;
    aiSettings_.comfyUrl = comfyUrl_;
    bool changed = false;

    // 1. What to start from: a picture (dropped anywhere on the window, or chosen) or a description.
    if (ImGui::BeginTabBar("##source")) {
        const bool wasText = textMode_;
        const bool selectImage = std::exchange(selectImageTab_, false); // (an image was dropped while From text showed)
        if (ImGui::BeginTabItem(tr("From image"), nullptr, selectImage ? ImGuiTabItemFlags_SetSelected : 0)) {
            textMode_ = false;
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("From text"))) {
            textMode_ = !selectImage;
            ImGui::EndTabItem();
        }
        if (textMode_ != wasText) comfyWorkflowError_.clear(); // it was about the other tab's workflow
        ImGui::EndTabBar();
    }
    auto chooseImage = [this] {
        sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::OpenImage)], window_, kImageFilters, 2, nullptr, false);
    };
    if (textMode_) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextMultiline("##textprompt", textPrompt_, sizeof textPrompt_, ImVec2(-1, ImGui::GetTextLineHeight() * 3.5f));
        ui::PasteButton("Paste##generate.prompt", textPrompt_, sizeof textPrompt_, true); // (fingers only: ui::PasteButton)
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", tr("Describe one object: \"a stylised dragon head with curled horns\", \"a cartoon fox sitting\"."));
        ImGui::PopStyleColor();
    } else if (refImage_.empty()) {
        // The drop zone: a big target that says both ways in (drop onto it or anywhere on the window; click to choose).
        const ImVec2 size(ImGui::GetContentRegionAvail().x, 72 * scale);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##dropzone", size)) chooseImage();
        ui::PinControl("Choose image...");
        const bool hot = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 edge = ImGui::GetColorU32(hot ? ImGuiCol_CheckMark : ImGuiCol_Border);
        dl->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), ImGui::GetColorU32(hot ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg),
                          6 * scale);
        dl->AddRect(at, ImVec2(at.x + size.x, at.y + size.y), edge, 6 * scale, 0, 1.5f * scale);
        const char* line1 = tr("Drop an image here");
        const char* line2 = tr("or click to choose a file");
        const float lh = ImGui::GetTextLineHeight();
        const ImVec2 s1 = ImGui::CalcTextSize(line1), s2 = ImGui::CalcTextSize(line2);
        const float top = at.y + (size.y - 2 * lh - 4 * scale) * 0.5f;
        dl->AddText(ImVec2(at.x + (size.x - s1.x) * 0.5f, top), ImGui::GetColorU32(ImGuiCol_Text), line1);
        dl->AddText(ImVec2(at.x + (size.x - s2.x) * 0.5f, top + lh + 4 * scale), ImGui::GetColorU32(ImGuiCol_TextDisabled), line2);
        if (hot) ImGui::SetTooltip("%s", tr("A sketch, concept, photo or render: one object on a plain background works best."));
    } else {
        const float thumbW = ImGui::GetContentRegionAvail().x;
        const float thumbH = std::min({thumbW / refImage_.aspect(), 140.0f * scale, vp->WorkSize.y * 0.18f}); // (a phone: room for the rest)
        const float drawW = thumbH * refImage_.aspect();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (thumbW - drawW) * 0.5f);
        ImGui::Image(ImTextureID(uintptr_t(refTexture_)), ImVec2(drawW, thumbH));
        auto fileName = std::filesystem::path(std::u8string(refImagePath_.begin(), refImagePath_.end())).filename().u8string();
        ImGui::TextDisabled("%s  (%dx%d)", std::string(fileName.begin(), fileName.end()).c_str(), refImage_.width,
                            refImage_.height);
        if (ImGui::SmallButton(tr("Change image..."))) chooseImage();
        ui::PinControl("Choose image...");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", tr("Or drop another image onto the window"));
        if (refImageBusyBackground_) { // (before anything is sent)
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.75f, 0.45f, 1.0f));
            ImGui::TextWrapped("%s", tr("Best results: a single object on a plain or transparent background."));
            ImGui::PopStyleColor();
        }
    }
    ImGui::Spacing();

    // The label column fits this language's longest label ("ID del modelo", "Token de HF"), at most 40% of the panel.
    float labelW = 0;
    for (const char* l : {"Service", "Resolution", "Candidates", "Model", "Model id", "HF token", "API key", "Tier", "Thickness", "Detail"})
        labelW = std::max(labelW, ImGui::CalcTextSize(tr(l)).x);
    labelW = std::min(labelW, ImGui::GetContentRegionAvail().x * 0.4f) + ImGui::GetStyle().ItemInnerSpacing.x;

    // 2. Where it runs: the service, its model, its key.
    const char* services[] = {tr("Hugging Face - free models"), tr("fal.ai - paid, your key"), tr("Meshy - paid, your key"),
                              tr("Hyper3D Rodin (direct) - paid, your key"), tr("Tripo (direct) - paid, your key"),
                              tr("ComfyUI - your server"),
                              tr("My generator command"), tr("Offline blockout (inflate silhouette)")};
    static const char* serviceIds[] = {"huggingface", "fal", "meshy", "hyper3d", "tripo", "comfyui", "command", "inflate"};
    constexpr int kServices = int(std::size(serviceIds));
    int service = 0;
    for (int i = 0; i < kServices; ++i)
        if (aiSettings_.generatorService == serviceIds[i]) service = i;
    ImGui::PushItemWidth(-labelW);
    // The list says "fal.ai - paid, your key"; the closed combo only the service's name (the line above Generate says the rest).
    if (ImGui::BeginCombo("##service", splitModelLabel(services[service]).first.c_str())) {
        for (int i = 0; i < kServices; ++i)
            if (ImGui::Selectable(services[i], i == service) && i != service) {
                aiSettings_.generatorService = serviceIds[i];
                service = i;
                changed = true;
            }
        ImGui::EndCombo();
    }
    ui::PinControl("Image to 3D service");
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::TextUnformatted(tr("Service")); // (beside it, as the other fields' labels; the id stays ##service)
    const std::string serviceId = serviceIds[service];
    if (std::string why; serviceId != "inflate" && !policy::aiProviderAllowed(serviceId, &why)) { // (studio policy)
        ui::ManagedBadge();
        hint(why.c_str());
    }
    if (serviceId == "huggingface") {
        const auto& presets = ai::hfPresets();
        const char* preview = tr(presets[0].label);
        for (const auto& p : presets)
            if (aiSettings_.hfModel == p.id) preview = tr(p.label);
        const auto [name, detail] = splitModelLabel(preview); // the combo shows the name; what it costs goes under it
        if (ImGui::BeginCombo(tr("Model"), name.c_str())) {
            for (const auto& p : presets) {
                // A Space the feed reports switched off is greyed with the reason, not offered to hang on.
                const ai::health::Entry hs = ai::health::of(p.id);
                const bool off = hs.state == ai::health::State::Off;
                std::string label = tr(p.label);
                if (hs.state != ai::health::State::Up)
                    label += std::string("  (") + tr(ai::health::label(hs.state)) + (hs.note.empty() ? "" : ": " + hs.note) + ")";
                if (off) ImGui::BeginDisabled();
                if (ImGui::Selectable((label + "##" + p.id).c_str(), aiSettings_.hfModel == p.id)) {
                    aiSettings_.hfModel = p.id;
                    aiSettings_.hfModelChosen = true;
                    changed = true;
                }
                if (off) ImGui::EndDisabled();
            }
            ImGui::EndCombo();
        }
        if (!detail.empty()) hint(detail.c_str());
        const bool hasToken = hfToken_[0] || !aiSettings_.resolvedHfToken().empty(); // field, keychain or HF_TOKEN
        if (std::string note; ai::resolveHfPreset(aiSettings_, textMode_, &note).id != aiSettings_.hfModel && !note.empty() &&
                              ai::health::of(aiSettings_.hfModel).state == ai::health::State::Off)
            hint(note.c_str()); // (the chosen Space is switched off: this one runs instead)
        if (ai::hunyuanModel(ai::resolveHfPreset(aiSettings_, textMode_).id)) hunyuanLine();
        if (aiSettings_.hfModel == "trellis-2" && !hasToken)
            hint(tr("TRELLIS.2 needs a Hugging Face PRO token; without one it stops and asks you to pick another model."));
        drawGenerateKey(tr("HF token"), hfToken_, sizeof hfToken_, aiSettings_.hfToken, ai::secrets::kHuggingFace,
                        aiSettings_.resolvedHfToken(), "HF_TOKEN", "https://huggingface.co/settings/tokens", true);
    } else if (serviceId == "fal") {
        const auto& models = ai::falModels();
        const char* preview = falModel_;
        for (const auto& m : models)
            if (std::string(falModel_) == m.id) preview = tr(m.label);
        const auto [name, detail] = splitModelLabel(preview);
        if (ImGui::BeginCombo(tr("Model"), name.c_str())) {
            for (const auto& m : models)
                if (ImGui::Selectable(tr(m.label), std::string(falModel_) == m.id)) {
                    std::snprintf(falModel_, sizeof falModel_, "%s", m.id);
                    aiSettings_.falModel = falModel_;
                    changed = true;
                }
            ImGui::EndCombo();
        }
        if (!detail.empty()) hint(detail.c_str());
        if (textMode_ && !ai::rodinModel(falModel_)) hint(tr("From text, Hunyuan3D 3.1 Rapid runs. Choose a Rodin model to use Rodin for text."));
        if (ai::hunyuanModel(textMode_ ? ai::falTextModel(falModel_) : std::string(falModel_)))
            hunyuanLine();
        drawGenerateKey(tr("API key"), falKey_, sizeof falKey_, aiSettings_.falKey, ai::secrets::kFal, aiSettings_.resolvedFalKey(),
                        "FAL_KEY", "https://fal.ai/dashboard/keys");
    } else if (serviceId == "meshy") {
        drawGenerateKey(tr("API key"), meshyKey_, sizeof meshyKey_, aiSettings_.meshyKey, ai::secrets::kMeshy,
                        aiSettings_.resolvedMeshyKey(), "MESHY_API_KEY", "https://www.meshy.ai/settings/api");
    } else if (serviceId == "hyper3d") {
        const auto& tiers = ai::hyper3d::tiers();
        const std::string tier = ai::hyper3d::resolvedTier(aiSettings_.hyper3dTier);
        const char* preview = tr(tiers[0].label);
        for (const auto& t : tiers)
            if (tier == t.id) preview = tr(t.label);
        if (ImGui::BeginCombo(tr("Tier"), preview)) {
            for (const auto& t : tiers)
                if (ImGui::Selectable(tr(t.label), tier == t.id)) {
                    aiSettings_.hyper3dTier = t.id;
                    changed = true;
                }
            ImGui::EndCombo();
        }
        drawGenerateKey(tr("API key##hyper3d"), hyper3dKey_, sizeof hyper3dKey_, aiSettings_.hyper3dKey, ai::secrets::kHyper3d,
                        aiSettings_.resolvedHyper3dKey(), nullptr, "https://hyper3d.ai/api-dashboard");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("%s", tr("Basic API access covers Extreme Low and Low (a Creator plan or higher)."));
    } else if (serviceId == "tripo") {
        const auto& models = ai::tripo::models();
        const std::string model = ai::tripo::resolvedModel(aiSettings_.tripoModel);
        const char* preview = tr(models[0].label);
        for (const auto& m : models)
            if (model == m.id) preview = tr(m.label);
        if (ImGui::BeginCombo(tr("Model"), preview)) {
            for (const auto& m : models)
                if (ImGui::Selectable(tr(m.label), model == m.id)) {
                    aiSettings_.tripoModel = m.id;
                    changed = true;
                }
            ImGui::EndCombo();
        }
        drawGenerateKey(tr("API key##tripo"), tripoKey_, sizeof tripoKey_, aiSettings_.tripoKey, ai::secrets::kTripo,
                        aiSettings_.resolvedTripoKey(), nullptr, ai::tripo::kKeyUrl);
    } else if (serviceId == "comfyui") {
        ImGui::PopItemWidth();
        drawComfyUi();
        ImGui::PushItemWidth(-labelW);
    } else if (serviceId == "command") {
        hint(tr("Any local model or script: {input} = image, {output} = .glb/.obj to write. See docs/generators.md."));
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextMultiline("##generator", generatorCommand_, sizeof generatorCommand_,
                                  ImVec2(-1, ImGui::GetTextLineHeight() * 4));
        changed |= ImGui::IsItemDeactivatedAfterEdit();
    } else {
        hint(tr("Offline and instant, but only a puffy blockout of the outline - not a real reconstruction."));
    }
    ImGui::PopItemWidth();
    if (changed) saveGenerateSettings();

    // 3. Generate: one line on where it goes and what it costs, then the button (the first time per service it asks once).
    ImGui::Spacing();
    const ai::SendTarget target = ai::generateTarget(aiSettings_, textMode_);
    const bool keyMissing = ai::generateKeyMissing(aiSettings_);
    const int count = candidateCountForService();
    if (keyMissing) {
        char line[200];
        std::snprintf(line, sizeof line, tr("Paste your %s key above to generate."), target.label.c_str());
        hint(line);
    } else if (serviceId != "inflate" && serviceId != "command") {
        std::string line;
        if (target.local) line = tr("Runs on this computer: nothing is sent.");
        else {
            char buf[320];
            if (!target.price.empty())
                std::snprintf(buf, sizeof buf, tr("Sends to %s: %s a generation (list price) on your %s key."), target.host.c_str(),
                              target.price.c_str(), target.label.c_str());
            else std::snprintf(buf, sizeof buf, tr("Sends to %s. %s."), target.host.c_str(), sendPayerText(target).c_str());
            line = buf;
            if (count > 1 && !target.price.empty()) {
                std::snprintf(buf, sizeof buf, tr(" %d candidates: %d generations."), count, count);
                line += buf;
            }
            if (!ai::sendAllowed(aiSettings_, target)) line += std::string(" ") + tr("Asks once before the first send.");
        }
        hint(line.c_str());
    }
    const bool haveInput = textMode_ ? textPrompt_[0] != '\0' : !refImagePath_.empty();
    if (pendingGenerator_.valid() || pendingBase_.valid()) {
        generatorTime_ += ImGui::GetIO().DeltaTime;
        int pct = generatorProgress_ ? generatorProgress_->percent.load() : -1;
        std::string text = generatorProgress_ ? generatorProgress_->status() : "Working...";
        if (pendingGenerator_.valid() && candidateProgress_.size() > 1) { // the first one still running speaks for all
            const int n = int(candidateProgress_.size()), done = candidatesDone_ ? candidatesDone_->load() : 0;
            for (int i = 0; i < n; ++i)
                if (const std::string st = candidateProgress_[size_t(i)]->status(); st != "Ready" && st != "Failed") {
                    char line[256];
                    std::snprintf(line, sizeof line, tr("%d of %d ready - %s"), done, n, tr(st.c_str()));
                    text = line;
                    break;
                }
            pct = -1;
        }
        ImGui::ProgressBar(pct >= 0 ? float(pct) / 100.0f : -1.0f * float(ImGui::GetTime()), ImVec2(-1, 0),
                           pendingGenerator_.valid() && candidateProgress_.size() > 1 ? text.c_str() : tr(text.c_str()));
        char elapsed[96];
        std::snprintf(elapsed, sizeof elapsed, "%d:%02d", int(generatorTime_) / 60, int(generatorTime_) % 60);
        if (pendingGenerator_.valid() && !target.price.empty()) {
            char cost[200];
            std::snprintf(cost, sizeof cost, tr("%s elapsed. %s a generation on your %s key."), elapsed, target.price.c_str(),
                          target.label.c_str());
            hint(cost);
        } else {
            char line[96];
            std::snprintf(line, sizeof line, tr("%s elapsed."), elapsed);
            hint(line);
        }
        if (ImGui::Button(tr("Cancel"), ImVec2(-1, 0))) {
            if (generatorProgress_) generatorProgress_->cancel = true;
            for (const auto& p : candidateProgress_) p->cancel = true;
        }
    } else if (const std::string offReason = hfOffReason(); !offReason.empty()) {
        ImGui::BeginDisabled();
        ImGui::Button(tr("Generate 3D model"), ImVec2(-1, 0));
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", offReason.c_str());
        hint(offReason.c_str());
        hint(tr("Choose another model, or a paid service from the Recommended list."));
    } else if (const std::string offKey = textOffKey(); !offKey.empty() && textOffPresets_.count(offKey)) {
        ImGui::BeginDisabled();
        ImGui::Button(tr("Generate 3D model"), ImVec2(-1, 0));
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", tr("Switched off by the Space's owner, use Image to 3D"));
        if (ImGui::SmallButton(tr("Try again"))) {
            textOffPresets_.erase(offKey);
            generatorError_.clear();
        }
    } else {
        ImGui::BeginDisabled(!haveInput);
        if (ui::AccentButton(tr("Generate 3D model"), ImVec2(-1, 0))) startGenerator();
        ImGui::EndDisabled();
        if (!haveInput && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", tr(textMode_ ? "Describe the model first" : "Drop or choose an image first"));
    }
    if (!generatorError_.empty() && !pendingGenerator_.valid()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.40f, 1.0f));
        ImGui::TextWrapped("%s", generatorError_.c_str());
        ImGui::PopStyleColor();
    }
    drawSendNotice(SendPanel::Generate3D);
    if (openHunyuanNotice_) {
        ImGui::OpenPopup("###hunyuan.licence");
        openHunyuanNotice_ = false;
    }
    ImGui::SetNextWindowSize(ImVec2(320 * scale, 0));
    ui::PushRole(theme::Role::Warning);
    const bool licenceOpen = ImGui::BeginPopupModal(tr("Hunyuan3D licence###hunyuan.licence"), nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopRole();
    if (licenceOpen) {
        ui::RoleStrip(theme::Role::Warning);
        ImGui::TextWrapped("%s", tr(ai::kHunyuanLicenceNote));
        if (ImGui::Button(tr("OK"), ImVec2(-1, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    drawGeneratedCandidates(); // PanelGenerate3D.cpp
    if (serviceId != "inflate") drawSculptingBase();

    // 4. Folded until wanted: the knobs a first run doesn't need, and the list of models with their prices.
    ImGui::Spacing();
    if (serviceId != "inflate" && ImGui::TreeNodeEx(tr("Options##generate"), 0)) {
        ImGui::PushItemWidth(-labelW);
        if (serviceId == "fal") {
            ImGui::InputText(tr("Model id"), falModel_, sizeof falModel_);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                aiSettings_.falModel = falModel_;
                saveGenerateSettings();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("Any fal.ai image-to-3D model id, for a model the list doesn't have."));
        }
        // Candidates: several shapes side by side to pick from. Billed services start at one (each is a generation
        // on the user's key); the free and local ones at three.
        const bool paid = serviceId == "fal" || serviceId == "meshy" || serviceId == "hyper3d" || serviceId == "tripo";
        int& n = paid ? paidCandidateCount_ : candidateCount_;
        ImGui::SliderInt(tr("Candidates"), &n, 1, 3);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("How many shapes to make at once, shown side by side so you can pick the strongest "
                                       "form before you spend time sculpting it."));
        if (n > 1 && paid) {
            char billed[160];
            std::snprintf(billed, sizeof billed, tr("Each candidate is one generation on your key: %d are billed."), n);
            hint(billed);
        }
        ImGui::PopItemWidth();
        ImGui::Checkbox(tr("Remove flat background"), &removeBackground_);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Drops the flat plane a picture's background often becomes (a wall behind or ground under "
                              "the subject) before the model lands. A relief or coin on its own is kept. Undo brings "
                              "a removed plane back."));
        drawResultOptions(); // PanelGenerate3D.cpp
        ImGui::TreePop();
    }
    drawRecommendedModels(); // PanelGenerate3D.cpp

    if (textMode_ || refImage_.empty()) {
        ImGui::End();
        return;
    }
    ImGui::SeparatorText(tr("Quick shapes (offline)"));
    if (ImGui::TreeNode(tr("Silhouette blockout"))) {
        hint(tr("Inflates the outline into a rounded blob - good for simple shapes, not characters."));
        ImGui::PushItemWidth(-labelW);
        ImGui::SliderFloat(tr("Thickness"), &inflateThickness_, 0.2f, 2.0f, "%.2f");
        ImGui::SliderInt(tr("Detail##inflate"), &inflateDetail_, 64, 384);
        ImGui::PopItemWidth();
        if (ImGui::Button(tr("Inflate"), ImVec2(-1, 0)))
            runCommand("image_inflate", {{"path", refImagePath_},
                                         {"thickness", double(inflateThickness_)},
                                         {"resolution", double(inflateDetail_)},
                                         {"subdivisions", 2.0}});
        ImGui::TreePop();
    }
    if (ImGui::TreeNode(tr("Relief"))) {
        hint(tr("Light areas rise: logos, coins, emblems, height maps, texture photos."));
        ImGui::PushItemWidth(-labelW);
        ImGui::SliderFloat(tr("Depth##relief"), &reliefDepth_, 0.01f, 0.5f, "%.2f");
        ImGui::SliderInt(tr("Detail##relief"), &reliefDetail_, 64, 1024);
        ImGui::PopItemWidth();
        ImGui::Checkbox(tr("Dark is high##relief"), &reliefInvert_);
        if (ImGui::Button(tr("Make relief"), ImVec2(-1, 0)))
            runCommand("image_relief", {{"path", refImagePath_},
                                        {"depth", double(reliefDepth_)},
                                        {"resolution", double(reliefDetail_)},
                                        {"invert", reliefInvert_}});
        ImGui::TreePop();
    }
    if (ImGui::TreeNode(tr("Stamp onto model"))) {
        hint(tr("Projects the image onto the model from the current view as surface detail (uses the active layer)."));
        ImGui::PushItemWidth(-labelW);
        ImGui::SliderFloat(tr("Depth##project"), &projectDepth_, 0.001f, 0.1f, "%.3f", ImGuiSliderFlags_Logarithmic);
        ImGui::PopItemWidth();
        ImGui::Checkbox(tr("Dark is high##project"), &projectInvert_);
        if (ImGui::Button(tr("Stamp from this view"), ImVec2(-1, 0))) projectImageFromView();
        ImGui::TreePop();
    }
    ImGui::End();
}

// The Splats palette (it comes into the right tray by itself when splats arrive, see drawShell).
void App::drawPalette_Splats() {
    if (doc_.splats.empty()) {
        drawSplatTrainSection(); // train one from a phone capture (PanelSplatTrain.cpp)
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", tr("Open or drop a .ply capture (Polycam, Luma, Postshot, Scaniverse...) to sculpt against it."));
        ImGui::PopStyleColor();
        if (ImGui::Button(tr("Sculpt to splats"), ImVec2(-1, 0))) runCommand("mesh_to_splats");
        ui::PinControl("Sculpt to splats");
        if (ImGui::Button(tr("Try a test head##splats"), ImVec2(-1, 0))) runCommand("splat_test_capture", {{"kind", std::string("head")}});
        ui::HelpText("Try a test head", nullptr,
                     "Load a built-in test capture (a stylised head as Gaussian splats, with a few floaters) to try Make "
                     "sculptable without a scan of your own. splat_test_capture kind=object loads a mug instead.",
                     "Splats");
        return;
    }
    ImGui::Text(tr("%zu splats (SH %d)"), doc_.splats.size(), doc_.splats.shDegree);
    ImGui::Checkbox(tr("Show##splats"), &renderSettings_.showSplats);
    ImGui::SameLine();
    ImGui::Checkbox(tr("Show mesh"), &renderSettings_.showMesh);
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##splatopacity", &renderSettings_.splatOpacity, 0.05f, 1.0f, tr("opacity %.2f"));
    const float third = (ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    if (ImGui::Button(tr("Flip"), ImVec2(third, 0))) runCommand("splat_transform", {{"rotate_x", 180.0}});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Turn upside down (most captures are)"));
    ImGui::SameLine();
    if (ImGui::Button(tr("Turn 90"), ImVec2(third, 0))) runCommand("splat_transform", {{"rotate_y", 90.0}});
    ImGui::SameLine();
    if (ImGui::Button(tr("Fit"), ImVec2(third, 0))) runCommand("splat_transform", {{"fit", true}});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Centre and scale to the sculpt"));
    if (ImGui::Button(tr("Clean floaters"), ImVec2(-1, 0))) runCommand("splat_clean", {{"min_opacity", 0.1}, {"keep", 0.97}});
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button(tr("Save splats..."), ImVec2(half, 0))) saveFileDialog(FileAction::SaveSplats);
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear##splats"), ImVec2(half, 0))) runCommand("splat_clear");
    drawSplatTrainSection();
    drawSculptableSection(); // Make sculptable (PanelSculptable.cpp)
}

// The surface as the picture under the strokes being laid was drawn, without them: as the mesh had it while the pen was down. Its depths are written at the press and
// never after, so the thread that lays the strokes is not in the way, and it costs no ray. `at`: the place under (x, y). Empty: no such picture of this view, or
// nothing there.
SurfaceUnder App::shownSurface(float x, float y, glm::vec3& at) const {
    const PictureStroke* const p = picture_ ? picture_.get() : !pictureStrokes_.empty() ? pictureStrokes_.back().get() : pictureRest_.get();
    if (!p || !screenFirstSameView() || !doc_.activePartInfo().visible) return {};
    const ScreenSculpt& pic = p->pic;
    const CanvasRect c = canvasRect();
    const int h = int(pic.height()), w = h > 0 ? int(pic.start().size() / size_t(h)) : 0;
    if (w <= 0 || !(c.h > 0.0f)) return {};
    const auto place = [&pic, c, w, h](float px, float py, bool middle, glm::vec3& on) { // (middle: of the pixel, where its depth was taken)
        const float scale = float(h) / c.h, u = (px - c.x) * scale, v = (c.h - (py - c.y)) * scale;
        if (!(u >= 0.0f && v >= 0.0f && u < float(w) && v < float(h))) return false;
        const float z = pic.start()[size_t(int(v)) * size_t(w) + size_t(int(u))];
        if (!(z > ScreenSculpt::kBackground)) return false;
        on = middle ? pic.place(std::floor(u) + 0.5f, std::floor(v) + 0.5f, z) : pic.place(u, v, z);
        return true;
    };
    if (!place(x, y, false, at)) return {};
    // Along `axis`, as the mesh is asked: the pixel over `q` shows a place beside that line where the surface leans from the view, so from there to the line and again.
    return [this, place](const glm::vec3& q, const glm::vec3& axis, float reach, glm::vec3& on) {
        glm::vec3 seen;
        on = q;
        for (int step = 0; step < 8; ++step) {
            ImVec2 px;
            if (!partProject(on, px) || !place(px.x, px.y, true, seen)) return false;
            const float along = glm::dot(seen - q, axis);
            if (std::abs(along) > reach) return false; // (another shell, or past an edge)
            const glm::vec3 next = q + axis * along;
            const float moved = glm::distance(next, on);
            on = next;
            if (moved < 0.01f * reach) return true;
        }
        return glm::distance(seen, on) < 0.1f * reach; // (steep to the line: near enough, or not at all)
    };
}

bool App::drawSurfaceCursor(ImDrawList* dl, float x, float y, float radiusPx, float focal, ImU32 col, bool ring) {
    // Only what brushes work on: the active, visible Part with an up-to-date BVH (a stale one, after a
    // whole-mesh change, is rebuilt at the next press; until then the flat ring shows), not an LOD preview.
    if (previewLod_ >= 0 || doc_.bvhDirty) return false;
    // Not from the mesh while the solver thread is moving it (predictive strokes): reading it then races the dabs. The picture the strokes are on knows the surface.
    const bool moving = solverBusy() || (asyncStroke_ && drag_ == Drag::Stroke);
    RayHit hit;
    const SurfaceUnder shown = moving ? shownSurface(x, y, hit.position) : SurfaceUnder();
    if (moving ? !shown : !pick(x, y, hit)) return false; // one ray, as a press would cast
    // The world radius a dab here gets (App::firstDab / the brushes: Size times world size of a pixel).
    const float radius = radiusPx * partCamera().worldPerPixel(hit.position, canvasHeight());
    if (!(radius > 0.0f) || !std::isfinite(radius)) return false;
    // A steady normal over the brush's area (32 rays), then the ring and the Falloff ring as true circles in
    // that plane (#88): no per-point pressing, so bumps can't bend or break the ring. Never a pass over the mesh.
    const glm::vec3 toEye = partCamera().ortho ? -partCamera().forward() : glm::normalize(partCamera().position() - hit.position);
    // (from the picture: about where it faces from a small ring first, as the mesh's own normal says it)
    const glm::vec3 n = moving ? surfaceCursorNormal(hit.position, surfaceCursorNormal(hit.position, toEye, 0.25f * radius, 8, shown), radius, 8, shown) : surfaceCursorNormal(doc_.mesh, doc_.bvh, hit, radius);
    surfaceCursorTilt_ = glm::degrees(std::acos(std::clamp(glm::dot(n, toEye), -1.0f, 1.0f)));
    surfaceCursorCircle(hit.position, n, radius, 64, cursorRing_);
    surfaceCursorCircle(hit.position, n, radius * focalRingFraction(focal), 48, cursorInner_);

    const glm::vec3 eye = partCamera().position(), forward = partCamera().forward();
    const bool ortho = partCamera().ortho;
    auto facing = [&](const glm::vec3& p, const glm::vec3& pn) {
        return glm::dot(pn, ortho ? -forward : eye - p) > 0.0f;
    };
    auto drawRing = [&](const std::vector<glm::vec3>& points, ImU32 colour, float width) {
        ImVec2 sp[64];
        const size_t count = std::min<size_t>(points.size(), 64);
        for (size_t i = 0; i < count; ++i)
            if (!partProject(points[i], sp[i])) return; // (behind the camera: a huge brush close up)
        dl->AddPolyline(sp, int(count), colour, ImDrawFlags_Closed, width);
    };
    auto fade = [](ImU32 colour, float k) {
        const ImU32 a = ImU32(float((colour >> IM_COL32_A_SHIFT) & 0xFF) * k);
        return (colour & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
    };
    // The mirrored and radial copies (Sculptor::copies; the first is this one) as dots where their dabs land
    // (#88): one ring per copy crowded the view. A copy that lands on the cursor itself (hovering on the plane or
    // the axis) or faces away adds nothing.
    if (!moving) refreshSymmetryPivot();
    std::vector<SymCopy> mirrors = Sculptor::copies(symmetry_);
    if (symmetry_.bind && bindMirror_ && moving) mirrors.resize(1); // (its dots ask the mesh)
    else if (symmetry_.bind && bindMirror_) { // a posed rigged Part: the dots where the bind-pose mirror lands (the dab resolves the same way)
        std::vector<SymCopy> bound;
        if (bindMirrorCopies(*bindMirror_, doc_.mesh, doc_.bvh, hit.position, 2.0f * radius, mirrors, symmetry_.local, bound))
            mirrors = std::move(bound);
    }
    symmetryCopiesDrawn_ = 1; // this one
    for (size_t k = 1; k < mirrors.size(); ++k) {
        const SymCopy& m = mirrors[k];
        const glm::vec3 q = m.point(hit.position);
        if (glm::length(q - hit.position) < radius * 0.05f || !facing(q, m.dir(n))) continue;
        ImVec2 at;
        if (!partProject(q, at)) continue;
        ++symmetryCopiesDrawn_;
        dl->AddCircleFilled(at, 3.0f * uiScale_, IM_COL32(0, 0, 0, 110));
        dl->AddCircleFilled(at, 2.25f * uiScale_, fade(col, 0.8f));
    }
    if (ring) {
        drawRing(cursorRing_, col, 2.0f);
        drawRing(cursorInner_, IM_COL32(255, 255, 255, 90), 1.0f);
    }
    // The surface's direction: a short line out of the centre (Preferences > Cursor > Show brush normal line), with a dot where the brush touches.
    ImVec2 c0, c1;
    if (partProject(hit.position, c0)) {
        if (ring && uiPrefs_.showBrushNormalLine && partProject(hit.position + n * (radius * 0.4f), c1)) dl->AddLine(c0, c1, fade(col, 0.85f), 1.5f);
        dl->AddCircleFilled(c0, 2.0f * uiScale_, col);
    }
    return true;
}

glm::vec2 App::axisGizmoCentre() const {
    // Top left of the canvas, below the timeline strip when that is at the top (timelineTopInset_); the disc's edge
    // 10 px from the canvas edges.
    CanvasRect canvas = clearOfOverlaidShelves(canvasRect());
    canvas.x += column2027W_, canvas.w -= column2027W_;
    const float r = kAxisGizmoDisc * axisGizmoUnit() + 10.0f * uiScale_;
    // Draw > Camera > Corner gizmo > Position: the top left (as always), or the top right.
    return glm::vec2(orientationWidgetCentreX(uiPrefs_.cornerPosition, canvas.x, canvas.w, r), canvas.y + timelineTopInset_ + r);
}

CanvasRect App::axisGizmoRect() const {
    // (a very narrow phone in the 2027 preview has no corner gizmo: there is no room for it beside Back to my layout)
    const ImVec2 win = ImGui::GetIO().DisplaySize;
    if (phone2027() && (win.x < 300.0f * uiScale_ || (win.x < 320.0f * uiScale_ && win.y < 600.0f * uiScale_) || // (a small phone,
                        (win.x > win.y && win.y < 320.0f * uiScale_)))                                            // or a very low one on its side)
        return {};
    const glm::vec2 c = axisGizmoCentre();
    const float r = kAxisGizmoDisc * axisGizmoUnit();
    return {c.x - r, c.y - r, 2.0f * r, 2.0f * r + axisGizmoLabelHeight()};
}

std::array<AxisGizmoEnd, 6> App::axisGizmoLayout() const {
    return axisGizmoEnds(glm::mat3(camera_.view()), axisGizmoCentre(), kAxisGizmoLength * axisGizmoUnit());
}

float App::axisGizmoUnit() const { return uiScale_ * axisGizmoScale(uiPrefs_.axisGizmoSize); }

float App::axisGizmoLabelHeight() const { return ImGui::GetFontSize() * 0.85f + 8.0f * uiScale_; }

bool App::viewBackgroundLight() const {
    // The corner of the view: the gradient's edge, or the flat colour (both display sRGB).
    const glm::vec3 c = renderSettings_.gradientBackground ? renderSettings_.gradientEdge : renderSettings_.backgroundColor;
    return glm::dot(c, glm::vec3(0.2126f, 0.7152f, 0.0722f)) > 0.5f;
}

float App::viewFigureRadius() const { return kViewFigureHalfSize * axisGizmoUnit(); }

// A phone-sized window: the shell's own measure (shell::kPhoneShortSide at the base UI scale; every iPad is over it, the mini too).
// The app's one phone rule (menuSizeIsPhone, at the base scale): an iPad mini (590 logical px) is a tablet at any Menu size.
bool App::phoneSizedWindow() const { return menuSizeIsPhone(); }

// On, and room for it: a phone-sized window has none, so the choice is kept but nothing is drawn there.
bool App::viewFigureOn() const {
    return uiPrefs_.showViewFigure && (!calm2027() || (uiPrefs_.preview2027Hidden & 8)) && !phoneSizedWindow() && !moreSpace2027();
}

void App::setShowViewFigure(bool on) {
    uiPrefs_.showViewFigure = on;
    if (on) uiPrefs_.preview2027Hidden |= 8;
    else uiPrefs_.preview2027Hidden &= ~8;
}

glm::vec2 App::viewFigureCentre() const {
    // In the axes' place when they are off, else just below them (and the view's name under them).
    const CanvasRect canvas = clearOfOverlaidShelves(canvasRect()); // (as the axes: not under an overlaid shelf)
    const float r = viewFigureRadius();
    // In line with the axes' disc, and never nearer the canvas edge than the figure's own size needs.
    const float margin = std::max(kAxisGizmoDisc * axisGizmoUnit() + 10.0f * uiScale_, r + 4.0f * uiScale_);
    float x = orientationWidgetCentreX(uiPrefs_.cornerPosition, canvas.x, canvas.w, margin); // (the gizmo's corner)
    // The 2027 preview's Tool Shelf floats at the view's left: on that side the figure sits beside it (its width when open or folded
    // to the Tools pill, last frame's rect), never under it; back at the corner when the shelf is hidden or Clean view is on.
    const CanvasRect& shelf = p27_.shelf;
    if (uiPrefs_.preview2027 && !cleanView_ && shelf.w > 0.0f && uiPrefs_.cornerPosition != 1) {
        const float beside = shelf.x + shelf.w + 12.0f * uiScale_ + r;
        const float room = canvas.x + canvas.w - margin; // (a window too narrow for both keeps the figure inside the view)
        x = std::max(x, std::min(beside, std::max(x, room)));
    }
    if (!uiPrefs_.showAxes) return glm::vec2(x, canvas.y + timelineTopInset_ + 18.0f * uiScale_ + r);
    const glm::vec2 c = axisGizmoCentre();
    return glm::vec2(x, c.y + kAxisGizmoDisc * axisGizmoUnit() + axisGizmoLabelHeight() + r);
}

CanvasRect App::viewFigureRect() const {
    const glm::vec2 c = viewFigureCentre();
    const float r = viewFigureRadius();
    return {c.x - r, c.y - r, 2.0f * r, 2.0f * r};
}

bool App::overViewNavigator(float x, float y) const {
    if (uiPrefs_.showAxes && axisGizmoOnDisc(axisGizmoCentre(), kAxisGizmoDisc * axisGizmoUnit(), x, y)) return true;
    return viewFigureOn() && glm::length(glm::vec2(x, y) - viewFigureCentre()) <= viewFigureRadius();
}

bool App::axisGizmoMouseDown(float x, float y) {
    // A click on an end snaps to that side view, orthographic (#43, as in Blender's navigation gizmo), a second click
    // on it to the opposite side; a plain drag on the disc behind the ends orbits; a click on the View Figure snaps to
    // the side view nearest the current one.
    const auto ends = axisGizmoLayout();
    const float unit = axisGizmoUnit();
    const bool axes = uiPrefs_.showAxes && !orientationWidgetOn(); // (the orientation widget takes the disc's presses itself)
    int hit = axes ? axisGizmoSnapEnd(ends, axisGizmoHit(ends, x, y, kAxisGizmoHitRadius * unit)) : -1;
    // Only a plain press: Alt / Ctrl / Shift drags starting there keep their meaning (pan, mask, roll...).
    const bool plain = !((SDL_GetModState() | keyMods()) & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI));
    if (hit < 0 && plain && axes && axisGizmoOnDisc(axisGizmoCentre(), kAxisGizmoDisc * unit, x, y)) {
        drag_ = Drag::Orbit;
        orbitPivotPicked_ = true; // (about the target: the gizmo's disc is not a point on the model)
        rightClick_.pending = false;
        return true;
    }
    if (hit < 0 && viewFigureOn() &&
        glm::length(glm::vec2(x, y) - viewFigureCentre()) <= viewFigureRadius())
        hit = axisGizmoFacing(ends);
    if (hit < 0) return false;
    if (const Action* a = actions_.find(axisGizmoView(ends[size_t(hit)].axis, ends[size_t(hit)].negative).action); a && a->run) a->run();
    return true;
}

void App::drawAxisGizmo() {
    // The world axes as the camera sees them, under the UI, on a soft disc that reads on any background (stronger
    // under the pointer): red X, green Y, blue Z; the positive ends are filled circles with their letter, the
    // negative ends smaller rings (their letter under the pointer). Drawn back to front: the ends pointing away are
    // smaller and fainter, the near ones on top. A click on an end snaps to that side (axisGizmoMouseDown), a
    // second click to the opposite side; the end under the pointer gets a ring. On an exact side view its name
    // shows under the disc. With an orbit lock (View > Orbit lock), the axis the view turns about runs through the
    // disc, and a lock with its letter sits at the disc's lower right.
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float unit = axisGizmoUnit();
    auto ends = axisGizmoLayout();
    const glm::vec2 c = axisGizmoCentre();
    const ImVec2 centre(c.x, c.y);
    const float discR = kAxisGizmoDisc * unit;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool free = !ImGui::GetIO().WantCaptureMouse;
    const int hover = free ? axisGizmoHit(ends, mouse.x, mouse.y, kAxisGizmoHitRadius * unit) : -1;
    const bool onDisc = free && (hover >= 0 || axisGizmoOnDisc(c, discR, mouse.x, mouse.y));
    const bool light = viewBackgroundLight();
    const int aligned = axisGizmoAligned(ends);
    const AxisGizmoEnd hovered = hover >= 0 ? ends[size_t(hover)] : AxisGizmoEnd{};

    drawNavDisc(dl, c, discR, onDisc, light); // (the orientation widget shares it, CornerGizmo.cpp)
    auto withAlpha = [](ImU32 col, float a) {
        return (col & 0x00ffffffu) | (ImU32(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f) << 24);
    };

    static constexpr ImU32 colours[3] = {IM_COL32(236, 84, 92, 255), IM_COL32(124, 196, 64, 255), IM_COL32(64, 140, 236, 255)};
    static constexpr const char* names[3] = {"X", "Y", "Z"};
    // The locked axis, end to end through the disc (as long as it looks from here: a dot when it points at you).
    const int lockAxis = navLockAxis();
    if (lockAxis >= 0)
        for (const AxisGizmoEnd& e : ends)
            if (e.axis == lockAxis && !e.negative) {
                const glm::vec2 d = (e.at - c) * ((discR - 3.0f * unit) / (kAxisGizmoLength * unit));
                dl->AddLine(ImVec2(c.x - d.x, c.y - d.y), ImVec2(c.x + d.x, c.y + d.y), withAlpha(colours[lockAxis], 0.55f),
                            1.5f * unit);
            }

    std::sort(ends.begin(), ends.end(), [](const AxisGizmoEnd& a, const AxisGizmoEnd& b) { return a.depth < b.depth; });
    ImFont* font = fontBold_ ? fontBold_ : ImGui::GetFont();
    // The letters shrink with the circles (Small) but never grow past the UI font.
    const float fontSize = ImGui::GetFontSize() * 0.92f * std::min(1.0f, unit / std::max(uiScale_, 0.01f));
    auto letter = [&](ImVec2 at, int axis, ImU32 col) {
        const ImVec2 ts = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, names[axis]);
        dl->AddText(font, fontSize, ImVec2(std::round(at.x - ts.x * 0.5f), std::round(at.y - ts.y * 0.5f)), col, names[axis]);
    };
    for (const AxisGizmoEnd& e : ends) {
        const ImVec2 tip(e.at.x, e.at.y);
        const float alpha = axisGizmoEndAlpha(e.depth);
        const float r = axisGizmoEndRadius(e, unit);
        const ImU32 col = withAlpha(colours[e.axis], alpha);
        const bool isHover = hover >= 0 && e.axis == hovered.axis && e.negative == hovered.negative;
        if (e.negative) {
            // A ring: the axis colour round a dim fill, so it reads as "the other end" on any background.
            dl->AddCircleFilled(tip, r, isHover ? col : withAlpha(colours[e.axis], 0.28f * alpha), 24);
            dl->AddCircle(tip, r, col, 24, 1.6f * unit);
            if (isHover) letter(tip, e.axis, IM_COL32(16, 16, 20, 255));
        } else {
            // The shaft stops at the circle's edge, so its letter stays clean.
            const glm::vec2 d = e.at - c;
            const float len = glm::length(d);
            if (len > r + 1.0f) {
                const glm::vec2 end = c + d * ((len - r) / len);
                dl->AddLine(centre, ImVec2(end.x, end.y), col, 2.0f * unit);
            }
            dl->AddCircleFilled(tip, r, col, 24);
            letter(tip, e.axis, withAlpha(IM_COL32(16, 16, 20, 255), alpha));
        }
        if (isHover) dl->AddCircle(tip, r + 2.0f * unit, light ? IM_COL32(20, 20, 24, 220) : IM_COL32(255, 255, 255, 230), 24, 1.5f * unit);
    }

    // The view's name on an exact side view ("Front view"), small, under the disc.
    if (aligned >= 0) drawNavName(dl, c, discR, tr(axisGizmoView(aligned % 3, aligned >= 3).label), light);

    // The orbit lock's badge: a lock and the axis letter in its colour, on a pill at the disc's lower right.
    if (lockAxis >= 0) drawNavLockBadge(dl, c, discR, lockAxis, light);
}

std::string App::viewFigureFile() const { return configDir_.empty() ? std::string() : configDir_ + "view_figure.obj"; }

bool App::viewFigureModelSaved() const {
    const std::string f = viewFigureFile();
    std::error_code ec;
    return !f.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(f.begin(), f.end())), ec);
}

const Mesh& App::viewFigureMesh() {
    // Built once per choice. A model that can't be read any more (its file was deleted) falls back to the head.
    const int kind = uiPrefs_.viewFigureKind;
    if (viewFigureBuilt_ != kind) {
        Mesh m;
        if (kind == int(ViewFigureKind::Skull)) m = makeViewFigureSkull();
        else if (kind == int(ViewFigureKind::Anvil)) m = makeViewFigureAnvil();
        else if (kind == int(ViewFigureKind::Planar)) m = makeViewFigurePlanar();
        else if (kind == int(ViewFigureKind::Model)) {
            std::string error;
            Mesh loaded;
            if (loadObj(viewFigureFile(), loaded, error)) m = makeViewFigureFromMesh(loaded);
        }
        if (m.triangles.empty()) m = makeViewFigureHead();
        viewFigureLook_ = makeViewFigureLook(m);
        viewFigureMesh_ = std::move(m);
        viewFigureBuilt_ = kind;
        ++viewFigureSerial_;
    }
    return viewFigureMesh_;
}

void App::setViewFigure(ViewFigureKind kind) {
    uiPrefs_.viewFigureKind = int(kind);
    setShowViewFigure(true); // choosing a figure is asking to see it
}

void App::setViewFigureFromMesh(const Mesh& source) {
    // Fit it, keep the small copy in the user folder (the prefs name only the kind), then switch to it.
    Mesh fit = makeViewFigureFromMesh(source);
    if (fit.triangles.empty()) {
        status_ = "View Figure: that model has no triangles to show";
        return;
    }
    std::string error;
    const std::string file = viewFigureFile();
    if (file.empty() || !saveObj(file, fit, error)) {
        status_ = "View Figure: the model could not be kept (" + (error.empty() ? std::string("no user folder") : error) + ")";
        return;
    }
    viewFigureLook_ = makeViewFigureLook(fit);
    viewFigureMesh_ = std::move(fit);
    ++viewFigureSerial_;
    uiPrefs_.viewFigureKind = int(ViewFigureKind::Model);
    viewFigureBuilt_ = uiPrefs_.viewFigureKind;
    setShowViewFigure(true);
}

void App::chooseViewFigureFile() {
    static const SDL_DialogFileFilter kObjFilters[] = {{"OBJ models", "obj"}, {"All files", "*"}};
    sf::dialogs::openFile(onFileChosen, &dialogRequests_[int(FileAction::ViewFigure)], window_, kObjFilters, 2, nullptr, false);
}

void App::drawViewFigure() {
    // The figure (core/ViewFigure.cpp: a head, the skull, the anvil, ... or the user's model, viewFigureMesh) turned with
    // the camera, shaded per pixel into an image (renderViewFigure: depth-tested, smooth normals, supersampled, a thin
    // outline round the silhouette) that is redrawn only when the view, the size or the figure changes, and shown in the
    // background draw list. A click snaps to the nearest side view (axisGizmoMouseDown); a ring shows under the pointer.
    const Mesh& head = viewFigureMesh();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const glm::vec2 c = viewFigureCentre();
    const float r = viewFigureRadius();
    const glm::mat3 rot(camera_.view());
    const int size = std::clamp(int(std::lround(2.0f * r * std::max(1.0f, ImGui::GetIO().DisplayFramebufferScale.x))), 32, 640);
    bool same = viewFigureTex_ && size == viewFigureTexSize_ && viewFigureSerial_ == viewFigureTexSerial_;
    const bool figureOrSizeChanged = !same;
    for (int i = 0; i < 3 && same; ++i)
        for (int j = 0; j < 3; ++j) same = same && std::abs(viewFigureTexRot_[i][j] - rot[i][j]) < 1e-4f;
    // While the view turns, the image is drawn small and with fewer samples (a few ms at any size) and stretched; a moment
    // after it stops, it is drawn again in full (the redraw is asked for, so an idle app still gets it). A new figure or
    // size is drawn in full at once. Under ~160 px the full draw is as cheap as the quick one: always full.
    constexpr int kQuickMax = 224, kAlwaysFull = 160;
    constexpr double kRestSeconds = 0.14;
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    int drawSize = 0, samples = 3; // (0: nothing to draw this frame)
    if (!same) {
        viewFigureChangedAt_ = now;
        const bool quick = !figureOrSizeChanged && size > kAlwaysFull;
        drawSize = quick ? std::min(size, kQuickMax) : size;
        samples = quick ? 2 : (size > 360 ? 2 : 3);
        viewFigureRefined_ = !quick;
        if (quick) redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, now + kRestSeconds + 0.01) : now + kRestSeconds + 0.01;
    } else if (!viewFigureRefined_) {
        if (now - viewFigureChangedAt_ >= kRestSeconds) {
            drawSize = size;
            samples = size > 360 ? 2 : 3;
            viewFigureRefined_ = true;
        } else {
            redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, viewFigureChangedAt_ + kRestSeconds + 0.01) : viewFigureChangedAt_ + kRestSeconds + 0.01;
        }
    }
    if (drawSize > 0) {
        renderViewFigure(head, viewFigureLook_, rot, drawSize, viewFigurePixels_, samples);
        if (!viewFigureTex_) gl::GenTextures(1, &viewFigureTex_);
        gl::BindTexture(GL_TEXTURE_2D, viewFigureTex_);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), drawSize, drawSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, viewFigurePixels_.data());
        gl::BindTexture(GL_TEXTURE_2D, 0);
        viewFigureTexSize_ = size;
        viewFigureTexSerial_ = viewFigureSerial_;
        viewFigureTexRot_ = rot;
    }
    dl->AddImage(ImTextureID(uintptr_t(viewFigureTex_)), ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (!ImGui::GetIO().WantCaptureMouse && glm::length(glm::vec2(mouse.x, mouse.y) - c) <= r)
        dl->AddCircle(ImVec2(c.x, c.y), r, IM_COL32(255, 255, 255, 140), 0, 1.5f * uiScale_);
}

void App::drawViewFigureShowButton() {
    // After Hide View Figure: a small labelled button where the figure was, for a few seconds. The way back is also
    // Draw > Camera > View Figure and F3 "Show View Figure".
    if (figHiddenAt_ < 0.0 || uiPrefs_.showViewFigure || ImGui::GetTime() - figHiddenAt_ > 15.0) return;
    if (phoneSizedWindow()) return; // (a phone-sized window has no figure)
    const glm::vec2 c = viewFigureCentre();
    ImGui::SetNextWindowPos(ImVec2(c.x, c.y), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                                        ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("##viewfigure_show", nullptr, kFlags)) {
        if (ImGui::Button((std::string(tr("Show View Figure")) + "##viewfigure_show_button").c_str())) setShowViewFigure(true);
    }
    ImGui::End();
}

void App::drawViewFigureMenu() {
    // Right click on the figure: the same four choices as Draw > Camera > View Figure, and a way to hide it again
    // (Draw > Camera > View Figure brings it back). Esc or a click elsewhere closes the menu.
    constexpr const char* kMenu = "View Figure##viewfigure_menu";
    const bool appearing = figMenu_.open;
    if (figMenu_.open) {
        ImGui::OpenPopup(kMenu);
        figMenu_.open = false;
    }
    if (appearing) ImGui::SetNextWindowPos(ImVec2(figMenu_.x, figMenu_.y));
    figMenuShown_ = false;
    if (!ImGui::BeginPopup(kMenu)) return;
    figMenuShown_ = true;
    ImGui::TextDisabled("%s", tr("View Figure"));
    ImGui::Separator();
    for (const char* id : {"view.figure_head", "view.figure_planar", "view.figure_skull", "view.figure_anvil", "view.figure_model"}) {
        const Action* a = actions_.find(id);
        if (!a) continue;
        const std::string label = std::string(trAction(a->id, a->label)) + "##" + a->id;
        if (ImGui::MenuItem(label.c_str(), nullptr, a->checked && a->checked()) && a->run) a->run();
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Hide View Figure"))) {
        setShowViewFigure(false);
        figHiddenAt_ = ImGui::GetTime(); // (drawViewFigureShowButton: the way back, named, where the figure was)
    }
    ImGui::EndPopup();
}

void App::drawBrushCursor() {
    SF_SPAN("brush ring");
    // The S / O pop-up (#138): the ring stays where the pop-up opened, at the size or falloff being set, under the
    // pop-up (the background list) so its number stays readable.
    ImVec2 opened;
    PickerUi::Slider which;
    float value;
    sizeRingPreview_ = drag_ != Drag::Stroke && PickerUi::sliderPreview(*this, opened, which, value);
    ImDrawList* dl = sizeRingPreview_ ? ImGui::GetBackgroundDrawList() : ImGui::GetForegroundDrawList();
    const CanvasRect canvas = canvasRect();
    dl->PushClipRect(ImVec2(canvas.x, canvas.y), ImVec2(canvas.x + canvas.w, canvas.y + canvas.h), true);
    struct PopClip {
        ImDrawList* dl;
        ~PopClip() { dl->PopClipRect(); }
    } popClip{dl};
    float r = radiusPx_ * (pressureSizeOn() && lastInputPen_ ? std::max(strokePressure(), 0.05f) : 1.0f);
    float focal = focalShift_;
    glm::vec2 at = predictedPointer(); // during a predictive stroke, where the pen will be as this frame shows
    if (sizeRingPreview_) {
        at = glm::vec2(opened.x, opened.y);
        if (which == PickerUi::Slider::DrawSize) r = value;
        else if (which == PickerUi::Slider::FocalShift) focal = value;
        else r = radiusPx_; // Intensity: the ring keeps the size, the disc inside it is the strength
        sizeRingPreviewPx_ = r;
        sizeRingPreviewValue_ = value;
        sizeRingPreviewIntensity_ = which == PickerUi::Slider::ZIntensity || which == PickerUi::Slider::RgbIntensity;
    }
    const ImVec2 c(at.x, at.y);
    const SDL_Keymod mod = inputMods();
    const bool inverted = drag_ == Drag::Stroke ? strokeInvertLive()
                                                : invertToggle_ != (((mod & SDL_KMOD_ALT) != 0) ||
                                                                    (erasing() && eraserAction() == PenAction::Invert));
    const bool masking = drag_ == Drag::Stroke ? strokeMask_ : ctrlDown(mod) && !(mod & SDL_KMOD_SHIFT) && heldSlot() != ModifierSlot::Ctrl;
    if (masking && drag_ != Drag::Stroke && maskShape_ != SelectShape::Pen) { // MaskLasso / MaskRect: a crosshair
        const float arm = 8.0f * uiScale_;
        dl->AddLine(ImVec2(c.x - arm, c.y), ImVec2(c.x + arm, c.y), IM_COL32(230, 230, 230, 220), 1.5f);
        dl->AddLine(ImVec2(c.x, c.y - arm), ImVec2(c.x, c.y + arm), IM_COL32(230, 230, 230, 220), 1.5f);
        // Visible surface only (Tool > Masking): on, the tag says so while the cross is out; off, a short "Through the model" when the
        // cross appears or the setting changes (a shape that skips the covered surface is easy to leave on, or to think is on).
        const double now = ImGui::GetTime();
        const bool visible = uiPrefs_.maskShapeVisibleOnly;
        if (maskShapeSeen_ != int(visible)) maskShapeTagUntil_ = now + 2.0;
        maskShapeSeen_ = int(visible);
        const float fade = visible ? 1.0f : std::clamp(float((maskShapeTagUntil_ - now) / 0.5), 0.0f, 1.0f);
        maskShapeTag_ = fade > 0.0f ? (visible ? 1 : 2) : 0;
        if (!visible && fade > 0.0f) redrawIn(0.05); // (a frame for the fade, asleep or not)
        if (maskShapeTag_) {
            const char* label = tr(visible ? "Visible surface only" : "Through the model");
            const ImVec2 size = ImGui::CalcTextSize(label);
            const float pad = 3.0f * uiScale_;
            const ImVec2 at0(c.x - size.x * 0.5f, c.y + arm + 6.0f * uiScale_);
            dl->AddRectFilled(ImVec2(at0.x - pad, at0.y - pad), ImVec2(at0.x + size.x + pad, at0.y + size.y + pad),
                              IM_COL32(20, 20, 24, int(190.0f * fade)), 3.0f * uiScale_);
            dl->AddText(at0, IM_COL32(255, 210, 130, int(255.0f * fade)), label);
        }
        return;
    }
    maskShapeTag_ = 0;
    maskShapeSeen_ = -1; // (the next cross is a new one: its tag shows again)
    const BrushType shownBrush = drag_ == Drag::Stroke ? strokeBrush_ : activeBrush(); // Shift mid-stroke draws a line
    ImU32 col = masking                                ? IM_COL32(230, 230, 230, 200)
                : shownBrush == BrushType::Smooth    ? IM_COL32(120, 200, 255, 200)
                : inverted                         ? IM_COL32(255, 110, 110, 200)
                                                   : IM_COL32(255, 190, 120, 200);
    if (!masking && faceGroupMode_) { // Face group brush: ring in the group's colour (the next group's, or the picked one)
        const glm::vec3 gc = linearToSrgb(facegroupColor(drag_ == Drag::Stroke && strokeFaceGroup_ ? strokeFaceGroupId_ : faceGroupShown()));
        col = ImGui::GetColorU32(ImVec4(gc.x, gc.y, gc.z, 0.95f));
    } else if (!masking && paintMode_ && shownBrush != BrushType::Smooth) { // Paint brush: ring in the paint colour
        const glm::vec3 pc = linearToSrgb(inverted ? glm::vec3(1.0f) : doc_.paintColor);
        col = ImGui::GetColorU32(ImVec4(pc.x, pc.y, pc.z, 0.9f));
    }
    // Preferences > Cursor > Hide ring while stroking (#88): the dot and the symmetry dots stay.
    const bool ring = !(uiPrefs_.hideRingWhileStroking && drag_ == Drag::Stroke);
    surfaceCursorShown_ = uiPrefs_.cursorFollowsSurface && drawSurfaceCursor(dl, c.x, c.y, r, focal, col, ring);
    ringShown_ = ring;
    if (!surfaceCursorShown_) ++surfaceCursorFlat_;
    if (!surfaceCursorShown_) {
        if (ring) {
            dl->AddCircle(c, r, col, 64, 1.5f);
            // The inner ring is Falloff: where the falloff drops to half.
            dl->AddCircle(c, r * focalRingFraction(focal), IM_COL32(255, 255, 255, 90), 48, 1.0f);
        } else {
            dl->AddCircleFilled(c, 2.0f * uiScale_, col);
        }
    }
    if (sizeRingPreview_) {
        // While a pop-up sets it, the ring must read on any model and in both themes: a dark halo under a full-strength
        // ring, flat on the screen (the surface ring above lies on the model and can be faint at a glancing angle).
        const ImU32 solid = (col & 0x00ffffff) | 0xff000000;
        dl->AddCircle(c, r, IM_COL32(0, 0, 0, 170), 64, 4.0f * uiScale_);
        dl->AddCircle(c, r, solid, 64, 2.0f * uiScale_);
        const bool smallRing = r < kSmallRingPx * uiScale_; // the pop-up sits beside it (Pickers.cpp); the tint below stays see-through
        if (smallRing && which == PickerUi::Slider::FocalShift) drawFalloffPreviewRing(dl, c, r, 1.0f);
        if (sizeRingPreviewIntensity_) { // Intensity: a disc whose radius is the strength, an opacity ring at its rim
            const float rr = r * std::clamp(sizeRingPreviewValue_, 0.0f, 1.0f);
            dl->AddCircleFilled(c, rr, (solid & 0x00ffffff) | ((smallRing ? 45u : 150u) << 24), 64);
            dl->AddCircle(c, rr, IM_COL32(255, 255, 255, 230), 64, 1.5f * uiScale_);
        }
    }
    // Options that are easy to leave on and then wonder why Smooth and the other brushes do nothing (Front faces only skips the
    // inner side of a thin Part, #bug-reports; Smooth face group borders only moves nothing on a mesh without borders and is saved
    // with the scene; Shift in Paint mode smooths the colour, not the shape): say so by the cursor while it applies.
    // Front faces only: the tag shows for about 2 s when the option is switched on (not at the start, not on every stroke),
    // then fades; the Brush palette keeps saying it is on.
    const double tagNow = ImGui::GetTime();
    if (frontFacesOnly_ && frontFacesSeen_ == 0) frontFacesTagUntil_ = tagNow + 2.0;
    frontFacesSeen_ = frontFacesOnly_ ? 1 : 0;
    const float frontTagFade = std::clamp(float((frontFacesTagUntil_ - tagNow) / 0.5), 0.0f, 1.0f); // 1 until the last half second
    frontFacesTagShown_ = frontFacesOnly_ && frontTagFade > 0.0f && !masking && !sizeRingPreview_;
    if (frontFacesTagShown_) redrawIn(0.05); // (a frame for the fade, asleep or not)
    smoothBordersTagShown_ = smoothGroupBorders_ && shownBrush == BrushType::Smooth && !doc_.mesh.hasFaceGroups() && !masking &&
                             !sizeRingPreview_;
    smoothColourTagShown_ = paintMode_ && shownBrush == BrushType::Smooth && !masking && !sizeRingPreview_;
    const char* tags[3] = {frontFacesTagShown_ ? tr("Front faces only") : nullptr,
                           smoothBordersTagShown_ ? tr("Smooth face group borders only") : nullptr,
                           smoothColourTagShown_ ? tr("Shift smooths the colour; Sculpt mode smooths the shape") : nullptr};
    float tagY = c.y + r + 6.0f * uiScale_;
    for (int ti = 0; ti < 3; ++ti) {
        const char* label = tags[ti];
        if (!label) continue;
        const float fade = ti == 0 ? frontTagFade : 1.0f;
        const ImVec2 size = ImGui::CalcTextSize(label);
        const float pad = 3.0f * uiScale_;
        const ImVec2 at0(c.x - size.x * 0.5f, tagY);
        dl->AddRectFilled(ImVec2(at0.x - pad, at0.y - pad), ImVec2(at0.x + size.x + pad, at0.y + size.y + pad),
                          IM_COL32(20, 20, 24, int(190.0f * fade)), 3.0f * uiScale_);
        dl->AddText(at0, IM_COL32(255, 210, 130, int(255.0f * fade)), label);
        tagY += size.y + 2.0f * pad + 2.0f * uiScale_;
    }
    if (!sizeRingPreview_) drawPrecisionCursor(dl, c, r, col); // Steady Stroke's string, the precision drag, the size in mm (Precision.cpp; the pop-up shows the size itself)
}

void App::waitLastFrame() {
    if (!lastFrameFence_) return;
    gl::ClientWaitSync(lastFrameFence_, GL_SYNC_FLUSH_COMMANDS_BIT, 100'000'000ull); // (100 ms: never stuck)
    gl::DeleteSync(lastFrameFence_);
    lastFrameFence_ = nullptr;
}

} // namespace sf

