// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Widgets every panel uses, so Ctrl-hover help and UI customization come for free.
#pragma once

#include "app/Theme.h"
#include "app/ValueReset.h"
#include "core/AiProvenance.h"

#include <imgui.h>

#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace sf {
class App;
}

namespace sf::ui {

enum class Look { Label, Icon, IconLabel, Tile };

// A Part's AI provenance tag for the interface: "Hunyuan3D 2.1 (Tencent), tencent-hunyuan3d-2-1.hf.space, 2026-11-23
// (sculpting base)", the pass translated; "" for a Part no AI made.
std::string AiProvenanceText(const AiProvenance& ai);

// Runs the action on click; toggles draw with the accent when checked(); shows Ctrl-hover help;
// is a Ctrl+Alt drag source in customize mode. Ctrl+Alt+click (outside customize mode) assigns
// a shortcut. Returns true when the action ran.
bool ActionButton(App& app, const char* actionId, ImVec2 size = {}, Look look = Look::Label);
// How a toggle that is on looks (docs/ui-design.md §10). A mode action picks the current tool or mode of its
// group (Draw/Move/Scale/Rotate, Sculpt/Paint, a brush, MaskPen/MaskLasso...) and gets the accent fill; every
// other toggle is an option (Raise, X, Pressure > Strength, Mask, Menus) and gets a raised grey with an accent
// underline, so the accent marks one thing per group.
bool IsModeAction(std::string_view actionId);
// One side of a secondary either/or pair (Raise | Lower): always drawn as segments, the chosen one a raised grey with a
// bright label and no underline, so it reads as a selector rather than as two on/off options.
bool IsChoiceAction(std::string_view actionId);
// The 2 px accent mark of an option that is on: along the bottom of the rect, or down its left side.
void DrawOnMark(ImDrawList* drawList, ImVec2 min, ImVec2 max, bool side = false);
// Adjacent toggle buttons that read as one control (Raise | Lower, X | Y | Z); width -1 fills the line.
void Segmented(App& app, std::initializer_list<const char*> actionIds, float width = -1.0f);
// ImGui::Checkbox with an outline round the box while it is unchecked, so an off box doesn't vanish on panelBg.
bool Checkbox(const char* label, bool* v);
// A one-icon button ("x", "-") with the glyph centred by its ink, not its advance and the icon font's baseline offset,
// which left Lucide's X low and to one side (#98). `id` is an ImGui id ("##lbclose").
bool GlyphButton(const char* id, const char* glyph, ImVec2 size);
// Dismiss controls (the X and Close / Got it / Not now / Later of every card, banner, hint and window a first start or an
// update shows) on fingers: each hit area is at least kMinTouchTarget (Apple's 44 pt = logical px) both ways, even where the
// glyph stays small (owner 12-07, iPad: "one of the close buttons on the last screen is super tiny"). Mouse layouts are as before.
// Every dismiss control files its hit rect here, so a UI test can assert them all (DismissStats, the dismiss_* values).
inline constexpr float kMinTouchTarget = 44.0f;
inline constexpr float kTouchRowPitch = 48.0f; // a finger-sized menu row (Android's 48 dp), logical px: times the UI scale
void SetTouchLayout(bool touch); // App sets it each frame: Android, iPad, or a UI test's touch_display
bool TouchLayout();
// The X glyph of a dismiss control: on fingers at least 8 x the UI scale from the centre to an arm's end (24 px across at 150 %),
// so it reads as a close button as well as taking a tap; `half` as given on a mouse layout (owner 12-07: "super tiny").
float CloseGlyphHalf(float half, float uiScale);
// Two diagonal strokes of `half` round `centre` (the cards' X).
void DrawCloseGlyph(ImDrawList* drawList, ImVec2 centre, float half, ImU32 col, float weight);
// A control centre kept inside the window on finger layouts: a card scaled to fit a phone (App::... min scale) can be wider than the
// screen, and its X at the card's corner would then be off screen. Mouse layouts: as given.
ImVec2 OnScreen(ImVec2 centre, float visual);
// A hit area of `visual` px on a mouse layout, at least kMinTouchTarget on a finger layout.
float TouchHit(float visual);
// Menu rows on fingers (owner 12-13, the File menu on a phone): while one lives, MenuItem / Selectable / BeginMenu rows are at least
// `pitch` px apart (48 dp x the UI scale) and each takes the whole pitch as its hit area (ImGui spreads a selectable over the item
// spacing), so no row is a thin line of text to aim at. Nothing changes on a mouse layout.
class TouchRows {
public:
    explicit TouchRows(float pitch);
    ~TouchRows();
    static float Pitch(float uiScale); // kTouchRowPitch x the UI scale, or the pitch a TouchPitch scope sets
    TouchRows(const TouchRows&) = delete;
    TouchRows& operator=(const TouchRows&) = delete;
private:
    bool pushed_ = false;
};
// While one lives, the rows that ask TouchRows::Pitch are `pitch` px apart (0: as ever). A tablet's File menu: a true 48 dp, where 48 x the
// UI scale is 62-72 pt on an iPad (owner 12-31, iPad 12.9: "it's massive"); never less than a row of text needs.
class TouchPitch {
public:
    explicit TouchPitch(float pitch);
    ~TouchPitch();
    TouchPitch(const TouchPitch&) = delete;
    TouchPitch& operator=(const TouchPitch&) = delete;
private:
    float before_;
};
// A phone or a small tablet on fingers (short side under 600 dp): menu rows leave out their keyboard shortcuts, which crowd the
// row's edge there ("Ctrl+Shift+S" against the scrollbar at 360 dp) and need a keyboard few phones have.
bool TouchShortcutsHidden(float uiScale);
// Paste for a text field on finger layouts (iPadOS: SDL's text field refuses the system's Paste, app/SoftKeyboard.h): a labeled
// button that adds the clipboard's text to `buf` (`size` bytes); nothing is drawn on a mouse layout (Ctrl+V works there).
// `label` carries the field's id ("Paste##brushlab.prompt"). True when it pasted. PasteButtonWidth: 0 on a mouse layout.
bool PasteButton(const char* label, char* buf, size_t size, bool multiline = false);
float PasteButtonWidth(const char* label);
// A button that puts something away: ImGui::Button (or SmallButton) on a mouse layout; on fingers at least 44 x 44.
bool DismissButton(const char* label, ImVec2 size = {}, bool small = false);
// The one step a panel is for (Generate, Allow and generate): an ImGui::Button in the accent colour.
bool AccentButton(const char* label, ImVec2 size = {});
// An invisible button of `visual` px (at least 44 on fingers) centred on `centre`, over a control the caller draws itself (a
// card's round X, a footer pill). Check ImGui::IsItemHovered / IsItemClicked right after, as with InvisibleButton.
bool DismissHit(const char* id, ImVec2 centre, ImVec2 visual);
// A window's own title-bar X (ImGui draws it font-size small and takes only its middle half as hit area): call right after
// Begin(name, &open): on fingers a 44 px area round it closes the window too.
void TitleCloseHit(bool* open);
// Files the last item's rect as a dismiss control (the helpers above do; a control drawn another way calls it).
void NoteDismiss(const char* id);
struct DismissStats {
    int count = 0;       // dismiss controls drawn in the last frame
    int inside = 0;      // of them, whole inside the window (a way out the finger can reach)
    float minSide = 0;   // the smallest side of any hit rect (0 when none)
    float outside = 0;   // how far any hit rect reaches past the window (0: all inside)
    ImVec4 lastRect{};   // the most recent rect
};
DismissStats DismissFrameStats();

// Draws a one-icon `glyph` centred by its ink in the rect a..b (a longer text is centred by its size).
void CentredGlyph(ImDrawList* drawList, ImFont* font, ImVec2 a, ImVec2 b, ImU32 col, const char* glyph);
// "Managed by your studio" (with a lock) on the line after a setting a studio's policy file locks
// (core/ManagedPolicy.h); hovering names the organisation and the policy file.
void ManagedBadge();
// "Managed by your studio", or "Managed by Acme Animation" with the policy's organisation, translated.
std::string ManagedByText();
// The next item on the same line at `cursorPosX` (ImGui::GetCursorPosX() terms, window-relative). ImGui::SameLine(x) adds the
// enclosing group's offset to x, and GetCursorPosX() already holds it: inside the task menus' group (beside their section
// list) a column or a right-edge button placed with SameLine(x) landed past the panel's edge.
void SameLineAt(float cursorPosX);
// Ctrl-hover help for the last item.
// "Remove Create cube from My Panel" / "... from shelf": the right-click entry that names the item it removes.
std::string RemoveFromLabel(const std::string& name, bool panel);
void HelpText(const char* title, const char* shortcut, const char* description, const char* path = nullptr);
void HelpAction(App& app, const char* actionId);
// Help search's Show me: the control drawn for ACTIONID (any button, menu row or segment that calls HelpAction) is
// scrolled into view and outlined in the accent for SECONDS.
void FlashAction(const std::string& actionId, double seconds);
// HelpText for a control that has no button of its own (a slider, a title-bar field) but a key of its own: the key is the
// action's chord now, so a rebind or the Classic sculpting keys show in its Ctrl-help and its plain tooltip.
void HelpTextKey(App& app, const char* title, const char* actionId, const char* description, const char* path = nullptr);
// classic slider with its label drawn inside the frame ("Size 60"), a quiet fill and a thin neutral bar
// along the bottom (the accent only while dragging).
bool SliderInside(const char* id, float* v, float lo, float hi, const char* format, ImGuiSliderFlags flags = 0);
// A slider over a value the command stores (not edited in place): shows `stored`, follows the drag, and returns true on
// the frame it is let go, with the dragged value in *out. A plain `float v = stored; SliderFloat(&v); if
// (IsItemDeactivatedAfterEdit()) run(v)` commits the OLD value: the release frame has no drag update and v is the stored copy.
bool SliderOnRelease(const char* id, float stored, float lo, float hi, const char* format, float* out);
// Widths a control needs to show its whole label (in the interface language), for rows that put a pair side by side
// only when both fit: a button, a SliderInside showing `value` with `format` (%d reads as a whole number, as
// tray::SliderInt shows it), a Checkbox.
float ButtonWidth(const char* label);
float SliderWidth(const char* format, double value);
float CheckboxWidth(const char* label);

// Hover and keyboard focus (docs/ui-design.md §10): every labelled item gets the look's ring (an accent border,
// Phosphor's glow, Blueprint's cyan line, Classic's warm edge) that eases in over ~100 ms; tiles lift instead.
// Animations only keep the main loop drawing while they run (HoverAnimating); Reduce motion makes them instant
// and turns the lift's scaling off.
// Eased 0-1 for `id` heading to `on` (instant under Reduce motion). Items that were never on cost nothing.
float HoverAmount(ImGuiID id, bool on);
// The last item is hovered (or, last frame, was hovered: before the item is drawn) or has the keyboard focus.
bool HoveredOrFocused(ImGuiID id);
// The item `id` draws its own hover (tiles, the canvas): no ring for it this frame.
void NoHoverRing(ImGuiID id);
bool HoverAnimating();
// The floating window (a card, a panel, a pop-up; not the shell around the view) on top at `p` as last drawn, or
// null. For a press before ImGui's next frame: its hover is a frame behind, and the press of a pointer that jumps
// there (a pen landing, a tap, a click in the same batch of events as the move) must not reach the canvas (#161).
const char* FloatingWindowAt(ImVec2 p);
// A pen without hover (an Apple Pencil on most iPads) lifts from a panel and lands on the model with its motion and its touch in
// one frame: ImGui still says the pointer is over that panel, and the press would be the panel's. Called with the press, before
// anything asks: where no window is under the pen, none is hovered. An open pop-up goes on wanting the mouse (its own rules).
void PenLandedAt(ImVec2 p);
// The window being drawn (call right after its Begin) goes just above the shell's frames and strips and under every floating
// window (a card, a panel, the User Guide): a strip over the canvas (the Timeline) must never cover a window's header, whichever
// of them was made, shown or clicked last (ImGui puts a new or clicked window on top of the list).
void KeepUnderFloatingWindows();
// A text field has the keyboard (an InputText, a slider's typed number, the command palette's search): no app shortcut
// may fire, whatever its key (Ctrl+A selects the field's text, B types a B). Live: ImGui's io.WantTextInput only
// updates at the start of the next frame, and a key that arrives right after the click that opened the field is
// handled before it (Ctrl+A ran Mask All, 11-23).
bool TextFieldFocused();
// For UI tests: the rings and lifted tiles drawn in the last frame.
int HoverRingsShown();
int HoverLiftsShown();
bool ReduceMotion();
// A tile that lifts on hover: begin after its InvisibleButton (draws the shadow), draw the tile, then end (scales
// what was drawn by up to 1.05 about the centre and adds the glow ring). Draw-only: the layout never moves.
struct TileLift {
    ImDrawList* dl = nullptr;
    int vtx = 0;
    ImVec2 min, max;
    float t = 0.0f;
    bool clip = false;
};
TileLift BeginTileLift(ImVec2 min, ImVec2 max, float rounding = 4.0f);
void EndTileLift(const TileLift& lift, float rounding = 4.0f);
// Ends the lift when it goes out of scope (tiles drawn by several functions, or with early returns).
struct TileLiftScope {
    TileLift lift;
    ~TileLiftScope() { EndTileLift(lift); }
};
// Draws this frame's hover and focus rings; call once, after every window and before DrawHelp.
void DrawHover(App& app);
// UI tests (audit_pins): the items a palette body draws between Begin and Gaps that were not offered as a My Panel / shelf entry,
// as "palette/section/label" (items drawn while PinPalette names a palette; popups and other windows are not its controls).
void PinAuditBegin();
std::vector<std::string> PinAuditGaps();
void PinAuditEnd();

// Customize mode: shelves this payload ("SF_UIITEM") is dragged from and dropped on.
enum Shelf { ShelfNone = -1, ShelfTop, ShelfLeft, ShelfRight, ShelfBottom };
struct UiItemPayload {
    char id[128] = ""; // (a "control:<scope>/<key>" item can be long)
    int fromShelf = ShelfNone;
    int fromIndex = -1;
};
inline constexpr const char* kUiItemPayload = "SF_UIITEM";
// Where the next ActionButton / UiItemDragSource sits (shelves call this before drawing an item).
void SetNextItemOrigin(int shelf, int index);
// Makes the last item a Ctrl+Alt drag source in customize mode (for widgets that aren't ActionButtons).
bool UiItemDragSource(App& app, const char* itemId, const char* label);

// My Panel (PanelMyPanel.cpp) and the shelves (Shell.cpp drawShelf): hold Alt and drag a button, a section header or a
// control from any palette into My Panel, or a button or a control onto a shelf. The payload names the entry as My Panel
// stores it ("action:<id>" / "section:<id>" / "control:<scope>/<key>"); fromPanel marks one dragged out of My Panel, which
// is removed from it when it is dropped anywhere but back on a My Panel (on a shelf: moved there).
struct MyPanelPayload {
    char entry[100] = "";
    bool fromPanel = false;
};
inline constexpr const char* kMyPanelPayload = "SF_MYPANEL";
// Makes the last item a drag source for My Panel while Alt (without Ctrl) is held. `section`: a header, else an action.
bool MyPanelDragSource(const char* id, bool section, const char* label, bool fromPanel = false);
// The same for any entry as My Panel stores it ("control:tool.display/Backface culling").
bool MyPanelDragEntry(const std::string& entry, const char* label, bool fromPanel);
// Alt-dragged a button or header more than a click's travel: its release was the end of a drag, not a click.
bool MyPanelDragged();

// The same without a keyboard (a tablet): hold a finger or the pen still on a control, a button or a section's title for half a
// second (a ring shows it took) and, as it lifts, a one-level menu offers "Add to My Panel" and the four shelves; a mouse's
// right-click does the same where the control has no menu of its own. The entry goes where an Alt-drop at the end of the shelf
// puts it. HelpText, HelpAction's buttons and the section titles call this themselves (`entry` as MyPanelDragEntry takes it); the
// pick comes back once a frame, after every window (App::finishMyPanelDrag): the entry and where, HostMyPanel or a Shelf.
void TouchPin(const std::string& entry, const char* label);
bool TakeTouchPin(std::string& entry, int& target);
// The source of the mouse event about to be handled: the pen's (SDL_PEN_MOUSEID) counts as a finger for a long press.
void NotePointerPen(bool pen);
// The pointer is a finger or the pen (not a mouse): what starts a drag takes a hold first.
bool PointerIsFingerOrPen();
// While on, the controls drawn have no hold and no right-click menu of their own: they belong to what holds them (a slot of the 2027
// bar, whose menu is the bar's).
void SetTouchPinOff(bool off);
// For an item with a menu of its own: true once as a finger or the pen lifts after being held still on the last item
// (the press no longer clicks). Wrap the item's HelpText in SetTouchPinOff so the My Panel hold stays out of the way.
bool ItemHeld();
// Rows drawn at the top of the My Panel hold menu of the items whose HelpText follows, until cleared (empty).
void SetTouchPinItemRows(std::function<void()> rows);
// For UI tests: the menu is open for this entry ("" when it is not), and how many rings (a long press that took) were drawn.
const std::string& TouchPinMenuEntry();
int TouchPinArmed();
// Rows the app adds to the one right-click / long-press menu (Bench pins): phase 0 before "Add to My Panel", phase 1 after it and the shelves.
// Called for each labelled control a Tool section draws (the All tools search keeps their names by section).
void SetControlSeenSink(std::function<void(const std::string& section, const std::string& label)> sink);
void SetTouchPinSectionRows(std::function<void(const std::string& entry, int phase)> rows);
void SetTouchPinShelves(std::function<bool()> shown); // whether the layout has shelves for the menu's "Add to the ... shelf" rows (a phone's has none)

// One control as a My Panel or shelf entry ("control:<scope>/<key>", UiLayout.h; PanelMyPanel.cpp drawPinnedControl draws
// it in either). HelpText and HelpAction mark the control drawn just before them: while Alt (without Ctrl) is held it is a
// drag source for My Panel and the shelves, keyed by the help title (or the action id) inside the scope being drawn; while a
// host draws one control (BeginPinnedControl) the one whose key matches is measured and made movable. A key repeated in a
// scope gets "#2", "#3".
// A control drawn with no HelpText of its own (a raw ImGui widget): call this right after it (and its tooltip) to make it an
// entry too, keyed by `title` (what follows "##" is dropped). tests/ui/shelf_every_control.sfui fails on a control that has neither.
void PinControl(const char* title);
void PinPalette(const char* paletteId); // the palette whose body is being drawn ("" when done); resets the key counts
void PinSection(const char* sectionId); // the open section being drawn ("" at its end)
// Who draws a pinned control: My Panel, or one of the shelves (the Shelf values, 0-3).
enum PinnedHost { HostMyPanel = -2 };
struct PinnedControl {
    std::string scope, key; // what the host wants
    int host = HostMyPanel;  // My Panel: the drawn control is an Alt drag source "from the panel" (a drop elsewhere removes it)
                             // and right-click offers Remove from My Panel; a shelf: a copy is picked up, right-click Remove from shelf
    bool measuring = false;  // the first pass only measures: no drag source, no menu
    bool found = false;
    ImVec2 min, max;         // the control's rect this frame
    float lineX = 0.0f;      // where its line starts (a control mid-row is drawn from there in My Panel)
    bool remove = false;     // its right-click menu asked for removal
};
void BeginPinnedControl(const std::string& scope, const std::string& key, bool measuring, int host = HostMyPanel);
PinnedControl EndPinnedControl();
// Palette bodies while Alt (without Ctrl) is held: sliders and fields are read-only, so an Alt-drag that starts on one
// picks it up for My Panel without changing it. Returns what EndPaletteItems needs.
bool BeginPaletteItems();
void EndPaletteItems(bool readOnly);
// A readout ("12,480 tris", "Level 2 of 4"): dim text that is an item with an id, so it can be hovered for help, found
// by UI tests and dragged into My Panel like a control (ImGui::Text has no id).
void Readout(const char* id, const char* text);

// Keyboard keycaps for a chord ("Ctrl+Shift+I", "F3 / Ctrl+Shift+P"), drawn inline as an item.
void Keycaps(const std::string& chord);
float KeycapsWidth(const std::string& chord);
float KeycapsAt(ImDrawList* drawList, ImVec2 pos, const std::string& chord); // no layout; returns the width
// A plain tooltip after the hover delay (icon-only buttons, clipped labels); suppressed while Ctrl is held.
void DelayedTooltip(const char* text);
// A tooltip that replaces the one ShortcutTooltip drew for the same item this frame (the caller checked the hover delay):
// the key line plus a line only the caller knows (Size: what its mm is). Counts for TooltipShown like the others.
void TooltipReplace(const std::string& text);
// The tooltip of a control with a key: "Size (S)", the label as shown (already in the interface language) and the chord as the
// user's setup binds it (ActionRegistry::shortcutText: rebinds and the Classic sculpting keys included; the key text is not
// translated), after the hover delay, for the item drawn just before. No binding: no parentheses, and no tooltip at all unless
// `showUnbound` (an icon-only button or a clipped label still names itself). HelpText and HelpAction call this, so every control
// with a help entry has it; shelves that draw their own buttons call it with the action's chord. Once per item per frame
// (DelayedTooltip counts too), and not while Ctrl is held (the Ctrl-help box shows the same key as keycaps).
void ShortcutTooltip(const std::string& label, const std::string& chord, bool showUnbound = false);
// For UI tests: what the last frame's ShortcutTooltip / DelayedTooltip showed ("" if none).
const std::string& TooltipShown();
bool CtrlHeld();
bool AltHeld();

// #100 (small screens, pens): a left-drag on a panel's empty space, or a middle-drag anywhere on it, scrolls it, as a
// finger scrolls a list. Call once a frame, after every window (before ImGui ends the frame).
void DragScrollPanels();
// For UI tests: drags that scrolled a panel so far, and that panel's scroll after the last one (pixels).
int DragScrolls();
// Touch: this frame's press closed a menu or pop-up (a tap outside it): it is that and nothing else, not a tap on what lay under it.
bool TapClosedPopup();
// Touch, at the frame's start: a press outside the open menus or pop-ups (or just after one closed) is held until it lifts, so the
// tile or row under it neither presses nor fires; the bar a menu came from keeps its press (its names switch or close menus).
void HoldClosingTap();
float DragScrollY();

// Draws this frame's Ctrl-help box; call once, after every other window.
void DrawHelp(App& app);
// What the Ctrl-help box showed in the last frame ("" if none), for UI tests.
const std::string& HelpShown();

// Theme tokens shared by the help, palette and console (ui-spec section 10).
// A pop-up in its role's colours (theme::Role; nothing when Preferences turns Pop-up colours off). PushRole right
// before its ImGui::Begin / BeginPopupModal and PopRole right after, so menus and tooltips opened inside keep the plain
// colours (Begin draws the surface, edge and title bar); then RoleStrip inside it, first thing: the strip across its
// top and, in a title bar, the role's icon after the title. Nothing moves: only colours, the strip and the icon.
// The surface PushRole gives a role pop-up (`lift` < 0: theme::popupLift; `wash`: how much of the role's colour), for
// children that paint their own background.
ImVec4 RoleSurface(theme::Role role, float lift = -1.0f, float wash = 0.05f);
void PushRole(theme::Role role);
void PopRole();
void RoleStrip(theme::Role role);

namespace color {
inline ImU32 accent = IM_COL32(0xf0, 0x88, 0x2e, 0xff);
inline ImU32 accentHover = IM_COL32(0xff, 0x9a, 0x45, 0xff);
inline ImU32 text = IM_COL32(0xd8, 0xd8, 0xd8, 0xff);
inline ImU32 textDim = IM_COL32(0x8c, 0x8c, 0x90, 0xff);
inline ImU32 danger = IM_COL32(0xe5, 0x60, 0x4a, 0xff);
inline ImU32 panelBg = IM_COL32(0x22, 0x22, 0x25, 0xff);
inline ImU32 shellBg = IM_COL32(0x1b, 0x1b, 0x1d, 0xff);
inline ImU32 header = IM_COL32(0x2b, 0x2b, 0x2f, 0xff);
inline ImU32 border = IM_COL32(0x11, 0x11, 0x13, 0xff);
} // namespace color

} // namespace sf::ui
