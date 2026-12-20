// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// My Panel (Member Request, November 2026): a panel of your own. Hold Alt and drag a button, a section header or (0.14)
// any one control, a checkbox, slider, choice or readout, from any palette into it; it holds that button, that whole
// section (its controls, live) or that one control. Open it in a tray or a drop-down like any palette (and in a window
// of its own, docs/design/detach-panels.md), or float it at the cursor with a key (ui.my_panel). Alt-drag inside it to
// reorder; drag an entry out, or right-click it, to remove it. What it holds is saved with the layout (UiLayout::myPanel).
//
// A control entry ("control:<scope>/<key>") is drawn by drawing its scope's body, the section (or the palette's own
// controls) the same way a section entry is, in a child window cropped to that one control: the body starts above the
// child by the control's measured offset and a clip rect hides its neighbours. The control is the palette's own widget,
// so it cannot differ from it. ui::HelpText / HelpAction, which follow nearly every control, are the marker that names
// it (the English help title, or the action id) and measures it (Ui.cpp pinLastItem).
#include "app/App.h"

#include "app/Demo.h"
#include "app/I18n.h"
#include "app/Palettes.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/UiLayout.h"

#include <IconsLucide.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace sf {

namespace {

constexpr float kHeaderH = 22.0f; // a section's header row, unscaled

bool contains(const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); }

// The palette a section id belongs to ("tool.geometry" -> "tool"), or nullptr.
const PaletteDef* paletteOfSection(const std::string& sectionId) {
    const PaletteDef* def = findPalette(sectionId.substr(0, sectionId.find('.')));
    return def && std::string_view(def->id) != "mypanel" ? def : nullptr;
}

} // namespace

bool App::myPanelAdd(const std::string& entry, int at, const MyPanelCell* cell) {
    const MyPanelEntry e = myPanelEntry(entry);
    if (!e.valid() || entry.size() >= sizeof(ui::MyPanelPayload::entry)) return false;
    if (e.control ? !paletteOfSection(e.scope()) : e.section ? !paletteOfSection(e.id) : !actions_.find(e.id)) return false;
    auto& list = layout_.myPanel;
    auto& cells = layout_.myPanelCells;
    const auto it = std::find(list.begin(), list.end(), entry);
    const bool isNew = it == list.end();
    if (isNew && list.size() >= kMyPanelMax) {
        status_ = "My Panel is full (64 entries): remove one first";
        return false;
    }
    if (layout_.myPanelFree) {
        for (auto c = cells.begin(); c != cells.end();) c = contains(list, c->first) ? std::next(c) : cells.erase(c); // (gone entries free their cells)
        if (!cell) { // no place named (a touch pick, a script): at the end; its cell is found when it is drawn
            if (isNew) list.push_back(entry), noteLayoutChanged();
            return true;
        }
        if (isNew) {
            myPanelAssignCells(list, cells, myPanelCols_); // (the others get their cells first, so the new one lands among them)
            list.push_back(entry);
        }
        if (!myPanelPlaceCell(list, cells, entry, cell->col, cell->row, myPanelCols_)) {
            status_ = "My Panel has no room below: close the gaps or remove one first";
            if (isNew) list.pop_back();
            return false;
        }
        noteLayoutChanged();
        return true;
    }
    if (!isNew) { // already there: a move
        const int from = int(it - list.begin());
        list.erase(it);
        if (from < at) --at;
    }
    list.insert(list.begin() + std::clamp(at, 0, int(list.size())), entry);
    noteLayoutChanged();
    return true;
}

// One section's controls without its header: the palette body runs with every item skipped (SkipItems) and only the
// section's own body let through (App::subpalette and tray::Section, Palettes.cpp). Every section of a palette is
// drawn by the same code, here and in the palette, so a control cannot differ between the two.
void App::drawMyPanelSection(const std::string& sectionId) { drawMyPanelScope(sectionId); }

// A scope is a section id ("tool.display") or a palette id ("draw"): the palette's own controls outside every section
// (subpalette() then keeps every section shut).
void App::drawMyPanelScope(const std::string& scope) {
    const PaletteDef* def = paletteOfSection(scope);
    if (!def) return;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const bool wasSkipping = window->SkipItems;
    const bool paletteLevel = scope.find('.') == std::string::npos;
    myPanelSection_ = scope;
    myPanelPaletteLevel_ = paletteLevel;
    tray::scopeSkip(!paletteLevel);
    ImGui::PushID(scope.c_str());
    ui::PinPalette(def->id); // its controls are My Panel entries (Ui.h), here as in the palette
    const bool readOnly = ui::BeginPaletteItems();
    (this->*(def->draw))();
    ui::EndPaletteItems(readOnly);
    ui::PinPalette("");
    ImGui::PopID();
    tray::scopeSkipEnd();
    window->SkipItems = wasSkipping;
    myPanelSection_.clear();
    myPanelPaletteLevel_ = false;
}

// The words of a control entry when the control itself cannot be shown: its help title (English, translated here), or
// the action's label; a repeat's "#2" dropped.
static std::string controlWords(App& app, const MyPanelEntry& e) {
    std::string key = e.key();
    if (const size_t hash = key.rfind('#'); hash != std::string::npos && hash > 0 && key.find_first_not_of("0123456789", hash + 1) == std::string::npos)
        key.resize(hash);
    if (const Action* a = app.actions().find(key)) return trAction(a->id, a->label);
    return tr(key.c_str());
}

std::string App::shelfItemForEntry(const std::string& entry) const {
    const MyPanelEntry e = myPanelEntry(entry);
    if (!e.valid() || e.section) return {};
    if (e.control) return paletteOfSection(e.scope()) ? entry : std::string();
    return actions_.find(e.id) ? e.id : std::string();
}

bool App::drawPinnedControl(const std::string& entry, const MyPanelEntry& e, int host, float layoutWidth, bool fit, float rowH,
                            ImRect& rect, bool& remove) {
    const std::string scope = e.scope(), key = e.key();
    if (!paletteOfSection(scope)) return false;
    const ui::HostedMenus hosted; // (its right-click menu offers Reset to default, ValueReset.h)
    const float s = uiScale_;
    const bool panel = host == ui::HostMyPanel;
    const float width = std::max(layoutWidth, 1.0f);
    PinnedControlPlace& place = pinnedControls_[pinnedPlaceKey(host, entry)];
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav; // (nav would scroll it to a hidden neighbour)
    ImGui::PushID(entry.c_str());
    // The first time, and after it went missing (then twice a second, not every frame): lay the body out unseen and find the control.
    if (!place.known && !(place.missing && ImGui::GetTime() - place.measured < 0.5)) {
        const ImVec2 start = ImGui::GetCursorScreenPos();
        place.missing = true;
        place.measured = ImGui::GetTime();
        if (ImGui::BeginChild(("##pinned.measure." + entry).c_str(), ImVec2(width, 1.0f), ImGuiChildFlags_None,
                              flags | ImGuiWindowFlags_NoInputs)) {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            ui::BeginPinnedControl(scope, key, true, host);
            drawMyPanelScope(scope);
            const ui::PinnedControl r = ui::EndPinnedControl();
            if (r.found) {
                place.known = true;
                place.missing = false;
                place.x = r.min.x - origin.x;
                place.y = r.min.y - origin.y;
                place.w = r.max.x - r.min.x;
                place.h = r.max.y - r.min.y;
                place.lineX = r.lineX - origin.x;
            }
        }
        ImGui::EndChild();
        ImGui::SetCursorScreenPos(start); // (the 1 px child took no room)
    }
    if (!place.known || place.h < 1.0f || place.w < 1.0f) { // hidden in this state (a readout of levels the Part has none of)
        if (!panel && !layout_.customize) { // a shelf: a contextual item, not shown (from the next frame on, not laid out either)
            ImGui::Dummy(ImVec2(0, 0));
            rect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
            ImGui::PopID();
            return true;
        }
        const std::string words = controlWords(*this, e);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float h = std::max(ImGui::GetFrameHeight(), rowH);
        const float w = panel ? width : std::min(width, ImGui::CalcTextSize(words.c_str()).x + 16.0f * s);
        ImGui::InvisibleButton("##pinned.control.missing", ImVec2(w, h));
        rect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ui::MyPanelDragEntry(entry, words.c_str(), panel);
        if (ImGui::BeginPopupContextItem("##pinned.ctx")) {
            if (ImGui::MenuItem(tr(panel ? "Remove from My Panel" : "Remove from shelf"))) remove = true;
            ImGui::EndPopup();
        }
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float ty = std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f);
        dl->AddText(ImVec2(p.x + 8.0f * s, ty), theme::u32(theme::textDim, 0.7f), words.c_str());
        if (panel) {
            const std::string note = tr("(not shown now)");
            const float nw = ImGui::CalcTextSize(note.c_str()).x;
            dl->AddText(ImVec2(std::max(p.x + 8.0f * s + ImGui::CalcTextSize(words.c_str()).x + 8.0f * s, p.x + width - nw), ty),
                        theme::u32(theme::textDim, 0.5f), note.c_str());
        }
        ui::DelayedTooltip(tr("Its palette does not show this control right now (it depends on the Part or the mode). It comes back when it does."));
        ImGui::PopID();
        return true;
    }
    // The control, live: the body drawn so the control lands at the top of a child as tall as it, cropped to its width.
    // In My Panel one from the middle of a row ("Mask" between Wireframe and Groups) is moved left to where its row starts;
    // on a shelf every control sits flush left. (Every line of the body starts at the child's left edge, so the move left is
    // the child's scroll: its content is told to be that much wider and it is scrolled by as much, every frame; no scrollbar,
    // no wheel. The content width is set every time, so the body is laid out at `width` however wide the item is.)
    const float shift = panel ? std::max(0.0f, place.x - place.lineX) : std::max(0.0f, place.x);
    const float itemW = fit ? std::clamp(place.w + 2.0f * s, 1.0f, width) : width;
    const float itemH = std::max(place.h, rowH);
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(itemW, itemH)); // the item's room; the child sits in it, centred
    const ImVec2 childMin(start.x, std::floor(start.y + (itemH - place.h) * 0.5f));
    ImGui::SetCursorScreenPos(childMin);
    ImGui::SetNextWindowContentSize(ImVec2(width + shift, 0.0f));
    ImGui::SetNextWindowScroll(ImVec2(shift, 0.0f)); // (every frame: a row that stops being one keeps no stale scroll)
    ui::PinnedControl r;
    // A shelf in Customize Shelves with Ctrl+Alt held: the control is grabbed through a button the shelf lays over it (Shell.cpp
    // drawShelfItem), so its child takes no input, or the pointer would hover the child and the shelf's press never lands.
    const bool inert = !panel && layout_.customize && ui::CtrlHeld() && ui::AltHeld();
    const bool drawn = ImGui::BeginChild(("##pinned.control." + entry).c_str(), ImVec2(itemW, place.h), ImGuiChildFlags_None,
                                         flags | (inert ? ImGuiWindowFlags_NoInputs : 0));
    if (drawn) {
        const ImVec2 origin(childMin.x - shift, childMin.y - place.y);
        const float left = childMin.x + place.x - shift;
        ImGui::PushClipRect(ImVec2(left - 1.0f, childMin.y), ImVec2(left + place.w + 1.0f, childMin.y + place.h), true);
        ImGui::SetCursorScreenPos(origin);
        ui::BeginPinnedControl(scope, key, false, host);
        drawMyPanelScope(scope);
        r = ui::EndPinnedControl();
        ImGui::PopClipRect();
        if (r.found) { // where it is now, for the next frame (a readout grows, a row above it appears)
            place.x = r.min.x - origin.x;
            place.y = r.min.y - origin.y;
            place.w = r.max.x - r.min.x;
            place.h = r.max.y - r.min.y;
            place.lineX = r.lineX - origin.x;
        }
        // A control wider than its host (a long checkbox label on a side shelf, or in a narrow tray): the cut is visible, "..."
        // over its last letters in the host's background, with the full name on hover or Ctrl help as before (cto 11-24: a
        // silent cut reads as a different, wrong label).
        if (r.found && r.max.x > childMin.x + itemW + 1.0f && itemW > 40.0f * s) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const char* dots = "...";
            const float dw = ImGui::CalcTextSize(dots).x, right = childMin.x + itemW, x0 = right - dw - 1.0f * s;
            dl->AddRectFilled(ImVec2(x0 - 2.0f * s, childMin.y), ImVec2(right, childMin.y + place.h),
                              panel ? ImGui::GetColorU32(ImGuiCol_WindowBg) : theme::u32(theme::shellBg));
            dl->AddText(ImVec2(x0, std::floor(childMin.y + (place.h - ImGui::GetFontSize()) * 0.5f)), ImGui::GetColorU32(ImGuiCol_Text), dots);
        }
    }
    ImGui::EndChild();
    ImGui::EndGroup();
    rect = ImRect(start, ImVec2(start.x + itemW, start.y + itemH));
    if (drawn && !r.found) place.known = false; // gone this frame: measured again next frame, the placeholder meanwhile
    if (r.remove) remove = true;
    ImGui::PopID();
    return true;
}

void App::drawPalette_MyPanel() {
    const float s = uiScale_;
    auto& entries = layout_.myPanel;
    auto& cells = layout_.myPanelCells;
    const bool popup = myPanelDrawPopup_;
    const bool free = layout_.myPanelFree;
    ImGui::PushID("mypanel");
    const ImVec2 areaMin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float gapX = ImGui::GetStyle().ItemSpacing.x, gapY = ImGui::GetStyle().ItemSpacing.y;
    // The free grid: cells one button wide (the setting), a frame tall; the columns that fit the panel as it is now.
    const float cellW = std::floor(myPanelCellWidth(layout_.myPanelCell) * s), cellH = ImGui::GetFrameHeight();
    const int cols = std::clamp(int((width + 0.5f) / cellW), 1, kMyPanelMaxCol + 1);
    if (free) {
        myPanelCols_ = cols;
        bool changed = false;
        for (auto it = cells.begin(); it != cells.end();) { // (an entry that was removed frees its cell)
            if (contains(entries, it->first)) ++it;
            else it = cells.erase(it), changed = true;
        }
        const size_t before = cells.size();
        myPanelAssignCells(entries, cells, cols); // (an entry with no cell yet: dragged in some other way, or the panel was stacked)
        if (changed || cells.size() != before) noteLayoutChanged();
    }
    std::vector<ImRect> rects(entries.size()); // each entry's first item (a section: its header), for where a drop lands
    std::vector<bool> isSection(entries.size(), false); // ... a row of its own (a section's header, a control)
    std::string remove;                         // an entry the member removed this frame
    bool prevButton = false;                    // the last entry was a button: the next one may share its line
    float lineRight = 0.0f;                     // where that line ends (screen x)
    // The right-click menu of the item just drawn: one per entry. (Its id is the entry's: with the one id every entry's
    // BeginPopupContextItem opened the same popup, so a right-click listed "Remove from My Panel" once per entry, and the
    // pick removed the first one drawn, not the one clicked.)
    auto entryMenu = [&](const std::string& entry) {
        bool picked = false;
        ImGui::PushID(entry.c_str());
        if (ImGui::BeginPopupContextItem("##mypanel.ctx")) {
            if (const int frame = ImGui::GetFrameCount(); myPanelMenusFrame_ != frame) myPanelMenusFrame_ = frame, myPanelMenus_ = 0;
            ++myPanelMenus_;
            picked = ImGui::MenuItem(tr("Remove from My Panel"));
            ImGui::EndPopup();
        }
        ImGui::PopID();
        return picked;
    };
    // One control, a section (header, then its controls) and one button, the same in both layouts.
    auto drawControl = [&](size_t i, const MyPanelEntry& e) {
        bool removeThis = false;
        if (!drawPinnedControl(entries[i], e, ui::HostMyPanel, width, false, 0.0f, rects[i], removeThis)) return; // a palette this version no longer has
        isSection[i] = true;
        if (removeThis) remove = entries[i];
    };
    auto drawSection = [&](size_t i, const MyPanelEntry& e) {
        const PaletteDef* def = paletteOfSection(e.id);
        if (!def) return; // a section this version no longer has: skipped, kept (the file may be from a newer one)
        isSection[i] = true;
        const bool folded = contains(myPanelFolded_, e.id);
        if (!myPanelTitles_.count(e.id)) { // the first time: draw nothing, only learn its title
            myPanelProbe_ = true;
            drawMyPanelSection(e.id);
            myPanelProbe_ = false;
        }
        const auto title = myPanelTitles_.find(e.id);
        const std::string name = title == myPanelTitles_.end() ? e.id : tr(title->second.c_str());
        // The header: a quiet row like a palette's, title at the left, chevron at the right. Click folds it here only.
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = kHeaderH * s;
        bool clicked = ImGui::InvisibleButton((name + "##mypanel.section." + e.id).c_str(), ImVec2(w, h));
        const bool hovered = ImGui::IsItemHovered();
        rects[i] = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ui::MyPanelDragSource(e.id.c_str(), true, name.c_str(), true);
        if (clicked && ui::MyPanelDragged()) clicked = false;
        if (entryMenu(entries[i])) remove = entries[i];
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(hovered ? theme::headerHover : theme::header, folded ? 0.6f : 0.9f),
                          theme::rounding(2.0f * s));
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f * s), ImVec2(p.x + w, p.y + h - 0.5f * s), theme::u32(theme::sectionRule), 1.0f * s);
        const char* chevron = folded ? ICON_LC_CHEVRON_RIGHT : ICON_LC_CHEVRON_DOWN;
        const float cs = ImGui::GetFontSize() * 0.8f;
        const ImVec2 cz = ImGui::GetFont()->CalcTextSizeA(cs, FLT_MAX, 0.0f, chevron);
        dl->AddText(ImGui::GetFont(), cs, ImVec2(std::floor(p.x + w - h * 0.5f - cz.x * 0.5f), std::floor(p.y + (h - cz.y) * 0.5f)),
                    theme::u32(hovered ? theme::text : theme::textDim), chevron);
        dl->AddText(ImVec2(p.x + 8.0f * s, std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f)),
                    theme::u32(theme::text, hovered ? 1.0f : 0.85f), name.c_str());
        if (clicked) {
            if (folded) myPanelFolded_.erase(std::remove(myPanelFolded_.begin(), myPanelFolded_.end(), e.id), myPanelFolded_.end());
            else myPanelFolded_.push_back(e.id);
        }
        ImGui::Dummy(ImVec2(0, 2.0f * s));
        if (!folded) drawMyPanelSection(e.id);
    };
    auto drawButton = [&](size_t i, const MyPanelEntry& e, float bw) {
        const Action* a = actions_.find(e.id);
        if (!a) return false; // an action this version no longer has
        const char* icon = a->icon;
        if (ui::ActionButton(*this, e.id.c_str(), ImVec2(bw, 0), icon ? ui::Look::IconLabel : ui::Look::Label)) myPanelClicked_ = true;
        rects[i] = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        if (entryMenu(entries[i])) remove = entries[i];
        return true;
    };

    struct RowRect {
        int row;
        float y0, y1;
        bool full;
    };
    std::vector<RowRect> rowRects; // the free grid's rows as drawn, for where a drop lands
    const ImGuiPayload* live = ImGui::GetDragDropPayload();
    const bool dragging = live && live->IsDataType(ui::kMyPanelPayload);
    const bool showGrid = free && (dragging || ui::AltHeld()); // the cells show while an entry is carried (and with Alt, which carries)
    if (!free) {
        for (size_t i = 0; i < entries.size(); ++i) {
            const MyPanelEntry e = myPanelEntry(entries[i]);
            if (e.control) {
                drawControl(i, e);
                prevButton = false;
            } else if (e.section) {
                if (!paletteOfSection(e.id)) continue;
                prevButton = false;
                drawSection(i, e);
            } else {
                const Action* a = actions_.find(e.id);
                if (!a) continue;
                const float spacing = ImGui::GetStyle().ItemSpacing.x;
                const float natural = ImGui::CalcTextSize(((a->icon ? std::string(a->icon) + "  " : std::string()) + trAction(a->id, a->label)).c_str()).x +
                                      2.0f * ImGui::GetStyle().FramePadding.x;
                const float bw = std::min(natural, width);
                if (prevButton && lineRight + spacing + bw <= areaMin.x + width + 0.5f) ImGui::SameLine();
                drawButton(i, e, bw);
                lineRight = ImGui::GetItemRectMax().x;
                prevButton = true;
            }
        }
    } else {
        // Free grid: row by row, a button in its own cell, a section or control across a row of its own; empty cells and rows stay empty.
        std::map<int, std::vector<size_t>> byRow;
        for (size_t i = 0; i < entries.size(); ++i)
            if (const auto c = cells.find(entries[i]); c != cells.end()) byRow[c->second.row].push_back(i);
        const int maxRow = byRow.empty() ? -1 : byRow.rbegin()->first;
        const int lastShown = showGrid ? std::min(maxRow + 1, kMyPanelMaxRow) : maxRow; // (while carrying: one empty row to drop below)
        for (int r = 0; r <= lastShown; ++r) {
            const float y0 = ImGui::GetCursorScreenPos().y;
            bool full = false;
            std::vector<size_t> buttons;
            if (const auto row = byRow.find(r); row != byRow.end())
                for (const size_t i : row->second) {
                    const MyPanelEntry e = myPanelEntry(entries[i]);
                    if (e.control) drawControl(i, e), full = true;
                    else if (e.section) drawSection(i, e), full = true;
                    else buttons.push_back(i);
                    if (full) break;
                }
            if (!full) {
                std::sort(buttons.begin(), buttons.end(), [&](size_t a, size_t b) { return cells[entries[a]].col < cells[entries[b]].col; });
                // More buttons than columns (the panel got narrower): the rest wrap to further lines of the row.
                const int lines = std::max(1, (int(buttons.size()) + cols - 1) / cols);
                for (int line = 0; line < lines; ++line) {
                    const ImVec2 start = ImGui::GetCursorScreenPos();
                    ImGui::Dummy(ImVec2(width, cellH));
                    const ImVec2 after = ImGui::GetCursorScreenPos();
                    if (showGrid) {
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        for (int c = 0; c < cols; ++c) {
                            const float x0 = start.x + float(c) * cellW;
                            dl->AddRect(ImVec2(x0, start.y), ImVec2(x0 + cellW - gapX, start.y + cellH), theme::u32(theme::textDim, 0.28f), 2.0f * s);
                        }
                    }
                    for (size_t k = size_t(line) * size_t(cols); k < buttons.size() && k < size_t(line + 1) * size_t(cols); ++k) {
                        const size_t i = buttons[k];
                        const int col = lines == 1 ? std::clamp(cells[entries[i]].col, 0, cols - 1) : int(k) % cols;
                        ImGui::SetCursorScreenPos(ImVec2(start.x + float(col) * cellW, start.y));
                        drawButton(i, myPanelEntry(entries[i]), cellW - gapX);
                    }
                    ImGui::SetCursorScreenPos(after);
                }
            }
            rowRects.push_back({r, y0, ImGui::GetCursorScreenPos().y - gapY, full});
        }
    }
    if (!remove.empty()) {
        entries.erase(std::remove(entries.begin(), entries.end(), remove), entries.end());
        cells.erase(remove);
        noteLayoutChanged();
    }
    // Words for an empty panel, and a reminder under a full one (not in the popup: it is a menu, only an empty one says what to do).
    if (!popup || entries.empty()) {
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        if (smallFont()) ImGui::PushFont(smallFont());
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", tr(entries.empty() ? "Hold Alt and drag a button, a slider, a checkbox or a section's title from any palette "
                                                       "into this panel. Right-click an entry to remove it."
                                    : free         ? "Alt+drag to add or move: drop on any cell, the gaps stay. Right-click an entry to remove it."
                                                   : "Alt+drag to add or move. Right-click an entry to remove it."));
        ImGui::PopStyleColor();
        if (smallFont()) ImGui::PopFont();
    }
    const ImVec2 end = ImGui::GetCursorScreenPos();
    // (The floating panel sizes itself to this content, so the area must not reach for the window's edge: it would never shrink.)
    const ImRect area(areaMin, ImVec2(areaMin.x + width, std::max(end.y, areaMin.y + (popup && !entries.empty() ? 0.0f : 96.0f * s))));

    // Where an entry dropped at `m` lands, and the mark that shows it: the stack's index (a line between entries), or the free
    // grid's cell (a box; a line above a row when the entry takes a new row there).
    struct Drop {
        int insert = 0;
        MyPanelCell cell;
        ImVec2 a, b;
        ImRect box;
        bool boxed = false;
    };
    auto rowTop = [&](int row) {
        for (const RowRect& rr : rowRects)
            if (rr.row == row) return rr.y0;
        if (rowRects.empty()) return areaMin.y + float(row) * (cellH + gapY);
        return rowRects.back().y1 + gapY + float(row - rowRects.back().row - 1) * (cellH + gapY);
    };
    auto locate = [&](ImVec2 m, const std::string& entry) {
        Drop d;
        d.insert = int(entries.size());
        d.a = ImVec2(area.Min.x, end.y);
        d.b = ImVec2(area.Max.x, end.y);
        if (free) {
            const bool full = myPanelFullRow(entry);
            int row = 0;
            if (!rowRects.empty()) {
                row = -1;
                for (const RowRect& rr : rowRects)
                    if (m.y < rr.y1 + gapY * 0.5f) {
                        row = rr.row;
                        if ((rr.full || full) && m.y > (rr.y0 + rr.y1) * 0.5f) row = rr.row + 1; // (the lower half of a row: below it)
                        break;
                    }
                if (row < 0) { // below the last row: the rows between stay empty (gaps are allowed), a few at most
                    const RowRect& last = rowRects.back();
                    row = std::min(last.row + 1 + int(std::max(0.0f, m.y - last.y1 - gapY) / (cellH + gapY)), last.row + 3);
                }
            }
            row = std::clamp(row, 0, kMyPanelMaxRow);
            d.cell.row = row;
            d.cell.col = full ? 0 : std::clamp(int((m.x - areaMin.x) / cellW), 0, cols - 1);
            bool occupied = false, rowFull = false;
            for (const auto& [other, c] : cells)
                if (other != entry && c.row == row) occupied = true, rowFull = rowFull || myPanelFullRow(other);
            const float y0 = rowTop(row);
            if (full ? occupied : rowFull) { // a row of its own, above this one
                d.a = ImVec2(areaMin.x, y0 - gapY * 0.5f);
                d.b = ImVec2(areaMin.x + width, d.a.y);
            } else if (full) {
                d.boxed = true;
                d.box = ImRect(ImVec2(areaMin.x, y0), ImVec2(areaMin.x + width, y0 + cellH));
            } else {
                d.boxed = true;
                const float x0 = areaMin.x + float(d.cell.col) * cellW;
                d.box = ImRect(ImVec2(x0, y0), ImVec2(x0 + cellW - gapX, y0 + cellH));
            }
            return d;
        }
        for (size_t k = 0; k < entries.size(); ++k) {
            const ImRect& rc = rects[k];
            if (rc.Max.x <= rc.Min.x) continue;
            const bool before = isSection[k] ? m.y < rc.GetCenter().y : (m.y < rc.Min.y || (m.y < rc.Max.y && m.x < rc.GetCenter().x));
            if (!before) continue;
            d.insert = int(k);
            d.a = isSection[k] || m.y < rc.Min.y ? ImVec2(rc.Min.x, rc.Min.y - 2.0f * s) : ImVec2(rc.Min.x - 2.0f * s, rc.Min.y);
            d.b = isSection[k] || m.y < rc.Min.y ? ImVec2(rc.Max.x, rc.Min.y - 2.0f * s) : ImVec2(rc.Min.x - 2.0f * s, rc.Max.y);
            break;
        }
        return d;
    };

    // The drop: an accent line (or the cell) shows where the entry lands.
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    if (payload && payload->IsDataType(ui::kMyPanelPayload) && area.Contains(ImGui::GetIO().MousePos) &&
        ImGui::BeginDragDropTargetCustom(area, ImGui::GetID("##mypanel.drop"))) {
        ui::MyPanelPayload item;
        std::memcpy(&item, payload->Data, std::min(size_t(payload->DataSize), sizeof item));
        item.entry[sizeof item.entry - 1] = 0;
        const Drop d = locate(ImGui::GetIO().MousePos, item.entry);
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        if (d.boxed) {
            fg->AddRectFilled(d.box.Min, d.box.Max, theme::u32(theme::accent, 0.25f), 2.0f * s);
            fg->AddRect(d.box.Min, d.box.Max, theme::u32(theme::accent), 2.0f * s, 0, 2.0f * s);
        } else {
            fg->AddLine(d.a, d.b, theme::u32(theme::accent), 2.0f * s);
        }
        if (ImGui::AcceptDragDropPayload(ui::kMyPanelPayload, ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
            if (myPanelAdd(item.entry, d.insert, free ? &d.cell : nullptr)) status_ = "Added to My Panel";
            myPanelDrag_.accepted = true;
        }
        ImGui::EndDragDropTarget();
    }
    // A drop on this panel in a window of its own that began in the main window: where the pointer was, in this window.
    if (myPanelWindowDrop_.pending && panelHost_ && panelHost_->id == "palette.mypanel") {
        const Drop d = locate(myPanelWindowDrop_.at, myPanelWindowDrop_.entry);
        if (myPanelAdd(myPanelWindowDrop_.entry, d.insert, free ? &d.cell : nullptr)) status_ = "Added to My Panel";
        myPanelWindowDrop_ = {};
    }
    ImGui::Dummy(ImVec2(0, std::max(0.0f, area.Max.y - end.y)));
    drawMyPanelSettings();
    ImGui::PopID();
}

// My Panel's own settings, under what it holds: how it lays out, how wide a button is, how its key opens it. A labeled row of
// choices (the chosen one lit), never a hidden gesture; saved with the layout.
void App::drawMyPanelSettings() {
    const float s = uiScale_;
    ImGui::Dummy(ImVec2(0, 2.0f * s));
    const std::string toggle = std::string(tr(myPanelSettingsOpen_ ? "Hide settings" : "Settings")) + "##mypanel.settings";
    if (ImGui::SmallButton(toggle.c_str())) myPanelSettingsOpen_ = !myPanelSettingsOpen_;
    ui::DelayedTooltip(tr("How My Panel lays out its buttons, how wide they are, and how its key opens it."));
    if (!myPanelSettingsOpen_) return;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    auto choice = [&](const char* title, std::initializer_list<const char*> names, int cur, const char* id, const char* tip) {
        int next = cur;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr(title));
        ui::DelayedTooltip(tr(tip));
        const float w = (ImGui::GetContentRegionAvail().x - gap * float(names.size() - 1)) / float(names.size());
        int k = 0;
        for (const char* name : names) {
            if (k) ImGui::SameLine();
            const bool on = k == cur;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, theme::u32(theme::accent, 0.55f));
            if (ImGui::Button((std::string(tr(name)) + "##mypanel.set." + id + std::to_string(k)).c_str(), ImVec2(w, 0))) next = k;
            if (on) ImGui::PopStyleColor();
            ++k;
        }
        return next;
    };
    const int layout = choice("Layout", {"Stacked", "Free grid"}, layout_.myPanelFree ? 1 : 0, "layout",
                              "Stacked: buttons fill each line, one after the other. Free grid: drop a button on any cell, leave gaps.");
    if ((layout == 1) != layout_.myPanelFree) {
        layout_.myPanelFree = layout == 1;
        if (!layout_.myPanelFree) layout_.myPanel = myPanelGridOrder(layout_.myPanel, layout_.myPanelCells); // (the stack follows the grid)
        noteLayoutChanged();
    }
    if (layout_.myPanelFree) {
        const int size = choice("Button width", {"Narrow", "Medium", "Wide"}, layout_.myPanelCell, "width", "How wide one cell of the grid is.");
        if (size != layout_.myPanelCell) layout_.myPanelCell = size, noteLayoutChanged();
        if (ImGui::Button((std::string(tr("Close gaps")) + "##mypanel.set.gaps").c_str())) {
            myPanelCloseGaps(layout_.myPanelCells);
            noteLayoutChanged();
        }
        ui::DelayedTooltip(tr("Moves the rows up so there is no empty row between them."));
    }
    const int popup = choice("The key opens it as", {"A window", "A popup"}, layout_.myPanelPopup ? 1 : 0, "popup",
                             "A window stays open and can be moved and resized. A popup appears at the cursor like the Quick Menu (Space) and closes "
                             "after a click on a button.");
    if ((popup == 1) != layout_.myPanelPopup) layout_.myPanelPopup = popup == 1, noteLayoutChanged();
}

// A My Panel in a window of its own is another ImGui context: it never sees a drag that began in the main window (the
// press holds the mouse there, so it gets no motion either). The release is the main window's: if the pointer, mouse or
// pen, was over that window then, the entry lands at the end of the panel. Where the pointer was is the last place the main
// window had it while the drag ran (myPanelDrag_.last): by the frames after the release (ImGui drops the payload two
// frames later) the pointer is over another window and the main window's ImGui has it "left" at -FLT_MAX, which is why a
// drop onto the window never landed. The system's own pointer (the desktop's coordinates, where the platform has them) counts too.
bool App::droppedOnMyPanelWindow(ImVec2* local) {
    if (!window_) return false;
    int wx = 0, wy = 0;
    SDL_GetWindowPosition(window_, &wx, &wy);
    float desktopX = 0.0f, desktopY = 0.0f;
    SDL_GetGlobalMouseState(&desktopX, &desktopY);
    const ImVec2 m = myPanelDrag_.last;
    for (const PanelWindow& p : panelWindows_) {
        if (p.id != "palette.mypanel" || !p.window || !p.shown) continue;
        int px = 0, py = 0, pw = 0, ph = 0;
        SDL_GetWindowPosition(p.window, &px, &py);
        SDL_GetWindowSize(p.window, &pw, &ph);
        if (!pointerOverPanelWindow(m.x, m.y, wx, wy, desktopX, desktopY, px, py, pw, ph)) continue;
        if (local) { // where in that window (its own ImGui's coordinates): from the main window's last place, else the system pointer
            const bool known = m.x > -1.0e8f && m.y > -1.0e8f;
            *local = known ? ImVec2(float(wx) + m.x - float(px), float(wy) + m.y - float(py)) : ImVec2(desktopX - float(px), desktopY - float(py));
            local->x = std::clamp(local->x, 0.0f, float(pw));
            local->y = std::clamp(local->y, 0.0f, float(ph));
        }
        return true;
    }
    return false;
}

// The end of a drag: an entry dragged out of My Panel and dropped anywhere but on a My Panel is removed (like a shelf
// item). Called once a frame after every window, with the shelves' own finishShelfDrag.
void App::finishMyPanelDrag() {
    // A long press (or a right-click) menu pick (ui::TouchPin): lands where an Alt-drop at the end of the shelf or panel would.
    std::string pinned;
    int target = ui::HostMyPanel;
    if (ui::TakeTouchPin(pinned, target)) {
        if (target == ui::HostMyPanel) {
            if (myPanelAdd(pinned, int(layout_.myPanel.size()))) status_ = "Added to My Panel";
        } else if (const std::string item = shelfItemForEntry(pinned); !item.empty()) {
            auto& list = target == ui::ShelfTop     ? layout_.topShelf
                         : target == ui::ShelfLeft  ? layout_.leftShelf
                         : target == ui::ShelfRight ? layout_.rightShelf
                                                    : layout_.bottomShelf;
            list.push_back(item);
            status_ = "Added to the shelf";
            noteLayoutChanged();
        }
    }
    if (myPanelWindowDrop_.pending && ImGui::GetTime() - myPanelWindowDrop_.since > 3.0) { // its window never drew (minimised): at the end
        if (myPanelAdd(myPanelWindowDrop_.entry, int(layout_.myPanel.size()))) status_ = "Added to My Panel";
        myPanelWindowDrop_ = {};
    }
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    if (payload && payload->IsDataType(ui::kMyPanelPayload)) {
        ui::MyPanelPayload item;
        std::memcpy(&item, payload->Data, std::min(size_t(payload->DataSize), sizeof item));
        item.entry[sizeof item.entry - 1] = 0;
        if (!myPanelDrag_.active) {
            myPanelDrag_.accepted = false; // a new drag
            myPanelDrag_.last = ImVec2(-1.0e9f, -1.0e9f);
        }
        if (const ImVec2 at = ImGui::GetIO().MousePos; at.x > -1.0e8f) myPanelDrag_.last = at;
        redrawIn(0.03); // (the frames that finish the drag must come even when nothing else moves: ImGui drops the payload two frames after the release)
        myPanelDrag_.active = true;
        myPanelDrag_.fromPanel = item.fromPanel;
        myPanelDrag_.entry = item.entry;
        return;
    }
    if (!myPanelDrag_.active) return;
    if (!myPanelDrag_.accepted && !myPanelDrag_.fromPanel) {
        ImVec2 at;
        if (droppedOnMyPanelWindow(&at)) { // the window's own frame takes it, where the pointer was (drawPalette_MyPanel)
            myPanelWindowDrop_ = {true, at, myPanelDrag_.entry, ImGui::GetTime()};
            panelsDirty_ = true;
            redrawIn(0.0);
        }
    }
    if (!myPanelDrag_.accepted && myPanelDrag_.fromPanel) {
        auto& list = layout_.myPanel;
        if (const auto it = std::find(list.begin(), list.end(), myPanelDrag_.entry); it != list.end()) {
            list.erase(it);
            status_ = "Removed from My Panel";
            noteLayoutChanged();
        }
    }
    myPanelDrag_ = {};
}

// The floating My Panel on its key: a window at the cursor that is resized like any (its size is kept with the layout; with none
// kept it is as tall as what it holds), closed by the key, Esc or its close button; or, set to a popup, a card at the cursor like
// the Space menu that closes after a click on a button.
void App::drawMyPanelFloating() {
    if (!myPanelFloating_) {
        myPanelPopup_.active = false;
        return;
    }
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const bool popup = myPanelPopup_.active;
    const float cellW = std::floor(myPanelCellWidth(layout_.myPanelCell) * s);
    int usedCols = 4;
    for (const auto& [entry, c] : layout_.myPanelCells)
        if (contains(layout_.myPanel, entry)) usedCols = std::max(usedCols, c.col + 1);
    const float padX = popup ? 8.0f * s : ImGui::GetStyle().WindowPadding.x;
    // The width it takes by itself: a palette's, or the free grid's columns.
    const float w = layout_.myPanelFree ? std::min(vp->Size.x - 16.0f * s, float(usedCols) * cellW + 2.0f * padX + ImGui::GetStyle().ScrollbarSize)
                                        : 300.0f * s;
    const float hMax = std::min(460.0f * s, vp->Size.y * 0.7f);
    float lastH = hMax;
    if (const ImGuiWindow* last = ImGui::FindWindowByName("###mypanel.floating")) lastH = std::min(last->Size.y, hMax);
    const bool kept = !popup && layout_.myPanelW > 0.0f && layout_.myPanelH > 0.0f;
    if (myPanelPlace_) { // just opened: the pointer is over its title bar, so the first thing under it is the first entry
        const float ww = kept ? layout_.myPanelW * s : w, hh = kept ? layout_.myPanelH * s : lastH;
        const ImVec2 at = popup ? myPanelPopup_.at : ImVec2(mouseX_, mouseY_);
        ImGui::SetNextWindowPos(ImVec2(std::clamp(at.x - ww * 0.5f, vp->Pos.x, vp->Pos.x + std::max(0.0f, vp->Size.x - ww)),
                                       std::clamp(at.y - 14.0f * s, vp->Pos.y, vp->Pos.y + std::max(0.0f, vp->Size.y - hh))),
                                ImGuiCond_Always);
        if (kept) ImGui::SetNextWindowSize(ImVec2(ww, hh), ImGuiCond_Always);
        else myPanelFitFrames_ = 3;
        if (!popup) ImGui::SetNextWindowFocus();
        myPanelPlace_ = false;
    }
    // Nothing kept: it fits what it holds, again when that changes, until the member sizes it.
    const size_t key = layout_.myPanel.size() * 31u + (layout_.myPanelFree ? 7u : 0u) + size_t(layout_.myPanelCell) * 101u + layout_.myPanelCells.size() * 13u;
    if (!kept && !popup && key != myPanelFitKey_) myPanelFitKey_ = key, myPanelFitFrames_ = 3;
    const bool fitting = popup || (!kept && myPanelFitFrames_ > 0);
    if (fitting) ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.0f), ImVec2(w, hMax));
    else ImGui::SetNextWindowSizeConstraints(ImVec2(160.0f * s, 80.0f * s), ImVec2(std::max(160.0f * s, vp->Size.x), std::max(80.0f * s, vp->Size.y)));
    bool open = true, close = false;
    const std::string name = std::string(tr("My Panel")) + "###mypanel.floating";
    bool begun;
    if (popup) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::u32(theme::panelBg));
        begun = ImGui::Begin(name.c_str(), nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing);
    } else {
        begun = ImGui::Begin(name.c_str(), &open, ImGuiWindowFlags_NoCollapse | (fitting ? ImGuiWindowFlags_AlwaysAutoResize : 0));
    }
    if (begun) {
        Demo::pushScope("My Panel");
        myPanelDrawPopup_ = popup;
        myPanelClicked_ = false;
        drawPalette_MyPanel();
        myPanelDrawPopup_ = false;
        Demo::popScope();
        if (popup) {
            // As the Space menu: a click outside, Esc, a button pressed, or (the key let go while the pointer was on it) the pointer
            // leaving, closes it. A menu of its own (right-click > Remove) is not "outside".
            const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            const bool menuOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
            if (clicked && !hovered && !menuOpen && ImGui::GetFrameCount() > myPanelPopup_.openedFrame + 1) close = true;
            if (myPanelPopup_.untilLeave && !hovered && !ImGui::IsAnyItemActive() && !menuOpen) close = true;
            if (myPanelClicked_) close = true;
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
        } else {
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() &&
                ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                open = false;
            // The size: fitted (a few frames), then the member's own. Kept with the layout once they let go of the edge.
            const ImVec2 size = ImGui::GetWindowSize();
            if (fitting) {
                myPanelFitContentH_ = ImGui::GetCurrentWindow()->ContentSize.y;
                if (--myPanelFitFrames_ <= 0) myPanelFitSize_ = size;
            } else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                const bool differs = kept ? std::abs(size.x / s - layout_.myPanelW) > 1.0f || std::abs(size.y / s - layout_.myPanelH) > 1.0f
                                          : std::abs(size.x - myPanelFitSize_.x) > 1.5f || std::abs(size.y - myPanelFitSize_.y) > 1.5f;
                if (differs && myPanelFitSize_.x > 0.0f) {
                    layout_.myPanelW = std::round(size.x / s);
                    layout_.myPanelH = std::round(size.y / s);
                    noteLayoutChanged();
                } else if (!kept) {
                    // Not sized by the member: it is as tall as what it holds, so a section folded or unfolded in it, a control that
                    // turned up or went, fits it again (the window did not follow: an empty band, or a scrollbar over a short section).
                    const float contentH = ImGui::GetCurrentWindow()->ContentSize.y;
                    if (myPanelFitContentH_ >= 0.0f && std::abs(contentH - myPanelFitContentH_) > 1.0f) myPanelFitFrames_ = 3;
                    myPanelFitContentH_ = contentH;
                }
            }
        }
    }
    ImGui::End();
    if (popup) {
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
    if (!open || close) myPanelFloating_ = false;
}

// A held My Panel key let go (popup mode): as the Space menu, a hold closes it, a tap leaves it open, and a hold let go with the
// pointer on it keeps it until the pointer leaves.
void App::myPanelKeyUp(SDL_Keycode key) {
    if (!myPanelFloating_ || !myPanelPopup_.active || !myPanelPopup_.keyHeld || key != myPanelPopup_.key) return;
    myPanelPopup_.keyHeld = false;
    const bool tap = ImGui::GetTime() - myPanelPopup_.openedAt < 0.25;
    const ImGuiWindow* w = ImGui::FindWindowByName("###mypanel.floating");
    const bool over = w && ImGui::IsMouseHoveringRect(w->Pos, ImVec2(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y), false);
    if (!tap && !over) myPanelFloating_ = false;
    myPanelPopup_.untilLeave = !tap && over;
}

void App::registerMyPanelActions() {
    Action a;
    a.id = "ui.my_panel";
    a.label = "My Panel";
    a.icon = ICON_LC_STAR;
    a.palette = "Edit > My Panel";
    a.shortcut = "F4";
    a.description = "Your own panel, floating at the cursor: the buttons, controls and sections you dragged into it (hold Alt and "
                    "drag from any palette). Press the key again, or Esc, to close it. It is also a palette (Edit > My Panel) for "
                    "a tray, and can be moved to a window of its own.";
    a.run = [this] {
        if (layout_.myPanelPopup) { // a popup at the cursor: held, it closes when the key is let go; tapped, it waits for a click
            if (myPanelFloating_ && myPanelPopup_.active && !myPanelPopup_.keyHeld) { // tapped open, tapped again: close
                myPanelFloating_ = false;
                return;
            }
            myPanelFloating_ = myPanelPlace_ = myPanelPopup_.active = true;
            myPanelPopup_.at = ImVec2(mouseX_, mouseY_);
            myPanelPopup_.openedAt = ImGui::GetTime();
            myPanelPopup_.key = keyDown_;
            myPanelPopup_.keyHeld = keyDown_ != SDLK_UNKNOWN;
            myPanelPopup_.untilLeave = false;
            myPanelPopup_.openedFrame = ImGui::GetFrameCount();
            return;
        }
        // In a window of its own (the second monitor): the key brings that window up, as Edit > My Panel does.
        if (const PanelWindow* p = findPanel("palette.mypanel"); p && p->window) {
            SDL_RaiseWindow(p->window);
            return;
        }
        myPanelPopup_.active = false;
        myPanelFloating_ = !myPanelFloating_;
        myPanelPlace_ = myPanelFloating_;
    };
    a.checked = [this] { return myPanelFloating_; };
    actions_.add(std::move(a));
}

} // namespace sf
