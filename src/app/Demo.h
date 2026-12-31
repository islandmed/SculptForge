// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Scripted demos for recording product videos: a timeline of real input
// (mouse moves, clicks, brush strokes, typing) played into the running app,
// with captions and a visible cursor drawn on top. UI elements are found by
// their labels through Dear ImGui's test-engine hooks, so the demo clicks the
// real buttons rather than calling functions behind the UI's back.
//
//   sculptforge --demo sculpt --record sculpt.mp4 --size 1920x1080
//
// The same machinery runs UI tests: a .sfui script of clicks, typing, strokes
// and expectations against the real interface, with screenshots (UiTest.cpp).
//
//   sculptforge --ui-test tests/ui/brush_lab.sfui --ui-out shots/
#pragma once

#include <glm/glm.hpp>
#include <imgui.h>

#include <SDL3/SDL.h>

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace sf {

class App;

class Demo {
public:
    using TraceSample = std::array<float, 6>; // view_trace: yaw, pitch (degrees), target x y z (x100), distance (x10)
    explicit Demo(App& app) : app_(app) {}

    static std::vector<std::string> names();
    bool load(const std::string& name, std::string& error);

    void reportIdConflicts(); // (Demo.cpp)
    void update(float dt);   // before the UI is built: plays the timeline
    void drawOverlay();      // inside the ImGui frame: captions and cursor
    bool finished() const { return step_ >= steps_.size(); }
    float clock() const { return clock_; } // seconds of the script so far (its own time, not the wall clock)
    int frameStride() const { return stride_; } // >1 while fast-forwarding through waits
    // The recording's virtual camera: the part of the window the video shows (its centre and zoom, 1 = all of it),
    // eased between the targets set by zoomTo/zoomToItem. Captions and the fade stay the same size on screen.
    void view(ImVec2& center, float& zoom) const;

    // Screen rect of the most recent UI item with this label (text before "##" also matches;
    // "Window/label" picks the item in one window).
    bool findItem(const std::string& label, ImVec2& center, bool* visible = nullptr, ImVec4* clip = nullptr,
                  ImVec4* rect = nullptr) const; // rect: the item's own box (min x, min y, max x, max y)
    static void beginFrame(); // clears the item table (called before ImGui::NewFrame)
    // Items drawn between these are also found as "NAME/label" (palettes in the shell's trays and drop-downs,
    // whose ImGui window is the tray, keep their panel names: "Parts/Append").
    static void pushScope(const char* name);
    static void popScope();
    static std::vector<std::string> similarItems(const std::string& label); // for test failure messages
    static std::vector<std::string> offscreenItems(); // items drawn past the window's edge last frame ("window/label")
    // Items in WINDOW (its name before "##") that ran past its inner right edge last frame, scrollable or not.
    static std::vector<std::string> pastRightEdge(const std::string& window);
    // A control whose label is wider than the control (cut off): widgets report it while drawing, under the scopes
    // open then ("Extract/Corners"). clippedLabels(scope) lists last frame's, all of them for an empty scope.
    static void noteClippedLabel(const std::string& label);
    static std::vector<std::string> clippedLabels(const std::string& scope);
    // The full labels ("Adjust##stencil.adjust") of the items drawn last frame inside SCOPE that are within their window's
    // sides (not pushed past a panel's edge), sorted: what a person can reach there. Vertical scrolling doesn't count.
    static std::vector<std::string> scopeItems(const std::string& scope);
    static std::vector<std::string> scopeItemsInOrder(const std::string& scope); // the same, in drawing order (dump_ui)

    // UI tests (UiTest.cpp). Steps that fail stop the run; failures() lists why.
    bool loadScript(const std::string& path, std::string& error);
    // A benchmark take (sculptforge --benchmark-script, BenchTake.cpp): the script played in real time in the
    // interactive loop. Only the steps a person could do in real time load: shots and expectations are skipped with a
    // warning, steps that run commands or read other files (run, env, drop, choose_file, restart...) are refused.
    // `stroke` sends its pointer samples at 240 a second (each frame: those since the last), as a tablet does.
    bool loadTake(const std::string& path, std::string& error);
    // Called with every pointer position the script sends (after the app has handled it): the take's stroke lag.
    std::function<void(float x, float y)> pointerHook;
    bool testing() const { return testing_; }
    const std::vector<std::string>& failures() const { return failures_; }
    int stepsRun() const { return int(step_); }
    // Every piece of text drawn in the last frame (ImGui log capture), for expect_text.
    void setFrameText(std::string text) { frameText_ = std::move(text); }
    std::string shortcutsMarkdown() const; // dump_shortcuts: the default shortcuts as Markdown tables
    // A screenshot requested by a `shot` step: the frame loop saves the next frame there.
    std::string takeShotRequest() { return std::exchange(shotRequest_, std::string()); }
    // The last screenshot's pixels (RGBA, top row first), for the luma@X,Y values.
    void setLastShot(std::vector<uint8_t> rgba, int w, int h) {
        lastShot_ = std::move(rgba);
        lastShotW_ = w;
        lastShotH_ = h;
    }

    void printProfile() const; // the slowest script lines (SF_UI_PROFILE=1), after the script ran

private:
    using Step = std::function<bool(float t)>; // returns true when done; t = seconds since the step began

    // Timeline building blocks.
    void wait(float seconds);
    void caption(const std::string& title, const std::string& subtitle, float seconds, bool top = false);
    void moveTo(float x, float y, float seconds);
    void moveToItem(const std::string& label, float seconds = 0.6f);
    void click(const std::string& label);  // move to the item and click it
    void stroke(std::function<ImVec2(float u)> path, float seconds, bool invert = false, bool hold = false); // hold: the button stays down
    void orbit(float dx, float dy, float seconds); // right-drag on the background
    void type(char* buffer, size_t size, const std::string& text, float seconds);
    void run(std::function<void()> action);
    void waitUntil(std::function<bool()> done, float timeout, int stride);
    // Camera moves for the video (they start and the timeline carries on; `seconds` is the ease).
    void zoomTo(ImVec2 center, float zoom, float seconds);
    void zoomToItem(const std::string& label, float zoom, float seconds, ImVec2 offset = ImVec2(0, 0));
    void zoomTo(std::function<ImVec2()> where, float zoom, float seconds); // centre found when the move starts
    void zoomOut(float seconds) { zoomTo(ImVec2(-1, -1), 1.0f, seconds); }
    void fadeTo(float black, float seconds); // 1 = black (fade out), 0 = clear (fade in)

    // UI test steps.
    void fail(int line, const std::string& message);
    bool parseStep(int line, const std::vector<std::string>& words, std::string& error);
    // A number in a script: plain, or a remembered value ($NAME, $NAME*K, $NAME+K, $NAME-K; fails the line when unknown).
    double rememberedNumber(int line, const std::string& text, bool* found = nullptr);
    void testClick(int line, const std::string& label, int button, bool doubleClick);
    // Click, drag and hover steps bring their target into view first, as a person would: wheel its nearest scroll parent a
    // notch a frame until the item's centre is inside the panel's clip. Wait: keep stepping (item not there yet, or just
    // wheeled); Seen: `to` is the item's centre, on screen (clipOut: its panel's rectangle); Failed: fail() was called
    // with where the item is, what its panel shows and why the wheel could not bring it.
    struct ScrollProbe { float lastY = -1e9f; int notches = 0, stuck = 0; };
    enum class Reach { Wait, Seen, Failed };
    Reach reachItem(int line, const std::string& label, ImVec2& to, float t, ScrollProbe& probe, ImVec4* clipOut = nullptr);
    // phase: 0 press and release, 1 press only (key_down), 2 release only (key_up).
    void testKey(int line, const std::string& combo, int phase = 0, int repeats = 1);
    void testKeyNow(SDL_Keycode key, SDL_Keymod mods);
    double query(const std::string& name, bool& known) const;
    // Modes and the monkey (UiTestModes.cpp): their steps, values and generated cases.
    bool parseModeStep(int line, const std::vector<std::string>& words, std::string& error, bool& handled);
    bool parseDragItemTo(int line, const std::vector<std::string>& words, std::string& error);
    double queryModes(const std::string& name, bool& known) const;
    // Human-like strokes and seed sweeps (UiTestSynth.cpp): stroke_synth, sweep and their values.
    bool parseSynthStep(int line, const std::vector<std::string>& words, std::string& error, bool& handled);
    double querySynth(const std::string& name, bool& known) const;
    uint64_t eventNs_ = 0;       // non-zero: the timestamp the injected events carry (stroke_synth's sample times)
    size_t synthSamples_ = 0;    // the last stroke_synth's samples, its speed at the release (px/s), its stream's hash
    double synthEndSpeed_ = 0.0;
    uint64_t synthHash_ = 0;
    // The render matrix (UiTestRender.cpp): gl_limits, render_cell and their value.
    bool parseRenderStep(int line, const std::vector<std::string>& words, std::string& error);
    double queryRender(const std::string& name, bool& known) const;
    double lastRenderCoverage_ = 0.0;
    int openEdges() const;
    bool buildModeMatrix(int line, const std::vector<std::string>& only, std::string& error);
    bool buildMonkey(int line, uint64_t seed, int count, std::string& error);
    // A generated case: LINES parsed as script lines, skipped at run time unless WHEN (null: always), LAST (if any)
    // run after them; a failure inside it is listed and the next case starts (fail() jumps to its end).
    bool addCase(int line, const std::string& name, std::function<bool()> when, const std::vector<std::string>& lines,
                 std::string& error, Step last = {}, std::string key = {});
    bool loadKnownFailures(const std::string& file, std::string& error);
    bool knownFailure(size_t end, const std::string& message); // logged as KNOWN instead of failed (mode_matrix)
    void jumpTo(size_t step); // the next step to run is STEP (not step_ + 1)
    void rememberToggles();   // every toggle action's state, when a case begins
    void restoreToggles();    // ... back as it was, when it ends
    std::vector<std::pair<std::string, bool>> toggles_;
    std::string writeReplay(size_t end) const; // the failing case's script in --ui-out, or ""

    void buildShowcase();
    void buildSculpt();
    void buildImageTo3D();
    void buildBrushLab();
    void buildGameReady();
    void buildSplats();

    // Input injection.
    void mouseMotion(float x, float y, SDL_MouseID which = 0); // which = SDL_PEN_MOUSEID: synthesized from a pen
    void mouseButton(bool down, int button, SDL_MouseID which = 0, int clicks = 1);
    // A drag of `seconds` whose time is over in its first frame (a machine at 1 s a frame) never pressed: it presses now and ends in the next frame. True: return.
    bool pressLate(float t, float seconds) {
        if (buttonDown_ || t < seconds) return false;
        mouseButton(true, SDL_BUTTON_LEFT);
        return true;
    }
    // Pen events as SDL3 sends them (UiTest.cpp): the pen's own event, then the mouse event SDL synthesizes.
    void penProximity(bool in);
    void penMove(float x, float y);                 // PEN_MOTION (+ mouse motion), touching or hovering
    void penPressure(float pressure, SDL_PenAxis axis = SDL_PEN_AXIS_PRESSURE); // PEN_AXIS: pressure, or the hover distance
    void penTouch(bool down, bool eraser);          // PEN_DOWN / PEN_UP (+ left button)
    void penButtonEvent(int button, bool down, const ImVec2* at = nullptr); // PEN_BUTTON_DOWN / UP (+ SDL 3.4's mouse button); at: the event's position
    void penStroke(std::function<ImVec2(float u)> path, float p0, float p1, bool eraser, bool leave, float seconds,
                   std::function<void()> afterSample = {}, // afterSample: e.g. a driver's stray mouse event
                   bool tail = false); // tail: the pressure falls to 0 over the last samples before the lift (#146)

    // World -> screen in window coordinates.
    ImVec2 project(const glm::vec3& p) const;
    // A point on the model, given as a fraction of its on-screen bounds (nudged until it hits the surface).
    ImVec2 onModel(float u, float v) const;
    // While a scripted pen is pressed (pen_press .. pen_lift): the model's screen box at the press, so pen_sample u v stays
    // where it was put on screen as the edit changes the Part (a clip that shrinks it made the samples chase it).
    mutable bool penBoxFrozen_ = false;
    mutable ImVec2 penBoxLo_{0, 0}, penBoxHi_{0, 0};

    App& app_;
    std::vector<Step> steps_;
    // What App::backgroundBusy names, and the real time since when without a pause: looked at once a frame, for a wait_idle that fails.
    std::vector<std::pair<const char*, std::chrono::steady_clock::time_point>> busySince_;
    void noteBusy();
    std::string busyText() const;
    size_t step_ = 0;
    float stepTime_ = 0.0f;
    // SF_UI_PROFILE=1 (docs/testing-flow.md): the real time each script line took, printed when the script ends.
    std::set<std::string> idConflictsSeen_;   // the ID conflicts already reported in this run (reportIdConflicts)
    std::vector<int> stepLines_;              // the script line each step came from
    std::vector<std::string> scriptLines_;    // the script's lines, for the report
    std::vector<double> lineSeconds_;         // real seconds spent on each line
    std::chrono::steady_clock::time_point lastUpdate_{};
    // The longest real time between two frames since it was last read (UI tests: longest_frame_ms; reading resets it).
    std::chrono::steady_clock::time_point lastFrame_{};
    mutable double longestFrameMs_ = 0.0;
    mutable std::vector<float> frameMs_;  // every frame's real ms since frame_spike was last read (UI tests: frame_spike)
    int stride_ = 1;
    ImVec2 mouse_{960, 540};
    bool buttonDown_ = false;
    bool buttonHeld_ = false; // orbit: right button pressed
    int dragCursor_ = -1;     // the system cursor at the end of the last button_drag, before letting go

    struct Caption {
        std::string title, subtitle;
        float start = 0.0f, duration = 0.0f;
        bool top = false; // upper third (when the lower one has UI to show)
    };
    std::vector<Caption> captions_;
    float clock_ = 0.0f;

    struct View {
        ImVec2 center{-1, -1}; // -1: the middle of the window
        float zoom = 1.0f;
    };
    struct Tween {
        View from, to;
        float start = 0.0f, duration = 0.0f;
    } view_;
    float fadeFrom_ = 0.0f, fadeTo_ = 0.0f, fadeStart_ = 0.0f, fadeDuration_ = 0.0f;
    float fade() const;
    ImVec2 viewCenter(const View& v) const;

    bool testing_ = false;
    bool take_ = false; // loadTake: real-time pointer samples, no shots or expectations
    std::vector<std::string> failures_;
    // Generated cases (UiTestModes.cpp): the one running (its name for failures, its end step), each case's lines by
    // its end step (for the replay file), which probed actions were modes, and what snapshot_start kept.
    static constexpr size_t kNoCase = ~size_t(0);
    std::string context_;
    size_t softEnd_ = kNoCase;
    bool jumped_ = false;
    struct Case {
        std::string name;
        std::vector<std::string> lines;
        std::string key; // "ID | EXIT" (the mode matrix's known failures)
        std::vector<std::string> setup; // the script's lines before the one that generated it (its replay's start)
    };
    std::vector<std::string> setupLines_;
    std::vector<std::pair<std::string, std::vector<std::string>>> extraEntries_; // mode_entry
    std::map<std::string, std::string> known_; // key -> its fix task
    std::set<std::string> knownHit_, knownRan_;
    std::map<size_t, Case> cases_;
    std::map<std::string, bool> isMode_, modalOnly_;
    std::vector<std::string> latchedAtSnapshot_; // the modes on as `snapshot` ran, and whether a press then is the brush's (App::pressIsBrushForTest)
    bool brushAtSnapshot_ = true;
    struct Start {
        int parts = 0, active = 0;
        std::vector<glm::vec3> positions;
        std::vector<glm::uvec3> triangles;
        int openEdges = 0;
    } start_;
    std::string frameText_, shotRequest_, shotDir_, scriptName_, lineText_;
    std::vector<uint8_t> lastShot_;
    int lastShotW_ = 0, lastShotH_ = 0;
    // watch_layout (UiTest.cpp): how often My Panel's window and every item in it moved or resized from one frame to the next.
    uint64_t layoutLast_ = 0, layoutBefore_ = 0;
    int layoutFlips_ = 0, layoutFrames_ = 0, layoutPingPong_ = 0;
    void sampleLayout(bool reset);
    std::set<uint64_t> layoutSeen_;
    std::string layoutNote_;
    std::map<std::string, std::array<float, 4>> layoutLabelled_; // label -> min x, min y, max x, max y
    std::string panelLayoutNote() const;
    uint64_t panelLayoutHash() const; // the last frame's My Panel rects, rounded to 0.1 px
    std::string scriptDir_; // the .sfui script's folder: relative `drop` paths, $SCRIPT_DIR in env steps
    std::string expandLibrary(std::string text) const; // $LIBRARY -> the Library library folder (UiTest.cpp)
    SDL_Keymod held_ = SDL_KMOD_NONE; // modifiers held by `hold` (Ctrl to mask, Ctrl+Shift to hide...)
    // Simulated pen (pen_* steps).
    SDL_PenID testPen_ = 1;        // tablet_plug gives the next pen a new id, as SDL does
    uint32_t testTabletMouse_ = 0; // the simulated tablet's mouse device (tablet_plug / tablet_unplug)
    bool penIn_ = false, penDown_ = false, penEraser_ = false;
    ImVec2 penAt_{960, 540}; // the simulated pen (mouse_ is SDL's shared cursor, which stray mouse events move too)
    SDL_PenInputFlags penState_ = 0;
    // The pen's mouse events as SDL 3.2 makes them (true), or none: SDL after it dropped a touching pen (#95,
    // sdl_pen_mouse / pen_lost). A Huion-style driver also sends mouse events of its own (pen_stream huion).
    bool sdlPenMouse_ = true;
    bool huionStream_ = false;
    bool mouseSteps_ = true; // (mouse_steps off: motion events without xrel / yrel)
    bool mouseLook_ = false; // (mouse_by: the mouse itself moves, in a Fly navigation flight too)
    bool lateRight_ = false, driverRightHeld_ = false; // (right_late)
    bool viewTrace_ = false;             // view_trace on: penMove notes the camera
    std::vector<TraceSample> viewTraceData_;
    void checkViewTrace(int line, float ratio, bool zoomOnly);
    int kdeTick_ = 0;   // pen_stream kde_sparse: pen samples since the pointer last reported
    int kdeStall_ = 0;  // pen_stream kde_stalled: pointer moves still to be sent after a button went down
    int kdeStream_ = 0; // 1: tablet-protocol button and pointer click (pen_stream kde); 2: the pointer click only (kde_pointer); 3: kde_stalled; 4: kde_sparse   // pen_stream kde: the compositor maps the barrel buttons to a right / middle click and moves its own pointer with the pen (#216)
    int driverRight_ = 0; // pen_stream right_after / right_first: the driver clicks the right mouse button for a pen button, after / before the pen's event
    // pen_rest on: the pen lies still in range and, as a real one does, sends a hair of tilt and sub-pixel motion
    // every frame (phoenix 11-05) until pen_rest off.
    bool penResting_ = false;
    ImVec2 penRestAt_{0, 0};
    int penRestFrame_ = 0;
    bool penPressed_ = false; // pen_press: down until pen_lift (pen_rest's noise then rests the tip)
    void penRestNoise();
    // spacemouse_echo on: while the virtual cap is pushed, a SpaceMouse driver that doesn't know the app (3DxWare's
    // defaults) moves the system pointer and scrolls the wheel every frame (fenix, Discord 11-06).
    // spacemouse_echo scroll: as macOS 3DxWare scrolls for an app it doesn't know: the wheel from the cap's first stir
    // (inside the app's dead zone), by the cap's push, and on for a quarter second after it is let
    // go; no pointer motion (a slow tilt zoomed the view away, fenix 11-06).
    bool spaceMouseEcho_ = false, spaceMouseScrollEcho_ = false;
    int spaceMouseSlowMs_ = 0; // spacemouse_echo scroll MS: each frame of the trailing scroll takes this long in real time
    float scrollMomentum_ = 0.0f, scrollMomentumLeft_ = 0.0f;
    std::array<float, 6> virtualAxes_{};
    // A hand holding the cap never keeps all six axes bit-identical: the simulated cap shivers by one count every other
    // frame while pushed (spacemouse_jitter on, the default). Off, a held value stays exactly as set: a model that
    // never reports its release (the app counts the cap as let go after kSpaceMouseReportTimeout).
    bool spaceMouseJitter_ = true;
    unsigned spaceMouseFrame_ = 0;
    void writeVirtualAxes();
    void spaceMouseEchoFrame(float dt);
    static constexpr SDL_MouseID kDriverMouse = 7; // the driver's own mouse device
    // `snapshot` saves the active mesh; moved* values compare against it. `remember` keeps values for $NAME.
    std::vector<glm::vec3> basePositions_, baseNormals_;
    bool quitAsked_ = false; // app_ask_quit: the app would have closed
    std::vector<uint8_t> baseTexels_; // (snapshot: the texture's texels, for texture_changed)
    std::vector<int16_t> baseMicro_; // (snapshot: the micro level's grid, for micro_moved)
    std::map<std::string, double> remembered_;
    std::set<std::string> rememberedNames_; // the names a script's remember / remember_min steps keep (expect_value reads them back)
    std::map<std::string, std::vector<std::string>> rememberedItems_; // remember_items NAME SCOPE
    // Simulated SpaceMouse (spacemouse* steps): an SDL virtual joystick with a SpaceMouse Compact's ids.
    SDL_JoystickID virtualSpaceMouse_ = 0;
    SDL_Joystick* virtualSpaceMouseHandle_ = nullptr;
    bool attachVirtualSpaceMouse();
    void detachVirtualSpaceMouse();
    // Simulated game controller (gamepad_* steps): an SDL virtual gamepad, found and opened by the app as a real one.
    SDL_JoystickID virtualPad_ = 0;
    SDL_Joystick* virtualPadHandle_ = nullptr;
    bool attachVirtualPad();
    void detachVirtualPad();
};

} // namespace sf
