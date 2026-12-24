// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UI preferences and the configuration workflow. <prefs>/ui.json keeps the shortcut overrides, these preferences
// and the radial menus, saved a moment after each change (#117), and the layout as Save Layout last kept it.
// Reset Layout and Shortcuts goes back to the built-in ones, Revert to Saved Layout to the saved layout, and
// Export Interface / Import Interface (Ctrl+L) share all of it as a file.
#pragma once

#include "app/PerfSafety.h"
#include "app/LookSchemes.h"
#include "app/NavBindings.h"
#include "app/Theme.h"
#include "app/UiScale.h"
#include "core/Json.h"
#include "core/LightingPreset.h"
#include "core/ModifierBrush.h"
#include "core/Controller.h"
#include "core/SpaceMouse.h"
#include "core/Tablet.h"

#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace sf {

class App;

// Whether a new profile shows the View Figure (Draw > Camera > View Figure). One switch, in case the head is held back from a release.
constexpr bool kViewFigureShownByDefault = true;

struct UiPrefs {
    bool popupInfo = true;      // Ctrl+hover shows an item's description ("Ctrl+hover help")
    float helpOpacity = 0.97f;  // Ctrl-help box opacity ("Help box opacity")
    float tooltipDelay = 0.5f;  // plain hover tooltips on icon-only buttons and clipped labels
    bool reduceMotion = false;  // hover highlights change colour only: no easing, no lifting tiles (Ui.h)
    bool oneSubpalette = true;  // opening a sub-palette closes the others (Shift+click opens more)
    bool autoCollapseLeft = true, autoCollapseRight = false; // trays collapse palettes that would overflow
    int menuSize = 0;           // Menu size in percent (70-130; Compact 85, Normal 100, Large 120), 0 = the screen class's default (100)
    float uiScale = 0.0f;       // 0 = follow the display (Automatic); 0.7-3.0 otherwise, applied live (UiScale.h)
    DisplayScales uiScaleByDisplay; // the choice per monitor the window has been on (displayScaleKey): wins over uiScale there
    bool libraryAtStartup = true;
    bool fixImportWinding = true; // opening a model turns mixed triangle windings to one per piece (off: as in the file)
    bool startupSplash = true;  // the logo while a slow start-up runs (read early from ui.json: StartupSplash.h)
    std::string libraryFolder;  // "" = Documents/SculptForge
    bool alphabeticalPalettes = false; // strict A-Z palette bar (default: File, Edit first)
    bool appendAtOrigin = false; // Parts > Append puts the new Part's box centre on 0,0,0 (off: beside the visible model on +X, as always)
    bool exportActivePartOnly = false; // File > Active Part only: exports write the active Part, not every visible one (GH #184)
    bool appendLowPoly = false; // Parts > Append makes low-poly cages for Polygon mode (off: the dense sculpting meshes, as always)
    bool polyAutoGroup = false; // Polygon mode: every op that makes faces gives them a face group of their own (Tool > Polygon > Auto Face group)
    bool polyBoxFromEmpty = false; // Polygon mode: a drag from empty space draws a selection box (off: it turns the view, as in sculpting)
    bool showHiddenSelection = true; // Polygon mode draws the selection behind the surface too, dimmer (Tool > Polygon)
    int newerMenuRows = -1;    // the menu rows added after 0.13.0 (File > Render with..., Preferences > Scripts, > Render bridge): -1 = by layout (Classic off, SculptForge on), 0 off, 1 on
    // Preferences > Interface > Units (#148; core/Units.h ids): the unit sizes show in (brush ring, Part size, export
    // sizes, Measure), and the unit the numbers in OBJ and PLY files are read in (STL is millimetres by convention).
    std::string lengthUnit = "mm", fileUnit = "m";
    bool showBrushMm = false; // Preferences > Interface > Show brush size in mm: the Size readouts add the brush radius on the model (off: "Size 60 px"; World Size shows it anyway)
    std::string language = "en"; // Preferences > Interface: the interface language, "en", "es", "zh-TW", "zh-CN", "ja", "it", "pt-BR", "fr" or "de" (app/I18n.h)
    int cameraNotch = 0;        // keep the UI out of a laptop's camera notch: 0 automatic, 1 always, 2 never
    // View > Orbit lock (rotation): 0 free, about the screen axes; 1 turntable (Y up); 2 about world X only; 3 about
    // world Z only (Camera::orbitAbout). Saved as "orbitLock", and "turntable" for older versions.
    int orbitLock = 0;
    int inputStyle = 1;         // Preferences > Input: 0 classic, 1 SculptForge (the default for new installs:
                                // 1-0 brushes, I = Falloff...), 2 Blender (middle-drag orbit, numpad views,
                                // Blender's sculpt keys), 3 Maya (Input.cpp). The first-run welcome asks.
    bool inputStyleSaved = false; // ui.json named the style (not saved itself): an install from before 0.10.4
                                  // without it had the Classic sculpting keys and keeps them (PanelProject.cpp)
    // Classic sculpting keys: F frames the active Part, F twice within this many ms frames the whole scene (a scene
    // with one Part always frames it whole). 0: F always frames the whole scene.
    int frameDoubleTapMs = 400;
    bool emulateNumpad = false; // Blender style: the 1-9 and 0 keys above the letters act as the numpad (laptops)
    // The order of the asset lists (core/ListSort.h ids "az", "recent", "pack"): brushes, alphas, materials, Library.
    std::string brushSort = "az", alphaSort = "az", materialSort = "az", librarySort = "az";
    std::vector<std::string> favouriteMaterials; // names of the looks starred in the material lists (their Favourites group)
    std::vector<std::string> importedAlphas; // image files loaded as an alpha (Load image...): listed in the Alpha picker until removed
    std::vector<std::string> favouriteAlphas; // built-in alphas starred in the picker (their Favourites group)
    std::string brushSet; // the brush set last switched to (#143): its shelf comes back at the next start; "" = none
    bool rightClickQuickMenu = true; // a right click on the canvas (no drag) opens the QuickMenu (#22)
    ModifierBrushes modifierBrushes; // the Shift and Ctrl brushes (Shift+click / Ctrl+click a shelf brush)
    bool spaceCamera = false; // hold Space and drag to move the camera (#43; off: Space opens the QuickMenu)
    NavBindings nav;          // custom drag gestures per camera move (Preferences > Navigation; none by default)
    // Blender style (#77): off, as Blender 5.1+'s default keymap, Alt+left-drag on the model masks (Ctrl+Alt unmasks)
    // and turns the view only beside the model; on (Blender's Emulate 3 Button Mouse) it always turns the view.
    bool emulate3Button = false;
    // Zoom drags (#32): the Maya style zooms with a sideways drag (right = in), as Maya's own dolly; false makes it
    // vertical as the other styles. invertZoom turns every zoom drag around.
    bool mayaZoomHorizontal = true;
    bool invertZoom = false;
    bool invertTwist = false; // two-finger twist rolls the view against the fingers (touch and trackpad, Preferences > Input)
    // Touch screen gestures over the 3D view (Touch.cpp, Preferences > Input), each on its own: a two-finger tap
    // undoes, a three-finger tap redoes, a four-finger tap toggles fullscreen, three fingers dragging up and down
    // change the brush Size and left and right the Intensity. On for Android, where touch is the way in; a desktop
    // touch screen opts in (a stray tap there shouldn't undo).
#ifdef __ANDROID__
    static constexpr bool kTouchGesturesDefault = true;
#else
    static constexpr bool kTouchGesturesDefault = false;
#endif
    bool touchTapUndo = kTouchGesturesDefault;
    bool touchTapRedo = kTouchGesturesDefault;
    bool touchTapFullscreen = kTouchGesturesDefault;
    bool touchDragSize = kTouchGesturesDefault;
    bool touchDragIntensity = kTouchGesturesDefault;
    // Fingers navigate, the pen sculpts (Touch.cpp): one finger on the 3D view orbits, two pan, pinch and twist, a
    // two-finger tap undoes, and fingers beside the pen's hand are ignored. -1: on once a pen has been used here
    // (not on Android, where a finger sculpts); 0 and 1 are the user's choice (saved only then).
    int touchFingerNav = -1;
    bool penEverSeen = false; // a pen has come near the window on this machine (saved only once true: -1 above then turns on)
    bool twoKeyShortcuts = true; // Preferences > Input: on, a key that begins a two-key shortcut waits the window for its partner; off, single keys run at once
    float twoKeyWindow = 0.4f; // seconds for the second key of a two-key shortcut (0.35 to 1, Preferences > Input)
    float keyNavSpeed = 1.0f; // the pan and zoom keys' speed, times 0.1 to 5 (Preferences > Input)
    // The mouse wheel zooms toward the surface point under the pointer (#134) instead of the view's centre. On for
    // the Maya style (set with the style, and the default when ui.json doesn't say); the other styles keep the centre.
    bool wheelZoomToPointer = false;
    // Rotation drags that start over the model turn the view about the surface point under the pointer (and move the
    // target to its depth); over the background, about the target as before. Every input style. On for new installs;
    // a ui.json saved before it existed reads as off, so existing users keep the orbit they know.
    bool orbitAtPointer = true;
    // View > Bench tabs: the strip of Benches under the menu bar (Benches.h). On for new installs; an install from
    // before Benches keeps its window as it was until it turns them on (View > Bench tabs, F3, the What's New card).
    bool benchTabs = true;
    // Mouse and trackpad rotation drags (every input style): the speed, times 0.1 to 2 (1 = as before; the pen has its
    // own View speed in Preferences > Tablet).
    float mouseOrbitSpeed = 1.0f;
    // Tool > Remesh (#121): Quick Remesh (Shift+R, or hold N and drag on the background, remeshes the active Part at
    // the Voxel Resolution) and Remesh after each stroke (a stroke that stretched the surface remeshes it).
    // Quick Remesh (#121): its key and the hold-and-drag gesture without a visit to Tool > Remesh (a member, 0.14.0: remeshing
    // mid-sculpt was too many clicks away). -1 = by layout (Classic off, as it always was; SculptForge on), 0 off, 1 on (the
    // checkbox). Saved as the effective value plus quickRemeshOff for an explicit off: a ui.json from before 0.14.0 always carried
    // quickRemesh=false, so only a true, or quickRemeshOff, counts when it is read back.
    int quickRemesh = -1;
    bool remeshAfterStroke = false;
    // Along the normal (from the discussions): 0 = with the invert key (Alt; Ctrl in the Blender and Maya styles),
    // 1 = always, 2 = never. For Move, Tendril, Elastic Tendril and KelvinGrab.
    int alongNormal = 0;
    // Brush falloff options (from the discussions): Connected only, View falloff (App::connectedOnly_ / viewFalloff_).
    bool connectedOnly = false;
    // Mask Pen (the Ctrl-held mask brush): Front faces only, ON unless the user saved otherwise (App::dabSettings).
    bool maskPenFrontFaces = true;
    bool viewFalloff = false;
    // Surface distance (DabParams::surfaceDistance): Move and Elastic Grab measure the falloff along the surface from the grabbed point.
    bool surfaceDistance = false;
    // Contact facing (DabParams::contactFacing): the surface under the cursor decides what moves; the angle, degrees.
    bool contactFacing = false;
    // Visible surface only (DabParams::visibleOnly): a brush skips what the model covers along the view (the inside of an eye, the mouth).
    bool visibleOnly = false;
    // Blend across Parts (core/PartBlend.h): Smooth and Dynamic strokes blend the Part they start on into the shown Parts it
    // overlaps (Dynamic on: merged at the stroke's start; off: Smooth fillets across the seam). Off by default.
    bool blendParts = false;
    // Append > Insert on the model, what is masked: 0 nothing, 1 the inserted piece (so you sculpt around it without touching it),
    // 2 the original (the piece arrives free to sculpt, split or give a face group). 0.15.7 saved the first as a checkbox, insertMasked.
    int insertMask = 0;
    // Append > Pivot on the inserted piece: after an Insert the Gizmo's pivot (and the rotation about it) sits at the new piece's centre.
    // Where the Gizmo's pivot lands after an insert: 0 the piece's base, 1 the pressed point, 2 its centre (0.16.7's
    // "Pivot on the inserted piece" saved insertPivot: on reads as centre).
    int insertPivotAt = 0;
    // What an Insert brush puts down: false joins the active Part, true is a Part of its own.
    bool insertNewPart = true;
    // Append > Insert on the model > Show a preview: a ghost of the piece follows the pointer over the model, sized and turned by the drag.
    bool insertPreview = true;
    // Tool > Masking > Visible surface only (Lasso, Rectangle and Circle Mask): the shape masks only what you can see, not the surface
    // the model covers along the view. Off at first: a shape goes through the whole model. Prefs from before it follow the brush's own.
    bool maskShapeVisibleOnly = false;
    float facingAngle = 180.0f;
    // Dynamic topology: how much Smooth remeshes, 0-1 (DyntopoSettings::smoothRemesh; 1 as before).
    float dyntopoSmoothRemesh = 1.0f;
    int slideRotateKey = 0;   // Slide Stamp (#175): the key that turns the alpha toward the cursor while sliding: 0 Shift, 1 Ctrl, 2 Alt, 3 off
    bool airStrokes = false;  // start strokes off the model (#62): a left-drag on the background sculpts once it
                              // reaches the surface instead of turning the view (off: it turns the view, classic)
    bool showAxes = true;              // Draw > Camera > Axes: the X / Y / Z gizmo in the canvas corner (#31)
    int axisGizmoSize = 1;             // Draw > Camera > Gizmo size: 0 Small, 1 Medium, 2 Large (axisGizmoScale)
    // Draw > Camera > View Figure: a small shaded head that turns with the view. On for a new profile (kViewFigureShownByDefault);
    // a saved choice (the key is always written) is kept.
    bool showViewFigure = kViewFigureShownByDefault;
    int viewFigureKind = 0;            // ... which figure: 0 the head, 1 the skull, 2 the user's model (ViewFigureKind, core/ViewFigure.h)
    bool screencastKeys = false;       // Draw > Camera > Screencast keys: pressed keys and buttons in a corner of the canvas (ScreencastKeys.h)
    // File > Record video (PanelRecord.cpp).
    bool recordViewOnly = false;       // the 3D view without the menus and panels
    int recordFps = 30;                // 30 or 60
    std::string recordFolder;          // "" = Videos/SculptForge
    bool recordLogo = true;            // a logo in a corner
    int recordLogoCorner = 3;          // ai::LogoCorner (bottom right)
    std::string recordLogoFile;        // "" = the SculptForge logo
    // Draw > Camera > Corner gizmo: what the disc in the corner shows while showAxes is on: -1 by layout (Classic the
    // X / Y / Z axes, SculptForge the orientation widget), 0 the axes, 1 the orientation widget (OrientationWidget.h).
    int cornerWidget = -1;
    int cornerPosition = 0; // Draw > Camera > Corner gizmo > Position: 0 top left (as always), 1 top right (a member's ask)
    // Transform gizmo look (Draw > Camera > Transform gizmo, and the Gizmo panel's Look): the handles' size, the line weight, the
    // opacity, and how much it fades while you drag (so the model shows through). All are multipliers; 1 / 1 / 1 / on 50% = as it was.
    float gizmoSize = 1.0f;         // 0.7 .. 1.6: the handles' size on screen (1 = 105 px at UI scale 1)
    float gizmoLineWeight = 1.0f;   // 0.5 .. 2.0: the lines' thickness
    float gizmoOpacity = 1.0f;      // 0.3 .. 1.0
    bool gizmoFadeWhileDragging = true;
    float gizmoFadeTo = 0.5f;       // 0.2 .. 0.8: the opacity share left while a handle is dragged
    bool gizmoArrowsOutside = false;  // Gizmo panel (All mode) > Arrows outside: the move arrows' heads stand outside the rings (a member's ask; off = as always)
    bool cursorFollowsSurface = true; // the brush ring lies on the surface under the pointer (#25)
    bool showBrushNormalLine = true; // Preferences > Cursor > Show brush normal line: the short line out of the ring's centre, along the surface's direction
    bool hideRingWhileStroking = false; // Preferences > Cursor (#88): only the centre dot while a stroke runs
    // Preferences > Hints (U11): the notes SculptForge shows over the 3D view. Each has Don't show again, which
    // adds its id here; showHints off hides them all.
    bool showHints = true;
    std::set<std::string> hiddenHints;
    // The first start's one question (PanelStartBar.cpp), also Preferences > Interface > Starting point: -1 not asked yet, 0 new to
    // sculpting, 1 has sculpted before. It sets the hints and what is offered first; it never locks anything.
    int startExperience = -1;
    // The first start's interface choice (PanelStartPick.cpp), also Preferences > Interface: -1 not asked yet, 0 Classic, 1 the 2027 preview
    // (preview2027 holds what is on now; this says the person has answered).
    int startLook = -1;
    // 2027 is everyone's look from this version on (owner 12-20): set by the one switch at a start, and by any choice of a look since, so a
    // person's own choice stays for good (tickSwitch2027, Ui2027.cpp).
    bool look2027NoEarlier = false; // 2027 from a new install's first start: no earlier layout, so no way-back button
    bool look2027Done = false;
    // Preferences > Interface > Timeline position (#63): the Sculpt Timeline strip along the top of the viewport
    // (true, the default: clear of the brush shelf below it) or its bottom.
    bool timelineTop = true;
    // Preferences > Interface > Look: the colours and style of the interface (Theme.h; new installs get Forge
    // Terminal with Tokyo Night), and the shell's layout: 0 the Classic layout (the alphabetical palette bar,
    // two-row top shelf), 1 the SculptForge layout (the default: task menus File, Edit, Sculpt, Paint, Mesh, View,
    // Render, Help, a status bar, one-row shelf). Remembered in project.json too, on its own.
    theme::LookSettings look;
    int shellLayout = 1;
    bool lookSaved = false; // ui.json named the look or layout (not saved itself); one from before 0.10.7 didn't
    // Preferences > Cursor > Viewport cursor (#73): the system cursor over the 3D view, 0 = crosshair (the
    // default, as most sculpting apps), 1 = the arrow. Panels, menus and popups always show their own.
    int viewportCursor = 0;
    // Tool > Viewport Look > Backface culling (#68): skip the back faces of every Part (faster on dense meshes; see
    // through open meshes). Off by default; a preference, projects keep their own.
    bool backfaceCulling = false;
    // View > Display > Floor grid (#115): the grid on the ground plane (RenderSettings::floorGrid). Off by default.
    bool floorGrid = false;
    // View > Display > Floor grid at Y=0 (Discord ask): the grid stays at world height zero instead of following the
    // lowest point of the visible Parts. Off by default (the grid follows the model, as before).
    bool floorGridFixed = false;
    // View > Show symmetry line (a member's request): a thin line (a faint plane seen from the side) where each Symmetry mirror
    // plane (X, Y, Z; Local: the Part's own) cuts the active Part, so you see where strokes mirror. Off by default; a preference.
    bool showSymmetryLine = false;
    // UV Editor > Pack > Columns x Rows (#135): the UDIM grid the last pack filled, the default for new projects.
    int uvPackColumns = 1, uvPackRows = 1;
    // Preferences > Interface > Mask darkness (and Tool > Masking): how strongly masked areas show, 0-1
    // (RenderSettings::maskDarkness).
    float maskDarkness = 0.7f;
    // Preferences > Interface > Mask colour: maskColorCustom off = the darkening look; on = masked areas blend towards
    // maskColor (display values, sRGB) by the same amount (the opacity above).
    bool maskColorCustom = false;
    glm::vec3 maskColor{0.20f, 0.22f, 0.30f};
    bool confirmRemeshLevels = true; // Voxel/Quad Remesh and Decimate ask first on a Part with levels (#173)
    bool confirmPartDelete = true; // Delete Part / Discard the pose ask first (Preferences > Interface)
    bool confirmPartMerge = true;  // Merge Down / Merge Visible ask first (Preferences > Interface)
    bool confirmSubdivide = true; // Subdivide (removes levels) asks first on a Part with levels (Don't ask again)
    TabletSettings tablet;      // Preferences > Tablet: pressure curve, eraser, pen buttons
    SpaceMouseSettings spaceMouse; // Preferences > Input > SpaceMouse
    ControllerSettings controller; // Preferences > Hotkeys: the controller and SpaceMouse buttons
    // Preferences > Performance (PanelPerformance.cpp).
    int antialiasing = 4;       // samples per pixel in the 3D view: 1 (off), 2, 4 or 8
    bool fastNavigation = true; // big scenes draw without antialiasing while the view moves
    int viewResolution = 100;   // the 3D view's resolution, % of the window's (#80): 100, 75 or 50
    bool glassRefraction = true; // glass Parts bend the scene behind them (one colour copy a frame while one is visible)
    // View > Split view (#171; SplitView.cpp): a second live view of the scene. 0 off, 1 beside (left | right), 2 below
    // (top / bottom). splitLens: each pane's direction, [0] the left / top pane, [1] the right / bottom one: 0 free
    // (perspective, orbits as any view), 1 front, 2 right, 3 top (orthographic, the direction stays put; pan and zoom
    // work). splitRatio: the first pane's share of the canvas (drag the divider). Off by default: nothing changes
    // until it is turned on.
    int splitView = 0;
    int splitLens[2] = {0, 1};
    float splitRatio = 0.5f;
    // Preferences > Display > Shadows & AO, and next to the PBR controls (render/Occlusion.h): -1 = by the hardware
    // tier (on from the Standard tier up on desktop GL, off on the Essential tier and GL ES), 0 off, 1 on. They shade
    // the PBR view; viewOcclusionLitSphere adds them to the Lit Sphere and studio shading.
    int viewAo = -1, viewShadows = -1;
    float aoStrength = 0.8f, aoSoftness = 0.4f, shadowSoftness = 0.35f;
    float shadowStrength = 1.0f; // times the light's own share: 1 = the shipped darkness, 2 = black (RenderSettings::shadowStrength)
    bool viewOcclusionLitSphere = false;
    std::vector<LightingPreset> lightingPresets; // Material > Viewport Shading > Lighting presets: the member's own
    bool multithreading = true; // brushes, normals and BVH updates on every core (off: one thread)
    // Sculpt strokes solved on their own thread with a GPU preview of the dabs still to come, the cursor and the
    // stroke's head predicted a frame ahead (app/AsyncStroke.cpp). Off: the dabs are placed in the frame loop.
    bool predictiveStrokes = false; // experimental: not yet bit-identical to the serial path in every run
    // Draft strokes (with predictive strokes): dabs move the vertices only; the normals, cavities and culling
    // bounds of what they touched are worked out once, when the pen lifts (Sculptor::draftStrokes). Off by
    // default; meant for laptops and battery (a hardware tier will turn it on).
    bool draftStrokes = false;
    // Keep Strokes Editable (Forge Ink, core/MicroHistory.h): strokes on a micro level keep their dabs so they can be
    // edited or removed later, exactly. Off until it passes its checks (then the default flips on); on the floor tier
    // with little memory the app doesn't keep them (App::keepStrokesEditable).
    bool keepStrokesEditable = false;
    // Experimental (docs/design/perf-moonshots.md), off by default. Live Move: the GPU draws a Move drag and the
    // move is applied once when the pen lifts (SF_LIVE_MOVE=0 / 1 overrides). Background Preview: heavy meshes'
    // background dabs draw the predictive preview too (SF_BG_GHOST=0 / 1 overrides). Fast Upload: stroke uploads
    // go through persistently mapped staging buffers and a GPU copy (SF_PERSISTENT_UPLOAD=0 / 1 overrides).
    // Forge Deck prototype (PanelDeck.cpp), Preferences > Experimental: off by default. While off the File menu has
    // no entry for it and nothing about it runs; the Deck itself is off at every start even when this is on.
    bool forgeDeck = false;
    // 2027 preview (Ui2027.cpp), Preferences > Experimental: off by default and Classic untouched while off. On: the Ember look
    // (dark, or `preview2027Light`), the Tool Shelf and the Stroke Dock over the 3D view. `preview2027Layout` is the shell layout
    // (0 Classic, 1 SculptForge) it found, put back when the preview goes off; -1 while off.
    bool preview2027 = false;
    bool preview2027Light = false;
    int preview2027Layout = -1;
    bool preview2027Solid = false; // solid panels instead of tinted glass
    int preview2027Hidden = 0;     // 1 the Tool Shelf, 2 the Stroke Dock folded to their pills, 4 History, 8 the View Figure asked for in the calm layout (off by default there)
    // The calm layout (declutter, owner 12-20): one home for each control. The Stroke Dock holds the brushes of the family, the brush look and the
    // sliders; the mode row loses what the dock has; the left rail and the brush row are folded; the view toggles share one View button. All of
    // it can be switched back (View > Panels, the edge grabbers, Preferences > Experimental). `preview2027ShelvesBefore` is the shelves-hidden
    // bits the preview found (put back when it goes off); -1 while off.
    bool preview2027Calm = true;
    int preview2027ShelvesBefore = -1;
    bool liveMove = false;
    bool backgroundPreview = false;
    bool fastUpload = false;
    // Fast big brushes (Sculptor::adaptiveDabs, core/SculptBatch.cpp): a big brush's dabs take their plane from a
    // sample of the region, carry the normals along with the move (the exact ones follow), and the dabs waiting
    // for a frame go through the vertices together. The result matches the dab-by-dab stroke to within about 2% of
    // how far it moved the surface (tests/test_beta_boost.cpp). Experimental, off by default (0.11 beta: not yet
    // faster on every machine).
    bool fastBigBrushes = false;
    // The four experimental settings above, turned on and not yet proven by a session that closed normally (perfTrial); the
    // ones the last start turned back off after a session that ended without closing (perfRolledBack), kept until the person
    // turns them back on or dismisses the note (app/PerfSafety.h, App::rollBackPerfTrial).
    PerfFlags perfTrial;
    PerfFlags perfRolledBack;
    bool perfSessionAsleep = false; // saved on the way to the background with a trial open: a phone or tablet ending it there is no crash
    // Dynamic topology (Draw palette): false = the detail follows the brush size on screen (dynamic topology);
    // true = one detail size for the whole mesh.
    bool dyntopoConstantDetail = false;
    bool flatShading = false; // Material palette: the scene's shading at startup (false = Smooth, the default)
    // Preferences > Display: the view's background (#21), a gradient or a flat display (sRGB) colour.
    bool gradientBackground = true;
    glm::vec3 backgroundColor{0.168f, 0.168f, 0.168f};
    // File > Maya (#42). Kept in <prefs>/maya.json, never in ui.json, so a shared UI layout can't point the bridge
    // at a folder: it is set only by the user's own pick (App::setMayaFolder).
    std::string mayaFolder;        // "" = the bridge is off
    bool mayaAutoReceive = false;  // Get automatically (on once a folder is chosen): check its manifest every 250 ms
    bool mayaLive = false;         // Live (opt-in): send the changed Parts by themselves after each stroke
    // File > 3ds Max: the same, kept in <prefs>/max.json (App::setMaxFolder); no Live.
    std::string maxFolder;         // "" = the bridge is off
    bool maxAutoReceive = false;   // Watch (on once a folder is chosen): check its manifest every 250 ms
    // File > ArtCraft (PanelArtCraft.cpp), kept in <prefs>/artcraft.json (never ui.json): the folder ArtCraft saves its
    // models in (listed only after the user picks it) and the folder Send to ArtCraft writes to. "" = not chosen.
    std::string artcraftFolder;
    std::string artcraftSendFolder;
};

Json toJson(const UiPrefs& prefs);
// Just the look and the layout ("look" and "layout" keys): ui.json's prefs, and project.json's "ui_look", which
// remembers them on its own. lookFromJson says whether `j` named either.
void lookToJson(const UiPrefs& prefs, Json& j);
bool lookFromJson(const Json& j, UiPrefs& prefs);
void fromJson(const Json& j, UiPrefs& prefs);
// UiPrefs::orbitLock as the orbit_lock command and ui.json name it: "free", "y", "x", "z" (-1: not one of them).
const char* orbitLockName(int lock);
int parseOrbitLock(std::string_view name);

struct Action;

namespace config {
// Preferences palette sub-palettes (the shell's Preferences palette calls these).
void drawConfigSection(App& app);    // Customize Shelves, Store / Restore / Save / Import Interface
void drawInterfaceSection(App& app); // UI scale, Ctrl+hover help, tooltips, sub-palettes, left-handed layout
void drawHotkeysSection(App& app);   // every action's shortcut, click to reassign
void drawNavigationSection(App& app); // orbit / pan / zoom: hold keys, drag gestures, pen buttons, the view keys
// One action's shortcut cell as Hotkeys draws it (the key button, the two-keys button, the reset arrow when changed),
// in the table column it is called from. `path`: the help footer's menu path.
void drawShortcutCell(App& app, const Action& a, float s, const char* path);
void drawLibraryBrowserSection(App& app);  // show at startup, rows, placement, library folder
// The Classic look's colours as a Palette (for its card; the look itself uses Theme.h's tokens).
looks::Palette classicPalette();
// A miniature of a look on its card, from a to b: its wallpaper, a bar with its accent, two tiles and `name` in its
// text colour. `layout` 0 adds the classic palette bar and two-row shelf, 1 the SculptForge menus and one-row
// shelf (the first-run look picker); -1 neither (Preferences > Interface > Look).
void drawLookMiniature(ImDrawList* dl, ImVec2 a, ImVec2 b, const looks::Palette& pal, const char* name, ImFont* font,
                       float s, int layout = -1);
} // namespace config

} // namespace sf
