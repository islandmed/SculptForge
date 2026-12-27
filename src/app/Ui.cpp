// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Ui.h"

#include "app/App.h"
#include "app/Demo.h"
#include "app/ItemInfo.h"
#include "app/ItemNotes.h"
#include "app/UiServe.h"
#include "app/I18n.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/UiLayout.h"
#include "app/SoftKeyboard.h"
#include "core/ManagedPolicy.h"

#include <IconsLucide.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

extern float g_SfCheckSide; // cmake/Dependencies.cmake (the phone menu's small check boxes)

namespace sf::ui {

std::string AiProvenanceText(const AiProvenance& ai) {
    if (ai.empty()) return {};
    AiProvenance shown = ai;
    shown.role = ai.role == AiProvenance::kGenerated        ? tr("generated")
                 : ai.role == AiProvenance::kSculptingBase ? tr("sculpting base")
                 : ai.role == AiProvenance::kReference     ? tr("reference")
                                                           : ai.role;
    return shown.line();
}

namespace {

// The Ctrl-help request for this frame: the last hovered item that asked for help wins.
struct HelpRequest {
    bool active = false;
    std::string title, shortcut, description, path, command, actionId;
    const char* icon = nullptr;
    bool disabled = false;
    std::vector<ParamSpec> params;
    bool hasCommand = false;
};

HelpRequest g_help;
std::string g_shown;
bool g_popupInfo = true;
int g_nextShelf = ShelfNone, g_nextIndex = -1;

ImVec4 rgba(ImU32 c, float alpha = -1.0f) {
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
    if (alpha >= 0.0f) v.w = alpha;
    return v;
}

float uiScale() { return ImGui::GetFontSize() / 15.0f; }

// A colour of the Classic look, or the current look's token.
ImU32 lookColor(ImU32 classic, const ImVec4& token) { return theme::classicGreys() ? classic : theme::u32(token); }

// Hover and focus feedback (Ui.h). Items report where they are through the ImGui item hooks; DrawHover rings the
// hovered and the keyboard-focused one at the end of the frame, in that item's window, on top of what it drew.
constexpr float kHoverSeconds = 0.10f; // the ease-in (80-120 ms)
struct Anim {
    float t = 0.0f; // linear 0-1
    int frame = 0;
};
std::unordered_map<ImGuiID, Anim> g_anims;
bool g_reduceMotion = false, g_animating = false, g_animatingLast = false;
int g_ringsShown = 0, g_liftsShown = 0, g_liftsCounting = 0;

float easeOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

bool focusedByKeyboard(ImGuiID id) {
    const ImGuiContext& g = *GImGui;
    return id && g.NavCursorVisible && g.NavId == id && g.NavWindow;
}

bool itemHoveredForHelp() {
    return ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
}

bool wantHelp() { return g_popupInfo && CtrlHeld(); }

const char* typeName(ParamSpec::Type t) {
    switch (t) {
    case ParamSpec::Type::Bool: return "true/false";
    case ParamSpec::Type::Number: return "number";
    case ParamSpec::Type::String: return "text";
    }
    return "";
}

void takeOrigin(int& shelf, int& index) {
    shelf = g_nextShelf;
    index = g_nextIndex;
    g_nextShelf = ShelfNone;
    g_nextIndex = -1;
}

bool dragSource(App& app, const char* itemId, const char* label, int shelf, int index) {
    if (!app.layout().customize || !CtrlHeld() || !AltHeld()) return false;
    if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) return false;
    UiItemPayload p;
    std::snprintf(p.id, sizeof p.id, "%s", itemId);
    p.fromShelf = shelf;
    p.fromIndex = index;
    ImGui::SetDragDropPayload(kUiItemPayload, &p, sizeof p);
    ImGui::TextUnformatted(label);
    ImGui::TextColored(rgba(color::textDim), "%s", tr(shelf >= 0 ? "Drop on a shelf to move, elsewhere to remove" : "Drop on a shelf to add"));
    ImGui::EndDragDropSource();
    return true;
}

} // namespace

bool CtrlHeld() {
    const ImGuiIO& io = ImGui::GetIO();
    return io.KeyCtrl || io.KeySuper || (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
}

bool AltHeld() { return ImGui::GetIO().KeyAlt || (SDL_GetModState() & SDL_KMOD_ALT) != 0; }

bool MyPanelDragSource(const char* id, bool section, const char* label, bool fromPanel) {
    return MyPanelDragEntry(std::string(section ? "section:" : "action:") + id, label, fromPanel);
}

namespace {
// Pin audit (UI tests, audit_pins): every item a palette body draws, and which of them were offered as a My Panel / shelf entry
// (MyPanelDragEntry, or HelpText / HelpAction through pinLastItem). One inside a marked item (the parts of a 3-field drag, a
// slider's own text box) is covered by it. What is left over is a control that "any control on any shelf" does not reach.
struct PinAuditItem {
    ImGuiID id = 0;
    ImGuiWindow* root = nullptr;
    ImRect rect;
    std::string where, label;
};
struct {
    bool on = false;
    std::string palette, section;
    ImGuiWindow* root = nullptr; // the palette body's window (its popups and other windows are not its controls)
    int frame = -1;              // the items are those of the frame drawn last
    std::vector<PinAuditItem> items;
    std::vector<std::pair<ImGuiWindow*, ImRect>> marks;
} g_audit;
int g_paletteAltFrame = -10; // the last frame a palette drew read-only for Alt (BeginPaletteItems)
void auditMark() {
    if (!g_audit.on || !g_audit.root || ImGui::GetCurrentWindow()->RootWindow != g_audit.root) return;
    g_audit.marks.push_back({g_audit.root, ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax())});
}
} // namespace

namespace {
// The item MyPanelDragEntry was last called for: a button or a section header is an entry of its own, not a control too
// (pinLastItem leaves it alone when its HelpText / HelpAction follows).
struct {
    ImGuiWindow* window = nullptr;
    ImVec2 min, max;
    int frame = -1;
} g_dragItem;
bool isDragItem() {
    const ImGuiContext* g = ImGui::GetCurrentContext();
    return g_dragItem.frame == g->FrameCount && g_dragItem.window == g->CurrentWindow && g_dragItem.min.x == ImGui::GetItemRectMin().x &&
           g_dragItem.min.y == ImGui::GetItemRectMin().y && g_dragItem.max.x == ImGui::GetItemRectMax().x && g_dragItem.max.y == ImGui::GetItemRectMax().y;
}
} // namespace

bool MyPanelDragEntry(const std::string& entry, const char* label, bool fromPanel) {
    auditMark();
    g_dragItem = {ImGui::GetCurrentWindow(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetFrameCount()};
    if (!AltHeld() || CtrlHeld()) return false;
    if (entry.size() >= sizeof(MyPanelPayload::entry)) return false;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); // it can be picked up
    if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) return false;
    MyPanelPayload p;
    std::snprintf(p.entry, sizeof p.entry, "%s", entry.c_str());
    p.fromPanel = fromPanel;
    ImGui::SetDragDropPayload(kMyPanelPayload, &p, sizeof p);
    ImGui::TextUnformatted(label);
    ImGui::TextColored(rgba(color::textDim), "%s",
                       tr(fromPanel ? "Drop on My Panel or a shelf to move, elsewhere to remove" : "Drop on My Panel or a shelf to add"));
    ImGui::EndDragDropSource();
    return true;
}

bool MyPanelDragged() {
    if (!AltHeld() || CtrlHeld()) return false;
    const ImGuiIO& io = ImGui::GetIO();
    return std::abs(io.MousePos.x - io.MouseClickedPos[0].x) + std::abs(io.MousePos.y - io.MouseClickedPos[0].y) >= 4.0f;
}

bool TextFieldFocused() {
    const ImGuiContext& g = *GImGui;
    if (g.IO.WantTextInput) return true;
    // A field that took the keyboard in the frame just drawn: its flag comes with the next frame's start. (Only a field
    // that is new: one that went away with its window, the console closing, keeps ActiveId until that frame clears it.)
    return g.ActiveId != 0 && g.ActiveId != g.ActiveIdPreviousFrame && g.ActiveIdIsAlive == g.ActiveId &&
           (g.ActiveId == g.TempInputId || g.ActiveId == g.InputTextState.ID);
}

const char* FloatingWindowAt(ImVec2 p) {
    const ImGuiContext* g = ImGui::GetCurrentContext();
    if (!g) return nullptr;
    for (int i = g->Windows.Size - 1; i >= 0; --i) { // front to back
        const ImGuiWindow* w = g->Windows[i];
        if (!w->Active || w->Hidden || (w->Flags & (ImGuiWindowFlags_NoMouseInputs | ImGuiWindowFlags_ChildWindow))) continue;
        if (w->Flags & ImGuiWindowFlags_NoBringToFrontOnFocus) continue; // the shell (Shell.cpp): the view's frame
        if (w->Rect().Contains(p)) return w->Name;
    }
    return nullptr;
}

void KeepUnderFloatingWindows() {
    ImGuiContext& g = *GImGui;
    ImGuiWindow* self = ImGui::GetCurrentWindow();
    int at = -1, shellTop = -1; // our place in the list; the last window of the shell (it never comes to the front: ImGui's flag)
    for (int i = 0; i < g.Windows.Size; ++i) {
        const ImGuiWindow* w = g.Windows[i];
        if (w == self) at = i;
        else if ((w->Flags & ImGuiWindowFlags_NoBringToFrontOnFocus) && !(w->Flags & ImGuiWindowFlags_ChildWindow)) shellTop = i;
    }
    const int want = at < shellTop ? at : shellTop + 1; // already under the shell's top: leave it; else just over it
    if (at < 0 || at == want) return;
    if (want < at) { // the windows between move one place to the front
        for (int i = at; i > want; --i) g.Windows[i] = g.Windows[i - 1];
        g.Windows[want] = self;
    }
}

void SetNextItemOrigin(int shelf, int index) {
    g_nextShelf = shelf;
    g_nextIndex = index;
}

bool UiItemDragSource(App& app, const char* itemId, const char* label) {
    int shelf, index;
    takeOrigin(shelf, index);
    return dragSource(app, itemId, label, shelf, index);
}

void SameLineAt(float cursorPosX) {
    ImGui::SameLine();
    ImGui::SetCursorPosX(cursorPosX);
}

namespace {
// Touch and pen without a keyboard (Ui.h TouchPin): a finger or the pen held still on an item for kLongPress opens a menu that
// adds it to My Panel or a shelf, as an Alt-drag would. The press is taken from the item when it fires (its click is
// cancelled). Sliders and drag boxes never start one (ItemIsValueBox): their press is always a drag.
constexpr double kLongPress = 0.5; // seconds
struct TouchPinState {
    ImGuiID item = 0;        // the item the press in progress began on
    double pressedAt = 0.0;  // io.MouseClickedTime[0] of that press
    ImVec2 at;               // where it began
    bool armed = false;      // it was held long enough: the ring shows, the menu opens as the finger lifts
    bool pressOnUi = false;  // the press by a finger or the pen began on a window (not the model)
    bool menuOpen = false, menuOpenNow = false; // the menu for menuEntry; the frame it is to be opened
    std::string menuEntry;
    ImGuiID menuPopup = 0;
    int menuFrame = 0;
    bool rcPending = false;  // a right-click, waiting a frame to see whether the control opened a menu of its own
    std::string rcEntry;
    int rcFrame = 0, rcPopups = 0;
    bool picked = false;
    std::string pickEntry;
    int pickTarget = HostMyPanel;
    int armedCount = 0;
} g_touchPin;


bool g_touchPinOff = false; // SetTouchPinOff
bool g_pointerPen = false; // the last mouse event was the pen's (the SDL backend tells a mouse from a finger, not from a pen)

bool fingerSource() { return g_pointerPen || ImGui::GetIO().MouseSource == ImGuiMouseSource_TouchScreen; }

// Does this frame need the touch and right-click work (so the controls it looks at are all counted alike)?
bool touchPinWanted() {
    ImGuiContext& g = *GImGui;
    static const ImGuiContext* ctx = nullptr;
    static int frame = -1;
    static bool wanted = false;
    if (ctx == &g && frame == g.FrameCount) return wanted;
    ctx = &g;
    frame = g.FrameCount;
    TouchPinState& t = g_touchPin;
    const ImGuiIO& io = g.IO;
    if (io.MouseClicked[0]) t.pressOnUi = fingerSource() && io.WantCaptureMouse;
    if (t.menuOpen && g.FrameCount - t.menuFrame > 3) t.menuOpen = false;   // its control stopped drawing
    if (t.rcPending && g.FrameCount - t.rcFrame > 3) t.rcPending = false;
    wanted = t.menuOpen || t.rcPending || io.MouseReleased[1] ||
             (t.pressOnUi && fingerSource() && (io.MouseDown[0] || io.MouseReleased[0]));
    return wanted;
}


std::function<void()> g_touchPinItemRows; // SetTouchPinItemRows
std::function<void(const std::string&, const std::string&)> g_controlSeen; // every labelled control a Tool section draws (App: the All tools search)
std::function<bool()> g_touchPinShelves; // SetTouchPinShelves
std::function<void(const std::string&, int)> g_touchPinSectionRows; // (entry, phase): the Bench rows before / after Add to My Panel (App::registerBenchActions)

void openTouchPinMenu(const std::string& entry) {
    TouchPinState& t = g_touchPin;
    t.menuOpen = t.menuOpenNow = true;
    t.menuEntry = entry;
    t.menuFrame = GImGui->FrameCount;
}

// The menu, drawn where its control is (so its ID stack is the control's): one level, rows a finger can hit.
void drawTouchPinMenu(const std::string& entry, const char* label) {
    TouchPinState& t = g_touchPin;
    const char* name = "##touchpin.menu";
    if (t.menuOpenNow) {
        t.menuOpenNow = false;
        t.menuPopup = ImGui::GetID(name);
        ImGui::OpenPopup(name);
    }
    if (ImGui::GetID(name) != t.menuPopup) return; // (the same control drawn in another place)
    const float s = uiScale();
    ImGui::SetNextWindowSizeConstraints(ImVec2(220.0f * s, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::BeginPopup(name)) {
        t.menuOpen = false;
        return;
    }
    t.menuFrame = GImGui->FrameCount;
    ImGui::TextDisabled("%s", label);
    ImGui::Separator();
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    auto row = [&](const char* text, int target) {
        if (!ImGui::Selectable(tr(text), false, 0, ImVec2(0.0f, 34.0f * s))) return;
        t.picked = true;
        t.pickEntry = entry;
        t.pickTarget = target;
        t.menuOpen = false;
        ImGui::CloseCurrentPopup();
    };
    if (g_touchPinItemRows) {
        g_touchPinItemRows();
        ImGui::Separator();
    }
    if (g_touchPinSectionRows) g_touchPinSectionRows(entry, 0);
    row("Add to My Panel", HostMyPanel);
    if (entry.rfind("section:", 0) != 0 && (!g_touchPinShelves || g_touchPinShelves())) { // (a section is My Panel's alone; a phone has no shelves)
        row("Add to the top shelf", ShelfTop);
        row("Add to the left shelf", ShelfLeft);
        row("Add to the right shelf", ShelfRight);
        row("Add to the bottom shelf", ShelfBottom);
    }
    if (g_touchPinSectionRows) g_touchPinSectionRows(entry, 1);
    ImGui::PopStyleVar();
    ImGui::EndPopup();
}

// The item just drawn, as the entry `entry`: follow a press on it, a right-click on it, and its menu.
void touchPinItem(const std::string& entry, const char* label) {
    if (g_touchPinOff) return;
    ImGuiContext& g = *GImGui;
    ImGuiIO& io = g.IO;
    TouchPinState& t = g_touchPin;
    const ImGuiID id = ImGui::GetItemID();
    const float s = uiScale();
    if (!AltHeld()) {
        // A right-click: where the control has a menu of its own (a brush tile, a layer) it opens in this very frame, after
        // this call; look a frame later and add ours only if none did.
        if (t.rcPending && t.rcEntry == entry && g.FrameCount > t.rcFrame) {
            t.rcPending = false;
            if (g.OpenPopupStack.Size <= t.rcPopups) openTouchPinMenu(entry);
        }
        if (io.MouseReleased[1] && io.MouseDragMaxDistanceSqr[1] < 16.0f * s * s && ImGui::IsItemHovered()) {
            t.rcPending = true;
            t.rcEntry = entry;
            t.rcFrame = g.FrameCount;
            t.rcPopups = g.OpenPopupStack.Size;
        }
        // A finger or the pen.
        // Not on a slider or a drag box (anything that takes a value from a drag or typing, ItemIsValueBox): a finger that rests on one while it
        // thinks, or moves slowly, or whose moves this screen delivers late, would have its drag taken for a hold (member bug on an
        // Android tablet, 11-27: the value froze half a second in and the menu opened). Those take the Alt-drag, or a right-click.
        if (io.MouseClicked[0] && t.pressOnUi && ImGui::IsItemHovered() && !ItemIsValueBox()) {
            t.item = id;
            t.pressedAt = io.MouseClickedTime[0];
            t.at = io.MouseClickedPos[0];
            t.armed = false;
        }
        if (t.item == id && t.pressedAt == io.MouseClickedTime[0]) {
            const ImVec2 d(io.MousePos.x - t.at.x, io.MousePos.y - t.at.y);
            if (!t.armed) {
                if (!io.MouseDown[0] || d.x * d.x + d.y * d.y > 64.0f * s * s) {
                    t.item = 0; // lifted early (a tap) or moved (a drag)
                } else if (ImGui::GetTime() - t.pressedAt >= kLongPress) {
                    t.armed = true;
                    ++t.armedCount;
                    // The press is ours: no click on release.
                    ImGui::ClearActiveID();
                    // A choice opens its list on the press: close it again.
                    const ImGuiID combo = ImHashStr("##ComboPopup", 0, id);
                    for (int i = 0; i < g.OpenPopupStack.Size; ++i)
                        if (g.OpenPopupStack[i].PopupId == combo) {
                            ImGui::ClosePopupToLevel(i, false);
                            break;
                        }
                } else {
                    g_animating = true; // (the loop wakes for it: the finger is still, nothing else would draw)
                }
            }
            if (t.armed && io.MouseDown[0] && d.x * d.x + d.y * d.y > 64.0f * s * s) { // it moved after all: a drag, not a hold
                t.armed = false;
                t.item = 0;
            }
            if (t.armed) {
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                ImGui::GetForegroundDrawList()->AddRect(ImVec2(a.x - 2.0f * s, a.y - 2.0f * s), ImVec2(b.x + 2.0f * s, b.y + 2.0f * s),
                                                        theme::u32(theme::accent), 4.0f * s, 0, 2.0f * s);
                if (!io.MouseDown[0]) { // lifted: the menu, where the finger is
                    t.armed = false;
                    t.item = 0;
                    openTouchPinMenu(entry);
                }
            }
        }
    }
    if (t.menuOpen && t.menuEntry == entry) drawTouchPinMenu(entry, label);
}
} // namespace

void SetTouchPinItemRows(std::function<void()> rows) { g_touchPinItemRows = std::move(rows); }

bool ItemHeld() {
    static ImGuiID item = 0;
    static double pressedAt = 0.0;
    static bool armed = false;
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiID id = ImGui::GetItemID();
    const float s = uiScale();
    if (io.MouseClicked[0] && fingerSource() && ImGui::IsItemHovered()) {
        item = id;
        pressedAt = io.MouseClickedTime[0];
        armed = false;
    }
    if (item != id || pressedAt != io.MouseClickedTime[0]) return false;
    const ImVec2 d(io.MousePos.x - io.MouseClickedPos[0].x, io.MousePos.y - io.MouseClickedPos[0].y);
    const bool moved = d.x * d.x + d.y * d.y > 64.0f * s * s;
    if (moved || !io.MouseDown[0]) { // a drag (the list's scroll), or lifted
        item = 0;
        return !moved && armed;
    }
    if (!armed && ImGui::GetTime() - pressedAt >= kLongPress) {
        armed = true;
        ImGui::ClearActiveID(); // no click as the finger lifts
    }
    if (armed) {
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImGui::GetForegroundDrawList()->AddRect(ImVec2(a.x - 2.0f * s, a.y - 2.0f * s), ImVec2(b.x + 2.0f * s, b.y + 2.0f * s),
                                                theme::u32(theme::accent), 4.0f * s, 0, 2.0f * s);
    }
    g_animating = true; // (the finger is still: nothing else would draw the next frame)
    return false;
}

namespace {
// Controls as My Panel entries (PinPalette / PinSection / BeginPinnedControl, Ui.h).
std::string g_pinPalette, g_pinSection;
std::unordered_map<std::string, int> g_pinCountPalette, g_pinCountSection; // key -> times seen in the scope this pass
PinnedControl g_pin;
bool g_pinActive = false;
bool g_inActionButton = false; // ActionButton's own HelpAction: the button is an "action:" entry already


void pinLastItem(const std::string& key, const char* label) {
    const std::string& scope = !g_pinSection.empty() ? g_pinSection : g_pinPalette;
    if (scope.empty() || key.empty() || g_inActionButton) return;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return; // the control was not drawn (a section My Panel is not drawing): no item to mark
    if (g_controlSeen && g_pinSection.rfind("tool.", 0) == 0) g_controlSeen(g_pinSection, key); // (the All tools search: control names by section)
    auditMark();
    const bool alt = AltHeld() && !CtrlHeld();
    const bool touch = !g_pinActive && !alt && touchPinWanted();
    if (!g_pinActive && !alt && !touch) return; // nothing to do this frame: no counting either (every pass counts alike)
    if (isDragItem()) return;      // a section header or a button: an entry of its own already
    auto& counts = !g_pinSection.empty() ? g_pinCountSection : g_pinCountPalette;
    const int n = ++counts[key];
    const std::string fullKey = n > 1 ? key + "#" + std::to_string(n) : key;
    if (g_pinActive) {
        if (g_pin.scope != scope || g_pin.key != fullKey) return;
        g_pin.found = true;
        g_pin.min = ImGui::GetItemRectMin();
        g_pin.max = ImGui::GetItemRectMax();
        // A control that starts mid-line and runs to the right edge ("Rotation [Free]", a label then a stretched combo or
        // slider) keeps what is left of it on the line: its words. Narrow ones (a checkbox in a row) stay on their own.
        // Not when another control stands before it on the line (the right half of a row of two buttons): that one is not its words.
        const float lineStart = window->DC.CursorPos.x; // (ItemSize moved the cursor to the line's start)
        const NotedItem& prev = itemNotes().prev; // (ItemNotes.h: the item drawn before this one)
        const bool leftNeighbour = prev.window == window && prev.rect.Max.x <= g_pin.min.x + 1.0f &&
                                   prev.rect.Min.y < g_pin.max.y && prev.rect.Max.y > g_pin.min.y;
        if (!leftNeighbour && g_pin.min.x > lineStart + 2.0f && g_pin.max.x >= window->WorkRect.Max.x - 2.0f) g_pin.min.x = lineStart;
        g_pin.lineX = std::min(lineStart, g_pin.min.x);
        if (g_pin.measuring) return;
        const bool panel = g_pin.host == HostMyPanel;
        MyPanelDragEntry(myPanelControlEntry(scope, fullKey), label, panel);
        const ImGuiID controlId = ImGui::GetItemID();
        if (ImGui::BeginPopupContextItem("##pinned.control.ctx")) {
            ResetMenuItem(controlId); // (a slider: Reset to default, ValueReset.h)
            if (ImGui::MenuItem(RemoveFromLabel(label, panel).c_str())) g_pin.remove = true;
            ImGui::EndPopup();
        }
        return;
    }
    if (alt) MyPanelDragEntry(myPanelControlEntry(scope, fullKey), label, false);
    else touchPinItem(myPanelControlEntry(scope, fullKey), label);
}
} // namespace

namespace {
std::string g_tipShown;            // the last tooltip ShortcutTooltip / DelayedTooltip drew (UI tests read it)
int g_tipFrame = -1;               // the frame it was drawn in
ImGuiID g_tipItem = 0;             // the item whose tooltip was drawn that frame (one per item: two paths may reach the same control)
bool g_actionClipped = false;      // ActionButton: its label is cut off or absent (an icon), so the tooltip names it even with no key

void noteTooltip(const std::string& text) {
    g_tipShown = text;
    g_tipFrame = ImGui::GetFrameCount();
    g_tipItem = ImGui::GetItemID();
}

bool tooltipDue() {
    if (CtrlHeld() || ImGui::IsItemActive()) return false;
    if (g_tipFrame == ImGui::GetFrameCount() && g_tipItem == ImGui::GetItemID()) return false;
    return ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled);
}
} // namespace

void TouchPin(const std::string& entry, const char* label) {
    if (g_pinActive || !touchPinWanted()) return;
    touchPinItem(entry, label);
}

void SetTouchPinOff(bool off) { g_touchPinOff = off; }
void NotePointerPen(bool pen) { g_pointerPen = pen; }
bool PointerIsFingerOrPen() { return fingerSource() || ImGui::GetIO().MouseSource == ImGuiMouseSource_Pen; }

bool TakeTouchPin(std::string& entry, int& target) {
    if (!g_touchPin.picked) return false;
    g_touchPin.picked = false;
    entry = std::move(g_touchPin.pickEntry);
    target = g_touchPin.pickTarget;
    return true;
}

const std::string& TouchPinMenuEntry() {
    static const std::string none;
    return g_touchPin.menuOpen ? g_touchPin.menuEntry : none;
}

int TouchPinArmed() { return g_touchPin.armedCount; }

void SetTouchPinShelves(std::function<bool()> shown) { g_touchPinShelves = std::move(shown); }
void SetTouchPinSectionRows(std::function<void(const std::string& entry, int phase)> rows) { g_touchPinSectionRows = std::move(rows); }

void SetControlSeenSink(std::function<void(const std::string& section, const std::string& label)> sink) { g_controlSeen = std::move(sink); }

void PinControl(const char* title) {
    std::string key = title ? title : "";
    if (const size_t hash = key.find("##"); hash != std::string::npos) key.resize(hash);
    if (!key.empty()) pinLastItem(key, tr(key.c_str()));
}

void PinPalette(const char* paletteId) {
    g_pinPalette = paletteId ? paletteId : "";
    g_audit.palette = g_pinPalette;
    g_audit.root = g_pinPalette.empty() || !ImGui::GetCurrentWindow() ? nullptr : ImGui::GetCurrentWindow()->RootWindow;
    g_pinSection.clear();
    g_pinCountPalette.clear();
    g_pinCountSection.clear();
}

void PinSection(const char* sectionId) {
    g_pinSection = sectionId ? sectionId : "";
    g_audit.section = g_pinSection;
    g_pinCountSection.clear();
}

void BeginPinnedControl(const std::string& scope, const std::string& key, bool measuring, int host) {
    g_pin = PinnedControl{};
    g_pin.scope = scope;
    g_pin.key = key;
    g_pin.host = host;
    g_pin.measuring = measuring;
    g_pinActive = true;
}

PinnedControl EndPinnedControl() {
    g_pinActive = false;
    return std::exchange(g_pin, PinnedControl{});
}

bool BeginPaletteItems() {
    const bool readOnly = AltHeld() && !CtrlHeld();
    // A text box pressed while Alt made it read-only (picking a control up) must not stay open once Alt is let go: ImGui keeps no text for a
    // read-only one and then compares that null text and crashes (Alt+click on Selection Sets > Set name, 11-26; the typed number of a
    // slider, gh#184). Close it, and the note it leaves for the field's next draw, before any field is drawn. (This runs every frame for
    // every user: ui::NoteItem is called by ImGui's test hook only, which is off outside tests and recordings.)
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!readOnly && ctx && ctx->InputTextState.ID != 0 && ctx->ActiveId == ctx->InputTextState.ID &&
        (ctx->InputTextState.Flags & ImGuiInputTextFlags_ReadOnly) && ctx->FrameCount - g_paletteAltFrame <= 2) {
        ImGui::ClearActiveID();
        ctx->InputTextDeactivatedState.ID = 0;
    }
    if (readOnly) {
        ImGui::PushItemFlag(ImGuiItemFlags_ReadOnly, true);
        g_paletteAltFrame = ImGui::GetFrameCount();
    }
    return readOnly;
}

void EndPaletteItems(bool readOnly) {
    if (readOnly) ImGui::PopItemFlag();
}

void Readout(const char* id, const char* text) {
    const ImVec2 size = ImGui::CalcTextSize(text);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav | ImGuiItemFlags_NoTabStop, true); // words, not a button: no keyboard focus
    ImGui::InvisibleButton(id, ImVec2(std::max(size.x, 1.0f), std::max(size.y, 1.0f)));
    ImGui::PopItemFlag();
    ImGui::GetWindowDrawList()->AddText(p, ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
    if (ImGui::GetCurrentContext()->LogEnabled) ImGui::LogRenderedText(&p, text); // (as ImGui::Text does: UI tests read the log as the screen's text)
}

std::string RemoveFromLabel(const std::string& name, bool panel) {
    if (!panel) return tr("Remove from shelf"); // (a shelf slot keeps its plain words)
    std::string shown = name.substr(0, name.find("##")); // (a label's id part is not words)
    while (!shown.empty() && shown.back() == ' ') shown.pop_back();
    if (shown.empty()) return tr("Remove from My Panel");
    const char* format = tr("Remove %s from My Panel");
    char buffer[256];
    std::snprintf(buffer, sizeof buffer, format, shown.c_str());
    return buffer;
}

void HelpText(const char* title, const char* shortcut, const char* description, const char* path) {
    if (title) pinLastItem(title, tr(title));
    if (title && shortcut) ShortcutTooltip(tr(title), shortcut);
    if (!wantHelp() || !itemHoveredForHelp()) return;
    g_help = HelpRequest{};
    g_help.active = true;
    g_help.title = title ? tr(title) : "";
    g_help.shortcut = shortcut ? shortcut : "";
    g_help.description = description ? tr(description) : "";
    g_help.path = path ? path : "";
    g_help.disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
}

void HelpTextKey(App& app, const char* title, const char* actionId, const char* description, const char* path) {
    HelpText(title, chordDisplay(app.actions().shortcutText(actionId)).c_str(), description, path);
}

std::string ManagedByText() {
    const std::string& org = policy::current().organization;
    return org.empty() ? std::string(tr(policy::kManagedLabel)) : std::string(tr("Managed by")) + " " + org;
}

void ManagedBadge() {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextUnformatted((std::string(ICON_LC_LOCK " ") + tr("Managed by your studio")).c_str());
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        const policy::Policy& p = policy::current();
        ImGui::SetTooltip("%s\n%s", ManagedByText().c_str(), p.source.c_str());
    }
}

bool IsModeAction(std::string_view id) {
    auto starts = [&](std::string_view p) { return id.substr(0, p.size()) == p; };
    if (id == "tool.draw" || id == "tool.move" || id == "tool.scale" || id == "tool.rotate" || id == "tool.gizmo_all")
        return true;
    if (id == "draw.sculpt" || id == "draw.paint") return true;
    if (starts("brush.pen_")) return false; // a brush's pen pressure switches (#122): choices, not brush picks
    return starts("brush.") || starts("mask.") || starts("select.");
}

bool IsChoiceAction(std::string_view id) {
    return id == "draw.raise" || id == "draw.lower" || id == "material.smooth" || id == "material.flat" ||
           id == "view.background_gradient" || id == "view.background_flat" || id == "view.shading_lit_sphere" ||
           id == "view.shading_pbr" ||
           id.rfind("part.shading_", 0) == 0 || id.rfind("part.glass_", 0) == 0 || id.rfind("brush.pen_", 0) == 0 || id.substr(0, 8) == "uv.mode_";
}

void CentredGlyph(ImDrawList* dl, ImFont* font, ImVec2 a, ImVec2 b, ImU32 col, const char* glyph) {
    if (!font) font = ImGui::GetFont();
    const float size = ImGui::GetFontSize() > 0.0f && font == ImGui::GetFont() ? ImGui::GetFontSize() : font->FontSize;
    unsigned int c = 0;
    const int n = ImTextCharFromUtf8(&c, glyph, nullptr);
    const ImFontGlyph* g = n > 0 && glyph[n] == '\0' ? font->FindGlyphNoFallback(ImWchar(c)) : nullptr;
    if (!g || g->X1 <= g->X0 || g->Y1 <= g->Y0) {
        const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, glyph);
        dl->AddText(font, size, ImVec2(std::floor((a.x + b.x - ts.x) * 0.5f), std::floor((a.y + b.y - ts.y) * 0.5f)), col, glyph);
        return;
    }
    // The ink box (X0..X1, Y0..Y1, offsets included) relative to where AddText puts the pen, at this size.
    const float k = size / font->FontSize;
    const float x = (a.x + b.x) * 0.5f - (g->X0 + g->X1) * 0.5f * k, y = (a.y + b.y) * 0.5f - (g->Y0 + g->Y1) * 0.5f * k;
    dl->AddText(font, size, ImVec2(std::round(x), std::round(y)), col, glyph);
}

bool GlyphButton(const char* id, const char* glyph, ImVec2 size) {
    const bool clicked = ImGui::Button(id, size);
    CentredGlyph(ImGui::GetWindowDrawList(), nullptr, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                 ImGui::GetColorU32(ImGuiCol_Text), glyph);
    return clicked;
}

namespace {
bool g_touchLayout = false;
struct DismissLog {
    int frame = -1;
    int count = 0;
    int inside = 0; // of them, whole inside the window
    float minSide = 0.0f;
    float outside = 0.0f; // how far any hit rect reaches past the window (px)
    ImVec4 last{};
};
DismissLog g_dismiss, g_dismissDone; // (this frame's, and the last whole frame's)

void fileDismiss(ImVec2 a, ImVec2 b) {
    const int frame = ImGui::GetFrameCount();
    if (g_dismiss.frame != frame) {
        if (g_dismiss.frame >= 0) g_dismissDone = g_dismiss;
        g_dismiss = DismissLog{};
        g_dismiss.frame = frame;
    }
    const float side = std::min(b.x - a.x, b.y - a.y);
    g_dismiss.minSide = g_dismiss.count == 0 ? side : std::min(g_dismiss.minSide, side);
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    const float out = std::max({-a.x, -a.y, b.x - view.x, b.y - view.y});
    g_dismiss.outside = std::max(g_dismiss.outside, out);
    g_dismiss.inside += out <= 0.5f ? 1 : 0;
    ++g_dismiss.count;
    g_dismiss.last = ImVec4(a.x, a.y, b.x, b.y);
}
} // namespace

void SetTouchLayout(bool touch) { g_touchLayout = touch; }
bool TouchLayout() { return g_touchLayout; }
float TouchHit(float visual) { return g_touchLayout ? std::max(visual, kMinTouchTarget) : visual; }

// A row's hit area reaches half the gap above its text: after anything that is not a row (a header, a check box, a separator) a
// spacer goes first, so it never reaches over that item; rows straight after rows (the cursor where the last run ended) need none.
namespace {
ImGuiID g_rowsWindow = 0;
float g_rowsEndY = -1.0f;
} // namespace
TouchRows::TouchRows(float pitch) {
    if (!g_touchLayout) return;
    const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
    const float rowGap = std::max(spacing.y, std::round(pitch - ImGui::GetTextLineHeight()));
    const ImGuiWindow* w = ImGui::GetCurrentWindow();
    const bool follows = w && g_rowsWindow == w->ID && std::fabs(w->DC.CursorPos.y - g_rowsEndY) < 0.5f;
    if (const float lead = std::floor(rowGap * 0.5f - 2.0f * spacing.y); !follows && lead > 0.0f) ImGui::Dummy(ImVec2(0.0f, lead));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing.x, rowGap));
    pushed_ = true;
}
TouchRows::~TouchRows() {
    if (!pushed_) return;
    ImGui::PopStyleVar();
    if (const ImGuiWindow* w = ImGui::GetCurrentWindow()) {
        g_rowsWindow = w->ID;
        g_rowsEndY = w->DC.CursorPos.y;
    }
}

bool TouchShortcutsHidden(float uiScale) {
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    return g_touchLayout && std::min(view.x, view.y) / std::max(uiScale, 0.01f) < 600.0f;
}

float CloseGlyphHalf(float half, float uiScale) { return g_touchLayout ? std::max(half, 8.0f * uiScale) : half; }

void DrawCloseGlyph(ImDrawList* dl, ImVec2 c, float half, ImU32 col, float weight) {
    dl->AddLine(ImVec2(c.x - half, c.y - half), ImVec2(c.x + half, c.y + half), col, weight);
    dl->AddLine(ImVec2(c.x - half, c.y + half), ImVec2(c.x + half, c.y - half), col, weight);
}

ImVec2 OnScreen(ImVec2 c, float visual) {
    if (!g_touchLayout) return c;
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    const float half = std::max(visual, kMinTouchTarget) * 0.5f;
    if (view.x < 2.0f * half || view.y < 2.0f * half) return c;
    return ImVec2(std::clamp(c.x, half, view.x - half), std::clamp(c.y, half, view.y - half));
}

void NoteDismiss(const char*) { fileDismiss(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); }

DismissStats DismissFrameStats() {
    // The last whole frame's controls (the frame being drawn may be half done), none once they stopped being drawn.
    const int f = ImGui::GetFrameCount();
    const DismissLog* l = &g_dismiss;
    if (g_dismiss.frame == f) l = &g_dismissDone;
    if (l->frame < f - 2) return {};
    return {l->count, l->inside, l->minSide, l->outside, l->last};
}

float PasteButtonWidth(const char* label) {
    if (!g_touchLayout) return 0.0f;
    const float w = ImGui::CalcTextSize(tr(label), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    return std::max(w, kMinTouchTarget);
}

bool PasteButton(const char* label, char* buf, size_t size, bool multiline) {
    if (!g_touchLayout || !buf || size == 0) return false;
    if (!ImGui::Button(tr(label), ImVec2(PasteButtonWidth(label), std::max(ImGui::GetFrameHeight(), kMinTouchTarget))))
        return false;
    char* clip = SDL_GetClipboardText(); // (iPadOS asks the person first: "Allow Paste")
    const std::string text = clip ? clip : "";
    SDL_free(clip);
    if (text.empty()) return false;
    const std::string out = softkb::withPasted(buf, text, size, multiline);
    std::memcpy(buf, out.c_str(), out.size() + 1);
    return true;
}

bool AccentButton(const char* label, ImVec2 size) {
    ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::textOnAccent);
    const bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return pressed;
}

bool DismissButton(const char* label, ImVec2 size, bool small) {
    bool clicked;
    if (!g_touchLayout) {
        clicked = small ? ImGui::SmallButton(label) : ImGui::Button(label, size);
    } else {
        const ImGuiStyle& st = ImGui::GetStyle();
        if (size.x <= 0.0f) size.x = ImGui::CalcTextSize(label, nullptr, true).x + 2.0f * st.FramePadding.x;
        // (no height given: a text button's own, which on a dense phone is past 44 px; 44 alone cut the label in half)
        if (size.y <= 0.0f) size.y = ImGui::GetFrameHeight();
        size.x = std::max(size.x, kMinTouchTarget);
        size.y = std::max(size.y, kMinTouchTarget);
        clicked = ImGui::Button(label, size);
        if (ImGui::GetItemRectSize().y < ImGui::GetFrameHeight() - 0.5f) Demo::noteClippedLabel(label);
    }
    fileDismiss(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    return clicked;
}

bool DismissHit(const char* id, ImVec2 centre, ImVec2 visual) {
    const ImVec2 size(TouchHit(visual.x), TouchHit(visual.y));
    ImGui::SetCursorScreenPos(ImVec2(centre.x - size.x * 0.5f, centre.y - size.y * 0.5f));
    const bool clicked = ImGui::InvisibleButton(id, size);
    fileDismiss(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    return clicked;
}

void TitleCloseHit(bool* open) {
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (!open || !w->HasCloseButton || (w->Flags & ImGuiWindowFlags_NoTitleBar)) return;
    // (where ImGui puts it: the title bar's top right, a font size square inset by the frame padding)
    const ImVec2 pad = ImGui::GetStyle().FramePadding; // (x and y differ on a touch layout: each on its own axis)
    const float fs = ImGui::GetFontSize();
    const ImVec2 c(w->Pos.x + w->Size.x - pad.x - fs * 0.5f, w->Pos.y + pad.y + fs * 0.5f);
    if (!g_touchLayout) {
        fileDismiss(ImVec2(c.x - fs * 0.25f, c.y - fs * 0.25f), ImVec2(c.x + fs * 0.25f, c.y + fs * 0.25f)); // (its hit area: the middle half)
        return;
    }
    const float half = kMinTouchTarget * 0.5f;
    const ImRect bb(ImVec2(c.x - half, c.y - half), ImVec2(c.x + half, c.y + half));
    const ImGuiID id = w->GetID("##touch_close");
    ImGui::PushClipRect(w->Pos, ImVec2(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y), false);
    if (ImGui::ItemAdd(bb, id)) {
        bool hovered = false, held = false;
        if (ImGui::ButtonBehavior(bb, id, &hovered, &held)) *open = false;
    }
    // (ImGui's own X is about 15 px across: a bigger one over it, same centre and colour, so it reads on a finger layout too)
    DrawCloseGlyph(w->DrawList, c, CloseGlyphHalf(0.0f, uiScale()), ImGui::GetColorU32(ImGuiCol_Text), std::max(1.5f, uiScale() * 1.2f));
    ImGui::PopClipRect();
    fileDismiss(bb.Min, bb.Max);
}

bool Checkbox(const char* label, bool* v) {
    const bool changed = ImGui::Checkbox(tr(label), v);
    if (ImGui::GetItemRectMax().x > ImGui::GetCurrentWindow()->WorkRect.Max.x + 0.5f) // its words run past the panel
        Demo::noteClippedLabel(tr(label));
    if (!*v) {
        const ImVec2 a = ImGui::GetItemRectMin();
        const float row = ImGui::GetFrameHeight(), sz = ::g_SfCheckSide > 0.0f ? ::g_SfCheckSide : row; // (the phone menu draws it small)
        const ImVec2 box(a.x, a.y + (row - sz) * 0.5f);
        ImGui::GetWindowDrawList()->AddRect(box, ImVec2(box.x + sz, box.y + sz), theme::u32(theme::checkBorder),
                                            ImGui::GetStyle().FrameRounding, 0, std::max(1.0f, std::floor(uiScale())));
    }
    return changed;
}

void DrawOnMark(ImDrawList* dl, ImVec2 a, ImVec2 b, bool side) {
    const float w = std::max(1.0f, std::floor(theme::markWidth * uiScale() + 0.5f));
    const float r = ImGui::GetStyle().FrameRounding;
    if (side) dl->AddRectFilled(a, ImVec2(a.x + w, b.y), theme::u32(theme::accent), r, ImDrawFlags_RoundCornersLeft);
    else dl->AddRectFilled(ImVec2(a.x, b.y - w), b, theme::u32(theme::accent), r, ImDrawFlags_RoundCornersBottom);
}

void Segmented(App& app, std::initializer_list<const char*> actionIds, float width) {
    // Equal segments when every label fits its share; else each as wide as its label (in the interface language),
    // the slack shared out, and onto a second row when one row can't hold them all, so no label is cut off.
    const float total = width > 0.0f ? width : ImGui::GetContentRegionAvail().x;
    const float gap = 1.0f, pad = 2.0f * ImGui::GetStyle().FramePadding.x;
    std::vector<const char*> ids(actionIds);
    std::vector<float> need;
    for (const char* id : ids) {
        const Action* a = app.actions().find(id);
        const std::string label = a ? std::string(trAction(a->id, a->label)) : std::string();
        need.push_back(ImGui::CalcTextSize(label.c_str(), nullptr, true).x + pad);
    }
    const float equal = (total - gap * float(ids.size() - 1)) / float(ids.size());
    std::vector<std::pair<size_t, size_t>> rows; // [begin, end) of each row
    if (*std::max_element(need.begin(), need.end()) <= equal) {
        rows.push_back({0, ids.size()});
    } else {
        size_t begin = 0;
        float used = 0.0f;
        for (size_t i = 0; i < ids.size(); ++i) {
            const float add = need[i] + (i > begin ? gap : 0.0f);
            if (i > begin && used + add > total) {
                rows.push_back({begin, i});
                begin = i;
                used = need[i];
            } else {
                used += add;
            }
        }
        rows.push_back({begin, ids.size()});
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, ImGui::GetStyle().ItemSpacing.y));
    for (const auto& [begin, end] : rows) {
        const size_t n = end - begin;
        float sum = 0.0f;
        for (size_t i = begin; i < end; ++i) sum += need[i];
        const bool same = rows.size() == 1 && need[begin] <= equal &&
                          *std::max_element(need.begin() + long(begin), need.begin() + long(end)) <= equal;
        const float slack = std::max(0.0f, total - gap * float(n - 1) - sum) / float(n);
        for (size_t i = begin; i < end; ++i) {
            if (i > begin) ImGui::SameLine();
            ActionButton(app, ids[i], ImVec2(same ? equal : need[i] + slack, 0));
            HelpAction(app, ids[i]);
        }
    }
    ImGui::PopStyleVar();
}

static std::string g_flashAction;
static double g_flashUntil = 0.0, g_flashStart = 0.0;

void FlashAction(const std::string& actionId, double seconds) {
    g_flashAction = actionId;
    g_flashStart = ImGui::GetTime();
    g_flashUntil = g_flashStart + seconds;
}

void HelpAction(App& app, const char* actionId) {
    const Action* a = app.actions().find(actionId);
    if (!a) return;
    if (!g_flashAction.empty() && g_flashAction == a->id) { // Help search's Show me
        const double now = ImGui::GetTime();
        if (now >= g_flashUntil) {
            g_flashAction.clear();
        } else {
            if (now - g_flashStart < 0.15) ImGui::SetScrollHereY(0.5f);
            const float pulse = 0.55f + 0.45f * std::sin(float(now - g_flashStart) * 9.0f);
            ImGui::GetForegroundDrawList()->AddRect(ImVec2(ImGui::GetItemRectMin().x - 2.0f, ImGui::GetItemRectMin().y - 2.0f),
                                                     ImVec2(ImGui::GetItemRectMax().x + 2.0f, ImGui::GetItemRectMax().y + 2.0f),
                                                     theme::u32(theme::accent, pulse), 3.0f, 0, 2.5f);
            app.redrawIn(0.03);
        }
    }
    if (!g_inActionButton) pinLastItem(a->id, trAction(a->id, a->label));
    // The Eyedropper button has no key of its own: its tooltip shows the key that picks over the model (C).
    const std::string key = a->id == "color.eyedropper" ? app.actions().shortcutText("color.pick") : app.actions().shortcutText(a->id);
    ShortcutTooltip(trAction(a->id, a->label), chordDisplay(key), g_actionClipped);
    if (!wantHelp() || !itemHoveredForHelp()) return;
    g_help = HelpRequest{};
    g_help.active = true;
    g_help.title = trAction(a->id, a->label);
    g_help.actionId = a->id;
    g_help.icon = a->icon;
    g_help.shortcut = key;
    g_help.path = a->palette;
    g_help.command = a->command;
    g_help.disabled = a->enabled && !a->enabled();
    // The active key style's keys (chet9999, 12-21: with the Blender keys the help still said Alt subtracts): Blender's and Maya's invert with Ctrl.
    const bool ctrlInverts = app.ctrlInverts();
    const bool raise = ctrlInverts && a->id == "draw.raise", lower = ctrlInverts && a->id == "draw.lower";
    g_help.description = raise ? tr("Brushes add to the surface. Hold Ctrl to subtract for one stroke.")
                         : lower ? tr("Brushes subtract from the surface. Hold Ctrl to add for one stroke.")
                                 : tr(a->description);
    if (brushTypeOfAction(a->id) >= 0) // (ModifierBrush.cpp)
        g_help.description += std::string(" ") + tr(ctrlInverts ? "Shift+click: hold Shift to use it instead of Smooth."
                                                                : "Shift+click: hold Shift to use it instead of Smooth. Ctrl+click: hold "
                                                                  "Ctrl to use it instead of the mask.");
    if (const Command* c = a->command.empty() ? nullptr : app.commands().find(a->command)) {
        if (g_help.description.empty()) g_help.description = tr(c->description);
        g_help.params = c->params;
        g_help.hasCommand = true;
    }
}

float KeycapsWidth(const std::string& chord) {
    const float s = uiScale(), pad = 5.0f * s, gap = 3.0f * s;
    float w = 0.0f;
    size_t start = 0;
    bool firstChord = true;
    while (start <= chord.size()) {
        const size_t at = chord.find(" / ", start);
        const std::string part = chord.substr(start, at == std::string::npos ? std::string::npos : at - start);
        if (!firstChord) w += ImGui::CalcTextSize("/").x + 2 * gap;
        firstChord = false;
        const auto steps = shortcutSteps(part); // "A then S": two chords with a dim "then" between
        for (size_t step = 0; step < steps.size(); ++step) {
            if (step) w += ImGui::CalcTextSize("then").x + 2 * gap;
            const auto keys = chordKeys(steps[step]);
            for (size_t i = 0; i < keys.size(); ++i) {
                if (i) w += ImGui::CalcTextSize("+").x + 2 * gap;
                w += ImGui::CalcTextSize(keys[i].c_str()).x + 2 * pad;
            }
        }
        if (at == std::string::npos) break;
        start = at + 3;
    }
    return w;
}

float KeycapsAt(ImDrawList* dl, ImVec2 p, const std::string& chord) {
    const float s = uiScale(), pad = 5.0f * s, gap = 3.0f * s;
    const float h = ImGui::GetTextLineHeight() + 2.0f * s;
    const float x0 = p.x;
    auto dimText = [&](const char* t) {
        p.x += gap;
        dl->AddText(ImVec2(p.x, p.y + 1.0f * s), color::textDim, t);
        p.x += ImGui::CalcTextSize(t).x + gap;
    };
    size_t start = 0;
    bool firstChord = true;
    while (start <= chord.size()) {
        const size_t at = chord.find(" / ", start);
        const std::string part = chord.substr(start, at == std::string::npos ? std::string::npos : at - start);
        if (!firstChord) dimText("/");
        firstChord = false;
        const auto steps = shortcutSteps(part);
        for (size_t step = 0; step < steps.size(); ++step) {
            if (step) dimText("then");
            const auto keys = chordKeys(steps[step]);
            for (size_t i = 0; i < keys.size(); ++i) {
                if (i) dimText("+");
                const ImVec2 ts = ImGui::CalcTextSize(keys[i].c_str());
                const ImVec2 a = p, b(p.x + ts.x + 2 * pad, p.y + h);
                dl->AddRectFilled(a, b, lookColor(IM_COL32(0x2c, 0x2c, 0x30, 0xff), theme::frame), theme::rounding(3.0f * s));
                dl->AddRect(a, b, lookColor(IM_COL32(0x4a, 0x4a, 0x50, 0xff), theme::tileBorder), theme::rounding(3.0f * s));
                dl->AddText(ImVec2(a.x + pad, a.y + 1.0f * s), color::accent, keys[i].c_str());
                p.x = b.x;
            }
        }
        if (at == std::string::npos) break;
        start = at + 3;
    }
    return p.x - x0;
}

void Keycaps(const std::string& chord) {
    if (chord.empty()) return;
    const float w = KeycapsAt(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), chord);
    ImGui::Dummy(ImVec2(w, ImGui::GetTextLineHeight() + 2.0f * uiScale()));
    if (ImGui::GetCurrentContext()->LogEnabled) ImGui::LogText(" %s", chord.c_str());
}

float HoverAmount(ImGuiID id, bool on) {
    auto it = g_anims.find(id);
    if (it == g_anims.end()) {
        if (!on) return 0.0f;
        it = g_anims.emplace(id, Anim{}).first;
    }
    Anim& a = it->second;
    const int frame = ImGui::GetFrameCount();
    if (a.frame != frame) {
        a.frame = frame;
        const float step = g_reduceMotion ? 1.0f : std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.05f) / kHoverSeconds;
        a.t = on ? std::min(1.0f, a.t + step) : std::max(0.0f, a.t - step);
    }
    if (a.t > 0.0f && a.t < 1.0f) g_animating = true;
    const float t = easeOut(a.t);
    if (!on && a.t <= 0.0f) g_anims.erase(it);
    return t;
}

bool HoveredOrFocused(ImGuiID id) { return id && (ImGui::GetHoveredID() == id || focusedByKeyboard(id)); }

void NoHoverRing(ImGuiID id) {
    if (id) itemNotes().noRing.push_back(id);
}

bool HoverAnimating() { return g_animating || g_animatingLast; }
bool ReduceMotion() { return g_reduceMotion; }
int HoverRingsShown() { return g_ringsShown; }
int HoverLiftsShown() { return g_liftsShown; }

namespace {
// The item notes' audit callbacks (ItemNotes.h SetAuditNotes): set only while a UI test's pin audit is on.
void auditNoteItem(ImGuiContext* ctx, ImGuiID id, const ImVec2& min, const ImVec2& max) {
    if (!g_audit.on || !ctx->CurrentWindow) return;
    if (g_audit.frame != ctx->FrameCount) {
        g_audit.frame = ctx->FrameCount;
        g_audit.items.clear();
        g_audit.marks.clear();
    }
    if (g_audit.root && ctx->CurrentWindow->RootWindow == g_audit.root && max.x > min.x && max.y > min.y)
        g_audit.items.push_back({id, g_audit.root, ImRect(min, max), g_audit.palette + (g_audit.section.empty() ? "" : "/" + g_audit.section), {}});
}

void auditNoteLabel(ImGuiID id, const char* label) {
    if (!g_audit.on || !label) return;
    for (auto it = g_audit.items.rbegin(); it != g_audit.items.rend(); ++it)
        if (it->id == id) {
            if (it->label.empty()) it->label = label;
            break;
        }
}
} // namespace

void PinAuditBegin() {
    SetAuditNotes(auditNoteItem, auditNoteLabel);
    g_audit.on = true;
    g_audit.items.clear();
    g_audit.marks.clear();
}

std::vector<std::string> PinAuditGaps() {
    std::vector<std::string> out;
    for (const PinAuditItem& item : g_audit.items) {
        const ImVec2 c = item.rect.GetCenter();
        bool covered = false;
        for (const auto& m : g_audit.marks)
            if (m.first == item.root && m.second.Contains(c)) {
                covered = true;
                break;
            }
        if (covered) continue;
        std::string label = item.label;
        if (const size_t hash = label.find("##"); hash != std::string::npos && hash > 0) label.resize(hash); // (the id part is not words)
        const bool words = std::any_of(label.begin(), label.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; });
        const std::string line = item.where + "/" + (label.empty() ? "(no label)" : !words ? "(icon)" : label); // (an icon button: its glyph is no words)
        if (std::find(out.begin(), out.end(), line) == out.end()) out.push_back(line);
    }
    return out;
}

void PinAuditEnd() {
    SetAuditNotes(nullptr, nullptr);
    g_audit.on = false;
    g_audit.items.clear();
    g_audit.marks.clear();
}

namespace {

// The look's hover ring round `r` at strength t (0-1): a tinted fill and a crisp border in every look, plus its flavour.
void drawRing(ImDrawList* dl, ImRect r, float t, float rounding, bool fill) {
    const float s = uiScale(), px = std::max(1.0f, std::floor(s + 0.25f));
    const ImVec4& ac = theme::accent;
    auto rect = [&](float grow, const ImVec4& c, float alpha, float w) {
        dl->AddRect(ImVec2(r.Min.x - grow, r.Min.y - grow), ImVec2(r.Max.x + grow, r.Max.y + grow), theme::u32(c, alpha * t),
                    rounding > 0.0f ? rounding + grow : 0.0f, 0, w);
    };
    const int look = theme::look.id;
    // Outlines (Preferences > Interface > Look) sets how loud the ring is: Off none (the fill and label only), Subtle
    // (the default) one faint line, On the look's full flavour; Outline opacity scales the lines.
    const int outlines = theme::look.outlines;
    const float op = theme::look.outlineOpacity;
    if (fill) dl->AddRectFilled(r.Min, r.Max, theme::u32(ac, (look == 2 ? 0.16f : look == 0 ? 0.07f : 0.10f) * t), rounding);
    // (Strokes sit half a stroke inside the rect, so the border is crisp and inside the item.)
    r.Min.x += 0.5f * px, r.Min.y += 0.5f * px, r.Max.x -= 0.5f * px, r.Max.y -= 0.5f * px;
    if (outlines == 0 || op <= 0.0f) return;
    t *= op;
    if (outlines == 1) {
        rect(0.0f, look == 0 ? theme::accentHover : ac, 0.40f, px);
        return;
    }
    switch (look) {
    case 0: // Classic: a subtle warm highlight
        rect(0.0f, theme::accentHover, 0.60f, px);
        break;
    case 2: // Phosphor: the inverse-video glow, light bleeding out of the item
        rect(1.0f * px, ac, 0.34f, px);
        rect(2.0f * px, ac, 0.16f, px);
        rect(3.0f * px, ac, 0.07f, px);
        rect(0.0f, ac, 1.0f, px);
        break;
    case 3: // Blueprint: a cyan line with a soft outer line, like a highlighted drawing stroke
        rect(1.5f * px, ac, 0.28f, 2.0f * px);
        rect(0.0f, ac, 1.0f, px);
        break;
    default: // Forge Terminal: the crisp accent border
        rect(0.0f, ac, 1.0f, std::max(px, std::floor(1.5f * s)));
        break;
    }
}

} // namespace

TileLift BeginTileLift(ImVec2 min, ImVec2 max, float rounding) {
    TileLift l;
    const ImGuiID id = ImGui::GetItemID();
    const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    NoHoverRing(id);
    l.dl = ImGui::GetWindowDrawList();
    l.min = min, l.max = max;
    l.t = disabled ? 0.0f : HoverAmount(id, ImGui::IsItemHovered() || focusedByKeyboard(id));
    if (l.t > 0.0f && !g_reduceMotion) {
        // A soft shadow under the lifted tile (drawn at its lifted size), then let the tile's own drawing out of the
        // clip by the lift.
        const float s = uiScale(), k = 0.025f * l.t;
        const ImVec2 c((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f), h((max.x - min.x) * (0.5f + k), (max.y - min.y) * (0.5f + k));
        for (int i = 3; i >= 1; --i) {
            const float g = float(i) * 1.5f * s, dy = 2.5f * s * l.t;
            l.dl->AddRectFilled(ImVec2(c.x - h.x - g, c.y - h.y - g + dy), ImVec2(c.x + h.x + g, c.y + h.y + g + dy),
                                IM_COL32(0, 0, 0, int(30.0f * l.t)), theme::rounding(rounding * s) + g);
        }
        const ImVec4 cr = l.dl->_CmdHeader.ClipRect;
        const float m = std::max(h.x, h.y) * 0.06f + 1.0f;
        l.dl->PushClipRect(ImVec2(std::max(cr.x - m, min.x - m), std::max(cr.y - m, min.y - m)),
                           ImVec2(std::min(cr.z + m, max.x + m), std::min(cr.w + m, max.y + m)), false);
        l.clip = true;
    }
    l.vtx = l.dl->VtxBuffer.Size;
    return l;
}

void EndTileLift(const TileLift& l, float rounding) {
    if (!l.dl || l.t <= 0.0f) return;
    ++g_liftsCounting;
    const ImVec2 c((l.min.x + l.max.x) * 0.5f, (l.min.y + l.max.y) * 0.5f);
    const float scale = g_reduceMotion ? 1.0f : 1.0f + 0.05f * l.t;
    if (scale != 1.0f)
        for (int i = l.vtx; i < l.dl->VtxBuffer.Size; ++i) {
            ImVec2& p = l.dl->VtxBuffer[i].pos;
            p = ImVec2(c.x + (p.x - c.x) * scale, c.y + (p.y - c.y) * scale);
        }
    const ImVec2 h((l.max.x - l.min.x) * 0.5f * scale, (l.max.y - l.min.y) * 0.5f * scale);
    const float s = uiScale(), px = std::max(1.0f, std::floor(s + 0.25f));
    // The glow ring just outside the tile (the active tile's orange outline stays inside it).
    const ImRect r(ImVec2(c.x - h.x - px, c.y - h.y - px), ImVec2(c.x + h.x + px, c.y + h.y + px));
    drawRing(l.dl, r, l.t, theme::rounding(rounding * s), false);
    if (theme::look.id != 2 && theme::look.outlines == 2) // a soft second line: the glow (Phosphor's ring brings its own)
        l.dl->AddRect(ImVec2(r.Min.x - 1.5f * px, r.Min.y - 1.5f * px), ImVec2(r.Max.x + 1.5f * px, r.Max.y + 1.5f * px),
                      theme::u32(theme::accent, 0.22f * l.t * theme::look.outlineOpacity), theme::rounding(rounding * s) + 1.5f * px, 0, 2.0f * px);
    if (l.clip) l.dl->PopClipRect();
}

void DrawHover(App& app) {
    g_reduceMotion = app.uiPrefs().reduceMotion;
    g_animatingLast = g_animating;
    g_animating = false;
    g_liftsShown = g_liftsCounting;
    g_liftsCounting = 0;
    g_ringsShown = 0;
    const ImGuiContext& g = *GImGui;
    ItemNotes& notes = itemNotes();
    if (notes.seenFrame != g.FrameCount) notes.seen.clear(), notes.noRing.clear(); // no items this frame
    // (focused stays 0 in the desktop app: ImGui's keyboard and gamepad navigation are off there, so it forces NavCursorVisible false each
    // frame; arrow keys, Space and Enter would fight the sculpting shortcuts. The focus ring waits for a design that doesn't steal those keys.)
    const ImGuiID hovered = g.HoveredId, focused = g.NavCursorVisible && g.NavWindow ? g.NavId : 0;
    const float fh = ImGui::GetFrameHeight();
    auto find = [&](ImGuiID id) -> const SeenItem* {
        if (!id || std::find(notes.noRing.begin(), notes.noRing.end(), id) != notes.noRing.end()) return nullptr;
        for (auto it = notes.seen.rbegin(); it != notes.seen.rend(); ++it)
            if (it->id == id) {
                // Only labelled widgets, and nothing as big as a view (the UV editor, the timeline's track).
                if (!it->labelled || (it->bb.GetWidth() > 16.0f * fh && it->bb.GetHeight() > 4.0f * fh)) return nullptr;
                return &*it;
            }
        return nullptr;
    };
    for (ImGuiID id : {hovered, focused})
        if (find(id) && std::find(notes.rings.begin(), notes.rings.end(), id) == notes.rings.end()) notes.rings.push_back(id);
    for (size_t i = 0; i < notes.rings.size();) {
        const ImGuiID id = notes.rings[i];
        const SeenItem* at = find(id);
        const bool on = at && (id == hovered || id == focused);
        const float t = HoverAmount(id, on);
        if (!at || t <= 0.0f) { // gone (its window closed, or it draws its own hover now), or faded out
            g_anims.erase(id);
            notes.rings.erase(notes.rings.begin() + std::ptrdiff_t(i));
            continue;
        }
        ImDrawList* dl = at->window->DrawList;
        const float m = 4.0f * uiScale();
        ImRect clip(at->clip.Min.x - m, at->clip.Min.y - m, at->clip.Max.x + m, at->clip.Max.y + m);
        clip.ClipWith(at->window->OuterRectClipped);
        clip.ClipWith(ImRect(ImVec2(0, 0), g.IO.DisplaySize));
        dl->PushClipRect(clip.Min, clip.Max, false);
        drawRing(dl, at->bb, t, ImGui::GetStyle().FrameRounding, id != g.ActiveId);
        dl->PopClipRect();
        ++g_ringsShown;
        ++i;
    }
    // Forget items that stopped animating long ago (a window closed under the pointer).
    const int frame = ImGui::GetFrameCount();
    for (auto it = g_anims.begin(); it != g_anims.end();)
        it = frame - it->second.frame > 120 ? g_anims.erase(it) : std::next(it);
}


void DelayedTooltip(const char* text) {
    if (!text || !*text || !tooltipDue()) return;
    const std::string shown = tr(text);
    ImGui::SetTooltip("%s", shown.c_str());
    noteTooltip(shown);
}

void TooltipReplace(const std::string& text) {
    ImGui::SetTooltip("%s", text.c_str());
    noteTooltip(text);
}

void ShortcutTooltip(const std::string& label, const std::string& chord, bool showUnbound) {
    if (label.empty() || (chord.empty() && !showUnbound) || !tooltipDue()) return;
    const std::string shown = chord.empty() ? label : label + " (" + chord + ")";
    ImGui::SetTooltip("%s", shown.c_str());
    noteTooltip(shown);
}

const std::string& TooltipShown() {
    static const std::string none;
    return g_tipFrame >= ImGui::GetFrameCount() - 1 ? g_tipShown : none;
}

bool ActionButton(App& app, const char* actionId, ImVec2 size, Look look) {
    int shelf, index;
    takeOrigin(shelf, index);
    const Action* a = app.actions().find(actionId);
    if (!a) {
        ImGui::BeginDisabled();
        ImGui::Button((std::string("?") + actionId).c_str(), size);
        ImGui::EndDisabled();
        return false;
    }
    // Copy what we need: running the action may add or replace actions.
    const std::string id = a->id, label = trAction(a->id, a->label); // the visible words in the interface language (I18n.h)
    const char* icon = a->icon;
    const std::function<void()> run = a->run;
    const bool enabled = !a->enabled || a->enabled();
    const bool checked = a->checked && a->checked();
    const float s = uiScale();
    if (look == Look::Icon && !icon) look = Look::Label;
    if (look == Look::IconLabel && !icon) look = Look::Label;
    // Too narrow for its words (the left shelf's Fill when the column shrinks to fit, Shell.cpp): the icon alone.
    if (look == Look::IconLabel && size.x > 0.0f &&
        ImGui::CalcTextSize((std::string(icon) + "  " + label).c_str()).x + 2.0f * ImGui::GetStyle().FramePadding.x > size.x)
        look = Look::Icon;
    if (look == Look::Icon && size.x <= 0.0f) size = ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    if (look == Look::Tile && size.x <= 0.0f) size = ImVec2(44.0f * s, 40.0f * s);

    // On: the accent fill for the current mode, a raised grey for the chosen side of a choice (Raise | Lower), a
    // raised grey with an accent underline for an option.
    const bool mode = IsModeAction(id), choice = IsChoiceAction(id);
    const std::string itemLabel = label + "##" + id;
    int colors = 0;
    if (checked) {
        ImGui::PushStyleColor(ImGuiCol_Button, mode ? theme::accent : theme::toggleOn);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, mode ? theme::accentHover : theme::toggleOnHover);
        ImGui::PushStyleColor(ImGuiCol_Text, mode ? theme::textOnAccent : theme::textBright);
        colors = 3;
    } else if (look != Look::Tile && enabled) {
        // Hover eases the fill towards the accent-tinted hover and brightens the label (Phosphor: inverse video, the
        // accent fill with a dark label); pressed is darker. (Hovered as of the last frame: the item isn't drawn yet.)
        const float h = HoverAmount(ImGui::GetID(itemLabel.c_str()), HoveredOrFocused(ImGui::GetID(itemLabel.c_str())));
        if (h > 0.0f) {
            auto mix = [h](const ImVec4& a, const ImVec4& b) {
                return ImVec4(a.x + (b.x - a.x) * h, a.y + (b.y - a.y) * h, a.z + (b.z - a.z) * h, a.w + (b.w - a.w) * h);
            };
            const bool inverse = theme::look.id == 2 && theme::look.outlines == 2; // (loud: Outlines On only)
            const ImVec4 fill = mix(ImGui::GetStyleColorVec4(ImGuiCol_Button), inverse ? theme::accent : theme::buttonHover);
            const ImVec4 ink = mix(ImGui::GetStyleColorVec4(ImGuiCol_Text), inverse ? theme::textOnAccent : theme::textHover);
            ImGui::PushStyleColor(ImGuiCol_Button, fill);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, fill);
            ImGui::PushStyleColor(ImGuiCol_Text, ink);
            colors = 3;
        }
    }
    // Customize Shelves: a button that doesn't apply now (Backface-style options, Vertex / Texture paint without a texture) must
    // still take the Ctrl+Alt press, or it can't be moved (#bug 45).
    const bool grabbable = app.layout().customize && CtrlHeld() && AltHeld();
    ImGui::BeginDisabled(!enabled && !grabbable);
    bool clicked = false;
    bool clipped = false;
    if (look == Look::Label) {
        clicked = ImGui::Button(itemLabel.c_str(), size);
        const float textW = ImGui::CalcTextSize(itemLabel.c_str(), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
        clipped = textW > ImGui::GetItemRectSize().x + 0.5f; // (a -1 width can cut it off too)
        if (clipped) Demo::noteClippedLabel(label);
    } else if (look == Look::IconLabel) {
        // Drawn by hand so the item keeps the plain label as its name ("Save Layout", not glyph + label).
        const std::string text = std::string(icon) + "  " + label;
        const ImGuiStyle& st = ImGui::GetStyle();
        const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        const ImVec2 full = ImGui::CalcItemSize(size, ts.x + st.FramePadding.x * 2.0f, ts.y + st.FramePadding.y * 2.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
        clicked = ImGui::Button(itemLabel.c_str(), full);
        ImGui::PopStyleColor();
        const ImRect r(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImGui::RenderTextClipped(ImVec2(r.Min.x + st.FramePadding.x, r.Min.y + st.FramePadding.y),
                                 ImVec2(r.Max.x - st.FramePadding.x, r.Max.y - st.FramePadding.y), text.c_str(), nullptr, &ts,
                                 st.ButtonTextAlign, &r);
        clipped = ts.x + st.FramePadding.x * 2.0f > full.x + 0.5f;
        if (clipped) Demo::noteClippedLabel(label);
    } else if (look == Look::Tile) {
        // Shelf tiles (Shell.cpp): brush thumbnails on the bottom shelf, a large icon over a caption on the
        // right shelf. The item keeps the plain label as its name.
        clicked = drawShelfTile(app, *a, size);
    } else {
        // Icon: the label stays the item's name (for tests and screen readers) but is drawn by hand.
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
        clicked = ImGui::Button(itemLabel.c_str(), size);
        ImGui::PopStyleColor();
        const ImRect r(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 fg = !enabled ? color::textDim : checked ? theme::u32(mode ? theme::textOnAccent : theme::textBright)
                                                              : ImGui::GetColorU32(ImGuiCol_Text);
        if (look == Look::Icon) {
            const ImVec2 is = ImGui::CalcTextSize(icon);
            dl->AddText(ImVec2(std::floor(r.GetCenter().x - is.x * 0.5f), std::floor(r.GetCenter().y - is.y * 0.5f)), fg, icon);
        } else {
            const ImVec2 is = ImGui::CalcTextSize(icon ? icon : "");
            const float small = 0.8f;
            ImFont* font = ImGui::GetFont();
            const float fs = ImGui::GetFontSize() * small;
            const ImVec2 ls = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, label.c_str());
            const float total = (icon ? is.y : 0.0f) + ls.y;
            float y = r.GetCenter().y - total * 0.5f;
            if (icon) {
                dl->AddText(ImVec2(std::floor(r.GetCenter().x - is.x * 0.5f), std::floor(y)), fg, icon);
                y += is.y;
            }
            const float maxW = r.GetWidth() - 2.0f * s;
            clipped = ls.x > maxW;
            const float x = clipped ? r.Min.x + 1.0f * s : r.GetCenter().x - ls.x * 0.5f;
            const ImVec4 clip(r.Min.x + 1.0f * s, r.Min.y, r.Max.x - 1.0f * s, r.Max.y);
            dl->AddText(font, fs, ImVec2(std::floor(x), std::floor(y)), fg, label.c_str(), nullptr, 0.0f, &clip);
        }
        clipped = clipped || look == Look::Icon;
    }
    ImGui::EndDisabled();
    if (id == "facegroup.group_masked" && (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || HoveredOrFocused(ImGui::GetItemID())))
        app.previewFromMask(); // (shows which faces it will take, PanelFaceGroups.cpp)
    if (colors) ImGui::PopStyleColor(colors);
    if (checked && !mode && !choice && look != Look::Tile)
        DrawOnMark(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax());

    const bool customize = app.layout().customize;
    dragSource(app, id.c_str(), label.c_str(), shelf, index);
    MyPanelDragSource(id.c_str(), false, label.c_str());
    if (shelf == ShelfNone) TouchPin("action:" + id, label.c_str()); // (a shelf's own button is not offered to a shelf again)
    g_inActionButton = true; // (the button is an "action:" entry: not a control too)
    g_actionClipped = clipped;
    HelpAction(app, id.c_str());
    g_actionClipped = false;
    g_inActionButton = false;
    if (!clicked) return false;
    if (MyPanelDragged()) return false; // the end of an Alt-drag into My Panel, not a click
    if (CtrlHeld() && AltHeld()) {
        // Ctrl+Alt+click: customize mode drags instead; otherwise it assigns a shortcut.
        // A click that moved was the start of a customize drag (Fenix, Discord: it rebound F silently).
        const ImVec2 io = ImGui::GetIO().MousePos, down = ImGui::GetIO().MouseClickedPos[0];
        const float moved = std::abs(io.x - down.x) + std::abs(io.y - down.y);
        if (!customize && moved < 4.0f) app.beginShortcutCapture(id);
        return false;
    }
    // Shift+click / Ctrl+click a brush: it becomes the Shift / Ctrl brush, the main one stays (ModifierBrush.cpp).
    if (const int type = brushTypeOfAction(id); type >= 0 && app.modifierBrushClick(type)) return true;
    if (run) run();
    return true;
}

float ButtonWidth(const char* label) {
    return ImGui::CalcTextSize(tr(label), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
}

float SliderWidth(const char* format, double value) {
    std::string fmt = format;
    if (const size_t at = fmt.find("%d"); at != std::string::npos) fmt.replace(at, 2, "%.0f");
    char shown[128];
    ImFormatString(shown, sizeof(shown), tr(fmt.c_str()), value);
    ImFont* numbers = theme::numberFont(); // as SliderInside draws it
    if (numbers) ImGui::PushFont(numbers);
    const float w = ImGui::CalcTextSize(shown).x;
    if (numbers) ImGui::PopFont();
    return w + 2.0f * ImGui::GetStyle().FramePadding.x;
}

float CheckboxWidth(const char* label) {
    return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(tr(label), nullptr, true).x;
}

bool SliderOnRelease(const char* id, float stored, float lo, float hi, const char* format, float* out) {
    static ImGuiID heldId = 0; // the slider being dragged and the value it showed last frame
    static float held = 0.0f;
    const ImGuiID gid = ImGui::GetID(id);
    float v = heldId == gid ? held : stored;
    ImGui::SliderFloat(id, &v, lo, hi, format);
    if (ImGui::IsItemActive()) heldId = gid, held = v;
    if (!ImGui::IsItemDeactivatedAfterEdit()) return false;
    if (heldId == gid) heldId = 0;
    *out = v;
    return true;
}

bool SliderInside(const char* id, float* v, float lo, float hi, const char* format, ImGuiSliderFlags flags) {
    const float w = ImGui::CalcItemWidth(), h = ImGui::GetFrameHeight();
    // Looks with technical numbers draw the label in the monospace font, padded to the same frame height.
    ImFont* numbers = theme::numberFont();
    const float outerSize = ImGui::GetFontSize();
    if (numbers) {
        ImGui::PushFont(numbers);
        const ImVec2 pad = ImGui::GetStyle().FramePadding;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(pad.x, pad.y + (outerSize - ImGui::GetFontSize()) * 0.5f));
    }
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Frame and fill go underneath the slider (which draws a transparent frame on top).
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(1, 1, 1, 0.04f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1, 1, 1, 0.06f));
    // No grab over the label: the position shows as the fill and a thin accent bar along the bottom.
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0, 0, 0, 0));
    BeginSliderDefault(v); // (DefaultNext just before: Reset to default on a slider that edits a copy, ValueReset.h)
    const bool changed = ImGui::SliderFloat(id, v, lo, hi, format ? tr(format) : format, flags);
    EndSliderDefault();
    if (format) { // the label inside, as drawn: wider than the slider is cut off
        char shown[128];
        ImFormatString(shown, sizeof(shown), tr(format), double(*v));
        if (ImGui::CalcTextSize(shown).x + 2.0f * ImGui::GetStyle().FramePadding.x > w + 0.5f) Demo::noteClippedLabel(shown);
    }
    const bool active = ImGui::IsItemActive();
    const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    const float hover = disabled ? 0.0f : HoverAmount(ImGui::GetItemID(), ImGui::IsItemHovered() || active || focusedByKeyboard(ImGui::GetItemID()));
    ImGui::PopStyleColor(5);
    if (numbers) {
        ImGui::PopStyleVar();
        ImGui::PopFont();
    }
    dl->ChannelsSetCurrent(0);
    float t = 0.0f;
    if (hi > lo) {
        if ((flags & ImGuiSliderFlags_Logarithmic) && lo > 0.0f)
            t = std::log(std::max(*v, lo) / lo) / std::log(hi / lo);
        else
            t = (*v - lo) / (hi - lo);
    }
    t = std::clamp(t, 0.0f, 1.0f);
    const float rounding = ImGui::GetStyle().FrameRounding;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);
    // The position: a quiet fill and a thin neutral bar along the bottom, the accent only while dragging, so a
    // palette of sliders isn't a stack of orange lines (docs/ui-design.md §10). Nothing at the very start, where a
    // rounded sliver would show as a stray stub.
    const float fillW = std::floor(w * t);
    if (fillW >= 1.0f) {
        const bool full = fillW >= w - 0.5f;
        dl->AddRectFilled(p, ImVec2(p.x + fillW, p.y + h), theme::u32(theme::sliderFill, active ? 1.5f : 1.0f + 0.35f * hover), rounding,
                          full ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersLeft);
        // Hover brightens the bar towards the accent and grows a knob at its end (Reduce motion: no growing).
        const float bar = std::max(1.0f, std::floor(2.0f * uiScale()));
        const ImVec4& b0 = theme::sliderBar;
        const ImVec4& b1 = theme::accent;
        const float k = active ? 1.0f : 0.6f * hover;
        const ImU32 barCol = theme::u32(ImVec4(b0.x + (b1.x - b0.x) * k, b0.y + (b1.y - b0.y) * k, b0.z + (b1.z - b0.z) * k, 1.0f));
        dl->AddRectFilled(ImVec2(p.x, p.y + h - bar), ImVec2(p.x + fillW, p.y + h), barCol, std::min(rounding, bar),
                          full ? ImDrawFlags_RoundCornersBottom : ImDrawFlags_RoundCornersBottomLeft);
        if (hover > 0.0f) {
            const float kw = bar * (ReduceMotion() ? 1.5f : 1.0f + 0.6f * hover), kh = bar * (ReduceMotion() ? 3.0f : 1.5f + 2.0f * hover);
            const float x = std::clamp(p.x + fillW, p.x + kw, p.x + w - kw);
            dl->AddRectFilled(ImVec2(x - kw, p.y + h - kh), ImVec2(x + kw, p.y + h), theme::u32(active ? theme::accent : theme::textBright, hover),
                              std::min(rounding, kw));
        }
    }
    dl->ChannelsMerge();
    // The value, exactly, while pointing at it or dragging (the label inside may round it or be clipped).
    if (hover > 0.0f && (ImGui::IsItemHovered() || active) && !CtrlHeld() && format && !ImGui::TempInputIsActive(ImGui::GetItemID())) {
        const char* f = tr(format);
        const char* spec = ImParseFormatFindStart(f);
        if (*spec) {
            char buf[32] = "";
            const char* one = ImParseFormatTrimDecorations(spec, buf, sizeof(buf));
            if (active || ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_NoSharedDelay)) ImGui::SetTooltip(one, double(*v));
        }
    }
    return changed;
}

namespace {
ImGuiID g_dragScrollWindow = 0; // the panel a drag is scrolling (0: none)
ImGuiMouseButton g_dragScrollButton = ImGuiMouseButton_Left;
bool g_dragScrollMoved = false;
int g_dragScrolls = 0;
float g_dragScrollY = 0.0f;
int g_popupsLastFrame = 0;   // pop-ups open at the end of the last frame (TapClosedPopup)
int g_popupClosedFrame = -9; // the frame that saw one fewer
ImGuiID g_popupOpener = 0;     // the root window the bottom pop-up was opened from (end of the last frame)
ImGuiID g_popupWindow = 0;     // the bottom pop-up's window (end of the last frame)
bool g_closingTap = false;     // HoldClosingTap holds a press
ImGuiID g_touchPress = 0; // touch: the scrolling panel or the menu a finger landed on a row or tile of (0: none), until it moves or lifts
int g_dragScrollFrame = -1; // the frame a watched press became a drag (its travel so far is already scrolled)

float touchSlop() { return 8.0f * uiScale(); } // a finger that travels further is a swipe, not a tap

// Touch: a finger that lands on a row or tile of a scrolling panel or menu and slides more than 8 dp along the way it scrolls
// scrolls it, as on any phone: the press stops being the item's, so the release fires nothing. Less travel is a tap (the item's).
// Across the scroll (a slider's drag in a menu that scrolls up and down) stays the item's. A menu's row is not held by its press
// (ActiveId 0): ImGui fires the row the finger LIFTS on, so any swipe takes that press, in a menu that fits and has nothing to scroll too.
// Before the frame's windows: on a slow frame the last move and the lift arrive together, and the row would fire first.
void watchTouchPress() {
    if (!g_touchPress) return;
    ImGuiContext& g = *GImGui;
    const ImGuiIO& io = g.IO;
    ImGuiWindow* w = ImGui::FindWindowByID(g_touchPress);
    const bool lifted = io.MouseReleased[ImGuiMouseButton_Left];
    if (!w || !(io.MouseDown[ImGuiMouseButton_Left] || lifted) || g.DragDropActive || (g.ActiveId != 0 && g.ActiveId == g.InputTextState.ID)) {
        g_touchPress = 0;
        return;
    }
    const ImVec2 d(io.MousePos.x - io.MouseClickedPos[ImGuiMouseButton_Left].x, io.MousePos.y - io.MouseClickedPos[ImGuiMouseButton_Left].y);
    const float slop = touchSlop(), ax = std::fabs(d.x), ay = std::fabs(d.y);
    const bool alongY = w->ScrollMax.y > 0.0f && ay > slop && ay >= ax;
    const bool alongX = w->ScrollMax.x > 0.0f && ax > slop && ax > ay;
    const bool row = g.ActiveId == 0 && (w->RootWindow->Flags & ImGuiWindowFlags_Popup) && std::hypot(d.x, d.y) > slop;
    if (alongY || alongX || row) {
        g_touchPress = 0;
        ImGui::ClearActiveID();
        // A submenu opens on the touch-down (ImGui: on hover). The finger only scrolled over its row: it goes again.
        for (int i = 0; i + 1 < g.OpenPopupStack.Size; ++i)
            if (g.OpenPopupStack[i].Window == w->RootWindow) {
                ImGui::ClosePopupToLevel(i + 1, true);
                break;
            }
        if (alongY) ImGui::SetScrollY(w, std::clamp(w->Scroll.y - d.y, 0.0f, w->ScrollMax.y));
        if (alongX) ImGui::SetScrollX(w, std::clamp(w->Scroll.x - d.x, 0.0f, w->ScrollMax.x));
        g_dragScrollWindow = w->ID;
        g_dragScrollButton = ImGuiMouseButton_Left;
        g_dragScrollMoved = alongY || alongX;
        g_dragScrollFrame = g.FrameCount;
        g_dragScrollY = w->ScrollTarget.y < FLT_MAX ? w->ScrollTarget.y : w->Scroll.y;
        ImGui::SetActiveID(w->GetID("##dragscroll"), w);
    } else if (lifted) {
        g_touchPress = 0;
    }
}
} // namespace

bool PressSwiped() {
    if (!g_touchLayout) return false;
    const ImGuiIO& io = ImGui::GetIO();
    const float slop = touchSlop();
    return io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] > slop * slop ||
           std::hypot(io.MousePos.x - io.MouseClickedPos[ImGuiMouseButton_Left].x, io.MousePos.y - io.MouseClickedPos[ImGuiMouseButton_Left].y) > slop;
}

void resetUiGlobals() {
    g_help = {};
    g_pinPalette.clear();
    g_pinSection.clear();
    g_pinCountPalette.clear();
    g_pinCountSection.clear();
    g_pin = {};
    g_pinActive = g_inActionButton = false;
    g_touchPin.armedCount = 0; // ("so far" is this script's: a warm app runs one script after another)
    g_shown.clear();
    g_popupInfo = true;
    g_nextShelf = ShelfNone, g_nextIndex = -1;
    g_anims.clear();
    g_reduceMotion = g_animating = g_animatingLast = false;
    ResetItemNotes();
    g_ringsShown = g_liftsShown = g_liftsCounting = 0;
    g_dragScrollWindow = 0;
    g_dragScrollButton = ImGuiMouseButton_Left;
    g_dragScrollMoved = false;
    g_dragScrolls = 0;
    g_dragScrollY = 0.0f;
    g_touchPress = 0;
    g_dragScrollFrame = -1;
    g_popupsLastFrame = 0;
    g_popupClosedFrame = -9;
    g_popupOpener = 0;
    g_popupWindow = 0;
    g_closingTap = false;
}

void DragScrollPanels() {
    ImGuiContext& g = *GImGui;
    const ImGuiIO& io = g.IO;
    if (g.OpenPopupStack.Size < g_popupsLastFrame) g_popupClosedFrame = g.FrameCount;
    g_popupsLastFrame = g.OpenPopupStack.Size; // (after every window: what the next frame's press finds open)
    if (g.OpenPopupStack.Size > 0) {
        const ImGuiWindow* from = g.OpenPopupStack[0].RestoreNavWindow;
        g_popupOpener = from ? from->RootWindow->ID : 0;
        g_popupWindow = g.OpenPopupStack[0].Window ? g.OpenPopupStack[0].Window->ID : 0;
    }
    if (g_dragScrollWindow) {
        ImGuiWindow* w = ImGui::FindWindowByID(g_dragScrollWindow);
        const ImGuiID id = w ? w->GetID("##dragscroll") : 0;
        if (!w || !io.MouseDown[g_dragScrollButton] || (g.ActiveId != 0 && g.ActiveId != id)) {
            if (w && g.ActiveId == id) ImGui::ClearActiveID();
            if (g_dragScrollMoved) ++g_dragScrolls;
            g_dragScrollWindow = 0;
            // A lifted finger points at nothing: left where the swipe ended, it would hover a row and open its submenu.
            if (g_touchLayout && g_dragScrollButton == ImGuiMouseButton_Left && !io.MouseDown[ImGuiMouseButton_Left]) ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            return;
        }
        ImGui::KeepAliveID(id); // holds the press: nothing under the pointer reacts, the window doesn't move
        if (g_dragScrollFrame != g.FrameCount && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
            if (w->ScrollMax.y > 0.0f) ImGui::SetScrollY(w, std::clamp(w->Scroll.y - io.MouseDelta.y, 0.0f, w->ScrollMax.y));
            if (w->ScrollMax.x > 0.0f) ImGui::SetScrollX(w, std::clamp(w->Scroll.x - io.MouseDelta.x, 0.0f, w->ScrollMax.x));
            g_dragScrollMoved = true;
            g_dragScrollY = w->ScrollTarget.y < FLT_MAX ? w->ScrollTarget.y : w->Scroll.y;
        }
        return;
    }
    if (g_touchPress) return; // (watchTouchPress: still a tap)
    // A press this frame: left only on empty space (nothing hovered or pressed) of a fixed panel, middle anywhere. The
    // nearest window that scrolls, from the one under the pointer out through its parents (a tray's sections are
    // child windows).
    for (const ImGuiMouseButton b : {ImGuiMouseButton_Left, ImGuiMouseButton_Middle}) {
        if (!ImGui::IsMouseClicked(b) || !g.HoveredWindow) continue;
        const bool onItem = b == ImGuiMouseButton_Left && (g.HoveredId != 0 || g.ActiveId != 0);
        if (onItem && !g_touchLayout) continue;
        if (b == ImGuiMouseButton_Middle && g.ActiveId != 0) continue;
        ImGuiWindow* w = g.HoveredWindow;
        while (w && !(w->ScrollMax.y > 0.0f || w->ScrollMax.x > 0.0f) && (w->Flags & ImGuiWindowFlags_ChildWindow)) w = w->ParentWindow;
        // (touch: a menu that fits takes part too, so a swipe over it never fires the row it ends on)
        const bool touchMenu = g_touchLayout && b == ImGuiMouseButton_Left && (g.HoveredWindow->RootWindow->Flags & ImGuiWindowFlags_Popup);
        const bool scrolls = w && (w->ScrollMax.y > 0.0f || w->ScrollMax.x > 0.0f);
        if (!scrolls && touchMenu && !(g.HoveredWindow->RootWindow->Flags & ImGuiWindowFlags_Modal)) w = g.HoveredWindow;
        else if (!scrolls) continue;
        if (w->ScrollbarY && io.MousePos.x >= w->InnerRect.Max.x) continue; // on its scroll bar: ImGui's own
        if (onItem) { // touch: watched above until it moves (a scroll) or lifts (the item's tap); fixed panels and menus only
            if ((w->RootWindow->Flags & (ImGuiWindowFlags_NoMove | ImGuiWindowFlags_Popup)) && !(g.ActiveId != 0 && g.ActiveId == g.InputTextState.ID)) g_touchPress = w->ID;
            continue;
        }
        // A left-drag on a floating window (or its title bar) moves the window, as ever: only the fixed panels
        // (trays, palettes, shelves) scroll with it, and a menu's text and gaps under a finger. The middle button never moves
        // windows, so it scrolls any.
        if (b == ImGuiMouseButton_Left && ((!(w->RootWindow->Flags & ImGuiWindowFlags_NoMove) && !touchMenu) ||
                                           w->RootWindow->TitleBarRect().Contains(io.MousePos)))
            continue;
        g_dragScrollWindow = w->ID;
        g_dragScrollButton = b;
        g_dragScrollMoved = false;
        ImGui::SetActiveID(w->GetID("##dragscroll"), w);
        return;
    }
}

int DragScrolls() { return g_dragScrolls; }
void HoldClosingTap() {
    watchTouchPress();
    ImGuiContext& g = *GImGui;
    const ImGuiID id = ImHashStr("##closingtap");
    if (g_closingTap) {
        if (g.IO.MouseDown[ImGuiMouseButton_Left] && g.ActiveId == id) {
            ImGui::KeepAliveID(id);
            return;
        }
        if (g.ActiveId == id) ImGui::ClearActiveID();
        g_closingTap = false;
        return;
    }
    if (!g_touchLayout || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) || g.ActiveId != 0) return;
    if (g_popupsLastFrame == 0 && g.FrameCount - g_popupClosedFrame > 2) return; // (no menu was open: an ordinary press)
    const ImGuiWindow* h = g.HoveredWindow;
    if (h) {
        for (const ImGuiPopupData& p : g.OpenPopupStack)
            if (p.Window && h->RootWindow == p.Window->RootWindow) return; // on an open pop-up: its own
        if (h->RootWindow->ID == g_popupOpener) return;
        // Drawn over the menu (the quick tour's bar over the palette its Show me opened): its press, as one tap
        if (ImGuiWindow* menu = g_popupWindow ? ImGui::FindWindowByID(g_popupWindow) : nullptr)
            if (ImGui::FindWindowDisplayIndex(h->RootWindow) > ImGui::FindWindowDisplayIndex(menu)) return;
    }
    ImGui::SetActiveID(id, nullptr);
    g_closingTap = true;
}

bool TapClosedPopup() {
    const ImGuiContext& g = *GImGui;
    // (the finger's touch-down can close it a frame or two before its press reaches the items: the app closes a menu on a touch outside it)
    return g_touchLayout && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
           (g.OpenPopupStack.Size < g_popupsLastFrame || g.FrameCount - g_popupClosedFrame <= 2);
}
float DragScrollY() { return g_dragScrollY; }

void DrawHelp(App& app) {
    const UiPrefs& prefs = app.uiPrefs();
    g_popupInfo = prefs.popupInfo;
    ImGui::GetStyle().HoverDelayNormal = std::max(0.05f, prefs.tooltipDelay);
    g_shown.clear();
    if (!g_help.active) return;
    HelpRequest r = std::move(g_help);
    g_help = HelpRequest{};
    if (!wantHelp()) return;
    const bool alternate = AltHeld() && r.hasCommand; // Ctrl+Alt: the scripting reference

    const float s = uiScale(), width = 340.0f * s;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    ImVec2 size(width, 120.0f * s);
    if (ImGuiWindow* last = ImGui::FindWindowByName("##sf_help")) size.y = last->Size.y;
    ImVec2 pos(mouse.x + 18.0f * s, mouse.y + 18.0f * s);
    if (pos.x + size.x > vp->Pos.x + vp->Size.x - 4.0f * s) pos.x = mouse.x - 12.0f * s - size.x;
    if (pos.y + size.y > vp->Pos.y + vp->Size.y - 4.0f * s) pos.y = mouse.y - 12.0f * s - size.y;
    pos.x = std::max(pos.x, vp->Pos.x + 4.0f * s);
    pos.y = std::max(pos.y, vp->Pos.y + 4.0f * s);

    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, FLT_MAX));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 9.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * s, 4.0f * s));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, rgba(lookColor(IM_COL32(0x18, 0x18, 0x1a, 0xff), theme::shellBg), std::clamp(prefs.helpOpacity, 0.3f, 1.0f)));
    // Help is the info role (Theme.h): its blue edge and strip, or the accent edge with Pop-up colours off.
    ImGui::PushStyleColor(ImGuiCol_Border, theme::rolePopups ? theme::edge(theme::Role::Info) : rgba(color::accent, 0.6f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;
    if (ImGui::Begin("##sf_help", nullptr, flags)) {
        RoleStrip(theme::Role::Info);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        // Title row: icon + title (SemiBold), keycaps on the right.
        const float keysW = r.shortcut.empty() ? 0.0f : KeycapsWidth(r.shortcut);
        ImGui::PushFont(app.helpTitleFont());
        const std::string title = (r.icon ? std::string(r.icon) + "  " : std::string()) + r.title +
                                  (alternate ? "  \xc2\xb7  script" : "");
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - keysW - 8.0f * s);
        ImGui::TextUnformatted(title.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        if (!r.shortcut.empty()) {
            ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - keysW);
            Keycaps(r.shortcut);
        }
        {
            const ImVec2 a = ImGui::GetCursorScreenPos();
            dl->AddLine(ImVec2(a.x, a.y + 1.0f * s), ImVec2(a.x + ImGui::GetContentRegionAvail().x, a.y + 1.0f * s),
                        lookColor(IM_COL32(0x34, 0x34, 0x38, 0xff), theme::sectionRule));
            ImGui::Dummy(ImVec2(0, 3.0f * s));
        }
        ImGui::PushTextWrapPos(0.0f);
        if (!alternate) {
            ImGui::PushStyleColor(ImGuiCol_Text, rgba(lookColor(IM_COL32(0xc8, 0xc8, 0xc8, 0xff), theme::text)));
            ImGui::TextUnformatted(r.description.empty() ? tr("No description yet.") : r.description.c_str());
            ImGui::PopStyleColor();
            if (r.hasCommand && !r.params.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, rgba(color::textDim));
                ImGui::TextUnformatted(tr("Hold Alt for the scripting parameters."));
                ImGui::PopStyleColor();
            }
        } else {
            ImGui::PushFont(app.consoleFont());
            std::string usage = r.command;
            for (const auto& p : r.params)
                usage += p.required ? " " + p.name + "=<" + typeName(p.type) + ">" : " [" + p.name + "=...]";
            ImGui::TextColored(rgba(color::accent), "%s", usage.c_str());
            ImGui::PopFont();
            if (r.params.empty()) ImGui::TextColored(rgba(color::textDim), "%s", tr("No parameters."));
            for (const auto& p : r.params) {
                ImGui::PushFont(app.consoleFont());
                ImGui::TextColored(rgba(color::text), "%s", p.name.c_str());
                ImGui::PopFont();
                ImGui::SameLine();
                ImGui::TextColored(rgba(color::textDim), "%s%s", typeName(p.type), p.required ? ", required" : "");
                ImGui::Indent(10.0f * s);
                ImGui::PushStyleColor(ImGuiCol_Text, rgba(lookColor(IM_COL32(0xc8, 0xc8, 0xc8, 0xff), theme::text)));
                ImGui::TextUnformatted(p.description.c_str());
                ImGui::PopStyleColor();
                ImGui::Unindent(10.0f * s);
            }
        }
        if (r.disabled) ImGui::TextColored(rgba(color::danger), "%s", tr("Not available right now."));
        ImGui::PopTextWrapPos();
        // The user guide chapter about it: F1 (with Ctrl still held) opens it.
        if (const std::string chapter = UserGuide::chapterFor(r.path, r.actionId); !chapter.empty()) {
            const std::string title = app.guide().chapterTitle(chapter);
            if (!title.empty()) {
                ImGui::Dummy(ImVec2(0, 1.0f * s));
                Keycaps("F1");
                ImGui::SameLine();
                ImGui::TextColored(rgba(color::textDim), tr("Learn more: %s"), title.c_str());
                if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) app.guide().open(chapter);
                r.description += "\nLearn more: " + title;
            }
        }
        // Footer: where it lives (dim) and the script command (mono, right).
        if (!r.path.empty() || !r.command.empty()) {
            ImGui::Dummy(ImVec2(0, 2.0f * s));
            ImGui::SetWindowFontScale(0.82f);
            if (!r.path.empty()) ImGui::TextColored(rgba(color::textDim), "%s", trPath(r.path).c_str());
            ImGui::SetWindowFontScale(1.0f);
            if (!r.command.empty()) {
                ImGui::PushFont(app.consoleFont());
                const float cw = ImGui::CalcTextSize(r.command.c_str()).x;
                if (!r.path.empty()) ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - cw);
                else ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - cw);
                ImGui::TextColored(rgba(color::textDim), "%s", r.command.c_str());
                ImGui::PopFont();
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(4);

    g_shown = r.title + "\n" + r.shortcut + "\n" + r.description + "\n" + r.path + "\n" + r.command;
    for (const auto& p : r.params) g_shown += "\n" + p.name + ": " + p.description;
}

const std::string& HelpShown() { return g_shown; }

namespace {
int g_roleColors = 0; // what the last PushRole pushed
} // namespace

ImVec4 RoleSurface(theme::Role role, float lift, float wash) {
    const ImVec4 e = theme::edge(role), base = theme::panelBg, white(1, 1, 1, 1);
    auto mix = [](const ImVec4& a, const ImVec4& b, float t) {
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.0f);
    };
    // One step lighter than the panels, so it sits on the UI, with a wash of the role.
    return mix(mix(base, white, lift < 0.0f ? theme::popupLift : lift), e, wash);
}

void PushRole(theme::Role role) {
    g_roleColors = 0;
    if (!theme::rolePopups) return;
    const ImVec4 e = theme::edge(role);
    auto mix = [](const ImVec4& a, const ImVec4& b, float t) {
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.0f);
    };
    // Its buttons and fields lift with the surface, so they keep their step above it.
    const ImVec4 white(1, 1, 1, 1);
    const float step = theme::popupLift;
    const ImVec4 surface = RoleSurface(role);
    const ImVec4 title = ImGui::GetStyleColorVec4(ImGuiCol_TitleBg), border = ImGui::GetStyleColorVec4(ImGuiCol_Border);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, surface);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, surface);
    ImGui::PushStyleColor(ImGuiCol_Border, mix(border, e, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, mix(title, e, 0.20f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, mix(title, e, 0.26f));
    const ImGuiCol lifted[] = {ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive, ImGuiCol_FrameBg,
                               ImGuiCol_FrameBgHovered};
    for (ImGuiCol c : lifted) ImGui::PushStyleColor(c, mix(ImGui::GetStyleColorVec4(c), white, step));
    g_roleColors = 5 + int(std::size(lifted));
}

void PopRole() {
    if (g_roleColors) ImGui::PopStyleColor(g_roleColors);
    g_roleColors = 0;
}

void RoleStrip(theme::Role role) {
    if (!theme::rolePopups) return;
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (!w || w->SkipItems) return;
    ImDrawList* dl = w->DrawList;
    const float s = std::max(1.0f, ImGui::GetStyle().FramePadding.y / 3.0f); // the UI scale (FramePadding is 3 at 100 %)
    const ImRect r = w->Rect();
    const ImU32 edge = theme::u32(theme::edge(role));
    dl->PushClipRect(r.Min, r.Max, false);
    const float strip = std::max(3.0f, std::round(4.0f * s));
    dl->PushClipRect(r.Min, ImVec2(r.Max.x, r.Min.y + strip), true); // the top of the window's own rounded shape
    dl->AddRectFilled(r.Min, r.Max, edge, w->WindowRounding);
    dl->PopClipRect();
    if (!(w->Flags & ImGuiWindowFlags_NoTitleBar)) {
        // The role's icon just after the title, while it clears the close button.
        const ImRect bar = w->TitleBarRect();
        const ImGuiStyle& st = ImGui::GetStyle();
        const char* end = ImGui::FindRenderedTextEnd(w->Name);
        const float titleW = ImGui::CalcTextSize(w->Name, end).x;
        const char* icon = theme::roleIcon(role);
        const ImVec2 iconSize = ImGui::CalcTextSize(icon);
        const float x = std::floor(bar.Min.x + st.FramePadding.x + titleW + st.ItemInnerSpacing.x * 2.0f);
        const float closeW = w->HasCloseButton ? ImGui::GetFrameHeight() : 0.0f;
        if (x + iconSize.x < bar.Max.x - st.FramePadding.x - closeW)
            dl->AddText(ImVec2(x, std::floor(bar.GetCenter().y - iconSize.y * 0.5f)), theme::u32(theme::ink(role)), icon);
    }
    dl->PopClipRect();
}

} // namespace sf::ui
