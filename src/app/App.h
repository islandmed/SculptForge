// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/AiCommands.h"
#include "ai/AiPolicy.h"
#include "ai/BrushAssistant.h"
#include "ai/Consent.h"
#include "ai/HttpWorkers.h"
#include "app/PicturePick.h"
#include "app/Actions.h"
#include "app/AssetLibrary.h"
#include "app/AxisGizmo.h"
#include "app/CrashSummary.h"
#include "app/OrientationWidget.h"
#include "app/ScreencastKeys.h"
#include "app/GizmoAll.h"
#include "app/OrbitSpeed.h"
#include "app/CommandPalette.h"
#include "app/HelpSearch.h"
#include "app/Config.h"
#include "app/Console.h"
#include "app/I18n.h"
#include "app/LibraryBrowser.h"
#include "app/NativeDialog.h"
#include "app/Pickers.h"
#include "app/PhoneSheet.h"
#include "app/FirstLoad.h"
#include "app/ShellGeometry.h"
#include "app/MeshRight.h"
#include "app/ToolFamilies.h"
#include "app/Support.h"
#include "app/PartThumbnails.h"
#include "app/Thumbnails.h"
#include "app/Benches.h"
#include "app/UiLayout.h"
#include "app/UserGuide.h"
#include "ai/ComfyUI.h"

#include <algorithm>
#include <set>
#include "ai/ImageTo3DService.h"
#include "core/MemberBuilds.h"
#include "core/PolyOps.h"
#include "core/StoreMembership.h"
#include "core/MemberToken.h"
#include "core/BrushSets.h"
#include "core/GnmHead.h"
#include "core/BrushSettings.h"
#include "core/Commands.h"
#include "core/CurveBrush.h"
#include "core/ViewFigure.h"
#include "core/CommandParse.h"
#include "core/Image.h"
#include "link/AiLinkSession.h"
#include "core/Macro.h"
#include "core/Pack.h"
#include "core/Plugin.h"
#include "core/PartBlend.h"
#include "core/PartBoolean.h"
#include "core/Parts.h"
#include "core/Document.h"
#include "core/Deform.h"
#include "core/Noise.h"
#include "core/PanelStrips.h"
#include <future>
#include "core/Drape.h"
#include "core/ElasticPath.h"
#include "core/Garment.h"
#include "core/DiscordPresence.h"
#include "core/Face.h"
#include "core/Backdrop.h"
#include "core/GeneratedRemesh.h"
#include "core/MeshCheck.h"
#include "core/ReviewPack.h"
#include "core/MeshTransform.h"
#include "core/Skeleton.h"
#include "app/Wintab.h"
#include "core/PenPredictor.h"
#include "core/AutoUv.h"
#include "core/QRemesh.h"
#include "core/RadialMenu.h"
#include "core/Precision.h"
#include "core/ScreenSelect.h"
#include "core/SelectionSets.h"
#include "core/StrokePopup.h"
#include "core/Stroke.h"
#include "core/RollStroke.h"
#include "core/ScreenSculptAheadWorker.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptNow.h"
#include "core/ScreenSculptPoints.h"
#include "core/ScreenSculptCover.h"
#include "core/ScreenSculptWeights.h"
#include "core/StrokePath.h"
#include "core/SurfaceCursor.h"
#include "core/Controller.h"
#include "core/SpaceMouse.h"
#include "core/TouchGesture.h"
#include "core/Tablet.h"
#include "core/SelfUpdate.h"
#include "core/StudioProfile.h"
#include "core/UpdateCheck.h"
#include "core/Featured.h"
#include "core/ViewCapture.h"
#include "core/Voxel.h"
#include "core/WhatsNew.h"
#include "core/Texture.h"
#include "io/ArExport.h"
#include "io/MayaBridge.h"
#include "io/UsdWatch.h"
#include "ai/ArtCraft.h"
#include "link/MayaLink.h"
#include "link/PhoneLink.h"
#include "link/Qr.h"
#include "render/Camera.h"
#include "render/GlassBackdrop.h"
#include "render/Renderer.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <array>
#include <bitset>
#include <chrono>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <map>
#include <optional>
#include <set>
#include <thread>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sf::splash {
class Window; // StartupSplashWindow.h
}

namespace sf::ai {
class ChildProcess; // ai/Process.h (the updater's restart)
}

struct ImRect; // imgui_internal.h
struct ImDrawList;

namespace sf {

// macOS: SDL's fractional wheel deltas are a trackpad's or Magic Mouse's precise scroll (PreciseWheelZoom). Elsewhere
// they are a high-resolution wheel's fractions of a notch, which zoom as the notch they add up to.
#if defined(__APPLE__) && !defined(SF_IOS)
inline constexpr bool kPreciseWheelDefault = true;
#else
inline constexpr bool kPreciseWheelDefault = false;
#endif

struct AppOptions {
    std::string openPath;   // model or image to open at start
    bool lockLater = false; // the restart of an update: the old version still holds the one-copy lock, take it once it has gone (main.cpp)
    bool blender = false;   // started by the Blender add-on: load what it sent (--blender)
    std::string script;     // commands to run after start-up (same language as sculptforge-cli)
    std::string renderPath; // headless: render a PNG and exit
    int width = 1024, height = 1024;
    float yawDegrees = -30.0f, pitchDegrees = -15.0f;
    float zoom = 1.0f; // headless: camera this many times closer than the framed view
    int turntable = 0; // headless: render N frames around the model (<path>_000.png ...)
    int stillSamples = 0;     // headless: Still Render (render/StillImage.h) with this many samples a frame (0 = the plain render)
    int stillLights = 4;      // ... and this many shadow-casting directions per frame
    float stillShadows = 1.0f; // ... how dark its cast shadows get (0 = none)
    bool stillDof = false;    // ... with depth of field (the model's centre sharp)
    float stillAperture = 0.35f, stillFocus = 0.0f;
    bool wireframe = false;
    bool facegroups = false; // headless: colour each face group
    bool hideMesh = false; // headless: show only the splats
    std::string demo;       // scripted demo to play (see Demo.h)
    std::string recordPath; // record the session to this .mp4 (needs ffmpeg) and exit
    std::string uiRecordPath; // --ui-test: also record every frame, paced to real time, to this .mp4 (launch clips)
    bool uiRecordClip = false; // --ui-test --record: a small unpaced bug clip (crf 23, veryfast) instead of a launch clip
    std::string demoAsset;  // file the demo opens (image or model)
    std::string demoOutput; // where the demo saves its result (optional)
    int fps = 30;
    int supersample = 1; // recording: render this many times larger, then downsample (crisp text, room to zoom)
    std::string uiTest;   // run this .sfui UI test script headless and exit (see UiTest.cpp)
    std::string uiOutDir; // where UI tests save screenshots
    bool fullscreen = false; // start fullscreen (F11 toggles)
    bool resetLayout = false; // --reset-layout: start with the standard layout and every panel in the main window (keys and preferences stay)
    float measureStroke = 0.0f; // --measure-stroke S: a scripted fast circle stroke, report its path and frame times
    float measureStrokeRadius = 0.0f; // --measure-stroke S,R: the brush radius in screen pixels
    bool measureKeyNav = false; // --measure-key-nav: tap and hold every pan / zoom key in the interactive loop, exit 1 if the view stays
    float measureIdle = 0.0f; // --measure-idle S: after a settling pause, count the frames drawn in S idle seconds, exit
    // --timelapse out.mp4: render the opened project's history (its .sfhist) as a turntable timelapse and exit.
    std::string timelapsePath;
    float timelapseSeconds = 20.0f;
    // --benchmark: proof mode (ProofMode.cpp), then exit. Sizes in millions of triangles (empty: 5, 20, 33 and
    // 100 when memory allows); outputs default to the current folder.
    bool benchmark = false;
    std::string benchmarkScene; // --benchmark standard-15m | standard-33m | standard-100m | standard | standard-1b: a standard scene (ProofMode.h)
    std::string benchmarkSizes, benchmarkOut, benchmarkVideo;
    bool benchmarkNoVideo = false, benchmarkVsync = false;
    float benchmarkStrokeSeconds = 6.0f;
    // --benchmark-script take.sfui: the take (a UI test script's input) played in real time with the benchmark HUD,
    // video and a per-frame CSV (BenchTake.cpp); benchmark is set too (isolated settings, --size 1920x1080).
    std::string benchmarkScript;
    bool throwawayProfile = false; // settings live in a temporary folder (main.cpp isolateSettings): core/UpdateCheck.h
    std::string splashShotPath; // --splash-shot FILE: the start-up splash as a PNG at --size, no window (StartupSplash.h)
};

class Demo;
class PythonScripting; // app/Python.h
namespace python {
struct UiPanel; // python/PyHost.h
}
struct LengthUnit; // core/Units.h
struct StudioSignInJob; // PanelAi.cpp: the studio sign-in on a worker (ai/Oidc.h)

// Wakes the main loop from any thread (SDL_PushEvent): the app draws only when something changed (#14), so work
// that finishes off the main thread (a file dialog's answer, a phone message) calls this to be seen at once.
void wakeMainLoop();

class App {
    friend class Demo;
    // classic shell modules (see ui-spec): they read and drive the app's state directly.
    friend class LibraryBrowser;
    friend class ThumbnailCache;
    friend void openPicker(Picker, ImVec2);
    friend void drawPickers(App&);
    friend void drawBrushGrid(App&, GridMode);

public:
    App();
    bool ctrlInverts() const { return uiPrefs_.inputStyle == 2 || uiPrefs_.inputStyle == 3; } // the Blender and Maya keys invert a stroke with Ctrl, the others with Alt
    void setMaskColor(bool custom, const glm::vec3& srgb); // Preferences > Interface > Mask colour (false: the default look)
    void setMaskDarkness(float k); // 0-1: the preference and the view (Preferences > Interface, Tool > Masking)
    ~App();
    bool init(const AppOptions& options);
    const std::string& startError() const { return startError_; } // why init failed, for the message box (#109)
    int run(); // returns the process exit code
    static bool usesProfileThreads(const AppOptions& options); // a window run (not a test, render, recording or demo): the saved hardware profile's threads
    static bool isUpdateRestartLaunch(); // this launch is the restart Restart to update made: start although the old version holds the lock
    static std::string splashVersionLine(); // "Version 0.12.2 Beta 1" in the interface language
    void closeSplash(); // the start-up splash goes (the main window drew its first frame, or start-up failed)
    // Redraw on demand (#14): the interactive loop sleeps in SDL_WaitEventTimeout until an event, a background
    // job or an animation needs a new frame. UI tests and recordings (runRecording) draw every frame as before.
    // A background job runs (also the UI tests' wait_idle). names: every one that does, added to the list.
    bool backgroundBusy(bool thumbnails = true, std::vector<const char*>* names = nullptr) const;

    ActionRegistry& actions() { return actions_; }
    UiLayout& layout() { return layout_; }
    bool hasSavedLayout() const { return storedLayout_.isObject(); } // Save my layout ran (Preferences > Saving & Layouts)
    double layoutSavedAt() const { return layoutSavedAt_; }
    // The menu rows added after 0.13.0 (File > Render with..., Preferences > Scripts and > Render bridge, Brush > Contact facing): off in the Classic
    // layout (its menus keep their old rows) unless Preferences > Interface > Show newer menu rows says so; on in SculptForge.
    bool newerMenuRows() const { return uiPrefs_.newerMenuRows < 0 ? uiPrefs_.shellLayout == 1 : uiPrefs_.newerMenuRows != 0; }
    bool quickRemeshOn() const { return uiPrefs_.quickRemesh < 0 ? uiPrefs_.shellLayout != 0 : uiPrefs_.quickRemesh != 0; } // (by layout: Classic off, SculptForge on)
    ThumbnailCache& thumbnails() { return thumbs_; }
    // A brush tile clicked (bottom shelf, brush picker): with Shift / Ctrl held it becomes the Shift / Ctrl brush
    // (true) instead of the main one (ModifierBrush.cpp).
    bool modifierBrushClick(int type);
    const ModifierBrushes& modifierBrushes() const { return uiPrefs_.modifierBrushes; }
    void shutdown();
    // Network workers (the update check, the member sign-in, an update's download) still running after shutdown's
    // 2 s wait (ai/HttpWorkers.h): main then ends the process without its exit cleanup, which they could be inside.
    size_t networkWorkersLeft() const { return networkWorkersLeft_; }
    // The warm UI test server (sculptforge --ui-serve, UiServe.cpp): every App it makes draws in this one hidden
    // window and GL context, made once, instead of its own; shutdown() leaves them (and SDL) for the next script.
    static void shareWindow(SDL_Window* window, SDL_GLContext context);
    // The main window's native handle for Python (sf.ui.main_window_handle): HWND, NSWindow*, X11 Window id; 0 where
    // SDL has none (Wayland, the offscreen and dummy drivers).
    uint64_t nativeWindowHandle() const;
    static void glWindowAttributes(); // OpenGL 3.3 core, before a window is made
    void setInterfaceLanguage(Language lang); // live and remembered in ui.json (Preferences > Interface, the welcome, the bar)
    void requestUiScale(); // Preferences > Interface > UI scale changed: rebuilt live before the next frame (#87)
    // Preferences > Interface > UI scale, for the monitor the window is on: 0 = Automatic, else 0.7-3.0 (UiScale.h). The
    // setter remembers it for this monitor (uiScaleByDisplay) and as the general choice, and rebuilds the UI live.
    float uiScalePreference() const;
    void setUiScalePreference(float scale);
    void drawMenuSizeControls();         // Compact / Normal / Large, the slider and Reset (Preferences > Interface; Config.cpp)
    float uiScale() const { return uiScale_; } // the scale the UI is built at now (0.7-3.0)
    std::string displayScaleKey() const; // the window's display (name + pixel size), "" without a window

    enum class FileAction { OpenObj, SaveObj, ExportGlb, ExportLods, SaveBrush, LoadBrush, OpenImage, ExportUsd, SaveSplats, ExportUnreal, ExportFbx, SaveProject, SaveVisibleParts, AppendPart, ComfyWorkflow, LoadLitSphere, InsertMesh, InsertSet, ViewFigure, WatchUsd, ExportForgeNotes, ImportForgeNotes, ForgeNotesCompare, ForgeNotesLogo, Count };
    struct DialogRequest {
        App* app;
        FileAction action;
    };
    // Thread-safe: called from native file dialog callbacks.
    void queueFile(FileAction action, std::string path);

private:
    enum class Drag { None, Stroke, Orbit, Pan, Zoom, Roll, MaskCanvas, PartClick, Select, Gizmo, Guide, Sculptable, ForgeSphere, Insert, Capture,
                      AirStroke, UvTool, SizeScrub, QuickRemesh, RefreshTopology, Gradient, Stencil, Tube, Reference,
                      NavWidget, Eyedropper }; // Eyedropper: the armed Eyedropper's press-drag, live until let go; AirStroke: a stroke begun off the model, waiting to reach it (#62); NavWidget: a press on the orientation widget, a click until it moves

    void handleEvent(const SDL_Event& e); // the pen's mouse events first (penMouseEvents), then dispatchEvent
    void dispatchEvent(const SDL_Event& e);
    void onMouseDown(float x, float y, Uint8 button);
    void onMouseMove(float x, float y, float dx, float dy, bool fromPen);
    void onMouseUp();
    bool blenderNavigationDown(Uint8 button); // Blender style: a press that navigates (Input.cpp's style)
    // A rotation drag: free, turntable, or about the world X or Z axis (View > Orbit lock); Shift snaps.
    void orbitBy(float x, float y, float dx, float dy, bool mouse = false);
    std::optional<glm::vec3> orbitPivotAt(float x, float y); // Preferences > Input > Orbit around the pointer
    std::optional<glm::vec3> backgroundOrbitPivot();         // ... started over the background: the visible model, not the view's middle
    std::optional<glm::vec3> lastStrokePoint() const;        // where a stroke last landed, in the scene, while it is still on a Part
    void noteStrokePoint(const glm::vec3& local);            // (the active Part's space)
    void frameLastStroke();                                  // the view.frame_last_stroke action
    // Centre the view on the point under (x, y) keeping the zoom (Discord ask #209): the point (on any visible Part,
    // else on the view plane through the orbit target) is panned to where the orbit target lands on screen; the eye
    // moves across the view only, and the orbit target takes the point's depth. Alt+middle click (centreClick_), or
    // the view.centre_pointer action at the pointer.
    void centreViewOnPointer(float x, float y);
    float rollSweep(float x, float y, float dx, float dy) const; // radians the cursor turns around the canvas centre
    void rollBy(float x, float y, float dx, float dy); // Shift+click, release Shift, drag: turn about the view axis
    void onKey(SDL_Keycode key, SDL_Keymod mod, bool repeat = false);

    bool pick(float x, float y, RayHit& hit) const; // the active Part (what brushes work on)
    BrushType activeBrush() const;
    // The Shift and Ctrl brushes (core/ModifierBrush.h, ModifierBrush.cpp): Shift+click / Ctrl+click a brush tile.
    ModifierSlot heldSlot() const; // the rebound slot the keyboard's keys held now pick (None: the usual meanings)
    void setModifierBrush(ModifierSlot slot, int type); // -1: back to Smooth / the mask
    float& heldIntensity(); // the Intensity the next stroke (or the one going on) uses: what the U slider sets
    std::string heldIntensityName(); // "Intensity", "Smooth Intensity", "Trim Intensity (Shift)"
    float strokeStrength() const; // the stroke's Intensity outside Smooth: the main one or its slot's
    ModifierSlot strokeSlot_ = ModifierSlot::None; // the slot the stroke going on began with
    void registerModifierBrushCommands(); // set_modifier_brush, brush.shift_reset, brush.ctrl_reset
    void beginStroke(float x, float y, const RayHit& hit);
    // Blend across Parts (core/PartBlend.h) as a stroke starts: Dynamic on, merges the shown Parts the brush touches and that
    // cross the active one into it (`hit` is then picked again on the merged Part); off, returns the surfaces Smooth fillets
    // onto (the stroke hands them to the sculptor once it has begun).
    std::shared_ptr<const PartBlendField> blendPartsAtStroke(float x, float y, RayHit& hit);
    std::shared_ptr<const PartBlendField> partBlendCache_; // (the last field: reused while the other Parts are unchanged)
    // Preferences > Input > Start strokes off the model (#62): a left press on the background waits as
    // Drag::AirStroke; the stroke begins where the drag first reaches the surface (airStrokeTo, Input.cpp).
    bool airStrokeMouseDown(float x, float y, SDL_Keymod mod);
    bool strokeInvertLive() const;        // the running stroke's direction from the live Alt
    bool pressNearPart(float x, float y); // over another visible Part, or just off the active one (AirStroke.h)
    void airStrokeTo(float x, float y);
    void airStrokeRelease();
    void drawAirStrokeIndicator();
    bool airMask_ = false;            // the waiting stroke masks (Ctrl held at the press)
    bool airMoved_ = false;           // it moved past the click slop (a Ctrl+click still inverts the mask)
    bool airClear_ = false;           // Ctrl alone at the press: a drag that never reaches the model clears the mask
    float airX_ = 0.0f, airY_ = 0.0f; // where it was pressed
    void strokeTo(float x, float y);
    // pressure < 0: strokePressure(). A Roll tile (core/RollStroke.h) is `roll`: its alpha turned by rollAngle, a whole tile.
    void dabAt(float x, float y, float pressure = -1.0f, bool stamp = false, bool roll = false, float rollAngle = 0.0f, float share = 1.0f);
    int testPictureDabMs_ = 0;           // a UI test's picture_dab_ms: each dab on the picture takes that much longer
    bool testPictureDabHold_ = false;    // a UI test's picture_dab_hold: the stroke on the picture keeps its last dab waiting until the press after it comes
    int pictureDrainWorstDabs_ = 0; // the most dabs on the picture one frame placed (tests)
    double pictureDrainWorstMs_ = 0.0;   // the longest a frame has spent placing them (tests)
    std::atomic<int> testDabHang_{-1};    // a UI test's dab_hang: the dabs on the stroke thread until one hangs; 0: it hangs; -1: none does
    void dabAt(const PathDab& d) { dabsRun_.fetch_add(1, std::memory_order_relaxed), dabAt(d.x, d.y, d.pressure, d.stamp, d.roll, d.rollAngle, d.share); }
    void endStroke();
    // Dynamic topology (dynamic topology, core/Dyntopo.h): turns it on or off (not on a mesh with
    // subdivision levels), saying so in the status bar; the Detail slider.
    void setDynamic(bool on);
    // Dynamic on a Part with subdivision levels: Freeze Levels (one undo step), then Dynamic on.
    void freezeLevelsAndDynamic();
    void drawDynamicOffer(); // the pop-up setDynamic opens instead of a dead-end message
    void drawResetConfirm(); // "This replaces your current layout..." before every Reset (Config.cpp)
    bool openDynamicOffer_ = false;
    // Remove Below / Remove Above from the interface: a confirmation naming the levels that go (scripts run directly).
    void confirmLevelDelete(const std::string& command);
    std::string pendingLevelDelete_;
    bool openLevelDelete_ = false;
    bool openSubdivideConfirm_ = false; // Subdivide on a Part with levels: confirm first (Shell.cpp)
    // #163: Quad Remesh, Voxel Remesh, Decimate and Merge by Distance on a partly hidden Part ask first (Shell.cpp):
    // true when the operation may go ahead now; otherwise the prompt opens and "Unhide and continue" shows
    // everything, then runs `proceed`.
    bool unhideAllows(const char* operation, std::function<void()> proceed, bool skip = false);
    std::string unhideOperation_;
    std::function<void()> unhideProceed_;
    bool openUnhideConfirm_ = false;
    // #173: Voxel Remesh, Quad Remesh and Decimate drop the subdivision levels; on a Part with levels they ask first
    // (Freeze Levels and Proceed / Cancel). Same shape as unhideAllows; `skip` for automatic remeshes.
    bool levelsAllow(const char* operation, std::function<void()> proceed, bool skip = false, std::function<void()> cancelled = nullptr);
    std::string levelsOperation_;
    std::function<void()> levelsProceed_;
    std::function<void()> levelsCancelled_; // run when the dialog is cancelled (Remesh after each stroke remembers it)
    bool openLevelsConfirm_ = false;
    bool levelsConfirmed_ = false; // Freeze Levels and Proceed was clicked: the next levelsAllow lets it through
    void drawDetailSlider(const char* id);

    void runCommand(const std::string& name, const Args& args = {});
    void openFileDialog();
    void saveFileDialog(FileAction action);
    AABB sceneBounds() const; // mesh plus the main body of any splats
    // Floor grid (#115): keeps RenderSettings::floorHeight at the lowest point of the visible Parts (or at 0 with
    // Floor grid at Y=0, UiPrefs::floorGridFixed). Measured again
    // only when the history, the Parts or their visibility changed and no stroke or drag is running (so the floor
    // doesn't follow each dab); App.cpp.
    void updateFloorHeight();
    uint64_t floorKey_ = 0;
    bool onScreen(const AABB& box) const; // whole box inside the viewport
    void processPendingFiles();

    void setLayerWeight(int index, float weight);
    // Asked by every control that changes the model without a command (a layer's weight, a face shape, a take, a curve's thickness): a stroke still
    // being drawn or placed divides by the layer's weight and finds its points where they were. By hand: the stroke ends first, as before a command
    // (then nothing waits any more, so a slider only waits once). Playback: false until the stroke is done, and holds its frame.
    bool modelMayChange(bool byHand);
    void animateLayers(float dt);
    void generateLods();
    void clearLods();
    Mesh& displayedMesh();
    void syncScene(); // uploads every Part (the active one as displayedMesh()) and the splats to the renderer

    void drawUi();
    void liftFieldOverKeyboard(); // (SoftKeyboard.h)
    void drawBrushLab();
    void drawImageTo3D();
    // Generate 3D's key field: applies (memory + keychain) on paste, Enter or leaving it, then shows "Key saved (...abcd)"
    // with Remove key, or Get a key when there is none (PanelGenerate3D.cpp).
    void drawGenerateKey(const char* label, char* buf, size_t size, std::string& applied, const char* account,
                         const std::string& resolved, const char* envVar, const char* keyUrl, bool optional = false);
    // Generate 3D's choices (service, models, command, server) into ai.json as they change; never the keys.
    void saveGenerateSettings();
    void drawResultOptions(); // what a pick becomes (sculpting base or reference) and the remesh knobs, under Options
    void drawComfyUi();
    std::string comfyDefaultWorkflow(bool text);
    void setComfyWorkflow(const std::string& path, bool text);
    bool loadReferenceImage(const std::string& path);
    void projectImageFromView();
    void startGenerator();
    void showHunyuanNoticeOnce(); // the licence notice, once ever (saved in ai.json)
    void drawAiPrefsSection();    // Preferences > AI: the Hugging Face token
    void pollGenerator();
    int renderHeadless();
    void openPath(const std::string& path);
    // As openPath, for the ways in a person uses (command line, dialog, drop, recent files): a very large model is named on
    // screen first. The load holds the window until it is done, and a window that stands still with no word looks broken.
    void openPathShown(const std::string& path);
    void loadHeavyOpen();
    std::string heavyOpen_;       // the model waiting for its card to be on screen; empty: none
    std::string heavyOpenName_;   // what the card calls it: file name and size
    std::vector<std::string> openAfter_; // models asked for while one waited: opened after it, in the order they came
    int heavyOpenFrames_ = 0;     // frames presented (swapped to the window) with the card visible; the load waits for two
    bool heavyOpenDrawn_ = false; // the card is visible in the frame being drawn
    uint64_t heavyOpenSince_ = 0; // SDL_GetTicks when asked for: a window that draws nothing (minimized) loads anyway
    int heavyOpenPresented_ = 0;  // heavyOpenFrames_ as the last such load began (UI tests)
    void drawRecipeEditor(BrushRecipe& recipe);
    void drawAiSettings();
    bool beginPanel(const char* name, bool* open, float width); // ImGui::Begin for auto-sized side panels
    void sendBrushRequest(const std::string& text);
    void pollBrushRequest();
    const BrushRecipe* activeRecipe() const;
    // The brush in hand as the bottom bars show it: a custom brush by its own name and picture, else the built-in's.
    std::string brushInHandName() const;
    ImTextureID brushInHandThumbnail();
    // The brush ring at the pointer; while the S / O pop-up is open (#138), at the point it opened from, with the
    // size or falloff being set (dragged or typed).
    void drawBrushCursor();
    // The brush ring lying on the surface under (x, y) (#25, Preferences > Cursor > Cursor follows surface);
    // false when that point is off the model (the flat screen ring is drawn instead). `ring` false: only the
    // centre and the symmetry copies' dots (Hide ring while stroking). `focal`: the Falloff the inner ring shows.
    bool drawSurfaceCursor(ImDrawList* dl, float x, float y, float radiusPx, float focal, ImU32 col, bool ring);
    bool sizeRingPreview_ = false; // the last ring drawn was the S / O pop-up's preview (UI tests: size_ring_preview)
    float sizeRingPreviewPx_ = 0.0f; // its radius, pixels (UI tests: size_ring_px)
    float sizeRingPreviewValue_ = 0.0f;       // the value it shows (Intensity 0..1: the disc inside the ring)
    bool sizeRingPreviewIntensity_ = false;   // an Intensity pop-up's preview: a disc in the ring
    std::vector<glm::vec3> cursorRing_, cursorInner_; // scratch, kept to avoid allocating per frame
    bool surfaceCursorShown_ = false; // the last cursor drawn lay on the surface (UI tests: surface_cursor)
    int surfaceCursorFlat_ = 0;       // cursors drawn flat (UI tests: surface_cursor_flat, since the last read)
    float surfaceCursorTilt_ = 0.0f;  // how far the last one on the surface leans from the view, degrees (UI tests: surface_cursor_tilt)
    SurfaceUnder shownSurface(float x, float y, glm::vec3& at) const;
    bool smoothColourTagShown_ = false;  // the last cursor drawn carried the Shift-in-Paint-mode tag (smooth_colour_tag)
    bool smoothBordersTagShown_ = false; // the last cursor drawn carried the "Smooth: face group borders only" tag (UI tests: smooth_borders_tag)
    int frontFacesSeen_ = -1;        // Front faces only as the last cursor saw it (-1: not yet); the tag shows when it turns on
    double frontFacesTagUntil_ = 0.0; // ImGui time: the cursor tag shows until then, fading over its last half second
    bool frontFacesTagShown_ = false; // the last cursor drawn carried the "Front faces only" tag (UI tests: front_faces_tag)
    // The mask shapes' cross says whether Visible surface only is on: its tag stays while it is on; off, "Through the model" shows for about 2 s
    // when the cross appears or the setting changes, then fades (UI tests: mask_shape_tag, 0 none, 1 Visible surface only, 2 Through the model).
    int maskShapeTag_ = 0;
    int maskShapeSeen_ = -1;          // the setting as the last cross saw it (-1: no cross yet)
    double maskShapeTagUntil_ = 0.0;  // ImGui time: the "Through the model" tag shows until then, fading over its last half second
    bool ringShown_ = true;           // the last cursor drawn had its ring (UI tests: cursor_ring)
    void updateTitle();

    int runRecording(); // also runs UI tests (options_.uiTest)
    int runUiTest(int width, int height, int fps);
    std::unique_ptr<Demo> demo_;
    float uiScale_ = 1.0f; // UI layout scale (fonts are rasterised at this scale)
    bool uiScaleDirty_ = false;          // the UI scale may have changed: applyUiScale before the next frame
    float displayScaleOverride_ = 0.0f;  // UI tests (display_scale): the display's content scale, 0 = the real one
    struct TouchDisplay { int w = 0, h = 0; } touchDisplay_; // UI tests (touch_display): an Android screen's pixel size (0 = not faked)
    bool phoneCards() const;        // a touch layout in a phone-sized window: the first-run cards are a sheet (PhoneSheet.h)
    bool sheetCards() const;        // the modal cards (membership, What's New, appeal) as a sheet: a phone, or any touch screen held upright (FirstLoad.h)
    // The first-load pop-ups, one at a time in one place (FirstLoad.h, PanelFirstLoad.cpp): the welcome, then the notes along the
    // bottom of the view in a fixed order, then the full and small membership cards.
    FirstLoadState firstLoadState() const;      // what is on screen and what waits, this frame
    void tickFirstLoad();                       // every frame (drawSupportUi): whose turn it is, and the beat between two notes
    bool noteTurn(FirstLoadNote n) const { return firstLoadTurn_ == n; }
    bool firstLoadNotesPending() const;         // a note is still to come (the membership cards wait for them)
    CanvasRect noteRoom() const;                // the 3D view inside the safe area (a phone: the whole safe area)
    bool beginNote(const char* name, FirstLoadNote which, float logicalW, ImGuiWindowFlags extra, bool* open = nullptr, float bgAlpha = 0.96f); // bgAlpha < 0: the role surface's own
    void endNote();                             // End() of a beginNote, restoring its font scale and styles
    void noteBox(const char* id);               // files the current window's rect for the tests' placement checks
    struct NoteBox { std::string id; ImVec4 rect; int frame = 0; };
    std::vector<NoteBox> noteBoxes_;
    FirstLoadNote firstLoadTurn_ = FirstLoadNote::None;
    FirstLoadNote firstLoadLast_ = FirstLoadNote::None;
    double firstLoadBeatUntil_ = 0.0;
    float noteTextScale_ = 1.0f;                // the current note's own text boost
    float noteFit_ = 1.0f, noteMaxH_ = 0.0f;    // a note taller than its room shrinks its text until it fits (endNote)
    std::string noteFitFor_;
    float noteBottom_ = 0.0f; // the next note stays above this y (0: down to the room's own bottom)
    int drawPhoneSheet(const PhoneSheet& sheet); // PanelPhoneSheet.cpp: kPhoneSheetNone, kPhoneSheetClose or the footer button pressed
    bool touchLayout() const;       // fingers are the pointer: Android, iPad, or a UI test faking a touch screen (touch_display): dismiss controls get 44 px hit areas (ui::DismissHit)
    bool touchSizeControls() const; // fingers (Android, or touch_display in a test): the welcome's size row and View > Interface size
    void drawUiSizeRow();           // the welcome's row: smaller / larger / Automatic, live (PanelSupport.cpp)
    float pixelDensityOverride_ = 0.0f;  // UI tests (pixel_density): the window's pixel density, 0 = the real one
    float fontDensity_ = 1.0f;           // framebuffer px per logical px the font atlas was rasterised at
    float targetFontDensity(float scale) const; // what fontDensity_ should be at UI scale `scale` (the window's display)
    float baseUiScale() const;           // the scale before Menu size: Preferences' choice or Automatic (Config.cpp)
    int menuSizePct() const;             // Menu size now, percent
    bool menuSizeIsPhone() const;        // a phone class window (short side under shell::kPhoneShortSide logical px at the base scale)
    int menuSizeMax() const;             // its top: 130, a phone's 110
    void setMenuSize(int pct);           // 0 = back to the default; rebuilds the UI live
    // The edges (Shell.cpp drawEdges, ShellGeometry.h computeEdges): how each line looks, and the press or drag on one now.
    struct EdgeLook {
        float ease = 0.0f;  // 0 at rest .. 1 hot (wider, brighter)
        bool drawn = false; // drawn hot this frame (UI tests: grabbers_shown)
    } edgeLook_[kEdgeCount];
    struct EdgeDrag {
        int id = -1;
        bool dragging = false, cancelled = false, startOpen = false;
        float start = 0.0f;     // the panel's size when the press began (logical px; 0 folded)
        float startTile = 64.0f; // the Library's thumbnails and rows then
        int startRows = 2;
    } edgeDrag_;
    // When each "Tap to show the tools" bubble began, in this app's ImGui time (a second app in one process counts anew).
    double handleHintSince_ = 0.0, sculptHintAt_ = 0.0, p27HintSince_ = 0.0;
    bool handleHintDrawn_ = false; // the first-time "Tap to show the tools" bubble was drawn this frame (the UI test reads it)
    double grabberCueUntil_ = 0.0; // the one-time cue after the first fold: that line stays wide until then
    int edgeCue_ = -1;             // ...the line it is
    std::vector<CanvasRect> foldChips_; // the folded panels' line zones this frame (UI tests read their reach and overlaps)
    float targetUiScale() const;         // what uiScale_ should be now (Preferences, the display; Config.cpp)
    void applyUiScale();                 // rebuild fonts and style live when it changed (between frames)
    void buildUiFonts(float scale);
    void mergeCjkFont(float px, bool bold = false); // the Chinese, Japanese, Korean and Cyrillic glyphs into the font just added (all of them in that language's interface)
    Language fontsLanguage_ = Language::English; // the language the font atlas was built for (buildUiFonts)
    ImFont* fontCaption_ = nullptr;
    ImFont* fontCaptionSub_ = nullptr;

    SDL_Window* window_ = nullptr;
    SDL_GLContext glContext_ = nullptr;
    static inline SDL_Window* sharedWindow_ = nullptr; // shareWindow
    static inline SDL_GLContext sharedContext_ = nullptr;
    bool initialised_ = false; // init() got to the end (shutdown() takes down only what it made otherwise)
    bool running_ = true;
    std::string iniPath_;

    Document doc_;
    CommandRegistry commands_;
    Renderer renderer_;
    RenderSettings renderSettings_;
    Camera camera_;
    // Split view (SplitView.cpp, #171): the camera of the pane the pointer is not in, and that pane's auto-ortho flag.
    // The pointer's pane is always camera_ / canvasRect(): moving into the other pane swaps the two.
    Camera otherCamera_;
    bool otherAutoOrtho_ = false;
    int splitActive_ = 0; // the pane camera_ belongs to while the view is split: 0 = left / top, 1 = right / bottom
    bool splitOtherReady_ = false; // otherCamera_ set up (a start with the split on waits for a scene to frame)

    // Brush settings
    BrushType brush_ = BrushType::Standard;
    float radiusPx_ = 60.0f;
    float strength_ = 0.5f;
    Symmetry symmetry_;
    // Local symmetry's centre (symmetry_.pivot) follows the active Part: worked out again, outside strokes, when
    // the Part, its vertex count or the undo history changed (refreshSymmetryPivot, PanelMasking.cpp).
    uint64_t symmetryPivotKey_ = ~uint64_t(0);
    bool mirrorAboutPart_ = false; // Parts > Mirror copy: the plane goes through the Part's centre (else the world's)
    void refreshSymmetryPivot();
    // The symmetry arguments of the commands that follow the brushes' symmetry (symmetry, radial, radial_axis,
    // local), added to `args`.
    Args withSymmetryArgs(Args args);
    int symmetryCopiesDrawn_ = 0; // the cursor and its symmetry dots the last drawSurfaceCursor drew (UI tests: cursor_copies)
    bool invertToggle_ = false;
    bool frontFacesOnly_ = false;
    AutoMask autoMask_; // Sculpt > Brush > Auto-masking: the brush's own (BrushToolSettings::autoMask, PanelAutoMask.cpp)
    bool pressureStrength_ = true; // the global switches (Preferences > Tablet, the shelf)
    bool pressureSize_ = false;
    // The current brush's own (#122, kept per brush: core/BrushSettings.h): Use global, On or Off.
    PenPressure penSize_ = PenPressure::Global;
    PenPressure penStrength_ = PenPressure::Global;
    bool pressureSizeOn() const { return penPressureOn(penSize_, pressureSize_); }
    bool pressureStrengthOn() const { return penPressureOn(penStrength_, pressureStrength_); }
    void setPenPressure(bool size, PenPressure p); // this brush's (and a custom brush's recipe)
    void drawPenPressureSwitches(const char* id); // Pen pressure: Size / Strength [Use global | On | Off]

    // UI tests only (UiTestModes.cpp; nothing else calls them): what holds the viewport now, one "kind: name" each: a
    // mode a left drag goes to (mode: Draw Tube, mode: Insert, mode: Move ...), input still captured (input: drag 3),
    // an open overlay or modal (overlay: stroke popup). Empty when a plain stroke sculpts with the picked brush.
    std::vector<std::string> latchedForTest() const;
    bool pressIsBrushForTest() const; // no mode of PressTool is on: a press while strokes wait is another stroke
    void unlatchForTest(); // clears all of it, whatever the app's own exits do (between the mode matrix's cases)

    // Input / stroke state
    Drag drag_ = Drag::None;
    // Rotation drags: the unsnapped view, so Shift (snap to an axis) can be pressed and released mid-drag.
    Camera orbitRaw_;
    bool orbitStarted_ = false;
    // Orbit around the pointer: the surface point under the pointer as the drag began (picked once per drag; none
    // over the background or the axis gizmo's disc: the view turns about its target).
    std::optional<glm::vec3> orbitPivot_;
    bool orbitPivotPicked_ = false;
    bool panFromAlt_ = false;       // a pan started with Alt: releasing Alt mid-drag zooms
    bool forceTurntable_ = false;   // demos orbit like a turntable about the target whatever the preferences
    float mouseX_ = 0.0f, mouseY_ = 0.0f;
    float lastX_ = 0.0f, lastY_ = 0.0f;
    // Dabs are placed along the pointer's path (strokePath_), queued, and worked through for a limited time per
    // frame in the interactive loop, so a stroke on a huge mesh keeps its curve (core/StrokePath.h).
    StrokePath strokePath_;
    bool rollStroke_ = false; // this stroke rolls (set at the press: Dots or Lazy stroke with Roll on)
    RollTiler rollTiler_; // Roll (AlphaOptions::roll): the stroke lays tiles between the path's marks; rollTiler_.active() while it does
    DabQueue dabQueue_;
    double fusedDabs_ = 64.0; // how many dabs a fused batch takes (AsyncStroke.cpp: sized to kFusedBatchSeconds)
    double lastDabsQueued_ = 0.0; // when pumpStroke last handed the solver dabs (catch-up waits for a pause)
    std::vector<PathDab> strokeScratch_, rollScratch_;
    // The pen's way while it isn't known yet who takes the stroke, the picture or the mesh (ScreenFirst::Waiting): they want other steps, so it is
    // cut into dabs once that is known. Each as it was when it came; the press itself waits before them in dabQueue_.
    struct WaitingSample {
        float x, y, p0, p1, spacing; // (spacing: whole dabs)
        bool curved, keep;
    };
    std::vector<WaitingSample> waitingSamples_;
    int pictureParts(float spacing) const; // of a step, on the picture, which shows the way to the next dab too (ScreenSculpt::pen)
    void cutWaitingSamples();
    std::vector<glm::vec2>* strokeProbe_ = nullptr; // --measure-stroke: where each dab went (screen)
    std::vector<float>* strokeRadiusProbe_ = nullptr; // ... and its brush radius (px)
    std::vector<uint8_t>* strokeHitProbe_ = nullptr; // ... and whether it reached the surface (Help > Benchmark: 0 = off the model)
    bool slowTextureHint_ = false;    // a 16K stroke cost over 100 ms a dab: Tool > Texture Image says what helps (once per session)
    double dabSeconds_ = 0.0;         // what a dab of this stroke costs (running average), for the backlog limit
    bool interactiveStrokes_ = false; // App::run(): budgeted dabs and curved long gaps; other loops dab at once
    void drainStrokeDabs(double budgetSeconds); // places queued dabs; budget <= 0: all of them

    // --- Strokes on heavy meshes (AsyncStroke.cpp) ---
    // A sculpt stroke's dabs are placed on a solver thread while the main loop keeps drawing at the display's rate:
    // each frame the finished batch of dabs is uploaded (packed on the solver thread, render/Renderer.h) and the
    // next batch starts, and the dabs still waiting are drawn as a GPU preview (the ghost, render/Ghost.h) ahead of
    // the solver, the stroke's head and the brush cursor where the pen will be a frame later (core/PenPredictor.h).
    // The dabs, their order and so the geometry are those of the synchronous path. Preferences > Performance >
    // Predictive strokes (SF_PREDICTIVE_STROKE=0 / 1 overrides it).
    struct StrokeSolver;
    // Everything a dab reads besides the mesh, the BVH and the sculptor (which the solver thread owns while it
    // runs): taken on the main thread, by value, for each batch (dabSettings), so brush size, strength,
    // symmetry, the brush, its alpha, recipe and VDM can change mid-stroke without the solver thread seeing a
    // half-written value (they take effect from the next batch, as they did from the next dab before). The
    // alpha and the recipe are the stroke's own copies (strokeAlpha_, strokeRecipe_), which nothing changes.
    // Never on the solver thread: the painted texture and PBR channels (Mesh::texture: its tiles, shown() and dirty
    // tiles are edited on the main thread only, and the Texture Image panel runs texture commands). Painting strokes
    // stay in the frame loop (asyncStrokeAllowed), and nothing a batch does (dabAt without paint, the sculptor,
    // prepareStrokeUpload, which refuses slots with UVs) reads mesh->texture.
    struct DabSettings {
        float radiusPx = 60.0f, strength = 0.5f, smoothStrength = 0.5f, focal = 0.0f, maskStrength = 1.0f;
        float sprayScatter = 1.0f;
        float worldRadius = 0.0f; // World Size: the brush radius in model units (0: Size in pixels)
        PressurePoints pressureCurve; // the brush's own (after the tablet's global curve)
        bool smoothKeepVolume = false; // Smooth keeps the volume (smoothKeepVolume_, or the alternate smooth)
        bool accumulate = true; // Accumulate (accumulate_): off, a stroke does not pile up over itself
        bool smoothGroupBorders = false; // Smooth moves face group borders only (smoothGroupBorders_, #81)
        bool pressureSize = false, pressureStrength = true, invert = false, frontFacesOnly = false;
        bool connectedOnly = false, viewFalloff = false, surfaceDistance = false, contactFacing = false, visibleOnly = false; // the falloff options (Brush palette)
        float facingAngle = 180.0f;
        bool backfaceCulling = false; // the pick looks through faces turned away (renderSettings_.backfaceCulling, #68)
        AutoMask autoMask; // the brush's auto-masking (a copy: the solver thread's dabs point at it)
        bool mask = false, paint = false, sculpt = true, visible = true;
        bool faceGroup = false; // a Face group stroke: faceGroupId is the group (invert: it gives its border back)
        uint32_t faceGroupId = 0;
        AlphaOptions alphaOptions; // Follow stroke direction, Angle, Angle jitter, Scale / Position jitter (#76; Tile is the alpha's own)
        BrushType brush = BrushType::Standard;
        StrokeType strokeType = StrokeType::Dots;
        Symmetry symmetry;
        const BrushRecipe* recipe = nullptr;
        const BrushAlpha* alpha = nullptr;
        std::shared_ptr<const AlphaPool> pool; // the alphas each dab picks from (alphaPool_; null: just `alpha`)
        Stencil stencil; // (a copy: its image is shared and never changes, so the solver thread can read it)
        const VectorDisplacement* vdm = nullptr;
        std::shared_ptr<const VectorDisplacement> vdmOwner; // (keeps the VDM alive for the batch)
        bool operator==(const DabSettings&) const = default;
    };
    DabSettings dabSettings() const; // the live values (AsyncStroke.cpp)
    std::optional<DabSettings> pictureLiftSettings_; // as the pen came up: a size or strength changed since is not for the dabs still waiting (screenFirstDab)
    std::shared_ptr<const BrushAlpha> strokeAlpha_;   // this stroke's alpha and recipe (predictive strokes)
    std::shared_ptr<const BrushRecipe> strokeRecipe_;
    struct DabView { // what a dab on the solver thread sees (the main thread's may move on)
        Camera camera;
        CanvasRect canvas;
        DabSettings settings;
        std::vector<glm::vec2>* probe = nullptr; // --measure-stroke: where its dabs went
        std::vector<float>* radiusProbe = nullptr; // ... and their brush radius in pixels (verify replays it)
        std::vector<uint8_t>* hitProbe = nullptr; // ... and whether each reached the surface
        // The batch's last dab on the Part's mesh: written by the solver thread (dabAt), read by the main thread once
        // the batch is done (the hand-over orders them), for lastStrokeLocal_.
        mutable glm::vec3 lastHit{0.0f};
        mutable bool lastHitSeen = false;
    };
    // What a dab was queued with. On a heavy mesh the solver thread places it later, after pen up too: a wheel zoom, a turn of the view, [ or ],
    // a slider or a resize in between is for the dabs after it.
    struct QueuedView {
        Camera camera;
        CanvasRect canvas;
        DabSettings settings;
        bool operator==(const QueuedView&) const = default;
    };
    void queueDab(const PathDab& d); // dabQueue_.push, with the view it is queued with
    std::shared_ptr<const QueuedView> queuedView(uint64_t number) const;
    std::deque<std::pair<uint64_t, std::shared_ptr<const QueuedView>>> queuedViews_; // from this dab on; a new one only where something changed
    std::unique_ptr<StrokeSolver> solver_;
    // The mesh is right for a stroke before the graphics card has it (MeshRight.h). Frame loop only, all of these.
    uint64_t strokeMeshRight() const; // Sculptor::strokeId() of the stroke being landed whose points, normals and tree are in the mesh; 0: none. Strokes may still wait behind it
    bool meshRightSaid() const;       // (tests: the stroke thread's word alone)
    bool meshHold(MeshReaders::Reader reader); // reads the mesh across frames from here on, until meshRelease() or the reader's finish(). False: somebody is writing
    void meshRelease(const std::string& name) { meshReaders_.release(name); }
    bool meshMayWrite();                              // false: somebody still reads; ask again next frame
    void meshReadOver() { meshReaders_.finishAll(); } // nobody reads any more, now
    MeshReaders meshReaders_;
    std::atomic<bool> meshRightWanted_{false}; // somebody begins with it: the stroke thread wakes the frame loop then
    void meshReadForTests(); // (tests: SF_MESH_READ, looked up once a frame: "stays" or "ends" holds the mesh as soon as it is right, until it says "no"; "ends": Undo may end it)
    uint64_t meshReadHash_ = 0, meshReadStroke_ = 0;             // (... what it read there, and of which stroke)
    int meshReads_ = 0, meshReadsAsked_ = 0, meshReadsFinished_ = 0; // (... how often it began, was asked to end, was ended)
    // Set on the solver thread while it places dabs, and seen there only (dabAt): the main thread may be placing the next stroke's on the picture.
    inline static thread_local const DabView* dabView_ = nullptr;
    bool asyncStroke_ = false;         // this stroke's dabs go to the solver thread
    // Strokes on the picture (ScreenFirst.cpp; SF_SCREEN_FIRST=1, tests only).
    enum class ScreenFirst { Off, Waiting, Painting };
    bool screenFirstOn() const;
    bool screenFirstAhead() const; // the shown model is one for them: their programs are made while the view rests
    void cardAheadSoon();          // (AsyncStroke.cpp) the brush in hand is drawn on the card: what its drag needs is made at rest
    bool cardRoomShort(uint32_t id); // (PanelHardwareTier.cpp) ... but no room kept for it while memory is tight: it is the first to go
    double cardRoomLook_ = 0.0;      // (when it looks again)
    bool cardRoomShort_ = false;
    bool cardBesideShort_ = true; // ... for the places of a drag that begins behind another (cardRoomShort tells both)
    bool screenFirstSoon() const;  // this app and card may have such a model later
    bool screenFirstProcessors() const;
    bool screenFirstMicroBig(const ScreenSculpt& pic, float x, float y, float pressure) const; // on a Micro level: the brush there is one that moves its base (else the grid takes the stroke)
    const char* screenFirstRefusal(bool anyBrush = false, bool anySymmetry = false); // why the running stroke can't be one (null: it can)
    void screenFirstBegin();
    bool screenFirstMark(const char* when); // a crash from here on turns them off at the next start; false: not on disk yet
    bool screenFirstWasMarked();
    void screenFirstUnmark();
    std::string pictureMarkPath() const;
    std::future<void> pictureMark_;
    bool pictureMarked_ = false;
    bool screenFirstReady(bool last); // false: the dabs wait for the next frame's picture (`last`: they can't)
    bool screenFirstDab(float x, float y, float pressure, float share);
    void screenFirstShow(); // this frame's dabs to the view
    void screenFirstStampTo(float x, float y); // Drag Stamp and Slide Stamp (ScreenFirstStamp.cpp)
    void screenFirstStampDab(float x, float y, float pressure);
    void screenFirstStampAt(float x, float y, float pressure);
    bool screenFirstStampPress(float x, float y);
    void screenFirstStampLast();
    bool stampQueued_ = false; // the waiting dab is a stamp's
    // A stroke whose pen has lifted waits here for the solver thread, which lays them on the mesh one after the other, each its own
    // undo step. The picture has them all; the next stroke goes on from it (screenFirstPress), and never waits for the mesh.
    struct PictureStroke {
        ScreenSculpt pic;
        std::shared_ptr<const CoveredShells> covered; // faces of another shell it must leave alone (null: one shell)
        std::optional<SymCopy> copy;                       // its one mirror image (screenFirstCopy())
        std::shared_ptr<const CoveredShells> coveredImage; // ... and what `covered` is to the pen, to the image: by its own eye
        std::string label;
        bool begun = false; // its undo record is open
        size_t taken = 0;                    // (SF_STROKE_LOG) main thread: runs of the pool found taken from press to lift, ThreadPool::takenHere()
        double dearestMs = 0.0;              // its dearest whole dab: no budget for a frame can cut that
        double dearestShownMs = 0.0;         // the dearest showing of a dab only begun
        int over50 = 0, over100 = 0;         // how many took longer, ms
        double dabMs = 0.0, shownMs = 0.0; // its whole dabs; what its frames showed of the next one
        double frameMs = 0.0, worstMs = 0.0; // both together since the last frame; in the frame with the most
        Uint64 lift = 0;
        uint64_t number = 0;
        size_t ahead = 0; // `pic` has begun on this picture, taken at rest (Renderer::pictureAheadReady); 0: on none
        ScreenSculpt::Press press; // what ScreenSculpt::ground() got at its press, or would have on a new picture
        PicturePickFrom from;      // ... and what its dabs are picked with
        std::shared_ptr<PicturePick> pick; // while the pen is down, on a mesh that stands still
        // Begun on others' picture, and those are on the mesh by now: laid ahead as drawn while it touches nothing of theirs, else done again there too.
        enum class Ahead : uint8_t { No, Drawn, Again, Never } laidAhead = Ahead::No;
        std::shared_ptr<PicturePick> againPick; // what it is done again with
        PictureWeights weights; // what it may move: one list, made beside the pen (LayAheadWorker::Stroke::weigh) or at its lay, gone once it is laid or taken back
        bool weighed = false;   // ... made; the worker's until its take() or drop() is back
        size_t lookedAt = 0;                    // its dabs asked for that crosses() has seen
        std::shared_ptr<PicturePoints> points; // one for all strokes on a picture
        std::shared_ptr<MeshNow> now;          // the same: the mesh, for a pen that is down while they go onto it
        // Undo takes a stroke back as long as it is not with the renderer. Before it moves the mesh: the thread that lays it says Moves first, the one that takes
        // it back says Dropped, and whoever comes second leaves it to the other. After that Undo says Back, and the thread puts every point where it was
        // (screenFirstBack) instead of handing the stroke over; Laid: it was ready to, and goes back when it is started once more.
        enum Turn : int { Open, Moves, Dropped, Back, Laid };
        struct Lay { // one laying of it: a stroke that Redo brings back gets another, the thread may still be busy with this one
            std::atomic<int> turn{Open};
            std::shared_ptr<MeshNow> now; // the stroke's
            bool laid = false, wentBack = false; // the thread's, read once it is done: it is on the mesh; it was, and nothing of it is left
            uint64_t stamp = 0;                  // the mesh before it (Mesh::changeStamp; 0: it can't go back to that, see noWay)
            const char* noWay = nullptr;         // ... why not
            uint64_t normals = 0;                // Mesh::normalsChange since
        };
        std::shared_ptr<Lay> lay = std::make_shared<Lay>();
        // In pictureStrokes_ in the place of a stroke that goes back, until the mesh is as it was. It shows nothing, and whoever asks whether the mesh is free hears no.
        std::shared_ptr<PictureStroke> goesBack;
        // Once dropped, the place in the history it is redone from: after this step of this Part. Null `after`: after the strokes still waiting.
        std::optional<uint64_t> after;
        uint64_t forgotten = 0;
        uint32_t part = 0;
    };
    std::shared_ptr<PictureStroke> picture_; // the one being painted
    std::deque<std::shared_ptr<PictureStroke>> pictureStrokes_;
    // On the mesh (an undo step, the next stroke may begin), not on the graphics card yet: afterLiftBusy(). A turned view draws these over what the card has,
    // as it does pictureStrokes_. All in both lists come from ONE picture: a new one is read only when both are empty (screenFirstShow, afterLiftFinish).
    std::deque<std::shared_ptr<PictureStroke>> pictureOnMesh_;
    void screenFirstOnCard() { pictureOnMesh_.clear(); } // in the call that gives the card all of them
    // Taken back by Undo before they were on the mesh, the next to redo last: steps newer than any the history has to redo. Redo lays them again from their dabs.
    std::vector<std::shared_ptr<PictureStroke>> pictureUndone_;
    ScreenSculpt::Weight screenFirstAsks(const std::shared_ptr<const CoveredShells>& covered) const; // Press::atReach of them
    std::optional<SymCopy> screenFirstCopy(); // the mirror a stroke on the picture has; none: no mirror, or symmetry it doesn't take
    std::shared_ptr<const ScreenSculpt::Twins> pictureTwins_; // made at rest, or by the last mirrored stroke laid; the laying thread's while it runs
    uint64_t pictureTwinsAt_ = 0;                             // the mesh (changeStamp) it was made from, or that mirrored strokes have led to since
    std::vector<uint64_t> pictureTwinsAtSteps_;              // ... and the history positions (UndoStack::topSeq) it is whole at: undo and redo back to one keep it
    uint64_t pictureTwinsRevision_ = 0;                      // doc_.undo.revision() when last looked at: only a move of the history goes by the positions
    bool pictureTwinsCurrent_ = false;                        // (true of the mesh as the stroke being laid began)
    size_t pictureTwinPresses_ = 0;                           // presses that had it
    struct PictureTwinsAhead { // the copy of the mesh the list is made from aside, taken a slice a frame
        std::vector<glm::vec3> positions;
        std::vector<uint8_t> used;
        SymCopy copy;
        uint64_t change = 0, stamp = 0;
        int frames = 0;
        double ms = 0.0, worst = 0.0;
        std::chrono::steady_clock::time_point askedAt{}; // the thread was asked for it
        std::future<std::shared_ptr<const ScreenSculpt::Twins>> making;
    } pictureTwinsAhead_;
    void screenFirstTwins();      // a slice of it, or the list once made
    void screenFirstTwinsTaken(); // (the made list, taken over)
    PictureWeights pictureImageWeights_;                      // as pictureWeights_, for the image
    bool screenFirstUndo();                   // the newest stroke not on the mesh yet goes. False: there is none, or it moves the mesh already
    bool screenFirstRedo();                   // ... and comes back
    bool screenFirstCanRedo() const;
    void screenFirstUndoneAfter();            // no stroke waits: the next to redo comes after the last step
    // Tests (SF_UNDO_FRAMES=1): every frame from such an undo on, compared at the end with the last one (undo_frames_over in UiTest.cpp).
    struct UndoFrames {
        struct Frame { std::vector<uint8_t> rgba; uint64_t view = 0; size_t times = 1; bool waits = false; };
        std::vector<Frame> frames; // the same frame again: times
        Frame now; // the last one drawn, undo or not
        int w = 0, h = 0, round = 0;
        bool on = false;
    } undoFrames_;
    void undoFrameDrawn(int fbW, int fbH, int samples);
    double undoFramesOver(); // the pixels the worst frame has wrong
    static int undoBroken(); // tests: 1, the picture stays when a stroke is taken back; 2, the strokes still waiting aren't drawn (SF_UNDO_BROKEN)
    size_t pictureDropped_ = 0; // strokes Undo took back that way, since the start (tests)
    double pictureDropMs_ = 0.0; // how long the last one took it (tests)
    std::shared_ptr<PictureStroke> pictureSpare_; // (its memory, for the next, once nobody else holds it)
    ScreenSculpt::Scratch pictureScratch_;
    bool pictureByCard_ = false; // the picture that stands is moved by the card (Renderer::pictureByDabs)
    ScreenSculpt pictureAgain_; // a stroke begun on others' picture, done again where it is laid (ScreenSculpt::again); that thread's
    size_t pictureSeconds_ = 0, pictureRedone_ = 0; // how many there were; how many of them were
    // What that costs the stroke under the pen meanwhile: its frames while one is done again (the log says the longest).
    enum class AgainRuns : uint8_t { No, Now, Over }; // Over: since the last frame
    std::atomic<AgainRuns> pictureAgainRuns_{AgainRuns::No};
    Uint64 pictureFrameAt_ = 0; // the last frame with the pen down on a picture; 0: that wasn't one
    double pictureAgainWorst_ = 0.0;
    int pictureAgainFrames_ = 0;
    void screenFirstAgainFrame();
    // A stroke on a mesh that stands still till its lift is laid beside it while the pen draws; the rest at the lift (screenFirstLay). Off: SF_PICTURE_LAY_AHEAD=0.
    std::unique_ptr<LayAheadWorker> pictureAhead_;
    void screenFirstAheadNext(); // ... of a stroke begun on others' picture
    bool screenFirstAheadBegin(bool again);
    void screenFirstLayAhead();                          // picture_ has begun
    void screenFirstAheadDrop(PictureStroke* p) { // the mesh is free of it
        if (!pictureAhead_ || !p) return;
        pictureAhead_->drop(p);
        p->weights = {}, p->weighed = false;
    }
    void screenFirstAheadGuard(); // each frame: a mesh marked while a stroke is laid ahead on it is no longer read
    size_t pictureAheadCaught_ = 0; // ... how often it was, since the start: never, if all who change the mesh wait for the stroke first (tests)
    ScreenSculpt::View pictureView_; // of the picture as it was read
    std::vector<uint64_t> pictureWaiting_; // the strokes the renderer moves the mesh by until it has them
    bool pictureWaitingWhole_ = false;     // ... with every dab of theirs
    std::shared_ptr<PictureStroke> screenFirstTurned(); // the drawing of a turned view with the waiting strokes in it, to begin one on
    int picturePressWaits_ = 0;              // presses that waited for strokes being laid, since the start
    const char* pictureWaitWhy_ = "";        // why screenFirstPressNow said no
    size_t picturePlaces_ = 0;               // a held press waits only for this many strokes waiting to be one fewer (screenFirstHeld); 0: for something else
    const char* pictureWaited_ = nullptr;    // the press on hold: why it waits, and since when (the log)
    Uint64 pictureWaitedFrom_ = 0;
    bool replayingHeld_ = false; // replayHeldPointer: its presses came earlier
    enum class PictureFrame : uint8_t { No, Asked, Drawn }; // the whole frame of a turned view a held press waits for
    PictureFrame pictureFrame_ = PictureFrame::No;
    bool pressAskedFrame_ = false; // the press in hand, or the first of those held, has asked for its whole frame
    bool pressMayAskFrame();
    bool pictureBackDrawn_ = true; // a frame without the stroke that goes back has been drawn: a press can take its picture from it
    // (tests: SF_PICTURE_HOLD, looked up once a frame: the stages the laying thread waits in, a bit each: 1 "moved", 2 "packing", 3 "packed" until Undo wants the stroke
    // back, 4 "back", 5 "moving", the mesh about to move, 6 "starts", before any of it, and 7 "right", about to say that
    // the mesh is right, until it is gone from there; and the one it is waiting in)
    std::atomic<int> pictureHold_{0}, pictureStage_{0};
    bool pictureHoldOver_ = false; // (the script has failed: nothing is held any more)
    int pictureDabsAstray_ = 0; // (tests: dabs on the picture that saw what the stroke thread places its own with)
    bool pictureStrokeKept() const; // (tests: the stroke thread keeps one in memory)
    std::atomic<int> pictureTakenAway_{0}; // (tests: strokes whose picture was dropped while the thread read it)
    int pictureBacks_ = 0, pictureBacksWhole_ = 0; // (tests: strokes that went back from the mesh, and those that left it as it was to the bit)
    void screenFirstHoldStage(int stage, const PictureStroke::Lay& lay); // (tests)
    void screenFirstBack(PictureStroke::Lay& lay); // the thread that laid it
    bool screenFirstUndoMoved(const std::shared_ptr<PictureStroke>& p);
    void screenFirstBackDone();
    void screenFirstHeld();
    uint64_t pictureNumber_ = 0;
    size_t dabsThinned_ = 0; // dabs left out because the stroke fell behind the pointer (DabQueue::thin), since the start (tests)
    size_t dabsHandedOver_ = 0; // ... of them, those of a pen that moved on before it was settled whether the picture or the mesh takes the stroke (tests)
    size_t dabsMade_ = 0; // dabs cut from the pointer's way, before they are queued, since the start (tests)
    std::atomic<size_t> dabsRun_{0}; // dabs taken from the queue and run, on either thread, since the start (tests)
    size_t pictureKeptDeep_ = 0; // points of the last one laid that a Clay dab found far below its plane (tests)
    std::atomic<size_t> pictureAgainAhead_{0}; // strokes on a standing picture, done again beside the pen, all or part (tests)
    std::atomic<size_t> pictureAheadUsed_{0}; // ... that were laid ahead beside the pen, all or part
    size_t pictureLaid_ = 0; // strokes of the picture that are on the mesh, since the start (tests)
    void screenFirstWaiting();
    std::shared_ptr<PictureStroke> newPictureStroke();
    void screenFirstCheck(const ScreenSculpt::View& v);
    bool screenFirstPress(float x, float y, Uint8 button); // a press while they are being laid: true when it needn't wait
    bool screenFirstPressNow(float x, float y, Uint8 button);
    bool screenFirstNearOther(float x, float y);
    bool viewPress(float x, float y, Uint8 button); // a press that only moves the view: true when it did
    bool cutPress(float x, float y, Uint8 button);  // ... that begins a Cut shape or places its next point, a hide or a mask box: the same
    void viewBegins();                              // ... and the drag it begins, whatever waits
    bool screenFirstRelease(bool mayWait = false);                // the pen lifts. False: there was no such stroke
    ScreenSculpt::Cast screenFirstCast(bool frontOnly = false) const;
    PicturePickFrom screenFirstPickFrom(const ScreenSculpt& pic) const;
    ScreenSculpt::Weight screenFirstWeight() const;
    void screenFirstLay(PictureStroke& p);    // onto the mesh (the solver thread's, or here)
    void screenFirstStart();                  // the next one to the solver thread
    void screenFirstPump();                   // once a frame
    void screenFirstDone();                   // the first one is on the mesh: its undo step
    bool screenFirstFlush();                  // all of them, now. False: there were none
    void screenFirstShot(const char* prefix, int which); // SF_PICTURE_SHOTS=prefix
    int screenFirstShots_ = 0;
    ScreenSculpt::Dab screenFirstBrush(const ScreenSculpt& pic, float x, float y);
    void screenFirstGround();
    static bool screenFirstTakes(BrushType b); // the picture has this brush: the one place that says so
    void screenFirstGather();        // its points, a part each frame while nothing else goes on, so the press needn't read them
    ScreenSculpt::Taken pictureTaken_;
    bool pictureTakenAll_ = false;
    size_t pictureBegins_ = 0; // the picture taken at rest that a stroke begins on in the next frame (screenFirstNear)
    size_t pictureCardBegun_ = 0; // the last one begun on the card before a press (screenFirstNear)
    int pictureCardFrames_ = 0;
    double pictureCardMs_ = 0.0;
    size_t pictureEmpty_ = 0;  // the one that shows nothing of the model: not looked through again
    void screenFirstRestOver();
    void screenFirstForget(); // once a frame: no picture for a while, or the new engine off, and its memory is given back
    double pictureGoneAt_ = 0.0;
    void screenFirstNear(); // once a frame: the pen has come over the view with nothing to do yet, and what the next picture wants is taken, a piece a frame
    uint64_t screenFirstShown() const;
    void screenFirstGiveBack(); // at rest: what strokes laid ahead have left in the process goes back to the system
    double pictureStillAt_ = 0.0; // since when no stroke is in hand or on its way (screenFirstGiveBack), seconds; 0: one is
    std::atomic<size_t> pictureGivenBack_{0}; // so often (tests)
    void screenFirstAway(); // the window is minimised or hidden: given back now
    glm::vec2 pictureNear_{-1.0f};
    double pictureNearAt_ = 0.0; // the pointer last moved over the view
    int pictureNearFrames_ = 0;
    double pictureNearWorst_ = 0.0, pictureNearFrame_ = 0.0; // ms: of one piece, and from one of these frames to the next, the longest
    Uint64 pictureNearLast_ = 0;
    bool pictureOff_ = false; // this session: the last one crashed with strokes on the picture in use (rollBackPictureStrokes)
    bool pictureOffSaid_ = false; // ... and a stroke on a heavy model has said so
    void rollBackPictureStrokes(bool crashed); // at start
    void sayPictureOff();
    std::string pictureWhy_; // why the last stroke on a heavy model went today's way; empty: it did not
    std::shared_ptr<PictureStroke> pictureRest_; // the last one, on the mesh, its picture still standing (screenFirstDone)
    int pictureRestFrames_ = 0;   // it stood for since
    double syncMs_ = 0.0;         // the last frame's syncScene()
    bool afterLiftBusy() const;   // work for the laid stroke that is still spread over the next frames: the scene is drawn after it
    void afterLiftStep();
    unsigned strokesBegun_ = 0; // drag_ has become Stroke so many times
    StrokesSeen strokesSeen_;
    void afterLiftOver();
    size_t coarseUnderPen_ = 0; // tests: frames that made coarse levels while the pen was down on a picture
    uint64_t freeCardMemoryMB() const; // 0: the driver doesn't say, or it is the computer's own memory
    int afterLiftAtOnce_ = 0;     // tests: scenes drawn in the frame of a swap, though nothing asked for it
    size_t roundsUnpacked_ = 0;  // tests: rounds of a drag whose packing the lift broke off
    size_t dragTwice_ = 0;        // tests: frames that would show a drag over points which have it already
    void noteDragTwice() { dragTwice_ += renderer_.drawsDrag() && (!liveMove_.active || (liveMove_.laid && !afterLiftBusy() && !liveMoveHeld())); }
    void afterLiftFinish();       // ... all of it now: a new picture is wanted
    size_t pictureRestUndo_ = 0;
    uint64_t pictureRestMesh_ = 0; // Mesh::changeStamp
    uint64_t pictureRestHeights_ = 0; // a Micro level's (MicroMesh::revision; 0: none)
    // SF_AFTER_LIFT_FRAMES (tests): every frame of a turned view drawn while a stroke waits or is on its way to the card, against the finished one of that view.
    struct AfterLiftFrames {
        struct Frame {
            glm::mat4 view, projection;
            float scale;
            bool proxy, sent; // sent: the stroke is on the mesh and on its way (else still being laid)
            int w, h, samples;
            bool coarse; // drawn in its coarse levels, as for a moment after every turn
            std::vector<uint8_t> rgba;
        };
        std::vector<Frame> frames;
        int quiet = 0, comparedSent = 0;
        int bare = 0; // the same turn without a stroke: 1 asked for (a script's after_lift_bare_turn), 2 under way
        glm::mat4 bareFrom{1.0f};
        std::vector<Frame> kept; // the coarse ones of the last turn with a stroke: against the finished model's coarse levels, at the same turn once more
        int coarseCompared = 0, empty = 0; // empty: turns with a stroke of which nothing was compared, or no coarse frame the second time
        long long coarseOff = 0;
        std::vector<std::pair<glm::mat4, long long>> excused[2]; // the view and edge pixels excused in the worst frame of each turn: with a stroke, without
        long long missing = 0; // frames, the turning ones too, in which a stroke the card lacks was not drawn over the model
        long long off = 0, changed = 0; // changed: pixels that differ at all from one frame to the next before the swap, same view
    } afterLiftFrames_;
    void afterLiftWatch();
    bool viewShotAsked_ = false; // (a script's view_shot: the next frame to SF_PICTURE_SHOTS)
    Uint64 liftAt_ = 0;               // (SF_STROKE_LOG: the last painted stroke's lift)
    bool pressIntoLevels_ = false;    // ... and whether the press came while coarse levels were being made
    Uint64 pressAt_ = 0; // (SF_STROKE_LOG: a press whose first dab has not been placed)
    void notePressDab();
    void startStrokeEndWork();
    ScreenFirst screenFirst_ = ScreenFirst::Off;
    int screenFirstWaits_ = 0;
    std::vector<float> screenDepth_;
    Camera screenFirstCamera_;
    // The Part under the strokes (ScreenFirstParts.cpp): its place, and what else the picture shows.
    glm::mat4 screenFirstPlace_{1.0f};
    uint32_t screenFirstPart_ = 0;
    uint64_t pictureRestScene_ = 0;
    const char* screenFirstPlaceRefusal();
    bool screenFirstHold(ScreenSculpt::View& v, bool card, bool atRest = true); // the last frame as the picture, seen from the active Part's own space; atRest: one taken before the press will do (asks the mesh whether it still holds)
    bool screenFirstSameView() const;            // the camera and the Part's place are the picture's
    float screenFirstPixelsPerDepth(const ScreenSculpt& pic) const; // pixels for one unit of the scene (the Part may be scaled)
    uint64_t screenFirstScene() const;           // changes with any Part's place, look, visibility or mesh
    bool testPicture_ = false;                   // (`interactive_strokes picture`: the tests' own loop draws the view, so strokes find a picture)
    bool strokeFinishing_ = false;     // released: the solver places the last dabs, the UI carries on
    int strokeClosingDabs_ = 0;        // dabs the last closing round placed (--ui-test stroke_closing_dabs)
    int strokeEndLeftovers_ = 0;       // strokes of the solver thread that left normals to the main thread at their end (stroke_end_leftovers)
    int strokeEndRepacks_ = 0;         // ... whose end left vertices for the next frame to pack (stroke_end_repacks)
    int strokeFinalizeCount_ = 0;      // finalize batches since the release (the bench's finalize_count: 1 expected)
    double strokeEndWorkMs_ = 0.0;     // the released stroke's end work (flush, upload packing, finishStrokeNow), not its dabs: the bench's release split
    bool predictiveStrokes() const;    // the preference (and its environment override)
    bool previewStrokes() const;       // the stroke's dabs draw the predictive preview (predictive, or SF_BG_GHOST)
    bool fastBigBrushes() const;       // SF_ADAPTIVE_DABS=1 only (benches and tests); no setting turns it on
    bool draftStrokes() const;         // Draft Strokes (SF_DRAFT_STROKE=0 / 1 overrides)
    // Keep Strokes Editable (SF_KEEP_EDITABLE=0 / 1 overrides), unless memory is short: the floor tier under 8 GB, or
    // under 1 GB free now (the status line says so once). Strokes then run exactly as before.
    bool keepStrokesEditable();
    bool inkGuardSaid_ = false;
    bool backgroundDabs() const;       // a heavy mesh's dabs on the solver thread without the preview (SF_BACKGROUND_DABS)
    bool asyncStrokeAllowed() const;   // the stroke beginning now may use the solver thread
    bool solverBusy() const;
    bool roundUnpacked(); // a round the lift broke off before its points were packed is done, and pumpStroke has not taken it in yet
    void layGo(); // (tests: a stroke held by SF_MOVE_LAY_MS=held is laid)
    void solverWait();                 // waits for the dabs in flight and commits them
    void pumpStroke();                 // per frame: commit what the solver finished, start its next batch
    void commitSolverBatch(bool lastLayNext = false); // (true: only from pumpStroke, which starts the last lay of a lifted stroke right after it)
    void finishStrokeNow();            // the rest of endStroke: undo step, timings
    void takeStrokeEnd();              // ... and what the solver thread worked out for the timeline and the size readout
    void buildGhost();                 // per frame: the dabs not yet on the GPU, for the renderer's preview
    bool pickWith(const DabView& view, float x, float y, RayHit& hit) const;
    // Where a screen ray meets the surface as the last dabs placed describe it (the ghost's estimate).
    bool ghostSurface(const glm::vec3& origin, const glm::vec3& dir, glm::vec3& at, glm::vec3& normal) const;
    PenPredictor penPredictor_;
    glm::vec2 pointerLatest_{0.0f};   // the newest pointer sample of the stroke (window pixels)
    double pointerLatestAt_ = 0.0;    // its time (seconds)
    Uint64 pointerEventNs_ = 0;       // the pointer event being handled: when it happened (SDL ticks, ns; 0 = now)
    double pointerEventSeconds() const; // that, or now: the pen predictor's sample time (not when it's handled)
    double frameSeconds_ = 1.0 / 60.0; // running mean of the frame interval (how far ahead to predict)
    double prepSeconds_ = 0.0;         // running mean of what packing a batch's upload costs (the batch size)
    Sculptor::DabFrame ghostFrame_;    // the last placed dab's frame (the ghost's estimates start from it)
    float ghostEdge_ = 0.0f;           // mean edge length of the triangle the stroke began on (the preview's cavities)
    float ghostCurvature_ = 0.0f;      // the surface's curvature along the stroke (1 / radius, > 0 convex; 0 flat)
    glm::vec2 ghostHead_{0.0f};        // where the preview's head is on screen (--measure-stroke)
    bool ghostHeadValid_ = false;
    uint64_t commits_ = 0; // solver batches committed
    // --measure-stroke SF_MEASURE_POP=1: at each commit the view is drawn offscreen as it was (with the batch's
    // preview), as it is (the batch's result), and as it was without the batch's preview; the mean differences.
    bool popProbe_ = false;
    double popWith_ = 0.0, popWithout_ = 0.0, popWorst_ = 0.0;
    uint64_t popCommits_ = 0;
    glm::vec2 predictedPointer() const; // where the pen will be when this frame shows (the cursor, the head)
    static uint64_t meshStateHash(const Mesh& mesh); // --measure-stroke SF_MEASURE_VERIFY=1
    bool verifyStroke(uint64_t before, const std::vector<glm::vec2>& dabs, const std::vector<float>& radii);
    bool verifyHeld(uint64_t before, const std::vector<glm::vec3>& from); // a stroke on the picture beside a mask or hidden faces (ScreenFirstHeld.cpp)
    // SF_MEASURE_HELD_THEN=mask_clear, mask_invert or paint: right after the lift a second stroke and then the mask is changed, while both wait.
    struct HeldThen {
        std::vector<float> mask;          // as it was at the press
        size_t waiting = 0, steps = 0;    // strokes not on the mesh when the mask was to change; undo steps before the first of them
        bool now = false;                 // it changed at once, before they were laid
    } heldThen_;
    void changeMaskWhileStrokesWait(const char* how, glm::vec2 centre, float r);
    bool verifyHeldThen(uint64_t before, const std::vector<glm::vec3>& from);
    bool lastInputFinger_ = false; // ... from a finger: it comes with its press, never before it
    bool lastInputPen_ = false; // the last mouse event came from a pen (SDL_PEN_MOUSEID)
    bool penSeen_ = false;
    BrushType strokeBrush_ = BrushType::Standard;
    bool strokeInvert_ = false;
    // The brush material before a swatch set it, and what the swatch set: a plain colour picked afterwards gives the
    // roughness / metallic / channels back, so red after Gold is red paint, not red metal (beginPaintStroke).
    struct MaterialSwatchMemo {
        bool active = false;
        BrushMaterial before, applied;
        glm::vec3 color{1.0f};
    } swatchMemo_;
    glm::vec3 grabLast_{0.0f};
    // A grab (Move, Tendril, KelvinGrab) follows the pen's motion on screen, not where the pen points: when the view
    // turns under a still pen (a SpaceMouse with Hold during strokes off), the grabbed point stays where it is in the
    // world and the pen carries on from it (fenix, Discord 11-06: the model flew off as the cap turned).
    // grabScreen_: the pen's last position the grab used; grabScreenOffset_: from it to the grabbed point on screen.
    glm::vec2 grabScreen_{0.0f}, grabScreenOffset_{0.0f};
    bool grabStroke() const;     // a Move / Tendril / KelvinGrab stroke under way
    void regrabAfterViewMove();  // the view moved mid-grab: the grabbed point stays put (grabScreenOffset_)
    // Live Move: a Move drag isn't applied frame by frame; the graphics card draws it from the mesh at the press, the grab's own weights
    // (core/GrabField.h) and one vector, and the whole move goes onto the mesh once, on the solver thread, when the pen lifts. The card
    // draws the drag until the mesh has it.
    struct LiveMove {
        bool active = false; // the card draws the drag, from the points it holds; until liveMoveLanded
        bool laid = false;   // the mesh has the move (nobody applies it again); the card's points may still be on their way
        glm::vec3 center{0.0f}, delta{0.0f};
        float radius = 0.0f, scale = 0.0f;
        std::vector<glm::mat3> copies; // the drag's matrix for each symmetry copy (core/GrabField.h)
        // A drag of steps (core/CardSteps.h) instead of one vector. Which brush cuts them, how: its own path (Elastic Grab's: core/ElasticPath.h).
        bool steps = false;
        CardRun run; // (without the `onMesh` first steps of the brush's whole list: liveStepsGo)
        size_t onMesh = 0;
        size_t ahead = 0; // so many first steps of `run` are on the mesh and not on the card: the round the lift broke off (commitSolverBatch)
        ElasticPath path;
        std::vector<SymCopy> mirrors;
        std::shared_ptr<const GrabField> shares; // (what each point takes of the steps; null: all)
        bool moves() const { return steps ? run.count() > 0 : glm::dot(delta, delta) > 0.0f; }
        Uint64 lift = 0; // the pen has lifted (SDL_GetTicksNS): the move is being laid on the mesh
    } liveMove_;
    static bool liveMoveEnabled();
    GrabField grabField_;                 // (the press's weights, kept for their memory)
    void moveBegun(const DabParams& p, double ms); // the grab's set is there (worked out in `ms`): what it says of Front faces only
    bool liveMoveWeights(); // the grab begun, as the graphics card wants it (grabField_); on any thread that has the mesh
    void liveMoveBegin(const DabParams& p, bool sent = false); // (sent: the card has them already)
    // A big brush's points take 50 ms at 28 million triangles: the thread collects them too, the picture moves by the falloff's formula (early).
    // Visible surface only: which points a big brush sees takes up to seconds. The solver thread works that out, so nothing stands still
    // meanwhile; the pen's way adds up here, and the model takes all of it as soon as the set is there. A pen that lifts sooner loses
    // nothing (the move is laid as any other), what is asked meanwhile waits behind it, and Undo or Esc drops it.
    struct MoveSet {
        bool waiting = false; // the solver thread has it
        bool dropped = false; // Undo or Esc took the move back; until the next press (the pen may still be down)
        DabParams params;     // (the thread's own, with its own auto-masking: the brush can be changed meanwhile)
        AutoMask autoMask;
        Symmetry symmetry;
        glm::vec3 delta{0.0f}; // the pen's way so far
        std::atomic<bool> stop{false};
        std::atomic<bool> held{false}; // (tests: moveSetHold_, it isn't there until that is off, or something can't go on without it)
        bool early = false;                 // (the picture has the move already, by the falloff's formula: a big plain grab)
        bool sending = false;               // (worked out; its weights go to the card, a few milliseconds a frame)
        bool onCard = false, ready = false; // (the card may draw it; the thread has made its weights)
        double ms = 0.0;
        Uint64 since = 0;
    } moveSet_;
    bool moveSetShown_ = false;    // (the arc is on screen)
    double liveMoveWeightsMs_ = 0.0;
    bool moveSetBegin(const DabParams& p); // false: worked out here and now, as ever
    bool moveSetHold_ = false; // (tests: `move_set_hold on`)
    void moveSetReady(bool atOnce = false); // (commitSolverBatch, then pumpStroke until it is on the card; atOnce: somebody waits)
    void moveSetDrop();
    void drawMoveSetCursor(); // a turning arc at the pointer while it is worked out
    // The same for a drag of steps, once at its press (`run` as it is then: what the kind has of its own goes up). `shares`: what each point takes of it
    // (cardShares), the mask and hidden faces in it; without it a masked or partly hidden mesh is refused. An option of the brush that holds points back is
    // the caller's to look at. `mirrors`: the copies (empty: the symmetry's); one plain copy when the steps carry the symmetry themselves. False: the drag moves the mesh as it comes.
    bool liveStepsBegin(CardRun run, const glm::vec3& center, std::shared_ptr<const GrabField> shares = {}, std::vector<SymCopy> mirrors = {});
    bool liveElasticBegin(); // ... Elastic Grab's, from kelvinBegin
    void liveStepsGo(CardRun run); // the pen went on: the brush's whole list, from the press
    // A list that has grown long costs every point of every frame: its whole steps go onto the mesh on the solver thread while the pen goes on, and once their
    // points are on the card the list goes on without them. Once a frame.
    void liveStepsLay();
    Uint64 layBegan_ = 0;
    bool liveMoveRelease(); // the pen lifts: the solver thread lays the move; false: nothing to lay, or no loop to wait in
    void commitLiveMove();
    void liveMoveLanded(); // the card holds the moved points: drawn without the drag from here on (then buildGhost, if this frame had one)
    static bool liveMoveHeld(); // tests: SF_MOVE_HOLD=1, the card's points stay on their way
    bool grabPending_ = false; // Move: positions moved, normals and BVH not yet (queueGrab / flushGrab, once a frame)
    std::vector<glm::vec3> grabQueued_; // Move in the app's loop: the pointer's moves since the last frame, not yet applied
    bool grabStill_ = false; // Move: every point under the brush is masked or hidden, so the drag moves nothing (GrabField::still)
    void queueGrab(const glm::vec3& delta);
    void flushGrab();
    // Along the normal (from the discussions): Move, Tendril, Elastic Tendril and KelvinGrab strokes that began with
    // the invert key held (Preferences > Input > Along the normal) slide along the average normal under the brush
    // at the press instead of the view plane. alongNormalTarget: where the cursor puts the grabbed point.
    bool strokeAlongNormal_ = false;
    glm::vec3 alongNormalDir_{0.0f, 0.0f, 1.0f};
    glm::vec3 alongNormalAnchor_{0.0f};
    float alongNormalStartY_ = 0.0f;
    bool alongNormalBrush(BrushType t) const;
    void beginAlongNormal(const RayHit& hit, float radius);
    glm::vec3 alongNormalTarget(float x, float y) const;

    std::string status_;
    bool textureNoticeShown_ = false; // the "texture not shown on this GPU" status was given for the Part's texture
    bool lastCommandOk_ = true; // result of the last runCommand (UI tests check it)
    // Ctrl+W's last groups: the Part, the step on top of its undo stack right after the press (UndoRecord::seq, which an
    // undo back to it shows again) and the face group id, so Ctrl+W pressed again (no mask, nothing else done since, an
    // undo of a press included) re-rolls that group's colour instead of merging everything visible.
    struct GroupedMask {
        int part;
        uint64_t topStep;
        uint32_t group;
    };
    uint64_t undoTopStep() const { return doc_.undo.canUndo() ? doc_.undo.undoStep(0)->seq : 0; }
    std::vector<GroupedMask> groupedMasks_;
    bool showHelp_ = false;
    bool showAbout_ = false;
    std::string legalTitle_, legalText_; // About > License / Third-party notices read from the APK on Android (the text; empty: closed)
    bool showConnectAi_ = false; // Help > Connect an AI tool (PanelConnectAi.cpp; only while AI is on)
    std::string connectClient_ = "claude_code"; // its "Pick your tool" choice (a connect::Client id)
    float connectScale_ = 0.0f;                 // the UI scale it was last placed for
    void drawConnectAi();
    // Supporting SculptForge (Support.h): the app only ever opens the membership page or its Stripe checkout links in the
    // browser; nothing else changes.
    void openSupportPage(const char* source); // source: the entry point, the link's utm_campaign (supportPageUrl)
    void openSocialLink(int index); // kSocialLinks[index] in the browser (UI tests: the status bar only)
    void drawSocialRow(const char* where, ImVec2 at); // `at`: its left edge and vertical centre (screen) // the community icon row at the cursor: "welcome" or "about" (PanelSupport.cpp)
    float socialRowWidth() const;          // its width
    void openDiscordPage(); // kDiscordUrl in the browser (UI tests: the status bar only)
    void openSupportLink(const char* url); // one of the Support.h links (UI tests: the status bar only)
    void keepWindowInView(const CanvasRect& c); // after Begin: the window inside the view (PanelSupport.cpp)
    void drawSupportUi();               // the first-run welcome and the new-look note
    void drawSupportersSection();       // Help > About: the names from docs/supporters.txt, as plain text
    bool showWelcome_ = false;          // the first start (no project.json yet), or Help > Welcome
    // The first start's language (#44, PanelSupport.cpp): an OS language SculptForge ships starts in it, with a small bar
    // ("SculptForge is in Español. [Change]") for this session only; any other OS language keeps English and the
    // welcome's language row is the offer. Never in tests, renders, demos or a headless display.
    void offerFirstRunLanguage(std::string_view osTag); // the decision, from osLanguageTag() (UI tests: any tag)
    void drawLanguageRow();                              // the welcome's row: each language in its own script
    void drawLanguageBar(const CanvasRect& canvas);
    void openPreferencesSection(const char* subpalette); // Preferences with that section open and flashed
    bool languageBar_ = false;                           // the bar after an automatic switch
    Language languageBarFor_ = Language::English;        // (it goes when the language is changed another way)
    bool languageUnsaved_ = false;                       // the automatic choice isn't in ui.json yet (autosavePrefs)
    // project.json "input_style": the key style an install started with (the welcome's "Coming from" choice, or
    // SculptForge for a new install), used while ui.json (saved automatically) names none; -1: an install from before it,
    // which keeps the Classic sculpting keys it had.
    int startInputStyle_ = -1;
    // "SculptForge has a new look" (0.10.7, PanelSupport.cpp): once, for an install from before it that kept the
    // Classic look or the Classic layout. Done once either button or its close box is used.
    bool newLookCard_ = false;
    bool newLookCardDone_ = false;
    void chooseNewLook(bool tryIt);
    // Help > Quick tour (QuickTour.cpp): short slides for sculptors who know another app, each with a "Show me".
    // Offered once (project.json "quick_tour_done"); the welcome and the Help menu always open it.
    void showQuickTour(int slide = 0);
    void offerQuickTour(); // the Classic sculpting keys were picked: a note offers the tour, once
    void closeQuickTour();
    void quickTourShowMe(int slide);
    void drawQuickTour();
    static int quickTourSlides();
    bool quickTourOpen_ = false, quickTourAside_ = false, quickTourOffer_ = false, quickTourDone_ = false;
    int quickTourSlide_ = 0;
    bool quickTourOffersInTests_ = false; // UI tests: the offer only after the script's quick_tour_offers
    std::string flashSubpalette_; // a Tool sub-palette "Show me" opened: scrolled to and flashed (Palettes.cpp)
    double flashSubpaletteStart_ = 0.0;
    double flashSubpaletteScrolled_ = -1.0; // the flash being scrolled to (its start), and in how many draws so far
    int flashSubpaletteScrolls_ = 0;
    // The one big-mesh tip (BigMeshTip.h): the first scene over ~20M triangles; shown once, never again (project.json).
    bool bigMeshTipDone_ = false;
    bool bigMeshTipOpen_ = false;
    // The four experimental Performance settings and their safety (PerfSafety.h, PerfSettings.cpp).
    PerfMachine perfMachine() const;                              // this computer and scene, as the check reads them
    bool setPerfPref(bool PerfFlags::* which, bool on, bool announce = true); // the one way a checkbox, an action or a note turns one on or off
    std::string perfPrefRefusal(bool PerfFlags::* which) const; // why it can't be turned on now (empty: it can, or is on)
    void tickPerfGuard();                                         // once a second: a setting the scene has outgrown is off for now
    void rollBackPerfTrial();                                     // at start: the last session didn't close, its trial settings go off
    void clearPerfTrial();                                        // at a normal quit: the trial settings are proven
    void setPerfSessionAsleep(bool asleep);                       // to the background and back (an end there is a normal one)
    bool restorePerfRolledBack();                                 // Restore: false when some stay off (perfRestoreRefused_)
    std::string perfRestoreRefused_;                              // why, one "Not turned on: ..." line each
    void drawPerfRollbackNote();                                  // the note along the bottom (PanelSupport.cpp)
    PerfFlags perfGuardOff_;                                      // on in the prefs, off for now (tickPerfGuard)
    std::string perfGuardWhy_;                                    // why, for Preferences > Performance
    double perfGuardAt_ = -1.0;
    bool perfRollbackNoteOpen_ = false;
    bool fastUploadOn() const { return uiPrefs_.fastUpload && !perfGuardOff_.fastUpload; }
    size_t sceneTrianglesWithMicro() const; // visible base triangles, micro levels counted in full
    void openPerformancePrefs();            // Preferences > Performance, opened and flashed
    void tickBigMeshTip();                  // every frame (drawSupportUi): shows the tip when due
    int socialRequests_ = 0;            // UI tests: how often a community icon was clicked
    int lastSocial_ = -1;               // and which one (index into kSocialLinks)
    int discordRequests_ = 0;           // UI tests: how often the Discord invite was asked for
    int supportPageRequests_ = 0;       // UI tests: how often the page was asked for (only opened when interactive)
    // The membership cards (Support.h, PanelSupportCard.cpp): the full card on the first start (and from Help >
    // Support), and the small card at good moments, at most once a week, until someone becomes a member (both off while the
    // launch appeal is on: kLaunchAppeal).
    struct SupportCard; // the full card's animation state
    struct SupportCardDelete { void operator()(SupportCard* c) const; }; // (defined where SupportCard is)
    std::unique_ptr<SupportCard, SupportCardDelete> supportCard_;
    SupportCardPrefs supportCardPrefs_;          // project.json
    // Membership sold through the store (the Play build only: app/StoreBilling.h, core/StoreMembership.h,
    // PanelStoreMembership.cpp). Off in every other build: nothing here runs.
    store::Cache storeCache_;                    // project.json
    store::Snapshot storeSnap_;                  // the store's latest answer
    double storeNextPoll_ = 0.0;                 // ImGui time of the next look at the store's state
    int64_t storeNextRefresh_ = 0;               // memberClock() of the next purchases query
    bool storeStarted_ = false;
    bool showStoreMembership_ = false;           // the Membership window
    // The members-only gate (SCULPTFORGE_STORE_GATE): opens at once, closes only at start or back in front, never while
    // a stroke or a drag is on (storeGateLocked_ follows the latch once nothing is held).
    store::GateLatch storeGate_;
    double storeDecideSince_ = 0.0;              // ImGui time of the last decision point (start, back in front)
    bool storeGateLocked_ = false;
    // Restore purchases was pressed: what the screen says under the button until OK (PanelStoreMembership.cpp).
    enum class RestoreAsk { None, Asking, Nothing, Unverified, Failed };
    RestoreAsk storeRestore_ = RestoreAsk::None;
    uint32_t storeRestoreGen_ = 0;               // the store's answers before the press
    double storeRestoreSince_ = 0.0;             // ImGui time of the press
    bool storeRestoreScroll_ = false;            // the answer just came: bring it into view
    std::chrono::steady_clock::time_point storeTickedAt_{}; // the app trial counts running time too (store::tickTrial)
    bool storeTrialTold_ = false;                // the days left were said this run
    // What was just bought here: the open window says it on top until OK or closed (the status line behind it is easy to miss).
    enum class StoreBought { None, Trial, App };
    StoreBought storeAsked_ = StoreBought::None; // the button last pressed: how its purchase window ended is said until ours closes (not while the store's is open)
    StoreBought storeBought_ = StoreBought::None;
    bool storeBoughtScroll_ = false;             // it was bought this moment: bring the window's top into view
    // Member sign-in (the Android builds for members: app/MemberSignin.h, core/MemberToken.h, PanelMemberSignin.cpp). The
    // token is checked again against this install before it counts (signinRestored_). Off in every other build.
    membertoken::State signinToken_;             // project.json
    membertoken::Report signinReport_;           // the platform side's latest report
    uint32_t signinSeenGen_ = 0;                 // the last report generation folded in
    bool signinRestored_ = false;                // the stored token was checked against this install
    bool signinStarted_ = false;
    int64_t signinAnsweredAt_ = 0;               // signinClock() of the service's last answer (0: none this run)
    membertoken::Net signinCheckFailed_ = membertoken::Net::None; // why the stored code's last check got no answer (None: answered, or none yet)
    double signinAskedAt_ = -1.0e9;              // ImGui time of the last request (its press, or its end): Check again waits kSigninCheckHold after it
    double signinNextPoll_ = 0.0;                // ImGui time of the next look at the report
    std::chrono::steady_clock::time_point signinTickedAt_{}; // time spent running, up to here, is counted (membertoken::observe)
    bool signinOwnTold_ = false;                 // this run said once that the app is theirs, but it has to go online soon
    int64_t signinNextCheck_ = 0;                // signinClock() of the next request
    std::string signinMessage_;                  // the code box's last outcome ("" for none)
    char signinCode_[256] = {};                  // the code box (cleared once sent; never saved, never shown again)
    // The on-screen keyboard and the code box (PanelMemberSignin.cpp signinRoom): the screen holding the box keeps clear of
    // the keyboard, and doesn't move while a press is down (tapping Sign in closes the keyboard: the button must stay put).
    float signinKeyboardTop_ = 0.0f;             // the keyboard top the screen is laid out above (0: none)
    int signinTypingFrame_ = -2;                 // the last frame the box had the keyboard
    int signinScroll_ = 0;                       // frames left to scroll the box and its button into view
    float signinBoxBottom_ = 0.0f;               // the Sign in button's bottom, window px (while the box has the keyboard)
    bool signinBoxClipped_ = false;              // the box or its button is partly scrolled out of its window
    std::string signinMessageSeen_;              // the last outcome brought into view (a new one may land below the fold)
    bool signinReplacing_ = false;               // "Replace code" opened the box again
    bool signinAwaiting_ = false;                // a code was just sent: the next answer is reported in the box
    int64_t signinClock() const;                 // memberClock() (+ the desktop stand-in's shift)
    bool signinMember() const;                   // a valid token now
    bool signinOwned() const;                    // the app is theirs: a paid yearly membership, also after it ended
    void tickMemberSignin();
    void drawMemberSignin(bool gate);            // the code box, or who is signed in
    // Why the stored code's last check got no answer, in one line, and Check again (held a minute, a quarter of an hour after a 429:
    // kSigninCheckHold, kSigninLimitedHold). Nothing
    // when the last check was answered.
    void drawSigninCheckFailed(float width, bool button);
    CanvasRect signinRoom(const CanvasRect& safe); // `safe` cut to what the keyboard leaves while the box is typed in
    bool signinTyping() const;                   // the box had the keyboard this frame or the last
    bool membershipBuild() const;                // store billing or member sign-in (an Android build for members)
    bool membershipGateOn() const;               // members-only (the Play gate, or a sign-in-only build)
    void tickStoreMembership();
    void tickStoreBilling(int64_t now, double t); // the store's side of tickStoreMembership
    void drawStoreMembership();
    void drawStoreGate();                        // the gate screen: the trial, the plans, Restore, your files
    void drawStoreMembershipPrefs();             // Preferences > Membership
    void drawStoreTerms();                       // the subscription's terms, Manage subscription, Privacy Policy, Terms of Use
    void drawStorePlans(bool gate);              // the plan buttons, the trial line, Restore and the small print
    void settleStoreRestore();                   // the store has answered a Restore: what to say
    void drawStoreRestoreAnswer(float width);    // ...said under the button, with OK
    void storeGap() const;
    void drawStoreOutcome();  // how the last purchase window ended, when it isn't owned or on trial after it
    void drawStoreThanks(const char* text); // the window's first lines after a purchase or the trial's start
    void drawStoreOwnChoices();                  // SCULPTFORGE_STORE_OWN: the app trial and "Own it"
    void drawStoreOwnGateText(const std::function<void()>& underFirstLine); // SCULPTFORGE_STORE_OWN: what the gate screen says
    bool storeAnswerDue(double t) const;         // the store or the sign-in service owes an answer: frames to read it on
    void storeScreenSettle(bool gate);           // last in the store's window or gate screen: frames until it stands still
    ImVec4 storeScreenAt_{};                     // its place, height and content last frame
    int storeScreenAsked_ = 0;                   // the frames it asked for (tests: an idle app draws no others)
    int storeScreenFrame_ = -10; // the frame the gate's screen was last drawn (UiTest store_screen)
    void storeForeground(bool returned = false); // ask the store and the sign-in service again (a decision point); returned: back in front
    bool storeMember() const;
    bool storeUnlocked() const;                  // the app is owned: the one-time unlock (no membership)
    bool storeAppIncluded() const;               // sculpting needs no trial or purchase: owned, or a membership that opens this build
    store::Trial storeTrial() const;             // the app's free trial now
    bool storeSculptLocked();                    // the gate is closed (also refuses a stroke that got through)
    bool storeGateEvent(const SDL_Event& e);     // while closed: input reaches the gate screen only
    bool storeGateBlocking() const;              // closed, or the start's first answer still awaited
    bool supportCardTestMode() const;            // tests, renders, demos, benchmarks, CI: never
    bool memberCardTestMode_ = false;            // UI tests: `member_card` lets the moments through
    void launchSupportCard(bool firstRun, int64_t now, bool testMode); // shows it if supportCardDue
    void showSupportCard(SupportCardReason reason); // (also Help > Support and the welcome)
    void closeSupportCard();
    bool supportCardOpen() const;
    bool pleaBlocked() const;          // a member, a Studio build or no external payment links: no membership ask of any kind
    void tickSupportCardQueue();       // opens the queued first-run card once the other first-run boxes are away
    bool supportCardEvent(const SDL_Event& e); // input while it's open goes to it, not the canvas or shortcuts
    void drawSupportCard();
    void drawSupportPrefs();                    // Preferences > Support
    // The small card at good moments.
    int64_t memberClock() const;                // seconds since 1970 (UI tests: their own clock)
    int64_t memberClockOffset_ = 0;             // UI tests: `member_card days=N`
    void memberMoment(MemberMoment m);          // a good moment happened: the card follows if it may (Support.h)
    void tickMemberCard(float dt);              // the sculpting time, and the card once the frame is calm
    void drawMemberCard();
    bool appealPending_ = false, appealOpen_ = false; // the appeal card (Support.h appealDue): due at startup / showing
    bool appealUpdateCheckOff() const;          // update checks off: a package manager's build, the policy, the env var
    bool appealOwesUpdate_ = false;             // the pending appeal pre-empted an update moment (kept in updateOwed once it shows)
    void startupUpdateMoment();                 // startup: the update card's moment (a new version, or owed since the appeal)
    void launchAppeal();                        // startup: due -> pending (and the small card's update moment steps aside)
    bool takeWhatsNewNote();                    // What's New opens: its footer line is due (Support.h) -> true, and it is this version's one ask
    void drawAppealCard();                      // PanelSupportCard.cpp
    void memberCardChoice(MemberCardChoice c);
    void verifyMember();                        // "I'm already a member": the member builds' GitHub sign-in
    void memberSignInFinished(bool member);     // the card's sign-in ended (startMemberSignIn's onDone)
    // "Paste your member key" (core/MemberKey.h): the offline way in for a member without GitHub. A genuine key ends the
    // sign-in and every ask for good; "Thanks, <code>" shows on screen only.
    void drawMemberKeyField(const char* id);
    bool useMemberKey(const char* text);
    void dropMemberSignIn();                    // PanelUpdate.cpp
    char memberKeyInput_[256] = {};             // (the parser refuses over 200 characters)
    std::string memberKeyError_;                // why the last pasted key was refused ("": none)
    std::vector<uint8_t> memberKeyTestPublic_;  // UI tests (`member_key test_key`): a throwaway key instead of ours
    const uint8_t* memberKeyPublic() const { return memberKeyTestPublic_.size() == 32 ? memberKeyTestPublic_.data() : nullptr; }
    bool memberSignedIn() const { return memberBuilds_; }
    double sessionSculptSeconds_ = 0.0;         // stroke time in this session
    bool sculptMomentDone_ = false;             // the sculpting moment came this session
    MemberMoment memberMomentPending_ = MemberMoment::None; // allowed, waiting for a calm frame
    MemberMoment memberCard_ = MemberMoment::None;          // the small card showing
    CardLine memberCardMilestone_;              // a milestone card's words, numbers as it showed
    CardLine memberCardFeedLine_;               // the feed's honest line on this card (none: the usual one)
    void memberMilestoneCheck();                // a milestone due may bring the card (a start, a save, a minute)
    void countMemberSave();                     // a project save (the 100th save milestone)
    double milestoneCheckedAt_ = 0.0;           // seconds (ImGui clock): the sculpting hours, checked each minute
    // The top bar's heart (Help > Support SculptForge); a member's badge instead. False: no room or a studio build.
    bool drawSupportHeart(ImVec2 at, float size, ImDrawList* dl);
    bool supportHeartShown() const;             // a Studio build or a store build without billing: no heart
    // A Studio member's build or studio mode (core/StudioProfile.h): no heart, no small cards.
    bool studioMembership() const { return isStudioBuild() || studioMode().active; }
    bool memberVerifying_ = false;              // the card's sign-in runs (shown in the card)
    bool updatedThisStart_ = false;             // this start runs a newer version than the last (the update moment)
    std::string challengeTitle_;                // the monthly challenge whose results came (latest.json)
    // Show SculptForge on Discord (PanelIntegrations.cpp, core/DiscordPresence.h): start state: discord::enabledAtStart; project.json.
    struct DiscordPresencePrefs {
        bool enabled = false;
        // Up to 0.14.0 the status could carry the file name or a typed challenge theme; both options are gone (only the
        // app, Sculpting / Painting / Idle and the time leave the app). Someone who had one on sees a note once.
        bool optionsNote = false;
    };
    struct DiscordClientDelete { void operator()(discord::Client* c) const; };
    DiscordPresencePrefs discordPrefs_;
    std::unique_ptr<discord::Client, DiscordClientDelete> discordClient_; // made on the first switch-on
    bool discordClosed_ = false;                 // quitting: cleared and closed, never made again (shutdown)
    int64_t discordStart_ = 0;                   // seconds since 1970 when this session started (the elapsed time)
    double discordStrokeAt_ = -1e9;              // SDL seconds of the last stroke's start (with lastInputAt_: Idle 5 min after)
    bool discordPresenceAvailable() const;       // an application ID is compiled in
    discord::Mode discordMode() const;           // Sculpting, Painting or Idle: the one word about the work that is sent
    void updateDiscordPresence();                // every frame (tickProject): sends only when what's shown changes
    bool discordAgentRun() const;                // agent or offscreen run: never (discord::agentRun)
    void drawIntegrationsPrefs();                // Preferences > Integrations
    bool supportCardQueued_ = false;            // the first start's full card waits for the welcome and the tier card
    bool firstCardOwed_ = false;                // the first start's full card was queued and not shown yet: the next start brings it (saved)
    // The launch appeal (Support.h kLaunchAppeal, PanelLaunchAppeal.cpp): once per launch for anyone who isn't a member.
    bool launchAppealOn() const;                // kLaunchAppeal (UI tests of the older cards run with it off)
    bool launchAppealOff_ = false;              // UI tests: `support_card` and `member_card` test the cards it replaces
    bool launchAppealTestMode_ = false;         // UI tests: `launch_appeal` lets it through, as a start on a screen
    bool launchAppealCrashRecent_ = false;      // startup: the last session crashed within kLaunchAppealAfterCrashSeconds
    bool launchAppealQueued_ = false;           // due at startup, waiting for the first-run boxes and a calm frame
    bool launchAppealShown_ = false;            // shown in this launch (never twice)
    bool launchAppealOpen_ = false;
    int launchAppealVariant_ = 0;               // the copy (Support.h launchAppealVariant)
    int launchAppealHero_ = 0;                  // the picture (Support.h nextAppealHero), chosen as it opens
    double launchAppealOpenedAt_ = 0.0;         // seconds (ImGui clock): the fade in
    double shareCopiedAt_ = -1.0;               // seconds (ImGui clock): "Link copied" for kShareCopiedSeconds
    LaunchAppealGate launchAppealGate() const;
    void queueLaunchAppeal();                   // startup: due -> queued
    void tickLaunchAppeal();                    // opens the queued appeal on a calm frame (every frame, drawSupportUi)
    void launchAppealClick(LaunchAppealAction a);
    void drawLaunchAppeal();                    // over everything (PanelLaunchAppeal.cpp)
    // What's New (WhatsNewPopup.cpp): the newest version's feature cards from docs/guide/whats-new.md, once after an
    // update and from Help > What's New; each Try it runs the card's action (runWhatsNewAction).
    struct WhatsNewPopup;
    struct WhatsNewDelete { void operator()(WhatsNewPopup* p) const; };
    std::unique_ptr<WhatsNewPopup, WhatsNewDelete> whatsNew_;
    void showWhatsNew(const std::string& since = {}); // the popup (all versions newer than SINCE, else the newest), or the guide's chapter when it has no cards
    std::string whatsNewSince_; // the last version seen when this start is an update ("" otherwise)
    void closeWhatsNew();
    bool whatsNewOpen() const;
    const whatsnew::Version* whatsNewVersion() const; // what the popup shows (UI tests), null when closed
    int whatsNewMore() const;       // improvements past the cards (UI tests)
    bool whatsNewScrolled() const;  // the cards scrolled (UI tests)
    float whatsNewButtonContrast() const; // lowest contrast of a Try it / Read more label on its fill (UI tests)
    float whatsNewOverflow() const;       // logical px anything ran past the window or into Close (UI tests)
    int whatsNewPictures() const;         // cards showing a picture (UI tests)
    void logUiDrop(int fbW, int fbH);     // (logs a frame whose windows mostly went missing)
    void whatsNewAfterRender();           // (checks the frame's draw data holds the window)
    int whatsNewLostFrames() const;       // frames in which the open window showed nothing: skipped, or drawn where ImGui did not (UI tests: none)
    int whatsNewHiddenFrames() const;     // frames ImGui hid its pop-up and the card was drawn on the foreground list instead
    int whatsNewPicturesMissing() const;  // cards that name a picture that did not load (UI tests)
    bool whatsNewNote() const;      // its footer's membership line is showing (UI tests)
    bool whatsNewEvent(const SDL_Event& e);           // input while it's open goes to it
    void drawWhatsNew();
    // A card's action: look:new, card:membership, brush:NAME, guide:FILE[#ANCHOR] or an action id (help.benchmark).
    bool runWhatsNewAction(const std::string& action);
    int whatsNewTries_ = 0;          // UI tests: Try it clicks
    std::string whatsNewLastAction_; // UI tests: the last card's action

    // Results from asynchronous native file dialogs (called off the main thread).
    struct PendingFile {
        FileAction action;
        std::string path;
    };
    DialogRequest dialogRequests_[int(FileAction::Count)];

    // Preferences > AI (PanelAi.cpp, ai/AiPolicy.h): Enable AI features. Off removes the AI commands, the Brush Lab
    // and Generate 3D entries and closes their windows; saved in ai.json at once (not in tests). SF_AI / --no-ai lock it.
    void setAiFeatures(bool on);
    void applyAiFeatures(bool on, bool save); // the switch itself, whatever locks it (setAiFeatures, a policy)
    void registerPolicyTestCommand(); // ui_policy: UI tests only (tests/ui/studio_policy.sfui)
    void registerAiActions(); // ui.brush_lab, ui.generate3d: only while AI is on
    void drawAiPrefs();       // the Preferences > AI section and the first-run question
    void drawAiStudioPrefs(); // Preferences > AI: what the studio's policy manages, the studio sign-in, the audit log
    // The first-use notice (PanelAiConsent.cpp, ai/Consent.h): before the first request to a third-party AI host the
    // panel says what is sent, to whom and who pays; nothing goes until Allow (remembered per service in ai.json).
    enum class SendPanel { BrushLab, Generate3D };
    // True when TARGET may be sent to now. Otherwise the notice opens in PANEL (or the studio's "no" goes to the
    // status line) and RETRY runs after Allow or Use local instead.
    bool askToSend(const ai::SendTarget& target, SendPanel panel, std::function<void()> retry);
    void drawSendNotice(SendPanel panel);
    void drawAiSendPrefs(); // Preferences > AI: each online service, allowed or asks first, with Revoke
    void rememberSend(const std::string& id, bool allow); // aiSettings_ and ai.json (only that list)
    static std::string sendPayerText(const ai::SendTarget& target); // "Pays", translated, with the list price
    struct SendNotice {
        ai::SendTarget target;
        SendPanel panel = SendPanel::BrushLab;
        std::function<void()> retry;
        int scrollFrames = 3; // brought into view as it opens (a short screen: the panel scrolls to its buttons; the
                              // auto-sized panel settles its height over the first frames)
    };
    std::optional<SendNotice> sendNotice_;
    std::future<std::string> localProbe_; // the local server found for "Use local instead" ("ollama:<model>", ...)
    std::string localFound_;
    bool localProbed_ = false;
    void storeAiKeys();       // the keys aiSettings_ holds, into the OS keychain (a worker; ai/Secrets.h)
    void applyUpdatePolicy(); // a studio policy's update check and channel (core/ManagedPolicy.h) over the saved ones
    // Live mode (PanelAiLink.cpp, link/AiLink.h): Preferences > AI > Let AI tools control this window. An AI tool
    // (sculptforge-cli --mcp --attach) connects over a local socket / pipe only this user can open, is approved in
    // a dialog (a one-time code), shows an "AI connected" badge with Disconnect while it works, and asks first
    // before files outside the project, overwrites, scripts or the network. Off by default; gone while AI is off.
    struct AiLinkState;
    struct AiLinkStateDeleter {
        void operator()(AiLinkState* s) const;
    };
    std::unique_ptr<AiLinkState, AiLinkStateDeleter> aiLink_;
    void setAiLiveControl(bool on);
    void syncAiLink();             // starts or stops the listener to match the switch (and the AI switch)
    void pollAiLink();             // every frame: the connection's messages, one at a time
    void drawAiLink();             // the Approve and Allow dialogs, the "AI connected" badge
    void drawAiLinkPrefs();        // its switch in Preferences > AI
    // ---- Python scripting (app/Python.h, PanelPython.cpp) ----
    PythonScripting& python();     // made on first use (no file read, nothing loaded until a script runs)
    void drawPythonPrefs();        // Preferences > Scripts
    void drawPythonScripts();      // the Script palette's list of the Scripts folder
    void drawPythonPanel(python::UiPanel& panel); // a script's panel (sf.ui.panel), a section of the Script palette
    void runPythonFile(const std::string& path);
    std::unique_ptr<PythonScripting> python_;
    void aiLinkDisconnect(const std::string& why); // the kill switch: closes the connection now
    void aiLinkPicked(const std::string& path);    // a file the user chose: an AI tool may use it without asking
    void aiLinkRevoke(const std::string& sessionClass); // takes back an "Allow for this session"
    // Before an AI step allowed for the session replaces the scene: a copy of it in the settings folder (the last 3 kept,
    // PanelProject.cpp); File > Recover AI-replaced scene opens the newest. False: it couldn't be written (then it asks).
    bool aiKeepReplacedScene();
    void recoverAiReplaced();
    std::string aiReplacedPath(int k = 0) const; // k = 0 newest
    int aiLinkSessionAllowedCount() const;         // UI tests: the classes allowed for this link
    int aiLinkStateValue() const;  // UI tests: 0 off, 1 listening, 2 waiting for approval, 3 connected, 4 asking
    std::string aiLinkClient() const; // the connected (or asking) tool's name, "" without one
    std::vector<std::string> aiLinkPickedPaths_; // files the user chose this run (each connection starts with them)
    void aiLinkExecute(const link::AiLinkCall& call);
    uint32_t activePartInfoId() const;
    void labelAiUndo(uint32_t part, size_t undoCountBefore, uint64_t revisionBefore); // "AI: " on the new undo steps
    bool aiApplyView(const Args& args, std::string& error); // view_set's preset / yaw / elevation / frame / zoom / ortho
    bool aiRenderView(const Camera& cam, int width, int height, Image& img, std::string& error,
                      const RenderSettings* settings = nullptr); // settings: as the screen has them (Frozen views); null: the agent's
    Json aiLiveTool(const std::string& name, const Args& args, bool& ok); // viewport_image, view_set, ...
    // Brush Lab (AI brush designer)
    std::shared_ptr<StudioSignInJob> signInJob_; // Preferences > AI > Studio sign-in, while it runs
    bool showBrushLab_ = false; // floating; opened from the top shelf's AI Brush or the Brush palette
    bool hideUi_ = false;
    // Clean view (View > Clean view): fullscreen with no bars, trays, shelves or floating windows, only the 3D view. The
    // layout is never edited (ShellMetrics::bare), so leaving it restores everything; only the fullscreen state is kept.
    bool cleanView_ = false, cleanViewWasFullscreen_ = false;
    void setCleanView(bool on);
    uint64_t seenSplatsVersion_ = 0;
    ai::AiSettings aiSettings_;
    std::string aiSettingsPath_;
    std::vector<ai::ChatMessage> chat_; // what the model sees (append-only, successful turns only)
    struct ChatLine {
        enum class Kind { User, Assistant, Error } kind;
        std::string text;
    };
    std::vector<ChatLine> chatLog_; // what the panel shows
    char chatInput_[1024] = "";
    bool refineCurrent_ = true;
    std::string refinedFrom_; // the brush the pending request refines (its reply never replaces it: ai::nameForReply)
    struct BrushReply {
        ai::BrushSuggestion suggestion;
        std::string raw;
    };
    std::future<BrushReply> pendingBrush_;
    struct ModelList {
        std::vector<std::string> models;
        std::string error;
    };
    std::future<ModelList> pendingModels_; // "Find models" on a local server
    ModelList localModels_;
    bool modelsChecked_ = false;
    float busyTime_ = 0.0f;
    bool scrollChat_ = false;
    // Image to 3D
    AppOptions options_;
    std::string startError_;
    bool showImageTo3D_ = false;
    bool textMode_ = false;
    bool selectImageTab_ = false; // an image arrived while From text showed: Generate 3D switches to From image
    char textPrompt_[512] = "";
    Image refImage_;
    std::string refImagePath_;
    GLuint refTexture_ = 0;
    float inflateThickness_ = 1.0f;
    int inflateDetail_ = 160;
    float reliefDepth_ = 0.12f;
    int reliefDetail_ = 384;
    bool reliefInvert_ = false;
    float projectDepth_ = 0.02f;
    bool projectInvert_ = false;
    char generatorCommand_[1024] = "";
    char falKey_[256] = "", falModel_[256] = "", meshyKey_[256] = "", hfToken_[256] = "", hyper3dKey_[256] = "", tripoKey_[256] = "";
    // ComfyUI: "Test connection" result, bundled workflows, the chosen file's problem (UI format...)
    char comfyUrl_[256] = "";
    struct ComfyCheck {
        bool ok = false;
        std::string message;
    };
    std::future<ComfyCheck> pendingComfyCheck_;
    ComfyCheck comfyCheck_;
    bool comfyChecked_ = false;
    std::vector<ai::comfy::BundledWorkflow> comfyWorkflows_;
    bool comfyWorkflowsScanned_ = false;
    bool comfyPickingText_ = false;
    std::string comfyWorkflowError_;
    int generatedRemesh_ = int(GeneratedRemesh::Quad); // Generate 3D's sculpting base: Quad (Voxel, then Quad Remesh) or Voxel
    int voxelResolution_ = kVoxelResolutionDefault;
    // Voxel Remesh's fine-crease hint, once per Part (id) and Resolution a session: a remesh at the default every
    // starter head triggers would otherwise repeat it every time (cto 11-25).
    std::set<std::pair<uint32_t, int>> creaseHintShown_;
    std::set<std::pair<uint32_t, uint32_t>> buriedHintShown_; // (active Part id, dense Part id): the "sculpting inside" note, once each
    bool voxelKeepMasked_ = false; // Voxel Remesh's Keep Masked (#43)
    bool voxelKeepGroups_ = false; // Voxel Remesh's Keep Face Groups (core/Voxel.h transferFaceGroups)
    static constexpr const char* kKeepGroupsHelp =
        "The new surface keeps the Part's face groups: each new polygon takes the group of the original surface "
        "nearest its centre, so the borders stay hard lines (stepped at the voxel size). Off: one face group, as before. "
        "Quad Remesh's Follow Face Groups does the same for quads.";
    static constexpr const char* kKeepMaskedHelp =
        "Masked areas keep their triangles exactly as they are (their detail too); only the rest is rebuilt, and "
        "it's joined to them along the mask's edge so the model stays closed. Mask what to keep first (Ctrl). "
        "If the mask's edge is too ragged to join up, the status line says so and nothing changes.";
    bool keepTexture_ = true; // Keep Texture: remeshes carry a painted texture over (core/TextureTransfer.h)
    int remeshResolution_ = 256; // Generate 3D's sculpting base (its Voxel Remesh resolution)
    bool removeBackground_ = true; // Generate 3D's "Remove flat background" (core/Backdrop.h)
    bool refImageBusyBackground_ = false; // the chosen picture has no transparency and no plain backdrop to cut out: the panel says what works best
    // Generate 3D (PanelGenerate3D.cpp): generate for form, remesh for topology. One press makes 1-3 candidates side by
    // side (a thumbnail and a silhouette each); the one picked becomes a Part; "Use as sculpting base" then remeshes it.
    struct GeneratedCandidate {
        ai::GeneratorResult result;
        AiProvenance ai;            // host, model, date (core/AiProvenance.h): the Part it becomes carries it
        std::shared_ptr<Mesh> mesh; // as generated, in one piece, its flat background dropped; null: it failed (error)
        BackdropRemoval backdrop;
        std::string error;
        Image shaded, silhouette; // (worker) previews; uploaded into the textures on the main thread
        GLuint shadedTexture = 0, silhouetteTexture = 0;
        int sameAs = -1; // its outline matches this earlier candidate's (the service gave the same shape twice)
    };
    std::future<std::vector<GeneratedCandidate>> pendingGenerator_;
    std::vector<std::shared_ptr<ai::GenerationProgress>> candidateProgress_; // one per candidate being generated
    std::shared_ptr<std::atomic<int>> candidatesDone_;
    std::vector<GeneratedCandidate> candidates_; // waiting for a pick
    int candidateCount_ = 3;     // free and local services
    int paidCandidateCount_ = 1; // services billed per generation (fal.ai, Meshy, Hyper3D): one unless asked
    bool keepOtherCandidates_ = false; // the ones not picked stay as hidden Parts
    // Generate 3D's one choice (areas/ai.md #2): what the pick becomes. Base: remeshed at once (Voxel, then Quad Remesh
    // unless turned off under Advanced), the model as generated kept hidden as the Reference. Reference: as generated.
    enum class GeneratedResult { SculptingBase, Reference };
    int generatedResult_ = int(GeneratedResult::SculptingBase);
    bool keepHighDetail_ = true;       // the sculpting base keeps the generated model as a hidden Part to Project Detail from
    uint32_t generatedPart_ = 0;       // the picked candidate's Part (0: none)
    uint32_t highDetailPart_ = 0;      // its hidden high-detail copy, once the sculpting base is made
    int scrollGenerateTo_ = 0;         // 1: the candidates arrived, 2: one was picked; the panel scrolls to what's next
    struct SculptingBase {
        bool ok = false;
        std::shared_ptr<Mesh> result;
        GeneratedRemeshStats stats;
        std::string error;
    };
    std::future<SculptingBase> pendingBase_;
    std::shared_ptr<Mesh> baseSource_; // the Part's mesh as it went into the remesh
    size_t baseTriangles_ = 0;         // the Part must still have these when the remesh lands
    bool openHunyuanNotice_ = false;
    std::shared_ptr<ai::GenerationProgress> generatorProgress_;
    float generatorTime_ = 0.0f;
    std::set<std::string> textOffPresets_; // free text presets a Space refused this session ("Text to 3D is disable"); never probed
    std::string textOffKey() const; // the chosen free text preset, "" when the service is not the free Hugging Face one
    std::string generatorError_; // why the last Generate 3D gave no model; stays in the panel until the next run
    int candidateCountForService() const;
    void clearCandidates();
    void pickCandidate(int index);
    void useAsSculptingBase();
    void pollSculptingBase();
    void drawGeneratedCandidates();
    void drawRecommendedModels();     // PanelGenerate3D.cpp: the "Recommended" list (price, note, key link, free Space health)
    std::string hfOffReason() const;  // PanelGenerate3D.cpp: why the free model that would run is switched off ("" = it can run)
    void drawSculptingBase();

    glm::vec3 lastDabHit_{0.0f};
    bool haveLastDab_ = false;
    uint32_t jitterSeed_ = 1;

    // Sculpt layers / expression preview
    char newLayerName_[64] = "Smile";
    int playingLayer_ = -1;
    float playTime_ = 0.0f;

    // Game export / LOD preview
    int lodLevels_ = 4;
    float lodRatio_ = 0.5f;
    std::vector<Mesh> lods_;
    // Unreal Engine hand-off.
    char unrealDestination_[256] = "/Game/SculptForge";
    float unrealHeightCm_ = 0.0f; // 0 = 1 unit = 1 m
    bool unrealNetwork_ = false;  // editor on another computer
    std::future<std::string> pendingUnreal_; // resolves to the status message
    void sendToUnreal();
    void pollUnreal();
    int previewLod_ = -1;
    const Mesh* lastDisplayed_ = nullptr;
    std::mutex pendingMutex_;
    std::vector<PendingFile> pendingFiles_;

    // Masking (PanelMasking.cpp): Ctrl strokes paint mask, Ctrl+Alt erases;
    // Ctrl+click on the background inverts it, Ctrl+drag there clears it.
    // With MaskLasso / MaskRect, Ctrl+drag draws the shape instead.
    void drawMaskingSection();
    bool maskButton(const char* id, const char* hint, int art, float width, bool selected = false);
    void beginMaskStroke(float x, float y);
    void beginMaskStamp(float x, float y);
    void maskCanvasMove(float x, float y);
    void maskCanvasRelease();
    bool maskSelectMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    void maskSelectMouseUp();
    bool ctrlAlone() const;           // the Ctrl key itself (Blender keys turn it into the invert), without Alt or Shift
    bool maskCtrlPress_ = false;      // ctrlAlone() at the press of a mask shape: Ctrl is often let go before the button
    void noteMaskCleared(bool wasMasked);
    bool somethingMasked() const;
    bool blenderMaskMouseDown(float x, float y);
    void maskClickRelease(); // Ctrl+click on the model without dragging: blur the mask (Ctrl+Alt: sharpen)
    bool strokeMask_ = false; // the current stroke edits the mask
    float maskStrength_ = 1.0f;
    int maskIterations_ = 1;
    // Each blur widens (Tool > Masking, 1 = off): consecutive Blur clicks on one mask take more passes, so its radius
    // grows `maskBlurGrowth_` times per click. A chain ends when the mask changes by anything but a blur (the undo
    // history moved on) or after kMaskBlurChainSeconds.
    float maskBlurGrowth_ = 1.0f;
    int maskBlurStreak_ = 0;
    int maskBlurLastPasses_ = 0;
    uint64_t maskBlurSeq_ = 0; // the history position the last blur left
    double maskBlurAt_ = 0.0;
    void runMaskBlur(); // Blur (button, Ctrl+click on the model)
    float cavityThreshold_ = 0.02f;
    int maskGroup_ = 0;
    float maskColorTolerance_ = 0.15f; // Tool > Masking > By colour
    int maskFacingDir_ = 0;            // By facing: 0 the camera, 1 up, 2 down
    float maskFacingAngle_ = 60.0f;
    int maskBorderRings_ = 2;        // Tool > Masking > By border: width in edge rings (#61)
    bool maskBorderGroups_ = false;  // ... face group borders too
    bool maskBorderSoft_ = false;    // ... fading inwards
    float maskCanvasX_ = 0.0f, maskCanvasY_ = 0.0f;
    bool maskCanvasMoved_ = false;
    bool maskZoomHinted_ = false; // the zoom-instead-of-rectangle note was shown this session
    // Face groups & visibility (PanelFace groups.cpp): Ctrl+Shift click/drag.
    bool facegroupMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    void facegroupMouseUp();
    void drawFaceGroupsSection();
    // Under a face group or texture toggle: why it shows nothing on the OpenGL ES 3.0 tier (Renderer::perTriangleViews).
    void perTriangleNote();
    bool perTriangleNoted_ = false; // (the status line said it once this session)
    // Cut (PanelCut.cpp, core/Cut.h): Ctrl+Shift with a Cut shape. Line, Lasso and Rectangle are dragged; Polyline
    // is clicked point by point (click the first point to close it, double-click or Enter to end it open, Esc drops it).
    void cutMouseUp();
    bool cutPolylineMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    bool cutPolylineKey(SDL_Keycode key);                        // Enter / Esc / Backspace while placing points
    void finishCutPolyline(bool closed);
    // Polyline Mask shares the Cut Polyline's points, keys and overlay: Ctrl+click points, the first point or Enter closes
    // the polygon (Alt held then: unmask), and it masks like a lasso (Selection.cpp: runPolygon).
    void finishMaskPolyline();
    static void fillEvenOdd(ImDrawList* dl, const std::vector<ImVec2>& poly, ImU32 color); // Selection.cpp
    void runCut(const char* shape, const std::vector<ImVec2>& path, bool closed, bool flip);
    void drawCutOverlay();
    void drawCutSection();
    bool maskFrontFacesOnly_ = false; // Lasso Mask / Rectangle: only vertices facing the viewer (#91.3)
    int cutMode_ = 0;         // 0 Away, 1 In, 2 Add, 3 Clip, 4 Split (core/Cut.h)
    float cutDepth_ = 0.1f;   // In / Add: fraction of the Part's size
    std::vector<ImVec2> cutPolyline_; // window pixels of the Polyline being placed
    bool polylineIsMask_ = false;     // those points are a Polyline Mask's, not a Cut's
    // Screen selections (Selection.cpp): the rectangle or lasso dragged for
    // visibility (Ctrl+Shift, classic SelectRect / SelectLasso) or for the mask
    // (Ctrl, MaskRect / MaskLasso). Pen is the mask's brush-stroke mode.
    // The Cut shapes share the Ctrl+Shift drag with SelectRect / SelectLasso (PanelCut.cpp).
    enum class SelectShape { Pen, Lasso, Rect, CutLine, CutLasso, CutRect, CutPolyline, Circle, CutCircle, Polyline };
    static bool isCutShape(SelectShape s) {
        return s >= SelectShape::CutLine && s != SelectShape::Circle && s != SelectShape::Polyline;
    }
    static bool isCircleShape(SelectShape s) { return s == SelectShape::Circle || s == SelectShape::CutCircle; }
    static SelectShape selectShapeOf(StrokeShape shape); // the stroke popup's shapes (StrokePopup.cpp)
    bool strokeShapeOn(StrokeShape shape) const;         // its latch is on with this shape
    enum class SelectTarget { Hide, Mask, Poly }; // Poly: Polygon mode's box select (PanelPolygon.cpp)
    void beginSelection(float x, float y, SelectTarget target, SelectShape shape);
    void selectionMove(float x, float y);
    void selectionMouseUp();
    // Runs the rectangle or lasso command for the dragged shape with its view
    // (points in -1..1); false for a lasso too small to enclose anything.
    bool runSelection(const char* rectCommand, const char* lassoCommand, Args args);
    bool runPolygon(const char* lassoCommand, const std::vector<ImVec2>& path, Args args); // window pixels, 3+ points
    Args maskShapeArgs(bool unmask); // what a Lasso / Rectangle / Circle / Polyline Mask passes to its command
    void drawSelectionOverlay();
    SelectShape maskShape_ = SelectShape::Pen;
    SelectShape hideShape_ = SelectShape::Rect;
    // A Select shape latched from the stroke popup borrows hideShape_ (the Ctrl+Shift shape) while it is on; when the latch ends
    // the panel's own choice comes back, so a Cut Line used through the popup never draws on the next Ctrl+Shift drag.
    struct HideShapeLatch {
        bool active = false;
        SelectShape before = SelectShape::Rect;  // the panel's choice when the popup latched a shape
        SelectShape latched = SelectShape::Rect; // the shape the latch set
    } hideLatch_;
    void settleHideLatch();
    SelectTarget selectTarget_ = SelectTarget::Hide;
    SelectShape selectShape_ = SelectShape::Rect;
    // Window pixels: the start, then the lasso's points (a rectangle's other corner is the cursor).
    std::vector<ImVec2> selectPath_;
    bool selectMoved_ = false; // left the click slop: a drag, not a click
    // Space held mid-drag (#214): the whole shape follows the cursor instead of growing; let go and it sizes again.
    bool selectSpace_ = false;
    ImVec2 selectLast_{0.0f, 0.0f}; // the cursor at the last move: how far Space slides the shape
    // The Circle shapes (#213): the press is the centre, or a corner of the ellipse's box (Alt at the press for Cut Circle,
    // where Alt is free, or the option); Shift changed since the press (pressed for Mask, let go for Select and Cut,
    // which hold it already) or the option keeps it round. The ellipse always runs from the press to the cursor.
    bool circleFromCorner_ = false, circleRound_ = false; // the options (Tool > Masking, Visibility, Cut)
    bool hideTouching_ = true; // Tool > Visibility: a face the shape touches hides/stays (false: only a face whose centre is inside)
    bool selectCorner_ = false, selectShiftAtPress_ = false; // latched when the drag starts
    DragEllipse selectEllipse() const;                       // window pixels
    void drawCircleOptions(const char* scope); // scope: the panel, so two open panels keep their own checkboxes
    void drawCircleShape(ImDrawList* dl, const DragEllipse& e, ImU32 fill, ImU32 line, float width) const;
    float facegroupAngle_ = 30.0f;
    // visibleFace groupCount is O(triangles): recomputed only when the key below changes.
    size_t visibleGroups_ = 0;
    std::array<uint64_t, 6> visibleGroupsKey_{};
    // Stroke types, alphas and the extra brushes (PanelBrushes.cpp).
    void tendrilTo(float x, float y);
    void dragRectTo(float x, float y, bool commit = false); // commit: the release's final stamp (the footprint)
    glm::vec3 screenUpVector(float angle) const; // camera up rotated by `angle` around the view axis
    static void SDLCALL onAlphaChosen(void* userdata, const char* const* files, int filter);
    StrokeType strokeType_ = StrokeType::Dots;
    bool strokeContinuous_ = false; // Stroke > Continuous (#31): keep dabbing while the pointer rests
    double strokeMovedAt_ = 0.0, continuousDabAt_ = 0.0;
    LazyMouse lazyMouse_;
    // Precision work (Precision.cpp, core/Precision.h). Steady Stroke (L) puts every stroke type's brush on
    // lazyMouse_'s string, not only the Lazy Stroke type; Catch up finishes the line to the pointer on release.
    bool steadyStroke_ = false;
    bool steadyCatchUp_ = true;
    bool steadyOn() const { return steadyStroke_ || strokeType_ == StrokeType::LazyMouse; }
    glm::vec2 steadyCursor_{0.0f}; // where the pointer is (the string's far end) during a steady stroke
    void steadyCatchUp(); // on release: the brush point runs on to the pointer
    // World Size: Size kept in model units, so the brush stays the same size on the surface as you zoom.
    bool worldSize_ = false;
    float worldRadius_ = 0.0f;   // model units (shown in mm)
    float worldSyncedPx_ = 0.0f; // radiusPx_ as worldSize sync last set it (a different value: the user set it)
    float cursorWorldPerPx_ = 0.0f; // at the surface under the pointer (0: not seen yet)
    void syncWorldSize();           // every frame, outside strokes
    bool showBrushMm() const { return uiPrefs_.showBrushMm || worldSize_; } // the Size readouts add mm: the preference, or World Size (kept in mm)
    std::string drawSizeLabel(bool world = true) const; // "Size %.1f px  0.42 mm" (an ImGui slider format; the Units preference)
    std::string drawSizeStatus() const; // "Size 3.5 px (0.42 mm)"
    void drawPrecisionCursor(ImDrawList* dl, ImVec2 cursor, float radius, ImU32 col);
    void drawPrecisionOptions(); // the Stroke picker: Steady Stroke, its radius and catch-up, Precision Intensity
    glm::vec3 cursorSurface_{0.0f}; // the surface point last under the cursor (World Size measures there)
    bool haveCursorSurface_ = false;
    float sizeReadoutPx_ = 0.0f;   // the size readout by the brush shows for a moment after a change
    double sizeReadoutUntil_ = 0.0;
    void drawSizeSlider(const char* id, const char* helpPath, const char* help, bool world = true); // (world: the mm after the px; the top shelf drops it when tight)
    // While a Size slider drags (top shelf, Draw palette, quick menu; ABHITAR on Discord): the brush ring at the new
    // size, live, on the canvas where the cursor last lay on the model (else its centre), fading out after release.
    void drawSizeSliderRing();
    void drawFalloffPreviewRing(ImDrawList* dl, ImVec2 c, float radius, float alpha); // the inner Falloff ring of a ring being set: a dark halo, never under 1.5 px
    bool sizeSliderHeld_ = false;
    double sizeSliderRingUntil_ = 0.0; // the fade's end
    ImVec2 sizeSliderRingAt_{0.0f, 0.0f};
    float sizeSliderRingAlpha_ = 0.0f; // as last drawn (UI tests: size_slider_ring)
    // Shift+Alt held mid-stroke: the brush moves at a quarter of the pen's speed and dabs at Precision Intensity.
    PrecisionDrag precision_;
    bool precisionActive_ = false;
    float precisionIntensity_ = 0.1f;
    bool precisionHeld() const;
    // Ctrl+Shift+right-drag: scrubs the Size finely (Drag::SizeScrub).
    float sizeScrubStart_ = 0.0f, sizeScrubDx_ = 0.0f;
    // The surface pick under each dab, filtered along its ray so dense meshes don't wobble the stroke.
    PickSmoother pickSmoother_;
    struct DabAccuracy { // this stroke's dabs (UI tests): how far they land from the cursor, how much they wobble
        float maxErrorPx = 0.0f;
        double jitterRaw = 0.0, jitterFiltered = 0.0; // mean |second difference| of the depth, in brush radii
        int count = 0;
        float raw[2] = {0, 0}, filtered[2] = {0, 0};
        void add(float t, float f, float radius) {
            if (count >= 2 && radius > 0.0f) {
                jitterRaw += std::abs(t - 2.0f * raw[1] + raw[0]) / radius;
                jitterFiltered += std::abs(f - 2.0f * filtered[1] + filtered[0]) / radius;
            }
            raw[0] = raw[1], raw[1] = t, filtered[0] = filtered[1], filtered[1] = f;
            ++count;
        }
    } dabAccuracy_;
    // Each brush's own pressure curve (Brush Lab, Preferences > Tablet), keyed as per-brush settings are (#78:
    // "builtin:<brush>", "custom:<recipe>"); <app data>/brush-curves.json keeps them.
    std::map<std::string, PressurePoints> brushCurves_;
    std::string pressureCurveKey() const;
    std::string pressureCurveKey(BrushType type, const BrushRecipe* recipe) const;
    std::string brushCurvesPath() const; // empty in tests and recordings
    PressurePoints strokeCurve_;  // the curve of the brush this stroke draws with
    PressurePoints& brushCurve(); // the current brush's (linear until edited)
    const PressurePoints* activeBrushCurve() const;
    void brushCurvesChanged();
    void loadBrushCurves();
    void drawPressureCurveEditor(const char* id, float width);
    int curveDragPoint_ = -1;
    // The curve graph both curve editors draw (Precision.cpp): x left to right, y bottom to top, 0..1; drag a point,
    // double-click to add one, right-click to remove one. `changed` while a point moves, `done` when an edit ends.
    void drawCurveGraph(PressurePoints& curve, float width, float height, int& dragPoint, bool& changed, bool& done);
    Spray spray_;
    float sprayScatter_ = 1.0f;          // jitter radius as a fraction of brush size
    glm::vec2 dragAnchor_{0.0f};         // DragRect: where the click landed (window pixels)
    glm::vec3 dragAnchorHit_{0.0f};
    StampPressure stampPressure_;        // DragRect / DragDot: the drag's firmest pressure (#146)
    float dabRadiusScale_ = 1.0f, dabStrengthScale_ = 1.0f, dabAngle_ = 0.0f; // per-dab overrides
    bool alphaInvert_ = false;
    // Alpha options (#76, core/AlphaOptions.h): the Alpha palette's Follow stroke direction, Angle, Angle jitter and
    // Tile, kept per brush (#78). The rake and the jitter's seed start again with each stroke (dabAt).
    AlphaOptions alphaOptions_;
    AlphaRake alphaRake_;
    uint32_t alphaSeed_ = 1;
    // The alpha pool (Alpha palette > Pool; session only): each dab, and each Drag Stamp, takes one of its alphas at random.
    // The seed starts from the stroke's number, so a stroke draws the same on every replay and no two look alike.
    std::shared_ptr<const AlphaPool> alphaPool_;
    uint32_t alphaStrokeSerial_ = 0;
    std::shared_ptr<const BrushAlpha> stampAlpha_; // this Drag Stamp's pick from the pool (null: the brush's alpha)
    // Drag Stamp / Slide Stamp (#136): Angle jitter's turn for this stroke's one stamp, from a seed that carries on
    // from stroke to stroke (each stamp gets its own turn).
    float stampJitter_ = 0.0f;
    uint32_t stampSeed_ = 0x2545f491u;
    // Drag Stamp / Slide Stamp re-stamp on every move; the footprint query is paid once, by the release's final stamp.
    glm::vec2 stampCursor_{0.0f};
    bool stampPlaced_ = false;
    bool benchStampFootprint_ = false; // bench.sh alpha with SF_BENCH_STAMP: every dab takes the stamp footprint
    SDL_Keymod slideKeysAtStart_ = SDL_KMOD_NONE; // the modifiers down when a Slide Stamp stroke began
    SlideStampTurn slideTurn_; // Slide Stamp: the alpha turned toward the cursor while the rotate key is held (#175)
    bool slideRotateHeld() const; // the Preferences > Input key is down now (and, for Shift, was not at the press)
    float lastDabAngle_ = 0.0f; // radians (UI tests: last_dab_angle)
    void drawAlphaOptions(bool vdm = false); // vdm: Brush > Vector Displacement's rows (no Tile, #136)
    std::mutex alphaMutex_;
    std::string pendingAlphaPath_; // set by the file dialog thread
    // Vector displacement brushes (PanelVdm.cpp, core/Vdm.h): the Brush palette's Vector Displacement section,
    // its file dialogs and actions, DragDot, and the DragRect stroke the VDM brush brings along (as the classic do).
    void dragDotTo(float x, float y, bool commit = false);
    bool vdmBrushActive() const { return brush_ == BrushType::Vdm && doc_.activeBrush < 0 && !paintMode_; }
    void drawVdmSection();
    void registerVdmActions();
    void pollVdm(); // every frame: file dialog results, and the stroke follows the brush
    void afterVdmCommand(const std::string& name, const CommandResult& r);
    // Facial shapes (PanelFace.cpp, core/Face.h): Tool > Facial Shapes (Generate, landmarks clicked on the canvas,
    // the Face test, takes played with the frame clock).
    void drawFaceContents();
    void registerFaceUiActions();
    void generateFaceShapesUi();
    bool hasFaceShapes() const;
    bool faceMouseDown(float x, float y, SDL_Keymod mod);
    void drawFaceOverlay();
    void animateFaceTake(float dt); // every frame (from animateLayers): file dialog results, take playback
    static void SDLCALL onFaceTakeChosen(void* userdata, const char* const* files, int filter);
    FaceFitLandmarks faceLandmarks_;
    bool facePlacing_ = false;
    int facePlaceIndex_ = 0;
    int faceSymmetry_ = 0; // 0 Auto, 1 On, 2 Off
    bool faceParts_ = true;
    float facePresetAmount_ = 1.0f;
    MorphAnimation faceTake_;
    std::string faceTakePath_;
    bool faceTakePlaying_ = false, faceTakeLoop_ = true;
    float faceTakeTime_ = 0.0f;
    std::mutex faceTakeMutex_;
    std::string pendingFaceTake_; // set by the file dialog thread
    // Cloth brush and Drape (PanelCloth.cpp, core/Cloth.h): Brush > Cloth, and the other visible Parts as the
    // surfaces the cloth collides with (built once, rebuilt when one of them changes).
    void drawClothSection();
    void drawClothPanel();                          // Tool > Cloth: the brush settings and Drape together
    void showClothPanel();                          // open it (the "Cloth settings..." links)
    void showToolSection(const char* id);           // open a Tool section ("tool.remesh") as its header click would
    void drawQRemeshLink();                         // Tool > Geometry: "Quad Remesh is in Remesh" + Open Remesh (PanelRetopo.cpp)
    void drawClothSettingsLink(const char* id);
    bool inClothPanel_ = false;
    void prepareClothColliders();
    void drawFoldGuideSection(); // Tool > Cloth > Fold guides (PanelCloth.cpp)
    bool clothUiValue(const std::string& name, double& out) const; // UI test values (UiTest.cpp)
    std::unique_ptr<ClothColliders> clothColliders_;
    std::vector<uint64_t> clothCollidersKey_;
    bool clothCollide_ = true; // Brush > Cloth > Collide with other Parts
    // Tool > Drape (PanelDrape.cpp, core/Drape.h): the active Part simulated on a worker, shown live; at rest or
    // Keep it is one undo step, Reset puts it back.
    struct DrapeJob;
    std::shared_ptr<DrapeJob> drape_;
    DrapeRequest drapeRequest_;
    bool drapeScaleTouched_ = false; // the user moved the slider: stop guessing
    uint32_t drapeScalePart_ = 0xffffffffu;       // the active Part the guess was made for
    void drawDrapeSection();
    void startDrape();
    void pollDrape();
    void finishDrape(bool keep);
    int drapeFrame() const; // the running Drape's frame count (0 when none; the UI tests read it)
    // Kelvinlet brushes and Alpha / VDM from viewport (PanelKelvinlet.cpp, core/Kelvinlet.h, core/ViewCapture.h).
    bool kelvinStrokeBrush() const; // KelvinGrab / Twist / Scale: the drag drives the brush, not dabs
    void kelvinBegin(const RayHit& hit);
    void kelvinTo(float x, float y);
    void kelvinAdvance();  // applies a bounded part of the move the cursor asked for
    bool kelvinNextStep(KelvinletStep& step); // that part, as a step (false: nothing left)
    bool kelvinPump();     // predictive strokes: hands the next step to the solver thread
    void kelvinCatchUp();  // every frame: the rest of a long move, a frame at a time
    void kelvinFinish();   // the stroke ends: all of it
    void drawKelvinletSection();
    void registerKelvinletActions();
    bool captureMouseDown(float x, float y); // true while Capture from view is armed (it takes the drag)
    void captureMouseMove(float x, float y);
    void captureMouseUp();
    void drawCaptureOverlay(); // the square being dragged and the result window
    void drawCaptureWindow();
    void recapture();
    bool kelvinUiValue(const std::string& name, double& out) const; // UI test values (UiTest.cpp)
    struct CaptureUi {
        bool armed = false, circle = false, open = false, haveFrame = false;
        glm::vec2 anchor{0.0f}, current{0.0f};
        CaptureFrame frame;
        CaptureOptions options;
        BrushAlpha alpha;
        std::shared_ptr<const VectorDisplacement> vdm;
        CaptureInfo alphaInfo, vdmInfo;
        std::string error;
        char name[64] = "Captured";
    } capture_;
    // Line Gradient (#99, LineGradient.cpp): Color > Line Gradient arms it; a drag on the view paints a colour ramp
    // (paint_gradient) whose two ends stay draggable, each change painting it again in place of the same undo step.
    // Enter, a camera move or any other edit keeps it; Esc takes it back.
    void registerLineGradientActions();
    bool gradientMouseDown(float x, float y, SDL_Keymod mod); // true when it takes the click
    void gradientMouseMove(float x, float y);
    void gradientMouseUp();
    bool gradientKey(SDL_Keycode key); // Enter / Esc
    void applyGradient();
    void endGradientEdit();
    void drawGradientOverlay();
    void drawLineGradientControls(); // Color palette
    // Stencil (#155, StencilOverlay.cpp; core/Stencil.h): the image over the view the brushes work through. Adjust
    // Stencil puts handles on it (move, scale, turn) and takes the drags and the arrow / - = / , . keys until Enter.
    void registerStencilActions();
    void drawStencilSection(); // Alpha palette
    void drawStencilOverlay(); // under the panels, over the model
    int stencilHandleAt(float x, float y) const; // 0 inside, 1 a corner, 2 the turn handle, -1 none
    bool stencilMouseDown(float x, float y, SDL_Keymod mod); // true when Adjust takes the click
    void stencilMouseMove(float x, float y);
    void stencilMouseUp();
    bool stencilKey(SDL_Keycode key, SDL_Keymod mod);
    bool stencilUiValue(const std::string& name, double& out) const;
    static void SDLCALL onStencilChosen(void* userdata, const char* const* files, int filter);
    void pollStencilFile();
    struct StencilUi {
        bool adjust = false;
        bool hideWhileNavigating = true;
        int handle = -1;             // being dragged (stencilHandleAt's)
        Stencil start;               // as it was when the drag began
        glm::vec2 startMouse{0.0f};
        unsigned tex = 0;            // the overlay's texture, of texImage (inverted when texInvert)
        const Image* texImage = nullptr;
        bool texInvert = false;
        std::string pendingPath;     // set by the file dialog thread (under alphaMutex_)
    } stencil_;
    // Reference images (ReferenceImages.cpp; core/Reference.h): View > Reference images. Adjust puts handles on the
    // selected one (drag inside to move, a corner to scale, Shift keeps its proportions) until Enter or Esc; outside
    // Adjust they take no clicks at all.
    void registerReferenceActions();
    void drawReferencesSection(); // View palette
    void drawReferenceOverlay();  // Adjust's outline and handles, under the panels
    bool referenceCorners(const ReferenceImage& r, std::array<glm::vec2, 4>& out) const; // window corners; false edge-on
    bool referenceMouseDown(float x, float y, SDL_Keymod mod); // true when Adjust takes the click
    void referenceMouseMove(float x, float y);
    void referenceMouseUp();
    bool referenceKey(SDL_Keycode key, SDL_Keymod mod);
    bool referenceUiValue(const std::string& name, double& out); // (reference_render_r renders)
    // Frozen views (ReferenceImages.cpp; core/Reference.h): View > Frozen views stamps the view as a flat picture down
    // the canvas edge. Session only: never in doc_.references, so Adjust, projects and renders never see them.
    void stampView();
    void drawFrozenViewsSection(); // View palette
    std::vector<ReferenceImage> viewStamps_;
    bool takeReferenceDrop(const std::string& path); // an image dropped while the section shows becomes a reference
    void openReferenceDialog(int kind);              // 0 add images, 1 the front of a pair, 2 its side
    static void SDLCALL onReferenceChosen(void* userdata, const char* const* files, int filter);
    void pollReferenceFiles();
    struct ReferenceUi {
        int selected = -1; // in doc_.references
        size_t count = 0;  // doc_.references.size() last frame (a new one is selected)
        bool adjust = false;
        int handle = -1;   // being dragged: 0 inside, 1-4 a corner (referenceHandleAt's)
        ReferenceImage start; // as it was when the drag began
        glm::vec2 startMouse{0.0f};
        glm::vec2 startLocal{0.0f}; // the pointer in the reference's own plane at the press
        double sectionShownAt = -1.0; // seconds() when the View palette last drew the section (drops go to it)
        int dialogKind = 0;
        std::vector<std::string> pending; // set by the file dialog thread (under alphaMutex_), with pendingKind
        int pendingKind = 0;
        std::string pairFront; // the pair's front image, waiting for its side
    } refUi_;
    bool gradientUiValue(const std::string& name, double& out) const; // UI test values
    struct GradientUi {
        bool armed = false;
        bool placed = false;          // painted, and its ends can still move
        int handle = -1;              // being dragged: 0 the start, 1 the end, 2 a new line
        glm::vec2 a{0.0f}, b{0.0f};   // window pixels
        glm::vec2 grabOffset{0.0f};   // from the pointer to the handle it grabbed
        glm::vec3 to{0.0f};           // the End colour (linear)
        bool toClear = false;
        uint64_t revision = 0;        // the undo history right after it was painted
        glm::mat4 view{1.0f};         // the camera and canvas it was painted in
        glm::vec4 canvas{0.0f};
        glm::vec2 appliedA{0.0f}, appliedB{0.0f};
        glm::vec3 appliedFrom{0.0f}, appliedTo{0.0f};
        bool appliedClear = false;
    } gradient_;
    glm::vec3 kelvinCenter_{0.0f};
    float kelvinRadius_ = 0.0f, kelvinLastX_ = 0.0f;
    glm::vec3 kelvinTarget_{0.0f}; // KelvinGrab: where the cursor wants the grabbed point
    float kelvinPending_ = 0.0f;   // Twist / Scale: the turn or scale still to apply
    float kelvinAmount_ = 1.0f;
    bool kelvinOnCard_ = false;         // this stroke is drawn by the card and laid when the pen lifts (LiveMove::steps): no steps
    bool kelvinMaskHinted_ = false;     // this stroke's "nothing near a mask" hint was shown
    bool kelvinMovedThisFrame_ = false; // kelvinTo moved it since the last kelvinCatchUp
    static void SDLCALL onVdmChosen(void* userdata, const char* const* files, int filter);
    static void SDLCALL onVdmExportChosen(void* userdata, const char* const* files, int filter);
    friend void drawVdmGrid(App&, GridMode);
    std::mutex vdmMutex_;
    std::string pendingVdmPath_, pendingVdmExport_; // set by the file dialog threads
    VdmImportOptions vdmImport_;
    int vdmPlaneRes_ = 256, vdmCaptureSize_ = 256;
    char vdmName_[64] = "My VDM";
    bool vdmStrokeAuto_ = false;              // the VDM brush switched the stroke to DragRect
    StrokeType vdmSavedStroke_ = StrokeType::Dots;
    bool vdmWasActive_ = false;
    // Persistent brush library (PanelBrushLibrary.cpp, core/BrushLibrary.h): the Custom brushes list
    // with its right-click menu, paste (Ctrl+V), and saving Brush Lab edits a moment after the last change.
    void initBrushLibrary();
    void drawCustomBrushes();
    void drawBrushLibraryPopups();
    void pasteBrush();
    void installBrushFile(const std::string& path); // opened, dropped or chosen .sfbrush files
    void copyBrushCode(int index);
    void revealBrushFile(int index);
    void watchActiveBrush(); // the active brush as it is now counts as saved
    void flushBrushEdits();  // save recipe edits that are still waiting
    void autosaveBrush();    // per frame: saves recipe edits once they settle
    void saveBrushEdits(int index);
    struct BrushWatch {
        int index = -1;
        std::string name, json;
        bool pending = false;
        double changedAt = 0.0;
    } brushWatch_;
    enum class BrushPopup { None, Rename, Delete } brushPopup_ = BrushPopup::None;
    std::string brushPopupName_;   // the brush the popup is about
    char brushRenameBuf_[64] = "";
    std::string brushPopupError_; // why the last rename failed
    int listedBrush_ = -1;        // active brush when the list was last drawn (to scroll to a new one)
    std::string pendingRename_;    // new name typed in the recipe editor, applied after the panel is drawn
    // Vertex paint and Lit Sphere materials (PanelVertex paint.cpp)
    bool paintMode_ = false;  // Paint brush: colour only, no sculpting (Rgb on, Raise off)
    bool paintRgb_ = false;   // also paint the colour while sculpting (Rgb + Raise)
    bool strokePaint_ = false, strokeSculpt_ = true;
    bool strokeColourSmooth_ = false; // Shift with the Paint brush: the stroke smooths the colour, not the shape
    void registerPaintUiCommands();
    std::string litsphereFolder() const; // <library>/Lit Spheres, empty without a library
    void loadLitSphereLibrary();         // custom Lit Spheres from the studio folders and lit sphereFolder() (start-up)
    void loadLitSphereDialog();          // Material > Load Lit Sphere...
    void rescanLitSphereFolder();        // loads new / changed images in lit sphereFolder(), drops deleted ones
    void materialListShown();         // a material list is on screen: rescans when it has just opened
    std::vector<std::string> litsphereSubfolders() const; // sub-folders of litsphereFolder() (one level), sorted
    std::string litsphereLocked(int index) const;         // why Rename / Move can't touch it ("" = they can)
    bool litsphereInUse(int index) const;                 // the scene's material or a Part's own (part_material)
    bool moveLitSphereFile(int index, const std::string& to, const std::string& group, std::string& error);
    std::map<std::string, std::pair<uintmax_t, int64_t>> litsphereFolderSeen_; // path -> size, time at the last scan
    std::set<std::string> hiddenLitSphereFiles_; // removed Lit Spheres whose file couldn't go to the trash
    int materialListFrame_ = -10;
    void setFlatShading(bool flat); // the scene's shading, and the preference for the next session
    // The view's background (#21): gradient or a flat display colour; also the preference for the next session.
    void setBackground(bool gradient, const glm::vec3& color);
    void drawBackgroundControls(const char* idSuffix); // Preferences > Display and the Render palette
    void drawShadingControls();     // Material palette and Tool > Viewport Look: Smooth | Flat, and the Part's own
    void drawViewportShadingControls(); // Material palette: Lit Sphere | PBR and the environment
    // The HDRIs added with Add HDRI... (core/EnvironmentMath.h): paths in <prefs>/hdri.json, never in ui.json, so a
    // shared layout can't make the app read a file. UI tests neither read nor write it.
    void addHdriDialog();
    void loadHdriPrefs();
    void saveHdriPrefs() const;
    std::string hdriNote_; // why the last Add HDRI... was refused, shown under the Environment list until the next pick
    void paintAt(const DabParams& p);
    bool pickColorUnderCursor(bool live = false); // true when it took a colour (or a Face group); live: a drag's preview, no status or toast
    bool eyedropperArmed_ = false; // the Eyedropper button: the next press on the canvas picks there (touch, pen, mouse), then it disarms
    void setEyedropper(bool on);
    // The Eyedropper's press-drag: the colour under the pointer shows live (swatch + a loupe above the finger), letting go
    // commits it; Esc, or letting go off the model, puts the previous colour back (PanelVertexPaint.cpp).
    glm::vec3 eyedropperPrevColor_{1.0f};
    BrushMaterial eyedropperPrevMaterial_;
    bool eyedropperLive_ = false; // the pointer is over a Part: the loupe shows its colour
    void eyedropperPress(float x, float y);
    void eyedropperMove();
    void eyedropperRelease();
    void eyedropperCancel();
    void drawEyedropperLoupe();
    // First paint stroke on a mesh without vertex paint: undo swaps this paint stack (no colours) back in, so the
    // attribute goes away again.
    std::unique_ptr<PaintStackUndo> paintSnapshot_;
    void beginPaintStroke();
    void finishPaintStroke(UndoRecord& record);
    TexturePainter texturePainter_; // strokes into the Part's texture (core/Texture.h)
    // Texture Image sub-palette (PanelTexture.cpp): texture painting on UVs, Auto UV, the UV view.
    void drawTextureMapContents();
    void registerTextureUiActions();
    // UV Editor (PanelUvEditor.cpp): the window with the 2D UV layout and its tools, the 3D Seam / Select tool, the
    // seams and colours on the model, a background unwrap. UvEditorUi (that file) does the work.
    friend struct UvEditorUi;
    void registerUvEditorActions();
    void drawUvEditor();
    void drawUvEditorOverlay(); // the marked seams on the model, the 3D tool's cursor
    void pollUvEditor();
    void uvEditorChanged(); // a uv_* command ran: the editor's caches are stale
    bool uvEditorKey(SDL_Keycode key, SDL_Keymod mod); // keys over the UV view (true: taken)
    bool uvToolActive() const;
    int uvTool() const; // 0: none on
    void setUvTool(int tool);
    bool uvToolMouseDown(float x, float y, SDL_Keymod mod);
    void uvToolDragTo(float x, float y);
    void uvToolRelease();
    const MeshOverlay* uvEditorOverlay(uint32_t part); // what syncScene hands the renderer for the model
    bool uvEditorBusy() const;
    // UI test values: uv_editor_open, uv_islands, uv_seams, uv_selected, uv_select_mode, uv_pins, uv_tiles,
    // uv_stretch_x1000, uv_flipped_x1000, uv_density, uv_max_u, uv_unwrapping, uv_unwraps, uv_packs, uv_tool,
    // uv_view_triangles, uv_overlay, uv_pack_columns, uv_pack_rows (the Pack fields); NaN for other names.
    double uvEditorTestValue(const std::string& name);
    std::shared_ptr<struct UvEditorState> uvEditor_;
    // UV Editor > Pack: the UDIM grid to fill, Columns x Rows (#135). Projects keep their own; new ones and
    // projects from before take the preference (UiPrefs::uvPackColumns / uvPackRows), which the sliders set too.
    int uvPackColumns_ = 1, uvPackRows_ = 1;
    // After uv_pack / uv_unwrap from anywhere (the panel, a script, the console): the fields show the grid it used.
    void uvPackGridUsed(const Args& args);
    bool showUvEditor_ = false;
    // Garments (PanelGarments.cpp): Tool > Garments and the Pattern window (the pattern panels flat at real size,
    // edited through the garment_* commands, with the window's own undo of the pattern). GarmentUi does the work.
    friend struct GarmentUi;
    void registerGarmentActions();
    void drawGarmentsContents();
    void drawGarments();
    void garmentsChanged(bool garmentCommand); // a command ran: re-read the pattern (garment_*: one undo step)
    bool garmentKey(SDL_Keycode key, SDL_Keymod mod); // keys over the Pattern window (true: taken)
    // UI test values: garment_window_open, garment_panels, garment_seams, garment_selected, garment_undo_steps,
    // garment_edits, garment_problems, garment_points and the selected panel's first point (garment_point_x / _y in
    // mm, garment_point_u / _v on the window); NaN for other names.
    double garmentTestValue(const std::string& name);
    static void SDLCALL onGarmentFileChosen(void* userdata, const char* const* files, int filter);
    std::shared_ptr<struct GarmentEditorState> garments_;
    // Drape on the body (PanelGarmentDrape.cpp; core/GarmentDrape.h): Place panels (a click on the body per panel),
    // the placed panels as a preview Part (no undo), Drape live on it, Convert to Part (one undo step).
    struct GarmentDrapeJob;
    std::shared_ptr<GarmentDrapeJob> garmentDrape_;
    int garmentPlacing_ = -1;      // the panel the next click on the body places (-1: not placing)
    int garmentEditPanel_ = -1;    // the placed panel Turn / Wrap / Gap adjust
    garment::Placement garmentEdit_; // its values while a slider is dragged
    bool garmentEditing_ = false;
    bool garmentPreviewDirty_ = false;
    uint32_t garmentPreview_ = 0;  // the preview Part's id (0: none)
    std::vector<glm::vec3> garmentDrapeResult_; // metres, the last drape (Convert to Part keeps it)
    float garmentSeamGapMm_ = -1.0f;            // its widest seam gap, whether it rested, particles left inside a
    bool garmentDrapeRested_ = false;           // body (UI tests)
    int garmentInside_ = -1;
    void drawGarmentDrapeSection();
    bool garmentPlaceMouseDown(float x, float y, SDL_Keymod mod);
    void garmentPreviewRefresh();
    void dropGarmentPreview();
    void startGarmentDrape();
    void pollGarmentDrape();
    void finishGarmentDrape();
    void convertGarment();
    void garmentDraped(); // before garment_drape: the placement preview goes (else it collides), placing stops
    // UI test values: garment_placed, garment_placing, garment_drape_running, garment_draped, garment_preview,
    // garment_units, garment_seam_gap_mm, garment_drape_rested, garment_inside; NaN for other names.
    double garmentDrapeTestValue(const std::string& name);
    bool showGarments_ = false;
    // Auto UV on a worker (xatlas takes seconds on big meshes): the button, New Texture, and the uv_auto command from
    // the console, an AI tool or a UI test (resolution 0: the texture's size, or the size chosen under Texture Image).
    void startAutoUv(int resolution = 0, bool keepTexture = true, bool command = false, double timeLimit = autoUvTimeLimit);
    CommandResult startAutoUvCommand(const Args& args); // runCommand's uv_auto (macros keep the synchronous one)
    void decimateCopyForAutoUv();
    void startNewTexture(); // New Texture on the top shelf / Color palette: Auto UV first when there are no UVs
    void pollAutoUv();
    // A command that runs on a worker (uv_auto): it returned at once and its result comes later. The console, the AI
    // link and UI tests wait for it before their next statement, then take its result (once).
    bool commandRunning() const { return (autoUv_ && autoUv_->command) || generateCommand_ || booleanMake_ || (qremesh_ && qremesh_->command); }
    bool takeCommandResult(CommandResult& out) {
        if (!commandResult_) return false;
        out = *std::exchange(commandResult_, std::nullopt);
        return true;
    }
    std::optional<CommandResult> commandResult_;
    // image_to_3d / text_to_3d from a command (console, script, AI tool): the service call waits on a worker (minutes at
    // worst, the window stays alive and shows its status), the result lands in pollGenerateCommand (PanelGenerate3D.cpp).
    struct GenerateCommandJob {
        std::string name;
        Args args;
        ai::GenerateJob job;
        std::shared_ptr<ai::GenerationProgress> progress;
        std::future<ai::GeneratorResult> done;
        std::chrono::steady_clock::time_point start;
        uint64_t revision = 0; // the scene it will replace: if it changed meanwhile, nothing is replaced
    };
    std::unique_ptr<GenerateCommandJob> generateCommand_;
    CommandResult startGenerateCommand(const std::string& name, const Args& args);
    void pollGenerateCommand();
    struct AutoUvJob {
        std::future<bool> done;
        std::shared_ptr<std::atomic<float>> progress;
        std::shared_ptr<std::atomic<AutoUvStage>> stage;
        std::chrono::steady_clock::time_point started;
        std::shared_ptr<std::atomic<bool>> cancel;
        std::shared_ptr<AutoUvResult> result;
        std::shared_ptr<std::string> error;
        uint32_t part = 0;            // Part id it unwraps
        size_t triangles = 0;            // the mesh must still have this many triangles when it finishes
        bool hadUvs = false;
        bool keepTexture = true;         // a painted texture moves onto the new UVs (uv_auto keep_texture=false: not)
        bool command = false;            // started by the uv_auto command: its result goes to commandResult_
    };
    std::unique_ptr<AutoUvJob> autoUv_;
    bool textureAfterAutoUv_ = false;    // the running Auto UV came from New Texture: make the texture after it
    // The Auto UV that reached the time limit: the panel says what to do while that Part is still the mesh it was.
    struct AutoUvTooDetailed {
        uint32_t part = 0; // Part id, 0: none
        size_t triangles = 0;
        bool hadUvs = false;
    } autoUvTooDetailed_;
    int textureSizeChoice_ = 1;          // 1K, 2K, 4K, 8K, 16K (opt-in)
    bool showUvView_ = false;            // Texture Image > Show UVs
    // Material channels (PanelPbr.cpp): channel toggles, the solo channel view and map export under Texture Image,
    // the brush material (per-channel values and swatches) in the Color palette, and per-channel chips on the
    // Paint Layers rows (enable, blend, opacity).
    void drawTextureChannelsContents();
    void drawBrushMaterialContents();
    // The channel chips of texture layer `layer` (a row under its name).
    Args drawLayerChannelChips(int layer); // the texture_layer_channel arguments to run (empty: nothing clicked)
    void registerPbrUiActions();
    double benchmarkDrawMs(int frames); // PanelPbr.cpp: UI tests' draw_ms
    double pbrTestValue(const std::string& name) const; // UI test values (UiTest.cpp), NaN when not one of ours
    // Fill layers, Material Recipes and Mesh Maps (PanelFill.cpp).
    struct MeshMapJob;
    std::shared_ptr<MeshMapJob> meshMapJob_; // a Mesh Maps bake on a worker thread (full, or the tiles near a change)
    bool meshMapsWanted_ = false;            // bake the active Part's Mesh Maps in full (Bake, or a Fill layer asked)
    uint64_t meshMapsRevision_ = 0;          // the undo revision the live update last looked at
    std::string meshMapStatus_;
    double lastMeshMapUpdateMs_ = 0.0;
    uint64_t meshMapUpdates_ = 0;
    glm::vec3 fillColorEdit_{1.0f};
    bool fillColorEditing_ = false;
    void updateMeshMaps();      // once a frame (syncScene): starts and lands Mesh Maps bakes
    bool meshMapsBusy() const;
    void drawFillLayerControls(); // Tool > Paint Layers, below the layer list
    double fillTestValue(const std::string& name) const;
    int exportPresetChoice_ = 0;
    // Dense textured meshes: while the Paint brush hovers, the texture painting caches for the area under it are
    // built ahead of the first dab (PanelPbr.cpp; TexturePainter::prewarm).
    void prewarmTexturePaint();
    glm::vec3 prewarmCenter_{1e30f};
    float prewarmRadius_ = 0.0f;
    // Bake sub-palette (PanelBake.cpp): normal / displacement / AO / cavity / colour maps from a high-poly onto
    // the active Part's UVs (core/Bake.h), on a worker thread, and the baked normal map shown on the model.
    void drawBakeContents();
    void registerBakeUiActions();
    void startBake();
    void pollBake();
    // The normal map to preview on Part `id` (null when none, it is turned off, or the mesh changed).
    const NormalMapView* bakeNormalMap(uint32_t id, const Mesh& mesh);
    bool bakeBusy() const;
    // The last bake's normal map PNG when its Part is shown and still fits it (Send to Unreal takes it along).
    std::string bakedNormalMapFile(bool& directX);
    // UI test values: bake_running, baked_maps (maps in the last bake), bake_size, bake_files, normal_map_preview
    // (1 when the active Part shows a baked normal map); NaN for other names.
    double bakeTestValue(const std::string& name);
    std::shared_ptr<struct BakeUiState> bake_;
    // Splats > Train from capture (PanelSplatTrain.cpp, ai/SplatTrainer.h): Brush trains a splat from a phone
    // capture in the background; each checkpoint replaces the splats in the viewport (live preview).
    void registerSplatTrainUi();
    void drawSplatTrainSection(); // top of the Splats palette
    void drawSplatTrainOverlay(); // progress over the canvas, the tool download prompt
    void pollSplatTrain();
    bool splatTrainBusy() const;
    // UI test values: splat_training, splat_previews, splat_train_prompt, splat_train_step, splat_train_stage,
    // splat_train_psnr; NaN for other names.
    double splatTrainTestValue(const std::string& name);
    std::shared_ptr<struct SplatTrainUi> splatTrain_;
    // File > Render with... (PanelRenderBridge.cpp, ai/RenderBridge.h): a still from a Hydra render delegate through
    // the user's render helper, run as its own program; the Render window, Preferences > Render bridge.
    void registerRenderBridgeUi();
    CommandResult startRenderBridge();
    void openRenderInEditor();
    void pollRenderBridge();
    void pollEevee(); // Eevee's job, the turntable's frames and their loop (PanelRenderBridge.cpp)
    void drawRenderBridgeOverlay(); // the Render window, the helper prompt
    void drawRenderBridgePrefs();
    void shutdownRenderBridge();    // (the still's texture, while the GL context is current)
    bool renderBridgeBusy() const;
    // UI test values: render_bridge_state, _window, _confirm, _ready, _renderers, _shown, _command; NaN otherwise.
    double renderBridgeTestValue(const std::string& name);
    std::shared_ptr<struct RenderBridgeUi> renderBridge_;
    // Material > Still Render (PanelStillRender.cpp, render/StillImage.h): a still built from many jittered frames, with soft
    // shadows from the environment. On demand only: nothing runs, and the view's frame rate is untouched, until it is started.
    void registerStillRenderUi();
    CommandResult startStillRender(int width, int height, bool turntable, const std::string& folder);
    void pollStillRender();
    void drawStillRenderSection();  // Material palette, under Save Render
    void drawStillRenderOverlay();  // the progress window with the running image
    void shutdownStillRender();     // (the preview's texture, while the GL context is current)
    bool stillRenderBusy() const;
    bool stillRenderSave(const std::string& format, const std::string& path, std::string& message);
    // UI test values: still_state (0 idle, 1 running, 2 done, 3 failed, 4 stopped), still_done, still_total, still_window,
    // still_width, still_height, still_frame, still_frames; NaN for other names.
    double stillRenderTestValue(const std::string& name);
    std::shared_ptr<struct StillRenderUi> stillRender_;
    // File > Export > Turntable video... and `turntable_video` (PanelTurntable.cpp, core/TurntablePlan.h): the model turned once
    // round into an MP4, a looping GIF or PNG frames, each frame drawn offline at its exact angle. Free while closed.
    void registerTurntableUi();
    CommandResult startTurntable(const struct TurntableOptions& options, const std::string& path);
    bool renderTurntableFrame(int frame, std::string& err);
    bool turntableStep(double budgetSeconds); // a few frames (0: all); true while more remain
    bool turntableBusy() const;
    void drawTurntableUi();
    double turntableTestValue(const std::string& name); // turntable_running, _window, _frame, _frames, _ok, _ms_per_frame, _bytes
    std::shared_ptr<struct TurntableUi> turntable_;
    std::string lastExportFolder_; // where the last export went: the default folder for baked maps
    // Cached UV wireframe of the active Part for the UV view: segments in 0..1 UV space.
    std::vector<glm::vec2> uvLines_;
    uint64_t uvLinesKey_ = 0;
    // Preferences > Performance (PanelPerformance.cpp): antialiasing and fast navigation, multithreading, what the
    // last stroke cost per dab, and memory. viewSamples() picks this frame's 3D view samples.
    void registerPerformanceUiActions();
    void drawPerformanceSection();
    int viewSamples();
    void applyPerformancePrefs();
    void notePerformanceFrame(double syncMs); // after syncScene: upload time, GPU memory warnings
    void stepBrushList(); // a still frame's work on the brush search's owner list (core/BVH.h advanceBrushList)
    void noteStillness();                     // after viewSamples: RenderSettings::stillSeconds, stroking
    // View shadows and AO (render/Occlusion.h; PanelView.cpp): the preferences into renderSettings_, by the hardware
    // tier where they are left to it, and off while the view moves or a stroke runs where they would cost the frame
    // (the Essential tier, Turbo, or frames slower than the display's), back on once it settles.
    void applyViewEffects();
    void drawViewEffectsControls(const char* idSuffix); // Preferences > Display and Material > Viewport Shading
    bool viewEffectsDropped_ = false;
    // Splats' view-dependent colour (SH 1-3): off on the floor tier (it doubled the frame at 1.5M splats, SH 3, on the
    // floor bench machine), where their SH aren't uploaded either. UI tests (render_cell splats=1) force it on.
    bool splatViewColorForced_ = false;
    int viewEffectsBusyFrames_ = 0;
    double viewEffectsBusyAt_ = 0.0, viewEffectsBusyMs_ = 0.0;
    struct PerfState {
        glm::mat4 lastView{0.0f};
        int framesStill = 0;          // frames since the view last moved
        double stillSince = 0.0;      // when it last moved (ImGui::GetTime)
        bool fastNow = false;         // this frame draws without antialiasing (fast navigation)
        bool proxyPrebuild = false;   // still frames build stale motion proxies (Renderer::setProxyPrebuild)
        bool proxyNow = false;        // this frame draws big meshes' motion proxy (fast navigation)
        bool movingNow = false;       // the view moved in the last few frames (the frame governor counts these)
        size_t sceneTriangles = 0;    // visible triangles in full detail, last frame
        int samplesWanted = 0;        // viewSamples() for the last frame
        int samplesUsed = 0;          // what the renderer managed last frame (fewer when out of memory)
        double strokeSyncMs = 0.0;    // upload time summed over the open stroke's frames
        int strokeFrames = 0;
        SculptTimings lastStroke;     // the last finished stroke
        double lastStrokeSyncMs = 0.0;
        int lastStrokeFrames = 0;
        bool gpuOutOfMemory = false;
        double lastSyncMs = 0.0;      // the last frame's scene sync (GPU uploads)
        std::string traceJobs;        // the background jobs running at the last traced frame
        double traceJobsSince = 0.0;  // (seconds) when they last changed
        double traceLongMs = 33.0;    // perftrace::kLongFrameMs (SF_PERF_TRACE_MS: UI tests write every frame)
    } perf_;
    // Help > Record a performance trace (core/PerfTrace.h, #127; PanelPerformanceProfile.cpp): the toggle, and the
    // lines it writes: long frames (with the loop's phase times), strokes, long commands, background jobs.
    void togglePerfTrace();
    void tracePerfFrame(const double* phase); // phase[0..6]: the main loop's marks (App::run)
    void tracePerfStroke(const std::string& label);
    std::string perfTraceScene() const;       // mesh size, levels, view state
    std::string perfTraceJobs() const;        // the background jobs running now, by name
    // Hardware profile (PanelPerformanceProfile.cpp; app/Calibration.h, core/HardwareProfile.h, core/FrameGovernor.h):
    // calibrates on first launch and when the GPU, driver or version changes; the profile section of Preferences >
    // Performance; the adaptive frame governor, fed every frame between FrameBegin and FrameEnd.
    void initHardwareProfile();
    void shutdownHardwareProfile();
    void hardwareProfileFrameBegin();
    void hardwareProfileDrawStart(); // the 3D view's draw begins (the CPU's time before it isn't the triangles')
    void hardwareProfileFrameEnd(); // before the swap: feeds the governor, runs a calibration step
    void drawHardwareProfileOverlay(); // calibration progress over the first frames (Esc skips)
    bool hardwareCalibrating() const;  // a calibration is running (proof mode waits for it)
    void drawPerformanceProfileSection();
    void registerPerformanceProfileUiActions();
    bool hardwareProfileGoverns() const; // the profile's motion proxy threshold applies (else the fixed default)
    void applyHardwareProfile(const struct HardwareProfile& profile, bool announce);
    void finishCalibration();
    std::shared_ptr<struct HwProfileUi> hwProfile_;
    // Hardware tiers (PanelHardwareTier.cpp, core/HardwareTier.h): the tier, GPU and Compute part of Preferences >
    // Performance, the first-run tier card, the tier chip and Turbo in the top bar, the memory guard.
    void drawHardwareTierSection();
    void drawTierCard();               // once per machine, after calibration (or a hardware change); never blocks
    bool tierCardCovered() const;      // a modal card is over it: the tier card waits (not drawn, no input)
    bool calibrationQuiet() const;     // a finger screen: the machine check shows nothing and runs only while idle
    bool calibrationBoxShown() const;
    bool tierCardShowing() const;
    int calibrationBoxFramesOnTouch() const; // (a check that was quiet all along reads 0)
    bool tierCardEvent(const SDL_Event& e); // its buttons take the press (never the canvas); Esc and Enter put it away
    void dismissTierCard();            // Got it, the close, Esc, Enter: not again on this machine (saved)
    void tierCardFromDisk();           // UI tests' restart: shown again unless the saved profile puts it away
    void updateUndoNotice();           // every frame: "Oldest N undo steps removed to free memory" when a history dropped steps
    void updateTierMemoryGuard();      // every frame (cheap: looks once a second)
    void registerHardwareTierUiActions();
    void saveProfileOverrides(const struct ProfileOverrides& o); // map, save, apply
    std::string tierChipLabel() const; // "HIGH" / "" (no profile in this run)
    void setTurbo(bool on);
    bool turboOn() const;
    bool turbo_ = false;               // (mirrors the profile's overrides.turbo; SF_TURBO=1 for benches)
    double turboToggledAt_ = -10.0;    // the bolt's little animation
    // Splats > Make sculptable (PanelSculptable.cpp, core/Sculptable.h): splat capture -> sculptable Part on a
    // worker thread; the crop box and the face landmark review in the viewport.
    void registerSculptableUiActions();
    void drawSculptableSection();
    void startSculptable(int stage); // 0 all, 1 the scan for review, 2 finish the reviewed scan
    void pollSculptable();
    bool sculptableBusy() const;
    Args sculptableArgs(int stage) const;
    void setSculptableCrop(bool on);
    void runSculptableGuides(Args args); // face_guides, keeping the landmarks it reports
    void drawSculptableOverlay();
    bool sculptableMouseDown(float x, float y); // true if it took the click (a landmark, a crop handle)
    void sculptableMouseMove(float x, float y);
    void sculptableMouseUp();
    bool sculptableReviewActive() const;
    bool sculptableHot() const; // the cursor is on a landmark dot or crop handle (no brush ring), or placing landmarks
    bool sculptableLandmarkScreen(int i, ImVec2& out) const; // UI tests: where landmark i is drawn
    double sculptableTestValue(const std::string& name);     // NaN for names it doesn't know
    double autoMaskTestValue(const std::string& name) const; // auto_mask_<kind>: its Strength, -1 when off (NaN: other names)
    std::shared_ptr<struct SculptableUiState> sculptable_;
    // Tool > Remesh > QRemesh (quad retopology on a worker thread) and Part > Project (ProjectAll); PanelRetopo.cpp.
    void registerFaceGroupBrushActions(); // the Face group brush, New group each stroke, Pick group (PanelFaceGroupBrush.cpp)
    void registerRetopoUiActions();
    void registerEdgeUiActions(); // Geometry > Edges (PanelEdges.cpp)
    void drawQRemeshContents();
    void drawProjectContents();
    void startQRemesh();
    void drawKeepTextureCheckbox(const char* id, const char* path); // Keep Texture under Remesh and QRemesh (PanelTexture.cpp)
    // Voxel Remesh of a painted Part with Keep Texture: the remesh, Auto UV and texture transfer run on a
    // worker thread (PanelRetopo.cpp); otherwise Voxel Remesh is the plain remesh command.
    // Who asked (#121): the button, Quick Remesh (its key or the held-key drag on the background) or Remesh after
    // each stroke. The quick ones never land over strokes made while they ran: they remesh again instead.
    enum class RemeshTrigger { Button, Quick, AfterStroke };
    void startVoxelRemesh(RemeshTrigger trigger = RemeshTrigger::Button);
    void pollVoxelRemesh();
    void quickRemesh(RemeshTrigger trigger); // Quick Remesh / Remesh after each stroke: checks, then startVoxelRemesh
    void drawQuickRemeshContents();          // their checkboxes under Tool > Remesh (PanelRetopo.cpp)
    std::string remeshSkippedNote(int reason);           // why Remesh after each stroke passed over this Part (0 levels, 1 layers, 2 texture)
    void strokeEndedForRemesh(const UndoRecord& stroke); // Remesh after each stroke: did it stretch the surface?
    bool quickRemeshDragDown(float x, float y);          // a press with the drag key held: background = whole Part, model = refresh
    void quickRemeshKey(SDL_Keycode key, SDL_Keymod mods, bool down); // tracks the held drag key
    SDL_Keycode quickRemeshDragKey_ = SDLK_UNKNOWN; // the "hold and drag" key while it is down
    // The topology refresh gesture (PanelRetopo.cpp): the drag key held and a drag on the model refreshes the stretched
    // triangles under the brush (Sculptor::refreshTopologyDab), one undo step per drag, no dialog.
    void refreshTopologyDown(float x, float y, const RayHit& hit);
    void refreshTopologyTo(float x, float y);
    void refreshTopologyRelease();
    float refreshEdge_ = 0.0f;              // the edge length this gesture refreshes towards
    glm::vec3 refreshLast_{0.0f};           // the last dab's centre (dabs are spaced along the surface)
    bool refreshHaveLast_ = false, refreshChanged_ = false;
    size_t refreshTrianglesBefore_ = 0;
    uint32_t refreshPart_ = 0;                 // the Part the gesture began on
    int refreshDabs_ = 0, lastRefreshDabs_ = 0; // dabs this gesture / the last finished one (UI tests: refresh_dabs)
    // Hold-to-navigate keys (Preferences > Navigation, NavBindings.h): the key down now that is bound to Hold to orbit /
    // pan / zoom, and which move (0 orbit, 1 pan, 2 zoom; -1 none). Any press on the canvas while it is held is that
    // camera drag (navMoveForPress); the drag goes on to the button's release, as Hold Space does.
    void navHoldKey(SDL_Keycode key, SDL_Keymod mods, bool down); // tracks it (dispatchEvent, as quickRemeshKey)
    int navMoveForPress(Uint8 button) const; // the move a press starts: a held key's, or a custom drag gesture's; -1 none
    std::vector<std::string> navWarningLines() const; // Preferences > Navigation's warnings, one line per problem
    int navConflictCount() const { return int(navWarningLines().size()); } // (UI tests: nav_conflicts)
    void resetNavigationBindings();          // Preferences > Navigation > Navigation defaults
    SDL_Keycode navHoldKey_ = SDLK_UNKNOWN;
    int navHoldMove_ = -1;
    // Fly navigation (FlyNav.cpp, FlyNav.h): the Fly action turns the mouse and W A S D Q E into a flight through the scene
    // (perspective only); the view keeps its orbit target underneath, so orbiting after it turns about where it looks.
    void setFly(bool on);                           // the action (a toggle; held longer than a tap: the key's release ends it)
    void updateFly(float dt);                       // once a frame: the held keys move the view
    bool flyKeyEvent(const SDL_KeyboardEvent& k);   // dispatchEvent: true when flying took the key
    bool flyWheel(float steps);                     // the wheel sets the speed while flying
    bool flying() const { return flying_; }
    bool flying_ = false;
    float flySpeed_ = 0.6f;                         // view distances per second (kFlySpeedDefault); the wheel changes it
    Uint64 flyStartNs_ = 0;
    SDL_Keycode flyChordKey_ = SDLK_UNKNOWN;        // the key that started it, for hold-to-fly
    unsigned flyKeys_ = 0;                          // the held W A S D Q E, as bits (physical keys: any layout)
    bool autoRemeshDue_ = false;                    // a stroke stretched the surface: remesh once nothing waits
    uint32_t autoRemeshPart_ = 0;                   // the Part (id) that stroke was on: never another one
    size_t lastStrokeStretched_ = 0;                // the last stroke's stretched edges (UI tests: stroke_stretched)
    std::set<std::pair<uint32_t, int>> remeshSkipNoted_; // (Part id, reason) already told why a remesh was skipped
    struct VoxelRemeshJob {
        RemeshTrigger trigger = RemeshTrigger::Button;
        uint64_t revision = 0; // doc_.undo.revision() when it began (the quick ones land only on that state)
        std::future<bool> done;
        std::shared_ptr<std::atomic<float>> progress;
        std::shared_ptr<std::atomic<bool>> cancel;
        std::shared_ptr<Mesh> result;
        std::shared_ptr<std::string> error, note, lead; // (lead: before the message, e.g. Voxel Remesh's Resolution hint)
        uint32_t part = 0;
        size_t triangles = 0;
        int resolution = 200;
        bool keepMasked = false, keepTexture = true, keepGroups = false;
        bool allowSwap = false; // the person agreed to a remesh past the free memory (MemoryTier::NeedsSwap)
        int restarts = 0;       // quick ones: how often this job started again because the Part changed meanwhile
    };
    std::unique_ptr<VoxelRemeshJob> voxelRemesh_;
    int voxelRemeshRestarts_ = 0; // the restart count the next startVoxelRemesh gives its job (pollVoxelRemesh sets it)
    // Resolution above 512: the estimate under the slider, a one-time confirmation with it
    // (again after going back to 512 or less), and a refusal when it won't fit in the free memory (PanelRetopo.cpp).
    // Customize Shelves, Ctrl+Alt: sliders that can be picked up and dropped on a shelf (PanelRetopo.cpp); compact: the shelf's copy,
    // the slider alone at the width set before. The Guide Strength, Target Quads and Level sliders draw through these.
    bool beginShelfGrab();
    void endShelfGrab(const char* buttonId, const char* item, const char* title);
    void drawGuideStrength(bool compact = false);
    void drawTargetQuads(bool compact = false);
    void drawLevelSlider(bool compact = false); // PanelGeometry.cpp
    void drawVoxelResolution(bool compact = false); // the slider (2/3 of its travel for 32-512) and the estimate line; compact: the shelf's, the slider alone at the width set before
    void drawVoxelHighResConfirm();
    struct VoxelEstimateCache {
        uint32_t part = ~0u;
        uint64_t revision = ~0ull;
        size_t triangles = 0;
        int resolution = 0;
        double area = 0.0;
        VoxelRemeshEstimate estimate;
    } voxelEstimate_;
    const VoxelRemeshEstimate& voxelEstimate(); // for the active Part at voxelResolution_
    bool voxelHighResOk_ = false; // confirmed for this trip above 512
    int voxelResolutionTyped_ = 200; // Ctrl+click on the slider: the number being typed
    // More than is free but within RAM + the most swap: the same dialog says so and asks every time ("Proceed anyway",
    // Cancel is the default; nothing is remembered). Proceed autosaves first, then runs with the usual progress + Cancel.
    struct VoxelHighResConfirm {
        bool open = false;
        RemeshTrigger trigger = RemeshTrigger::Button;
        bool swap = false;
    } voxelHighResConfirm_;
    bool voxelSwapOk_ = false; // Proceed anyway was pressed: the next startVoxelRemesh goes on (once)
    void pollQRemesh();
    struct QRemeshJob {
        std::future<bool> done;
        std::shared_ptr<std::atomic<float>> progress;
        std::shared_ptr<std::atomic<bool>> cancel;
        std::shared_ptr<Mesh> result;
        std::shared_ptr<QRemeshStats> stats;
        std::shared_ptr<std::atomic<int>> passes = std::make_shared<std::atomic<int>>(0); // retries so far (QRemeshOptions::passes)
        std::shared_ptr<std::string> error;
        uint32_t part = 0;  // Part id it remeshes
        size_t triangles = 0;  // the mesh must still have this many triangles when it finishes
        bool keepOriginal = false;
        Args args;             // the equivalent qremesh command, for the console
        std::shared_ptr<std::string> textureNote; // what happened to a painted texture (Keep Texture)
        // Started by the qremesh command (console, script, AI tool): its result goes to commandResult_ (commandRunning).
        bool command = false;
        uint64_t revision = 0; // the Part's history when it began: an edit meanwhile makes the result stale
        std::shared_ptr<QRemeshCommandPlan> plan;
        std::shared_ptr<QRemeshCommandResult> commandOut;
    };
    std::unique_ptr<QRemeshJob> qremesh_;
    CommandResult startQRemeshCommand(const Args& args); // runCommand's qremesh (macros keep the synchronous one)
    void cancelQRemesh();                                // the panel's Cancel, and a command's
    struct RetopoSettings {
        int method = 0; // 0 = QRemesh 2 (QRemeshMethod::V2), 1 = Legacy
        int target = 5000;
        bool targetSet = false; // the 50% / 200% steps start from the Part's polygon count until the Target has been set
        float adaptive = 0.5f;
        bool keepGroups = false, detectEdges = true, useVertexPaint = false, symmetry = true, keepOriginal = false;
        bool keepMasked = false; // Keep Masked (#43): the masked area stays as it is (core/KeepMasked.h)
        bool fuseOverlapping = false; // Fuse Overlapping Pieces (QRemeshOptions::fuseOverlapping)
        bool closeHoles = false;      // Fill Holes First: cap the Part's open holes (core/MeshCheck.h fixHoles) before remeshing
        float projectDist = 0.02f;
        int projectBlur = 0;
        bool projectMean = false, projectGeometry = true, projectVertexPaint = true;
    } retopo_;
    // The last QRemesh's quality report (shown under the QRemesh controls while that Part is active).
    QRemeshStats lastQRemeshStats_;
    uint64_t lastQRemeshPart_ = 0;
    bool haveQRemeshStats_ = false;
    // Why the last Quad Remesh gave nothing (refused, failed): shown in the Remesh panel under the button, where the whole
    // text can be read, until the next remesh or another Part (the status bar cuts a long message short).
    std::string qremeshNote_;
    uint64_t qremeshNotePart_ = 0;
    bool qremeshNoteBad_ = false; // the note is a refusal (error colour); else a remark on a result that was handed over
    size_t qremeshNoteTriangles_ = 0; // ... a remark belongs to that result: gone when the Part's mesh is another (Undo)
    void noteQRemeshResult(const QRemeshStats& stats);
    void drawQRemeshReport();
    // QRemesh Guides (PanelRetopo.cpp, core/QRemeshGuides.h): the "QRemesh Guides" brush draws curves on the
    // surface for QRemesh to follow. It is a mode beside the brushes: picking any brush (or the Gizmo) leaves it.
    void setGuidesMode(bool on, bool fold = false); // fold: the Fold Guides brush (Tool > Cloth), else Quad Remesh Guides
    std::string leaveGuides(); // the Guides brush off, its curve dropped: "Quad Remesh Guides" if it was on, else ""
    void syncGuidesMode();                                    // leaves the mode when another brush was picked
    bool guideMouseDown(float x, float y, SDL_Keymod mod);    // true if it took the click
    void guideDragTo(float x, float y);
    void guideRelease();
    void drawQRemeshGuides();                                 // the curves over the model, and the one being drawn
    void drawQRemeshGuideControls();                          // Remesh > QRemesh > Guides
    int guideAt(float x, float y) const;                      // the guide drawn under the cursor, or -1
    bool guidesMode_ = false;
    bool guidesFold_ = false; // guidesMode_ draws Fold guides (cloth folds form along them)
    // The Face group brush (PanelFaceGroupBrush.cpp, core/FaceGroups.h faceGroupDab): a stroke gives the triangles under
    // the brush a face group. A mode beside the brushes, as Guides: picking any other brush (or the Gizmo) leaves it.
    void setFaceGroupMode(bool on);
    void prepareFaceGroups(); // the mesh's group array and its first full upload, before a stroke needs them
    std::string leaveFaceGroup(); // the mode off: "Face group brush" if it was on, else ""
    void syncFaceGroupMode();     // leaves the mode when another brush was picked
    void beginFaceGroupStroke(float x, float y, const RayHit& hit);
    // A press (or a waiting stroke reaching the model) that is not a mask stroke: with the Face group brush on, Shift picks the
    // group under it and anything else paints one; otherwise a sculpt or paint stroke. One door for the press, the air stroke
    // and the Part click, so none of them sculpts under the Face group brush.
    void beginSurfaceStroke(float x, float y, const RayHit& hit, SDL_Keymod mod);
    void pickFaceGroup(uint32_t group);        // paint with this group from now on (Shift+click, C)
    void pickFaceGroupUnderCursor();
    uint32_t faceGroupShown();                 // the group the next stroke paints with (its colour is the brush card's)
    void drawFaceGroupBrushControls();         // Tool > Face Groups: the brush's swatch, New group, the picked group
    bool faceGroupMode_ = false;
    bool faceGroupNewPerStroke_ = true;        // each stroke starts a new group; off: strokes paint with faceGroupCurrent_
    uint32_t faceGroupCurrent_ = 1;            // the picked group (and the one the last stroke made)
    bool strokeFaceGroup_ = false;             // the current stroke assigns face groups
    uint32_t strokeFaceGroupId_ = 0;           // ... to this group (with Alt: the one it takes back)
    std::array<uint64_t, 4> faceGroupShownKey_{};
    uint32_t faceGroupShown_ = 1;
    // Edges mode (PanelEdges.cpp, core/EdgeSelect.h): clicks on the model select edges of the base level. Picking a
    // brush or the Gizmo leaves it.
    void setEdgesMode(bool on);
    void syncEdgesMode();
    bool edgesMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    uint32_t edgeUnderCursor(float x, float y);           // kNoEdge off the model
    void drawEdgeOverlay();                                // the selected and creased edges, the one under the cursor
    void drawEdgesSection();                               // Geometry > Edges
    bool edgesMode_ = false;
    float edgeAngle_ = 30.0f;
    bool edgeWithin_ = false;
    float edgeCrease_ = 1.0f; // the value Crease sets
    struct EdgeOverlay {
        const void* topo = nullptr;
        uint64_t revision = 0, creaseKey = 0, visibleKey = 0;
        std::vector<uint32_t> edges;  // the selected edges (in Edges mode), then the creased ones
        size_t selectedEdges = 0;     // how many of `edges` are selected ones
        size_t creased = 0;           // creased edges of the Part
        std::vector<float> crease;    // per entry of `edges`
        std::vector<uint8_t> visible; // per entry of `edges`
        uint32_t hovered = ~0u;
    } edgeOverlay_;
    struct GuidesFrom { // the brush picked when the mode started
        BrushType brush = BrushType::Standard;
        int recipe = -1;
        bool paint = false;
    } guidesFrom_, edgesFrom_, polyFrom_, faceGroupFrom_;
    // Polygon mode (PanelPolygon.cpp, core/PolyMode.h, core/PolyOps.h): clicks and box drags on the model select
    // points, edges or faces of the active Part; the Transform gizmo moves the selection; the operations (Tool >
    // Polygon) run on it. Picking a brush or Esc leaves it; the gizmo works inside it.
    void registerPolygonUiActions();
    void setPolyMode(bool on);
    // A selection step the user made: one step of Ctrl+Z, however many commands `step` runs (PolySelHistory).
    void polySelStep(const std::function<void()>& step);
    bool polySelUndo(bool redo); // Ctrl+Z / Ctrl+Y: true when it was a selection step's turn
    void syncPolyMode();                                   // leaves the mode when another brush was picked
    bool polyMouseDown(float x, float y, SDL_Keymod mod);  // true if it took the click (a box drag starts)
    bool polyBackgroundOrbit(float x, float y, bool fromPen); // a press on empty space turned into an orbit (PanelPolygon.cpp)
    void polySelectMouseUp();                              // the box, or the click's element
    // The element of the picked kind under a window point, or false off the model.
    bool polyElementAt(float x, float y, uint32_t& index, RayHit* hit = nullptr);
    void polyRunOp(const std::string& id);                 // poly_op with the panel's slider values
    void drawPolyOverlay();                                // the selection over the model, the hovered element, a preview
    void drawPolygonContents();                            // Tool > Polygon
    bool polyMode_ = false;
    bool polyWireBefore_ = false;                          // the wireframe toggle as it was before the mode turned it on
    PolySelHistory polySelHistory_;
    int polySelDepth_ = 0;
    bool polyOrbitPending_ = false;                        // the press was on empty space: a click deselects, a drag orbits
    int polyPressClicks_ = 1;                              // the click count at the press (a double-click selects a loop / group)
    std::map<std::string, Args> polyOpValues_;             // per op: the panel's parameter values
    struct PolyOverlay {
        const void* topo = nullptr;
        uint64_t revision = 0, visibleKey = 0;
        PolyElement element = PolyElement::Faces;
        std::vector<uint32_t> items;  // the selected elements of the picked kind (faces: one half per polygon), then their mirror partners
        size_t mirrorFrom = 0;        // items[mirrorFrom..] are the mirrored (not selected) ones, drawn dimmer
        uint64_t symKey = 0;          // the symmetry (and the mesh) the partners were found for
        std::vector<uint8_t> visible; // per item: facing the camera
        uint32_t hovered = ~0u;
        size_t drawnFront = 0, drawnHidden = 0; // the selected elements drawn last frame: facing the camera / on the far side (dim)
        // A live preview of an op while its slider moves: the result mesh's selected faces' edges.
        std::string previewOp;
        Args previewArgs;
        std::vector<std::pair<glm::vec3, glm::vec3>> previewEdges;
        bool previewOk = false;
    } polyOverlay_;
    // From Mask preview (PanelFaceGroups.cpp): while a button that groups from the mask is hovered or focused, the faces it
    // would take are tinted and outlined (core/FaceGroups.h trianglesFromMask, the rule the command runs).
    struct FromMaskPreview {
        int hotFrame = -10;       // the ImGui frame a button last asked for it (it is drawn the frame after)
        uint64_t key = ~0ull;     // what `tris` was computed for (revision, mask, mesh size)
        std::vector<uint32_t> tris; // the triangles the command takes (both halves of a quad)
        size_t faces = 0;         // the polygons among them (a quad counts once)
        size_t drawn = 0;         // the polygons drawn last frame (facing the camera, capped on a dense mesh)
    } fromMaskPreview_;
public:
    void previewFromMask() { fromMaskPreview_.hotFrame = ImGui::GetFrameCount(); } // a "From Mask" button is hot this frame
private:
    void drawFromMaskPreview();
    void drawFaceTint(const std::vector<uint32_t>& tris, size_t* drawn); // triangles filled and outlined over the model
    // Hide / Show edge loop (PanelFaceGroups.cpp): the key acts on the edge under the pointer; the button (the pointer is on
    // it, not on the model) arms a pick, so the next click or tap on an edge does it, with the loop tinted under the pointer.
    enum class LoopPick { Off, Hide, Show };
    LoopPick loopPick_ = LoopPick::Off;
    uint32_t loopPreviewEdge_ = ~0u;
    uint64_t loopPreviewKey_ = ~0ull;
    std::vector<uint32_t> loopPreview_; // the triangles a click would take
    void edgeLoopAction(bool show);
    bool loopEdgeAt(float x, float y, bool show, uint32_t& edge); // false off the model
    bool loopPickMouseDown(float x, float y, SDL_Keymod mod);    // true if it took the click
    void drawLoopPickPreview();
    std::vector<glm::vec3> guidePath_; // the curve being drawn (points on the surface)
    float guidePathLast_[2] = {0.0f, 0.0f};
    float curvesStrength_ = 50.0f;     // Guide Strength 0-100 (QRemeshOptions::guideStrength x 100)
    // Which guide points face the camera (drawn solid; the others faint), cached per view and guide set.
    std::vector<std::vector<uint8_t>> guideVisible_;
    uint64_t guideVisibleKey_ = 0;
    // Forge Spheres (PanelForge Spheres.cpp, core/Forge Spheres.h): while a Forge Sphere Part is active, clicks on it draw, move,
    // scale or delete spheres instead of sculpting; each drag is one undo step.
    enum class ForgeSphereMode { Draw, Move, Scale, Pose }; // Pose (Mannequins): a drag turns the joint's branch about its parent
    void registerForgeSphereUiActions();
    void drawForgeSpheresContents();                          // Tool > Forge Spheres
    bool forgesphereMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    void forgesphereDragTo(float x, float y);
    void flushForgeSphereDrag();                                // the pointer's moves since the last frame, as one
    void forgesphereShow(const std::vector<ForgeSphere>& s);    // a drag's armature on screen (in place when it can)
    glm::vec3 forgesphereGrab(float x, float y, const glm::vec3& center) const; // Move: the centre's offset from the press
    void forgesphereRelease();
    void drawForgeSphereOverlay();                            // the hovered sphere's outline
    bool forgesphereActive() const { return !doc_.mesh.forgespheres.empty(); }
    int forgesphereAt(float x, float y, bool* link = nullptr) const; // sphere (or link's child) under the cursor, or -1
    bool forgesphereNearRim(int i, float x, float y) const; // (x, y) on sphere i's rim band (Draw: a drag resizes)
    float worldPerPixel(const glm::vec3& at) const;       // world size of one canvas pixel at `at`'s depth
    ForgeSphereMode forgesphereMode_ = ForgeSphereMode::Draw;
    float forgesphereChildSize_ = 0.5f; // (kForgeSphereChildSizeDefault)  Draw: a new sphere's radius, in its parent's radii
    bool forgespherePlaceChild_ = false; // Draw: the drag moves the new sphere away from its parent (Ctrl does it too)
    bool forgesphereSnap_ = false;      // Move: a moved sphere's centre lands on the sphere under the pointer
    bool forgesphereBranch_ = false;    // Move: what grows from a moved sphere comes along
    int forgesphereHint_ = 0;           // the overlay's hint: what a Draw drag would do (0 none, 1 move, 2 resize, 3 add)
    int forgesphereSelected_ = -1;      // the sphere last clicked or added (Delete Selected, the menu); -1 none
    // The right-click menu on a sphere: armed by a right press on one, opened if it was a click.
    struct ForgeSphereMenu {
        bool armed = false, open = false;
        int sphere = -1;
        bool link = false;
        float x = 0.0f, y = 0.0f;
    } zsMenu_;
    bool forgesphereRightDown(float x, float y); // a right press on a sphere arms the menu
    float zoomDragAmount(float dx, float dy) const; // Drag::Zoom's step (App.cpp)
    void drawForgeSphereMenu();
    bool zsMenuShown_ = false; // the menu was drawn this frame (UI tests)
    // The right-click menu on the View Figure (Head / Skull / Anvil / Model, Hide): armed by a right press on the figure,
    // opened if it was a click (a drag still turns the view).
    struct ViewFigureMenu {
        bool armed = false, open = false;
        float x = 0.0f, y = 0.0f;
    } figMenu_;
    void drawViewFigureMenu();
    void drawViewFigureShowButton(); // after Hide: a labelled "Show View Figure" button for a few seconds
    double figHiddenAt_ = -1.0;
    bool figMenuShown_ = false; // the menu was drawn this frame (UI tests)
    // Delete, Insert (a joint on the link to its parent) or Set as root on sphere `i`, symmetric, one undo step.
    enum class ForgeSphereEdit { Delete, Insert, SetRoot };
    void forgesphereEdit(ForgeSphereEdit edit, int i);
    int forgesphereSelection() const; // Forge SphereSelected_ when it is still a sphere, else -1
    int forgesphereResolution_ = 128;                         // Make Mesh resolution
    // Mannequins (PanelMannequins.cpp, core/Mannequins.h, requested by nana on Discord): ready-made posable Forge Sphere figures,
    // inserted from Library > Tool > Mannequins or F3, posed in Pose mode or from a pose list (starter + saved).
    void registerMannequinUiActions();
    void drawMannequinPoseContents();  // Tool > Forge Spheres > Pose
    void showMannequins();             // the Library at Tool > Mannequins
    bool ensureMannequinFiles();       // the Library's figure files (written on first use); false if they can't be
    std::vector<std::string> savedPoses() const; // pose files in <library>/Poses, by name
    int poseChoice_ = 0;               // the pose list's pick
    char poseName_[64] = "My Pose";    // Save Pose's name
    bool mannequinFilesTried_ = false;
    // Parametric Head (PanelParamHead.cpp, core/GnmHead.h): a realistic head reshaped by sliders until Sculpt It.
    void registerParamHeadUiActions();
    void drawParamHeadContents();                    // Tool > Parametric Head
    void newParamHeadUi(const GnmHeadParams& params); // a new head at `params`, the sliders shown
    GnmHeadParams paramHead_;                        // the sliders
    GnmHeadParams paramHeadApplied_;                 // what Sculpt It last divided (Shape Again)
    bool paramHeadHasApplied_ = false;
    bool paramHeadEyesLinked_ = true;                // Both eyes alike
    int paramHeadPresetsClipped_ = 0;                // Expression names wider than their button (UI test)
    int paramHeadPresetsFrame_ = -100;               // The frame that last drew them
    uint32_t paramHeadSeed_ = 1;                     // Random Face's next seed
    mutable std::vector<std::string> savedPosesCache_; // savedPoses(), listed again once a second at most
    mutable uint64_t savedPosesAt_ = 0;                // SDL_GetTicks() of that listing (0 = list it now)
    struct ForgeSphereDrag {
        ForgeSphereMode op = ForgeSphereMode::Draw; // what this drag does (a Draw click on a link then moves the new joint)
        int sphere = -1;               // the sphere being drawn, moved or scaled
        std::vector<ForgeSphere> start;    // the armature when the drag began
        Mesh before;                   // the Part's mesh then (the undo step's old state)
        glm::vec3 grab{0.0f};          // Move: the centre's offset from the grab plane's hit
        float x = 0.0f, y = 0.0f;      // where the press was
        bool changed = false;
        bool place = false;            // Draw: the new sphere follows the cursor (Drag places child, Ctrl)
        bool pending = false;          // Draw: nothing yet; a click adds a sphere, a drag moves it (body) or resizes it (rim)
        bool rim = false;              // Draw: the press was on the sphere's outer band
        float rimFrom = 0.0f;          // Draw's resize: the press's screen distance from the sphere's centre
        int added = -1;                // Draw: the new sphere's index
        const char* label = "";
        bool pendingMove = false;      // a pointer move waits for the frame (flushForgeSphereDrag)
        float atX = 0.0f, atY = 0.0f;  // ... where the pointer is
        bool keepLength = false;       // Move: Shift held at the last update (its link keeps its length)
        bool twist = false;            // Pose: Shift held at the last update (the drag twists the branch about its link)
    } zsDrag_;
    // Tube (PanelTube.cpp, core/Tube.h): with Draw Tube on, a left-drag anywhere draws a clay tube in the air (on a
    // plane facing the view, or snapped onto surfaces), or in Points style each click adds a point to the curve being
    // built (a polyline); a Tube Part's points are dragged to move them (Ctrl: resize, Alt+click: delete, Shift+click:
    // select several) until Bake. The Transform gizmo moves, turns and scales the selected points (or all of them).
    // Each stroke, click, point drag and gizmo drag is one undo step.
    enum class TubeDepth { Surface, Pivot, Fixed };
    void registerTubeUiActions();
    void drawTubeContents();                                // Tool > Tube
    void drawScatterContents();                             // Tool > Scatter (PanelScatter.cpp)
    void runScatter();                                      // ... with the settings below (a setting changed: redoes the last one)
    void drawTubeShapeControls(float width);                // its Shape group
    void drawKeptCurveControls(float width);                // Edit curve / Back to the tube (core/TubeSource.h)
    void drawKeepCurveCheckbox(const char* id);
    bool keptCurveActive() const;
    using TubePreviewFn = std::function<void(const std::function<void(TubeShape&)>&)>;
    using TubeEndPreviewFn = std::function<std::optional<TubeShape>()>;
    using TubeSliderFn = std::function<void(const char*, float TubeShape::*, float, float, const char*, const char*, const char*, const char*)>;
    void drawTubeSpiral(float full, const TubeShape& shown, bool active, const TubeSliderFn& slider, const TubePreviewFn& preview,
                        const TubeEndPreviewFn& endPreview, const std::function<void()>& strandsRow);
    bool tubeMouseDown(float x, float y, SDL_Keymod mod);   // true if it took the click
    void tubeDragTo(float x, float y);
    void tubeRelease();
    bool tubeKey(SDL_Keycode key, SDL_Keymod mod); // during a stroke or point drag: Esc, Undo, Redo drop it
    void tubeCancel();
    void drawTubeOverlay();                                 // the stroke being drawn, the points, the cursor
    bool tubeActive() const { return !doc_.mesh.tube.empty(); }
    int tubePointAt(float x, float y, int* part = nullptr) const; // control point under the cursor (of `part`), or -1
    int tubeSelection() const;                              // tubeSelected_ when it is still a point, else -1
    glm::vec3 tubeViewDir() const;                          // into the screen
    // Sharp / Smooth: the selected points of the active tube or curve (or `point` alone) become corners, or smooth again.
    // `sharp`: 1 sharp, 0 smooth, -1 toggle (all sharp when any is smooth). One undo step (tube_corner).
    void tubeSetCorner(const std::vector<int>& points, int sharp);
    bool tubeSelectionSharp() const; // every selected inner point is a corner
    // The Bezier handles shown on the selected points of a smooth curve: where each one's end is, and the drag's hit test.
    struct TubeHandle {
        int point;
        int side; // 0 in, 1 out
        glm::vec3 end;
    };
    std::vector<TubeHandle> tubeShownHandles() const;
    // The right-click menu on a point of the active tube: armed by a right press on it, opened if it was a click.
    struct TubeMenu {
        bool armed = false, open = false;
        int point = -1;
        float x = 0.0f, y = 0.0f;
    } tubeMenu_;
    bool tubeRightDown(float x, float y); // a right press on a point of the active tube arms the menu
    void drawTubeMenu();
    bool tubeMenuShown_ = false; // the menu was drawn this frame (UI tests)
    bool tubeGrabsPoints(SDL_Keymod keys) const;            // a press on a dot edits it (Draw Tube on: Shift/Ctrl/Alt)
    // Where a press at x, y draws (the depth rule and Snap to surfaces), and how thick: as a stroke's first sample.
    glm::vec3 tubeDrawPoint(float x, float y, float& radius, glm::vec3& planeNormal);
    bool tubeDragSnap(float x, float y, RayHit& hit);        // another Part's surface under the pointer (Snap to surfaces)
    bool tubePolyClick(float x, float y);                   // Points style: a click adds a point to the curve being built
    void tubeFinishLine(const char* why);                    // ... the next click starts a new curve
    std::vector<int> tubeSelectedPoints() const;            // the selected points of the active Tube Part, sorted (may be empty)
    void tubeToggleSelect(int point);                       // Shift+click: in or out of the selection
    void tubeClearSelection();
    void tubeSetSelection(std::vector<int> points);        // exactly these points of the active Tube Part (empty: none)
    void tubeKeepOnSurface(TubeShape& s, const std::vector<int>& which); // Keep on surface: these points onto the surface
    void tubeSelectInLasso();                              // Ctrl+Shift+drag: the points inside the loop
    void tubeSelectByStep(bool grow);                      // the selection one point wider / narrower along the curve
    void tubeSelectPart(uint32_t id, const char* why);     // Edit curve / Edit source: that Part becomes the active one
    // The Transform gizmo on a Tube or Curve Part edits its points (the selected ones, or all), not the mesh, so the
    // Part stays editable: begin at the press (false: not a Tube Part, or its mesh no longer fits its points), apply the
    // drag's transform (positions about the pivot; scale changes the radii too), end as one undo step.
    bool tubeGizmoBegin();
    void tubeGizmoApply(const MeshTransform& t);
    bool tubeGizmoEnd(const char* label); // true when something changed
    void tubeGizmoCancel();
    bool tubeGizmoPivot(glm::vec3& out) const; // the selection's centre (all points when none is selected)
    bool tubeDraw_ = false;
    bool tubePoints_ = false;      // Draw Tube places points: each click adds one to the curve being built
    bool tubeKeepSnapped_ = false; // curve points stay on the surface of the other Parts as they are moved
    float tubeSetEdit_ = -1.0f;    // the Set radius field while dragged (an exact radius for the selected points), else -1
    float tubeQuadRings_ = 8.0f, tubeQuadSegments_ = 8.0f; // Bake low-poly quads: bands along the curve, quads round it
    float tubeThickEdit_ = -1.0f;  // the Thickness slider while held (a factor on the selected points' radii), else -1
    bool tubeLockView_ = false;    // ... and a drag places the point where it is let go (off: a drag turns the view, a click places)
    uint32_t tubePolyPart_ = 0;    // ... the Part those clicks extend (its id; 0: the next click starts a new one)
    std::vector<int> tubeMultiSel_; // points selected with Shift+click (with tubeSelected_), of the Part tubeSelPart_
    uint32_t tubeSelPart_ = 0;
    struct TubeGizmo {
        bool on = false;
        TubeShape start, preview;
        Mesh before;
        std::vector<int> points; // the points the drag moves
        bool changed = false;
    } tubeGizmo_;
    // Skeleton and Pose (core/Skeleton.h, PanelSkeleton.cpp): a Part imported with a skeleton shows its joints; with Pose
    // joints on, a click picks a joint and the gizmo's rings turn it (its branch follows), X symmetry turning the other
    // side's joint too. Every Part bound to the same skeleton follows; one undo step per drag (one batch).
    void drawSkeletonControls(float half);                  // Parts panel > Skeleton (only for a Part with a skeleton)
    void drawSkeletonOverlay();                             // the joints and bones over the view
    bool skeletonPosing() const;                            // Pose joints is on, the gizmo too, and the skeleton fits
    void setSkeletonPosing(bool on);
    int skeletonJointAt(float x, float y) const;            // the joint under a window point, or -1
    bool skeletonJointScreen(int joint, ImVec2& out) const; // where a joint is drawn (false: off screen)
    bool skeletonGizmoPivot(glm::vec3& out) const;          // the selected joint, where the scene shows it
    bool skeletonGizmoBegin(bool rotate);                   // a press on a gizmo handle while posing (true: taken)
    void skeletonGizmoApply(const MeshTransform& t);
    void skeletonGizmoEnd(const std::string& readout);
    void saveSkeletonPoseDialog();
    void loadSkeletonPoseDialog();
    struct SkeletonUi {
        bool posing = false;      // Pose joints
        bool show = true;         // the joints are drawn while the active Part has a skeleton
        bool bindSymmetry = true; // Symmetry follows the bind pose on a posed rigged Part (this session; off = the world planes)
        int joint = -1;           // the selected joint (of the active Part's skeleton)
        uint32_t part = 0;        // ... whose Part id
        bool dragging = false;
        std::vector<int> parts;   // the Parts a drag poses and their sessions
        std::vector<PoseSession> sessions;
        std::vector<glm::quat> start, live; // the pose at the press and as the drag has it
        int mirror = -1;          // the other side's joint the drag turns too (X symmetry), -1 none
        glm::quat frame{1, 0, 0, 0}, mirrorFrame{1, 0, 0, 0}; // each one's frame (parent * bind) rotation, Part space
        glm::quat turn{1, 0, 0, 0};                         // the drag's turn so far (Part space), for the console
        glm::mat4 place{1.0f};    // the Part's transform at the press
    } skel_;
    std::shared_ptr<const BindMirror> bindMirror_; // doc_.sculptor's (the grid is reused while the rest shape is)
    void refreshBindMirror();
    int tubeReturnPart_ = -1;      // the Part that was active before a press on a tube's point selected its Tube Part
    int forgesphereReturnPart_ = -1; // the Part that was active before New Forge Sphere (a brush or Esc goes back to it)
    // Picking a brush or a tool (Draw / Move / Scale / Rotate), or Esc, leaves Draw Tube and Append > Insert; with a
    // Tube Part active (it can't be sculpted) it goes back to the Part before it. Returns what it left ("" if none).
    std::string leaveDrawModes();
    std::string leaveDrawModesStatus(); // leaveDrawModes() and a status line saying so (unchanged if nothing was on)
    std::array<int, 4> drawModesBrush_{-1, -1, -1, -1}; // brush_, activeBrush, paint, guides as last seen (drawUi)
    TubeDepth tubeDepth_ = TubeDepth::Surface;
    float tubeFixedDepth_ = 0.0f;  // Fixed: distance from the camera (0 = take the pivot's on first use)
    float tubeSizePx_ = 14.0f;     // tube radius on screen at the drawing depth
    float tubePressure_ = 0.7f;    // how much pen pressure thins the tube (0 = none)
    float tubeSmoothing_ = 0.5f;
    bool tubeSnap_ = true;         // points over a surface sit on it (and the plane follows them)
    bool tubeRingMode_ = false;    // a plain drag is a Ring (a line across the model; Shift does it for one drag)
    bool tubeFlatCaps_ = false;
    float tubeSpacing_ = 1.25f;    // drawn strokes' control points, this many radii apart
    TubeShape tubeLook_;           // new tubes' profile, thickness, turn and taper (its points unused)
    bool tubeLookEditing_ = false; // a Shape slider is held: the active Tube Part previews it
    Mesh tubeLookBefore_;          // (its mesh before, put back before the one undo step)
    bool tubeMerge_ = false;       // into the active Part (even edges) instead of a new Tube Part
    bool tubeCurve_ = false;       // each stroke makes a Curve Part (a guide line; Tube from curve makes the tube)
    bool tubeSubtract_ = false;    // each stroke is carved out of the active Part (a boolean subtract) instead
    // Subtract's live preview while a stroke is drawn (PanelTube.cpp): the Part and the stroke so far go to another thread
    // (a run at a time, the next when it is done), and the result is drawn in place of the Part until the pen lifts.
    struct TubeCarvePreview {
        std::shared_ptr<const Mesh> target; // the active Part when the stroke began
        glm::mat4 placement{1.0f};
        std::future<std::pair<uint64_t, std::shared_ptr<Mesh>>> job; // (the stroke's number, its cut)
        std::shared_ptr<Mesh> shown;
        size_t sampled = 0;                 // stroke samples the last run began with
        uint64_t stroke = 0, started = 0;   // counts strokes: a run for an earlier one is dropped (`started`: the run's)
        ~TubeCarvePreview() {
            if (job.valid()) job.wait();
        }
    };
    std::unique_ptr<TubeCarvePreview> tubeCarve_;
    static constexpr uint32_t kTubeCarveKey = 0xFFFFFF01u; // its renderer slot (next to the Boolean preview's)
    float tubeResampleEdit_ = -1.0f; // the Resample slider while held (the point count), else -1
    float tubeStrandsEdit_ = -1.0f; // the Strands slider while held, else -1
    bool tubeSpiralOpen_ = true;    // the Spiral group (Twist, Spin, Spread) is shown
    float tubeSubdivEdit_ = -1.0f;  // the Subdivide slider while held, else -1
    float tubePointSpiralEdit_ = 0.0f; // the value of a point's Twist, Spin or Spread slider while held
    float tubeStarEdit_ = -1.0f;    // the star Points slider while held, else -1
    uint32_t tubeRepeatPart_ = 0;   // Repeat along curve: the Part to repeat (its id; 0 = none picked)
    RepeatSpec tubeRepeatSpec_;     // ... how far apart the copies are, how far each is turned, sized, twisted, leaned to the surface
    uint32_t tubeBridgeCurve_ = 0;  // Bridge curves: the other curve (its Part id; 0 = none picked)
    bool tubeBridgeSurface_ = false;  // ... follow the surface
    float tubeBridgeRows_ = 6.0f, tubeBridgeThickness_ = 0.0f; // ... quads across the strip, thickness as a fraction of its width
    struct BridgeEdit { uint32_t part = 0; float rows = 0.0f, thickness = 0.0f; };
    BridgeEdit tubeBridgeEdit_;      // a bridge strip's sliders while held (one undo step when let go)
    uint32_t curveBrushPart_ = 0;   // Brush along curve: the Curve Part to follow (its id; 0 = the newest curve)
    float curvePushWidth_ = kCurvePushWidth; // Push along curve's own, on the same slider
    float curveBrushWidth_ = 1.0f;  // ... the dab as wide as this many times the curve's thickness
    float curveBrushSpacing_ = 0.0f; // ... dabs this many dab radii apart (below kCurveBrushSpacingMin: the brush's own)
    bool curveBrushFit_ = false;    // ... a whole number of stamps over the curve
    bool curveBrushFollow_ = false, curveBrushInvert_ = false; // ... pressure from the thickness; carve
    void drawCurveBrushControls(float full);
    // Push along curve (core/CurveBrush.h): while the mode is on, a drag on the model moves the surface along the whole
    // curve, live; letting go applies it (curve_push, one undo step).
    bool curvePushMode_ = false, curvePushScreen_ = false;
    float curvePushTaper_ = 0.0f;
    struct CurvePush {
        CurveBrushOptions options;
        CurvePushField field;
        std::vector<glm::vec3> base; // the field's vertices as they were
        glm::vec3 at{0.0f};          // the press on the surface (world)
    } curvePush_;
    int curveBrushPicked() const; // the curve Brush and Push follow (the chosen one, else the newest), or -1
    bool curvePushDown(float x, float y);
    void curvePushDragTo(float x, float y);
    void curvePushRestore();
    // Hide curve after apply: a curve whose stroke is still on the surface isn't drawn in close-ups (thicker than a
    // hairline on screen), where it would cover the stroke; while it is active its dots and line still show.
    bool curveHideAfterApply_ = true;
    bool curveFollowEdits_ = true; // Stroke follows curve: a point let go makes the stroke again (below)
    std::vector<uint32_t> curveStrokeOn_; // curves (ids) whose last stroke is still on the surface (updateCurveHidden)
    uint64_t curveStrokeKey_ = ~0ull;    // ... worked out for this sum of the histories' revisions
    void updateCurveHidden();             // once a frame, outside a threaded stroke
    bool curveHiddenInView(int part) const;
    // A curve's point let go (a drag, the gizmo): its stroke is made again along the new line a moment later, one undo
    // step with the point move (curve_reapply join). A press before then makes it at once, so each release is one step.
    struct CurveReapply {
        uint32_t curve = 0; // the Curve Part (id; 0 = none waiting)
        uint64_t step = 0;  // the point move's undo step (seq): undone or changed again since, nothing is made
        double due = 0.0;   // SDL_GetTicksNS seconds
    } curveReapply_;
    static constexpr double kCurveReapplyDelay = 0.12;
    void curveReapplySoon();   // after a point move's undo step was pushed (the curve Part active)
    void pollCurveReapply();   // once a frame
    void flushCurveReapply();  // now (a press, a release)
    bool tubeBakeUniform_ = false; // Bake re-sweeps with even edges (dynamic topology)
    bool tubeKeepCurve_ = true;    // Bake and Tube from curve leave the curve as a hidden source (core/TubeSource.h)
    // Tool > Scatter (PanelScatter.cpp, core/Scatter.h): the piece (a Part's id, 0 = the built-in shape) and the settings.
    uint32_t scatterPiece_ = 0;
    int scatterShape_ = 0;         // index into the built-in shapes (Pebble first)
    float scatterSize_ = 0.04f;    // a built-in shape's size, a fraction of the surface's
    int scatterCount_ = 200, scatterSeed_ = 1;
    float scatterScaleMin_ = 1.0f, scatterScaleMax_ = 1.0f, scatterTurn_ = 180.0f, scatterTilt_ = 0.0f, scatterOffset_ = 0.0f;
    bool scatterAlign_ = true, scatterFlat_ = false, scatterMasked_ = false, scatterSeparate_ = false;
    bool scatterKeepApart_ = true, scatterTight_ = true;
    float scatterSpacing_ = 0.0f;
    // The last Scatter: the undo revision after it, its surface Part and the Part it made (ids). While it is the last step
    // and its surface is active, a changed setting redoes it (one undo step stays); `ms`: how long it took (a slider held
    // re-runs it as it moves only while that is quick).
    uint64_t scatterRevision_ = 0;
    uint32_t scatterTarget_ = 0, scatterMade_ = 0;
    double scatterMs_ = 0.0;
    std::string scatterResult_; // its result line (or why it was refused), shown under the buttons
    int tubeSelected_ = -1;
    float tubeRadiusEdit_ = -1.0f; // the selected point's Radius slider while it is held
    int tubeRadiusEditPoint_ = -1;
    bool tubeHaveAnchor_ = false;  // the last stroke's end, the next stroke's depth when it starts off the model
    glm::vec3 tubeAnchor_{0.0f};
    struct TubeDrag {
        bool drawing = false;
        glm::vec3 planePoint{0.0f}, planeNormal{0.0f, 0.0f, -1.0f};
        float radius = 0.0f; // world radius at full pressure
        std::vector<TubePoint> samples;
        std::vector<ImVec4> screen; // x, y, radius in pixels (the trail drawn while the pen moves)
        int point = -1;             // editing: the point dragged
        int handle = -1;            // ... or one of its Bezier handles (0 towards the point before, 1 the next; -1: the point)
        bool resize = false;
        bool select = false;        // Shift held: let go without moving toggles the point's selection
        bool placing = false;       // Points style: a click adds a point where the button is let go
        bool lasso = false;         // Ctrl+Shift+drag: a loop that selects the points inside it
        bool ring = false;          // Shift+drag (or Ring on): a line across the model; a plane through it and the view slices the model into a closed curve
        bool pushing = false;       // Push along curve: the drag sets how far
        std::vector<ImVec2> path;   // ... its outline on screen
        TubeShape start, preview; // the curve when the drag began, and now
        Mesh before;
        glm::vec3 grab{0.0f};
        float x = 0.0f, y = 0.0f;
        bool changed = false;
    } tubeDrag_;
    void tubeRingRelease();                                 // a Ring drag let go: the section round the model becomes a curve or tube
    TubeShape tubeStrokeShape(const TubeDrag& d) const;     // the tube a drawn stroke makes (what a release adds)
    void updateTubeCarvePreview();                          // Subtract: the cut so far, worked out on another thread
    Mesh* tubeCarvePreviewMesh();                           // ... its result while it stands in for the active Part, else null
    const BrushRecipe* strokeRecipe() const; // recipe the current stroke sculpts with (none for Smooth / paint only)
    // Bridge bridge and Bridge/STL files (PanelBridge.cpp).
    void drawBridgeMenu();
    void pollBridge();
    void runBridgeCommand(const std::string& name, const Args& args = {});
    static void SDLCALL onBridgeFileChosen(void* userdata, const char* const* files, int filter);
    enum class BridgeFile { Import, Export, ExportStl, Count };
    struct BridgeDialog {
        App* app;
        BridgeFile kind;
    };
    BridgeDialog bridgeDialogs_[int(BridgeFile::Count)];
    std::vector<std::pair<BridgeFile, std::string>> bridgePendingFiles_; // guarded by pendingMutex_
    char bridgeFolder_[512] = "";   // custom Bridge root (empty = the platform default)
    bool bridgeAutoReceive_ = false; // import whenever the other application rewrites the object list
    long long bridgeListTime_ = 0;   // last seen modification time of the object list
    Uint64 bridgeLastPollNs_ = 0;
    bool bridgeInitialised_ = false;
    // Blender bridge (PanelBlender.cpp, io/BlenderBridge.h): the add-on's exchange folder, polled once a second.
    void drawBlenderMenu();
    void pollBlender();
    void receiveFromBlender();
    bool blenderInitialised_ = false;
    bool blenderAutoReceive_ = true;   // load whatever Blender sends while SculptForge runs
    int64_t blenderSeenRevision_ = -1; // revision last loaded (or present at start, which is not loaded)
    Uint64 blenderLastPollNs_ = 0, blenderLastBeatNs_ = 0;
    // File > Watch USD file (PanelUsdWatch.cpp, io/UsdWatch.h): the file's Parts reload when it is saved again.
    void watchUsdFile(const std::string& path);
    void stopUsdWatch();
    void pollUsdWatch();
    void pollBridgeStrips(); // bridge strips follow their curves (PanelTube.cpp)
    void drawBridgeControls(float full); // Tube panel: Bridge two curves (PanelTube.cpp)
    void drawUsdWatchConfirm();
    UsdWatch usdWatch_;
    Uint64 usdWatchPollNs_ = 0;
    // Maya bridge (PanelMaya.cpp, io/MayaBridge.h, #42): off until the user picks an exchange folder
    // (uiPrefs_.mayaFolder); with Get automatically on, that one folder's manifest is checked every 250 ms.
    // Live (uiPrefs_.mayaLive): the Parts a stroke or edit changed go to Maya by themselves once the scene has
    // been still for 300 ms, written on a worker from a copy (PanelMaya.cpp).
    void drawMayaMenu();
    void pollMaya();
    void pollMayaLive(Uint64 now);
    void sendToMaya();
    void receiveFromMaya();
    void chooseMayaFolder();
    void setMayaFolder(const std::string& folder);
    void setMayaLive(bool on);
    void mayaLiveMarkAll(); // every Part as it is now counts as exchanged (Live just turned on, a manual send)
    void finishMayaLiveSend();
    int64_t mayaSeenRevision_ = -1;  // revision last loaded (or present when the folder was chosen / at start)
    long long mayaManifestStamp_ = 0; // its modification time and size then (the cheap check before reading it)
    bool mayaInitialised_ = false;
    Uint64 mayaLastPollNs_ = 0;
    std::string mayaWriter_; // this session's writer id in the manifests it writes (mayaNewWriterId)
    struct MayaLiveSeen {
        uint64_t revision = 0; // the Part's undo revision when last exchanged
        uint64_t hash = 0;     // mayaMeshHash then (0 = not yet hashed)
    };
    std::unordered_map<uint32_t, MayaLiveSeen> mayaLiveSeen_; // by Part id
    MayaLiveDebounce mayaLiveWait_;
    uint64_t mayaLiveKey_ = 0; // every Part's id and undo revision at the last look (a change restarts the wait)
    struct MayaLiveResult {
        bool ok = false;
        std::string message;
        std::vector<uint32_t> ids;     // Parts sent
        std::vector<std::string> names; // their names in Maya
        std::vector<uint64_t> hashes;  // their hashes as sent (all the Parts looked at)
        std::vector<uint32_t> hashedIds;
        std::vector<uint64_t> revisions; // the hashed Parts' undo revisions then
    };
    std::future<MayaLiveResult> mayaLiveJob_;
    int mayaLiveSends_ = 0; // Live sends that wrote something (UI tests: maya_live_sends)
    // 3ds Max bridge (PanelMax.cpp, io/FolderBridge.h, integrations/max): the Maya bridge's folder design without
    // Live and the link: off until the user picks an exchange folder (uiPrefs_.maxFolder); with Get automatically
    // on, that one folder's manifest is checked every 250 ms.
    void drawMaxMenu();
    void pollMax();
    void sendToMax();
    void receiveFromMax();
    void chooseMaxFolder();
    void setMaxFolder(const std::string& folder);
    void noteMaxInboxSeen(); // what is in the inbox now is old news (a folder chosen, Get automatically on, a manual get)
    int64_t maxSeenRevision_ = -1;
    long long maxManifestStamp_ = 0;
    bool maxInitialised_ = false;
    Uint64 maxLastPollNs_ = 0;
    // File > ArtCraft (PanelArtCraft.cpp, ai/ArtCraft.h): models in and out as files in folders the user picks.
    void drawArtCraftMenu();
    void drawArtCraftWindow();
    void openFromArtCraft();
    void sendToArtCraft();
    void chooseArtCraftFolder();
    void chooseArtCraftSendFolder();
    void setArtCraftFolder(const std::string& folder);
    void setArtCraftSendFolder(const std::string& folder);
    void ensureArtCraftPrefs();
    void refreshArtCraft();
    void importFromArtCraft(size_t index, bool replace);
    void artCraftCleanUp();
    bool artcraftPrefsLoaded_ = false;
    bool artcraftWindow_ = false;
    bool artcraftCompact_ = false; // after an open: the window shows only Clean up, out of the model's way
    ai::artcraft::Listing artcraftListing_;
    std::string artcraftError_;
    int artcraftPick_ = -1;
    std::string artcraftImported_;  // the name of what was opened last: the Clean up step shows while it is set
    std::string artcraftProblems_;  // mesh_check's summary of it
    std::string artcraftSent_;      // the last file Send to ArtCraft wrote
    bool artcraftFix_ = true, artcraftCentre_ = true, artcraftScale_ = true, artcraftRemesh_ = true, artcraftQuad_ = false;
    // The Maya Live link (link/MayaLink.h, PanelMaya.cpp): off at every start, never remembered as on; turned on
    // only through its warning dialog, off from the top bar's "Live link on" chip. While Maya is connected, a
    // stroke streams the vertices it moves (at most every 100 ms) and each change goes over the link instead of
    // the folder.
    void drawMayaLinkDialog();
    void startMayaLink();
    void stopMayaLink();
    void pollMayaLink(Uint64 now);
    void sendMayaLinkPart(int part);
    std::string mayaLinkName(int part); // the Part's name in Maya (its Bridge name, made unique and set)
    std::unique_ptr<link::MayaLinkServer> mayaLink_;
    bool mayaLinkAsk_ = false; // the warning dialog is open
    struct MayaLinkSent {
        std::vector<glm::vec3> positions; // what Maya has of the Part
        uint64_t topology = 0;            // a hash of its triangles then (another: a whole mesh goes)
    };
    std::unordered_map<uint32_t, MayaLinkSent> mayaLinkSent_; // by Part id
    Uint64 mayaLinkStreamNs_ = 0;
    Uint64 mayaLinkStreamEveryNs_ = link::kMayaLinkStreamNs; // stretched on big meshes: the diff stays ~4% of the time
    int mayaLinkStreams_ = 0; // mid-stroke Points sent (UI tests: maya_link_streams)

    // Phone link (PanelPhone.cpp, link/PhoneLink.h): File > Capture from phone. The server runs only while the
    // window is open; captures land in <library>/Captures and run the command for their kind; AR models are
    // exported on a worker; face frames drive face_weights.
    void initPhoneActions();
    void drawPhoneWindow();
    // Forge Deck prototype (PanelDeck.cpp): the phone as a control pad. Off at every start; File > Forge Deck turns it
    // on for the session and shows its QR code. A phone message is one allowlisted action (link/DeckCommands.h).
    void initDeckActions();
    void drawExperimentalSection(); // Preferences > Experimental
    void drawDeckWindow();  // the pairing window, and the banner while a phone is driving
    void pollDeck();        // every frame while the link runs: run the phone's actions, publish the state and tiles
    void runDeckAction(const link::DeckAction& action);
    void killDeck();        // the kill switch: Deck off, token changed, link closed
    std::string deckStateJson() const;
    bool showDeck_ = false;           // never saved: off at every app start

    // The 2027 preview (Ui2027.cpp), Preferences > Experimental: the Ember look, the Tool Shelf and the Stroke Dock over the 3D view.
    void setPreview2027(bool on);
    void tickSwitch2027();           // top of a start's first frame: 2027 for everyone, once (the layout is kept first)
    // The first session (a new install's start, or the session that switched somebody): one pop-up at most, everything else waits.
    bool quietStart() const { return quietSwitch_ || (calmStart() && startPickAllowed()); }
    void applyTouchStartState(); // 2027 on a touch screen, first session: Library closed, Tools as its tab, the dock as its one-row bar
    void frameForTouch2027(const AABB& box);
    void noteFramed2027();             // the camera as framed just now
    bool viewUntouched2027() const;    // no zoom, pan or orbit since then (or since a Frame tap)
    glm::vec2 freeCentre2027() const;
    void tickFrame2027();        // touch 2027: the model framed in the free area (first draw, and after the screen turns)
    bool switch2027Allowed() const;  // a real start, or a test that asks (`env SF_SWITCH_2027 1`)
    void keepLook2027Mark();         // after a save: the mark beside ui.json (an older version drops keys it does not know)
    void drawSwitchNote2027(const CanvasRect& canvas);
    void drawBackChip2027(const CanvasRect& canvas);
    float backChipWidth2027() const; // the quiet Back to my layout chip beside History (0: none, a phone has it in More)
    // The preview keeps the layout in use exactly as it was (the layout, the saved layout and when, ImGui's window settings) in
    // ui.preview-before.json and puts all of it back when it goes off ("Back to my layout"); meanwhile Save my layout / Restore my saved
    // layout work on the preview's own slot, so the member's saved layout is never touched.
    bool keepLayoutBeforePreview2027();
    bool restoreLayoutBeforePreview2027();
    void backToMyLayout() { if (uiPrefs_.preview2027) setPreview2027(false); }
    std::string preview2027BeforePath() const { return configDir_.empty() ? std::string() : configDir_ + "ui.preview-before.json"; }
    Json preview2027Before_;           // the same, in memory (the file is for a restart in between)
    bool ownUiOk_ = false;          // this start read its own ui.json (not damaged, not from a newer version)
    bool switch2027Pending_ = false; // a start whose one switch to 2027 is still to be looked at (tickSwitch2027)
    bool switch2027Note_ = false;    // the note after switching somebody who had their own layout: the way back, until closed
    bool quietSwitch_ = false;       // this session switched them: no other pop-up
    std::string pendingIniRestore_;    // ImGui's window settings to load at the top of the next frame (never inside a window being drawn)
    void drawPreview2027();        // the shelf, its flyout and the dock (after the shell, before the edge lines)
    void drawToolShelf2027(const CanvasRect& canvas, float dockTop);
    void drawStrokeDock2027(const CanvasRect& canvas, CanvasRect& dockOut);
    // The calm layout's bar (Ui2027Bar.cpp): one row that never moves, a Brush tray and a More tray above it, one open at a time.
    void drawBar2027(const CanvasRect& canvas, CanvasRect& dockOut);
    void drawBarControl2027(const std::string& id, float height, float width = 0.0f);
    bool holdBarSlot2027(const std::string& id, ImVec2 a, ImVec2 b); // a held finger or pen on a slot (true as it lifts)
    float barSlotsWidth2027(const std::vector<std::string>& slots) const;
    void toggleBarSlot2027(const std::string& id);
    float barReserve2027(const CanvasRect& canvas);     // the first start's room under the bar, held while a stroke is in hand
    std::vector<std::string> barSlots2027() const; // the member's controls, or the defaults that fit this screen
    bool pocketDock2027(const CanvasRect& canvas) const;  // too narrow for the open dock
    bool compactDock2027(const CanvasRect& canvas) const; // touch: the dock as its one-row bar (folded, a tight view, a narrow tablet)
    bool drawDockBrush2027(ImDrawList* dl, int i, BrushType bt, float brushW, float tileH);
    void drawDockLibrary2027(ImDrawList* dl, float libW, float tileH);
    void drawTabletDock2027(const CanvasRect& canvas, float dockBottom, float e, CanvasRect& dockOut); // the open dock on a tablet: two rows
    void pickBrush2027(BrushType type);
    // The calm layout and "more space" (owner 12-20): calm2027() = the preview with its declutter on (duplicates gone: one home for each control);
    // moreSpace2027() = the preview in focus mode (Shift+Tab, View > Hide all panels): the Tool Shelf, rails, View Figure, gizmo and History
    // are away and the dock is one bottom pill (drawStrokePill2027) with a labeled Show panels button.
    bool calm2027() const { return uiPrefs_.preview2027 && uiPrefs_.preview2027Calm; }
    bool moreSpace2027() const { return uiPrefs_.preview2027 && layout_.focusMode; }
    void setCalm2027(bool on);                      // the calm layout on or off: the left rail and the brush row fold or come back
    void drawShelvesTab2027(const CanvasRect& canvas); // a hidden shelf always leaves a labelled "Show panels" tab at the view's edge (owner bug 12-20)
    void showShelvesBack2027();
    void drawStrokePill2027(const CanvasRect& canvas); // the "more space" state of the dock: brush, Add / Sub, Size, Intensity, Falloff, Show panels
    void drawPanelToggles2027();                    // View > Panels: every panel on its own switch
    bool phone2027() const;                         // the preview on a phone (Ui2027Phone.cpp): no shelves, the pill, two sheets
    void drawPhone2027(const CanvasRect& canvas);
    void drawPhoneToolsSheet2027(float inner);
    void drawPhoneMoreSheet2027(float inner, bool falloff);
    void drawFalloffSlider2027(const char* id);     // the Stroke Dock's Falloff slider and its curve (the phone pill draws them too)
    void drawFalloffCurve2027(const char* id, ImVec2 size);
    struct Preview2027 {
        int flyout = -1;                  // the family whose flyout is open, else -1
        bool pressDrag = false;           // the flyout opened on this press: a release over an item picks it
        bool closeOnRelease = false;      // the press was on the tile of the flyout that was already open
        int hoverItem = -1;               // the flyout item under a held drag
        std::array<BrushType, ui2027::kFamilyCount> last{}; // the brush each family last had
        bool lastInit = false;
        std::vector<CanvasRect> itemRects; // the open flyout's items, as last drawn (a held drag hit-tests them)
        bool scrimDown = false;           // a press began on the scrim under an open flyout: it stays until the button is up
        CanvasRect axisRect;              // the view-axis widget (the shelf keeps clear of it)
        CanvasRect shelf, dock, flyoutRect; // as last drawn: the tests and the input check where they are
        CanvasRect rail, sheetRect, back;   // a phone: Undo / Redo / Frame / View and the open sheet; Back to my layout
        int sheet = 0;                      // a phone: 0 none, 1 Tools, 2 More, 3 View
        int shelfColumns = 1;
        std::array<ImVec2, ui2027::kFamilyCount + 2> tileCenter{}; // the shelf's tiles, as last drawn (the tests press and drag from them)
        int dockRows = 1;
        bool dockAutoFold = false;        // the first start's bar/hint leave the shelf no room: the dock shows as its pill until the user opens it
        float dockOpenH = 0.0f;           // the open dock's height at its last open draw (the room check)
        bool shelfFoldedByDock = false;   // the user opened the dock on a tight view and that folded the shelf: hiding the dock unfolds it again
        double curveLastUp = -1e9;        // when the last press on the Falloff curve let go, and where (a double-click is two presses close in time and place)
        ImVec2 curveLastUpPos{0.0f, 0.0f}, curveDownPos{0.0f, 0.0f};
        bool curveResetHeld = false;      // a double-click reset the falloff curve: the press that is still down does not drag it back
        CanvasRect shelvesTabRect;        // the Show panels / Tool tab a hidden shelf leaves (empty when none)
        float shelfTop = 0.0f;            // where the open shelf starts (under the view-axis widget when that is on its side)
        bool glassDrawn = false;          // a glass panel was drawn since the last capture (the blur behind it is only made then)
        float shelfT = 1.0f, dockT = 1.0f; // how open each panel is, 0 = its pill, 1 = open: eased toward the target over ~180 ms (a fold is a short glide, not a pop)
        float pillT = 0.0f;               // the more-space pill's fade (0 = away, 1 = shown)
        bool shelfInit = false, dockInit = false, pillInit = false, pocketInit = false, hintDrawn = false, shelvesTab = false; // the eases start at their target (a saved fold shows no glide at launch)
        float framedDistance = 0.0f;       // the view as it was last framed (a view still there is framed again after a turn)
        glm::vec3 framedTarget{0.0f};
        glm::quat framedTurn{1.0f, 0.0f, 0.0f, 0.0f};
        glm::vec2 centre{0.0f}, viewSize{0.0f}; // last steady frame: the middle of the free area (camera shift), the view's size
        float aspect = 1.0f;                    // and the camera's aspect then
        glm::vec2 offset{0.0f};                 // the view's shift from that middle, as a touched view keeps it
        bool refit = false;                     // the view was untouched when its size changed
        bool framed = false;      // the model was framed in the free area (touch)
        int sheetPortrait = -1;   // how the screen stood when the narrow tablet's More sheet opened
        bool dirInMore = false;   // a phone's one-row pill left Add / Sub to More
        float floorY = 0.0f;      // a phone: the top of the pill and what stands on its line
        int barTray = 0;          // the bar's open tray: 0 none, 1 Brush, 2 More
        bool barKeepOpen = false; // "Keep open": a stroke or a tap outside leaves it
        bool barPhoneMore = false; // a phone: the bar's More asks for the phone's More sheet
        float barTrayH = 0.0f;    // the tray's height as last drawn (it stands on the bar)
        int barTrayShown = 0, barTrayFrames = 0; // the tray (and its height) last asked for, and the frames asked for it to settle
        int barTrayAsked = 0;                    // ... in all (tests: a tray left open stops asking)
        float barRoom = 0.0f;     // the width the bar has for slots with Size and Intensity at their smallest
        bool barFull = false;     // a star was refused: the More tray says why
        int barHidden = 0;        // slots this screen has no room for (a narrower screen than the one they were added on)
        std::string barMenuSlot;  // the slot whose menu is open (right-click, or a held finger or pen)
        std::string holdSlot;     // the slot a finger or the pen is resting on
        bool holdArmed = false;   // long enough: its menu opens as it lifts
        float holdFocal = 0.0f, holdDetail = 0.0f; // the sliders' values before that press (a hold changes nothing)
        std::string barDrag;      // the slot being dragged along the bar to a new place
        float barReserve = 0.0f;  // barReserve2027: the room kept under the bar
        int barHold = 0;          // and the frame it is held to
        bool barShortSize = false, barShortStrength = false; // the bar's sliders are too narrow for their words
        int captionsCut = 0;      // rail captions cut short in the last frame (they shrink first)
        ImVec4 barMenu{0, 0, 0, 0}; // the slot menu on screen: x, y, w, h
        float barMenuX = 0.0f;    // where it was asked for
        int oldLookFrames = 0;    // frames of this start drawn in the old look
        int barBubbles = 0;       // frames the value stood above a finger dragging Size or Intensity
        std::vector<BrushType> barRecent; // brushes used this session, newest first
        int reframeIn = 0;        // frames until the view is set after its size changed
    } p27_;
    GlassBackdrop glassBackdrop_;         // the 2027 preview's blur behind its glass (render/GlassBackdrop.h)
    bool glassBlurReady_ = false;         // the last capture worked: the panels show it
    void captureGlassBackdrop(int fbW, int fbH); // after the view is drawn, before the interface is (a no-op unless glass was drawn this frame)
    GLuint glassBlurTexture();            // the blurred frame for a glass panel, or 0 (solid panels, no blur yet, or not supported here)
    bool deckApplied_ = false;        // what the link was last told
    uint64_t deckRev_ = 0;
    std::string deckLastState_;
    std::string deckQrText_;
    link::QrCode deckQr_;
    std::vector<int> deckImagesSent_; // BrushType indexes whose tile image the phone has
    double deckLastImageTry_ = -1e9;
    std::future<std::pair<bool, std::string>> deckLinkJob_; // the pairing link being made (ok, url or error)
    std::string deckLinkError_;
    double deckLinkMade_ = -1e9;
    void pollPhone(); // every frame: events, face frames, AR re-exports
    void setPhoneLinkOpen(bool open);
    void handlePhoneCapture(const link::PhoneEvent& e);
    void startPhoneArExport();
    void drawFacePreview(ImVec2 size);
    bool phoneBusy() const; // an AR export is running (UI tests' wait_idle)
    std::unique_ptr<link::PhoneLink> phone_;
    bool showPhone_ = false;
    std::string phoneError_;          // why the link couldn't start
    std::string phoneQrText_;         // what phoneQr_ encodes
    link::QrCode phoneQr_;
    int phoneAddress_ = 0;            // which local address the QR code uses
    bool phoneAutoGenerate_ = true;   // a photo starts Image to 3D at once
    bool phoneLiveAr_ = true;         // re-export after edits while the phone views the model
    bool phoneMirror_ = false;        // swap left and right face shapes
    struct PhoneArJob {
        bool ok = false;
        ArExportResult result;
        std::string error;
    };
    std::future<PhoneArJob> phoneArJob_;
    bool phoneArScene_ = false;       // the last request: whole scene, size
    float phoneArSizeCm_ = 20.0f;
    bool phoneArRequested_ = false;   // the phone asked at least once this session
    uint64_t phoneArSignature_ = 0;   // the scene state the last export was made from
    double phoneArStartedAt_ = -1e9;
    link::FaceFrame phoneFace_;       // the newest face frame (preview)
    uint64_t phoneFaceSerial_ = 0;
    bool phoneFaceCommandMissing_ = false; // face_weights isn't registered (the facs feature isn't merged)
    std::vector<std::string> phoneCaptures_; // folders received this session, newest last
    // Projects, unsaved-changes safety, recent files and autosave (PanelProject.cpp).
    bool interactive() const; // false for --render, --record and demos: never prompt
    bool projectTest_ = false; // a UI test runs the app's own background, tick or quit path (UiTest.cpp app_tick and others)
    void initProject();       // end of init(): recent files, autosave restore offer
    void finishProject();     // clean exit: marks the session closed normally
    void tickProject(float dt);
    void pollInstanceRequest(float dt); // a second launch asked this copy to come to the front (PanelProject.cpp)
    void saveProjectAs(bool forceDialog); // Ctrl+S (dialog only when needed) / Ctrl+Shift+S
    void saveProjectTo(const std::string& path);
    void saveVisiblePartsAs(); // File > Save Visible Parts As...: a copy with only the visible Parts
    void storeProjectSettings(); // camera, render, brush and symmetry -> doc_.projectSettings
    void applyProjectSettings(); // and back, after opening a project
    void afterCommand(const std::string& name, const Args& args, const CommandResult& r);
    // Runs `action` now, or after the Save / Don't Save / Cancel prompt if there are unsaved changes.
    void confirmDiscard(std::function<void()> action);
    void requestQuit();
    void openPathConfirmed(const std::string& path); // prompts first if the file replaces the scene
    void drawProjectPopups();
    // The Save name sheet (PanelProject.cpp): Save As and every export on a phone or iPad, where no system picker asks the name
    // (dialogs::SaveNameRequest). One at a time; Cancel or Back answers it as cancelled (a modal: a tap outside does nothing).
    static void askSaveName(void* app, const dialogs::SaveNameRequest& request);
    void drawSaveNameSheet();
    void answerSaveNameSheet(bool save);
    std::optional<dialogs::SaveNameRequest> saveName_;
    char saveNameBuf_[160] = {};
    bool saveNameOpen_ = false; // (the popup is to open next frame)
    std::string saveNameChecked_; // the file name last looked for in the folder, and whether it was there
    bool saveNameTaken_ = false;
    void drawFileMenuProjectItems();
    void rememberRecent(const std::string& path);
    void saveProjectPrefs();
    InstallerChoice applyInstallerChoices(); // bin/installer.json: the installer's two boxes (PanelProject.cpp)
    std::string prefDir_;
    std::vector<std::string> recentFiles_;
    std::function<void()> discardAction_;
    bool openUnsavedPopup_ = false;
    bool continueAfterSave_ = false; // run discardAction_ once the Save As dialog saved
    bool offerRestore_ = false;
    bool restoreQuietly_ = false; // the iPad: the autosave was written on the way to the background, restore it without asking
    void restoreAutosave();
    // The Welcome back card's autosave (app/RecoveryFiles.h): unanswered until restored or declined, across quits too.
    bool recoveryUnanswered_ = false;
    std::string recoveryFile_; // the offered file ("": this start offered none)
    std::string recoveryPath() const;
    void findRecovery();       // initProject's crash check of the settings folder
    std::string recoveryName_; // the scene came from a recovery copy, open as untitled: the name Save suggests
    // The "Welcome back" card after a crash (PanelRecovery.cpp): what was saved, Restore my work / Start fresh, the log, Details.
    struct RecoveryCard {
        std::string name;       // the project the autosave holds ("": untitled)
        int64_t savedAt = 0;    // when it was saved (epoch seconds)
        unsigned thumb = 0;     // GL texture of its picture (0: none)
        bool details = false;   // the Details block is open
        float buttonH = 0.0f;   // the height of the two big buttons (UI tests: >= 44 on a finger screen)
        bool test = false;      // a UI test's made-up card (UiTest.cpp recovery_card)
        double openedAt = 0.0;  // ImGui time, for the fade-in
        double copiedAt = -1e9; // ImGui time of Copy log, for its "Copied" word
        crashlog::PreviousSession previous; // what the last log says
    } recovery_;
    bool recoveryOpenRequested_ = false; // the card opens in the next draw (ImGui::OpenPopup needs a frame)
    bool renderViewThumbnail(Image& out); // a 256 px picture of the current view (a project's thumbnail, the recovery card's test)
    bool recoveryKept_ = false; // Start fresh: the old autosave stays until the next save or a normal quit
    // A members-only store build whose gate is closed after a crash: the card stands in front of the gate screen, "Later"
    // takes Start fresh's place, and the autosave is neither deleted nor written over until the gate opens.
    bool recoveryHeld_ = false;   // this start found an earlier session's autosave to give back
    unsigned recoveryPopupId_ = 0; // the card's pop-up (ImGuiID), to see whether it is still open
    bool recoveryCardUp_ = false; // the card is on screen: the gate screen waits behind it
    bool recoveryLater_ = false;  // "Later": the card comes back when the gate opens, or from the gate screen's button
    bool autosaveHeld() const { return recoveryHeld_ && storeGateBlocking(); }
    bool recoveryCardShowing() const; // open, or opening this frame
    // The Save name sheet, up or opening. While the gate is closed only its own Save As and Export get one (askSaveName).
    bool saveSheetShowing() const;
    // A pop-up the gate screen stands aside for: opening its modal would close it (PanelStoreMembership.cpp).
    bool gatePopupShowing() const { return recoveryCardShowing() || saveSheetShowing(); }
    unsigned saveNamePopupId_ = 0;  // the sheet's pop-up (ImGuiID)
    bool gateAsking_ = false;       // the gate's own file button is running its action
    void openRecoveryCard(const std::string& autosave);
    void closeRecoveryCard();
    void drawRecoveryCard(const ImVec2& center);
    void dropKeptAutosave();
    void showRecoveryCardForTest();
    std::string autosaveProjectName() const;
    void markBackgroundSaved(); // the iPad, Android: the marker file BackgroundRestore.h reads
    float instancePollTimer_ = 0.0f;
    bool instanceLockWaiting_ = false; // started without the one-copy lock (an update's restart): no prefs or autosave written until it is taken
    std::string instanceQueuedOpen_;   // a file opened by another launch while the lock was missing: opened once it is taken (PanelProject.cpp)
    double instanceLockSince_ = 0.0;   // (SDL ticks, seconds) when the wait began
    bool showWhatsNew_ = false; // the first start after an update shows What's New (after the membership card)
    // Update check (PanelProject.cpp): website/latest.json at most once a day, on a worker thread; a banner when a
    // newer version is out. Off with Preferences > Updates, SF_NO_UPDATE_CHECK, or -DSCULPTFORGE_UPDATE_CHECK=OFF
    // (package managers); SF_UPDATE_FEED points it at another URL or a local file (UI tests).
    struct UpdateJob {
        std::atomic<bool> done{false};
        bool manual = false;
        bool ok = false;
        UpdateInfo info;
        std::string error;
        std::string memberError;   // the member check's problem (the public check may still have worked)
        bool memberSignedOut = false; // the sign-in ran out or was revoked: signed out
        bool featuredTried = false, featuredOk = false; // the featured creator feed (PanelFeatured.cpp)
        std::vector<FeaturedItem> featured;
    };
    // The welcome window's featured creator card (PanelFeatured.cpp, core/Featured.h): the kept featured.json and
    // thumbnails, refreshed by the daily update check; one entry a start; the x hides a video for good.
    static bool readFeedText(const std::string& from, std::string& body, std::string& error);
    static void fetchFeatured(UpdateJob& job, const std::string& source, const std::string& fallback, const std::string& dir);
    void applyFeaturedJob(const UpdateJob& job);
    void loadFeaturedCache();
    void pickFeaturedCard();
    const FeaturedItem* featuredCard() const; // what is shown, nullptr when nothing is
    void watchFeatured();
    void hideFeatured();
    unsigned featuredTexture(const FeaturedItem& it);
    void drawFeaturedCard();
    std::vector<FeaturedItem> featured_;
    int featuredShown_ = -1;
    std::vector<std::string> featuredHidden_; // links of the videos the x hid
    uint64_t featuredLaunch_ = 0;             // starts so far: each start shows the next entry
    unsigned featuredTex_ = 0;
    std::string featuredTexFor_;
    int featuredWatchRequests_ = 0;           // UI tests: Watch clicks (never opens a browser there)
    void startUpdateCheck(bool manual);
    void pollUpdateCheck();
    static const char* appPrerelease();     // "beta.1" in a beta build, else ""
    static std::string appFullVersion();    // "0.11.0-beta.1": what the update check compares
    static std::string appVersionLabel();   // "0.11.0 Beta 1": About and the update check
    static ShownVersion appShownVersion();  // "0.11.0" + "beta.1" / "dev 1a2b3c4": window title and top bar
    void drawUpdateBanner();
    void drawSoloChip(); // "Solo: <Part>  [Exit Solo]" over the canvas top centre while Solo is on (PanelProject.cpp)
    void drawUpdatesSection(); // Preferences > Updates
    bool checkUpdates_ = true;
    int64_t updateCheckedAt_ = 0;   // unix time of the last automatic check
    int64_t installerStamp_ = 0;    // the installer run whose update-check choice was applied (bin/installer.json, core/UpdateCheck.h)
    std::string updateSkipped_;     // "Skip this version"
    UpdateChannel updateChannel_ = appPrerelease()[0] ? UpdateChannel::Preview : UpdateChannel::Stable; // a beta stays on betas
    std::shared_ptr<UpdateJob> updateJob_;
    ai::HttpWorkers httpWorkers_; // every thread that waits on the network: cancelled and joined by shutdown()
    size_t networkWorkersLeft_ = 0;
    std::optional<UpdateInfo> updateAvailable_; // shown as the banner until dismissed
    std::string updateStatus_;                  // the last check's result, for Preferences > Updates
    // One-click update (PanelUpdate.cpp, core/SelfUpdate.h): the banner's Update button downloads and verifies the
    // release on a worker thread, then installs it on Restart now (watching the new version start, rolling back
    // when it doesn't) or when the app quits (Later). Package-managed installs get their command instead.
    enum class SelfUpdateStage { Idle, Downloading, Ready, Restarting, Failed };
    void initSelfUpdate();  // initProject: a just-installed version counts its start (and rolls back a broken one)
    void endOldAppImage();  // Linux AppImage: the version that restarted into this one quits (0.11.10 and earlier stayed)
    void tickSelfUpdate();  // each frame: confirms this version is up, watches a restart
    bool drawSelfUpdate(const UpdateInfo& u, bool& close); // the banner's Update row; true: it replaces the usual buttons
    bool selfUpdateOffered(const UpdateInfo& u);
    void startSelfUpdate(const UpdateInfo& u);
    void restartIntoUpdate();
    bool installSelfUpdate(bool relaunch, std::string& error);
    void finishSelfUpdate(); // at quit: installs an update left for Later
    std::string updateNotePath() const { return prefDir_.empty() ? std::string() : prefDir_ + "update_pending.json"; }
    const update::Install& updateInstall();
    update::Install updateInstall_;
    bool updateInstallKnown_ = false;
    SelfUpdateStage selfUpdateStage_ = SelfUpdateStage::Idle;
    std::shared_ptr<update::Download> selfUpdate_;
    std::string selfUpdateVersion_, selfUpdateError_;
    bool installAtQuit_ = false;
    double confirmStartAt_ = 0.0; // > 0: this version was just installed; confirmed once it has run this long
    std::shared_ptr<ai::ChildProcess> restartChild_;
    double restartDeadline_ = 0.0;
    // Member builds (PanelUpdate.cpp, core/MemberBuilds.h): GitHub sign-in (device flow) in Preferences > Updates;
    // the update check then also lists the member repository's releases. The token is in the OS keychain only.
    struct MemberAuth; // the tokens, shared with worker threads
    struct MemberSignIn;
    void drawMemberBuildsSection(); // Preferences > Updates
    void drawMemberSignInSteps();   // a sign-in in progress: the code, Copy, the page, Cancel (also the membership card)
    // (Worker threads.) Adds the newest member build to the job's answer when it is newer; a usable access token
    // (from the keychain, refreshed when it has run out; false and `signedOut` when the sign-in is gone).
    static void checkMemberBuilds(MemberAuth& auth, UpdateJob& job);
    static bool memberAccessToken(MemberAuth& auth, std::string& token, std::string& error, bool& signedOut);
    // The one member sign-in (GitHub device flow; Preferences > Updates and the membership card's "I'm already a
    // member" both use it): `onDone(member)` runs on the main thread when it ends: true = signed in with an account
    // that can see member builds (memberBuilds_ is then true); false = not a member, declined, failed or cancelled.
    void startMemberSignIn(std::function<void(bool member)> onDone = {});
    void finishMemberSignInForTest(member::SignInResult result); // UI tests' member_sign_in: the running sign-in ends (GitHub never reached)
    void memberSignOut();
    std::shared_ptr<MemberAuth> memberAuth_;
    std::shared_ptr<MemberSignIn> memberSignIn_;
    std::function<void(bool member)> memberSignInDone_;
    bool memberBuilds_ = false;  // signed in (and the token is in the keychain); saved in the preferences
    std::string memberLogin_;    // the GitHub login shown ("Signed in as ..."); saved; not a secret
    bool memberSessionOnly_ = false; // signed in, but no keychain kept it: not saved, gone at quit
    std::string memberStatus_;
    bool memberInvitesLink_ = false; // the last sign-in found no access or a pending invitation: offer the invitations page
    int autosaveMinutes_ = 5; // 0 = off
    float autosaveTimer_ = 0.0f;
    static constexpr float kAutosaveLate = 10.0f; // s it may wait for strokes on their way
    float autosaveLate_ = 0.0f;                   // tests: how late the latest of them was, and whether strokes were on their way at one
    bool autosaveAmid_ = false;
    uint64_t autosaveRevision_ = ~uint64_t(0);
    bool autosaveWritten_ = false;
    std::string windowTitle_;
    std::string statusWholeFor_; // a status_ whose message is kept whole in the SculptForge status bar (chips give way)
    bool statusCut_ = false; // the status message was elided to fit beside the menus and chips (UI tests: status_cut)
    int statusChips_ = 0, statusMemChips_ = 0; // chips drawn in the status bar / the memory ones among them (UI tests: status_chips, status_mem_chips)
    float statusModulesX_ = 0.0f; // where the status bar's chips start, as drawn, plus the memory chips' width (UI tests: status_modules_x)
    float infoFontPx_ = 0.0f; // the title strip's info readout font size as drawn (UI tests: info_font_px)
    std::vector<std::pair<float, float>> barSpans_; // the top bar's widgets, x from-to, last frame (UI tests: no overlaps)
    std::vector<std::pair<float, float>> timelineSpans_; // the timeline header's pieces, x from-to (UI tests: no overlaps)
    // Parts (PanelParts.cpp): the panel, and Alt+click in the viewport to select one.
    void drawPartPopups();
    // Index of the nearest visible Part under the cursor (-1: none); builds stale BVHs on the way.
    int pickPart(float x, float y, RayHit* hit = nullptr);
    int pickPartNear(float x, float y, RayHit* hit = nullptr); // ... and a Part a few points off the pointer
    // The camera's pick (orbit pivot, centre on the pointer): the surface the view DRAWS under the pointer. The Boolean's
    // cutters it leaves out never count, and where the Preview result stands in for its Parts the result's surface does (the
    // floor of a cut, not the base it was cut from). The Part index (the result: its base), -1 for the background.
    int pickShown(float x, float y, RayHit* hit = nullptr);
    void partClickMove(float x, float y); // Alt press on another Part: dragging turns it into a stroke
    void partClickRelease();              // ... and releasing without dragging selects it
    int partClickTarget_ = -1;
    bool partClickFrame_ = false; // Shift+Alt+click: frame the Part as well
    int mouseClicks_ = 1; // SDL's click count of the press being handled (3 = a triple-click, #43)
    bool spaceHeld_ = false; // Space is down with Preferences > Input > Hold Space to move the camera on (#43)
    float partClickX_ = 0.0f, partClickY_ = 0.0f;
    Uint64 partClickNs_ = 0; // when the Alt press on another Part began (a long pen press isn't a click)
    void partSelected(const char* how);
    void sculptPartUnderCursor(); // Alt+Q: the Part under the pointer becomes the active one
    // A background job's result (Auto UV, Voxel Remesh, QRemesh, Unwrap) goes onto the Part it ran on, and the
    // active Part stays the one the user is on (Discord: "the active Part switches by itself" when a job finished
    // after picking another Part). JobPart makes the job's Part active for the result; its destructor goes back
    // and the status bar says where the result went. Results wait while a stroke is on (jobWaitsForStroke).
    struct JobPart {
        JobPart(App& app, int index);
        ~JobPart();
        JobPart(const JobPart&) = delete;
        JobPart& operator=(const JobPart&) = delete;
        App& app;
        uint32_t back = 0;
        bool switched = false;
    };
    bool jobWaitsForStroke();
    Uint64 clickClockNs() const; // the status bar names the new active Part and how it was chosen
    uint32_t renamingPart_ = 0; // Part id being renamed inline (0: none)
    uint32_t renamingFolder_ = 0; // Part folder id being renamed inline (0: none; #96)
    uint32_t listedActivePart_ = 0; // the list scrolls (the least) to the active Part when it changes from outside the list
    float partsScrollY_ = 0.0f;     // the Parts list's scroll, as drawn (--ui-test parts_scroll_y)
    // Part thumbnails (#43): rendered from each Part's GPU buffers while the Parts panel shows, one per frame
    // at most, a change once it has settled (PartThumbnails.h); GL textures by Part id.
    PartThumbnailSchedule partThumbSchedule_;
    std::unordered_map<uint32_t, unsigned> partThumbs_;
    bool partPanelShown_ = false; // drawn this frame
    // The scene's Boolean (core/PartBoolean.h), shown in the view in place of its Parts while two or more take part
    // (app/BooleanPreview.cpp): worked out on another thread whenever they change, live while they're sculpted or
    // moved when that is quick, else on release.
    std::unique_ptr<struct BooleanPreviewState> boolPreview_;
    bool booleanPreview_ = true;         // Parts > Boolean > Preview
    bool booleanGhost_ = true;           // Parts > Boolean > See-through cutter: the picked cutter drawn see-through over the result
    BooleanSceneOptions booleanOptions_; // Make Boolean Mesh's options
    void updateBooleanPreview();         // syncScene, before the upload: takes a finished run, starts the next
    bool booleanPreviewDrawn(uint32_t partId) const; // Part `partId` is drawn as part of the shown result
    // The cutter picked to work on while the result is shown (Subtract or Intersect, not glass itself): drawn see-through
    // over it, so the cut shows under it as it moves (-1: none, or See-through cutter is off).
    int booleanGhostPart();
    static constexpr float kBooleanGhostOpacity = 0.45f; // (under half its own shading: the cut reads through it, its outline still shows)
    // The Boolean's cutter Parts (Part indices) the view leaves out: not drawn, not in the orbit or Frame bounds. All of
    // them while Preview is on and the active Part is not one of them (the base, or any other Part, is being worked on:
    // only the result, or the base as it is, shows); none while a cutter is active or Preview is off (BooleanPreview.cpp).
    std::vector<int> hiddenCutters() const;
    Mesh* booleanPreviewMesh();          // the result to draw (null: none, or the Parts are shown as they are)
    void drawBooleanSection();           // the Parts panel's Boolean row (PanelParts.cpp)
    void drawBooleanBlendSlider();       // the active Part's Boolean blend, under the Boolean row (PanelParts.cpp)
    void drawCutterSection();            // the cutter presets under the Boolean row (PanelParts.cpp, core/CutterPresets.h)
    struct {
        uint64_t key = 0; // what the range was worked out from (the shown Parts' histories, sizes and places)
        float max = 1.0f;
    } blendRange_;        // the Blend slider's range (bounds of every shown Part: not every frame)
    // Make Boolean Mesh with a blend runs on a worker (a blend on two 1M-triangle Parts takes half a minute): the row shows
    // its progress and a Cancel, and a cancel (or a change of the Parts meanwhile) leaves the Parts as they are. A sharp
    // Boolean stays the synchronous command. Like uv_auto, the command returns at once and its result comes later
    // (commandRunning / takeCommandResult).
    struct BooleanMakeJob {
        std::future<bool> done;
        std::shared_ptr<std::atomic<float>> progress;
        std::shared_ptr<std::atomic<bool>> cancel;
        std::shared_ptr<Mesh> result;
        std::shared_ptr<BooleanInfo> info;
        std::shared_ptr<std::string> error;
        std::vector<uint32_t> ids; // the Parts it combines (list order) ...
        uint64_t signature = 0;    // ... and what their shapes, places and Booleans were when it began
        std::chrono::steady_clock::time_point start;
    };
    std::unique_ptr<BooleanMakeJob> booleanMake_;
    bool booleanMakeBlends() const; // does Make Boolean Mesh blend now (a shown Part above the base has a blend)?
    uint64_t booleanSourcesSignature() const;
    CommandResult startMakeBooleanCommand(const Args& args);
    void cancelMakeBoolean();
    void pollMakeBoolean();
    Args booleanArgs() const;            // booleanOptions_ as make_boolean_mesh's arguments
    void updatePartThumbnails();  // after syncScene, GL current
    void clearPartThumbnails();
    bool focusRename_ = false;
    char renameBuffer_[128] = "";
    // Not-undoable Part commands wait for a confirmation popup.
    struct PartConfirm {
        std::string title, message, button, command;
        std::string keep; // set: the safe choice's label, shown first and taken by Enter and Esc (Keep posing)
    };
    void askPartConfirm(PartConfirm c); // asks, unless Preferences or "until I quit" turned this one off (PanelParts.cpp)
    std::set<std::string> confirmSessionOff_; // commands whose confirmation is off until the app quits (not saved)
    bool partConfirmSession_ = false;         // the popup's "Don't ask again until I quit" tick
    void askCancelPose(); // Cancel Pose: asks first when the Pose Mesh has moves (PanelParts.cpp)
    PartConfirm partConfirm_;
    bool openPartConfirm_ = false;
    // Split by face groups needs more than one group; counted only when the active mesh changes.
    uint64_t splitGroupsKey_ = ~uint64_t(0);
    uint64_t splitGroupsKeyNow() const; // (the key of the active mesh's face groups as they are: PanelParts.cpp)
    uint64_t groupsScanned_ = 0;        // face groups read to answer 'more than one group?' since the start (--ui-test groups_scanned)
    bool splitGroupsPossible_ = false;
    bool splitKeepOriginal_ = false; // Split Hidden / Masked / Unmasked copy instead of move (keep=true)
    // Primitive settings (core/PrimitiveKit.h): the sliders edit this copy of the active primitive's spec, taken again
    // whenever the Part or its settings change (the key), and applied with part_primitive when a slider is let go.
    PrimitiveSpec primEdit_;
    int poseTriangles_ = 300000; // Pose all Parts: the Pose Mesh's triangle count (PanelParts.cpp)
    uint64_t primEditKey_ = ~uint64_t(0);
    void drawPrimitiveSection();
    // Array (core/PartArray.h): the sliders edit this copy of the active Part's array. While one is held the Part shows
    // it as it moves (arrayLive_, outside undo); let go, part_array records it as one step from arrayBefore_.
    ArraySpec arrayEdit_, arrayBefore_;
    bool arrayLive_ = false;
    void drawArraySection(); // the Parts panel's Array rows (PanelParts.cpp)
    Args arrayArgs(const ArraySpec& s) const; // as part_array's arguments
    // Community brushes window (PanelBrushGallery.cpp): browse, search and install shared brushes.
    void drawBrushGallery(); // also finishes background downloads while the window is closed
    void refreshBrushGallery();
    void pollBrushGallery();
    bool galleryBusy() const; // UI tests: wait_idle
    static void destroyBrushGallery(struct BrushGalleryState* state);
    bool showBrushGallery_ = false;
    std::unique_ptr<struct BrushGalleryState, void (*)(struct BrushGalleryState*)> gallery_{nullptr, &destroyBrushGallery};

    // ---- Shell (A): layout, shelves, palettes, trays, theme ----
    float topInset() const;  // window px kept clear at the top (camera notch)
    // Window px the system covers (camera cut-out, bars, gesture area; SDL's safe area). UI tests: `safe_area` sets them.
    struct SafeInsets {
        float l = 0.0f, t = 0.0f, r = 0.0f, b = 0.0f;
    };
    SafeInsets safeInsets() const;
    CanvasRect safeRect() const; // the window inside those insets
    bool safeInsetsTest_ = false;
    SafeInsets safeInsetsTestValue_;
    SafeInsets gestureInsets() const;      // Android's gesture margins (Back swipes from the left and right edges; Shell.cpp)
    SafeInsets gestureInsetsTestValue_;    // UI tests: `safe_area L T R B GL GR`
    // Android's Back (SDLK_AC_BACK): closes the topmost card or window and answers true; false: nothing open, the system's
    // Back (leave the app) goes on. androidBackWanted() is the same question, for SDL's trap-the-button hint.
    bool androidBack();
    bool androidBackWanted() const;
    ImVec4 welcomeCloseRect_{}, welcomeXRect_{}; // the welcome's Close button and title-bar X as last drawn (UI tests)
    float welcomeScrollY_ = 0.0f, welcomeScrollMax_ = 0.0f, welcomeBodyH_ = 0.0f; // its scrolling part on a phone (PanelSupport.cpp)
    bool hideBrushCursor_ = false; // demos: camera moves while the cursor is off screen
    float fpsShown_ = -1.0f; // title-strip frame rate, refreshed twice a second
    double fpsShownAt_ = 0.0;
    // Title-strip memory (sfmonitor's request): sampled once a second, cheap (statm, meminfo, one GL query).
    struct MemoryShown {
        size_t appBytes = 0, freeBytes = 0, totalBytes = 0; // this process's resident RAM; the system's free and total
        uint64_t gpuTotalMB = 0, gpuFreeMB = 0;             // the graphics card, all programs; 0 = it doesn't say
        double at = -1.0;
    } memShown_;
    void sampleMemoryShown();
public:
    // The part of the window the 3D view uses (logical px); the whole window while the UI is hidden. With the view
    // split (SplitView.cpp): the pointer's pane, which every ray, pick, orbit and frame goes by; wholeCanvasRect()
    // is both panes, for what sits on the canvas as a whole (the timeline strip, banners, panel positions).
    CanvasRect canvasRect() const;
    CanvasRect wholeCanvasRect() const;
    // Split view (SplitView.cpp): a second live view of the scene beside or below the first (#171).
    bool splitOn() const { return uiPrefs_.splitView != 0; }
    CanvasRect splitPaneRect(int pane) const;      // the pane's rect (the whole canvas when not split)
    int splitPaneAt(float x, float y) const;        // the pane under a window point, -1 beside the canvas
    void splitActivate(int pane);                   // the pointer moved into that pane: it is camera_'s now
    void splitToPointer(float x, float y);
    void splitSetMode(int mode);                    // 0 off, 1 beside, 2 below
    void splitSetLens(int pane, int lens);          // 0 free, 1 front, 2 right, 3 top (UiPrefs::splitLens)
    void splitSwap();                               // the two panes trade views
    void splitSync();                               // once a frame before drawing: fixed lenses hold, aspects follow the panes
    float splitSecondaryResolution() const;         // the other pane's resolution scale this frame (lighter while a stroke runs)
    void drawSplitViewUi();                         // the divider (drag it) and each pane's direction chip
    void drawSplitViewSection();                    // the View palette's rows (Palettes.cpp calls it)
    void registerSplitViewActions();                // view.split and friends (Input.cpp calls it)
    void drawSceneViews(int fbW, int fbH, int samples); // the frame's 3D view(s): every pane, the pointer's last (App.cpp's loop)
    void drawSceneCapture(int w, int h);                // the same into a capture target (UI test shots, recordings)
    // The part of the canvas no band covers (the open Library, the Sculpt Timeline strip), as fractions of the
    // canvas from its top left (x0, y0, x1, y1): what framing fits the model into.
    glm::vec4 freeCanvasArea() const;
    // A model added from a file is always seen (PanelImportFit.cpp): the ways in a person uses call this, not part_append.
    struct ImportFit {
        std::vector<uint32_t> added, hidden; // Part ids: what came in, what stepped aside
        std::string name;
        float newSide = 0.0f, oldSide = 0.0f, oldMaxX = 0.0f;
        glm::vec3 oldCentre{0.0f};
        bool sphere = false, offer = false; // the start sphere stepped aside; Scale to fit is on offer
    };
    ImportFit importFit_;
    struct ImportView { // the view follows undo / redo of such an import: never left inside a sphere that came back
        std::vector<uint32_t> added;
        Camera before;
        uint64_t batch = 0, scaled = 0; // the undo steps of the import, and of its Scale to fit
        bool solo = false; // the view was framed on the new Part alone
    };
    std::vector<ImportView> importViews_; // oldest first
    std::vector<std::pair<uint32_t, bool>> importAway_; // Parts an import put away, and whether each was hidden last frame
    // Around undo / redo: importStep() names the batch about to move, followImportUndo() moves the view if it was an import's.
    uint64_t importStep(bool redo) const;
    void followImportUndo(bool redo, uint64_t step);
    AABB partsBounds(const std::vector<uint32_t>& ids) const;
    uint32_t startSphereId_ = 0;       // the sphere new_sphere made, and its history then: untouched while both hold
    uint64_t startSphereRevision_ = 0;
    bool startSphereUntouched() const;
    void appendModelFile(const std::string& path, Args args = {});
    void showImportHidden();
    void scaleImportToFit();
    void drawImportFit(const CanvasRect& canvas);
    void frameView(const AABB& box, bool tight = false); // camera_.frame into freeCanvasArea()
    // F: the sphere round what is shown (hidden Parts and hidden triangles left out: Solo, Isolate, hide by mask or lasso) of
    // Part `part`, or of the whole scene with part < 0, fitted into freeCanvasArea() with a 7% border (tight: half of it).
    void frameShown(int part = -1, bool tight = false);
    void forEachShownPoint(int part, const std::function<void(const glm::vec3&)>& fn) const;
    bool frameSilhouette(int part = -1); // the second F: the shown geometry's projected outline fills the free area
    ShellGeometry shellGeometry() const; // every shell region for the current window (console rect, trays...)
    // Preferences > Interface > Look: applies uiPrefs_.look (colours, style, fonts, the viewport background).
    void applyLook();
    void drawLookSection(); // Preferences > Interface > Look (Config.cpp)
    void draw2027Options();        // under the Classic / 2027 choice: the way back and what 2027 can show (Ui2027.cpp)
    void drawCustomColours(); // its Custom colours: three pickers and the WCAG AA check (Config.cpp)
    void drawLookPicker();  // the first-run welcome's three look cards (PanelSupport.cpp)
    ImFont* smallFont() const { return fontSmall_; } // 12 px captions (shelf labels, tiles)
    ImFont* boldFont() const { return fontBold_; }   // SemiBold 15 (help titles)

private:
    UiLayout layout_ = standardLayout();
    // Benches (Benches.h, PanelBenches.cpp): the layout of each stage of a job; layout_ is the active Bench's, kept in
    // benches_ when another one is picked and written to ui.json with it.
    BenchState benches_ = defaultBenches();
    bool benchBeginner_ = false;  // a new install: Sculpt starts with its short Tool list
    bool benchTouch_ = false;     // the strip at finger size off a phone or tablet (bench touch=true, for tests)
    std::string benchMenu_;       // the Bench whose tab's right-click menu is open
    std::string benchRename_;     // the Bench being renamed in that menu
public:
    const std::string& activeBench() const { return benches_.active; }
    void switchBench(std::string id);                       // keeps the active one's layout, then shows `id`'s
    void keepCalmShelves(UiLayout& next) const;             // calm 2027: a Bench change keeps the folded rail and brush row
    void resetBench(std::string id);                        // back to the built-in arrangement (a user Bench: to Sculpt's)
    // A user Bench, a copy of `copyOf` (default the active one); everyTool: its trays show every Tool section.
    std::string newBench(const std::string& copyOf = "", bool everyTool = false);
    // Right-click a Tool section's header in a tray: leave it out of this Bench's trays (the menus and F3 keep it).
    std::vector<std::string> benchSectionOrder() const;
    void hideBenchSection(const std::string& id);
    void showAllBenchSections();
    // 2027 pins: a Bench's right panel shows its pinned Tool sections (layout_.toolSections, in that order); All tools has the rest.
    void pinBenchSection(const std::string& id);            // to the end of this Bench's list (an empty list is already everything)
    void moveBenchSection(const std::string& id, int delta);// one place up (-1) or down (+1) among the pinned ones
    void moveBenchSectionTo(const std::string& id, int to); // to place `to` (a grip drag)
    bool benchSectionPinned(const std::string& id) const;
    bool deleteBench(std::string id);                       // a user Bench only; the active one goes back to Sculpt
    bool exportBench(const std::string& id, const std::string& path, std::string& err);
    bool importBench(const std::string& path, std::string& err); // a new user Bench from a .sfbench file, made active
    std::string benchShownName(const Bench& b) const;       // translated for a built-in
    bool benchTabsShown() const { return uiPrefs_.benchTabs && !hideUi_; }
    // The strip's height, logical px: 0 hidden; taller where fingers tap (Android and iPad: 48 dp targets).
    float benchBarHeight() const;
    // Phones and short windows (under 760 x 560 logical px, SculptForge layout): no strip; one "[icon] Sculpt v" chip in the
    // menu bar opens the list (a phone held sideways kept a sliver of canvas under a strip, artist-qa 12-06).
    bool benchChipMode() const;
    // The 2027 calm layout keeps the Benches in the menu row, after the menus (Shell.cpp drawBenchStrip2027): the active Bench an Ember
    // pill with its name, the others icons, + new; a narrow bar or More space folds it to the one pill + list. Never a tab strip under the bar.
    bool bench2027Base() const { return uiPrefs_.preview2027 && uiPrefs_.preview2027Calm && sculptForgeLayout() && !cleanView_ && !hideUi_; }
    int benchStripForm() const { return benchStripForm_; } // 0 none, 1 the pill, 2 the full row (drawn last frame)
private:
    int benchStripForm_ = 0;
    float benchStripCellW_ = 0.0f, benchStripH_ = 0.0f; // (UI tests: the touch targets)
    std::string benchDrag_;                                 // a user Bench being dragged along the strip
    int benchDragTo_ = -1;
    float drawBenchStrip2027(float x, float y, float h, bool full);
    void reorderBench(const std::string& id, int toIndex);  // a user Bench to a place among the user's (the built-ins stay first, in order)
    Bench* findBench(const std::string& id);
    Json benchesJsonNow() const;                            // benches_ with the active one's layout as it is now
    void readBenches(const Json& j, bool own, bool hadLayout);
    void registerBenchActions();
    void drawBenchBar(const CanvasRect& r);
    float drawBenchChip(float x, float y, float h);         // the chip in the menu bar; returns its right edge
    void benchListPopup(ImVec2 at);                         // the chip's list of Benches, in the current window
    void benchMenuPopup(const std::string& open);           // a Bench's menu (rename, duplicate, reset, share), in the current window
    void drawBenchHint();                                   // one line under the tabs until the first switch (hint "benches")
    // The first-moves hint (Config.cpp): how to turn, zoom and move the view and undo, in the words of the input in use (mouse by key
    // style, fingers), along the bottom of the 3D view until the person has turned AND zoomed once; then it hides itself for good.
    void drawFirstMovesHint();
    int navLearned_ = 0; // bit 0: the view was turned by hand, bit 1: zoomed by hand (the first-moves hint is done when both)
    // The calm first start (PanelStartBar.cpp): a new install opens straight on the lit scene with the brush ready; no welcome, no
    // card in front of it. One small bar asks once whether the person is new to sculpting or has sculpted before; the machine note and
    // the membership card wait until the first moves are learned (startSettling). Never in tests, demos or benchmarks unless a
    // test says `env SF_FIRST_MOVES 1`.
    bool calmFirstStart_ = false;  // this run is a new install's first (initProject)
    bool startKeysOffer_ = false;  // the bar's second step: "I've sculpted before" asked, the keys to offer are on screen
    bool startBarShown_ = false;   // the bar drew this frame (Esc answers it)
    bool calmStartAllowed() const; // a real first start, or a test that asked for it
    bool calmStart() const;        // this run is a new install's first start (calmFirstStart_, or a test that asked)
    bool calmSceneDone_ = false;   // the lit scene and the Clay brush were applied
    double startBarShownAt_ = -1.0; // when the bar first drew (it folds itself away, as New, after a long while unanswered)
    // The interface choice before the question (PanelStartPick.cpp, StartPick.h): Classic or the 2027 preview, each with a capture.
    bool startPickAllowed() const; // a real first start, or a test that asked (`env SF_START_PICK 1`)
    bool startPickWanted() const;  // due and nothing in the way
    bool startPickPending() const; // allowed and not answered: the bar and the hint wait
    bool startPickShown_ = false;  // the card drew this frame
    double startPickShownAt_ = -1.0;
    int startPickFrames_ = 0;      // frames it has been drawn to be seen (0: not on screen yet; 0 again when it goes)
    bool startPickStale_ = false;  // a press that began before it was on screen
    int startPickAsked_ = 0;       // the frames it asked for to get there (tests: an idle app draws no others)
    void drawStartPick();
    void answerStartPick();        // Esc, the close, a long wait: keeps the highlighted look
public:
    void setStartLook(int look);   // 0 Classic, 1 2027 preview: kept in ui.json, applied now (the card, Preferences > Interface)
private:
    bool startBarWanted() const;   // the question or the keys offer is due and nothing in the way
    bool startSettling() const;    // the first session is still being set up: the bar or the first-moves hint is up
    void drawStartBar();
    void answerStartBar(int experience);              // 0 New (also Esc, the close, a long wait), 1 experienced: offers the keys
    bool startBarEvent(const SDL_Event& e);           // Esc answers the bar as New (the key still does its own job)
    void applyCalmScene();                             // the lit starting scene: three soft lights, the Clay brush (a new install only)
    bool benchSectionHidden(const char* id) const;          // a Tool section the active Bench leaves out of the trays
    bool drawingTray_ = false;                              // drawTray is drawing palette bodies (the Bench's section filter applies)
    mutable int benchHidden_ = 0;                           // Tool sections the filter left out while drawing the tray
    mutable std::vector<std::string> toolSectionsSeen_;     // every Tool section a tray has drawn (or left out) this session
    struct ToolSection { const char* id; const char* title; std::function<void()> draw; };
    void runToolSections(std::vector<ToolSection>& secs);   // draws the Tool sections in the Bench's order, remembers their ids and titles
    void drawAllTools2027();                                 // the "All tools - N more" row, its search box and list (the right panel's foot)
    std::vector<std::pair<std::string, std::string>> toolSecTable_; // every Tool section (id, English title) as of the last draw
    std::map<std::string, std::vector<std::string>> toolLabels_;    // control names seen per section (the All tools search)
    std::vector<std::string> tempShown_;                    // sections shown for now from All tools (not pinned, not saved)
    std::string toolSearch_;                                // the All tools search text
    bool allToolsOpen_ = false;
    std::vector<std::string> toolRows_;    // the All tools list as last drawn (section ids, best match first)
    std::vector<std::pair<std::string, bool>> starredHere_; // starred since the list opened: id, pinned before (its header keeps that until it closes)
    bool toolSearchFocus_ = false;
    std::string gripId_;                                    // a section header being dragged by its grip
    float gripX0_ = 0.0f, gripX1_ = 0.0f;                    // the panel width the drop line spans
    std::vector<std::pair<std::string, std::pair<float, float>>> headerRects_; // this frame's pinned headers (id, top, bottom)
    std::string sectionHint_;                               // dimmed-never-hidden: why the next section header can't do anything yet
    friend bool drawShelfTile(App&, const Action&, ImVec2);
    friend const struct PaletteDef* palettes(int&);
    // Shell.cpp: title strip, palette bar, shelves, trays, dividers, drop-downs, customize drag and drop.
    void registerShellActions();
    void drawShell();
    void drawTitleStrip(const ShellGeometry& g);
    void drawPaletteBar(const ShellGeometry& g);
    // The SculptForge layout (Preferences > Interface > Look): the status bar with the task menus, and a task menu's
    // drop-down (its palettes as sections). Old palette ids keep working: a palette opens in its menu.
    void drawStatusBar(const ShellGeometry& g);
    std::string navHoldLabel() const; // "HOLD TO PAN" while a navigation hold key is down, else empty (status bars)
    void drawTaskMenu();
    void drawLookChrome();    // a look's gaps, tile borders and effects (Shell.cpp)
    ShellMetrics shellMetrics() const;
    bool sculptForgeLayout() const { return uiPrefs_.shellLayout == 1; }
    bool renderBridgeSetUp() const; // a render helper is chosen (PanelRenderBridge.cpp)
    void setShellLayout(int layout); // swaps the shelves to that layout's standard ones
    bool lookDirty_ = false;   // uiPrefs_.look or the layout changed: applied at the start of the next shell
    CanvasRect focusRect_;     // the tile under the pointer (tiled looks highlight its border)
    float menuX_ = 0.0f;       // where the open task menu drops from
    ImVec4 menuRect_{};        // the open task menu's rect last frame, and how often it changed while open (UI tests)
    int menuRectChanges_ = 0;
    std::map<std::string, std::string> menuSection_; // each task menu's last section (palette id)
    void drawShelf(int shelf, const CanvasRect& rect);
    float railCellW_ = 0.0f;     // the view rail lying in the panel header: one button's width (0: a column)
    float column2027W_ = 0.0f;   // the 2027 Tools column's width while it stands at the canvas' left (the corner gizmo keeps clear)
    void drawEdges();                      // every panel's edge line: click to open or close, drag to resize (Shell.cpp)
    EdgeMetrics edgeMetrics() const;       // what computeEdges needs from the window and the input
    float edgeSize(int id) const;          // the size a drag on that edge works in (logical px)
    void setEdgeOpen(int id, bool open);   // opens or folds the panel an edge stands for
    void edgeDragTo(int id, float raw, bool release);
    void setFocusMode(bool on);            // Shift+Tab / View > Hide all panels: every shelf, tray and edge out of sight, menu bar stays
    void setShelfHidden(int shelf, bool hidden); // one shelf on its own (shelvesHidden bit), any combination
    void drawShelfItem(int shelf, int index, const std::string& item, bool vertical);
    bool shelfItemShown(int shelf, const std::string& item) const;
    void drawTray(bool right, const CanvasRect& rect);
    void drawDivider(bool right, const CanvasRect& rect);
    void drawPaletteDropdown();
    bool paletteHeader(const char* id, bool inTray, bool right); // false: collapsed
    void drawPaletteBody(const std::string& id);
    void movePaletteToTray(const std::string& id, bool right);
    void leaveTray(const std::string& id); // a palette taken out of its tray by one click: an Undo note puts it back where it was (Shell.cpp)
    void setTrayOpen(bool right, bool open);
    bool trayShown(bool right) const;
    bool touchShelfDefaultsPending_ = false; // a new touch install: the first frame folds a phone's shelves (applyTouchLayoutDefaults)
    void applyTouchLayoutDefaults(); // a new install on a finger screen: the right tray starts folded away (Config.cpp)
    bool openTrayHolding(const std::string& id); // a palette of the folded right tray was asked for: open the tray
    void removePaletteFromTrays(const std::string& id);
    // In a tray that is drawn: below 1280 px the right tray isn't, and its palettes open as drop-downs instead.
    bool paletteInShownTray(const std::string& id) const;
    bool showInTray(const std::string& id);
    // Panels in windows of their own, for a second monitor (PanelWindows.cpp, docs/design/detach-panels.md):
    // "palette.<id>", "guide" or "controls". Each has an SDL window and its own ImGui context sharing the fonts,
    // the GL context and the renderer; with no window system to make one (offscreen tests) a palette floats inside
    // the main window instead (window null).
    struct PanelWindow {
        std::string id;
        SDL_Window* window = nullptr;
        SDL_WindowID windowId = 0;
        ImGuiContext* ctx = nullptr;
        bool shown = false;
        int cursor = 0; // its ImGui's mouse cursor after its last frame
        int frames = 0; // drawn so far
        PanelPen pen;   // the pen in this window (UiLayout.h): ImGui's mouse stays on it
    };
    std::vector<PanelWindow> panelWindows_;
    std::vector<PanelPlacement> panelPlacements_; // where each panel window was (panels.json)
    std::string pendingDetach_;  // asked for during a stroke or a drag: made once it ends
    double panelsSaveAt_ = 0.0;   // a move or resize to write to panels.json, once it settles
    double panelsDrawnAt_ = 0.0;
    double panelsActiveUntil_ = 0.0; // hover input in a panel: it keeps redrawing (tooltips) this long
    bool panelsDirty_ = false;       // a panel needs a frame (hover in it), the main window doesn't
    bool benchPanels_ = false;       // SF_BENCH_PANELS: panel windows offscreen too (bench.sh A/B)
    PanelWindow* panelHost_ = nullptr; // drawing inside this panel window's ImGui context now
    enum class PanelEvent { None, PanelOnly, Main }; // not a panel's / redraw the panel only / the main window too
    PanelEvent panelWindowEvent(const SDL_Event& e);
    PanelWindow* findPanel(std::string_view id);
    bool panelDetached(std::string_view id) const;
    bool panelWindowsAvailable() const;
    std::string panelTitle(const std::string& id) const;
    // restoring: at start-up, shown without taking the focus; the User Guide and Controls stay closed until opened
    void detachPanel(const std::string& id, bool restoring = false);
    void dockPanel(const std::string& id);
    void resetPanels();
    void drawPanelWindows(bool force);  // after a main frame (force: also while a drag runs)
    void drawPanelWindow(PanelWindow& p);
    void drawFloatingPanels();          // the in-window fallback, from drawUi
    void restorePanelWindows();         // at start-up, from panels.json
    void savePanelWindows();
    void closePanelWindows();           // at quit (the placements are kept)
    void notePanelPlacement(const PanelWindow& p);
    // In a panel window: the next ImGui::Begin fills it under its header (the User Guide's and Controls' own windows).
    void fillPanelHost(ImGuiWindowFlags& flags);
    void registerPanelActions();
    void finishShelfDrag();
    // Add to a shelf (the right-click / long-press menu, an Alt+drop): where it shows at once, flashing; a folded shelf opens. at < 0: the
    // shelf's own visible place (the top row: after its mode and tools, never behind its Options button). The status line says where it is.
    void addToShelf(int shelf, const std::string& item, int at = -1);
    int shelfVisibleInsert(int shelf) const;
    void settleShelfFlash(int shelf, int how, const ImRect& rect); // drawShelf: 1 drawn, 2 behind a fold button, 3 not drawn
    std::string myPanelSection_;      // while drawMyPanelScope runs: the section whose body subpalette() lets through
    bool myPanelPaletteLevel_ = false; // ... or (myPanelSection_ = a palette id) the palette's own controls, no section
    struct PinnedControlPlace {       // where one control sits in its scope's body, measured (PanelMyPanel.cpp drawPinnedControl)
        bool known = false;
        bool missing = false;             // measured, not there: its palette hides it in this state (a shelf then hides it too)
        double measured = 0.0;            // when (ImGui time): a shelf looks for a missing control again now and then
        float x = 0, y = 0, w = 0, h = 0; // from the body's origin, logical px as laid out at the host's width
        float lineX = 0;                  // where its line starts: a control mid-row is drawn from there, not mid-panel
    };
    std::unordered_map<std::string, PinnedControlPlace> pinnedControls_; // by host and entry (pinnedPlaceKey)
    static std::string pinnedPlaceKey(int host, const std::string& entry) { return std::to_string(host) + '|' + entry; }
    bool myPanelFloating_ = false;    // the floating My Panel is open (ui.my_panel)
    bool myPanelPlace_ = false;       // ... and wants placing at the cursor this frame
    std::vector<std::string> myPanelFolded_; // sections folded in My Panel (session only)
    std::unordered_map<std::string, std::string> myPanelTitles_; // section id -> its title as the palette gives it (English)
    bool myPanelProbe_ = false;       // drawMyPanelSection only learns the title
    bool pinAuditOpenAll_ = false;    // UI tests (audit_pins): every section of a palette draws open
    struct MyPanelDrag {
        bool active = false, accepted = false, fromPanel = false;
        std::string entry;
        ImVec2 last{-1.0e9f, -1.0e9f}; // the pointer, in the main window, the last frame it was a real place (it "leaves" at the release)
    } myPanelDrag_;
    // A drop on My Panel's own window (another ImGui context): where, in that window, and what; its next frame takes it.
    struct MyPanelWindowDrop {
        bool pending = false;
        ImVec2 at{0, 0};
        std::string entry;
        double since = 0.0;
    } myPanelWindowDrop_;
    // The popup mode (Settings > the key opens it as a popup): at the cursor like the Space menu; a tap leaves it open until a
    // click on a button, outside it, Esc or the key again; a held key closes it when let go (unless the pointer is on it).
    struct MyPanelPopup {
        bool active = false;      // the floating My Panel is the popup kind
        ImVec2 at{0, 0};
        double openedAt = 0.0;
        bool keyHeld = false, untilLeave = false;
        SDL_Keycode key = SDLK_UNKNOWN;
        int openedFrame = -1;
    } myPanelPopup_;
    bool myPanelSettingsOpen_ = false; // its Settings row is unfolded (session only)
    bool myPanelClicked_ = false;      // a button in My Panel was pressed this frame (the popup closes on it)
    int myPanelCols_ = 4;              // the free grid's columns as last drawn (a drop from outside places by it)
    int myPanelMenus_ = 0;             // "Remove from My Panel" menus drawn last frame (UI test: one, not one per entry)
    int myPanelMenusFrame_ = -1;
    int myPanelFitFrames_ = 0;         // frames the floating window still sizes itself to what it holds (no saved size)
    size_t myPanelFitKey_ = 0;         // what it held when it last fitted: a change fits it again (until the member sizes it)
    ImVec2 myPanelFitSize_{0, 0};      // the size that fit gave
    float myPanelFitContentH_ = -1.0f; // the content's height when it last fitted: a section folded or a control that came fits it again
    bool myPanelDrawPopup_ = false;    // drawPalette_MyPanel runs for the popup (no hint text, no title)
    void myPanelKeyUp(SDL_Keycode key); // a held My Panel key let go (popup mode)
    void drawMyPanelSettings();
    void noteLayoutChanged();
    void applyPreset(int preset);
    void updateCameraAspect(); // camera_.aspect from the canvas
    // Ray through window point (x, y) of the canvas, and the canvas height for screen-size conversions.
    void canvasRay(float x, float y, glm::vec3& origin, glm::vec3& dir) const;
    // The view from inside the active Part (a moved linked copy, #94): camera_ with that Part's transform undone,
    // so rays, brush sizes and projections line up with its mesh (and symmetry is about its own axes). The same
    // as camera_ for a Part that isn't moved. partRay / partProject: canvasRay / gizmoProject in that space.
    Camera partCamera() const { return camera_.inSpaceOf(doc_.activePartInfo().transform); }
    void partRay(float x, float y, glm::vec3& origin, glm::vec3& dir) const;
    float canvasHeight() const { return canvasRect().h; }
    Renderer::Viewport canvasViewport(int fbWidth, int fbHeight) const; // the canvas (the pointer's pane) in framebuffer pixels
    Renderer::Viewport canvasViewportOf(const CanvasRect& c, int fbWidth, int fbHeight) const;
    void drawCanvasFrame();
    // Right-shelf Move/Zoom/Rotate; width 0: the standard 44 px (times the UI scale).
    bool canvasNavButton(const char* id, const char* icon, const char* label, int mode, float width = 0.0f,
                         float height = 0.0f); // (a short height: the icon alone, no caption)
    void drawBrushTile(const char* id, ImVec2 size);
    void drawStrokeTile(const char* id, ImVec2 size);
    void drawDynamicTile(const char* id, ImVec2 size); // dynamic topology on / off, lit while on (the 2027 bar)
    void drawStrokeIcon(ImDrawList* dl, ImVec2 a, ImVec2 b, StrokeType type); // the shelf tile's picture
    void drawAlphaTile(const char* id, ImVec2 size);
    void drawMaterialTile(const char* id, ImVec2 size);
    void drawColorWidget(float width, float fit = 1.0f);
    // Palettes.cpp: every palette body, also used by the trays and drop-downs.
    bool subpalette(const char* id, const char* title); // Tool sub-palette header; true while open
    void drawPalette_Alpha();
    void drawPalette_Brush();
    void drawPalette_Color();
    void drawPalette_Draw();
    void drawPalette_Edit();
    void drawPalette_File();
    void drawPalette_Generate();
    void drawPalette_Help();
    void drawPalette_Material();
    void drawPalette_Preferences();
    void drawPalette_Render();
    void drawSeeThroughSlider(const char* id, bool alwaysShown = false, float width = -1.0f); // X-Ray's strength (PanelParts.cpp), shared by the Parts panel, the Render palette and the Quick Menu (grey while X-Ray is off)
    void drawPalette_Script();
    void drawPalette_Splats();
    void drawPalette_Stroke();
    void drawPalette_Tool();
    void drawPalette_Transform();
    // My Panel (PanelMyPanel.cpp): buttons and whole sections dragged in from any palette, in a tray or a drop-down
    // like the others, or floating at the cursor on a key (ui.my_panel).
    void drawPalette_MyPanel();
    void drawMyPanelSection(const std::string& sectionId); // one palette section's body, without its header
    void drawMyPanelScope(const std::string& scope);       // ... or (a palette id) the palette's controls outside sections
    // One control entry, live, in My Panel (host ui::HostMyPanel) or on a shelf (host = the shelf, 0-3): its scope's body cropped
    // to that control. layoutWidth: the width the body is laid out at; fit: the item is only as wide as the control (a horizontal
    // shelf), else layoutWidth wide; rowH: the item's least height (the control is centred in it). false when it is not an
    // entry this build knows. A control its palette hides now: in My Panel (and in Customize Shelves) its dim name, on a shelf
    // otherwise nothing (shelfItemShown then skips it).
    bool drawPinnedControl(const std::string& entry, const MyPanelEntry& e, int host, float layoutWidth, bool fit, float rowH, ImRect& rect,
                           bool& remove);
    // The shelf item for an Alt-dragged My Panel entry ("action:<id>": the id, a shelf button; "control:...": as it is), or
    // empty when this build has no such action or palette (a section is My Panel's alone).
    std::string shelfItemForEntry(const std::string& entry) const;
    void drawMyPanelFloating();
    void registerMyPanelActions();
    void finishMyPanelDrag();
    bool droppedOnMyPanelWindow(ImVec2* local = nullptr); // the pointer is over My Panel's own window as a drag ends
    bool myPanelAdd(const std::string& entry, int at, const MyPanelCell* cell = nullptr); // false when it is not an entry
    void drawRadialSymmetryControls(); // Transform > Symmetry: radial symmetry's toggle, count and axis (Palettes.cpp)
    void drawAlphaSection();
    void drawLayersContents();
    // Paint Layers sub-palette (PanelPaintLayers.cpp).
    void drawPaintLayersContents();
    void drawActiveLayerBlendOpacity();  // the active layer's blend mode + opacity (shared with the Color palette's list)
    void drawColorLayersCompact();       // Color palette > Layers: the same stack as a compact list
    int listedColorLayer_ = -2;          // the compact list's active row last scrolled into view
    int renamingPaintLayer_ = -2; // layer being renamed inline (-2 = none)
    bool focusPaintRename_ = false;
    char paintRenameBuffer_[64] = "";
    int listedPaintLayer_ = -2;       // active row last scrolled into view
    float paintOpacityDrag_ = -1.0f;  // opacity before the slider drag (-1 = not dragging)
    void drawGameExportContents();
    void drawVisibilitySection();
    // Tool > Selection Sets (PanelSelectionSets.cpp).
    void drawSelectionSetsSection(bool masksOnly = false); // masksOnly: Masking > Stored Masks
    char setNameBuffer_[64] = "Set 1";
    uint32_t setChannels_ = 1 | 2 | 8; // kSetMask | kSetFace groups | kSetVisibility (core/SelectionSets.h)
    std::string selectedSet_, combineWith_;
    std::vector<std::string> setPicks_; // the list's picks (Ctrl/Shift+click), selectedSet_ among them
    int setMode_ = 0; // Replace, Union, Intersect, Subtract
    float morphAmount_ = 1.0f;
    bool renamingSet_ = false;
    char setRenameBuffer_[64] = "";
    // Tool > Morph (PanelMorph.cpp): the Morph slider's live blend while it is dragged, and the axis and reach sliders.
    void drawMorphSection();
    MorphBlend morphBlend_;
    MorphAxes morphAxes_;
    float morphSlider_ = 0.0f, morphReach_ = 0.05f;
    void drawGeometrySection(); // PanelGeometry.cpp: Add Level, Level, Lower / Higher Level, Remove Below / Above, Rebuild Lower Levels
    bool smt_ = true;           // Tool > Geometry > Smooth: Add Level smooths
    float sdivSlider_ = 1.0f;   // the Level slider while dragged (1-based)
    float microSlider_ = 4.0f;  // Tool > Geometry > Micro: the micro level the next Add Micro makes
    bool sdivHeld_ = false;
    bool sdivTyping_ = false;    // its number was being typed last frame
    int sdivSwitches_ = 0;       // level switches the Level slider has made (UI tests)
    void drawPartsContents();
    // Parts list folders (#96): what a frame's folder rows asked for, run after the list (by folder name).
    struct PartFolderActions {
        std::string toggle, collapse, remove, gizmo, rename, renameTo, duplicate;
        int part = -1;      // a Part put into folder partTo ("" = out of its folder)
        std::string partTo;
        int reorderTo = -1; // with `part`: it lands beside this Part (above, or below when reorderBelow) instead
        bool reorderBelow = false;
    };
    bool partPressSet_ = false;
    ImVec2 partPressAt_;
    // The eye column's drag (press an eye, move down/up: every Part passed gets the first one's new state, one undo step).
    int partEyeFrom_ = -1;          // the Part whose eye is held (-1: none)
    bool partEyeAlt_ = false;       // Alt or Shift was down when it was pressed (show only this Part)
    bool partEyeMoved_ = false;     // the pointer left the pressed spot: a drag, so no rest menu
    bool partEyeTarget_ = false;    // the state the drag sets
    bool partEyeLongPressed_ = false; // a finger / pen rested on the eye: its menu opened, the release does nothing
    std::vector<int> partEyeSet_;   // the Parts the drag has passed (preview and what the release sets)
    int partEyeMenu_ = -1;          // the Part whose eye menu (Show only this / Show all) is open
    bool partPressMoved_ = false; // the press in progress moved before resting 0.5 s (finger or pen: a scroll, not a Part drag)
    std::string partDragHint_; // what dropping the dragged Part here would do (the target sets it, the drag's tooltip shows it)
    // Parts ticked with Ctrl+click (or "Duplicate together" in a row's menu) to be copied with the active one at once.
    std::vector<uint32_t> partMarked_;
    bool partIsMarked(uint32_t id) const { return std::find(partMarked_.begin(), partMarked_.end(), id) != partMarked_.end(); }
    void duplicateParts(int row = -1); // Duplicate Part: the ticked Parts and the active one (or just `row`'s Part)
    void partReorderTarget(int row, PartFolderActions& fa);
    void drawPartFolderRow(int folder, float rowH, ImVec2 cellPad, PartFolderActions& fa);
    void partDropTarget(const std::string& folder, PartFolderActions& fa);
    std::string partFolderName(uint32_t id) const;
    void startFolderRename(); // the folder just made: its name ready to type
    // PanelExtract.cpp: Tool > Part > Extract, Tool > Geometry > Symmetry (Make Symmetric, Mirror) and
    // Tool > Reshape (Smooth, Relax, Polish, Balloon).
    void drawExtractContents();
    void drawSolidifyContents(float half); // (the 2027 layout folds it to its own header; Classic draws it under Extract)
    // The 2027 layout folds the long Parts section into labeled headers (Boolean, Array, Extract, Solidify, Panel strips, Project): one open at a
    // time (the open one is saved with the layout). Anywhere else the body is just drawn.
    // `needs`: why the group can't do anything yet (already translated); it stays on screen, dimmed, with that line in its header.
    void partsGroup2027(const char* id, const char* englishTitle, const std::function<void()>& body, const char* needs = nullptr);
    void drawSymmetryContents();
    void drawDeformationContents();
    // PanelMeshCheck.cpp: Tool > Geometry > Merge by Distance (weld_points) and Find Problems (mesh_check / mesh_fix),
    // and the points a weld would merge drawn on the model while the distance is dragged or hovered.
    void drawMeshCheckContents();
    void drawWeldPreviewOverlay();
    uint64_t meshCheckKey() const; // changes with the active Part's mesh
    float weldDistance_ = -1.0f;   // scene units; < 0 until the section first shows (then a default from the Part's size)
    double weldUsedAt_ = -1e9;     // ImGui time the distance was last dragged or hovered (the preview shows, then fades)
    size_t weldPreviewDrawn_ = 0;  // points the preview drew this frame (UI tests: weld_preview_points)
    uint64_t weldKey_ = 0;         // meshCheckKey() and distance the count below is for
    float weldKeyDistance_ = -1.0f;
    bool weldMaskedOnly_ = false;  // Masked only: only masked points merge (foirgairwolf on Discord)
    size_t weldCount_ = 0;
    std::vector<glm::vec3> weldPoints_; // a sample (<= 20000) of the points that would merge, for the preview
    // On a big Part the count runs on a worker (a pass over every point took ~100 ms of a frame per 650k points after each
    // stroke while Tool > Geometry was open) and starts once the Part has been still for a moment; its result is taken
    // only if the Part, distance and Masked only are still what it counted.
    struct WeldCountResult {
        size_t count = 0;
        std::vector<glm::vec3> points;
    };
    struct WeldCountJob {
        std::future<void> done;
        std::shared_ptr<WeldCountResult> result;
        uint64_t key = 0;
        float distance = 0.0f;
        bool maskedOnly = false;
    };
    std::unique_ptr<WeldCountJob> weldJob_;
    uint64_t weldSeenKey_ = 0;  // the key the Part had when last drawn, and when it last changed (ImGui time)
    double weldSeenAt_ = -1e9;
    uint64_t weldDiagKey_ = ~0ull; // the Part's size (Merge's slider range) measured once per mesh revision, not per frame
    float weldDiag_ = 1.0f;
    uint64_t polygonKey_ = ~0ull;  // Quad Remesh's polygon count, counted once per mesh revision
    size_t polygons_ = 0;
    size_t polygonCount();
    MeshReport meshReport_;
    std::string meshFixLeft_; // what the last Fix couldn't do, and why (its status after "Left: "); cleared by a check
    uint64_t meshReportKey_ = 0; // 0 = not checked yet
    int meshReportScroll_ = 0; // frames left to scroll down to Find Problems (after Merge) or a new report's rows (below the fold)
    void runMeshCheck();
    void runMeshFix(const std::string& issue); // mesh_fix, then a check; keeps what was left (meshFixLeft_)
    void runExtract(); // Extract with the palette's settings (a preview; Accept keeps it)
    static std::string axesText(const bool axes[3]); // "x", "xz", "" (the axis argument of mirror commands)
    float extractThick_ = 0.015f;          // Thickness: fraction of the Part's size
    int extractSmooth_ = 5;                // Edge Smooth
    bool extractDouble_ = false;           // Both Sides
    bool extractTriCorners_ = false;        // Corners: triangles in the rim's sharp corners
    bool extractTriBorder_ = false;         // Border: the whole rim triangles
    float solidifyThick_ = 0.03f;           // Solidify: thickness as a fraction of the Part's size (core/Solidify.h)
    bool solidifyBoth_ = false;             // Solidify: Centred
    // Make panel (PanelExtract.cpp, core/PanelStrips.h): a face group, the mask or its border becomes a thick inset panel.
    // While a slider is held the view shows the panel live: the region's faces are hidden on the Part for the length of the drag
    // (a per-face flag, so nothing of the Part is copied or uploaded again) and the panel built on the region alone (panelPatch: the
    // cost of the panel's own faces, not of the Part) is drawn over it. Letting go, or anything else happening, gives the Part its
    // flags back; nothing of the Part changes until Make panel (one undo step). The region is made again when the Part, the source
    // or the group changes; the panel again when a setting does.
    struct PanelUi {
        int source = 0;               // 0 face group, 1 mask, 2 mask border (PanelSource)
        float gap = 0.01f, depth = 0.02f, bevel = 0.0f; // fractions of the Part's largest side
        int segments = 2;
        int smooth = 6;               // Edge Smooth
        bool newPart = false;         // the panel as a closed solid of its own (a new Part)
        bool want = false;            // a slider is held (set while the group is drawn; read by syncScene)
        std::unique_ptr<Mesh> panel;  // the panel on the region's patch
        std::shared_ptr<const Mesh> patch; // the region cut out of the Part (a worker reads it)
        std::vector<uint32_t> region; // the region's triangles, hidden when the first panel is ready (no hole while it is built)
        std::unique_ptr<PanelPatchCache> cache; // what a drag keeps between updates (core/PanelStrips.h); the worker holds it while it runs
        struct Built {                // one panel update, built on a worker so a big region never stalls a frame
            PanelResult result;
            std::unique_ptr<PanelPatchCache> cache;
            PanelOptions options;
            uint64_t key = 0;
            double ms = 0.0;
        };
        std::future<Built> job;
        std::vector<uint32_t> hidden; // the triangles hidden on the Part for the preview
        bool hadHiddenFlags = false;  // the Part had a hidden attribute before
        bool hiding() const { return !hidden.empty(); }
        uint64_t key = ~uint64_t(0);  // what `patch` and the hidden region were made for
        PanelOptions shown;           // what `panel` has
        bool shownValid = false;
        double ms = 0.0;              // how long the last panel update took (the bench's number)
        double setupMs = 0.0;         // the region, its patch and the hiding, once per drag
        uint64_t updates = 0;         // panel updates so far (UI tests wait on it)
        std::string note;             // why there is no preview
    } panel_;
    static constexpr uint32_t kPanelPatchKey = 0xFFFFFF04u; // its renderer slot (after Noise's)
    void drawPanelStripsContents(float half);
    void runPanelStrips();                 // Make panel with the group's settings
    void updatePanelPreview();             // syncScene: the hidden region and the panel up to date (or dropped)
    void dropPanelPreview();               // give the Part its hidden flags back (before any command)
    bool mirrorWeldAxes_[3] = {true, false, false}; // Make Symmetric's X Y Z
    int mirrorWeldSide_ = 0; // Make Symmetric's direction, kept for the session: 0 + to -, 1 - to +, 2 the side last sculpted, 3 both sides averaged
    // The `sides` argument of mirror_and_weld for the chosen axes ("+-": one char per axis), and whether the last stroke
    // decided it (false: none on this Part yet, so + was used).
    std::string mirrorWeldSides(bool* fromStroke = nullptr) const;
    bool mirrorAxes_[3] = {true, false, false};     // Symmetry > Mirror's X Y Z
    int mirrorPartsPick_ = -1;       // Symmetry > Mirror's choice: 0 This Part, 1 Visible Parts, -1 = not chosen (= This Part)
    uint32_t mirrorPartsFor_ = 0;    // the Part the choice was made on (another Part active: back to the default)
    bool mirrorVisibleParts() const; // the choice in force (Config.cpp)
    // Reshape > Stack (docs/design/deform-panel.md): the steps, the one being edited and the preview, which is
    // the stack really applied as one undo step (redone after each change while it is still the last step).
    struct DeformStackUi {
        std::vector<DeformStep> steps;
        std::vector<char> on;    // per step: runs in the stack
        int selected = -1;
        int revealed = -1;       // the selected step the list last scrolled to
        int addOp = int(DeformOp::Bend);
        bool preview = true;
        bool previewed = false;  // the preview step is in the undo history
        uint64_t revision = 0;   // undo revision right after it
        uint32_t part = 0;       // the Part it was applied to
    } deformStack_;
    void drawDeformStack();
    // Reshape > Size: the active Part's dimensions (scene units), worked out again when the undo history, the
    // active Part or its vertex count changes; editing one resizes the Part (deform_size).
    struct DeformSizeUi {
        uint64_t revision = ~uint64_t(0);
        uint32_t part = 0;
        size_t vertices = 0;
        glm::vec3 size{0.0f}, edit{0.0f};
        bool uniform = true;
    } deformSize_;
    void drawDeformSize();
    // Smooth Face Group Borders (PanelDeform.cpp, core/Deform.h; tysoares on Discord): Strength and Iterations with one button, in
    // Tool > Reshape and Tool > Face Groups; the same settings drive the action (menu, search, keys).
    float groupBorderStrength_ = 50.0f;
    int groupBorderIterations_ = 10;
    void drawGroupBordersSection(bool title);
    void smoothGroupBorders(); // runs smooth_group_borders with the settings above and the current mirror axes
    // Reshape > Noise (PanelNoise.cpp, core/Noise.h): Make Noise opens the Noise window; while it is open with Preview on,
    // a copy of the active Part with the noise is drawn in its place (nothing changes until Apply). The copy is made
    // again when the Part changes (undo revision, Part, vertex count) and its noise again when a setting changes.
    struct NoiseUi {
        bool open = false;
        bool preview = true;
        NoiseSettings settings;        // what the window shows
        NoiseSettings target;          // what the preview is to show (settings, once a slow preview's slider is let go)
        std::shared_ptr<const BrushAlpha> alpha; // the Alpha type's alpha, loaded once for the preview
        std::unique_ptr<Mesh> shown;   // the preview, drawn in place of the active Part
        uint64_t revision = ~uint64_t(0);
        uint32_t part = 0;
        size_t vertices = 0;
        NoiseSettings shownSettings;   // what `shown` has
        bool fresh = true;             // `shown` has no noise yet (just copied)
        double ms = 0.0;               // how long the last preview update took (above kNoiseLiveMs: on release only)
        std::string note;              // why there is no preview, or what the last action did
        int curveDrag = -1;
        char presetName[64] = "";
        std::string preset;            // the preset picked last (its name)
    } noise_;
    static constexpr uint32_t kNoisePreviewKey = 0xFFFFFF02u; // its renderer slot (after the Boolean and Tube previews')
    // Tool > Reshape > Displacement Map (PanelDisplace.cpp, core/DisplaceMap.h): the window picks the map, strength and midlevel.
    struct DisplaceUi {
        bool open = false;
        std::string path;
        float strength = 0.0f; // scene units; 0 = not set yet (2% of the Part's size when the window opens)
        float midlevel = 0.5f;
        std::string note;      // what the last Apply did (or why not)
        bool coarse = false;   // the last Apply warned that the mesh is too coarse
        std::string mapInfo, mapInfoPath; // "16384 x 16384, 16-bit" for mapInfoPath
    } displace_;
    std::string pendingDisplacePath_; // set by the file dialog thread (under alphaMutex_)
    static void SDLCALL onDisplaceChosen(void* userdata, const char* const* files, int filter);
    void drawDisplaceSection();
    void drawDisplaceWindow();
    void drawNoiseSection();
    void drawNoiseWindow();
    void updateNoisePreview();   // syncScene: the preview copy and its noise up to date (or dropped)
    Mesh* noisePreviewMesh();    // ... while it stands in for the active Part, else null
    void noiseRun(const char* command, Args extra = {});
    std::string noisePresetFolder() const; // <user library>/Noise (empty without a user library)
    void deformStackRefresh();           // undo the preview if it is still the last step, then preview again
    bool deformStackUndoPreview();       // undo it if it is the last step; false when there was none (or it is stale)
    void deformStackRun(const std::vector<DeformStep>& steps); // as one undo step (the preview, or an apply)
    void deformStackApply(bool selectedOnly);
    void deformStackReset();
    void deformStackAdd(DeformOp op);
    void pollAlphaFile();
    void rememberImportedAlpha(const std::string& path); // keeps a loaded image alpha in the Alpha picker (UiPrefs::importedAlphas)
    ShellGeometry shell_;      // this frame's regions (drawShell)
    // A shelf or tray folding or opening eases over kShellAnimSeconds (animateShell): the layout it is leaving, when it started
    // and what the last frame was (a change mid-way starts from there). Off with Reduce motion; UI tests only with `shell_motion on`.
    ShellGeometry shellFrom_, shellLast_;
    double shellAnimStart_ = 0.0;
    int shellFoldSig_ = -1;
    bool shellAnimating_ = false, shellMotionInTest_ = false;
    void animateShell(const ImVec2& window);
    // The canvas minus any side shelf that lies over it (a touch window narrower than 1280 logical px: ShellGeometry::overlaySides): what the
    // timeline strip and the view gizmo sit in, so they never run under a shown shelf (an iPad held upright, first look).
    CanvasRect clearOfOverlaidShelves(CanvasRect c) const;
    ImFont* fontSmall_ = nullptr, *fontTiny_ = nullptr, *fontIcons_ = nullptr, *fontBold_ = nullptr;
    // JetBrains Mono (the looks' monospace) and the Inter fonts it stands in for while a look uses it.
    ImFont* fontRegular_ = nullptr, *fontMono_ = nullptr, *fontMonoSmall_ = nullptr, *fontMonoTiny_ = nullptr, *fontMonoBold_ = nullptr;
    ImFont* fontInterSmall_ = nullptr, *fontInterTiny_ = nullptr, *fontInterBold_ = nullptr;
    ImFont* fontCardTitle_ = nullptr, *fontCardHead_ = nullptr, *fontCardBody_ = nullptr; // the support card (Latin only)
    std::string dropdown_;     // palette open as a drop-down ("" = none)
    float dropdownX_ = 0.0f;
    ImVec4 dropdownRect_{};    // the open drop-down's rect last frame (x, y, w, h)
    // A press outside every open popup (a palette drop-down or task menu, the command palette, a context menu; not on the
    // menu names, which switch or close menus, nor with a modal dialog open) closes them before the UI sees the press, so
    // the press acts: a shelf brush is picked, a stroke on the model starts (mode matrix). True: the press only closed a
    // context menu or combo list over the canvas, and starts nothing (#210).
    bool closePopupsOnPressOutside(const SDL_Event& e);
    std::pair<ImGuiID, int> parentPress_{0, 0}; // the popup a press in its parent window left to ImGui (id, open frame)
    void closeParentPressPopup();               // ... closed after the frame if ImGui left it open (#210)
    bool closeTopPopupOnEscape(); // Esc closes the top context menu or combo list (#210)
    bool pressSpent_ = false; // this press only closed a popup (closePopupsOnPressOutside)
    bool openDropdown_ = false;
    float decimateRatio_ = 0.5f;
    bool decimateKeepMasked_ = false; // Decimate's Keep Masked (#43)
    std::string flashPalette_; // a tray palette that was clicked in the bar: scrolled to and flashed
    std::string revealSection_; // a palette section an action asked for (subpalette id): scrolled to once it is drawn
    double flashStart_ = 0.0;
    std::vector<std::string> collapsedPalettes_; // tray palettes showing only their header
    void autoCollapseTray(bool right, const std::string& keep);
    float colourCellMin_ = 0.0f; // the smallest colour cell drawn on the left shelf last frame, logical px (UiTest colour_cell_min)
    glm::vec3 secondaryColor_{1.0f, 1.0f, 1.0f}; // the left shelf's second swatch (click swaps, "Alternate")
    // The left shelf's recent colours: the last paint colours a stroke or Fill used, newest first (Oslen on Discord).
    // Saved in project.json (the app's preferences), linear like doc_.paintColor.
    static constexpr size_t kRecentColorsMax = 8;
    std::vector<glm::vec3> recentColors_;
    void rememberPaintColor(const glm::vec3& linear);
    uint64_t activeTrisKey_ = ~uint64_t(0); // the top shelf's ActiveTris, recounted when the scene changes
    size_t activeTris_ = 0;
    std::map<std::string, double> shelfBrushTried_; // shelf slots whose brush is missing: when its file was last looked for
    float bottomTileW_ = 58.0f; // bottom shelf tiles shrink (down to 44 px) before the shelf scrolls
    float shelfFit_[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // a side shelf's tiles and colour picker shrink (to 0.6) before it scrolls
    float shelfTileW_[4] = {0, 0, 0, 0};           // a side shelf's brush tile width as last drawn, px (UI tests: fold and open must give the same size)
    int shelfClipped_[4] = {0, 0, 0, 0};           // items past a side shelf's visible bottom last frame (UI tests)
    // The top shelf when its row doesn't fit (#105: 1280 logical px at Windows' 200 %): the sliders leave room for the
    // items after them (topShelfTailW_, measured last frame), then the icon buttons drop their labels.
    bool topShelfCompact_ = false;
    // Still too wide with icons alone (an iPad's 1032 pt): this many of its last items sit behind a "More" button
    // (topShelfFoldNeed_[n]: the logical width the row needed with n folded, to unfold again only when it is there).
    static constexpr int kTopFoldMax = 24;
    int topShelfFold_ = 0;
    int topShelfItems_ = 0;    // how many items the fold was measured with
    float topShelfScreen_ = 0; // and on how wide a screen
    float topShelfFoldNeed_[kTopFoldMax] = {};
    bool topShelfPaired_ = true; // Intensity is on the row beside Size (not behind More)
    bool topShelfTight_ = false; // everything that can fold has: the Size slider drops its mm, the sliders take their least width
    float topShelfTightNeed_ = 0.0f;
    float topShelfMoreW_ = 0.0f; // the More pop-over's width last frame (it is kept inside the screen by it)
    bool topShelfInMore_ = false; // drawing the More pop-over's items (labeled, not icons alone)
    // The right shelf too tall for the window (1024x768, 1600x960 at 150 %): its view toggles (Turntable, Ortho,
    // Floor, Flat) fold into one View button with a pop-over, until the window is tall enough again.
    bool rightShelfFolded_ = false;
    float rightShelfFoldH_ = 0.0f;        // the shelf's height when it folded: it unfolds only when taller (no flicker at the edge)
    float shelfShrinkH_[4] = {0, 0, 0, 0}; // a side shelf's height when its buttons last shrank: they grow back only for a taller one
    int rightShelfChanges_ = 0; // frames that folded, unfolded or resized the right shelf (UI tests: none without input)
    float topShelfFullW_ = 0.0f, topShelfTailW_ = 0.0f;
    int navDrag_ = -1;          // right-shelf drag button being dragged (0 move, 1 zoom, 2 rotate)
    ImVec2 navLast_{0, 0};      // the cursor at its last frame (the drag moves by the cursor's own steps)
    std::string statusShown_;   // for colouring fresh errors in the title strip
    double statusSince_ = 0.0;
    struct ShelfDrag {
        bool active = false, accepted = false;
        int shelf = -1, index = -1;
    } shelfDrag_;
    struct ShelfFlash {
        int shelf = -1;
        std::string item;
        double since = 0.0;
        int seen = 0; // 0 not drawn yet, 1 drawn on the shelf, 2 behind its More / Options / View button, 3 not shown (UI tests: shelf_flash_seen)
    } shelfFlash_;
    // ---- end Shell (A) ----

    // ---- Library (B): Library, thumbnails, pickers ----
    LibraryBrowser libraryBrowser_;
    ThumbnailCache thumbs_;
    const char* busyHeld_ = nullptr; // (UI tests: hold_busy) this entry of backgroundBusy says busy
    friend struct PickerUi;
    friend void drawAlphaGrid(App&, GridMode);
    friend void drawMaterialGrid(App&, GridMode);
    friend void litsphereMenu(App&, int, const std::function<void()>&);
    friend std::string materialListGroup(const App&, int);
    friend void materialFavouriteItem(App&, int);
    friend void drawStrokeGrid(App&, GridMode);
    void initLibraryBrowser();   // end of init(): library folders, thumbnail cache, actions, project thumbnails
    void showStarterMeshes(); // the Library at Tool > Starter meshes (File > New from Starter Mesh, the welcome)
    void drawLibraryBrowserUi(); // every frame from drawUi: thumbnails, the Library, pickers, size / strength pop-ups
    // The Library / picker shortcuts (, B M S) until the action registry dispatches keys.
    bool libraryKey(SDL_Keycode key, SDL_Keymod mod);
    void quickSave();                  // file.quicksave: a timestamped project in <library>/QuickSave (a beta: "QuickSave Beta")
    // Save Render (render.save_image, save_render): the view without the interface, by default as a PNG in
    // <library>/Images at twice the view's size. `size` is the longer side (0 = twice the view, at most 4096),
    // `aspect` width / height (0 = the view's); a different shape shows at least what the view shows.
    struct RenderRequest {
        int size = 0;
        float aspect = 0.0f;
        bool jpg = false;
        std::string path; // "" = a new file in <library>/Images
    };
    bool saveRender(const RenderRequest& request, std::string& message);
    void runSaveRender(); // with Material's size, shape and format (PanelView.cpp)
    void saveRenderChoice(int& size, float& aspect) const; // Material's size (0 = twice the view) and shape (0 = the view's)
    int renderAspect_ = 0, renderSize_ = 0; // Material > Save Render: indices into PanelView.cpp's lists
    bool renderJpg_ = false;
    // View controls (PanelView.cpp): X-Ray, the view's resolution, the light, Save Render's options.
    void registerViewUiCommands();
    void drawLightControls();
    void drawAddedLightControls(); // Material > Light > Lights (PanelView.cpp)
    // Lighting presets (PanelLighting.cpp): the whole lit look as one value (core/LightingPreset.h). currentLighting() is what
    // the Eevee render options' "Use viewport lighting" reads; applyLighting() sets it all (no history, no console line).
    LightingPreset currentLighting() const;
    std::string applyLighting(const LightingPreset& p); // what could not be applied (a missing environment...), or ""
    void registerLightingCommands();
    void drawLightingPresetControls();
    void exportLightingDialog(); // (Config.cpp: the file comes back through queueUiFile)
    void importLightingDialog();
    const LightingPreset* findLightingPreset(const std::string& name) const; // the member's own first, then ours
    std::vector<std::string> lightingPresetNames() const;
    std::optional<LightingPreset> lightingBefore_;   // the look before the last preset: Reset goes back to it
    std::optional<LightingPreset> lightingPreview_;  // while the list is open: the look to give back if it closes unpicked
    std::string lightingPreviewName_;
    int lightingPreviewSeen_ = 0;                    // the last frame the open list drew (ImGui frame count)
    char lightingNameBuf_[64] = "";
    int lightingPopup_ = 0;                          // 1 Save as, 2 Rename, 3 Delete (the popup asks)
    void drawSaveRenderControls();
    LibraryRoots library_;
    FolderScanner libraryScanner_;
    // ---- end Library (B) ----

    // ---- Help/Console/Config (C): actions, help, command palette, console, config ----
public:
    UiPrefs& uiPrefs() { return uiPrefs_; }
    void setStartExperience(int experience, bool offerKeys); // the first start's question, and Preferences > Interface > Starting point (PanelStartBar.cpp)
    // Preferences > Interface > Units (core/Units.h): the unit sizes show in.
    const LengthUnit& lengthUnit() const;
    void drawExportSizeLine(); // File > Import / Export: the size exports write (Palettes.cpp)
    void drawExportActiveOnly(); // File > Import / Export: "Active Part only" (Palettes.cpp)
    // The Tool panel's Export button: a list of the export formats. The button's action asks for it (exportFormatsRequested_); the Tool panel
    // opens it under the button, so it stays inside a drop-down palette; asked from elsewhere (search, a shortcut), the root draws it at the pointer.
    void drawExportFormats();
    bool exportFormatsRequested_ = false;
    // The active Part's and the visible Parts' bounds for the size readouts (#148): walked again only when the undo
    // revision, the active Part, its vertex count or the Parts and their visibility changed, never every frame.
    struct SizeBounds {
        uint64_t key = ~uint64_t(0);
        AABB part, visible;
        uint64_t visibleKey = ~uint64_t(0); // `visible` is of this key (worked out only once asked for)
    } sizeBounds_;
    uint64_t sizeKey() const;
    const SizeBounds& sizeBounds();       // its `part`; for `visible` ask visibleSizeBounds()
    const AABB& visibleSizeBounds();
    int sizeWalks_ = 0; // boxes measured for it so far (--ui-test size_walks)
    const CommandRegistry& commands() const { return commands_; }
    ImFont* helpTitleFont() const { return fontHelpTitle_ ? fontHelpTitle_ : ImGui::GetFont(); }
    ImFont* consoleFont() const { return fontConsole_ ? fontConsole_ : ImGui::GetFont(); }
    // The next key press becomes ACTION's shortcut (Ctrl+Alt+click a button, or Preferences > Hotkeys). SEQUENCE: the
    // next two different keys, one after the other, are added as a two-key shortcut ("A then S", Hotkeys' second button).
    void beginShortcutCapture(const std::string& actionId, bool sequence = false);
    const std::string& captureFirstKey() const { return captureFirst_; }
    bool capturingSequence() const { return !capturingShortcut_.empty() && captureSequence_; }
    // Once a frame in both frame loops: a first key that was waiting for its second runs alone when the time is up.
    void tickKeySequence(float dt);
    const std::string& capturingShortcut() const { return capturingShortcut_; }
    // A pressed key that another action already uses waits here for Replace or Cancel (a popup by the button).
    bool shortcutConflictOpen() const { return !conflict_.actionId.empty(); }
    void resolveShortcutConflict(bool replace);
    void drawShortcutConflict(); // the Replace / Cancel popup (Config.cpp)
    void openCommandPalette() { palette_.open(); }
    // The command line of the F3 search (CommandBar.cpp): "clay 40", "mirror x", "hide all but head".
    const cmd::Catalog& commandCatalog();                          // what the parser matches (names in every language, Parts)
    std::string commandPreview(const cmd::Interpretation& r);      // "Clay - Size 40": what Enter will do
    std::string commandKeys(const cmd::Interpretation& r);         // the key of the action behind it, "" when none
    const char* commandIcon(const cmd::Interpretation& r);
    bool commandRunnable(const cmd::Interpretation& r) const;
    std::string runCommandLine(const cmd::Interpretation& r);      // runs it; the result line (with the key)
    cmd::CommandHistory& commandHistory() { return commandHistory_; }
    void saveCommandHistory();
    void loadCommandHistory();
    void setConsoleOpen(bool open);
    void consolePrefill(const std::string& text); // opens the console with TEXT typed
    // Save Layout / Reset Layout and Shortcuts / Revert to Saved Layout / Export Interface... / Import Interface...
    // (Ctrl+L). The preferences, shortcuts and radial menus save themselves (autosavePrefs, #117).
    void saveLayout();
    void savePrefsNow(); // config.store: write them at once
    void restartBrushSettingsForTest(); // the UI test step `restart_brushes`: brush-settings.json read again, the session's values gone
    void restartPrefsForTest(const std::string& uiJson = {}); // the UI test step `restart`: save, back to the defaults, read ui.json again
    void restoreStandardUi();
    // Revert / Reset run at the top of the next frame (applyPendingLayoutOp, Shell.cpp), never inside the palette that
    // asked: they swap the layout, the shell mode, the preferences and the fonts under the frame being drawn.
    int pendingLayoutOp_ = 0;            // 1 Restore my saved layout, 2 Reset panels and shelves, 3 Reset layout and shortcuts, 4 import,
                                         // 5 Undo last reset, 6 Reset panel windows
    std::string pendingImportPath_;
    void queueLayoutOp(int op) { pendingLayoutOp_ = op; redrawIn(0.0); }
    void applyPendingLayoutOp();
    // Every Reset (and Restore) keeps what it replaces first: ui.reset-backup.json in the settings folder (layout, saved layout's
    // time aside, shortcuts, radial menus, panel windows), which Undo last reset puts back, also after a restart. Asked once first.
    void askLayoutReset(int op) { resetConfirmOp_ = op; openResetConfirm_ = true; }
    bool backUpBeforeReset(const char* what); // false: no backup could be written, so nothing is reset
    void noteResetDone();                     // the backup learns what the reset left (a second Reset of that keeps the first backup)
    void undoLastReset();
    const Json& resetBackup();                // lazily read; null: none
    std::string uiStateKey() const;           // layout, shortcuts, radial menus and panel windows in use
    std::string resetBackupPath() const;
    int resetConfirmOp_ = 0;
    bool openResetConfirm_ = false;
    Json resetBackup_;
    bool resetBackupLoaded_ = false;
    double layoutSavedAt_ = 0.0;              // when Save my layout last ran (unix seconds; 0: unknown or never)
    bool autosaveNow(); // an autosave right now if there is unsaved work (before a risky step); true if one was written
    void resetLayoutOnly();  // config.reset_layout: the built-in layout and every panel back in the main window; keys stay
    std::vector<std::string> missingShelfWidgets() const; // the standard shelves' widgets (colour picker, tiles...) no shelf holds now
    void addShelfWidget(const std::string& id);           // puts one back where the standard layout has it
    void restoreCustomUi();
    void saveUiDialog();
    void loadUiDialog();
    void exportBenchDialog(const std::string& id); // Save Bench as file... (PanelBenches.cpp)
    void importBenchDialog();
    std::string benchExport_;                      // the Bench the save dialog is for
    void queueUiFile(int kind, std::string path); // file dialog callbacks (any thread)

private:
    friend class Console;
    friend class PythonScripting;
    friend class CommandPalette;
    friend class HelpSearch;
    friend class BundledProvider;
    friend void config::drawHotkeysSection(App&);
    friend void config::drawNavigationSection(App&);
    friend void config::drawShortcutCell(App&, const Action&, float, const char*);
    friend void config::drawLibraryBrowserSection(App&);
    void initUiConfig(bool deterministic); // reads ui.json before fonts are built (UI scale)
    void initActions();                    // the default actions and shortcuts, then every command as cmd.*
    void addHelpFonts(float scale);
    void drawHelpConsoleUi();              // console, command palette, Controls, shortcut capture, Ctrl help
    void drawControlsWindow();
    bool captureShortcutKey(SDL_Keycode key, SDL_Keymod mod);

    void consoleEcho(const std::string& name, const Args& args, const CommandResult& r);
    std::string uiConfigPath() const;
    // Window size, position, maximised and full screen, kept in window.json beside ui.json (#35). Not for tests,
    // renders, recordings or proof mode.
    struct WindowState {
        int w = 1600, h = 960, x = 0, y = 0;
        float scale = 0.0f; // the UI scale Automatic picked when stored (0: before 0.10.11, taken as 100 %)
        bool stored = false, placed = false, maximized = false, fullscreen = false;
    };
    void fitWindowToDisplay(const WindowState& saved); // #105: inside the screen, at its scale (ShellGeometry.h)
    static WindowState loadWindowState();
    void saveWindowState() const;
    bool rememberWindow_ = false;
    // The start-up splash (StartupSplash.h): with it enabled the main window starts hidden; it shows after its first
    // frame, and the splash (opened at the first start-up step) closes then.
    std::unique_ptr<splash::Window> splash_;
    bool splashEnabled_ = false, splashForced_ = false, splashShown_ = false, mainWindowHidden_ = false;
    std::chrono::steady_clock::time_point startedAt_, splashOpenedAt_;
    void makeMainContextCurrent(bool force = false); // after any splash step
    void splashCheckpoint(); // between start-up steps and before the first frame
    void revealMainWindow(); // after the first frame
    void drawAxisGizmo();
    std::array<AxisGizmoEnd, 6> axisGizmoLayout() const; // the gizmo's ends on screen now (AxisGizmo.h)
    glm::vec2 axisGizmoCentre() const;                  // the centre of its disc
    CanvasRect axisGizmoRect() const;                   // the disc and the name under it (the 2027 shelf keeps clear)
    bool axisGizmoMouseDown(float x, float y);          // a click on an end: that side view (#43); on the disc: orbit
    float axisGizmoUnit() const;                        // UI scale times Draw > Camera > Gizmo size
    float axisGizmoLabelHeight() const;                 // the room under the disc for the view's name
    bool overViewNavigator(float x, float y) const;     // on the axes' disc or the View Figure (no brush ring there)
    bool viewBackgroundLight() const;                   // the 3D view's background is light (the gizmo's disc darkens)
    glm::vec2 viewFigureCentre() const;                 // Draw > Camera > View Figure: where it sits, how big
    float viewFigureRadius() const;
    bool phoneSizedWindow() const; // the shorter side is under shell::kPhoneShortSide logical px at the base scale
    bool viewFigureOn() const; // the figure is shown (not off, and not on a phone-sized window)
    CanvasRect viewFigureRect() const;                  // its square (the 2027 preview's clear check)
    void drawViewFigure();
    // The figure's shape (core/ViewFigure.h): the head, the skull or the user's model, built when first drawn. The model
    // is kept as a small OBJ in the user folder (viewFigureFile), so the choice survives a restart.
    const Mesh& viewFigureMesh();
    void setViewFigure(ViewFigureKind kind);
    void setShowViewFigure(bool on); // shown or hidden; in the calm 2027 layout the figure is off until asked for (preview2027Hidden bit 8)
    void setViewFigureFromMesh(const Mesh& source); // fits `source` as the model figure and switches to it
    bool viewFigureModelSaved() const;
    std::string viewFigureFile() const;
    void chooseViewFigureFile(); // Choose OBJ...: a file dialog (FileAction::ViewFigure)
    Mesh viewFigureMesh_;
    ViewFigureLook viewFigureLook_; // its hollows, built with it
    int viewFigureBuilt_ = -1;   // the kind viewFigureMesh_ holds, -1 = none yet
    // The figure is shaded into an image (renderViewFigure) only when the view, the size or the figure changes.
    unsigned viewFigureTex_ = 0;
    int viewFigureTexSize_ = 0;
    int viewFigureTexSerial_ = -1;
    int viewFigureSerial_ = 0; // bumped whenever viewFigureMesh_ changes
    glm::mat3 viewFigureTexRot_{1.0f};
    double viewFigureChangedAt_ = 0.0; // the last frame the picture changed (SDL clock, seconds)
    bool viewFigureRefined_ = true;    // the picture is the full-quality one (false: drawn quick while turning, redrawn at rest)
    std::vector<uint8_t> viewFigurePixels_;
    // The orientation widget (OrientationWidget.h, CornerGizmo.cpp): Draw > Camera > Corner gizmo. The disc, the axes'
    // drawAxisGizmo or the widget, the view's name and the orbit-lock badge are one drawing (drawCornerGizmo).
    bool orientationWidgetOn() const; // the corner shows the widget (not the axes): the preference, else by layout
    void drawCornerGizmo();
    void drawNavDisc(ImDrawList* dl, glm::vec2 centre, float radius, bool underPointer, bool light);
    void drawNavName(ImDrawList* dl, glm::vec2 centre, float radius, const char* text, bool light); // under the disc
    int navLockAxis() const; // View > Orbit lock's axis (0 X, 1 Y, 2 Z), -1 free
    void drawNavLockBadge(ImDrawList* dl, glm::vec2 centre, float radius, int lockAxis, bool light);
    void drawOrientationWidget(ImDrawList* dl, glm::vec2 centre, float discRadius, bool light, const std::array<AxisGizmoEnd, 6>& ends,
                               int hoverEnd, int lockAxis);
    int orientationWidgetHover(float x, float y) const; // the dot under (x, y): an end 0-5 (+X +Y +Z -X -Y -Z), -1 none
    bool cornerGizmoMouseDown(float x, float y);  // the axes' ends and disc, or the widget's press (NavWidget)
    void navWidgetMove(float x, float y, float dx, float dy, bool fromPen); // past the slop: an orbit
    void navWidgetRelease();                      // no drag: the click (turn there) or double-click (frame)
    void navWidgetClick(int end, int clicks);
    // The eased camera turn (orientation only; target and distance stay): yaw / pitch / roll from where the view is
    // to the view asked for over kOrientationWidgetMoveSeconds; instant with Reduce motion. Any other change to the
    // camera meanwhile (an orbit, a numpad step) ends it where it is.
    void startCameraMove(float yawRadians, float pitchRadians, bool orthoAtEnd); // (radians: the end is set exactly)
    void animateCameraMove(float dt); // once a frame (animateLayers)
    void cancelCameraMove() { cameraMove_.active = false; }
    bool cameraMoving() const { return cameraMove_.active; }
    struct NavPress { // a press on the orientation widget, until it moves or lets go
        int end = -1; // the dot pressed (0-5), -1 the disc beside them
        float x = 0.0f, y = 0.0f;
        int clicks = 1;
    } navPress_;
    struct NavLastClick { // the view before the last single click's turn: a double-click eases back to it and frames
        bool valid = false, ortho = false, autoOrtho = false;
        float yaw = 0.0f, pitch = 0.0f;
    } navLastClick_;
    struct CameraMove {
        bool active = false, orthoAtEnd = false;
        float t = 0.0f;
        float yaw0 = 0.0f, pitch0 = 0.0f, roll0 = 0.0f, yaw1 = 0.0f, pitch1 = 0.0f; // radians
        float setYaw = 0.0f, setPitch = 0.0f, setRoll = 0.0f;                     // what the last frame left (a change = someone else moved the view)
    } cameraMove_;
    // Insert on the model (#34): the primitive chosen in Append > Insert; a drag on the surface places it.
    // "mesh" inserts your own mesh instead: insertMeshKey_ is "part" (a Part's name) or "file" (a path
    // chosen in the file dialog), insertMeshValue_ the name or path (insert_mesh).
    // insertMeshKey_ "set": one item of an insert set (a folder or a multi-object file; core/Parts.h), chosen
    // in the picker window or stepped with [ and ] while inserting.
    std::string insertType_;
    std::string insertMeshKey_, insertMeshValue_;
    struct InsertSetState {
        std::string path;
        std::vector<InsertSetItem> items;
        int index = 0;
    } insertSet_;
    void chooseInsertSet(const std::string& path); // the file or folder dialog's answer
    // The brush picker's Insert tiles (Pickers.cpp BrushItem::Kind::Insert): `source` is "shape:<type>", "set:<set path>",
    // "set-file" or "set-folder" (a dialog first). insertTileActive: whether that one is what a drag inserts now.
    void startInsertTile(const std::string& source);
    bool insertTileActive(const std::string& source) const;
    void selectInsertSetItem(int index);           // wraps around
    // Insert brushes and their bar (PanelInsert.cpp). insertForcePart_: armed from the Library (Shift+double-click), a
    // Part of its own whatever the saved choice, until the choice is clicked.
    void registerInsertActions();
    void drawInsertBar();
    void stopInsert();
    bool insertNewPart() const;
    void setInsertNewPart(bool on);
    bool insertPick(float x, float y, RayHit& hit, bool select);
    bool insertForcePart_ = false;
    bool insertMore_ = false; // the Insert bar's shaping sliders are unfolded (a touch layout folds them)
    uint32_t insertFrom_ = 0; // the Part that was active when an insert moved on to another one (its undo returns there)
    void chainInsertUndo();   // after a new-Part insert: undo goes back to insertFrom_, so presses undo one by one
    // The bar's shape and variation choices (not saved). insertRollScale_ / insertRollTurn_: what the next piece gets from
    // Random size / turn, rolled after each one so the preview shows it.
    float insertConform_ = 0.0f, insertSink_ = -0.5f, insertSizeJitter_ = 0.0f, insertTurnJitter_ = 0.0f;
    int insertVary_ = 0; // a set's next item: 0 the same, 1 the next one, 2 a random one
    float insertRollScale_ = 1.0f, insertRollTurn_ = 0.0f;
    std::mt19937 insertRng_{5489u};
    void styleInsertArgs(Args& args) const; // conform, sink and this piece's rolled size and turn
    void rollInsert();
    void advanceInsert();
    int pickPartExact(float x, float y, RayHit* hit);
    // A Library model dragged onto the model with Shift: a new Part standing where it was let go, mirrored with
    // Symmetry (`what` is part_append's type= or path=). False when no Part is under the pointer.
    bool dropPartOnModel(float x, float y, Args what);
    // Shift+double-click on a Library model: it becomes the Insert brush (a new Part). False when Insert can't take it.
    bool armInsertFromLibrary(const AssetEntry& e);
    bool canPlaceFromLibrary(const AssetEntry& e) const; // a primitive or model Insert can take
    bool insertSetActive() const { return insertType_ == "mesh" && insertMeshKey_ == "set" && !insertSet_.items.empty(); }
    // Cutter presets (core/CutterPresets.h): insertType_ "cutter" places one by a click or drag on the model, insertMeshKey_
    // "preset" (insertMeshValue_ its id) or "file" (a saved cutter's path). A click uses cutterSize_ / cutterDepth_ in scene
    // units (0 = the scene's or the preset's own), a drag sizes it by its length.
    float cutterSize_ = 0.0f, cutterDepth_ = 0.0f;
    char cutterName_[64] = "";
    std::vector<std::string> userCutters_; // the .obj files in the Library's Cutters folder, listed when the menu opens
    std::string userCuttersFolder() const;
    void listUserCutters();
    void chooseCutter(const char* key, const std::string& value, const std::string& label);
    glm::vec3 insertAt_{0.0f}, insertNormal_{0.0f, 1.0f, 0.0f};
    float insertX_ = 0.0f, insertY_ = 0.0f, insertPx_ = 0.0f;
    // The live preview (InsertPreview.cpp): a ghost of the piece at the drop point, drawn only; nothing in the Part changes until release.
    // insertProxy_: the piece at size 1, a few thousand triangles at most, rebuilt when the chosen piece changes.
    struct InsertProxy {
        std::string key;
        Mesh mesh;
        bool valid = false;
    } insertProxy_;
    void drawInsertPreview();
    void drawInsertGhost();
    size_t insertPreviewTriangles_ = 0; // the triangles the ghost drew last frame
    double insertPreviewMs_ = 0.0, insertPreviewMaxMs_ = 0.0; // what drawing it cost (the pick included): last frame, the slowest since Insert began
    float insertWorldPerPx() const; // scene units per screen pixel at the drop point's depth (the drag's length sizes the piece)
    // own: our ui.json (its layout becomes storedLayout_; it may have none), not a shared file.
    bool readUiConfig(const std::string& path, std::string& err, bool own = false);
    bool writeUiConfig(const std::string& path, std::string& err);
    void backUpUiConfigOnce();
    static bool writeJsonAtomic(const std::string& path, const Json& j, std::string& err); // temp file, then rename
    std::string prefsKey() const;          // the shortcuts, preferences and radial menus, to notice changes
    bool saveUiPrefs(std::string& err);     // ui.json: them, the layout in use and storedLayout_
    void autosavePrefs(bool flush = false); // every frame: saves a moment after a change (flush: now, at quit)
    void noteLayoutStored();                // layout_ is what ui.json keeps now
    std::string layoutKey() const; // the layout without per-session state, to notice edits
    void watchLayoutChanges();
    void saveRecentActions();
    CanvasRect consoleRect() const;
    CanvasRect paletteArea() const;
    ActionRegistry actions_;
    UiPrefs uiPrefs_;
    Console console_;
    CommandPalette palette_;
    // Search help (HelpSearch.cpp): the box in the QuickMenu and the Help menu. Show me opens the palette and leaves the
    // section's name here for subpalette() to open, scroll to and flash.
    HelpSearch helpSearch_;
    std::string showMeSection_;
    void registerHelpSearchCommand();
    cmd::Catalog commandCatalog_;     // rebuilt when the actions, the language or the brushes change
    std::string commandCatalogKey_;
    cmd::CommandHistory commandHistory_;
    std::string configDir_;           // <prefs>/ (ui.json, console_history.txt, recent_actions.txt)
    std::string capturingShortcut_;   // action id waiting for a key
    bool captureSequence_ = false;    // ...for two keys in a row (added to its other keys)
    // (captureController_, with the controller block: ...for a controller button instead)
    std::string captureFirst_;        // the first key of that sequence, once pressed
    struct ShortcutConflict {
        std::string actionId, chord, holders; // the action being set, the key pressed, "Orbit left, Zoom in"
        bool keepOthers = false;              // a sequence is added to the action's keys, not instead of them
    } conflict_;
    ImVec4 shortcutAnchor_{};           // the button the capture began from (min x, y, max x, y); zero: unknown
    bool conflictPopupOpened_ = false;  // OpenPopup was called for the open conflict
    int conflictDrawnFrame_ = -1, conflictOpenedFrame_ = 0;
    ImVec4 shortcutPopupRect_{};        // the Replace / Cancel popup as last drawn (UiTest checks it clears the anchor)
    std::vector<std::pair<SDL_Keycode, SDL_Keymod>> keysDown_; // keys held now, with the modifiers at their press (updateKeyNav)
    std::map<std::string, KeyNavEase> keyNavEase_; // each pan / zoom key's eased speed (updateKeyNav)
    std::map<std::string, float> keyNavTap_;      // seconds a pressed key still counts as down (a tap shorter than a frame still glides)
    bool keyNavMoving_ = false;
    struct KeyNavProbe { // --measure-key-nav's state
        int caseIndex = 0, failures = 0;
        double stageAt = 0.0;
        int stage = 0; // 0: press, 1: held (checked while down), 2: waiting after the release
        glm::vec3 target{0.0f};
        float distance = 0.0f;
        bool rebound = false, movedWhileHeld = false;
    } keyNavProbe_;
    std::string layoutBaseline_;      // layoutKey() as last stored / loaded / restored
    Json storedLayout_;               // the layout Save Layout last kept ("layoutSaved"; Revert returns to it); null: none yet
    std::string prefsSavedKey_;       // prefsKey() as last saved (or read at the start)
    std::string layoutSavedKey_;      // layoutKey() as ui.json's layout last has it (the autosave writes when it changes)
    bool prefsKeyKnown_ = false, actionsReady_ = false;
    bool uiConfigBackedUp_ = false; // ui.json copied to ui.prev.json before this session's first write
    // The last look (-1: none yet, so the first look is never held back by the 0.25 s between looks: an app younger than that, or a
    // script that runs its first steps at once, would take its first change for what the start read: 12-17, symmetry line not saved);
    // when a pending change is written (0: none)
    double prefsCheckedAt_ = -1.0, prefsSaveAt_ = 0.0;
    bool layoutHintShown_ = false;
    int layoutCheckFrame_ = 0;
    bool uiConfigDeterministic_ = false; // UI tests, renders, recordings: standard layout, nothing read
    ImFont* fontHelpTitle_ = nullptr;
    ImFont* fontConsole_ = nullptr;
    std::string commandSource_; // shown before echoed commands, e.g. "AI" while the agent drives the app
    // A released stroke whose dabs the solver thread is still placing (AsyncStroke.cpp): a command from a shortcut or a
    // menu waits for it in drainQueue_ (in order, each once; Esc drops them) instead of finishing the stroke on this
    // thread, which froze the window for the rest of the stroke (up to ~1 s on a 28M mesh on the floor tier). Scripts,
    // macros, the AI link and panel buttons still finish it first: they need the result at once.
    int interactiveCommand_ = 0; // > 0: a shortcut or menu item is running
    std::vector<std::pair<std::string, Args>> drainQueue_;
    // A press while the stroke drains: it and the pointer after it wait (each with its event time) and run as they came
    // once the stroke is done (drainQueue_'s kHeldPress entry), so the next stroke picks the finished surface.
    // The brush in hand, whole. (A click on a brush and its key switch at once: they don't wait behind a held press as commands do.)
    struct PressBrush {
        BrushType brush;
        int custom;
        bool paint, rgb, lower, mask, faceGroup;
        std::string key; // brushSettingsKey_: whose `settings` these are
        BrushToolSettings settings;
        BrushAlpha alpha;
        decltype(Document::brushVdm) vdm;
    };
    struct PressTool; // (below, after the types it names)
    PressBrush brushNow() const;
    bool brushIs(const PressBrush& b) const;
    void useBrush(const PressBrush& b);
    std::optional<PressBrush> brushAfterHeld_; // a held press replayed with the pen still down: the brush picked meanwhile, once it is up
public:
    enum class GizmoHandle; // (below: public there too)

private:
    struct HeldPointer {
        enum Kind : uint8_t { Down, Move, Up } kind;
        float x, y, dx, dy;
        Uint8 button;
        bool fromPen;
        Uint64 ns;
        // What the pointer meant when it happened: the replay runs with these, not with what is held by then.
        SDL_Keymod keys;
        uint32_t penButtons;
        bool penEraser, inputPen, wintabPen;
        float tiltX, tiltY;
        PenPressureTracker pen;
        int navHold;          // a Hold to orbit / pan / zoom key (navHoldMove_): up again by the replay, the drag was the view's all the same
        bool space, altFirst; // Space, and Maya's Alt before Ctrl
        // The view and the brush it was drawn with. (Commands wait behind the press, drainQueue_; the wheel, the view, the sliders and a brush picked don't.)
        struct Drawn {
            Camera camera;
            CanvasRect canvas; // (the pointer's x and y are places in it: the window may have been resized by then)
            float radiusPx, worldRadius, worldSyncedPx;
            bool worldSize;
            float strength, smoothStrength, focal;
            Symmetry symmetry;
        } drawn;
        std::shared_ptr<const PressBrush> brush = nullptr; // a Down's: the brush it was pressed with, for the whole press
        std::shared_ptr<const PressTool> tool = nullptr;   // and what took the drags then
        bool entry = false;                                // the first of another entry of drainQueue_: commands may wait between two presses
        std::optional<GizmoHandle> handle = {};            // and the gizmo's handle it was on, as the gizmo was shown (the strokes move it when they land)
    };
    PressTool toolNow() const;
    void useTool(const PressTool& t); // the flags only, no side effects: for the length of a replayed press
    void applyDrawn(const HeldPointer::Drawn& d);
    std::optional<CanvasRect> replayCanvas_; // canvasRect() while a held press is replayed
    std::vector<HeldPointer> heldPointer_;
    void holdPress(HeldPointer down); // this press, and what the pointer does until its release, waits in drainQueue_
    HeldPointer pressNow(float x, float y, Uint8 button);
    std::optional<HeldPointer> boxPress_; // the press that began a hide or mask box ahead of the strokes (cutPress): let go without a drag it is a click, which asks the model and waits whole
    // A press that waits (heldPointer_) for the last drag to reach the mesh, both with Elastic Grab: the picture has it at once, the card draws it from where the
    // last one left the points (Renderer::setCardRun, Behind). Shown only: its stroke is the press replayed on the mesh, as ever, so the mesh, Undo and a save
    // don't know of it. Esc: the last drag's places again. What can't be shown waits as any press does.
    struct Behind {
        bool shown = false; // the card draws it (or its last one: a third press goes behind the second)
        bool over = false;  // nothing more of what waits is shown until the replay
        bool down = false;
        size_t taken = 0;   // so many of heldPointer_ are in it
        ElasticPath path;
        std::vector<SymCopy> mirrors;
        glm::vec3 center{0.0f}, target{0.0f};
        float radius = 0.0f;
        Uint64 at = 0; // pressed
    } behind_;
    std::shared_ptr<const PressTool> elasticTool_; // what took the drags when the last one on the card began
    void behindFollow(); // per frame, before buildGhost
    bool behindPress(const HeldPointer& h);
    void behindMove(const HeldPointer& h);
    void behindBack(); // dropped
    size_t behindShown_ = 0; // (tests: presses shown so)
    HeldPointer heldNow(HeldPointer::Kind kind, float x, float y, float dx = 0.0f, float dy = 0.0f, Uint8 button = 0, bool fromPen = false) const;
    void applyHeld(const HeldPointer& h);
    bool holdingPointer_ = false;
    bool viewWhileHeld_ = false; // ... and the view is being turned, or a cut's shape drawn, meanwhile: this drag is not held
    bool heldButtonDown() const;
    std::optional<GizmoHandle> heldHandle_; // gizmoHandleAt while a held press is replayed
    bool pictureEnds_ = false; // in screenFirstRelease()
    std::optional<CanvasRect> pictureLiftCanvas_; // the canvas as the pen came up: a window resized since is not where the waiting dabs were drawn
    bool pictureLiftWaits_ = false; // the pen is up, dabs of its stroke on the picture are still to be placed: the stroke ends with the last
    struct { double worst = 0.0, sum = 0.0; int times = 0; size_t strokes = 0, dabs = 0, most = 0; } pictureHanded_; // what handing the waiting strokes to the card cost while one catches up after a turn, ms (log)
    bool pictureLiftTurned_ = false; // ... and the view has been turned since: its picture is gone, the turned view shows the dabs there are
    bool drainNextFrame_ = false; // the stroke ended: the queue runs next frame (a stroke's end and a press are both long)
    static constexpr const char* kHeldPress = "(stroke)";
    static constexpr const char* kOrInvert = "(or invert)"; // an argument of a hide box waiting in drainQueue_: one that holds nothing inverts the visibility (facegroupMouseUp)
    static constexpr const char* kHeldSave = "(save)"; // a Save (its path) waiting in drainQueue_: saveProjectTo runs it whole, after the strokes
    void replayHeldPointer();
    bool strokeDraining() const;
    // Something Undo can take back: a stroke still being placed counts (the first one has no step in the history yet).
    bool undoAvailable() const { return doc_.undo.canUndo() || strokeDraining() || (polyMode_ && polySelHistory_.canUndo(doc_)); }
    // (an undo that waits for the stroke counts: a redo pressed right after it waits behind it)
    bool undoWaits() const { return std::any_of(drainQueue_.begin(), drainQueue_.end(), [](const auto& q) { return q.first == "undo"; }); }
    bool redoAvailable() const { return doc_.canRedo() || screenFirstCanRedo() || undoWaits() || (polyMode_ && polySelHistory_.canRedo(doc_)); }
public:
    bool solverStuck() const { return solverStuck_; }
    void runInteractive(const std::function<void()>& run) { // a menu item: as a shortcut (drainQueue_)
        ++interactiveCommand_;
        run();
        --interactiveCommand_;
    }
private:
    void runDrainQueue();
    bool heldPressWaitsForFrame();
    bool heldPressWaited_ = false; // the press at the head of the queue has had its frame
    bool settling_ = false;        // inside settleStrokes: no frame is drawn before it returns
    int heldPressFrames_ = 0;      // (tests: held presses that waited for one)
    // A panel ended the stroke itself (endStroke): what waited for it has nobody else to run it.
    bool queueLeftBehind() const { return !drainQueue_.empty() && !strokeDraining() && !doc_.sculptor.strokeActive(); }
    bool saveQueued() const;
    // A stroke is being drawn or is not whole on the mesh. The sculptor alone doesn't know: between two strokes painted on the picture, one on the mesh and the next
    // waiting for the card, none is active there, with a third under the pen.
    bool strokeInHand() const { return doc_.sculptor.strokeActive() || screenFirst_ == ScreenFirst::Painting || !pictureStrokes_.empty(); }
    bool strokesWaiting() const { return strokeDraining() || !drainQueue_.empty(); }
    // Every stroke drawn so far is on the mesh and in the undo history when this returns, and what was queued behind them has run.
    // Whatever writes the document to a file or another app goes through here first (runCommand does): never a model half done.
    // False: the solver made no progress for a minute (or nothing could end them). Then nothing was touched, and nothing may be written.
    bool settleStrokes();
    // Work a file doesn't hold: also a stroke still drawn, waiting or being solved, which doc_.dirty() doesn't know yet.
    bool unsaved() const;
    void askUnsaved(std::function<void()> action); // confirmDiscard, also in a test: asks when something is unsaved, else runs it
    bool solverStuck_ = false;         // settleStrokes gave up on a batch that never ended, and none has ended since
    Uint64 saveQueuedNs_ = 0;          // since when a Save waits for the strokes; 0 = none, or said already
    std::string notSavedOver_, notSavedKept_; // the "Not Saved" box: the project file that is held, and where the new version is
    bool runningQueue_ = false;        // inside runDrainQueue's list
    std::function<void()> afterQueue_; // what a queued Save goes on with (Quit, Open): once the queue it was in has run
    std::string drainStatus() const;
    std::mutex uiFileMutex_;
    std::vector<std::pair<int, std::string>> uiFiles_; // (kind, path) from file dialogs
    // ---- end Help/Console/Config (C) ----

    // ---- User Guide (G): Help > User Guide, the embedded docs/guide reader ----
public:
    UserGuide& guide() { return guide_; }

private:
    friend class UserGuide; // reads the UI scale, writes the status line
    UserGuide guide_;
    // ---- end User Guide (G) ----
    // ---- Transform gizmo (Gizmo.cpp, core/MeshTransform.h): W Move, E Scale, R Rotate, Shift+W All, Q back to Draw ----
public:
    enum class GizmoMode { Off, Move, Scale, Rotate, All }; // All: every handle at once
    enum class GizmoHandle {
        None,
        MoveX, MoveY, MoveZ,       // axis arrows
        PlaneYZ, PlaneXZ, PlaneXY, // plane squares (named by the plane they move in)
        MoveView,                  // the centre ring: free move in the view plane
        RotateX, RotateY, RotateZ, RotateView,
        ScaleX, ScaleY, ScaleZ, ScaleUniform,
        Count
    };

private:
    void registerGizmoActions();
    void setGizmoMode(GizmoMode mode);
    bool gizmoActive() const { return gizmo_.mode != GizmoMode::Off; }
    bool gizmoMouseDown(float x, float y, SDL_Keymod mod); // true if it took the click
    void gizmoDragTo(float x, float y);
    void flushGizmoDrag(); // the newest pointer position of a drag, once a frame (gizmo_.pending)
    void gizmoRelease();
    std::string gizmoScaleEdit(float s);                        // Ctrl+drag Scale: clip / inflate at drag amount s; the readout
    bool gizmoCancel(); // Esc during a drag: put back, no undo step (Gizmo.cpp)
    // The Parts a drag moves by the gizmo's matrix (gizmo_.gpu: their vertices move at the release), with that matrix.
    std::vector<std::pair<uint32_t, glm::mat4>> gizmoMatrixDrags() const;
    // Where the scene draws Part `index` (its transform), with a whole-Part Gizmo drag drawn by the GPU (gizmo_.gpu).
    glm::mat4 gizmoDrawnTransform(int index) const;
    void drawGizmo();          // the handles over the canvas, and the Transform gizmo panel
    void drawGizmoPanel();
    void drawGizmoContents(bool compact); // Transform palette > Transform gizmo and the floating panel
    uint64_t gizmoMaskKey() const;
    void updateGizmoPivot();   // follows the moving part's centre until the pivot is placed
    void resetGizmoPivot();
    void setGizmoPivotKind(int kind);      // the pivot menu (Gizmo.cpp)
    void resetGizmoOrientation();         // back to the world axes (or the surface's), the pivot stays
    void placeGizmoPivot(const glm::vec3& at); // the pivot there, kept (not following the centre) until a new mask, Part or Reset
    void snapGizmoPivot(const RayHit& hit, int part);
    void applyGizmoNumbers();  // the panel's Move / Rotate / Scale fields, as a transform command
    glm::mat3 gizmoFrame() const;
    float gizmoWorldSize() const; // world length of an axis arrow (constant on screen)
    float gizmoRadius() const;    // an arrow's length / the rings' radius on screen at UI scale 1 (105 px x Gizmo handle size)
    void drawGizmoLook(const char* idSuffix); // Handle size, Line weight, Opacity, Fade while dragging, Reset (Draw > Camera and the Gizmo panel)
    bool gizmoProject(const glm::vec3& p, ImVec2& out) const; // false behind the camera
    bool partProject(const glm::vec3& p, ImVec2& out) const;  // a point of the active Part's mesh
    GizmoHandle gizmoHandleAt(float x, float y) const;
    gizmo_all::Screen gizmoAllScreen() const; // All mode's handles on screen (app/GizmoAll.h picks among them)
    bool gizmoHandleScreen(GizmoHandle h, ImVec2& out) const; // a point to grab handle h (UI tests)
    bool gizmoDepthArrow(int axis, glm::vec2& from, glm::vec2& to) const; // an axis at the viewer: its stand-in arrow (Move / Scale)
    bool gizmoEdgeOnRingScreen(int axis, ImVec2& out) const;  // a point on All mode's faded ring about that axis (UI tests)
    std::vector<int> gizmoTargets() const; // Parts a drag transforms (the active one, or All)
    void gizmoAfterUndo(bool redo);        // the gizmo goes back (or forward) with its own steps
    glm::mat3 gizmoRestFrame() const; // the axes a drag starts from: placed surface, else the selection's normal, else world
    void rememberGizmoStep(const glm::vec3& before, const glm::mat3& frameBefore, bool surfaceBefore, bool placedBefore = true);
    struct GizmoState {
        GizmoMode mode = GizmoMode::Off;
        glm::vec3 pivot{0.0f};
        bool pivotPlaced = false;   // Alt+drag, snap or a drag moved it: stop following the centre
        int pivotKind = 0;          // the pivot menu (PivotKind): Unmasked centre, Centre of mass, Masked centre, Mask border centre; kept for the session
        bool surfaceBeforeTurn = false; // Surface orientation was on when the gizmo was first turned by hand
        bool turned = false;        // Alt+drag an axis (or a ring) turned the gizmo by hand: "Reset gizmo orientation" shows while it is
        bool orientSurface = false; // axes from the surface the pivot was snapped to (else world)
        glm::mat3 frame{1.0f};      // the surface axes (turn with rotations)
        bool polyLocal = true;      // Polygon mode: the axes follow the selection's average normal (else world)
        std::string mirrorNote;     // Polygon mode, symmetry on: "2 mirror partners not found: " leads the status after a drag
        glm::mat3 selFrame{1.0f};  // ... that frame in the scene (updateGizmoPivot), identity when not in use
        bool selFrameOn = false;
        bool useMask = true, all = false, folder = false; // folder: the active Part's folder moves together (#96)
        bool duplicated = false;    // the drag in progress began with a copy (a click that moves nothing takes it back)
        bool duplicate = false;     // every drag copies the unmasked part first (Ctrl+drag does it once; for touch and pen)
        float falloff = 0.0f;       // fraction of the size (core/MeshTransform.h)
        bool snapNext = false;      // "Pivot to Surface": the next click on the model places the pivot
        uint64_t centreKey = ~uint64_t(0), maskKey = 0;
        std::optional<uint64_t> shownAt; // while strokes on the picture are being laid: the undo revision the centre is of. It stays where it is shown
        uint32_t poseSession = 0;   // Part::id of the Pose Mesh while Pose all Parts edits it (0: none): the Gizmo stays where it was put
        GizmoHandle hover = GizmoHandle::None;
        float alphaNow = 1.0f;      // the opacity the handles were drawn with last frame (Opacity x the drag fade; UI tests)
        int edgeOnHint = -1;        // All: the axis whose faded ring the pointer rests on (its status hint is shown once)
        // The drag in progress.
        GizmoHandle handle = GizmoHandle::None;
        bool pivotOnly = false;     // Alt: move the pivot / turn the axes, not the model
        // A scale ball's modifiers (wacom on Discord): Alt scales from the opposite side (it stays put), Ctrl clips flat
        // from the ball's end (Ctrl+Alt: from the far end), Ctrl+Shift (any scale handle) inflates along the normals.
        enum class ScaleKind : uint8_t { Plain, OneSide, Clip, ClipFar, Inflate } scaleKind = ScaleKind::Plain;
        glm::vec2 extent{0.0f};     // OneSide / Clip: how far what moves reaches along the axis at the press (world, lo / hi)
        double hoverSince = 0.0;    // ImGui time the pointer has rested on `hover` since (its tooltip waits a moment)
        glm::vec3 startPivot{0.0f};
        glm::mat3 startFrame{1.0f};
        glm::vec3 grab{0.0f};       // where the drag started on the handle's line / plane
        glm::vec3 grabDir{0.0f};    // rotation: the start direction in the ring's plane
        ImVec2 startMouse{0, 0};
        float lastAngle = 0.0f, angle = 0.0f; // rotation: unwrapped, so a drag can go past 180 degrees
        bool tangent = false;                 // a ring seen edge-on turns with the drag along its tangent
        ImVec2 tangentDir{0, 0};
        bool depth = false;                   // All: an axis at the viewer moves / scales with the drag along its screen diagonal
        ImVec2 depthDir{0, 0};
        float depthSign = 1.0f;               // (+1: that direction is toward the viewer along the axis)
        glm::vec3 surfaceNormal{0, 1, 0};     // at the last snap (Surface orientation)
        bool pendingSnap = false;             // Alt+press on the model: a click (no drag) puts the pivot there
        RayHit snapHit;
        int snapPart = -1;
        MeshTransform current;
        std::vector<int> parts;
        std::vector<TransformSession> sessions;
        // A dense mesh moved as a whole (TransformSession::wholeRigid, not shared, even scale): while dragging, its
        // vertices stay and the Part is drawn moved by `gpuModel` (one matrix, nothing uploaded); the release bakes
        // the transform into the vertices, as the per-frame path would have. Parallel to sessions.
        std::vector<uint8_t> gpu;
        glm::mat4 gpuModel{1.0f}; // the drag's world matrix (MeshTransform::matrix)
        float gridSize = 0.0f;    // the size of what moves, for Shift snapping (read once per drag)
        // In the app's loop the pointer's samples only note where it is; the drag follows the newest once a frame
        // (every apply starts from the originals, so the skipped ones changed nothing).
        bool pending = false;
        ImVec2 pendingAt{0, 0};
        // Linked copies (#94) the drag moves as a whole (partMovesWhole), and their transforms when it began.
        std::vector<int> wholeParts;
        std::vector<glm::mat4> wholeStart;
        std::string readout;        // shown beside the gizmo while dragging ("Rotate 45")
        // Where the gizmo was before and after each of its undo steps (active Part, by undo depth).
        struct Step {
            uint32_t part = 0;
            size_t depth = 0; // UndoStack::undoCount() right after the step
            glm::vec3 before{0.0f}, after{0.0f};
            glm::mat3 frameBefore{1.0f}, frameAfter{1.0f};
            bool surfaceBefore = false, surfaceAfter = false;
            bool placedBefore = true; // the pivot was placed (else it followed the centre) before the step
        };
        std::vector<Step> undoSteps, redoSteps;
        // Numeric entry (the panel): applied as one transform about the pivot.
        float move[3] = {0, 0, 0}, rotate[3] = {0, 0, 0}, scale = 100.0f;
    } gizmo_;
    // ---- end Transform gizmo ----
    // ---- Classic sculpting keys (Input.cpp, docs/guide/quick-tour.md) ----
    // Preferences > Input (the classic or SculptForge key style), the Space QuickMenu, the intensities and
    // Falloff (U / I / O), the classic mask and face group keys, Shift-constrained straight strokes and the
    // Shift+click, release Shift, drag roll.
    void registerInputActions();
    void registerLibraryActions(); // the Library's and pickers' actions (LibraryBrowser.cpp)
    void applyInputStyle(); // the style's default shortcuts (1-0 brushes or 9 QuickSave; I = RGB or Intensity)
    bool classicStyle() const { return uiPrefs_.inputStyle == 0; }
    bool blenderStyle() const { return uiPrefs_.inputStyle == 2; }
    bool mayaStyle() const { return uiPrefs_.inputStyle == 3; } // #32: Alt+left/middle/right orbit/pan/zoom
    bool mayaNavigationDown(Uint8 button);
    void setInputStyle(int style);
    // ---- Blender style (Input.cpp) ----
    // Middle-drag orbits (Shift pans, Ctrl zooms), Alt+left-drag emulates the middle button (pens), Ctrl inverts
    // a stroke, M toggles the mask brush, and Blender's sculpt-mode letters pick brushes. The numpad views work in
    // every style. Import Blender keymap reads a keymap exported from Blender (BlenderKeymap.h).
    void registerViewActions();
    void viewAxis(float yawDegrees, float pitchDegrees); // Numpad 1 / 3 / 7: orthographic until turned
    // Saved views (View > Views): named cameras, kept in the project (projectSettings "views").
    struct SavedView {
        std::string name;
        Camera camera;
    };
    std::vector<SavedView> savedViews_;
    int lastSavedView_ = -1; // Numpad 0 restores it
    char savedViewName_[48] = "";
    void saveView(const std::string& name = {}); // a free name ("View 3") when empty; the same name replaces
    void restoreView(int index);
    void renameView(int index, const std::string& name);
    void updateView(int index); // the saved view takes the current camera
    void deleteView(int index);
    void recallViewSlot(int slot); // keys 1-9: the Nth saved view, where those keys are free (applyInputStyle)
    void lookThreeQuarterView();
    void applyViewSlotKeys(); // keys 1-9 for the saved views, where the style leaves them free
    void setEmulateNumpad(bool on);
    void drawLensControls(); // Palettes.cpp: the lens in mm, shared by Draw > Camera and View
    // Silhouette view (PanelSilhouette.cpp): a floating window, nothing rendered while it is closed.
    bool showSilhouette_ = false;
    int silhouetteSource_ = -1; // -1: the main view; else a saved view
    bool silhouetteFlip_ = false, silhouetteInvert_ = false;
    unsigned silhouetteTex_ = 0;
    int silhouetteW_ = 0, silhouetteH_ = 0;       // the picture's size
    int silhouetteWantW_ = 256, silhouetteWantH_ = 256; // what the window has room for (drawSilhouette)
    uint64_t silhouetteKey_ = 0;
    double silhouetteAt_ = 0.0;
    int silhouetteRenders_ = 0; // (tests: how often it rendered)
    float silhouetteCoverage_ = 0.0f; // the share of the picture the outline covers (tests)
    Camera silhouetteView() const;
    void updateSilhouette();
    void drawSilhouette();
    void clearSilhouette();
    void drawViewsSection(); // Palettes.cpp, in View
    void viewOrbitStep(float yawDegrees, float pitchDegrees);
    void keyNavStep(const std::string& id);   // notes a press of a pan or zoom key
    int measureKeyNavStep(bool& draw); // --measure-key-nav, once a loop pass: -1 running, else the exit code
    void updateKeyNav(float dt);              // once a frame: the held ones keep moving the view
    void frameActivePart(bool tight = false); // (tight: the outline fit, frameSilhouette)
    void noteViewInsideAnotherPart();                // after Frame: the camera sits inside another Part (an eye in its head)
    void notePressOnAnotherPart(float x, float y);   // a press the brush ignored because another Part is under it
    uint64_t pressHintKey_ = 0;                      // ... (active Part id << 32 | the other's) it last said, and when:
    Uint64 pressHintNs_ = 0;                         //     once per pair per half minute, orbiting over Parts is normal
    void frameKeyPress(); // F: the active Part, twice quickly the scene (Classic sculpting keys, several Parts)
    Uint64 lastFrameKeyNs_ = 0;
    // A second F within 1.5 s with the camera where the first left it frames the same target with half the margin; the
    // third goes back to the normal one (frameKeyPress).
    Uint64 lastFrameNs_ = 0;
    int framePresses_ = 0;
    glm::vec3 frameSeenTarget_{0.0f};
    float frameSeenDistance_ = 0.0f;
    glm::quat frameSeenOrientation_{1.0f, 0.0f, 0.0f, 0.0f};
    void originMove(const char* which); // Gizmo Origin tools (Gizmo.cpp)
    // Focus Detail (prototype, FocusDetailApp.cpp): open a .sfdetail file; once a frame, the camera and brush.
    bool openFocusDetail(const std::string& path); // false: refused (status_ says why)
    void updateFocusDetail(float heightPx = 0.0f); // (0: the canvas's)
    glm::vec3 focusBrushPos_{0.0f}, focusBrushVel_{0.0f};
    float focusBrushRadius_ = 0.0f;
    double focusBrushTime_ = 0.0;
    bool focusBrushValid_ = false;
    SDL_Keymod blenderMods(SDL_Keymod keyboard) const; // Ctrl -> Alt (invert), the mask brush -> Ctrl (mask)
    bool maskBrushActive() const;
    void toggleMaskBrush();
    void hideGroupUnderCursor(bool isolate);
    void importBlenderKeymapDialog();
    bool importBlenderKeymap(const std::string& path);
    void drawInputStyleRow(float width = -1.0f); // the three styles (Preferences > Input, Controls)
    struct MaskBrush {
        bool on = false;
        BrushType brush = BrushType::Standard; // what was picked when M was pressed: picking another brush ends it
        int custom = -1;
        bool paint = false;
    } maskBrush_;
    bool autoOrtho_ = false; // an axis view switched to orthographic; orbiting goes back to perspective (Blender)
    // while Ctrl is held the brush is the mask brush, with Ctrl+Shift the selection (hide) brush. The shelf
    // tiles show it, and the Brush / Stroke pickers opened then pick among those brushes (PanelMasking.cpp).
    enum class HeldBrush { None, Mask, Select };
    HeldBrush heldBrush() const;
    struct HeldBrushItem {
        const char* action; // "mask.lasso": the Tool > Masking / Visibility button it stands for
        const char* brush;  // MaskLasso
        const char* stroke; // Lasso
        const char* icon;
        SelectShape shape;
    };
    static std::vector<HeldBrushItem> heldBrushItems(HeldBrush held);
    const HeldBrushItem* heldBrushCurrent(HeldBrush held) const; // the one picked now
    bool drawHeldBrushGrid(HeldBrush held, bool strokes, int columns); // the picker's grid; true when one was picked
    // How many tiles a row of the held-brush picker holds: the longest row of the live list (the Cut shapes have a row of their
    // own), at most what fits `availW` px; wider lists wrap. The picker's width and the grid both follow it.
    static int heldBrushColumns(HeldBrush held, float tile, float availW);
    int heldTiles_ = 0, heldTilesOutside_ = 0; // the last grid drawn: its tiles, and those not wholly inside its window (UI tests)
    void drawHeldBrushIcon(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* icon, bool select); // shelf tiles (Shell.cpp)
    void drawInputSection(); // Preferences > Input
    void drawCursorSection(); // Preferences > Cursor (Input.cpp)
    // Viewport hints (U11, Config.cpp): a note over the 3D view with Don't show again, `top` its top edge in
    // pixels; Preferences > Hints lists them. hintShown: not hidden by either.
    bool hintShown(const char* id) const;
    // `actionLabel` adds a button before Don't show again: it runs `action`.
    void drawViewportHint(const char* id, const char* text, ImU32 colour, float top, const char* actionLabel = nullptr,
                          const std::function<void()>& action = {}, bool anchorBottom = false); // (anchorBottom: `top` is the line's bottom edge, a wrapped hint grows upward)
    // Symmetry is on and the active Part sits off its mirror plane (a Part appended beside the model): a note with a
    // Centre on origin button, a few seconds, once per Part (PanelParts.cpp).
    void drawSymmetryOriginHint();
    std::map<uint32_t, double> symmetryHintStart_; // Part id -> when its note first showed (session)
    bool symmetryOffPlane_ = false;
    void drawSymmetryLine(); // View > Show symmetry line (PanelParts.cpp): the mirror planes on the active Part
    const AABB& symmetryBounds();                                // the active Part's, for the two above (measured once per change)
    std::array<uint64_t, 3> symmetryBoxKey_{~uint64_t(0), 0, 0}; // (undo revision, active Part, vertices) of symmetryBox_
    AABB symmetryBox_;
    int symmetryLinesDrawn_ = 0; // planes drawn last frame (--ui-test symmetry_lines_drawn)
    // A short note over the 3D view for a key that found nothing to act on (C with nothing under the pointer): the status
    // bar's message is small and elided in a narrow bar, and was missed. It also goes to the status bar.
    void toastInViewport(const std::string& text, double seconds = 3.5);
    // A note at the bottom of the 3D view with an Undo button, for a change that is one click and easy to hit by accident (a palette taken out of
    // its tray): Undo runs `undo` and closes the note; it closes by itself after a while, or when another note replaces it (Config.cpp).
    void showUndoNote(const std::string& text, std::function<void()> undo, double seconds = 8.0);
    void drawUndoNote();
    struct UndoNote {
        std::string text;
        double until = 0.0;
        std::function<void()> undo;
    } undoNote_;
    void drawViewportToast();
    // Draw > Camera > Screencast keys (ScreencastKeys.cpp): every input event goes through screencastEvent (before the UI sees
    // it), drawScreencastKeys stacks what is pressed in the canvas corner.
    void screencastEvent(const SDL_Event& e);
    void drawScreencastKeys();
    ScreencastKeys screencast_;
    std::string viewportToast_;
    double viewportToastUntil_ = 0.0;
    bool cleanViewJob_ = false; // a job ran in Clean view last frame (drawViewportToast)
    std::string jobToast_;       // its status, a line of its own under the toast (Clean view hides the status bar)
    double jobToastUntil_ = 0.0;
    int viewportToastTexts_ = 0; // texts the toast has shown (UI tests: a job's progress changes on it)
    void drawHintsSection();
    // Intensity (0-100 on screen): Smooth's own while Shift is held or Smooth is the brush.
    void drawZIntensitySlider(const char* id);
    // The value every Intensity slider sets (top bar, Draw palette, Quick Menu, U): Smooth's own, the Paint brush's
    // Colour intensity (#164: painting reads it, so in Paint mode Intensity is how strongly paint colours), or the
    // sculpt Intensity.
    float& intensityValue(bool smooth) { return smooth ? smoothStrength_ : paintMode_ ? rgbIntensity_ : strength_; }
    // What the running stroke sculpts with: Smooth's own Intensity when it smooths (Shift held at the press, #180),
    // else the brush's (the Shift / Ctrl brush's own, ModifierBrush.cpp). Every stroke type reads this, none reads strength_ itself.
    float strokeIntensity() const { return strokeBrush_ == BrushType::Smooth ? smoothStrength_ : strokeStrength(); }
    void openQuickMenu();
    void quickMenuKeyUp();   // Space released: a hold closes the menu, a tap leaves it open
    // A right click on the canvas (pressed and let go without moving past kRightClickSlop) opens the QuickMenu
    // there (#22); a right drag navigates as before. Preferences > Input > Right click opens the
    // QuickMenu (uiPrefs_.rightClickQuickMenu).
    void rightClickRelease();
    void drawQuickMenu();
    void groupMasked();      // Ctrl+W
    // Straight strokes: Shift pressed after a stroke started constrains it to a line from where Shift went down,
    // snapped to 45 degree steps on screen. Returns the point to draw towards.
    glm::vec2 constrainStroke(float x, float y);
    float smoothStrength_ = 0.5f; // Smooth's own Intensity (Shift+stroke, or the Smooth brush)
    std::string inheritedAlpha_; // the live brush's alpha taken over from the brush before it (BrushToolSettings::inheritedAlpha)
    bool accumulate_ = true; // Brush > Accumulate (this brush's own, kept in BrushToolSettings; off: DabParams::accumulate)
    bool smoothKeepVolume_ = false; // Brush > Smooth keeps volume: a Taubin smooth instead of the plain one (#40)
    bool smoothGroupBorders_ = false; // Brush > Smooth face group borders only: straightens the borders (#81)
    // the classic alternate smooth (#40): a stroke begun with Shift held that lets go of Shift while still pressing
    // smooths the other way (keeping the volume, or plainly when Smooth keeps volume) for the rest of the stroke.
    bool strokeAltSmooth_ = false;
    float rgbIntensity_ = 1.0f;   // paint strength (Colour intensity, 100 by default)
    uint8_t paintBlend_ = 0;      // the brush's Blend mode (core/PaintLayer.h: a BlendMode, or kBrushBlendErase); kept per brush
    bool frontHeldToasted_ = false; // this Move stroke already said Front faces only is holding part of the surface (press or a long pull)
    std::bitset<64> frontHeldHinted_; // brushes that told this session that Front faces only is holding their grab still (press)
    float focalShift_ = 0.0f;     // -1..1 (Falloff -100..100)
    // Per-brush settings (#78, BrushSettingsUi.cpp, core/BrushSettings.h): each frame, a brush switch stores the
    // brush left and brings back the picked brush's own Size, Intensity, Falloff, Colour intensity, stroke and
    // alpha. Save Brush Settings writes them (<app data>/brush-settings.json) so they load at startup; Reset Brush
    // to Default puts back the shipped values. Off in demo videos and benchmarks (their scripts set every value).
public:
    std::string currentBrushKey() const; // "builtin:Clay", "custom:Clay Slab"
    // Brush thumbnails with the brush's own alpha and stroke type (#208): the live settings for the brush in use, else
    // what it used this session or saved; a brush with no alpha gets the plain thumbnail.
    ImTextureID brushThumbnail(int brushType);
    ImTextureID recipeThumbnail(const BrushRecipe& recipe);
    void regenerateBrushThumbnail(int brushType);
    void regenerateRecipeThumbnail(const BrushRecipe& recipe);
    BrushToolSettings liveBrushSettings() const;
    bool thumbnailLook(const std::string& key, BrushToolSettings& out) const;
    void applyBrushSettings(const BrushToolSettings& s);
    void saveBrushSettings();  // Brush > Save Brush Settings
    void keepAlphaOptions();
    void keepPickedAlpha();    // a picture alpha picked is kept for this brush at once (no Save Brush Settings needed)
    void resetBrushSettings(); // Brush > Reset Brush to Default
    void setShareBrushSize(bool on);
    const BrushSettingsStore& brushSettingsStore() const { return brushSettings_; }

private:
    void initBrushSettings();
    void syncBrushSettings(); // every frame, outside strokes
    bool alphaIsBrushsOwn(const std::string& key, const BrushToolSettings& s) const; // an alpha a custom brush brought with it
    void recipeAlpha(BrushToolSettings& s) const; // the active recipe's own alpha (brush packs) into `s`
    void recipePenPressure(BrushToolSettings& s) const; // the active recipe's own pen pressure (#122) into `s`
    void shippedPenPressure(); // the current brush's own pen pressure, as shipped (or its recipe's)
    void registerPenPressureCommand(); // brush_pen_pressure (#122)
    void registerAutoMaskCommand();    // brush_auto_mask (PanelAutoMask.cpp)
    void drawAutoMaskSection();        // Sculpt > Brush > Auto-masking
    void syncAlphaTile();     // the brush's Tile onto the current alpha
    void registerPaintBlendCommand(); // brush_paint_blend
    void registerAlphaOptionsCommand(); // brush_alpha_options (#76) and brush_alpha_pool
    void registerAlphaPoolCommand();    // brush_alpha_pool
    void drawAlphaPool();               // the Alpha palette's Pool row (PanelBrushes.cpp)
    std::string brushSettingsPath() const;
    BrushSettingsStore brushSettings_;
    std::string brushSettingsKey_; // the brush the live values belong to
    bool brushSettingsOn_ = true;
    struct QuickMenu {
        bool open = false;
        ImVec2 at{0, 0};
        double openedAt = 0.0;  // seconds (a short press is a tap)
        bool keyHeld = false;   // Space is still down
        bool untilLeave = false; // Space let go over the menu: it closes when the pointer leaves it
        int openedFrame = -1;
    } quickMenu_;
    // ---- Packs and macros (PanelPacks.cpp, core/Pack.h, core/Macro.h, #20) ----
    // Library > Packs: install (a review screen first: what's inside, the license, the author), list, switch on and
    // off, remove, and New Pack. Pack items join the brush, alpha, Lit Sphere, Material Recipe, keymap, pie menu and
    // macro lists tagged with the pack's name. Macros: Record (the commands run between Start and Stop), the
    // editor (plain text, checked as you type), and one action per macro ("macro.<pack or user>.<name>") for F3, keys
    // and pie menus. A macro shows its whole command list and asks before it first runs (again after it changed).
public:
    void drawPacksTab(float height);                // Library > Packs (Library.cpp)
    double packsTestValue(const std::string& name) const; // NaN: not a pack value (UiTest.cpp)
    void packDialogAnswered(std::string path);      // thread-safe: a pack or macro file dialog's answer
    void reviewPackFile(const std::string& path);   // File > Install Pack, a dropped .sfpack: the review screen
    const std::vector<PackContentItem>& packAlphas() const { return packs_.alphas; }
    const std::vector<PackContentItem>& packMaterials() const { return packs_.materials; }

private:
    void registerPackActions();
    void refreshPacks();        // after an install, removal or switch: brushes, VDMs, Lit Spheres, recipes, macros
    void refreshMacroActions(); // one action per macro
    void loadPackLitSpheres();
    void drawPacksUi();         // the review screen, New Pack, the macro confirmation and the macro editor
    // Forge Notes (PanelForgeNotes.cpp, core/ReviewPack.h): File > Export Forge Notes writes the offline page a client
    // marks up; File > Import Forge Notes shows what comes back (forge-notes.json) as an overlay on the viewport and a
    // panel with its views, pins and threads. It never touches the mesh. Play notes flies from view to view.
public:
    void openForgeNotesExport();
    void importForgeNotes(const std::string& path);
    void exportForgeNotesTo(const std::string& folder);
    bool forgeNotesLoaded() const { return forgeNotes_.loaded; }
    void playForgeNotes(bool on);
    void stepForgeNotes(int delta); // the next / previous stop while playing (arrow keys)
    double forgeNotesTestValue(const std::string& name) const; // NaN: not a Forge Notes value (UiTest.cpp)
private:
    void drawForgeNotesExport();
    void drawForgeNotesWindow();
    void drawForgeNotesOverlay();
    void updateForgeNotes(float dt); // camera flights and Play notes, once a frame
    bool forgeNotesKey(int key);     // arrow keys / Space / Esc while playing; true = used
    void forgeNotesFly(const glm::vec3& target, float yaw, float pitch, float distance, float fovY);
    void forgeNotesFlyToPoint(const glm::vec3& p);
    void forgeNotesShowStop(int stop);
    struct ForgeNotesUi {
        // Export
        bool exportOpen = false;
        char title[200] = "";
        char artist[120] = "";
        char notes[4000] = "";
        int previewK = 200;  // preview triangles, thousands
        bool fullModel = false;
        bool stills = true;
        int look = 0; // the page's first look: 0 clay, 1 lit, 2 gold
        std::string comparePath; // before / after: an earlier version, "" = none
        std::string logoPath;    // the page header's logo, "" = none
        char compareLabel[80] = "";
        std::string lastFolder, lastPage;
        // Imported
        bool loaded = false, show = true, windowOpen = false, dirty = false;
        ReviewFeedback fb;
        std::string path, error;
        size_t skipped = 0;
        int selectedPin = -1;
        // Flights and Play notes
        struct Fly {
            bool active = false;
            float t = 0.0f, seconds = 0.9f;
            glm::vec3 target0{0.0f}, target1{0.0f};
            float yaw0 = 0, yaw1 = 0, pitch0 = 0, pitch1 = 0, dist0 = 1, dist1 = 1, fov0 = 0.6f, fov1 = 0.6f;
        } fly;
        bool playing = false, paused = false;
        int stop = -1;         // the stop shown (views first, then pins outside every view)
        float stopTime = 0.0f; // seconds since it was reached (callouts animate in)
        std::vector<std::string> focus; // the stop's marks and pins (ids); empty = everything
        // Occlusion, per camera: a point is drawn faint when the model hides it.
        glm::mat4 visView{0.0f};
        std::vector<uint8_t> visible; // per sample, in draw order
    } forgeNotes_;
    void drawPackReview();
    void drawNewPack();
    void drawMacroConfirm();
    // Free memory before a big mesh (core/MemoryGuard.h): a command that would need more than is free asks first.
    // Returns true to go on now; false: the dialog is open and `proceed` runs on Continue.
    bool memoryAllows(const std::string& command, const Args& args, std::function<void()> proceed);
    void drawMemoryConfirm();
    struct MemoryConfirm {
        bool open = false;
        std::string what, message;
        std::function<void()> proceed;
    } memoryConfirm_;
    bool memoryConfirmed_ = false; // the next memoryAllows passes (Continue was pressed)
    void drawMacroEditor();
    void drawPackKeymapRows();  // Preferences > Input: the enabled packs' keymaps
    void pollPackDialogs();
    void openPackDialog(int kind, int pathKind = 0); // PackDialog, MacroPathKind
    void requestMacroRun(const Macro& m); // asks first unless this exact text was confirmed
    void startMacroRun(Macro m);          // asks for "?" files, then runs
    void runMacroNow();
    void toggleMacroRecording();
    void openMacroEditor(const std::string& name, const std::string& text, const std::string& path);
    bool applyPackKeymap(const std::string& file);
    void openNewPack();
    void writeNewPack(const std::string& path);
    std::string macroProjectDir() const; // the saved project's folder ("" when the scene isn't a saved project)
    enum PackDialog { kPackDialogNone, kPackDialogInstall, kPackDialogSave, kPackDialogMacro };
    struct NewPackItem {
        PackItemType type = PackItemType::Brush;
        std::string label, file, name; // name: the file name in the pack
        std::vector<uint8_t> data;     // made in memory (pie menus, the keymap, the current Fill layers)
        bool on = false;
    };
    struct PacksUi {
        std::vector<InstalledPack> installed;
        std::vector<PackContentItem> alphas, materials, keymaps, pieMenus;
        std::vector<int> litspheres; // Lit Sphere indices the packs added (removed again on a refresh)
        std::unique_ptr<PackReview> review;
        std::string reviewError, reviewPath;
        bool reviewOpen = false;
        std::string expanded; // the pack id whose details show
        bool newOpen = false;
        char id[65] = "", name[65] = "", version[33] = "1.0", author[65] = "", license[65] = "CC-BY-4.0";
        char description[1001] = "";
        bool insider = false;
        std::vector<NewPackItem> candidates;
        std::string newError;
        std::mutex mutex;          // the dialog answer arrives on another thread
        std::string answer;
        bool answered = false, answerCancelled = false;
        int dialog = kPackDialogNone; // what the open dialog is for
    } packs_;
    // Sandboxed plugins (PanelPlugins.cpp, core/Plugin.h).
    void refreshPlugins();
    const InstalledPlugin* findPluginUi(const std::string& key) const;
    void openPlugin(const std::string& key);
    void startPluginRun(const InstalledPlugin& p);
    void pollPluginRun();
    void drawPluginButtons(const std::string& packId, bool endLine = true); // "" = every plugin
    void drawDeformPlugins();                          // Tool > Reshape > Plugins
    void drawPluginWindow();
    struct PluginsUi {
        std::vector<InstalledPlugin> list;
        std::string open;                                   // the plugin window's plugin (key), "" = closed
        std::map<std::string, std::vector<double>> values;  // parameter values by plugin key
        // The run on a worker: input copied on the UI thread, output committed there once `done`.
        std::thread worker;
        std::atomic<bool> cancel{false}, done{false};
        bool running = false;
        std::string runKey, error;
        PluginInput input;
        PluginOutput output;
        PluginFailure failure = PluginFailure::None;
        std::chrono::steady_clock::time_point started;
        ~PluginsUi() {
            cancel = true;
            if (worker.joinable()) worker.join();
        }
    } plugins_;
    struct MacrosUi {
        MacroRecorder recorder;
        int runDepth = 0;          // > 0 while a macro runs: its commands aren't recorded or intercepted
        std::vector<Macro> list;   // the user's and the packs' (refreshMacroActions)
        bool confirmOpen = false;
        Macro confirm;
        bool editorOpen = false;
        char name[97] = "";
        std::vector<char> text = std::vector<char>(kMaxMacroFileSize + 1, '\0');
        std::string path;          // the file the editor saves to ("" = new)
        std::string check;         // the editor's validation line
        bool checkOk = false;
        std::string checkedText = "\x01";
        Macro running;             // waiting for its "?" files
        std::vector<MacroAsk> asks;
        std::vector<std::string> answers;
        bool waiting = false;
        int ran = -1;              // commands the last run ran (UI tests)
        bool lastOk = false, lastOneStep = false;
    } macros_;
    // ---- end Packs and macros ----
    // ---- Brush sets (PanelBrushSets.cpp, core/BrushSets.h, #143) ----
    // Named bottom shelves with their keys: switching swaps the shelf's brushes and the keys of the brushes on it in
    // one step (the Brush palette's Brush set menu, the bottom shelf's right-click menu, the command palette, the
    // brush_set command). Save Shelf as Brush Set keeps the current shelf and keys; sets live in the user library.
public:
    void drawBrushSetRow();  // the Brush palette's row: the set menu and Save
    void drawBrushSetMenu(); // the set list, Save, Delete (in a menu)
    const std::vector<BrushSet>& brushSets() const { return brushSets_.list; }
    int matchingBrushSet() const; // the set whose shelf is the bottom shelf now, or -1

private:
    void registerBrushSets();     // commands, actions, the sets, the active set's shelf back (initActions)
    void refreshBrushSets();      // reads the sets folder; one action per set
    void restoreBrushSet();       // the set last switched to (uiPrefs_.brushSet): its shelf, at start
    void syncShelfBrushActions(); // per frame: an action for each custom brush on the bottom shelf, so it can hold a key
    bool applyBrushSet(const std::string& name, std::string& message);
    bool saveShelfAsBrushSet(const std::string& name, std::string& message);
    bool deleteBrushSet(const std::string& name, std::string& message);
    template <class... A> void say(std::string& message, const char* english, A... args);
    void sayCounts(std::string& message, const char* english, const std::string& name, int brushes, int keys);
    void runBrushSetCommand(const std::string& command, const std::string& name); // then the status in the interface language
    void openBrushSetSave();
    void drawBrushSetSave(); // the Save Shelf as Brush Set window
    struct BrushSetsUi {
        std::vector<BrushSet> list;
        std::vector<std::string> shelfSeen; // the bottom shelf when its brushes' actions were last made
        bool saveOpen = false, saveFocus = false, deleteOpen = false;
        char name[65] = "";
        std::string error;    // why the last Save didn't work
        std::string shown;    // the last brush set step's result in the interface language (the status bar)
        std::string deleting; // the set Delete asks about
        std::string pending;  // a set's action ran: switched to at the start of the next frame
    } brushSets_;
    // ---- end Brush sets ----
    // ---- Radial menus (RadialMenu.cpp, core/RadialMenu.h, #45) ----
    // Up to eight pie menus of up to eight actions each. A menu's key (action radial.menuN, set in the keymap like
    // any other) or its mouse / pen button, held: the pie shows at the cursor, a flick toward a slot and letting go
    // runs that action. Tapped: the pie stays open; click a slot (or beside the pie, or Esc, to close it). Edited in
    // Preferences > Input > Radial Menus; saved automatically in ui.json ("radialMenus").
    enum class RadialHold { None, Key, Mouse, Pen };
    void registerRadialActions();
    void refreshRadialActions(); // the radial.menuN actions' labels follow the menus' names
    void applyRadialMenusJson(const Json& j); // ui.json's "radialMenus", checked against the registry
    void resetRadialMenus();
    static std::vector<RadialMenu> defaultRadialMenus();
    RadialVocabulary radialVocabulary() const; // what a menu read from a file may name
    bool radialSlotAction(std::string_view id) const; // an action a slot may run
    void openRadialMenu(int menu, RadialHold hold, int code);
    void closeRadialMenu() {
        radial_.menu = -1;
        radial_.hold = RadialHold::None;
    }
    void radialRelease();   // the key or button that holds the pie open was let go
    void runRadialSlot(int slot);
    bool radialMouseEvent(const SDL_Event& e); // true: the pie used the event (clicks while open, bound buttons)
    bool radialPenButton(int button, bool down, float x, float y);
    void penButtonsSync(SDL_PenInputFlags state); // lets go of buttons SDL no longer holds (Tablet.cpp)
    void radialKeyUp(SDL_Keycode key);
    int radialMenuForButton(RadialButton b) const; // -1: none
    PenAction penButtonAction(int button) const;   // Preferences > Tablet, unless a radial menu claims the button
    void drawRadialMenu();
    void drawRadialMenusSection(); // Preferences > Input > Radial Menus
    void exportRadialMenuDialog(int menu);
    void importRadialMenuDialog();
    bool exportRadialMenu(int menu, const std::string& path);
    bool importRadialMenu(const std::string& path);
    std::vector<RadialMenu> radialMenus_ = defaultRadialMenus();
    struct RadialOpen {
        int menu = -1;          // the open menu, or -1
        ImVec2 at{0, 0};        // its centre (the cursor when it opened)
        double openedAt = 0.0;  // seconds (a short press is a tap)
        RadialHold hold = RadialHold::None; // what holds it open; None: tapped open, stays until a click or Esc
        int code = 0;           // the held key (SDL_Keycode) or mouse / pen button
        int hover = -1;         // the slot the pointer points at
        int openedFrame = -1;
        int ran = -1;           // the slot run last (UI tests)
    } radial_;
    // ---- The stroke popup (StrokePopup.cpp, core/StrokePopup.h; Discord 11-02) ----
    // One key (stroke.popup, G; Z in the Blender style) or the left shelf's button opens a grid at the cursor: the
    // stroke types and the modifiers Add / Sub, Smooth, Mask, Select. Hold the key, point, let go: picked. Tap it:
    // the grid stays open for a click (a stroke closes it, a modifier toggles and leaves it open). Esc cancels.
    // Smooth, Mask and Select latch: strokes act as if Shift, Ctrl or Ctrl+Shift were held until the same item is
    // picked again or another brush is picked.
    void registerStrokePopupActions();
    void openStrokePopup(bool held, int key);
    void closeStrokePopup() {
        strokePopup_.open = false;
        syncModifiersFromOs(); // (a popup's key-up can be the one a native menu took)
    }
    void pickStrokePopupItem(int item, bool close);
    bool strokePopupMouseEvent(const SDL_Event& e); // true: the popup used the event
    void strokePopupKeyUp(SDL_Keycode key);
    void drawStrokePopup();
    bool strokePopupItemScreen(int item, ImVec2& out) const; // an item's centre, window pixels (UI tests)
    std::string strokeModifierKeysText(StrokeModifier m) const; // the active input style's keys for a popup tile
    StrokeLatch strokeLatch() const; // the latch in effect (None once another brush was picked)
    void setStrokeLatch(StrokeLatch latch);
    bool latchToolOk() const; // no Gizmo or other tool is taking the drags
    void leaveToolsForLatch();
    struct StrokePopupOpen {
        bool open = false;
        ImVec2 at{0, 0};       // the panel's top-left
        double openedAt = 0.0; // seconds (a short press is a tap)
        bool held = false;     // its key holds it open; false: tapped open, stays until a click or Esc
        int key = 0;           // the held key (SDL_Keycode)
        int hover = -1;        // the item under the pointer
        int start = -1;        // the item under the pointer when it opened (the current stroke, unless clamped)
        int picked = -1;       // the item picked last (UI tests)
    } strokePopup_;
    struct StrokeLatchState {
        StrokeLatch latch = StrokeLatch::None;
        BrushType brush = BrushType::Standard; // the brush it was latched with: picking another ends it
        int custom = -1;
        bool paint = false;
    } strokeLatch_;
    // The modes a press goes to instead of the brush (the Gizmo, Polygon, Edges...). Their buttons and keys don't wait
    // behind a waiting press, so it takes these along: replayed in the mode switched on since, its stroke was lost.
    struct PressTool {
        GizmoMode gizmo;
        bool polygon, edges, guides, tube, face;
        LoopPick loop;
        std::string insert;
        StrokeLatchState latch;
        bool push, stencil, gradient, reference, maskBrush, faceGroup;
        bool eyedropper, capture; // (one press each: takeOver)
        int garment, uv;          // the panel the next click places (-1: none), the UV Editor's tool in 3D (0: none)
        bool points;              // points of a Polyline wait for the next one (told apart only: replayHeldPointer keeps the points)
        bool same(const PressTool& o) const {
            return gizmo == o.gizmo && polygon == o.polygon && edges == o.edges && guides == o.guides && tube == o.tube && face == o.face &&
                   loop == o.loop && insert == o.insert && latch.latch == o.latch.latch && push == o.push && stencil == o.stencil && gradient == o.gradient &&
                   reference == o.reference && maskBrush == o.maskBrush && faceGroup == o.faceGroup && eyedropper == o.eyedropper && capture == o.capture &&
                   garment == o.garment && uv == o.uv && points == o.points;
        }
        // A press before this one, replayed only now, used its mode up (a colour picked) or on (the next panel).
        void takeOver(const PressTool& was, const PressTool& is) {
            if (eyedropper == was.eyedropper) eyedropper = is.eyedropper;
            if (capture == was.capture) capture = is.capture;
            if (garment == was.garment) garment = is.garment;
        }
    };
    std::shared_ptr<const PressTool> pictureTool_; // what took the drags when the first of the strokes on the picture began (ScreenFirst.cpp)
    uint32_t strokePopupSwallowUp_ = 0; // mouse buttons whose press the popup took: their release is its too
    SDL_Keycode aloneSavedKey_ = SDLK_UNKNOWN; // keyDown_ while a waiting first key runs alone (Actions setAloneHook)
    SDL_Keycode keyDown_ = SDLK_UNKNOWN; // the key onKey is handling: a radial menu's key holds the pie open
    uint32_t radialSwallowUp_ = 0;       // mouse buttons whose press the pie took: their release is its too
    std::optional<Json> radialPending_;  // radial menus read from ui.json before the actions existed
    struct RadialEdit {
        int menu = 0;            // Preferences: the menu being edited
        int selected = -1;       // the item whose label and icon show
        int pickSlot = -2;       // the slot whose action is being picked (-1: a new slot; -2: none)
        char query[96] = "";     // the action search
        bool focusSearch = false;
        std::string foundQuery = "\x01"; // the search's results, for this query and registry revision
        unsigned foundRevision = ~0u;
        std::vector<size_t> found;
        int exportMenu = -1;     // the menu the export dialog was opened for
    } radialEdit_;
    struct CentreClick { // Alt+middle press that hasn't moved past kRightClickSlop: a click centres the view on release
        bool pending = false; // (the drag itself goes on as usual from the press: a pan or, with Blender keys, an orbit)
        bool release = false; // the release being handled is the middle button's own (not another button's, a pen's or a touch's)
        float x = 0.0f, y = 0.0f;
        float dx = 0.0f, dy = 0.0f; // the motion since the press
        float upX = 0.0f, upY = 0.0f; // where the middle button was let go (the release event's own position)
    } centreClick_;
    struct RightClick {
        bool pending = false; // a right press that hasn't moved past the slop: navigation waits
        bool down = false;    // the right button is held (a second press for it is the driver's echo, not a click)
        float x = 0.0f, y = 0.0f;
        float dx = 0.0f, dy = 0.0f; // the motion since the press
    } rightClick_;
    struct StraightStroke {
        bool active = false;   // Shift went down mid-stroke
        bool shiftAtStart = false; // the stroke began with Shift (it smooths; Shift isn't a constraint then)
        glm::vec2 origin{0.0f};
    } straight_;
    bool rollPending_ = false; // Shift+press on the background: let go of Shift before moving to roll the view
    bool rollSideways_ = false; // Maya style Alt, then Ctrl+left drag (#134): left / right rolls the view
    // Maya style (#134): Alt went down before Ctrl (Alt held, then Ctrl added) rolls on Alt+Ctrl+left drag; Ctrl first
    // (or both at once) keeps the Ctrl+Alt mask gestures. trackModOrder follows the keys, per event and per frame.
    SDL_Keymod modOrderLast_ = SDL_KMOD_NONE;
    bool altBeforeCtrl_ = false;
    void trackModOrder();
    void wheelZoom(float x, float y, float steps); // Preferences > Input > Wheel zooms toward the pointer
    void zoomAt(float x, float y, float steps, bool toPointer); // toPointer: the point under (x, y) stays under it
    PreciseWheelZoom preciseWheel_; // a trackpad's precise scroll zooms gently, its momentum dies fast (macOS)
    bool preciseWheelOn_ = kPreciseWheelDefault; // (UI tests: precise_wheel turns it on elsewhere)
    void resetView();                              // the view.reset action (Maya keys: Alt+H, #134)
    float rollStartX_ = 0.0f, rollStartY_ = 0.0f;
    glm::vec2 lastDabScreen_{0.0f}; // window pixels of the last dab (UI tests: last_dab_x / last_dab_y)
    glm::vec3 lastDabCentre_{0.0f}; // ... and its centre on the active Part's mesh (UI tests: dab_scene_error_px)
    glm::vec3 lastStrokeLocal_{0.0f}; // where the last stroke landed, on that Part's mesh, and the Part (-1: none yet)
    int lastStrokePart_ = -1;
    bool maskClickPending_ = false; // Ctrl+press on the model: a click blurs (Alt: sharpens), a drag paints
    float maskClickX_ = 0.0f, maskClickY_ = 0.0f;
    // ---- end classic feel ----
    // ---- Redraw on demand (App.cpp run()) ----
    bool wantsFrames(double now) const; // something animates or runs: keep drawing
    bool focusKeepsDrawing(double now) const; // the window has focus and was just used (not: the pointer is over it)
    static constexpr double kFocusedActiveSeconds = 2.0;
    bool windowFocused_ = false; // keyboard focus (SDL_EVENT_WINDOW_FOCUS_GAINED / _LOST)
    bool inBackground_ = false;  // the iPad app is in the background: no frames (SDL_EVENT_WILL_ENTER_BACKGROUND)
    // To the background and back (AppLifecycle.cpp): SDL tells event watchers only. The save happens in the watcher; the rest waits
    // for the loop (lifecycleRun, true when there was something: draw a frame).
    static bool SDLCALL lifecycleWatch(void* self, SDL_Event* e);
    void lifecycleWatchStart(bool on);
    bool lifecycleRun();
    std::atomic<uint32_t> lifecyclePending_{0}; // what a watcher saw that the loop still has to do
    bool lifecycleWatching_ = false;
    std::atomic<bool> backgroundSaved_{false}; // the background save is done and nothing ran since
    void endBySystem();                        // Android destroyed the window: save for the next start, end the process
    bool windowHidden_ = false;  // the iPad's window is minimised or has no pixels: no frames either (WindowVisibility.h)
    void windowVisibilityEvent(const SDL_Event& event); // (iOS: minimised, hidden or no pixels)
    bool saveForBackground();    // the sculpt and the preferences, now (DID_ENTER_BACKGROUND, a minimised window); false: unsaved work is in no file
    double lastInputAt_ = -1e9;  // seconds (SDL clock) of the last key, mouse or pen event
    uint64_t frameKey() const;          // changes when a poller changed what the window shows
    double activeUntil_ = 0.0;          // seconds: keep drawing until then (after input: hover, tooltips)
    double redrawAt_ = 0.0;             // seconds (SDL clock): draw one frame then, asleep or not (0: none)
public:
    void redrawIn(double seconds);      // something on screen changes by itself later (an error colour fading)
private:
    // ---- Tablet (Tablet.cpp, core/Tablet.h, docs/tablet.md) ----
    // The pen tip is a left mouse button (SDL_PEN_MOUSEID) for the canvas and the UI. The app makes those mouse
    // events from the pen's own (penMouseEvents), not SDL (#95); the pen's events add pressure, tilt, the eraser
    // end and the side buttons, which are mapped in Preferences > Tablet.
    bool dropPenMouseEvent(const SDL_Event& e) const; // SDL's own mouse events for the pen (Tablet.cpp)
    void penMouseEvents(const SDL_Event& pen, bool before); // the pen tip's mouse events, made from the pen's
    void sendPenMouse(SDL_EventType type, float x, float y, SDL_WindowID window, Uint64 timestamp);
    // SDL sends a pen sample's motion before its pressure (every platform; Wayland per tablet frame): the tip's
    // mouse motion, which moves the stroke, waits for the axes that follow it (Tablet.cpp).
    void flushPenMotion();
    SDL_Event heldPenMotion_{};
    bool penMotionHeld_ = false, heldPenNoise_ = false;
    bool strayMouseMotion(const SDL_Event& e) const;  // a driver's mouse events beside the pen's (Tablet.cpp)
    int touchIdleFrames_ = 0;                         // frames since a finger last pressed (keepImGuiOnPen clears its hover after 3)
    bool touchParked() const { return touchIdleFrames_ >= 3; } // the finger has lifted and the pointer left: no hover, so no brush ring either
    bool brushRingDrawn_ = false;                     // this frame drew the brush ring (UI test query brush_ring_drawn)
    void keepImGuiOnPen();                            // after ImGui_ImplSDL3_NewFrame (Tablet.cpp)
    bool penSoftCursor() const; // mouse mode with the pen: the arrow is drawn at the brush (Tablet.cpp)
    uint32_t penGuardDropped_ = 0; // mouse buttons (a bit each) whose press the hovering-pen guard dropped (dispatchEvent)
    bool penHoveringNow() const; // the pen is moving in range with its tip up (and did not just touch): no click of its own is coming (Tablet.cpp)
    bool popupOpenNow() const;   // a size/intensity slider, the Quick Menu, the stroke popup or a radial menu is open (Tablet.cpp)
    void mapPenPosition(SDL_Event& e);                // mouse mode: the pen moves the cursor relatively (Tablet.cpp)
    // The system cursor (#73): ImGui's (resize handles, text fields, links) over the panels, a crosshair over the
    // 3D view where a brush acts (Preferences > Cursor > Viewport cursor). Called after each ImGui::Render.
    void updateMouseCursor();
    bool viewportCursorWanted() const;
    bool frontRaycast(const glm::vec3& origin, const glm::vec3& dir, bool culling, RayHit& hit) const; // as drawn (#68)
    static constexpr int kCursorCrosshair = 100, kCursorHidden = -1;
    int cursorKind_ = 0;          // what updateMouseCursor last set: an ImGuiMouseCursor, kCursorCrosshair or kCursorHidden
    SDL_Cursor* cursors_[16] = {}; // system cursors by SDL_SystemCursor, made when first needed
    int cursorShown_ = -2;         // (the kind on screen, so SDL_SetCursor runs only on a change; -2: none yet)
    void handlePenEvent(const SDL_Event& e);
    void holdLostPressure();
    void penButton(int button, bool down, float x, float y);
    void penLeft(); // out of proximity: ends what the pen was doing
    float strokePressure() const; // pressure after the global curve; 1 for the mouse
    // The keyboard's modifiers plus those a pen button holds (Alt, Shift) and, with latch, the stroke popup's
    // latched modifier (Shift for Smooth, Ctrl for Mask, Ctrl+Shift for Select). Navigation reads it without the
    // latch: a latched Mask still lets a drag beside the model turn the view.
    SDL_Keymod inputMods(bool latch = true) const;
    SDL_Keymod keyMods() const;   // the keyboard's alone (in the input style's terms)
    // Clears the Shift / Ctrl / Alt / Cmd SDL thinks are held but the system says are up (a key-up that never reached us:
    // OsModifiers.h). Once a frame, on focus changes and when the stroke popup closes. UI tests: `os_mods` fakes the system.
    void syncModifiersFromOs();
    int osModsOverride_ = -1;     // UI tests: the modifiers the "system" reports (kOsMod bits), -1 = ask the system
                                  // (a test run never asks: its held keys are SDL_SetModState's, the real keyboard has none)
    bool osModsEachFrame_ = true; // UI tests: false = only the event paths sync (focus, popup close)
    bool erasing() const;         // the pen's eraser end is drawing
    PenAction eraserAction() const { return uiPrefs_.tablet.eraser; }
    void firstDab(float x, float y); // the stroke's first dab, once the pen reports a real pressure
    void drawTabletSection();         // Preferences > Tablet
    // One pen mapping row (the eraser or a side button), shared by Preferences > Tablet and > Navigation (Tablet.cpp).
    void drawPenActionRow(const char* label, PenAction& value, std::initializer_list<PenAction> choices, const char* help,
                          const char* path, float width);
    void drawPenButtonRow(int button, const char* path, float width); // side button 0 lower, 1 upper, 2 third
    void detectPenName();
    void tabletDeviceEvent(const SDL_Event& e); // a tablet plugged in or out while running (TabletHotplug)
    void tabletNote(TabletHotplug::Note note, const std::string& name);
    const char* pressureStatus() const; // "Pressure: on" / "not detected" (Preferences > Input and > Tablet)
    void drawPressureStatus(const char* scope); // (scope: its owner section, both can be on one screen)          // ... with the troubleshooting link
    void drawTabletDiagnostics();       // Preferences > Tablet > Troubleshooting details, Copy details
    std::string tabletReport() const;   // ... the text it copies (core penReport)
    PenPressureTracker penTracker_;
    PenDiagnostics penDiag_;
    TabletHotplug tabletHotplug_;
    void wintabEvent(const SDL_Event& e); // a mouse event while the tablet driver reports pressure through Wintab
    WintabPressure wintab_;
    bool wintabPen_ = false;  // the mouse is the pen of a driver without Windows Ink (pressure from Wintab)
    bool wintabTip_ = false;
    Uint64 wintabNs_ = 0;     // the last Wintab packet
    bool penJump_ = false; // the pen just came into range: its first position doesn't move a drag (no jump)
    bool penMouseSending_ = false;  // dispatching a mouse event made from the pen (not SDL's)
    bool penMouseDown_ = false;     // the pen tip's left button is down (as made by penMouseEvents)
    SDL_PenID penMouseOwner_ = 0;   // the pen holding it
    float penMouseX_ = 0.0f, penMouseY_ = 0.0f; // the pen's last position (window pixels, before mouse mode)
    PenCursor penCursor_; // where the pen puts the cursor (Preferences > Tablet > Mouse mode)
    bool penInProximity_ = false, penTouching_ = false, penEraser_ = false;
    Uint64 lastPenNs_ = 0; // when the pen last did something (see onMouseMove; not a resting pen's noise)
    // A pen resting in range (laid on the tablet, held still above it) still sends tilt and sub-pixel motion: that
    // noise doesn't count as the pen in use, so the mouse and trackpad work beside it (phoenix 11-05, Tablet.cpp).
    bool penRestNoise(const SDL_Event& e);
    bool penNoise_ = false;        // the event being handled is such noise
    bool mouseSincePen_ = false;   // the mouse moved the cursor since the pen last did something
    float penActiveX_ = 0.0f, penActiveY_ = 0.0f; // where it did (window pixels)
    Uint64 lastPenTouchNs_ = 0; // when the pen tip last touched down or lifted (strayMouseMotion)
    uint32_t penButtons_ = 0; // bit N: pen button N is held
    int penNavButton_ = 0;    // the pen button driving a view drag (0: none)
    bool dragFromPen_ = false;
    bool pointerDragMoved_ = false; // the pointer itself (not the pen) has moved the view drag a mouse button began (#216)
    Uint64 pointerDragNs_ = 0; // when it last did, clickClockNs (the pen's samples take the drag over once it has been still)
    bool firstDabPending_ = false;
    float lastStrokePressure_ = 1.0f; // pressure at the previous stroke sample (dabs in between interpolate)
    float penTiltX_ = 0.0f, penTiltY_ = 0.0f;
    bool penTiltSeen_ = false;
    SDL_PenID penId_ = 0;
    std::string penName_; // best guess at the device's name (empty: unknown)
    struct TabletTestSample {
        ImVec2 at; // relative to the test area
        float raw, pressure;
    };
    std::vector<TabletTestSample> tabletTest_; // Preferences > Tablet draw-test area
    // ---- end Tablet ----
    // ---- SpaceMouse (SpaceMouse.cpp, core/SpaceMouse.h, docs/guide/navigation.md) ----
    // A 3Dconnexion SpaceMouse read through SDL's joystick API (no 3Dconnexion SDK): its six axes move the camera
    // every frame, independently of the mouse and pen (held while a stroke runs, unless Hold during strokes is off),
    // its buttons run actions.
    void spaceMouseEvent(const SDL_Event& e); // hot-plug and buttons
    void spaceMouseScan(bool retry = false);              // take the first SpaceMouse SDL knows about, if none is open
    void spaceMouseClose();
    void updateSpaceMouse(float dt);          // once a frame: move the camera by the held axes
    bool keyNavMoving() const { return keyNavMoving_; }
    bool spaceMouseMoving() const { return spaceMouseMoving_; } // keep frames coming while the cap is pushed
    bool spaceMouseDeflected() const; // the cap is pushed past the dead zone now (an axis event worth a frame)
    void drawSpaceMouseSection();             // Preferences > Input > SpaceMouse
    SDL_Joystick* spaceMouse_ = nullptr;
    SDL_JoystickID spaceMouseId_ = 0;
    std::string spaceMouseName_;
    int spaceMouseButtonCount_ = 0;
    std::array<float, kSmAxes> spaceMouseAxes_{}; // the last values read, -1 .. 1 (Preferences shows them)
    bool spaceMouseMoving_ = false;
    int spaceMouseLastButton_ = -1; // for Preferences: "Button N pressed"
    bool spaceMouseOpenFailed_ = false; // SDL listed a SpaceMouse it could not open: updateSpaceMouse tries again (#110)
    double spaceMouseRetryAt_ = 0.0;
    bool spaceMouseReported_ = false; // an axis has moved since the device was opened (else 3DxWare may hold it, #104)
    // Every joystick SDL listed at the last scan and why it was or wasn't taken, for Preferences and the device
    // report a user can paste into an issue (#104).
    std::vector<std::string> joysticksSeen_;
    // A pointer device that is really a 6-DoF controller (a SpaceMouse the system also lists as a mouse): its
    // pointer events never reach the canvas or the UI (phoenix, Discord 11-05). Names cached per mouse id.
    bool sixDofPointerEvent(const SDL_Event& e);
    std::unordered_map<SDL_MouseID, bool> sixDofMice_;
    // The view held still and the buttons ignored while a stroke runs (SpaceMouseSettings::holdWhileStroking), and
    // always during a drag anchored in the view it began in (a gizmo, a selection, a stamp...).
    bool spaceMouseHeld() const;
    // The cap is pushed past the dead zone (SpaceMouse on) at the last read, held or not: the system pointer's motion
    // and wheel meanwhile are the driver's echo of it (3DxWare's mouse emulation), not the user (spaceMouseEcho).
    bool spaceMousePushed_ = false;
    // The driver's scroll may trail the cap by kSpaceMouseEchoHold after it was last stirred (inside the dead zone too).
    SpaceMouseEchoHold spaceMouseEchoHold_;
    // The time of an SDL event (0: now), in seconds; in a UI test the script's own time, which its events happen in.
    double spaceMouseTime(Uint64 eventNs = 0) const;
    double spaceMouseTestTime_ = 0.0;
    bool spaceMouseEcho(const SDL_Event& e) const;
    // A model that never reports its release leaves the last push latched in SDL: the watch (core/SpaceMouse.h) sees
    // the axes stand bit-identical for kSpaceMouseReportTimeout and then reads the cap as let go.
    SpaceMouseReportWatch spaceMouseWatch_;
    // ---- end SpaceMouse ----
    // ---- Controller buttons (Controller.cpp, core/Controller.h, docs/guide/shortcuts.md) ----
    // Any button of a game controller (SDL's gamepad API: a trigger counts once pulled past half way) or of the
    // SpaceMouse can be bound to any action in Preferences > Hotkeys (click the pad tile of the row, press the
    // button), the way a key is: the action runs on the press. A pie menu, the Quick Menu and the stroke popup
    // follow the button as they follow a key: held, point, let go; or tapped, they stay open. Buttons only (no
    // sticks, no rumble); plug and unplug while running; nothing changes without a controller.
    void controllerEvent(const SDL_Event& e);     // gamepad hot-plug, buttons, triggers
    void controllerScan();                        // open every gamepad SDL lists
    void controllerClose(SDL_JoystickID id);
    void controllerCloseAll();
    // A button went down or up (a gamepad's or the SpaceMouse's): true when the press was used (it bound the button
    // being captured, or ran its action). SpaceMouse buttons not bound here fall back to Preferences > Input >
    // SpaceMouse.
    bool controllerPress(const std::string& button, bool down);
    void beginControllerCapture(const std::string& actionId); // Hotkeys: the next button press becomes its button
    bool controllerConnected() const { return !pads_.empty() || spaceMouse_ != nullptr; }
    bool capturingController() const { return captureController_ && !capturingShortcut_.empty(); }
    void drawControllerSection();                 // Preferences > Input > Controller
    std::string controllerButtonText(const std::string& button) const; // the translated name
    struct Pad {
        SDL_JoystickID id = 0;
        SDL_Gamepad* pad = nullptr;
        std::string name;
        std::array<bool, 2> trigger{}; // left, right: past the press threshold now
    };
    std::vector<Pad> pads_;
    std::string controllerLast_;          // the button pressed last, for Preferences ("Pad A / Cross")
    bool captureController_ = false;      // capturingShortcut_ waits for a controller button, not a key
    SDL_Keycode controllerCode(const std::string& button) const; // the pseudo key a held pie menu waits on
    std::vector<std::string> controllerHeld_; // buttons whose press ran an action, until they are let go
    // ---- end Controller buttons ----
    // ---- Touch (Touch.cpp, core/TouchGesture.h, docs/guide/navigation.md) ----
    // Two fingers on a touch screen pan, pinch-zoom and twist the view; on a trackpad they pinch-zoom and twist
    // (their scroll stays the wheel). One finger on a touch screen still sculpts: its mouse press waits kTouchHold
    // for a second finger before it reaches the canvas. SDL 3.4's pinch events zoom too (macOS trackpads).
    static constexpr double kTouchHold = 0.08; // seconds
    // UI tests' devices (Demo touch_pinch): any other unknown id counts as a touch screen, as SDL can't say.
    static constexpr SDL_TouchID kUiTestTouchScreen = 0x5F70, kUiTestTrackpad = 0x5F71;
    void touchEvent(const SDL_Event& e);       // finger and pinch events
    bool touchMouseEvent(const SDL_Event& e);  // SDL's mouse events made from a finger: true when held or dropped
    void touchTick();                          // once a frame: a held press that waited long enough goes through
    void touchFlushPress();
    void fitStartView(bool resized); // the starting model fits a narrow view (Shell.cpp)
    bool startFrameChecked_ = false;
    bool autoFramed_ = false;              // the camera is still where fitStartView left it
    glm::vec3 autoFramedTarget_{0.0f};
    float autoFramedDistance_ = 0.0f;
    void logWindowGeometry() const;            // one log line: window, pixels, density, safe area, UI scale (Android bug reports)
    void touchReset();                         // every finger forgotten (focus lost, a resize): no gesture stays stuck
    float homeIndicatorInset() const;
    float homeIndicatorTest_ = -1.0f;         // UI tests (home_indicator): the band the shell keeps clear at the bottom (-1: the system's)
    int testWindowW_ = 0, testWindowH_ = 0;   // UI tests (window_size): the frame's size after the window "turned"
    void fitViewToWindow();                    // (iOS) SDL's view back to the UIWindow's size after a minimise left it swapped
    void windowTurned();                       // the window changed shape (a turned iPad or tablet): strokes, pop-up holds, fingers end; framebuffer and UI scale re-read
    void touchApply(const TwoFingerStep& step);
    TouchGesture touch_;
    // Touch gestures (Preferences > Input, uiPrefs_.touchTap*, touchDrag*): taps and the three-finger brush drag.
    MultiTap touchTap_;
    BrushDrag touchBrush_;
    int touchBrushFingers_ = 0;       // fingers when touchBrush_ began (it starts over when the count changes)
    float touchBrushSize0_ = 0.0f, touchBrushIntensity0_ = 0.0f; // the values when the drag locked
    int touchTapsRun_[5] = {0, 0, 0, 0, 0}; // multi-finger taps whose action ran, by finger count (UI tests: touch_taps_N)
    size_t touchUndoDepth_ = 0;        // undo steps when this touch's first finger landed (a dab it made before the tap)
    double touchTime(const SDL_Event& e) const; // the event's own time (UI tests set it), else the clock
    bool touchTapGesturesOn() const;   // any tap gesture is on: the view holds still until a touch can't be a tap
    bool touchFingersNavigate() const;   // fingers orbit and navigate, the pen sculpts (Preferences > Input)
    bool touchOrbitPress_ = false;       // this press is a finger's: onMouseDown orbits instead of sculpting
    bool touchBrushDragOn() const { return uiPrefs_.touchDragSize || uiPrefs_.touchDragIntensity; }
    void touchRunTap(int fingers);
    void touchBrushUpdate();
    bool touchNavigates_ = false;   // this touch began over the 3D view
    bool touchDirect_ = true;       // a touch screen (false: a trackpad)
    bool touchSwallowMouse_ = false; // a gesture ran: the finger's mouse events stay off the canvas until it lifts
    // Palm rejection (Preferences > Tablet, TabletSettings::palmRejection): a finger that lands while a pen is in range,
    // or within PalmGuard::kAfterPen of it leaving, is a palm or a resting hand: ignored until it lifts. Every maker's
    // pen reports proximity.
    PalmGuard palm_;
    bool touchPalm_ = false;    // the touch whose mouse events are being dropped
    bool palmGuard() const;
    bool palmMouseEvent(const SDL_Event& e); // true: a palm's, dropped
    bool touchNativePinch_ = false; // SDL sends pinch events (macOS, SDL 3.4+: from the start): a trackpad's finger spread doesn't zoom again
    bool touchTwisting_ = false;    // the twist passed kTouchTwistStart: it rolls the view from now on
    bool touchPinching_ = false;    // a trackpad pinch or twist is under way: its stray scroll doesn't zoom
    float touchTwistSum_ = 0.0f;
    TrackpadPinchLock touchPadLock_; // this trackpad touch is a pinch (its fingers zoom) or a scroll (its wheel does)
    struct TouchPress {
        bool held = false;
        float x = 0.0f, y = 0.0f;
        int clicks = 1;
        double at = 0.0;
    } touchPress_;
    // ---- end Touch ----
    // ---- Sculpt Timeline (PanelTimeline.cpp, core/Timeline.h) and proof mode (ProofMode.cpp) ----
    // The history strip along the bottom of the canvas, the timelapse export, and Help > Benchmark: a scripted
    // stroke through the input handlers on 5M..100M+ meshes with a live HUD, an MP4 and a JSON result.
    std::shared_ptr<struct TimelineUiState> timelineUi_;
    std::shared_ptr<struct ProofState> proof_;
    // The last drawn frame's time by part (run()'s marks): events, dabs, UI, ghost + scene sync (the upload), draw,
    // UI draw + swap (where the frame waits for the GPU).
    double frameSplitMs_[6] = {};
    GLsync lastFrameFence_ = nullptr; // the last shown frame's GPU work is done
    void waitLastFrame(); // (the last shown frame's GPU work done: nothing of it in flight)
    // The stroke solver is the bottleneck (a recent share of background batches not done within their wait): frames
    // don't overlap the GPU then.
    double solverLateShare_ = 0.0;
    bool solverBound_ = false;
    // GPU time of frames (GL_TIME_ELAPSED, a few frames late) since Help > Benchmark last took them.
    std::vector<double> proofGpuMs_;
    // The view's resolution while it moves (experimental, docs/design/perf-moonshots.md §0): 0.75 on the simulated
    // floor tier (SF_HW_SIMULATE=floor), else 1; SF_MOTION_RESOLUTION=25..100 (percent) overrides.
    static float motionResolution();
    void drawTimelineUi();            // once a frame from drawUi: keeps the timeline attached and draws the strip
    float timelineTopInset_ = 0.0f;   // how far down the canvas the strip (or its tab) reaches at the top; 0 at the bottom
    float timelineStripX_ = 0.0f, timelineStripW_ = 0.0f; // its left edge and width in window pixels (UI tests: it stays clear of an overlaid shelf)
    float timelineBandX0_ = 0.0f, timelineBandX1_ = 0.0f; // what the strip or its Timeline tab covers across the canvas (window px; the edges keep their presses off it)
    float timelineStripY_ = -1.0f;    // the strip's (or tab's) top edge in window pixels this frame (-1: not shown)
    float timelineStripH_ = 0.0f;     // and its height (UI tests: timeline_height)
    bool timelineDrawn_ = false;      // drawTimelineUi has run (before it, framing assumes the strip at its default)
    void registerTimelineUiActions(); // view.timeline, timeline.timelapse, help.benchmark
    void startTimelapse(const std::string& path, int width, int height, float seconds, int fps);
    void drawFfmpegNeeded(); // "The timelapse needs ffmpeg": the steps, Copy command, Pick ffmpeg, Check again (PanelTimeline.cpp)
    // The same dialog for the turntable (`what`: "turntable GIF" ...): `then` runs once ffmpeg is found; Save PNG frames
    // instead and (where the system encodes MP4) Make an MP4 instead are the ways on without it.
    void openFfmpegNeeded(const std::string& what, std::function<void()> then, std::function<void()> framesInstead,
                          std::function<void()> mp4Instead);
    bool turntableFfmpegDialog() const; // the dialog is the turntable's (drawn by drawTurntableUi)
    bool turntableFfmpegMp4Offered() const; // ... with Make an MP4 instead (a GIF where the system makes MP4s)
    Camera timelapseCamera(Timeline* t, float aspect); // the turntable's camera, fitted to the history's bounds, not the live view
    bool timelapseStep(double budgetSeconds); // renders frames for up to the budget; false when finished
    bool timelapseBusy() const; // a timelapse is rendering (a few frames each app frame)
    bool timelapseFfmpegDialogOpen() const; // "The timelapse needs ffmpeg" was drawn on the last frame (UI tests)
    int runTimelapseCli();                    // sculptforge FILE --timelapse out.mp4
    bool renderTimelapseFrame(const Camera& cam, int width, int height, std::vector<uint8_t>& rgba, std::string& err);
    void startProofMode();                    // Help > Benchmark, sculptforge --benchmark
    bool proofSkippedScenes() const;          // the benchmark skipped a scene: too little free memory
    bool proofFailed() const;                 // a benchmark pack scene would not build (exit 1)
    bool proofRunning() const;                // a benchmark is measuring (not its intro or results): every frame is wanted
    void proofBeforeSwap(int fbW, int fbH);   // the interactive loop, after drawing a frame, before showing it
    void drawProofUi();
    // sculptforge --benchmark-script (BenchTake.cpp): a .sfui take played in real time, timed, filmed.
    std::shared_ptr<struct TakeState> take_;
    int takeExitCode_ = 0;
    bool startTake();                       // false: the take didn't load (refused steps); the reason is logged
    bool takeRunning() const;               // the take is playing: every frame is wanted, the real pointer kept out
    void takeBeforeFrame();                 // before the UI is built: the script's next input, at the wall clock's pace
    void takeBeforeSwap(int fbW, int fbH);  // after drawing, before showing: timing, lag, video; the end
    void takeCardTime(uint64_t frame, double gpuMs, double cpuBeforeDrawMs); // a frame's timer has answered: into its row
    void drawTakeHud();                     // from drawUi: the HUD and the script's pointer
    // ---- end Sculpt Timeline ----
};

} // namespace sf
