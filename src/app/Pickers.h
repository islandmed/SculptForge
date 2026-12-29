// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// classic pop-up pickers: brush grid (B; type letters to choose), stroke,
// alpha and material (M) grids, and the Size / Strength sliders at the
// cursor (S / I). Also the thumbnail tile every grid and the Library draw.
#pragma once

#include <imgui.h>

#include <functional>
#include <string>
#include <vector>

namespace sf {

class App;

enum class Picker { Brush, Stroke, Alpha, Material };
enum class GridMode { Popup, Palette };

// Opens a picker with its top-left at `anchor` (beside a shelf tile). A negative anchor.x opens it
// under the mouse, as the keyboard shortcuts do.
void openPicker(Picker picker, ImVec2 anchor);
// The brush picker in "add to bottom shelf" mode (the shelf's [+] tile): picking adds instead of selecting.
void openBrushPickerForShelf(ImVec2 anchor);
bool pickerOpen(); // any picker or size/strength pop-up is showing
void dismissPickers(); // close them (Android's Back)
void drawPickers(App& app);
// The brush grid, reused by the Brush palette.
void drawBrushGrid(App& app, GridMode mode);
// The alpha and material grids, reused by the Alpha and Material palettes.
void drawAlphaGrid(App& app, GridMode mode);
void drawMaterialGrid(App& app, GridMode mode);
void drawStrokeGrid(App& app, GridMode mode);
// The right-click menu of a custom Lit Sphere (#124), inside an open pop-up: Rename..., Move to folder, Remove.
// `beforeRemove` runs just before it is removed (the picker puts its hover preview back).
void litsphereMenu(App& app, int index, const std::function<void()>& beforeRemove = {});
// How the material lists (pickers, Material palette, Library) group their looks: Studio, the default look and your
// ungrouped Lit Spheres first with no heading, then Favourites, then each family of the built-in looks, then the
// sub-folders of your Lit Spheres folder. `group` is the heading ("" = none); the rank is its place in that order.
bool materialMatches(int index, const std::string& name, const std::string& needle); // needle: lowerUtf8
std::string materialListGroup(const App& app, int index);
int materialListGroupRank(const App& app, const std::string& group);
// "Add to favourites" / "Remove from favourites" for a look, inside an open menu (right-click on its tile).
void materialFavouriteItem(App& app, int index);
// The VDM brush's maps (built-in and library), reused by Brush > Vector Displacement; picking one makes the VDM
// brush the brush. The Alpha picker shows them first while the VDM brush is the brush.
void drawVdmGrid(App& app, GridMode mode);

// The shapes Insert on the model places (Tool > Parts > Append > Insert on the model, and the picker's Insert group), and a
// shape's label ("quadsphere" -> "Quad Sphere").
const std::vector<std::string>& insertShapeTypes();
std::string insertShapeLabel(const std::string& type);

// One brush of the picker, the Library Brush tab and the shelves.
struct BrushItem {
    enum class Kind { Type, Paint, Recipe, File, Guides, FaceGroup, Insert } kind = Kind::Type; // Guides: QRemesh Guides (PanelRetopo.cpp); FaceGroup: the Face group brush (PanelFaceGroupBrush.cpp); Insert: Append > Insert on the model started from the picker (path: "shape:<type>", "set:<path>", "set-file", "set-folder")
    int index = -1;   // BrushType (Type) or doc.brushes index (Recipe)
    std::string name; // shown under the tile
    std::string path; // .sfbrush (File)
    std::string description;
    std::string tag;        // "gallery", "studio", "unsaved"... (Recipe)
    std::string pack;       // the brush pack it belongs to (a built-in or installed pack's recipe), or ""
    std::string id() const; // stable across frames: "type:Clay", "recipe:Dragon Scales", "file:<path>"
};

// Shared by the pickers, the Library and (through ui ids) the shelves; they read App internals.
struct PickerUi {
    static std::vector<BrushItem> brushItems(App& app, bool libraryFiles);
    static bool isActive(const App& app, const BrushItem& item);
    static void select(App& app, const BrushItem& item);
    static ImTextureID thumbnail(App& app, const BrushItem& item);
    // Opens a slider under the mouse (S / U / I / O): Size, Intensity (Smooth's own while Shift is
    // held or Smooth is the brush), Colour intensity or Falloff.
    enum class Slider { DrawSize, ZIntensity, RgbIntensity, FocalShift };
    static void sizePopup(App& app, Slider which);
    // The material grid's hover preview (Scene | This Part): the material it shows as chosen (the scene's, or in This Part
    // mode the active Part's own; while a preview runs, the one it goes back to), and ending a preview (the scene's
    // material, or the Part's own, back to what it was).
    static int shownMaterial(const App& app);
    static void endMaterialPreview(App& app);
    // The open slider's knob (its current value) in window coordinates, as last drawn; false when none is open.
    static bool sliderKnob(ImVec2& knob);
    static bool sliderGrabsPress(); // a press now takes the knob of a pop-up whose bar sits below a small ring (it starts no stroke)
    static float sortOverflow(); // UI tests: how far the last Sort button ended past its window's right edge (<= 0: whole)
    static bool sliderRect(ImVec2& lo, ImVec2& hi); // the S / U / I / O pop-up's window, as drawn (UI tests: size_popup_*)
    // While Size (S) or Falloff (O) is open (#138): where it opened (window coordinates), which, and the value it is
    // setting: the number being typed (not applied before Enter), else the current one. Size and Falloff show a ring;
    // Intensity (U, I) is a disc inside it, 0..1. False otherwise.
    // True when the open slider is following the pointer: it has moved sideways from where the key opened it (and the
    // knob was not grabbed or a number typed). A click then keeps the value and starts nothing (App::handleEvent).
    static bool sliderFollowing(const App& app);
    static bool sliderPreview(const App& app, ImVec2& at, Slider& which, float& value);
};

// The sort menu of an asset list: a small "A-Z v" button that opens A-Z, Recent and (with `packs`) Pack. `pref`
// holds the core/ListSort.h id and is saved with the preferences. Returns true when the order changed.
bool SortMenu(const char* id, std::string& pref, bool packs = true);
float SortMenuWidth(); // room to leave for it beside a filter field

// Where a brush (BrushItem::id) is in the recently used list (0 = last used), -1 when not in it; the place of a
// built-in brush pack in the packs' order, -1 for other packs.
int brushRecentRank(const std::string& id);
int builtinBrushPackRank(const std::string& pack);

// Action id of a brush for the shelves ("brush.clay", "brush.paint", "brush.recipe.<name>").
std::string brushActionId(const BrushItem& item);
const char* brushTypeDescription(int brushType); // BrushType, or kPaintBrush
// Where a custom brush comes from, in words ("From the community gallery, ..."; PanelBrushLibrary.cpp).
std::string brushOriginText(const struct BrushRecipe& recipe);

// A thumbnail tile: the image (or `glyph` on a dark square while it loads), the label under it,
// accent outline when selected. `id` must be unique in the window. Returns true on click; check
// ImGui::IsItemHovered() / IsMouseDoubleClicked() after it for more.
// `labelLines` > 1 wraps a long label at its spaces onto that many lines (the last one elides) instead of cutting it short.
bool AssetTile(const char* id, ImTextureID texture, const char* glyph, const std::string& label, float thumbSize,
               bool selected, const char* badge = nullptr, bool dim = false, int labelLines = 1);
// Draws the 1.5x hover "glow" of the tile under the mouse (call once the grid is drawn).
// `draw` false: this grid has none (its tiles only lift).
void AssetTileHoverGlow(bool draw = true);

} // namespace sf
