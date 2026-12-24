// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Classic sculpting keys (docs/guide/quick-tour.md): the keys SculptForge lacked (U Intensity, I Colour
// intensity, O Falloff, Space QuickMenu, L LazyMouse, V switch colour, Ctrl+A / Ctrl+Shift+A / Ctrl+I /
// Ctrl+H for the mask, Ctrl+W group from mask), Preferences > Input with the classic and SculptForge key styles,
// the QuickMenu itself and Shift-constrained straight strokes. The mouse gestures live with the rest of the
// input in App.cpp (roll, Ctrl+click blur / sharpen in PanelMasking.cpp).
//
// The Blender style (#12): its default keys come from Blender 4.2 - 5.x's own keymap (blender_default.py, Sculpt
// and 3D View), with the brush letters on SculptForge's nearest brush. The mouse side is in App.cpp
// (onMouseDown: middle-drag orbit, Alt+left-drag as the middle button) and blenderMods (Ctrl inverts).
#include "app/App.h"
#include "app/AirStroke.h"
#include "app/BlenderKeymap.h"
#include "app/Pickers.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "core/FaceGroups.h"
#include "core/Micro.h"
#include "render/CameraViews.h"

#include <IconsLucide.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>

namespace sf {

namespace {

constexpr double kQuickMenuTapSeconds = 0.25; // Space released sooner: a tap, the QuickMenu stays open

bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; } // as App.cpp

bool anyMasked(const Mesh& mesh) {
    if (mesh.micro && std::any_of(mesh.micro->mask.begin(), mesh.micro->mask.end(), [](uint8_t m) { return m > 0; }))
        return true; // (a micro level's own mask: Ctrl+W groups from it, core/FaceGroups.cpp groupsFromMask)
    return std::any_of(mesh.mask.begin(), mesh.mask.end(), [](float m) { return m > 0.0f; });
}

// The brush's action id, as the shell registers it ("brush.clayblock").
std::string brushId(BrushType t) {
    std::string id = "brush.";
    for (const char* c = brushName(t); *c; ++c)
        if (*c != ' ') id += char(std::tolower(static_cast<unsigned char>(*c)));
    return id;
}

} // namespace

void App::registerInputActions() {
    auto add = [this](const char* id, const char* label, const char* icon, const char* palette, const char* shortcut,
                      const char* description, std::function<void()> run, std::function<bool()> checked = nullptr,
                      std::function<bool()> enabled = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = palette;
        a.shortcut = shortcut;
        a.description = description;
        a.run = std::move(run);
        a.checked = std::move(checked);
        a.enabled = std::move(enabled);
        actions_.add(std::move(a));
    };

    // The sliders at the cursor (S is Size, in Library.cpp).
    add("ui.strength_popup", "Intensity at cursor", ICON_LC_CIRCLE_DOT, "Draw", "U",
        "An Intensity slider under the cursor: drag it, or type a number (1-100) and press Enter. Hold Shift (or "
        "pick Smooth) to set Smooth's own Intensity.",
        [this] { PickerUi::sizePopup(*this, PickerUi::Slider::ZIntensity); });
    add("ui.rgb_popup", "Colour intensity at cursor", ICON_LC_PALETTE, "Draw", "I",
        "An Colour intensity slider under the cursor: how strongly painting colours the surface (1-100).",
        [this] { PickerUi::sizePopup(*this, PickerUi::Slider::RgbIntensity); });
    add("ui.focal_popup", "Falloff at cursor", ICON_LC_CIRCLE_DASHED, "Draw", "O",
        "A Falloff slider under the cursor: below 0 a broad, hard brush tip, above 0 a soft point (-100..100). The "
        "inner ring of the brush cursor shows it.",
        [this] { PickerUi::sizePopup(*this, PickerUi::Slider::FocalShift); });
    add("ui.quickmenu", "Quick Menu", ICON_LC_LAYOUT_GRID, "Help", "Space",
        "The Quick Menu under the cursor: brush, stroke, alpha, material, colour, Size, Falloff and the "
        "intensities. Hold Space and let go to close it, or tap Space to keep it open.",
        [this] { openQuickMenu(); }, [this] { return quickMenu_.open; });

    // Stroke and colour.
    // (The id stays stroke.lazy so keys people set keep working; the Lazy Stroke type is Dots on the string.)
    add("stroke.lazy", "Steady Stroke", ICON_LC_SPLINE, "Stroke", "L",
        "Steady Stroke on or off, with every stroke type (Dots, Drag Stamp, Slide Stamp, Spray): the brush trails "
        "the cursor on a string and only moves once the string is taut, for steady lines without hand shake.",
        [this] {
            if (strokeType_ == StrokeType::LazyMouse) { // the Lazy Stroke type is on: L turns the string off
                strokeType_ = StrokeType::Dots;
                steadyStroke_ = false;
            } else {
                steadyStroke_ = !steadyStroke_;
            }
            status_ = steadyOn() ? "Steady Stroke on" : "Steady Stroke off";
        },
        [this] { return steadyOn(); });
    add("stroke.steady_catch_up", "Catch up on release", ICON_LC_SPLINE, "Stroke", "",
        "Steady Stroke: when you let go, the line runs on to where the cursor is, instead of stopping a string's "
        "length behind it.",
        [this] { steadyCatchUp_ = !steadyCatchUp_; }, [this] { return steadyCatchUp_; });
    add("brush.world_size", "World Size", ICON_LC_RULER, "Draw", "",
        "Keep the brush size in model units (mm) instead of screen pixels: it stays the same on the surface as you "
        "zoom in and out, for pores, wrinkles and trims of an exact width.",
        [this] {
            worldSize_ = !worldSize_;
            worldSyncedPx_ = -1.0f; // the size as it is now becomes the world size
            status_ = worldSize_ ? "World Size on: the brush keeps its size on the surface" : "World Size off";
        },
        [this] { return worldSize_; });
    add("brush.size_down_fine", "Smaller brush by 1 px", ICON_LC_MINUS, "Draw", "Shift+[",
        "Make the brush one pixel smaller (half a pixel below 2 px), down to 0.5 px.",
        [this] { radiusPx_ = drawSizeStep(radiusPx_, -1, true); });
    add("brush.size_up_fine", "Larger brush by 1 px", ICON_LC_PLUS, "Draw", "Shift+]",
        "Make the brush one pixel larger (half a pixel below 2 px).", [this] { radiusPx_ = drawSizeStep(radiusPx_, 1, true); });
    // One action per stroke type (U13): the Strokes radial menu (J) and the command palette pick them directly.
    {
        static const char* const keys[] = {"dots", "drag_stamp", "slide_stamp", "spray", "lazy"};
        static const char* const glyphs[] = {ICON_LC_ELLIPSIS, ICON_LC_SQUARE_DASHED_MOUSE_POINTER, ICON_LC_MOUSE_POINTER_2,
                                             ICON_LC_SPRAY_CAN, ICON_LC_SPLINE_POINTER};
        static const char* const help[] = {
            "Stroke type Dots: even dabs along the path, the classic brush stroke.",
            "Stroke type Drag Stamp: click and drag one stamp; the drag sets its size and rotation.",
            "Stroke type Slide Stamp: drag one stamp of the brush's Size over the surface; it lands where you let go.",
            "Stroke type Spray: scattered dabs of random size and strength, for organic texture.",
            "Stroke type Lazy Stroke: the brush trails the cursor on a string, for smooth, steady lines.",
        };
        static_assert(std::size(keys) == size_t(StrokeType::Count));
        for (int i = 0; i < int(StrokeType::Count); ++i) {
            const StrokeType type = StrokeType(i);
            const std::string id = std::string("stroke.type.") + keys[i];
            add(id.c_str(), strokeTypeName(type), glyphs[i], "Stroke", "", help[i],
                [this, type] {
                    strokeType_ = type;
                    status_ = std::string("Stroke: ") + strokeTypeName(type);
                },
                [this, type] { return strokeType_ == type; });
        }
    }
    add("stroke.continuous", "Continuous", ICON_LC_REPEAT, "Stroke", "",
        "Continuous on or off: while you hold the brush still on the model it keeps adding, 30 dabs a second "
        "(build up a bump without moving). Not for Move, Tendril or the drag strokes.",
        [this] { strokeContinuous_ = !strokeContinuous_; }, [this] { return strokeContinuous_; });
    add("stroke.roll", "Roll stroke", ICON_LC_SCROLL, "Stroke", "",
        "Lays the alpha along the stroke like a tape, one whole alpha after another with no gaps: seams, stitches, zips and treads "
        "in one strip. Works with the Dots and Lazy Stroke types.",
        [this] { alphaOptions_.roll = !alphaOptions_.roll; status_ = alphaOptions_.roll ? "Roll on: the alpha is laid along the stroke" : "Roll off"; },
        [this] { return alphaOptions_.roll; },
        [this] { return strokeType_ == StrokeType::Dots || strokeType_ == StrokeType::LazyMouse; }); // (a path to lay it along)
    add("stroke.roll_width", "Roll stroke width follows pressure", ICON_LC_MOVE_HORIZONTAL, "Stroke", "",
        "A harder press lays a wider strip.",
        [this] { alphaOptions_.rollWidth = !alphaOptions_.rollWidth; },
        [this] { return alphaOptions_.rollWidth; }, [this] { return alphaOptions_.roll; });
    add("color.switch", "Switch Color", ICON_LC_ARROW_LEFT_RIGHT, "Color", "V",
        "Swap the main and the secondary colour.", [this] { std::swap(doc_.paintColor, secondaryColor_); });

    // Masking (Tool > Masking keys).
    add("mask.all", "Mask All", ICON_LC_SQUARE, "Tool > Masking", "Ctrl+A", "Mask the whole visible Part.",
        [this] { runCommand("mask_all"); });
    add("mask.clear", "Clear Mask", ICON_LC_ERASER, "Tool > Masking", "Ctrl+Shift+A",
        "Unmask everything (also: Ctrl+drag on the background, away from the model).", [this] { runCommand("mask_clear"); });
    add("mask.invert", "Invert Mask", ICON_LC_FLIP_HORIZONTAL_2, "Tool > Masking", "Ctrl+I",
        "Mask what is unmasked and unmask what is masked (also: Ctrl+click the background).",
        [this] { runCommand("mask_invert"); });
    actions_.setDefaultShortcut("view.mask", "Ctrl+H"); // View Mask
    add("facegroup.group_masked", "Group from Mask", ICON_LC_SHAPES, "Tool > Face Groups", "Ctrl+W",
        "Turn the masked part into a new face group and clear the mask. With nothing masked, "
        "everything visible becomes one group (its own group when part of the mesh is hidden).",
        [this] { groupMasked(); });
    add("facegroup.uv_groups", "Group by UVs", ICON_LC_GRID_2X2, "Tool > Face Groups", "",
        "One face group per UV island: triangles that touch without a UV seam share a group. "
        "Only the visible part is regrouped. Needs UVs (Tool > Texture Image > Auto UV makes some).",
        [this] {
            runCommand("facegroup_uv");
            if (lastCommandOk_) renderSettings_.showFaceGroups = true;
        });
    actions_.setDefaultShortcut("config.save", "Ctrl+Shift+Alt+I");

    // Preferences > Input: the key style.
    add("input.style_classic", "Classic sculpting keys", nullptr, "Preferences > Input", "",
        "The classic sculpting keys and gestures: I is Colour intensity, 9 saves a snapshot, the number keys don't pick brushes, and "
        "Ctrl+drag on the background only clears the mask.",
        [this] { setInputStyle(0); }, [this] { return uiPrefs_.inputStyle == 0; });
    add("input.style_sculptforge", "SculptForge", nullptr, "Preferences > Input", "",
        "SculptForge's own keys (the default): 1-9 and 0 pick the first ten brushes, I is Falloff (as is O), U Intensity, "
        "and Ctrl+drag on the background zooms when nothing is masked.",
        [this] { setInputStyle(1); }, [this] { return uiPrefs_.inputStyle == 1; });
    add("input.style_blender", "Blender", nullptr, "Preferences > Input", "",
        "Blender's navigation and sculpt-mode keys: middle-drag orbits (Shift pans, Ctrl zooms), Alt+left-drag does "
        "the same for pens and trackpads, Ctrl inverts a stroke, Shift smooths, F / Shift+F set radius and strength, "
        "V S P I G C K pick brushes and M the mask brush, Home frames everything. Rotation switches to Turntable.",
        [this] { setInputStyle(2); }, [this] { return uiPrefs_.inputStyle == 2; });
    add("input.style_maya", "Maya", nullptr, "Preferences > Input", "",
        "Maya's view controls: Alt+left-drag orbits, Alt+middle-drag pans, Alt+right-drag zooms, anywhere on the "
        "canvas; hold Alt, then add Ctrl, and a left drag rolls the view. Alt+F frames the Part, Alt+H resets the "
        "view, the wheel zooms toward the pointer. Ctrl inverts a stroke, Ctrl+Alt masks (Ctrl+Alt+drag on the background clears the mask), Shift "
        "smooths, Ctrl+Shift hides and shows. The Classic sculpting keys stay for everything else.",
        [this] { setInputStyle(3); }, [this] { return uiPrefs_.inputStyle == 3; });
    add("input.emulate_numpad", "Emulate Numpad", nullptr, "Preferences > Input", "",
        "Blender style: the number keys above the letters work as the numpad (1 front, 3 right, 7 top, 5 "
        "orthographic...), for keyboards without one.",
        [this] { setEmulateNumpad(!uiPrefs_.emulateNumpad); }, [this] { return uiPrefs_.emulateNumpad; },
        [this] { return blenderStyle(); });
    add("input.right_click_menu", "Right click opens the Quick Menu", nullptr, "Preferences > Input", "",
        "A right click on the canvas, without dragging, opens the Quick Menu under the cursor (Space "
        "does too). A right drag still turns, pans or zooms the view. A pen button set to Right click works the same.",
        [this] { uiPrefs_.rightClickQuickMenu = !uiPrefs_.rightClickQuickMenu; },
        [this] { return uiPrefs_.rightClickQuickMenu; });
    add("input.space_camera", "Hold Space and drag to move the camera", nullptr, "Preferences > Input", "",
        "While Space is held, a drag on the canvas moves the camera: left-drag turns it, right- or middle-drag pans, "
        "and with Ctrl held too a drag zooms (#43). Off by default: with the Classic sculpting keys, Space opens the Quick Menu (with this "
        "on, a right click still does). Typing a space in a text field is never taken.",
        [this] { uiPrefs_.spaceCamera = !uiPrefs_.spaceCamera; }, [this] { return uiPrefs_.spaceCamera; });
    add("input.emulate_3_button", "Emulate 3 Button Mouse", nullptr, "Preferences > Input", "",
        "Blender style: Alt+left-drag always turns the view (Shift pans, Ctrl zooms), as Blender's Emulate 3 Button "
        "Mouse preference does, for pens and trackpads. Off (as Blender's default keymap, 5.1 and later): Alt+left-drag "
        "on the model masks and Ctrl+Alt+left-drag unmasks; beside the model it still turns the view (#77).",
        [this] { uiPrefs_.emulate3Button = !uiPrefs_.emulate3Button; }, [this] { return uiPrefs_.emulate3Button; });
    add("input.air_strokes", "Start strokes off the model", nullptr, "Preferences > Input", "",
        "A left-drag that starts on the background begins a brush stroke instead of turning the view; the brush "
        "touches the model once the cursor reaches it (#62). Ctrl (mask) and Shift (smooth) work the same way, and "
        "a Ctrl+click on the background still inverts the mask. The view still turns with a right-drag or a pen "
        "button set to Right click, pans with Alt+drag or a middle-drag, and moves with Space held if Hold Space is "
        "on; with Maya keys, Alt+left-drag orbits, with Blender keys beside the model. Shift+L (View > Lock camera) "
        "turns it on and off.",
        [this] { uiPrefs_.airStrokes = !uiPrefs_.airStrokes; }, [this] { return uiPrefs_.airStrokes; });
    add("input.toggle_air_strokes", "Lock camera", nullptr, "View", "Shift+L",
        "Lock the camera for left-drags: a drag that starts on the background sculpts once it reaches the model "
        "instead of turning the view (Preferences > Input > Start strokes off the model, #62). The status bar shows "
        "CAMERA LOCKED while it is on. Right-drag or Alt+drag still move the view. Shift+L turns it on and off.",
        [this] {
            uiPrefs_.airStrokes = !uiPrefs_.airStrokes;
            status_ = uiPrefs_.airStrokes ? "Camera locked: drags start strokes; right-drag or Alt+drag to move the view"
                                          : "Camera unlocked: a drag on the background turns the view";
        },
        [this] { return uiPrefs_.airStrokes; });
    add("input.surface_cursor", "Cursor follows surface", nullptr, "Preferences > Cursor", "",
        "The brush ring lies on the model under the pointer: a circle at the brush's real size there, turned to the "
        "form of the surface (averaged over the brush, so fine bumps don't make it wobble), with a short line along "
        "the surface's direction. With symmetry on, a dot shows where each mirrored or radial copy lands. Off the "
        "model, and with this off, the ring is a flat circle on the screen.",
        [this] { uiPrefs_.cursorFollowsSurface = !uiPrefs_.cursorFollowsSurface; },
        [this] { return uiPrefs_.cursorFollowsSurface; });
    add("view.cursor_surface", "Cursor", nullptr, "Quick Menu", "",
        "The brush ring lies on the model under the pointer, turned to the form of the surface (on), or stays a flat "
        "circle on the screen (off): the same switch as Preferences > Cursor > Cursor follows surface.",
        [this] { uiPrefs_.cursorFollowsSurface = !uiPrefs_.cursorFollowsSurface; },
        [this] { return uiPrefs_.cursorFollowsSurface; });
    add("cursor.hide_ring_stroking", "Hide ring while stroking", nullptr, "Preferences > Cursor", "",
        "While a stroke runs, show only the dot where the brush touches (and the symmetry dots), not the ring: "
        "nothing between you and the surface you are shaping. Off by default: the ring shows the brush size "
        "throughout.",
        [this] { uiPrefs_.hideRingWhileStroking = !uiPrefs_.hideRingWhileStroking; },
        [this] { return uiPrefs_.hideRingWhileStroking; });
    add("cursor.normal_line", "Show brush normal line", nullptr, "Quick Menu", "",
        "The short line out of the centre of the brush ring, along the direction of the surface under it. Off: the ring "
        "and the dot where the brush touches stay, the line goes. Needs Cursor follows surface. The same switch in "
        "Preferences > Cursor.",
        [this] { uiPrefs_.showBrushNormalLine = !uiPrefs_.showBrushNormalLine; },
        [this] { return uiPrefs_.showBrushNormalLine; });
    add("input.import_blender", "Import Blender keymap...", ICON_LC_FILE_INPUT, "Preferences > Input", "",
        "Use the keys from a keymap you exported in Blender (Preferences > Keymap > Export, a .py file). Switches "
        "to the Blender style, then takes the navigation and sculpt keys SculptForge has an equivalent for. The "
        "file is only read, never run. Saved automatically.",
        [this] { importBlenderKeymapDialog(); });

    // Blender style: the mask brush and Sculpt mode's visibility keys.
    add("mask.brush", "Mask brush", ICON_LC_PAINTBRUSH, "Tool > Masking", "",
        "Paint the mask with a plain left drag, Ctrl+drag to unmask (Blender's Mask brush). Press it again, or pick "
        "another brush, to go back.",
        [this] { toggleMaskBrush(); }, [this] { return maskBrushActive(); });
    add("visibility.hide_group", "Hide face group under cursor", ICON_LC_EYE_OFF, "Tool > Visibility", "",
        "Hide the face group under the cursor (Blender: hide the face set).", [this] { hideGroupUnderCursor(false); });
    add("visibility.isolate_group", "Isolate face group under cursor", ICON_LC_EYE, "Tool > Visibility", "",
        "Show only the face group under the cursor; again, with it isolated, shows everything (Blender: toggle "
        "visibility).",
        [this] { hideGroupUnderCursor(true); });
    add("visibility.grow_ring", "Grow visible", ICON_LC_EXPAND, "Tool > Visibility", "Ctrl+]",
        "Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry "
        "on, the mirrored side grows too. One undo step.",
        [this] { runCommand("grow_visible", withSymmetryArgs({})); }, nullptr, [this] { return doc_.mesh.hasHidden(); });
    add("visibility.shrink_ring", "Shrink visible", ICON_LC_SHRINK, "Tool > Visibility", "Ctrl+[",
        "Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back "
        "what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.",
        [this] { runCommand("shrink_visible", withSymmetryArgs({})); }, nullptr, [this] { return doc_.mesh.hasHidden(); });
    add("visibility.hide_loop", "Hide edge loop", ICON_LC_EYE_OFF, "Tool > Visibility", "Ctrl+Shift+E",
        "Point at an edge and press the key (Ctrl+Shift+E): the loop of faces running through that edge is hidden. Or click "
        "this, then click or tap edges; click it again or press Esc to stop. With symmetry on, the mirrored loop too. One "
        "undo step each.",
        [this] { edgeLoopAction(false); }, [this] { return loopPick_ == LoopPick::Hide; });
    add("visibility.show_loop", "Show edge loop", ICON_LC_EYE, "Tool > Visibility", "Ctrl+Alt+Shift+E",
        "Point at an edge on the hidden part's border and press the key (Ctrl+Alt+Shift+E): the hidden loop just beyond it "
        "comes back. Or click this, then click or tap border edges; click it again or press Esc to stop. One undo step each.",
        [this] { edgeLoopAction(true); }, [this] { return loopPick_ == LoopPick::Show; },
        [this] { return doc_.mesh.hasHidden(); });
    add("visibility.grow_groups", "Grow by groups", ICON_LC_PLUS, "Tool > Visibility", "",
        "Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). "
        "One undo step.",
        [this] { runCommand("facegroup_grow_visible"); }, nullptr, [this] { return doc_.mesh.hasHidden(); });
    add("visibility.shrink_groups", "Shrink by groups", ICON_LC_MINUS, "Tool > Visibility", "",
        "Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). "
        "One undo step.",
        [this] { runCommand("facegroup_shrink_visible"); }, nullptr, [this] { return doc_.mesh.hasHidden(); });
    add("visibility.show_all", "Show all", ICON_LC_EYE, "Tool > Visibility", "", "Show every hidden part of the mesh.",
        [this] { runCommand("show_all"); });
    // Remove Hidden (the Face Groups panel's button) as an action: a key in the SculptForge style (applyInputStyle) and a
    // Quick Menu button, so deleting the hidden part never needs the palette (a member, 0.14.0). Classic keeps no key.
    add("visibility.delete_hidden", "Remove Hidden", ICON_LC_EYE_OFF, "Tool > Face Groups", "",
        "Permanently delete the hidden part of the mesh (one undo step). What stays keeps its mask, paint, face groups, "
        "UVs and sculpt layers.",
        [this] {
            runCommand("delete_hidden");
            if (lastCommandOk_) status_ += " (" + actions_.shortcutText("edit.undo") + " undoes it)";
        });

    commands_.add({"blender_keymap_import",
                   "Use the keys of a keymap exported from Blender (Preferences > Keymap > Export, a .py file): "
                   "switches to the Blender input style and takes the navigation and sculpt keys SculptForge has an "
                   "equivalent for. The file is read as text, never run.",
                   {{"path", ParamSpec::Type::String, "The exported .py file.", true}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const bool ok = importBlenderKeymap(argString(a, "path"));
                       return {ok, status_};
                   }});
    registerViewActions();
    registerSplitViewActions();   // SplitView.cpp
    registerStrokePopupActions(); // StrokePopup.cpp
    applyInputStyle();
}

void App::registerViewActions() {
    auto add = [this](const char* id, const char* label, const char* shortcut, const char* description,
                      std::function<void()> run, std::function<bool()> checked = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = "Transform";
        a.shortcut = shortcut;
        a.description = description;
        a.run = std::move(run);
        a.checked = std::move(checked);
        actions_.add(std::move(a));
    };
    // The numpad, as in Blender (every style: the keys are free otherwise). Axis views are orthographic until the
    // view is turned again (Blender's Auto Perspective).
    add("view.front", "Front view", "Numpad 1", "Look at the model from the front (orthographic).",
        [this] { viewAxis(0.0f, 0.0f); });
    add("view.back", "Back view", "Ctrl+Numpad 1", "Look at the model from behind (orthographic).",
        [this] { viewAxis(180.0f, 0.0f); });
    add("view.right", "Right view", "Numpad 3", "Look at the model's right side (orthographic).",
        [this] { viewAxis(90.0f, 0.0f); });
    add("view.left", "Left view", "Ctrl+Numpad 3", "Look at the model's left side (orthographic).",
        [this] { viewAxis(-90.0f, 0.0f); });
    add("view.top", "Top view", "Numpad 7", "Look down on the model (orthographic).", [this] { viewAxis(0.0f, -90.0f); });
    add("view.bottom", "Bottom view", "Ctrl+Numpad 7", "Look up at the model from below (orthographic).",
        [this] { viewAxis(0.0f, 90.0f); });
    // Draw > Camera: the corner gizmo's size (Small / Medium / Large, saved in the preferences).
    static constexpr const char* sizeIds[3] = {"view.gizmo_small", "view.gizmo_medium", "view.gizmo_large"};
    static constexpr const char* sizeLabels[3] = {"Small", "Medium", "Large"};
    for (int i = 0; i < 3; ++i)
        add(sizeIds[i], sizeLabels[i], "",
            "Gizmo size: how big the X / Y / Z axes and the View Figure are in the corner of the canvas. Grows with "
            "the UI scale.",
            [this, i] { uiPrefs_.axisGizmoSize = i; },
            [this, i] { return uiPrefs_.axisGizmoSize == i; });
    // Draw > Camera > Corner gizmo: the X / Y / Z axes, the orientation widget (the axes through a glass ball, a dot at
    // each end: click one to turn there, drag to orbit, double-click to frame; OrientationWidget.h) or nothing, and the
    // corner it sits in. The default follows the layout: the Classic layout keeps the axes, the SculptForge layout shows
    // the widget; both at the top left unless Position says the top right.
    add("view.corner_axes", "Axes", "",
        "Corner gizmo: the X / Y / Z axes in the corner of the canvas. Click an end to look from that side, drag the "
        "disc to orbit.",
        [this] {
            uiPrefs_.showAxes = true;
            uiPrefs_.cornerWidget = 0;
        },
        [this] { return uiPrefs_.showAxes && !orientationWidgetOn(); });
    add("view.corner_widget", "Orientation", "",
        "Corner gizmo: the orientation widget, the axes through a glass ball with a dot at each end. Click a dot to look "
        "from that side with a short move (the dot facing you again: the opposite side), drag it to orbit, double-click "
        "to frame the model.",
        [this] {
            uiPrefs_.showAxes = true;
            uiPrefs_.cornerWidget = 1;
        },
        [this] { return uiPrefs_.showAxes && orientationWidgetOn(); });
    add("view.corner_off", "Hidden", "", "Corner gizmo: nothing in the corner of the canvas.",
        [this] { uiPrefs_.showAxes = false; }, [this] { return !uiPrefs_.showAxes; });
    add("view.corner_top_left", "Top left", "", "Position: the corner gizmo and the View Figure at the top left of the canvas.",
        [this] { uiPrefs_.cornerPosition = 0; }, [this] { return uiPrefs_.cornerPosition != 1; });
    add("view.corner_top_right", "Top right", "", "Position: the corner gizmo and the View Figure at the top right of the canvas.",
        [this] { uiPrefs_.cornerPosition = 1; }, [this] { return uiPrefs_.cornerPosition == 1; });
    // Draw > Camera > View Figure: what the figure in the corner is. The head (as always), a built-in skull, or a model
    // of the user's: the active Part, or an OBJ file (decimated to a few thousand triangles, kept in the user folder).
    add("view.figure_head", "Head", "", "View Figure: the shaded head (the default).",
        [this] { setViewFigure(ViewFigureKind::Head); },
        [this] { return uiPrefs_.viewFigureKind == int(ViewFigureKind::Head); });
    add("view.figure_planar", "Planar head", "", "View Figure: a head of flat planes, made in SculptForge.",
        [this] { setViewFigure(ViewFigureKind::Planar); },
        [this] { return uiPrefs_.viewFigureKind == int(ViewFigureKind::Planar); });
    add("view.figure_skull", "Skull", "", "View Figure: a skull, made in SculptForge.",
        [this] { setViewFigure(ViewFigureKind::Skull); },
        [this] { return uiPrefs_.viewFigureKind == int(ViewFigureKind::Skull); });
    add("view.figure_show", "Show View Figure", "", "View Figure: show the small head in the corner again.",
        [this] { setShowViewFigure(true); }, [this] { return viewFigureOn(); });
    add("view.figure_anvil", "Anvil", "", "View Figure: an anvil, made in SculptForge.",
        [this] { setViewFigure(ViewFigureKind::Anvil); },
        [this] { return uiPrefs_.viewFigureKind == int(ViewFigureKind::Anvil); });
    add("view.figure_model", "Model", "",
        "View Figure: your own model, the one you last picked with Use active Part or Choose OBJ (the active Part when "
        "you have not picked one yet).",
        [this] {
            if (!viewFigureModelSaved()) setViewFigureFromMesh(doc_.mesh);
            else setViewFigure(ViewFigureKind::Model);
        },
        [this] { return uiPrefs_.viewFigureKind == int(ViewFigureKind::Model); });
    add("view.figure_from_part", "Use active Part", "",
        "View Figure: show a small copy of the active Part in the corner (decimated, the Part itself is not touched).",
        [this] { setViewFigureFromMesh(doc_.mesh); });
    add("view.figure_from_file", "Choose OBJ...", "",
        "View Figure: pick an .obj file to show in the corner (decimated to a few thousand triangles).",
        [this] { chooseViewFigureFile(); });
    add("view.ortho", "Orthographic", "Numpad 5",
        "Switch between a perspective and an orthographic view (no foreshortening: sizes don't shrink with depth).",
        [this] {
            camera_.ortho = !camera_.ortho;
            autoOrtho_ = false;
        },
        [this] { return camera_.ortho; });
    if (const Action* ortho = actions_.find("view.ortho")) { // (an icon for the right shelf's view toggles)
        Action a = *ortho;
        a.icon = ICON_LC_BOX;
        actions_.add(std::move(a));
    }
    // Fly navigation (FlyNav.cpp): a toggle that is also Hold to fly (a key held longer than a tap ends the flight on its release).
    add("view.fly", "Fly", "Ctrl+Shift+F",
        "Fly through the scene: W A S D move, Q and E go down and up, the mouse looks around, the wheel sets the speed and "
        "Shift is faster. Press it again, Esc or click to land: orbiting then turns about the middle of the view. Hold the "
        "key instead of tapping it to fly only while it is down. Needs the perspective view (Orthographic off); the keys "
        "are free outside a flight.",
        [this] { setFly(!flying_); }, [this] { return flying_; });
    add("view.orbit_left", "Orbit left", "Numpad 4", "Turn the view 15 degrees to the left around the model.",
        [this] { viewOrbitStep(-15.0f, 0.0f); });
    add("view.orbit_right", "Orbit right", "Numpad 6", "Turn the view 15 degrees to the right around the model.",
        [this] { viewOrbitStep(15.0f, 0.0f); });
    add("view.orbit_up", "Orbit up", "Numpad 8", "Turn the view 15 degrees up over the model.",
        [this] { viewOrbitStep(0.0f, -15.0f); });
    add("view.orbit_down", "Orbit down", "Numpad 2", "Turn the view 15 degrees down under the model.",
        [this] { viewOrbitStep(0.0f, 15.0f); });
    add("view.opposite", "Opposite side", "Numpad 9", "Look at the model from the other side.", [this] {
        camera_.setOrientation(camera_.orientation() * glm::angleAxis(glm::pi<float>(), glm::vec3(0, 1, 0)));
    });
    add("view.zoom_in", "Zoom in", "Numpad Plus", "Move the view closer.", [this] { keyNavStep("view.zoom_in"); });
    add("view.zoom_out", "Zoom out", "Numpad Minus", "Move the view back.", [this] { keyNavStep("view.zoom_out"); });
    // Pan and zoom by key (Artizmo on Discord): holding the key glides, easing in and out (updateKeyNav, Speed in
    // Preferences > Input). Zoom in and out above hold the same way.
    for (const auto& [id, label, key, text] : {std::tuple{"view.pan_left", "Pan left", "Ctrl+Numpad 4",
                                                          "Slide the view left. Hold the key to keep moving; Speed is in Preferences > Input."},
                                                std::tuple{"view.pan_right", "Pan right", "Ctrl+Numpad 6",
                                                           "Slide the view right. Hold the key to keep moving; Speed is in Preferences > Input."},
                                                std::tuple{"view.pan_up", "Pan up", "Ctrl+Numpad 8",
                                                           "Slide the view up. Hold the key to keep moving; Speed is in Preferences > Input."},
                                                std::tuple{"view.pan_down", "Pan down", "Ctrl+Numpad 2",
                                                           "Slide the view down. Hold the key to keep moving; Speed is in Preferences > Input."}})
        add(id, label, key, text, [this, id = std::string(id)] { keyNavStep(id); });
    add("view.frame_selected", "Frame Part", "Numpad .", "Fit the active Part in the view (Blender: View Selected; "
        "Maya keys: Alt+F).", [this] { frameActivePart(); });
    add("view.frame_last_stroke", "Frame last stroke", "", "Move in on where you last sculpted (no key by default: bind one "
        "in Preferences > Hotkeys). The view keeps its angle; Frame fits the whole model.", [this] { frameLastStroke(); });
    // Hold to orbit / pan / zoom (Preferences > Navigation; members on Discord): no key by default. Bound to one,
    // the key held turns any press on the canvas (any button, the pen's tip) into that camera drag, in every key style:
    // left-handed and tablet users navigate from the hand on the keyboard. navHoldKey tracks the key, navMoveForPress
    // starts the drag (App.cpp onMouseDown), which goes on to the button's release as Hold Space does.
    // (the status line is translated here, with the key spelled in: tr(status_) would not find a composed text)
    auto holdHint = [this](const char* id, const char* label, const char* noKey, const char* withKey) {
        const std::string key = actions_.shortcutText(id);
        char line[256];
        if (key.empty()) std::snprintf(line, sizeof line, noKey, label);
        else std::snprintf(line, sizeof line, withKey, key.c_str());
        status_ = line;
    };
    add("view.hold_orbit", "Hold to orbit", "",
        "No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, "
        "to turn the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.",
        [holdHint] { holdHint("view.hold_orbit", tr("Hold to orbit"), tr("%s: give it a key in Preferences > Navigation, then hold it and drag"),
                          tr("Hold %s and drag anywhere to turn the view")); });
    add("view.hold_pan", "Hold to pan", "",
        "No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, "
        "to pan the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.",
        [holdHint] { holdHint("view.hold_pan", tr("Hold to pan"), tr("%s: give it a key in Preferences > Navigation, then hold it and drag"),
                          tr("Hold %s and drag anywhere to pan the view")); });
    add("view.hold_zoom", "Hold to zoom", "",
        "No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, "
        "to zoom: drag up to come closer, down to back away (the Classic sculpting keys the other way round). Preferences > "
        "Navigation sets it beside the other camera keys.",
        [holdHint] { holdHint("view.hold_zoom", tr("Hold to zoom"), tr("%s: give it a key in Preferences > Navigation, then hold it and drag"),
                          tr("Hold %s and drag anywhere to zoom")); });
    add("view.centre_pointer", "Centre view on the pointer", "",
        "Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
        "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
        "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
        [this] { centreViewOnPointer(mouseX_, mouseY_); });
    add("view.reset", "Reset view", "", "Back to the view a new model opens with: from the front, in perspective, "
        "the whole model in view (Maya keys: Alt+H).", [this] { resetView(); });
    // Saved views (from a review: "custom cam views, like Blender"): named cameras, kept with the project.
    add("view.save_view", "Save View", "Ctrl+Alt+Numpad 0",
        "Remember this camera as a named view (View > Views; the name field names it). Saved with the project.",
        [this] { saveView(savedViewName_); });
    add("view.restore_view", "Restore View", "Numpad 0", "Go back to the view saved or restored last (View > Views).",
        [this] { restoreView(lastSavedView_); });
    add("view.three_quarter", "3/4 view", "", "Look at the model from a quarter turn off the front, a little above, in "
        "perspective. Front, Side and Top are the numpad views.", [this] { lookThreeQuarterView(); });
    // Keys 1-9 go to the Nth saved view (View > Views) where the style leaves those keys free: the Classic sculpting keys
    // (1-8) and the Blender keys (1-9); on the SculptForge keys they pick brushes, so the views are unbound there (bind
    // them in Preferences > Input). applyInputStyle sets the keys.
    for (int n = 1; n <= 9; ++n) {
        Action a;
        a.id = "view.recall_" + std::to_string(n);
        a.label = "Saved view " + std::to_string(n);
        a.palette = "View";
        a.description = "Go to the view saved " + std::to_string(n) + (n == 1 ? "st" : n == 2 ? "nd" : n == 3 ? "rd" : "th") +
                        " in View > Views.";
        a.run = [this, n] { recallViewSlot(n); };
        actions_.add(std::move(a));
    }
    Action sil;
    sil.id = "view.silhouette";
    sil.label = "Silhouette view";
    sil.icon = ICON_LC_CONTRAST;
    sil.palette = "View";
    sil.description = "A small window with the model as a flat dark outline on a light ground, from the view you work in "
                      "(it follows as you orbit) or from a saved view. A quick check that the form reads at a glance. "
                      "Costs nothing while it is closed.";
    sil.run = [this] { showSilhouette_ = !showSilhouette_; };
    sil.checked = [this] { return showSilhouette_; };
    actions_.add(std::move(sil));
}

// Saved views on 1-9 where the digits are free: not on the SculptForge keys (brushes), not 9 on the Classic keys (Quick
// save), not on the Blender keys while Emulate Numpad makes the number row the numpad.
void App::applyViewSlotKeys() {
    const int style = std::clamp(uiPrefs_.inputStyle, 0, 3) == 3 ? 0 : std::clamp(uiPrefs_.inputStyle, 0, 2);
    for (int n = 1; n <= 9; ++n) {
        const bool taken = style == 1 || (style == 0 && n == 9) || (style == 2 && uiPrefs_.emulateNumpad);
        actions_.setDefaultShortcut("view.recall_" + std::to_string(n), taken ? "" : std::to_string(n));
    }
}

void App::setEmulateNumpad(bool on) {
    uiPrefs_.emulateNumpad = on;
    applyViewSlotKeys();
}

void App::lookThreeQuarterView() {
    lookThreeQuarter(camera_);
    autoOrtho_ = false;
    status_ = "3/4 view";
}

void App::recallViewSlot(int slot) {
    if (slot < 1 || slot > int(savedViews_.size())) {
        status_ = "No saved view " + std::to_string(slot) + " yet: Save View (Ctrl+Alt+Numpad 0) remembers the current one";
        return;
    }
    restoreView(slot - 1);
}

void App::renameView(int index, const std::string& requested) {
    if (index < 0 || index >= int(savedViews_.size())) return;
    std::string name = requested;
    name.erase(0, name.find_first_not_of(' '));
    name.erase(name.find_last_not_of(' ') + 1);
    if (name.empty()) return;
    const std::string base = name;
    for (int n = 2; std::any_of(savedViews_.begin(), savedViews_.end(), [&](const SavedView& v) {
             return &v != &savedViews_[size_t(index)] && v.name == name;
         }); ++n)
        name = base + " " + std::to_string(n); // names stay unique: saving over a name replaces that view
    savedViews_[size_t(index)].name = name;
    doc_.modified = true;
    status_ = "View renamed: " + name;
}

void App::updateView(int index) {
    if (index < 0 || index >= int(savedViews_.size())) return;
    savedViews_[size_t(index)].camera = camera_;
    lastSavedView_ = index;
    doc_.modified = true;
    status_ = "View updated: " + savedViews_[size_t(index)].name;
}

void App::deleteView(int index) {
    if (index < 0 || index >= int(savedViews_.size())) return;
    savedViews_.erase(savedViews_.begin() + index);
    if (lastSavedView_ == index) lastSavedView_ = -1;
    else if (lastSavedView_ > index) --lastSavedView_;
    if (silhouetteSource_ == index) silhouetteSource_ = -1;
    else if (silhouetteSource_ > index) --silhouetteSource_;
    doc_.modified = true;
}

void App::saveView(const std::string& requested) {
    std::string name = requested;
    if (name.empty())
        for (int n = int(savedViews_.size()) + 1;; ++n) {
            name = "View " + std::to_string(n);
            if (std::none_of(savedViews_.begin(), savedViews_.end(), [&](const SavedView& v) { return v.name == name; })) break;
        }
    auto it = std::find_if(savedViews_.begin(), savedViews_.end(), [&](const SavedView& v) { return v.name == name; });
    if (it == savedViews_.end()) it = savedViews_.insert(savedViews_.end(), SavedView{name, camera_});
    else it->camera = camera_;
    lastSavedView_ = int(it - savedViews_.begin());
    savedViewName_[0] = 0;
    doc_.modified = true; // (saved with the project)
    status_ = "View saved: " + name + " (Numpad 0 goes back to it)";
}

void App::restoreView(int index) {
    if (index < 0 || index >= int(savedViews_.size())) {
        status_ = "No saved view yet: Save View (Ctrl+Alt+Numpad 0) remembers this one";
        return;
    }
    const float aspect = camera_.aspect;
    camera_ = savedViews_[size_t(index)].camera;
    camera_.aspect = aspect;
    autoOrtho_ = false;
    lastSavedView_ = index;
    status_ = "View: " + savedViews_[size_t(index)].name;
}

void App::setInputStyle(int style) {
    uiPrefs_.inputStyle = std::clamp(style, 0, 3);
    uiPrefs_.wheelZoomToPointer = mayaStyle(); // Maya's wheel zooms toward the pointer; the others to the centre (#134)
    if (blenderStyle()) uiPrefs_.orbitLock = 1; // Blender orbits as a turntable; Preferences > Input changes it
    maskBrush_.on = false;
    applyInputStyle();
    if (uiPrefs_.inputStyle == 0) offerQuickTour(); // the Classic sculpting keys: the quick tour, once (QuickTour.cpp)
}

void App::applyInputStyle() {
    const int style = std::clamp(uiPrefs_.inputStyle, 0, 3) == 3 ? 0 : std::clamp(uiPrefs_.inputStyle, 0, 2); // Maya keeps the Classic sculpting keys
    const bool sf = style == 1;
    // One row per action whose key depends on the style: classic, SculptForge, Blender (Blender 4.2 - 5.x defaults).
    struct Keys {
        const char* id;
        const char* keys[3];
    };
    static const Keys kKeys[] = {
        {"file.quicksave", {"9", "", ""}},
        {"ui.strength_popup", {"U", "U", "Shift+F / U"}},
        {"ui.focal_popup", {"O", "O / I", "O"}}, // SculptForge keys: I is Falloff (#117), U stays Intensity
        {"ui.rgb_popup", {"I", "", ""}},
        {"ui.size_popup", {"S", "S", "F"}},
        {"view.frame", {"F", "F", "Home"}},
        {"view.wireframe", {"Shift+F", "Shift+F", "Shift+Z"}},
        {"color.switch", {"V", "V", "X"}},
        {"color.pick", {"C", "C", "Shift+X"}},
        {"transform.symmetry_x", {"X", "X", ""}},
        {"draw.paint", {"P", "P", ""}},
        {"ui.picker.material", {"M", "M", ""}},
        {"stroke.lazy", {"L", "L", "L / Shift+S"}},
        {"stroke.popup", {"G", "G", "Z"}}, // (Blender's G is its Move brush; J opens the Strokes radial menu)
        {"mask.clear", {"Ctrl+Shift+A", "Ctrl+Shift+A", "Alt+M / Ctrl+Shift+A"}},
        {"geometry.lower_res", {"Shift+D", "Shift+D", "Alt+1 / Shift+D"}},
        {"geometry.higher_res", {"D", "D", "Alt+2 / D"}},
        {"mask.brush", {"", "", "M"}},
        {"visibility.hide_group", {"", "", "H"}},
        {"visibility.isolate_group", {"", "", "Shift+H"}},
        {"visibility.show_all", {"", "", "Alt+H"}},
        // Grow visible also on Ctrl+Shift+X (a member's habit from other sculpting apps); Shrink has no second key: Ctrl+Shift+S is Save As.
        {"visibility.grow_ring", {"Ctrl+] / Ctrl+Shift+X", "Ctrl+] / Ctrl+Shift+X", "Ctrl+]"}},
        {"visibility.delete_hidden", {"", "Ctrl+Shift+H", ""}}, // (Ctrl+H is View Mask; the Classic and Blender keys stay as they were)
    };
    for (const Keys& k : kKeys) actions_.setDefaultShortcut(k.id, k.keys[style]);
    // Maya's own view keys on top of the Classic sculpting keys (#134): Alt+F frames the Part, Alt+H resets the view.
    actions_.setDefaultShortcut("view.frame_selected", mayaStyle() ? "Alt+F / Numpad ." : "Numpad .");
    actions_.setDefaultShortcut("view.reset", mayaStyle() ? "Alt+H" : "");
    applyViewSlotKeys();
    // Brushes: 1-9 and 0 in the SculptForge style; Blender's sculpt-mode letters in the Blender style.
    static const std::pair<BrushType, const char*> kBlenderBrushes[] = {
        {BrushType::Standard, "V"}, {BrushType::Smooth, "S"},        {BrushType::Pinch, "P"},
        {BrushType::Inflate, "I"},  {BrushType::Move, "G"},          {BrushType::Flatten, "Shift+T"},
        {BrushType::ClayBlock, "C"}, {BrushType::Crease, "Shift+C"}, {BrushType::Tendril, "K"},
    };
    for (int i = 0; i < int(BrushType::Count); ++i) {
        std::string key = sf && i < 10 ? (i < 9 ? std::to_string(i + 1) : "0") : "";
        if (style == 2)
            for (const auto& [type, letter] : kBlenderBrushes)
                if (int(type) == i) key = letter;
        actions_.setDefaultShortcut(brushId(BrushType(i)), key);
    }
}

// ---------------------------------------------------------------------------
// Blender style
// ---------------------------------------------------------------------------

void App::viewAxis(float yawDegrees, float pitchDegrees) {
    cancelCameraMove(); // (the orientation widget's eased turn, if one runs: this view wins)
    camera_.yaw = glm::radians(yawDegrees);
    camera_.pitch = glm::radians(pitchDegrees);
    camera_.roll = 0.0f;
    if (!camera_.ortho) {
        camera_.ortho = true;
        autoOrtho_ = true;
    }
}

// A press of a pan or zoom key only notes the press: it counts as held for kKeyNavTapSeconds at least, so a tap (down and
// up inside one frame) still glides the view a little; updateKeyNav does the moving.
void App::keyNavStep(const std::string& id) { keyNavTap_[id] = kKeyNavTapSeconds; }

// Once a frame, in the app's own loop and the UI test runner's (a first key of a two-key shortcut that waited its
// half second out runs alone; the registry counts the frames' time, a hitch counts as 0.1 s at most).
void App::tickKeySequence(float dt) {
    actions_.setSequenceWindow(uiPrefs_.twoKeyWindow);
    actions_.setTwoKeyShortcuts(uiPrefs_.twoKeyShortcuts);
    actions_.tick(std::min(dt, 0.1f));
}

// Once a frame: each pan and zoom key that is down (whatever chord it is bound to, in every key style) eases up to its
// speed over kKeyNavEaseSeconds and back down after its release, moving the view by speed * time: smooth, the same
// distance at any frame rate, and nothing to do with the OS's key repeat.
void App::updateKeyNav(float dt) {
    const bool blocked = ImGui::GetIO().WantCaptureKeyboard || ui::TextFieldFocused() || !capturingShortcut_.empty() || shortcutConflictOpen();
    // (a hitch of a frame is not a jump of the view; and the frame a press wakes the idle loop with has waited since the
    // last one: it counts as one 60 Hz frame)
    dt = std::min(dt, keyNavMoving_ ? 0.1f : 1.0f / 60.0f);
    keyNavMoving_ = false;
    float px = 0.0f, py = 0.0f, zoom = 0.0f;
    bool any = false;
    for (const char* id : {"view.pan_left", "view.pan_right", "view.pan_up", "view.pan_down", "view.zoom_in", "view.zoom_out"}) {
        float& tap = keyNavTap_[id];
        bool on = tap > 0.0f && !blocked;
        tap = blocked ? 0.0f : std::max(0.0f, tap - dt);
        if (!blocked)
            for (const Chord& c : parseChords(actions_.shortcutText(id)))
                for (const auto& [key, mods] : keysDown_) { // (key events, not the keyboard state: focus loss clears them)
                    const bool ctrl = mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI), shift = mods & SDL_KMOD_SHIFT, alt = mods & SDL_KMOD_ALT;
                    if (key == c.key && c.ctrl == ctrl && c.shift == shift && c.alt == alt) on = true;
                }
        const float seconds = keyNavEase_[id].advance(on, dt);
        float x, y, z;
        if (seconds <= 0.0f || !keyNavMotion(actions_.find(id), x, y, z)) continue;
        px += x * seconds, py += y * seconds, zoom += z * seconds;
        any = true;
    }
    if (!any) return;
    const float k = std::clamp(uiPrefs_.keyNavSpeed, 0.1f, 5.0f);
    if (px != 0.0f || py != 0.0f) camera_.pan(px * k, py * k, canvasHeight());
    if (zoom != 0.0f) camera_.zoom(zoom * k);
    keyNavMoving_ = true;
    regrabAfterViewMove();
}

// --measure-key-nav (ui_key_nav_loop): in the interactive frame loop, tap and hold each pan and zoom action on its default
// key and again rebound, and check the view moved (a hold: while the key is still down too). The UI test runner has a
// frame loop of its own, so only this catches a loop that never calls updateKeyNav (0.12.5: no pan or zoom key worked).
int App::measureKeyNavStep(bool& draw) {
    static const char* const kIds[] = {"view.pan_left", "view.pan_right", "view.pan_up", "view.pan_down", "view.zoom_in", "view.zoom_out"};
    static const char* const kRebound[] = {"J", "L", "I", "K", "P", "O"};
    KeyNavProbe& p = keyNavProbe_;
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    const int total = 4 * 6;
    const auto moved = [&] {
        return glm::length(camera_.target - p.target) > 1e-5f || std::abs(camera_.distance - p.distance) > 1e-4f * p.distance;
    };
    const auto send = [&](bool down) {
        const auto chords = parseChords(actions_.shortcutText(kIds[p.caseIndex % 6]));
        if (chords.empty()) return;
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.windowID = SDL_GetWindowID(window_);
        e.key.key = chords[0].key;
        e.key.scancode = SDL_GetScancodeFromKey(chords[0].key, nullptr);
        e.key.mod = down ? SDL_Keymod((chords[0].ctrl ? SDL_KMOD_LCTRL : 0) | (chords[0].shift ? SDL_KMOD_LSHIFT : 0) |
                                      (chords[0].alt ? SDL_KMOD_LALT : 0))
                         : SDL_KMOD_NONE;
        e.key.down = down;
        handleEvent(e);
        draw = true; // (as the loop does for an event)
        activeUntil_ = std::max(activeUntil_, now + 0.75);
    };
    const bool hold = (p.caseIndex / 6) % 2 == 1;
    if (p.stage == 0) {
        if (p.caseIndex == 2 * 6 && !p.rebound) { // the second half: other keys
            p.rebound = true;
            for (int i = 0; i < 6; ++i) actions_.assignShortcut(kIds[i], kRebound[i]);
        }
        p.target = camera_.target;
        p.distance = camera_.distance;
        p.movedWhileHeld = false;
        send(true);
        if (!hold) send(false); // a tap: down and up inside one pass of the loop
        p.stage = hold ? 1 : 2;
        p.stageAt = now;
    } else if (p.stage == 1) {
        if (now - p.stageAt >= 0.3 && moved()) p.movedWhileHeld = true;
        if (now - p.stageAt >= 0.4) {
            send(false);
            p.stage = 2;
            p.stageAt = now;
        }
    } else if (now - p.stageAt >= 0.6) {
        const bool ok = moved() && (!hold || p.movedWhileHeld);
        std::printf("KeyNav: %-14s %s %-7s %s\n", kIds[p.caseIndex % 6], hold ? "hold" : "tap ", p.rebound ? "rebound" : "default",
                    ok ? "moved the view" : hold && moved() ? "STOOD STILL while held" : "STAYED PUT");
        p.failures += ok ? 0 : 1;
        p.stage = 0;
        if (++p.caseIndex == total) {
            std::printf("KeyNav: %s\n", p.failures ? "FAILED" : "OK");
            return p.failures ? 1 : 0;
        }
    }
    return -1;
}

void App::viewOrbitStep(float yawDegrees, float pitchDegrees) {
    // Yaw about the world's up axis, pitch about the view's own right axis (Blender's numpad orbit).
    camera_.setOrientation(glm::angleAxis(glm::radians(yawDegrees), glm::vec3(0, 1, 0)) * camera_.orientation() *
                           glm::angleAxis(glm::radians(pitchDegrees), glm::vec3(1, 0, 0)));
    if (autoOrtho_) {
        camera_.ortho = false;
        autoOrtho_ = false;
    }
}

void App::frameKeyPress() {
    const Uint64 now = clickClockNs();
    const Uint64 window = Uint64(uiPrefs_.frameDoubleTapMs) * 1000000ull;
    const bool twice = lastFrameKeyNs_ != 0 && now - lastFrameKeyNs_ < window;
    lastFrameKeyNs_ = twice ? 0 : now;
    // Pressed again soon with the view where the last press left it: the shown geometry's outline fills the view edge to
    // edge (frameSilhouette); a third press, normal.
    constexpr Uint64 kTightWindowNs = 1500000000ull;
    const bool again = framePresses_ > 0 && now - lastFrameNs_ < kTightWindowNs && camera_.target == frameSeenTarget_ &&
                       camera_.distance == frameSeenDistance_ && camera_.orientation() == frameSeenOrientation_;
    const bool tight = again && framePresses_ == 1 && !twice;
    framePresses_ = tight ? 2 : twice ? 0 : 1;
    lastFrameNs_ = now;
    if (!classicStyle() || window == 0 || doc_.partCount() < 2 || twice) {
        if (!tight || !frameSilhouette()) frameShown(-1, tight);
    } else {
        frameActivePart(tight);
    }
    frameSeenTarget_ = camera_.target;
    frameSeenDistance_ = camera_.distance;
    frameSeenOrientation_ = camera_.orientation();
}

void App::frameActivePart(bool tight) {
    const AABB b = doc_.partBounds(doc_.activePart); // (where it is: a moved linked copy, #94)
    const bool fitted = tight && b.valid() && frameSilhouette(doc_.activePart);
    if (!fitted) frameShown(b.valid() ? doc_.activePart : -1, tight);
    noteViewInsideAnotherPart();
}

// A Part inside another (an eye in its socket): Frame puts the camera a few eye-widths away, which is inside the
// head, and the view fills with the head's inner wall (its back faces, lit from outside: a dark slab). The brush still
// works on the active Part there; the Part around it only needs to go out of the way.
void App::noteViewInsideAnotherPart() {
    if (doc_.partCount() < 2) return;
    const int around = partEnclosing(doc_, camera_.position(), doc_.activePart);
    if (around < 0) return;
    status_ = "Inside " + doc_.parts[size_t(around)].name + ": Solo " + doc_.activePartInfo().name + " to see it";
}

// A press that started no stroke because the pointer is over another Part, not the one being sculpted (brushes work
// on the active Part only; the press orbits instead). Said once per press, so "the pen can't sculpt" has an answer.
void App::notePressOnAnotherPart(float x, float y) {
    if (doc_.partCount() < 2 || !doc_.activePartInfo().visible || renderSettings_.xray) return;
    const int other = pickPart(x, y);
    if (other < 0 || other == doc_.activePart) return;
    const uint64_t key = uint64_t(doc_.activePartInfo().id) << 32 | doc_.parts[size_t(other)].id;
    const Uint64 now = clickClockNs();
    if (key == pressHintKey_ && pressHintNs_ != 0 && now - pressHintNs_ < 30000000000ull) return;
    pressHintKey_ = key;
    pressHintNs_ = now;
    status_ = doc_.parts[size_t(other)].name + " is in front: Alt+Q selects it";
}

void App::centreViewOnPointer(float x, float y) {
    // Run from a menu or the command palette, or with the pointer over a panel that floats on the canvas: not on the view.
    if (ImGui::GetIO().WantCaptureMouse || !canvasRect().contains(x, y)) { // (as the canvas presses in App.cpp)
        status_ = "Centre view on the pointer: Alt+middle click the canvas, or press its key with the pointer over the view";
        return;
    }
    doc_.syncBvh();
    RayHit hit;
    glm::vec3 point;
    if (pickShown(x, y, &hit) >= 0) point = hit.position; // any shown Part, where the pointer is
    else { // the background: the point on the view plane through the orbit target (a pan to it, nothing else)
        glm::vec3 origin, dir;
        canvasRay(x, y, origin, dir);
        const glm::vec3 f = camera_.forward();
        const float along = glm::dot(dir, f);
        if (!(std::abs(along) > 1e-6f)) return;
        const float t = glm::dot(camera_.target - origin, f) / along;
        if (!std::isfinite(t)) return;
        point = origin + dir * t;
    }
    // Across the view only: the eye keeps its depth (the model stays the same size on screen), the point lands where
    // the target does (the view's middle, or its free area's with a lens shift); then the orbit target takes its depth.
    const glm::vec3 f = camera_.forward(), rel = point - camera_.position();
    const glm::vec3 across = rel - f * glm::dot(rel, f);
    if (!std::isfinite(across.x) || !std::isfinite(across.y) || !std::isfinite(across.z)) return;
    camera_.target += across;
    camera_.targetDepthOf(point);
    status_ = "Centred the view on the pointer";
}

// Close in on the last stroke's place (the view's angle stays): a box round it a tenth the size of its Part.
void App::frameLastStroke() {
    const auto p = lastStrokePoint();
    if (!p) {
        status_ = "No stroke to frame yet";
        return;
    }
    const AABB part = doc_.partBounds(lastStrokePart_);
    const float r = std::max(glm::length(part.extent()) * 0.05f, 1e-4f);
    AABB box;
    box.expand(*p - glm::vec3(r));
    box.expand(*p + glm::vec3(r));
    frameView(box);
    status_ = "Framed the last stroke";
}

SDL_Keymod App::blenderMods(SDL_Keymod keyboard) const {
    // What the sculpting code reads: Alt inverts, Ctrl masks, Shift smooths (the classic meanings). Blender inverts
    // with Ctrl and masks with the Mask brush, or (5.1+, #77) with Alt held: Alt+drag masks, Ctrl+Alt+drag unmasks.
    // With Emulate 3 Button Mouse, Alt is the emulated middle button and means nothing here.
    SDL_Keymod out = keyboard & SDL_KMOD_SHIFT;
    const bool ctrl = (keyboard & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    // Ctrl+Shift stays itself: the visibility gestures, the Cut shapes and the selection brushes (Ctrl+Shift+B, the
    // brush tile), as in every style; Alt with it hides inside / cuts the other side (Discord, dm4nd).
    if (ctrl && (keyboard & SDL_KMOD_SHIFT)) {
        out = SDL_Keymod(SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT);
        if ((keyboard & SDL_KMOD_ALT) && !uiPrefs_.emulate3Button) out = SDL_Keymod(out | SDL_KMOD_LALT);
        return out;
    }
    if ((keyboard & SDL_KMOD_ALT) && !uiPrefs_.emulate3Button) {
        out = SDL_KMOD_LCTRL; // the mask brush Ctrl (not with Shift: that would hide)
        if (ctrl) out = SDL_Keymod(out | SDL_KMOD_LALT); // ... unmasking Ctrl+Alt
    } else if (maskBrushActive()) {
        if (!(keyboard & SDL_KMOD_SHIFT)) out |= SDL_KMOD_LCTRL; // Shift still smooths the surface
        if (ctrl) out |= SDL_KMOD_LALT;                          // Ctrl unmasks
    } else if (ctrl) {
        out |= SDL_KMOD_LALT;
    }
    return out;
}

bool App::maskBrushActive() const {
    return maskBrush_.on && blenderStyle() && brush_ == maskBrush_.brush && doc_.activeBrush == maskBrush_.custom &&
           paintMode_ == maskBrush_.paint && !guidesMode_;
}

void App::toggleMaskBrush() {
    if (maskBrushActive()) {
        maskBrush_.on = false;
        status_ = "Mask brush off";
        return;
    }
    maskBrush_ = {true, brush_, doc_.activeBrush, paintMode_};
    status_ = blenderStyle() ? "Mask brush: drag to mask, Ctrl+drag to unmask (M again: back to your brush)"
                             : "The Mask brush is for the Blender style; here, hold Ctrl to mask";
}

void App::hideGroupUnderCursor(bool isolate) {
    doc_.syncBvh();
    RayHit hit;
    if (!pick(mouseX_, mouseY_, hit)) {
        if (isolate && doc_.mesh.hasHidden()) runCommand("show_all");
        return;
    }
    const uint32_t group = doc_.mesh.facegroupAt(hit.triangle);
    if (!isolate) runCommand("hide_facegroup", {{"group", double(group)}});
    else if (facegroupIsolated(doc_.mesh, group)) runCommand("show_all");
    else runCommand("isolate_facegroup", {{"group", double(group)}});
}

bool App::importBlenderKeymap(const std::string& path) {
    std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    std::string text;
    if (f) text.assign(std::istreambuf_iterator<char>(f), {});
    if (!f && text.empty()) {
        status_ = "Could not read " + path;
        lastCommandOk_ = false;
        return false;
    }
    if (text.size() > 8u * 1024u * 1024u) {
        status_ = "That file is too big for a Blender keymap";
        lastCommandOk_ = false;
        return false;
    }
    BlenderKeymap keymap;
    std::string err;
    if (!parseBlenderKeymap(text, keymap, err)) {
        status_ = err;
        lastCommandOk_ = false;
        return false;
    }
    setInputStyle(2);
    std::vector<std::string> assigned;
    for (const BlenderKeyBinding& b : keymap.bindings) {
        if (!actions_.find(b.action)) continue;
        const bool first = std::find(assigned.begin(), assigned.end(), b.action) == assigned.end();
        actions_.assignShortcut(b.action, chordText(b.chord), !first);
        if (first) assigned.push_back(b.action);
    }
    status_ = "Blender keymap: " + std::to_string(keymap.bindings.size()) + " keys for " +
              std::to_string(assigned.size()) + " actions (" + std::to_string(keymap.skipped) +
              " Blender keys have no SculptForge equivalent). Saved automatically.";
    lastCommandOk_ = true;
    return true;
}

// ---------------------------------------------------------------------------
// Preferences > Navigation: hold keys and drag gestures (NavBindings.h)
// ---------------------------------------------------------------------------

// A key down that is bound to Hold to orbit / pan / zoom is remembered until it goes up (one at a time: the last pressed
// wins). Not while a shortcut is being captured (the press is the new key) and never from a text field (the caller gates
// on WantCaptureKeyboard, as quickRemeshKey's does).
void App::navHoldKey(SDL_Keycode key, SDL_Keymod mods, bool down) {
    if (!down) {
        if (key == navHoldKey_) navHoldKey_ = SDLK_UNKNOWN, navHoldMove_ = -1;
        return;
    }
    if (!capturingShortcut_.empty() || shortcutConflictOpen() || isModifierKey(key)) return;
    const Action* a = actions_.actionForChord(chordFromEvent(key, mods));
    if (!a) return;
    for (int i = 0; i < kNavMoves; ++i)
        if (a->id == kNavHoldActions[i]) {
            navHoldKey_ = key;
            navHoldMove_ = i;
            return;
        }
}

// The camera move a press on the canvas starts under Preferences > Navigation, or -1 for the key style's own gestures:
// a held hold key first, then a custom drag gesture matching the button and the keyboard's Ctrl / Shift / Alt exactly
// (the keyboard's, not the style's remapping or a pen button's Alt: the panel shows keyboard names).
int App::navMoveForPress(Uint8 button) const {
    if (navHoldMove_ >= 0) return navHoldMove_;
    if (!uiPrefs_.nav.any()) return -1;
    const SDL_Keymod keys = SDL_GetModState();
    return navDragMatch(uiPrefs_.nav, int(button), ctrlDown(keys), (keys & SDL_KMOD_SHIFT) != 0, (keys & SDL_KMOD_ALT) != 0);
}

// The panel's warnings, one line per problem, each saying who wins and what to change: a hold key another action has
// too; a left-button gesture with no modifier (never active); one gesture on two moves (the first in the list wins);
// a gesture the key style already uses for something else (the custom one wins; a gesture that already does this very
// move, like Shift+Middle for Pan, is no clash and gets no line).
std::vector<std::string> App::navWarningLines() const {
    std::vector<std::string> out;
    char line[512];
    for (int i = 0; i < kNavMoves; ++i)
        for (const std::string& alt : shortcutAlternatives(actions_.shortcutText(kNavHoldActions[i])))
            for (const Action* h : actions_.holdersOfShortcut(alt, kNavHoldActions[i]))
                out.push_back(std::string(tr(kNavMoveLabels[i])) + ": " + alt + " " + tr("is also") + " " + trAction(h->id, h->label));
    for (int i = 0; i < kNavMoves; ++i)
        if (const NavDrag& d = uiPrefs_.nav.drag[i]; d.set() && !d.usable())
            out.push_back(std::string(tr(kNavMoveLabels[i])) + ": " + tr("a plain left drag sculpts: add Ctrl, Shift or Alt"));
    for (int i = 0; i < kNavMoves; ++i) {
        const NavDrag& d = uiPrefs_.nav.drag[i];
        if (!d.usable()) continue;
        bool first = true; // the first move with this gesture: it wins, and its line speaks for the clash
        for (int j = 0; j < i; ++j)
            if (uiPrefs_.nav.drag[j] == d) first = false;
        if (!first) continue;
        for (int j = i + 1; j < kNavMoves; ++j)
            if (uiPrefs_.nav.drag[j] == d) {
                std::snprintf(line, sizeof line, tr("%s and %s both use %s: %s wins. Change one of them."), tr(kNavMoveLabels[i]),
                              tr(kNavMoveLabels[j]), navDragText(d).c_str(), tr(kNavMoveLabels[i]));
                out.emplace_back(line);
            }
        const char* was = navStyleGesture(uiPrefs_.inputStyle, d);
        if (was[0] && navStyleGestureMove(was) != i)
            out.push_back(std::string(tr(kNavMoveLabels[i])) + ": " + navDragText(d) + " " + tr("takes over") + " " + tr(was));
    }
    return out;
}

// Navigation defaults: the hold keys unbound, no custom gestures, the view keys the panel lists back to the key style's
// defaults, and the pen's side buttons as Preferences > Tablet's defaults.
void App::resetNavigationBindings() {
    for (const char* id : kNavHoldActions) actions_.resetShortcut(id);
    for (const char* id : {"view.frame", "view.frame_selected", "view.reset", "view.frame_last_stroke", "view.fly", "view.orbit_left", "view.orbit_right",
                           "view.orbit_up", "view.orbit_down", "view.pan_left", "view.pan_right", "view.pan_up", "view.pan_down",
                           "view.zoom_in", "view.zoom_out"})
        if (actions_.find(id)) actions_.resetShortcut(id);
    uiPrefs_.nav = NavBindings();
    uiPrefs_.tablet.buttons = TabletSettings().buttons;
    navHoldKey_ = SDLK_UNKNOWN;
    navHoldMove_ = -1;
    status_ = tr("Navigation bindings back to their defaults");
}

void App::drawInputStyleRow(float width) {
    ui::Segmented(*this, {"input.style_classic", "input.style_sculptforge", "input.style_blender", "input.style_maya"}, width);
}

void App::drawInputSection() {
    ImGui::TextDisabled("%s", tr("Style"));
    ImGui::SameLine();
    drawInputStyleRow();
    if (blenderStyle()) {
        bool emulate = uiPrefs_.emulateNumpad;
        if (ImGui::Checkbox(tr("Emulate Numpad"), &emulate)) setEmulateNumpad(emulate);
        ui::HelpAction(*this, "input.emulate_numpad");
    }
    if (classicStyle()) {
        float tap = float(uiPrefs_.frameDoubleTapMs);
        ImGui::SetNextItemWidth(160.0f * uiScale_);
        if (ui::SliderInside("##input.frame_tap", &tap, 0.0f, 1000.0f, tr("Frame double-tap %.0f ms")))
            uiPrefs_.frameDoubleTapMs = int(tap);
        ui::HelpText("Frame double-tap", nullptr,
                     "With several Parts, F frames the active Part and F twice within this time frames the whole "
                     "scene. 0: F always frames the whole scene.", "");
    }
    bool rightClickMenu = uiPrefs_.rightClickQuickMenu;
    if (ui::Checkbox("Right click opens the Quick Menu##input.right_click_menu", &rightClickMenu))
        uiPrefs_.rightClickQuickMenu = rightClickMenu;
    ui::HelpAction(*this, "input.right_click_menu");
    bool spaceCamera = uiPrefs_.spaceCamera;
    if (ui::Checkbox("Hold Space and drag to move the camera##input.space_camera", &spaceCamera))
        uiPrefs_.spaceCamera = spaceCamera;
    ui::HelpAction(*this, "input.space_camera");
    if (blenderStyle()) {
        bool emulate = uiPrefs_.emulate3Button;
        if (ui::Checkbox("Emulate 3 Button Mouse##input.emulate_3_button", &emulate)) uiPrefs_.emulate3Button = emulate;
        ui::HelpAction(*this, "input.emulate_3_button");
    }
    drawPressureStatus("input"); // the pen's pressure, with the troubleshooting link (Tablet.cpp)
    if (mayaStyle()) {
        int zoom = uiPrefs_.mayaZoomHorizontal ? 0 : 1;
        ImGui::TextDisabled("%s", tr("Zoom drag"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        const std::string zooms = std::string(tr("Sideways (Maya)")) + '\0' + tr("Up and down") + '\0';
        if (ImGui::Combo("##input.maya_zoom", &zoom, zooms.c_str())) uiPrefs_.mayaZoomHorizontal = zoom == 0;
        ui::HelpText("Zoom drag", nullptr,
                     "Alt+right drag zooms. Sideways (the default, as Maya's own dolly): drag right to zoom in, left to "
                     "zoom out. Up and down: drag up to zoom in, as the SculptForge style.",
                     "Preferences > Input");
    }
    ui::Checkbox("Invert zoom##input.invert_zoom", &uiPrefs_.invertZoom);
    ui::HelpText("Invert zoom", nullptr, "Turn zoom drags around (the mouse wheel stays as it is).", "Preferences > Input");
    ui::Checkbox("Invert twist##input.invert_twist", &uiPrefs_.invertTwist);
    ui::HelpText("Invert twist", nullptr,
                 "Roll the view against your fingers when you twist two fingers on a touch screen or trackpad. Off: the "
                 "view rolls with them. A rotation lock (Turntable, X or Z axis) ignores the twist.",
                 "Preferences > Input");
    {
        bool fingersNav = touchFingersNavigate(); // (Auto shows what it is: on once a pen has been used here)
        if (ui::Checkbox("Fingers navigate, pen sculpts##input.touch_finger_nav", &fingersNav)) uiPrefs_.touchFingerNav = fingersNav ? 1 : 0;
        ui::HelpText("Fingers navigate, pen sculpts", nullptr,
                     "On a touch screen with a pen: one finger turns the view, two fingers pan, pinch and twist it, a "
                     "two-finger tap undoes, and fingers resting beside the pen are ignored. Only the pen sculpts. It "
                     "starts on once a pen has been used on this computer (on Android a finger sculpts until you turn it on).",
                     "Preferences > Input");
    }
    ImGui::TextDisabled("%s", tr("Touch gestures (over the 3D view)"));
    ui::Checkbox("Two-finger tap undoes##input.touch_tap_undo", &uiPrefs_.touchTapUndo);
    ui::HelpText("Two-finger tap undoes", nullptr,
                 "Tap the 3D view with two fingers at once, quickly and without moving them, to undo. Panning, pinching "
                 "and twisting with two fingers still navigate. Touch screens only. On by default on Android.",
                 "Preferences > Input");
    ui::Checkbox("Three-finger tap redoes##input.touch_tap_redo", &uiPrefs_.touchTapRedo);
    ui::HelpText("Three-finger tap redoes", nullptr,
                 "Tap the 3D view with three fingers at once, quickly and without moving them, to redo.",
                 "Preferences > Input");
    ui::Checkbox("Four-finger tap toggles fullscreen##input.touch_tap_fullscreen", &uiPrefs_.touchTapFullscreen);
    ui::HelpText("Four-finger tap toggles fullscreen", nullptr,
                 "Tap the 3D view with four fingers at once, quickly and without moving them, to fill the screen (again: "
                 "back to a window).",
                 "Preferences > Input");
    ui::Checkbox("Three fingers up/down: Size##input.touch_drag_size", &uiPrefs_.touchDragSize);
    ui::HelpText("Three fingers up/down: Size", nullptr,
                 "Drag three fingers up on the 3D view to make the brush bigger, down to make it smaller. The drag "
                 "locks to up and down or to left and right once it starts, so it never changes both.",
                 "Preferences > Input");
    ui::Checkbox("Three fingers left/right: Intensity##input.touch_drag_intensity",
                 &uiPrefs_.touchDragIntensity);
    ui::HelpText("Three fingers left/right: Intensity", nullptr,
                 "Drag three fingers right on the 3D view for a stronger brush, left for a weaker one.",
                 "Preferences > Input");
    ui::Checkbox("Two-key shortcuts##input.two_key_shortcuts", &uiPrefs_.twoKeyShortcuts);
    ui::HelpText("Two-key shortcuts", nullptr,
                 "On: a key that is part of a two-key shortcut waits the Two-key window for its partner key. Off: every key with an action of its own runs the moment you press it, and two-key shortcuts work only on keys that do nothing alone.",
                 "Preferences > Input");
    {
        ImGui::TextDisabled("%s", tr("Two-key window"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderFloat("##input.two_key_window", &uiPrefs_.twoKeyWindow, kKeySequenceMin, kKeySequenceMax, "%.2f s");
        ui::HelpText("Two-key window", nullptr,
                     "How long the second key of a two-key shortcut (\"C then V\") has after the first, whether you press "
                     "the two together (either one first) or tap them in a row. A key that is part of a two-key shortcut "
                     "runs its own action once this time is up; every other key runs at once.",
                     "Preferences > Input");
    }
    {
        ImGui::TextDisabled("%s", tr("Pan and zoom key speed"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderFloat("##input.key_nav_speed", &uiPrefs_.keyNavSpeed, 0.1f, 5.0f, "%.1fx", ImGuiSliderFlags_Logarithmic);
        ui::HelpText("Pan and zoom key speed", nullptr,
                     "How fast the view moves while a Pan or Zoom key is held (Ctrl+Numpad 4, 6, 8 and 2 pan; Numpad Plus "
                     "and Minus zoom; rebind them in Hotkeys). 1x is a screen in about two seconds.",
                     "Preferences > Input");
    }
    ui::Checkbox("Wheel zooms toward the pointer##input.wheel_to_pointer", &uiPrefs_.wheelZoomToPointer);
    ui::HelpText("Wheel zooms toward the pointer", nullptr,
                 "The mouse wheel zooms toward the point of the model under the pointer, which stays under it, instead "
                 "of the middle of the view. On with Maya keys (choosing a style sets it), off with the others.",
                 "Preferences > Input");
    {
        ImGui::TextDisabled("%s", tr("Along the normal"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        const char* key = blenderStyle() || mayaStyle() ? "With Ctrl" : "With Alt";
        const std::string modes = std::string(tr(key)) + '\0' + tr("Always") + '\0' + tr("Never") + '\0';
        ImGui::Combo("##input.along_normal", &uiPrefs_.alongNormal, modes.c_str());
        ui::HelpText("Along the normal", nullptr,
                     "Move, Tendril, Elastic Tendril and KelvinGrab: with the invert key held as the stroke begins "
                     "(Alt; Ctrl in the Blender and Maya styles), the surface moves along the average normal under the "
                     "brush instead of across the screen, so it pulls straight out of the surface or pushes straight "
                     "in. Always: every stroke of those brushes does; Never: the key does nothing for them.",
                     "Preferences > Input");
    }
    {
        ImGui::TextDisabled("%s", tr("Slide Stamp rotates with"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        const std::string keys = std::string(tr("Shift")) + '\0' + tr("Ctrl") + '\0' + tr("Alt") + '\0' + tr("Off") + '\0';
        ImGui::Combo("##input.slide_rotate", &uiPrefs_.slideRotateKey, keys.c_str());
        ui::HelpText("Slide Stamp rotates with", nullptr,
                     "With the Slide Stamp stroke, hold this key after the stroke has begun and the stamp stays where it is while "
                     "its alpha turns toward the cursor; let go and it slides on with that turn. Held at the press it keeps its own "
                     "meaning (Shift smooths, Ctrl masks, Alt inverts). The turn belongs to that stroke: the brush's Angle is not "
                     "changed. Off: the key does nothing here.",
                     "Preferences > Input");
    }
    bool airStrokes = uiPrefs_.airStrokes;
    if (ui::Checkbox("Start strokes off the model##input.air_strokes", &airStrokes)) uiPrefs_.airStrokes = airStrokes;
    ui::HelpAction(*this, "input.air_strokes");
    bool shareSize = brushSettingsStore().shareSizeIntensity;
    if (ui::Checkbox("Share size and intensity across brushes##brush.share_size", &shareSize)) setShareBrushSize(shareSize);
    ui::HelpAction(*this, "brush.share_size");
    ui::ActionButton(*this, "input.import_blender", ImVec2(-FLT_MIN, 0), ui::Look::IconLabel);
    drawPackKeymapRows(); // keymaps from installed packs (PanelPacks.cpp)
    ImGui::TextDisabled("%s", tr("Rotation"));
    ImGui::SameLine();
    int rotation = std::clamp(uiPrefs_.orbitLock, 0, 3);
    ImGui::SetNextItemWidth(-1);
    const std::string rotations = std::string(tr("Free")) + '\0' + tr("Turntable") + '\0' + tr("X axis") + '\0' +
                                  tr("Z axis") + '\0';
    if (ImGui::Combo("##rotation_input", &rotation, rotations.c_str())) uiPrefs_.orbitLock = rotation;
    ui::HelpText("Rotation", nullptr,
                 "Free: the model turns about the screen's axes and can roll over the top. Turntable: it "
                 "stays upright, as in Blender or Maya. X axis, Z axis: it turns about that world axis only "
                 "(View > Orbit lock).",
                 "Preferences > Input");
    ui::Checkbox("Orbit around the pointer##input.orbit_at_pointer", &uiPrefs_.orbitAtPointer);
    ui::HelpText("Orbit around the pointer", nullptr,
                 "A rotation that starts over the model turns the view about the point under the pointer, and later "
                 "zooms work at that depth. Started over the background, it turns about the middle of the view while that is "
                 "on the model; when it is on empty space, it turns about where you last sculpted (if that is in view) "
                 "or the middle of the model, so the model stays put. In every key style.",
                 "Preferences > Input");
    {
        ImGui::TextDisabled("%s", tr("Mouse orbit speed"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderFloat("##input.mouse_orbit_speed", &uiPrefs_.mouseOrbitSpeed, kMouseOrbitSpeedMin, kMouseOrbitSpeedMax,
                           "%.2fx", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        ui::HelpText("Mouse orbit speed", nullptr,
                     "How far the view turns for each pixel a mouse or trackpad rotation drag moves, in every key style. 1x "
                     "is the usual turn; lower it if the view spins too fast. The pen has its own View speed in "
                     "Preferences > Tablet.",
                     "Preferences > Input");
    }
    drawRadialMenusSection(); // RadialMenu.cpp
    drawSpaceMouseSection();  // SpaceMouse.cpp
    drawControllerSection();  // Controller.cpp
}

// Preferences > Cursor (#88): the system cursor over the view and the brush ring.
void App::drawCursorSection() {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Viewport cursor"));
    const char* const kCursors[] = {"Crosshair##viewport_cursor", "Arrow##viewport_cursor"};
    for (int i = 0; i < 2; ++i) {
        ImGui::SameLine();
        if (ImGui::RadioButton(tr(kCursors[i]), uiPrefs_.viewportCursor == i)) uiPrefs_.viewportCursor = i;
        ui::HelpText("Viewport cursor", nullptr,
                     "The pointer over the 3D view: a crosshair (the default, as in most sculpting apps; it stays "
                     "while the view turns) or the arrow. Panels, menus and popups always show the arrow (or their "
                     "own resize and text cursors). Saved automatically.",
                     "Preferences > Cursor");
    }
    bool surfaceCursor = uiPrefs_.cursorFollowsSurface;
    if (ui::Checkbox("Cursor follows surface##input.surface_cursor", &surfaceCursor))
        uiPrefs_.cursorFollowsSurface = surfaceCursor;
    ui::HelpAction(*this, "input.surface_cursor");
    bool normalLine = uiPrefs_.showBrushNormalLine;
    if (ui::Checkbox("Show brush normal line##cursor.normal_line", &normalLine)) uiPrefs_.showBrushNormalLine = normalLine;
    ui::HelpAction(*this, "cursor.normal_line");
    bool hideRing = uiPrefs_.hideRingWhileStroking;
    if (ui::Checkbox("Hide ring while stroking##cursor.hide_ring_stroking", &hideRing)) uiPrefs_.hideRingWhileStroking = hideRing;
    ui::HelpAction(*this, "cursor.hide_ring_stroking");
}

void App::drawZIntensitySlider(const char* id) {
    // The stroke's own brush while one runs: the press must not turn the readout back to the main Intensity (#180).
    const bool smooth = (drag_ == Drag::Stroke ? strokeBrush_ : activeBrush()) == BrushType::Smooth;
    float& value = heldIntensity(); // the main one, Smooth's own, or the Shift / Ctrl brush's own (ModifierBrush.cpp)
    const std::string name = heldIntensityName();
    float shown = value * 100.0f;
    ui::DefaultNextOf(value, 100.0f);
    if (ui::SliderInside(id, &shown, 1.0f, 100.0f, p27_.barShortStrength ? "%.0f%%" : (name + " %.0f").c_str()))
        value = std::clamp(shown / 100.0f, 0.01f, 1.0f);
    ui::HelpTextKey(*this, name.c_str(), "ui.strength_popup",
                 smooth ? "How strongly Smooth works. Smooth keeps its own value: hold Shift to see and "
                          "set it. Ctrl+click to type."
                 : name != "Intensity"
                     ? "How strongly the Shift / Ctrl brush works. It keeps its own value: hold its key to see and set it. "
                       "Ctrl+click to type."
                 : paintMode_ ? "How strongly painting colours the surface (1-100); Ctrl+click to type."
                              : "How strongly each dab changes the surface (1-100). Holding Shift shows the Shift brush's own "
                                "value. Ctrl+click to type.",
                 "Draw");
}

// ---------------------------------------------------------------------------
// Ctrl+W
// ---------------------------------------------------------------------------

void App::groupMasked() {
    const auto remember = [this](uint32_t group) {
        groupedMasks_.push_back({doc_.activePart, undoTopStep(), group});
        if (groupedMasks_.size() > 8) groupedMasks_.erase(groupedMasks_.begin()); // (a press, its undo and redo)
    };
    // "Masked" is what From mask takes (a triangle whose corners average above 50%, visible, a quad whole), not any mask value above
    // 0: a faint mask (a blurred edge, a light stroke) or one only on hidden triangles used to run From mask, which found nothing, and Ctrl+W
    // did nothing at all the times it was pressed on one (a member: "works only sometimes"). Now it says why, and never merges.
    if (anyMasked(doc_.mesh) && trianglesFromMask(doc_.mesh).empty()) {
        lastCommandOk_ = false;
        std::vector<uint8_t> hidden;
        hidden.swap(doc_.mesh.hidden); // (would From mask find it with nothing hidden? then hiding is the reason, not the mask)
        const bool onlyHidden = !trianglesFromMask(doc_.mesh).empty();
        hidden.swap(doc_.mesh.hidden);
        status_ = onlyHidden ? "The masked part is hidden: show it first"
                             : "The mask is too light to make a group (under 50%): Sharpen Mask, or paint it again, then Ctrl+W";
        toastInViewport(status_);
        return;
    }
    if (anyMasked(doc_.mesh)) {
        const uint32_t group = nextFaceGroupId(doc_.mesh);
        runCommand("facegroup_from_mask");
        if (lastCommandOk_) {
            const std::string message = status_;
            runCommand("mask_clear");
            status_ = message;
            remember(group);
        }
    } else {
        // Pressed again with nothing masked and nothing done since (an undo of it included): the same group in another
        // colour, one undo step. Anything else keeps the old meaning, everything visible in one group.
        const auto last = std::find_if(groupedMasks_.begin(), groupedMasks_.end(), [this](const GroupedMask& g) {
            return g.part == doc_.activePart && g.topStep == undoTopStep();
        });
        if (last != groupedMasks_.end()) {
            const uint32_t from = last->group, group = nextFaceGroupId(doc_.mesh);
            runCommand("facegroup_reroll", {{"group", double(from)}});
            if (lastCommandOk_) remember(group);
        } else {
            groupedMasks_.clear();
            runCommand("facegroup_merge_visible");
        }
    }
    if (lastCommandOk_) renderSettings_.showFaceGroups = true; // like the panel's buttons: show the result
}

// ---------------------------------------------------------------------------
// Straight strokes
// ---------------------------------------------------------------------------

glm::vec2 App::constrainStroke(float x, float y) {
    // (Shift+Alt is the precision drag, not a Shift line)
    if (straight_.shiftAtStart || !(inputMods() & SDL_KMOD_SHIFT) || precisionHeld()) {
        straight_.active = false;
        return {x, y};
    }
    if (!straight_.active) {
        straight_.active = true;
        straight_.origin = glm::vec2(lastX_, lastY_); // the line starts where the stroke is when Shift goes down
    }
    const glm::vec2 d = glm::vec2(x, y) - straight_.origin;
    if (glm::length(d) < 1e-3f) return straight_.origin;
    constexpr float kStep = 3.14159265f / 4.0f; // 45 degrees
    const float angle = std::round(std::atan2(d.y, d.x) / kStep) * kStep;
    const glm::vec2 dir(std::cos(angle), std::sin(angle));
    return straight_.origin + dir * std::max(0.0f, glm::dot(d, dir));
}

// ---------------------------------------------------------------------------
// QuickMenu (Space)
// ---------------------------------------------------------------------------

void App::openQuickMenu() {
    if (quickMenu_.open && !quickMenu_.keyHeld) { // tapped open, tapped again: close
        quickMenu_.open = false;
        return;
    }
    closeStrokePopup();
    quickMenu_.open = true;
    quickMenu_.at = ImVec2(mouseX_, mouseY_);
    quickMenu_.openedAt = ImGui::GetTime();
    quickMenu_.keyHeld = true;
    quickMenu_.untilLeave = false;
    quickMenu_.openedFrame = ImGui::GetFrameCount();
    helpSearch_.reset("quickmenu"); // Search help starts empty; a tap of Space (not a held one) puts the cursor in it
}

void App::rightClickRelease() {
    const bool click = rightClick_.pending;
    rightClick_.pending = rightClick_.down = false;
    if (zsMenu_.armed) { // on a Forge Sphere: its menu instead (PanelForge Spheres.cpp)
        zsMenu_.armed = false;
        zsMenu_.open = click;
        return;
    }
    if (tubeMenu_.armed) { // on a point of the active tube: its menu instead (PanelTube.cpp)
        tubeMenu_.armed = false;
        tubeMenu_.open = click;
        return;
    }
    if (figMenu_.armed) { // on the View Figure: its menu instead
        figMenu_.armed = false;
        figMenu_.open = click;
        return;
    }
    if (!click || !uiPrefs_.rightClickQuickMenu) return;
    // Opened as a tap of Space would: it stays until a click elsewhere or Esc.
    quickMenu_.open = true;
    quickMenu_.at = ImVec2(rightClick_.x, rightClick_.y);
    quickMenu_.openedAt = ImGui::GetTime();
    quickMenu_.keyHeld = false;
    quickMenu_.untilLeave = false;
    quickMenu_.openedFrame = ImGui::GetFrameCount();
    helpSearch_.reset("quickmenu");
    if (!ui::TouchLayout()) helpSearch_.requestFocus("quickmenu"); // the cursor is in the box (fingers tap it: no keyboard unasked)
}

void App::quickMenuKeyUp() {
    if (!quickMenu_.keyHeld) return;
    quickMenu_.keyHeld = false;
    if (!quickMenu_.open) return;
    // Held: let go to close, unless the pointer is on the menu (then it stays until it leaves).
    const bool tap = ImGui::GetTime() - quickMenu_.openedAt < kQuickMenuTapSeconds;
    if (tap && !ui::TouchLayout()) helpSearch_.requestFocus("quickmenu");
    ImGuiWindow* w = ImGui::FindWindowByName("Quick Menu##quickmenu");
    const bool over = w && ImGui::IsMouseHoveringRect(w->Pos, ImVec2(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y), false);
    if (!tap && !over) quickMenu_.open = false;
    quickMenu_.untilLeave = !tap && over;
}

void App::drawQuickMenu() {
    if (!quickMenu_.open) return;
    if (pickerOpen() && ImGui::GetFrameCount() > quickMenu_.openedFrame + 1) { // a tile opened its picker
        quickMenu_.open = false;
        return;
    }
    const float s = uiScale_;
    const float tile = 56.0f * s;
    // As on the left shelf: a square picture with its caption under it (a square tile squashed the thumbnails).
    const ImVec2 tileSize(tile, tile + (fontSmall_ ? fontSmall_->FontSize : 12.0f) + 4.0f * s);
    const float width = 4 * tile + 3 * ImGui::GetStyle().ItemSpacing.x + 188.0f * s;
    ImGui::SetNextWindowPos(ImVec2(quickMenu_.at.x - width * 0.5f, quickMenu_.at.y - tile * 0.5f), ImGuiCond_Appearing);
    if (helpSearch_.showingResults("quickmenu") || helpSearch_.fieldHasKeyboard("quickmenu")) {
        // Search help's answers make the menu taller: it moves up to stay on the screen, and on a touch screen to the top, where
        // the on-screen keyboard (which rises over the lower half) does not cover the box.
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGuiWindow* self = ImGui::FindWindowByName(tr("Quick Menu##quickmenu"));
        const float h = self ? self->Size.y : 360.0f * s, margin = 6.0f * s;
        float y = quickMenu_.at.y - tile * 0.5f;
        // (Kept there while there are answers, not only while the keyboard is up: a finger on a row's button closes the keyboard,
        // and a menu that dropped back down under that finger ran the wrong row.)
        if (ui::TouchLayout()) y = shell_.title.y + shell_.title.h + 4.0f * s;
        y = std::clamp(y, margin, std::max(margin, vp->Size.y - h - margin));
        ImGui::SetNextWindowPos(ImVec2(std::max(4.0f * s, std::min(quickMenu_.at.x - width * 0.5f, vp->Size.x - width - 4.0f * s)), y),
                                ImGuiCond_Always);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::u32(theme::panelBg)); // the look's own grey, no blue tint, opaque
    bool close = false;
    if (ImGui::Begin(tr("Quick Menu##quickmenu"), nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing)) {
        // Search help on top (HelpSearch.h): typing replaces the menu below with the answers, clearing it brings it back.
        const float menuW = 4 * tile + 3 * ImGui::GetStyle().ItemSpacing.x + 188.0f * s + 8.0f * s;
        const HelpSearch::Drawn found = helpSearch_.draw(*this, "quickmenu", menuW, false);
        if (found.done) close = true;
        if (found.active) ImGui::Dummy(ImVec2(menuW, 1.0f));
        else ImGui::Separator();
        if (!found.active) {
        ImGui::BeginGroup();
        drawBrushTile("##qm_brush", tileSize);
        ImGui::SameLine();
        drawStrokeTile("##qm_stroke", tileSize);
        ImGui::SameLine();
        drawAlphaTile("##qm_alpha", tileSize);
        ImGui::SameLine();
        drawMaterialTile("##qm_material", tileSize);
        // The view toggles under the tiles (a member's request): X-Ray, the surface cursor and the PBR view, one row.
        const float viewW = (4.0f * tile + ImGui::GetStyle().ItemSpacing.x) / 3.0f; // (the tiles' width less two gaps, over three)
        ui::ActionButton(*this, "view.xray", ImVec2(viewW, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "view.cursor_surface", ImVec2(viewW, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "view.pbr_toggle", ImVec2(viewW, 0));
        ui::ActionButton(*this, "cursor.normal_line", ImVec2(4.0f * tile + 3.0f * ImGui::GetStyle().ItemSpacing.x, 0)); // (its own row: the label is long)
        // X-Ray's See-through amount right under its button: the Parts panel's own slider, so one value everywhere.
        drawSeeThroughSlider("##qm_seethrough", true, 4.0f * tile + 3.0f * ImGui::GetStyle().ItemSpacing.x); // (an auto-sized window: never -1)
        // The symmetry switches (a member's request: X is turned off often): the toolbar buttons' own actions, so the
        // state, the undo and the key hints are the same everywhere.
        ui::Segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"},
                      4.0f * tile + 3.0f * ImGui::GetStyle().ItemSpacing.x);
        ImGui::EndGroup();
        ImGui::SameLine(0.0f, 8.0f * s);
        ImGui::BeginGroup();
        const float sw = 180.0f * s; // "Size 60 px  289 mm" whole
        ImGui::SetNextItemWidth(sw);
        drawSizeSlider("##qm_drawsize", "Quick Menu", "Brush radius in screen pixels (0.5 to 800). Right-click: Show brush size in mm.");
        float focal = focalShift_ * 100.0f;
        ImGui::SetNextItemWidth(sw);
        ui::DefaultNextOf(focalShift_, 100.0f); // (right-click: Reset to default, ValueReset.h)
        if (ui::SliderInside("##qm_focal", &focal, -100.0f, 100.0f, "Falloff %.0f")) focalShift_ = focal / 100.0f;
        ui::HelpTextKey(*this, "Falloff", "ui.focal_popup", "Below 0: a broad, hard tip. Above 0: a soft point.", "Quick Menu");
        const bool smooth = activeBrush() == BrushType::Smooth;
        float& zValue = heldIntensity(); // (Smooth's or the Shift / Ctrl brush's own while its key is held)
        const std::string zName = heldIntensityName() + " %.0f";
        float z = zValue * 100.0f;
        ImGui::SetNextItemWidth(sw);
        ui::DefaultNextOf(zValue, 100.0f);
        if (ui::SliderInside("##qm_z", &z, 1.0f, 100.0f, zName.c_str()))
            zValue = z / 100.0f;
        ui::HelpTextKey(*this, "Intensity", "ui.strength_popup",
                     paintMode_ && !smooth ? "How strongly painting colours the surface." : "How strongly the brush changes the surface.",
                     "Quick Menu");
        if (paintMode_) { // Intensity above is the Colour intensity (#164): the same slider twice would only confuse
            ImGui::Dummy(ImVec2(sw, ImGui::GetFrameHeight()));
        } else {
            float rgb = rgbIntensity_ * 100.0f;
            ImGui::SetNextItemWidth(sw);
            ui::DefaultNextOf(rgbIntensity_, 100.0f);
            if (ui::SliderInside("##qm_rgb", &rgb, 1.0f, 100.0f, "Colour intensity %.0f")) rgbIntensity_ = rgb / 100.0f;
            ui::HelpTextKey(*this, "Colour intensity", "ui.rgb_popup", "How strongly painting colours the surface.", "Quick Menu");
        }
        ImGui::EndGroup();
        ui::Segmented(*this, {"draw.raise", "draw.lower"}, 2 * tile + ImGui::GetStyle().ItemSpacing.x);
        ImGui::SameLine();
        ui::Segmented(*this, {"draw.sculpt", "draw.paint"}, 2 * tile + ImGui::GetStyle().ItemSpacing.x);
        ImGui::SameLine();
        ui::ActionButton(*this, "draw.rgb");
        // Remesh and Remove Hidden one right click away (a member request, in both layouts): Quick Remesh
        // (the Voxel Remesh at Tool > Remesh's Resolution, in the background), Quad Remesh and Remove Hidden. One row, no rings.
        const float third = (width - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f; // (the rows above)
        ui::ActionButton(*this, "geometry.quick_remesh", ImVec2(third, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "geometry.qremesh", ImVec2(third, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "visibility.delete_hidden", ImVec2(third, 0));
        } // (!found.active: the menu itself)
        const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (clicked && !hovered && ImGui::GetFrameCount() > quickMenu_.openedFrame + 1) close = true;
        // Space was let go while pointing at it: moving off it closes it.
        if (quickMenu_.untilLeave && !hovered && !ImGui::IsAnyItemActive()) close = true;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (close) quickMenu_.open = false;
}

// ---------------------------------------------------------------------------
// Start strokes off the model (#62)
// ---------------------------------------------------------------------------

// A left press on the background (no surface under it): with the preference on, the stroke waits until the drag
// reaches the model. Alt (subtract) waits too: it only flips the direction, so a pan needs Lock camera off (or the
// middle button). Ctrl+Shift still draws the hide / show shapes; the mask shapes (MaskLasso, MaskRect) and every
// other tool took the press before this. Over another visible Part (not in X-Ray, where the others are see-through
// and the press is background), or a few points off the active one, the stroke waits whatever the preference says: that
// press never turns the view or pans it (the brush works on the active
// Part only, so it sculpts once the drag reaches it).
bool App::airStrokeMouseDown(float x, float y, SDL_Keymod mod) {
    if (!airStrokeStarts(uiPrefs_.airStrokes, !uiPrefs_.airStrokes && pressNearPart(x, y), ctrlDown(mod) && (mod & SDL_KMOD_SHIFT),
                         previewLod_ >= 0 || !insertType_.empty()))
        return false;
    drag_ = Drag::AirStroke;
    airMask_ = ctrlDown(mod) && !(mod & SDL_KMOD_SHIFT);
    airClear_ = ctrlAlone();
    airMoved_ = false;
    airX_ = x;
    airY_ = y;
    return true;
}

// A press that missed the active Part but is over another visible one, or within kPartPickTolerance of the active one.
// Only with a Part to sculpt (a hidden one has no surface to wait for).
bool App::pressNearPart(float x, float y) {
    if (!doc_.activePartInfo().visible) return false;
    if (doc_.partCount() > 1 && !renderSettings_.xray && pickPart(x, y) >= 0) return true; // (X-Ray: the others are see-through, background)
    static const float kRing[8][2] = {{1, 0}, {0.7071f, 0.7071f}, {0, 1}, {-0.7071f, 0.7071f}, {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f}};
    RayHit hit;
    for (const auto& d : kRing)
        if (pick(x + d[0] * kPartPickTolerance, y + d[1] * kPartPickTolerance, hit)) return true;
    return false;
}

// The waiting stroke begins at the first point over the surface, exactly as a press there would: the stroke path,
// LazyMouse and the first dab start from that point, so nothing jumps from where the drag began.
void App::airStrokeTo(float x, float y) {
    if (!airMoved_ && std::hypot(x - airX_, y - airY_) >= 4.0f) airMoved_ = true;
    doc_.syncBvh();
    RayHit hit;
    if (!pick(x, y, hit)) return;
    drag_ = Drag::None;
    if (airMask_) {
        beginMaskStroke(x, y);
        if (drag_ == Drag::Stroke && maskClickPending_) { // (a Ctrl+press on the model waits to tell a click)
            maskClickPending_ = false;
            firstDab(x, y);
        }
    } else {
        beginSurfaceStroke(x, y, hit, inputMods()); // (the Face group brush too: a press that began beside the model still picks or paints a group)
        if (drag_ == Drag::Orbit) drag_ = Drag::None; // (the active layer's weight is 0: never turn the view)
    }
}

// Let go before reaching the model: a Ctrl+click inverts the mask, and a Ctrl+drag, which covered none of the model,
// clears it, as a mask shape would.
void App::airStrokeRelease() {
    if (airMask_ && !airMoved_) runCommand("mask_invert");
    else if (airClear_ && airMoved_ && anyMasked(doc_.mesh)) {
        runCommand("mask_clear");
        noteMaskCleared(true);
    }
}

void App::drawAirStrokeIndicator() {
    if (!uiPrefs_.airStrokes) return;
    // (below a top timeline; Don't show again and Preferences > Hints hide it, U11)
    drawViewportHint("air_strokes", tr("Strokes start off the model"), theme::u32(theme::accent),
                     wholeCanvasRect().y + timelineTopInset_ + 8.0f * uiScale_);
}

} // namespace sf
