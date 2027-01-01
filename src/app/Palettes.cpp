// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The palettes of the palette bar (docs/ui-design.md §3.2), listed
// alphabetically. Each body is one function, drawn the same way
// in a drop-down and in a tray. the classic Tool palette holds the Part,
// Layers, Geometry, Remesh, Masking, Face groups, Visibility, Export and
// Display sub-palettes.
#include "app/App.h"
#include "app/StoreBilling.h"
#include "render/CameraViews.h"
#include "app/NativeDialog.h"

#include "app/Config.h"
#include "app/Demo.h"
#include "app/Palettes.h"
#include "app/Python.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "core/LitSphere.h"
#include "core/ManagedPolicy.h"
#include "core/PartArray.h"
#include "core/StarterMeshes.h"
#include "core/Units.h"

#include <IconsLucide.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <utility>

namespace sf {

const PaletteDef* palettes(int& count) {
    // Sorted by name; a new palette lands in alphabetical order by being added in its place here.
    static const PaletteDef kPalettes[] = {
        {"alpha", "Alpha", ICON_LC_CIRCLE_DASHED, nullptr, &App::drawPalette_Alpha},
        {"brush", "Brush", ICON_LC_BRUSH, nullptr, &App::drawPalette_Brush},
        {"color", "Color", ICON_LC_PALETTE, "Vertex Paint & Materials", &App::drawPalette_Color},
        {"draw", "Draw", ICON_LC_PENCIL, nullptr, &App::drawPalette_Draw},
        {"edit", "Edit", ICON_LC_UNDO_2, nullptr, &App::drawPalette_Edit},
        {"file", "File", ICON_LC_FILE, nullptr, &App::drawPalette_File},
        {"generate", "Generate", ICON_LC_WAND_SPARKLES, nullptr, &App::drawPalette_Generate},
        {"help", "Help", ICON_LC_CIRCLE_HELP, nullptr, &App::drawPalette_Help},
        {"material", "Material", ICON_LC_SUN, "Vertex Paint & Materials", &App::drawPalette_Material},
        {"mypanel", "My Panel", ICON_LC_STAR, nullptr, &App::drawPalette_MyPanel},
        {"preferences", "Preferences", ICON_LC_SETTINGS, nullptr, &App::drawPalette_Preferences},
        {"render", "Render", ICON_LC_EYE, nullptr, &App::drawPalette_Render},
        {"script", "Script", ICON_LC_SQUARE_TERMINAL, nullptr, &App::drawPalette_Script},
        {"splats", "Splats", ICON_LC_SPARKLE, "Gaussian Splats", &App::drawPalette_Splats},
        {"stroke", "Stroke", ICON_LC_SPLINE, nullptr, &App::drawPalette_Stroke},
        {"tool", "Tool", ICON_LC_BOXES, nullptr, &App::drawPalette_Tool},
        {"transform", "Transform", ICON_LC_MOVE_3D, nullptr, &App::drawPalette_Transform},
    };
    count = int(std::size(kPalettes));
    return kPalettes;
}

const PaletteDef* findPalette(std::string_view id) {
    int count = 0;
    const PaletteDef* list = palettes(count);
    for (int i = 0; i < count; ++i)
        if (id == list[i].id) return &list[i];
    return nullptr;
}

const TaskMenuDef* taskMenus(int& count) {
    // Every palette in exactly one menu (tests/ui/looks.sfui opens every section). View is how the model shows, Render how it
    // is shaded (Lit Sphere materials, PBR) and the Gaussian splats.
    static const TaskMenuDef kMenus[] = {
        {"file", "File", {"file", "script", nullptr}, {nullptr, nullptr}},
        {"edit", "Edit", {"edit", "mypanel", "preferences", nullptr}, {nullptr, nullptr, nullptr}},
        {"sculpt", "Sculpt", {"brush", "draw", "stroke", "alpha", "transform", nullptr}, {nullptr, "Draw & Tablet", nullptr, nullptr, "Symmetry & Gizmo"}},
        {"paint", "Paint", {"color", nullptr}, {"Vertex Paint & Color"}},
        {"mesh", "Mesh", {"tool", "generate", nullptr}, {"Parts & Geometry", "Generate 3D"}},
        {"view", "View", {"render", nullptr}, {"Display"}},
        {"render", "Render", {"material", "splats", nullptr}, {"Materials", "Gaussian Splats"}},
        {"help", "Help", {"help", nullptr}, {nullptr}},
    };
    count = int(std::size(kMenus));
    return kMenus;
}

int taskMenuOf(std::string_view paletteId) {
    int count = 0;
    const TaskMenuDef* menus = taskMenus(count);
    for (int i = 0; i < count; ++i)
        for (int k = 0; k < 6 && menus[i].sections[k]; ++k)
            if (paletteId == menus[i].sections[k]) return i;
    return -1;
}

const char* paletteTitle(const PaletteDef& p) {
    return std::string_view(p.id) == "generate" && !ai::aiEnabled() ? "From Image" : p.name;
}

const char* taskSectionTitle(const TaskMenuDef& menu, int k) {
    if (std::string_view(menu.sections[k]) == "generate" && !ai::aiEnabled()) return "From Image";
    if (menu.titles[k]) return menu.titles[k];
    const PaletteDef* p = findPalette(menu.sections[k]);
    return p ? p->name : menu.sections[k];
}

const char* taskSectionIcon(const TaskMenuDef& menu, int k) {
    if (std::string_view(menu.sections[k]) == "generate" && !ai::aiEnabled()) return ICON_LC_IMAGE;
    const PaletteDef* p = findPalette(menu.sections[k]);
    return p ? p->icon : "";
}

namespace {

// The hairline under each sub-palette header: opaque, a clear step above panelBg so the closed list reads as rows.
// Should become a theme token (Theme.h).
ImU32 sectionRule() { return theme::classicGreys() ? IM_COL32(54, 54, 60, 255) : theme::u32(theme::sectionRule); }
constexpr float kSectionHeaderH = 22.0f; // sub-palette header height, unscaled
constexpr float kSectionInset = 8.0f;    // header titles and section content start this far in, unscaled
// Check marks in the palettes: the text colour, so a column of options doesn't read as a row of accents.
ImVec4 checkMark() { return theme::classicGreys() ? theme::rgb(0xd8d8d8) : theme::text; }

// Phosphor's rules: a run of box-drawing lines from x0 to x1 on the text's centre line, in the current font.
void asciiRule(ImDrawList* dl, float x0, float x1, float y, ImU32 col) {
    ImFont* f = ImGui::GetFont();
    const float cw = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, "\xe2\x94\x80").x;
    if (cw <= 0.0f || x1 - x0 < cw) return;
    std::string run;
    for (float x = x0; x + cw <= x1; x += cw) run += "\xe2\x94\x80";
    dl->AddText(ImVec2(std::floor(x0), std::floor(y)), col, run.c_str());
}

// A row of equal-width action buttons filling the line.
void actionRow(App& app, std::initializer_list<const char*> ids) {
    std::vector<const char*> present;
    for (const char* id : ids)
        if (app.actions().find(id)) present.push_back(id);
    if (present.empty()) return;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float w = (ImGui::GetContentRegionAvail().x - spacing * float(present.size() - 1)) / float(present.size());
    for (size_t i = 0; i < present.size(); ++i) {
        if (i) ImGui::SameLine();
        const Action* a = app.actions().find(present[i]);
        ui::ActionButton(app, present[i], ImVec2(w, 0), a && a->icon ? ui::Look::IconLabel : ui::Look::Label);
    }
}

void segmented(App& app, std::initializer_list<const char*> ids, float width = -1.0f) {
    ui::Segmented(app, ids, width);
}

// A menu-style row for an action: label, shortcut on the right, check mark for toggles.
void menuAction(App& app, const char* id, const char* text = nullptr) { // text: another label than the action's
    const Action* a = app.actions().find(id);
    if (!a) return;
    const std::string shortcut = ui::TouchShortcutsHidden(app.uiScale()) ? std::string() : chordDisplay(app.actions().shortcutText(id));
    const bool enabled = !a->enabled || a->enabled();
    const bool checked = a->checked && a->checked();
    const std::string label = std::string(text ? tr(text) : trAction(a->id, a->label)) + "##" + a->id; // no icons: they'd misalign with the plain project items
    const ui::TouchRows rows(ui::TouchRows::Pitch(app.uiScale())); // (fingers: a 48 dp row)
    if (ImGui::MenuItem(label.c_str(), shortcut.empty() ? nullptr : shortcut.c_str(), checked, enabled) && a->run) {
        app.actions().touch(a->id);
        app.runInteractive(a->run);
    }
    ui::HelpAction(app, id);
}

// Helper text under a palette's controls: small and dim, so it doesn't compete with them.
void hint(const App& app, const char* text) {
    if (app.smallFont()) ImGui::PushFont(app.smallFont());
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", tr(text));
    ImGui::PopStyleColor();
    if (app.smallFont()) ImGui::PopFont();
}

// A row of option toggles drawn like the top shelf's (Rgb, Front, Dynamic, Pressure > ...): dark chips with a readable
// label, raised with an accent underline when on (ui::ActionButton).
void drawOptionRow(App& app, std::initializer_list<const char*> ids) {
    ImGui::PushStyleColor(ImGuiCol_Button, theme::toggleOff);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::toggleOffHover);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::textOff);
    actionRow(app, ids);
    ImGui::PopStyleColor(3);
}

// App::drawMyPanelSection runs a palette body with its items skipped and lets one section through: that section's
// Section object (constructed right after subpalette() says yes) ends the pass.
bool g_captureNext = false;

// A header click that closes sections above it (one open at a time) shrinks the tray under the clicked header, which would
// jump up by the closed height while the pixel scroll stays: the next frame scrolls by the difference to keep it under the cursor.
struct HeaderAnchor {
    ImGuiID window = 0;
    std::string id;
    float y = 0.0f;
} g_headerAnchor;

} // namespace

namespace tray {

// While a scope is drawn for one entry (App::drawMyPanelScope), the rest of the palette body runs with items skipped; drawing
// that is not an item (an icon put straight on the draw list) would still land at the stuck cursor, inside the cropped control
// (11-24: three stray icons over a shelf's Backface culling). So skipping also means an empty clip rect: nothing of it shows.
namespace {
bool g_scopeClip = false;
}
void scopeSkip(bool skip) {
    ImGui::GetCurrentWindow()->SkipItems = skip;
    if (skip && !g_scopeClip) {
        ImGui::PushClipRect(ImVec2(-1.0f, -1.0f), ImVec2(-1.0f, -1.0f), false);
        g_scopeClip = true;
    } else if (!skip && g_scopeClip) {
        ImGui::PopClipRect();
        g_scopeClip = false;
    }
}
void scopeSkipEnd() {
    if (g_scopeClip) ImGui::PopClipRect();
    g_scopeClip = false;
}

Section::Section() {
    ImGui::Indent(kSectionInset * ImGui::GetFontSize() / 15.0f);
    capture_ = std::exchange(g_captureNext, false);
}

Section::~Section() {
    const float s = ImGui::GetFontSize() / 15.0f;
    ImGui::Unindent(kSectionInset * s);
    ImGui::Dummy(ImVec2(0, 4.0f * s));
    ui::PinSection(""); // controls after it belong to the palette (My Panel entries, Ui.h)
    if (capture_) scopeSkip(true); // the rest of the palette body is not wanted
}

Style::Style() { ImGui::PushStyleColor(ImGuiCol_CheckMark, checkMark()); }

Style::~Style() { ImGui::PopStyleColor(); }

void GroupLabel(const App& app, const char* text) {
    const float s = ImGui::GetFontSize() / 15.0f;
    ImGui::Dummy(ImVec2(0, 2.0f * s));
    if (theme::look.headers == theme::LookStyle::Headers::Ascii) { // "-- Extract -----------" in box-drawing lines
        if (app.smallFont()) ImGui::PushFont(app.smallFont());
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetTextLineHeight();
        ImGui::Dummy(ImVec2(w, h + 2.0f * s));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 rule = theme::u32(theme::textDim, 0.6f);
        const std::string label = std::string(" ") + tr(text) + " ";
        asciiRule(dl, p.x, p.x + 2.0f * ImGui::CalcTextSize("-").x, p.y, rule);
        const float lx = p.x + 2.0f * ImGui::CalcTextSize("-").x;
        dl->AddText(ImVec2(lx, p.y), theme::u32(theme::textDim), label.c_str());
        asciiRule(dl, lx + ImGui::CalcTextSize(label.c_str()).x, p.x + w, p.y, rule);
        ImGui::LogText("%s", tr(text));
        if (app.smallFont()) ImGui::PopFont();
        return;
    }
    if (app.smallFont()) ImGui::PushFont(app.smallFont());
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::ColorConvertU32ToFloat4(sectionRule()));
    ImGui::PushStyleVar(ImGuiStyleVar_SeparatorTextPadding, ImVec2(0.0f, 2.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_SeparatorTextAlign, ImVec2(0.0f, 0.5f));
    ImGui::SeparatorText(tr(text));
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    if (app.smallFont()) ImGui::PopFont();
}

bool SliderInt(const char* id, int* v, int lo, int hi, const char* format, ImGuiSliderFlags flags) {
    // The same widget as the float sliders: the value as a float shown with no decimals, rounded back.
    std::string fmt = format ? format : "%d";
    if (const size_t at = fmt.find("%d"); at != std::string::npos) fmt.replace(at, 2, "%.0f");
    float f = float(*v);
    if (!ui::SliderInside(id, &f, float(lo), float(hi), fmt.c_str(), flags)) return false;
    const int next = std::clamp(int(std::lround(f)), lo, hi);
    if (next == *v) return false;
    *v = next;
    return true;
}

} // namespace tray

// The right panel's foot in the 2027 layout (owner 12-20, pins): one row, "All tools - N more", that turns into a search box. The search finds a
// section by its name or by the name of a control in it (the action catalogue's own words, plus every control a tray has drawn); each result row
// shows the section, the control that matched (dim) and a star: filled = on this Bench's list. A click on a row brings the section up (for now,
// unpinned); the star pins or unpins it. Same 22 px as a section header: the panel is no taller than its old "More sections" row.
void App::drawAllTools2027() {
    const float s = uiScale_;
    const float h = (touchLayout() ? 44.0f : kSectionHeaderH) * s; // (rows and the star: a finger's size on touch)
    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = ImGui::GetFont();
    const int more = benchHidden_;
    char count[64];
    std::snprintf(count, sizeof count, tr("%d more"), more);
    ImGui::PushID("alltools2027");
    auto lower = [](std::string t) {
        for (char& c : t) c = char(std::tolower(static_cast<unsigned char>(c)));
        return t;
    };
    if (!allToolsOpen_) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("##alltools", ImVec2(w, h));
        const bool hovered = ImGui::IsItemHovered();
        if (hovered) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(theme::headerHover, 0.6f), theme::rounding(2.0f * s));
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f * s), ImVec2(p.x + w, p.y + h - 0.5f * s), sectionRule(), 1.0f * s);
        const float ty = std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f);
        const char* label = tr("All tools");
        dl->AddText(ImVec2(p.x + kSectionInset * s, ty), theme::u32(theme::text, hovered ? 1.0f : 0.78f), label);
        ImGui::LogText("%s", label); // (drawn by hand: UI tests read the log as the screen's text)
        if (more > 0)
            dl->AddText(ImVec2(p.x + kSectionInset * s + ImGui::CalcTextSize(label).x + 8.0f * s, ty), theme::u32(theme::textDim), count);
        const char* glyph = ICON_LC_SEARCH;
        const ImVec2 gs = font->CalcTextSizeA(ImGui::GetFontSize() * 0.8f, FLT_MAX, 0.0f, glyph);
        dl->AddText(font, ImGui::GetFontSize() * 0.8f, ImVec2(std::floor(p.x + w - h * 0.5f - gs.x * 0.5f), std::floor(p.y + (h - gs.y) * 0.5f)),
                    theme::u32(hovered ? theme::text : theme::textDim), glyph);
        ui::HelpText("All tools", nullptr,
                     "Every Tool section, by name or by the name of a control in it. The star pins one to this Bench; right-click any section "
                     "to pin, hide or move it.",
                     "Benches");
        if (clicked) {
            allToolsOpen_ = true;
            toolSearchFocus_ = true;
            starredHere_.clear();
        }
        ImGui::PopID();
        return;
    }
    // Open: the row is the search field (Esc clears the text; Esc again, or the x, closes it).
    const bool had = !toolSearch_.empty();
    std::string hint = std::string(tr("Search tools"));
    if (more > 0) hint += std::string("  \xC2\xB7  ") + count;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(kSectionInset * s - 2.0f * s, std::max(0.0f, (h - ImGui::GetFontSize()) * 0.5f)));
    ImGui::SetNextItemWidth(std::max(40.0f * s, w - h));
    static std::string scrolledFor = "\1"; // (the field goes to the top of the panel on open and on a new search: its results show under it)
    static int scrollFrames = 0;
    if (toolSearchFocus_) {
        ImGui::SetKeyboardFocusHere();
        toolSearchFocus_ = false;
        scrolledFor = "\1";
    }
    if (scrolledFor != toolSearch_) {
        scrolledFor = toolSearch_;
        scrollFrames = 2; // (the second frame knows the new list's height)
    }
    if (scrollFrames > 0) {
        --scrollFrames;
        ImGui::SetScrollHereY(0.0f);
        redrawIn(0.0);
    }
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s", toolSearch_.c_str());
    ImGui::InputTextWithHint("##toolsearch", hint.c_str(), buf, sizeof buf, ImGuiInputTextFlags_EscapeClearsAll);
    toolSearch_ = buf;
    ImGui::PopStyleVar();
    // Esc: in the field ImGui clears the text (and stays), an empty field lets go; out of it (a star was clicked) the same two steps.
    bool closeIt = false;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsItemActive()) {
        if (had && !ImGui::IsItemDeactivated()) toolSearch_.clear();
        else closeIt = true;
    }
    ui::HelpText("Search tools", nullptr, "Type a section's name or a control's name. Esc clears the search, Esc again closes it.", "Benches");
    ImGui::SameLine(0.0f, 0.0f);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##closesearch", ImVec2(h, h))) closeIt = true;
        const bool hovered = ImGui::IsItemHovered();
        const char* glyph = ICON_LC_X;
        const ImVec2 gs = font->CalcTextSizeA(ImGui::GetFontSize() * 0.8f, FLT_MAX, 0.0f, glyph);
        dl->AddText(font, ImGui::GetFontSize() * 0.8f, ImVec2(std::floor(p.x + h * 0.5f - gs.x * 0.5f), std::floor(p.y + (h - gs.y) * 0.5f)),
                    theme::u32(hovered ? theme::textBright : theme::textDim), glyph);
        ui::HelpText("Close search", nullptr, "Back to the pinned sections. Esc does the same.", "Benches");
    }
    if (closeIt) {
        allToolsOpen_ = false;
        toolSearch_.clear();
        starredHere_.clear();
        ImGui::PopID();
        return;
    }
    // The control-name hits for this text (rebuilt when the text changes): section id -> the first control that matched.
    const std::string q = lower(toolSearch_);
    static std::string hitsFor;
    static std::map<std::string, std::string> hits;
    if (hitsFor != q) {
        hitsFor = q;
        hits.clear();
        if (!q.empty()) {
            for (const auto& [id, labels] : toolLabels_)
                for (const std::string& l : labels)
                    if (!hits.count(id) && lower(tr(l.c_str())).find(q) != std::string::npos) hits[id] = tr(l.c_str());
            for (const Action& a : actions_.all()) {
                if (a.palette.rfind("Tool > ", 0) != 0) continue;
                std::string title = a.palette.substr(7);
                if (const size_t gt = title.find(" > "); gt != std::string::npos) title.resize(gt);
                for (const auto& [id, t] : toolSecTable_) {
                    if (t != title || hits.count(id)) continue;
                    const std::string shown = trAction(a.id, a.label);
                    if (lower(shown).find(q) != std::string::npos) hits[id] = shown;
                }
            }
        }
    }
    struct Row {
        int rank;
        const std::string* id;
        const std::string* title;
        std::string hit;
    };
    std::vector<Row> rows;
    for (const auto& [id, title] : toolSecTable_) {
        // (no text: the sections that are not on this Bench, and the ones starred since the list opened, so no row moves away)
        if (q.empty() && benchSectionPinned(id) && !std::any_of(starredHere_.begin(), starredHere_.end(), [&](const auto& s) { return s.first == id; })) continue;
        int rank = 0;
        std::string hitName;
        if (!q.empty()) {
            const std::string names[] = {lower(tr(title.c_str())), lower(title)};
            rank = 3;
            for (const std::string& n : names)
                rank = std::min(rank, n == q ? 0 : n.rfind(q, 0) == 0 ? 1 : n.find(q) != std::string::npos ? 2 : 3);
            if (rank == 3) {
                const auto it = hits.find(id);
                if (it == hits.end()) continue;
                hitName = it->second;
            }
        }
        rows.push_back({rank, &id, &title, std::move(hitName)});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.rank < b.rank; });
    toolRows_.clear();
    for (const Row& row : rows) toolRows_.push_back(*row.id);
    const int shown = int(rows.size());
    for (const auto& [rank, idp, titlep, hitName] : rows) {
        const std::string id = *idp, title = *titlep; // (a star changes the Bench's list, not the section table)
        const bool pinned = benchSectionPinned(id);
        const char* tt = tr(title.c_str());
        ImGui::PushID(id.c_str());
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("##row", ImVec2(std::max(1.0f, w - h), h));
        const bool rowHover = ImGui::IsItemHovered();
        ImGui::SameLine(0.0f, 0.0f);
        const bool star = ImGui::InvisibleButton(("##star." + id).c_str(), ImVec2(h, h)); // (named: UI tests press one row's star)
        const bool starHover = ImGui::IsItemHovered();
        ui::HelpText(pinned ? "Unpin" : "Pin to this Bench", nullptr,
                     pinned ? "Leave this section out of this Bench's panel (it stays here, in the menus and in F3)."
                            : "Put this section on this Bench's panel.",
                     "Benches");
        if (rowHover || starHover) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(theme::headerHover, 0.6f), theme::rounding(2.0f * s));
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f * s), ImVec2(p.x + w, p.y + h - 0.5f * s), sectionRule(), 1.0f * s);
        const float ty = std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f);
        dl->AddText(ImVec2(p.x + kSectionInset * s, ty), theme::u32(theme::text, rowHover ? 1.0f : 0.85f), tt);
        ImGui::LogText("%s", tt);
        if (!hitName.empty()) {
            const float x = p.x + kSectionInset * s + ImGui::CalcTextSize(tt).x + 8.0f * s;
            const std::string t = "\xC2\xB7  " + hitName;
            if (x + ImGui::CalcTextSize(t.c_str()).x < p.x + w - h) dl->AddText(ImVec2(x, ty), theme::u32(theme::textDim), t.c_str());
        }
        if (pinned) { // a filled star in the accent: on this Bench's panel, at a glance (the icon font has no filled one)
            const float r = ImGui::GetFontSize() * 0.46f;
            const ImVec2 c(p.x + w - h * 0.5f, p.y + h * 0.5f);
            ImVec2 pts[10];
            for (int k = 0; k < 10; ++k) {
                const float a = -1.5707963f + float(k) * 0.62831853f, len = k % 2 ? r * 0.46f : r;
                pts[k] = ImVec2(c.x + std::cos(a) * len, c.y + std::sin(a) * len);
            }
            const ImU32 fill = theme::u32(theme::accent);
            for (int k = 0; k < 10; ++k) dl->AddTriangleFilled(c, pts[k], pts[(k + 1) % 10], fill);
            dl->AddPolyline(pts, 10, fill, ImDrawFlags_Closed, 1.0f * s);
        } else {
            const ImVec2 gs = font->CalcTextSizeA(ImGui::GetFontSize() * 0.85f, FLT_MAX, 0.0f, ICON_LC_STAR);
            dl->AddText(font, ImGui::GetFontSize() * 0.85f, ImVec2(std::floor(p.x + w - h * 0.5f - gs.x * 0.5f), std::floor(p.y + (h - gs.y) * 0.5f)),
                        theme::u32(theme::textDim, starHover ? 0.9f : 0.5f), ICON_LC_STAR);
        }
        if (star) {
            // The headers above keep what they had until the list closes: the clicked row stays under the pointer, a second click undoes it.
            if (!std::any_of(starredHere_.begin(), starredHere_.end(), [&](const auto& s) { return s.first == id; })) starredHere_.emplace_back(id, pinned);
            if (pinned) hideBenchSection(id);
            else pinBenchSection(id);
        } else if (clicked) { // bring it up: shown for now when it is not pinned, opened, scrolled to and flashed
            std::erase_if(starredHere_, [&](const auto& s) { return s.first == id; });
            if (!pinned && std::find(tempShown_.begin(), tempShown_.end(), id) == tempShown_.end()) tempShown_.push_back(id);
            showMeSection_ = title;
            redrawIn(0.0);
        }
        ImGui::PopID();
    }
    if (shown == 0) {
        ImGui::AlignTextToFramePadding();
        ImGui::Indent(kSectionInset * s);
        ImGui::TextDisabled("%s", tr(q.empty() ? "Every tool is on this Bench" : "No tools match"));
        ImGui::Unindent(kSectionInset * s);
    }
    ImGui::Dummy(ImVec2(0, ImGui::GetWindowHeight() * 0.6f)); // (room for the field to reach the top with its results under it)
    ImGui::PopID();
}

void App::partsGroup2027(const char* id, const char* englishTitle, const std::function<void()>& body, const char* needs) {
    if (!calm2027()) { // Classic and the full preview: the body as it always was, with its own label
        body();
        return;
    }
    sectionHint_ = needs ? needs : "";
    const bool open = subpalette(id, englishTitle);
    sectionHint_.clear();
    if (!open) return;
    tray::Section section;
    body();
}

bool App::subpalette(const char* id, const char* englishTitle) {
    std::string hint; // dimmed-never-hidden: why this one can't do anything yet (partsGroup2027)
    hint.swap(sectionHint_);
    ui::PinSection(""); // (set below while the section is open; its Section object clears it)
    if (!myPanelSection_.empty()) { // My Panel draws this section's body and nothing else of the palette
        if (myPanelPaletteLevel_) return false; // ... or only the palette's own controls, outside every section
        const bool mine = myPanelSection_ == id;
        if (mine) {
            auto& title = myPanelTitles_[id];
            if (title != englishTitle) title = englishTitle;
        }
        const bool draw = mine && !myPanelProbe_;
        tray::scopeSkip(!draw);
        g_captureNext = draw;
        if (draw) ui::PinSection(id);
        return draw;
    }
    if (benchSectionHidden(id)) return false; // the active Bench leaves it out of its trays (the menus and F3 have it)
    const char* title = tr(englishTitle); // the interface language (I18n.h); the id keeps the item's identity
    auto& open = layout_.openSubpalettes;
    bool isOpen = pinAuditOpenAll_ || std::find(open.begin(), open.end(), id) != open.end();
    if (!showMeSection_.empty() && englishTitle && showMeSection_ == englishTitle) { // Search help's Show me: open, scroll to, flash
        if (!isOpen) {
            if (uiPrefs_.oneSubpalette) {
                const std::string prefix = std::string(id).substr(0, std::string(id).find('.') + 1);
                open.erase(std::remove_if(open.begin(), open.end(), [&](const std::string& o) { return o.rfind(prefix, 0) == 0; }), open.end());
            }
            open.push_back(id);
            isOpen = true;
        }
        flashSubpalette_ = id;
        flashSubpaletteStart_ = ImGui::GetTime();
        revealSection_ = id;
        showMeSection_.clear();
    }
    const float s = uiScale_;
    const float h = kSectionHeaderH * s;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    if (revealSection_ == id) { // an action asked for this section (Menu size: Preferences > Interface): scrolled to its header, once
        ImGui::SetScrollHereY(0.0f);
        revealSection_.clear();
    }
    if (g_headerAnchor.window == ImGui::GetCurrentWindow()->ID && g_headerAnchor.id == id) { // the frame after the click
        const float shift = p.y - g_headerAnchor.y;
        if (std::fabs(shift) > 0.5f) ImGui::SetScrollY(ImGui::GetScrollY() + shift); // (clamped to [0, ScrollMax] next frame)
        g_headerAnchor = {};
    }
    bool clicked = ImGui::InvisibleButton((std::string(title) + "##" + id).c_str(), ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ui::MyPanelDragSource(id, true, title);
    ui::TouchPin(std::string("section:") + id, title);
    if (clicked && ui::MyPanelDragged()) clicked = false; // the end of an Alt-drag into My Panel, not a click
    // 2027 pins: a Tool section's header carries a grip in its left margin (on hover): drag it to reorder this Bench's list.
    const bool pins = calm2027() && drawingTray_ && std::string_view(id).rfind("tool.", 0) == 0;
    bool gripHot = false;
    if (pins) {
        headerRects_.push_back({id, {p.y, p.y + h}});
        gripX0_ = p.x;
        gripX1_ = p.x + w;
        gripHot = hovered && ImGui::GetIO().MousePos.x < p.x + kSectionInset * s;
        if (gripHot && ImGui::IsMouseClicked(0) && gripId_.empty()) gripId_ = id;
        if (!gripId_.empty()) clicked = false; // (a grip press, drag or drop is never a click on the header)
    }
    // A quiet section header in the palette header's grammar: title at the left, chevron at the right. No fill until
    // hovered or open, a hairline under it. The title lines up with the section's content (tray::Section). The accent
    // is kept for the current tool (docs/ui-design.md §10), so an open section shows by its fill and text only.
    ImDrawList* dl = ImGui::GetWindowDrawList();
    using Headers = theme::LookStyle::Headers;
    const Headers headers = theme::look.headers;
    if (headers == Headers::Ascii) { // "[+] Geometry" / "[-] Geometry", no fill but the hover
        if (hovered) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(theme::headerHover, 0.6f));
        const float ty = std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f);
        dl->AddText(ImVec2(p.x + 2.0f * s, ty), theme::u32(isOpen ? theme::accent : theme::textDim), isOpen ? "[-]" : "[+]");
        dl->AddText(ImVec2(p.x + 2.0f * s + ImGui::CalcTextSize("[-] ").x, ty), theme::u32(isOpen || hovered ? theme::textBright : theme::text),
                    title);
        ImGui::LogText("%s", title);
        ui::HelpText(title, nullptr,
                     "Click to open or close. Opening one closes the others (Shift+click keeps them open; Preferences > "
                     "Interface).",
                     "Tool");
    } else {
    if (isOpen || hovered)
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(hovered ? theme::headerHover : theme::header, isOpen ? 0.9f : 0.6f),
                          theme::rounding(2.0f * s));
    if (headers == Headers::Grid) { // a dimension line: the hairline in the accent with ticks at both ends
        const float y = std::floor(p.y + h - 1.0f) + 0.5f;
        const ImU32 c = theme::u32(theme::accent, isOpen ? 0.55f : 0.3f);
        dl->AddLine(ImVec2(p.x, y), ImVec2(p.x + w, y), c, 1.0f);
        dl->AddLine(ImVec2(p.x + 0.5f, y - 4.0f * s), ImVec2(p.x + 0.5f, y + 0.5f), c, 1.0f);
        dl->AddLine(ImVec2(p.x + w - 0.5f, y - 4.0f * s), ImVec2(p.x + w - 0.5f, y + 0.5f), c, 1.0f);
    } else {
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f * s), ImVec2(p.x + w, p.y + h - 0.5f * s), sectionRule(), 1.0f * s);
    }
    if (isOpen && headers == Headers::Bar) dl->AddRectFilled(p, ImVec2(p.x + 2.0f * s, p.y + h), theme::u32(theme::accent));
    ImFont* font = ImGui::GetFont();
    const float chevronSize = ImGui::GetFontSize() * 0.8f;
    const char* chevron = isOpen ? ICON_LC_CHEVRON_DOWN : ICON_LC_CHEVRON_RIGHT;
    const ImVec2 cs = font->CalcTextSizeA(chevronSize, FLT_MAX, 0.0f, chevron);
    dl->AddText(font, chevronSize, ImVec2(std::floor(p.x + w - h * 0.5f - cs.x * 0.5f), std::floor(p.y + (h - cs.y) * 0.5f)),
                theme::u32(isOpen || hovered ? theme::text : theme::textDim, isOpen ? 0.9f : 1.0f), chevron);
    const float ty = std::floor(p.y + (h - ImGui::GetFontSize()) * 0.5f);
    dl->AddText(ImVec2(p.x + kSectionInset * s, ty), theme::u32(theme::text, (isOpen || hovered ? 1.0f : 0.78f) * (hint.empty() ? 1.0f : 0.55f)), title);
    ImGui::LogText("%s", title);
    if (!hint.empty()) { // the reason, in the header's right half (cut to what fits; the section still opens)
        const float hs = ImGui::GetFontSize() * 0.85f;
        const float room = w - kSectionInset * s - font->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0.0f, title).x - h - 10.0f * s;
        std::string t = hint, shown = hint;
        while (!t.empty() && font->CalcTextSizeA(hs, FLT_MAX, 0.0f, shown.c_str()).x > room) {
            do t.pop_back();
            while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80);
            shown = t + "...";
        }
        t = shown;
        ImGui::LogText("%s", hint.c_str());
        const ImVec2 hsz = font->CalcTextSizeA(hs, FLT_MAX, 0.0f, t.c_str());
        if (hsz.x <= room)
            dl->AddText(font, hs, ImVec2(std::floor(p.x + w - h - 4.0f * s - hsz.x), std::floor(p.y + (h - hsz.y) * 0.5f)), theme::u32(theme::textDim, 0.9f),
                        t.c_str());
    }
    ui::HelpText(title, nullptr,
                 "Click to open or close. Opening one closes the others (Shift+click keeps them open; Preferences > "
                 "Interface).",
                 "Tool");
    }
    if (pins && (hovered || gripId_ == id)) { // the grip: two columns of three dots in the left margin, quiet until pointed at
        const ImU32 gc = theme::u32(gripHot || gripId_ == id ? theme::textBright : theme::textDim, 0.85f);
        for (int c = 0; c < 2; ++c)
            for (int r = 0; r < 3; ++r)
                dl->AddCircleFilled(ImVec2(p.x + (2.0f + 3.0f * float(c)) * s, p.y + h * 0.5f + (float(r) - 1.0f) * 3.5f * s), 0.8f * s, gc, 6);
    }
    if (flashSubpalette_ == id) { // the quick tour's "Show me" (QuickTour.cpp): scrolled into view and flashed
        const double t = ImGui::GetTime() - flashSubpaletteStart_;
        if (t < 0.1) ImGui::SetScrollHereY(0.1f);
        if (t < 1.5)
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(theme::accent, float(0.5 * (1.0 - t / 1.5))),
                              theme::rounding(2.0f * s));
        else
            flashSubpalette_.clear();
    }
    if (clicked) {
        if (isOpen) {
            open.erase(std::remove(open.begin(), open.end(), id), open.end());
        } else {
            if (uiPrefs_.oneSubpalette && !(SDL_GetModState() & SDL_KMOD_SHIFT)) {
                // Close the siblings: sub-palettes that share this one's palette prefix ("tool.").
                const std::string prefix = std::string(id).substr(0, std::string(id).find('.') + 1);
                if (std::any_of(open.begin(), open.end(), [&](const std::string& o) { return o.rfind(prefix, 0) == 0; }))
                    g_headerAnchor = {ImGui::GetCurrentWindow()->ID, id, p.y};
                open.erase(std::remove_if(open.begin(), open.end(), [&](const std::string& o) { return o.rfind(prefix, 0) == 0; }),
                           open.end());
            }
            open.push_back(id);
        }
        isOpen = !isOpen;
    }
    if (isOpen) ImGui::Dummy(ImVec2(0, 2.0f * s));
    if (isOpen) ui::PinSection(id);
    return isOpen;
}

// ---------------------------------------------------------------------------

void App::drawPalette_Alpha() { drawAlphaSection(); }

void App::drawPalette_Brush() {
    const tray::Style style; // quiet check marks
    if (frontFacesOnly_) { // (on: Smooth and every brush skip the inner side of a thin Part; easy to forget it is on)
        ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.51f, 1.0f), "%s", tr("Front faces only is ON"));
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", tr("Brushes skip surfaces that face away from you: the hidden inside of a thin or Extract-made "
                                        "Part, and its far side. Smooth cannot reach spikes there. Untick Front faces only below to "
                                        "reach them."));
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Turn off##front_faces_off"))) frontFacesOnly_ = false;
    }
    // Your brushes first (PanelBrushLibrary.cpp: tags, and the right-click menu to share, rename or delete),
    // then every brush as thumbnails (Pickers.cpp, the same grid as the B picker).
    actionRow(*this, {"ui.brush_lab", "ui.brush_gallery"});
    actionRow(*this, {"brush.paste"});
    actionRow(*this, {"brush.save_settings"}); // this brush's own settings (#78); one per row so the labels fit
    actionRow(*this, {"brush.reset_settings"});
    drawBrushSetRow(); // named bottom shelves with their keys (PanelBrushSets.cpp, #143)
    drawCustomBrushes();
    drawPenPressureSwitches("brush_pen"); // this brush's own (#122)
    ImGui::Checkbox(tr("Front faces only"), &frontFacesOnly_);
    ui::HelpAction(*this, "draw.front_faces");
    ImGui::SameLine();
    // The key the active style inverts with (chet9999, 12-21: the Blender keys on, the tooltips named the Classic ones): Ctrl in Blender's and Maya's.
    const bool ctrlInverts = this->ctrlInverts();
    ImGui::Checkbox((std::string(tr(ctrlInverts ? "Invert (Ctrl)" : "Invert (Alt)")) + "##draw.invert").c_str(), &invertToggle_);
    ui::HelpText("Invert", ctrlInverts ? "Ctrl" : "Alt",
                 ctrlInverts ? "Brushes subtract instead of add. Holding Ctrl flips it for one stroke."
                             : "Brushes subtract instead of add. Holding Alt flips it for one stroke.",
                 "Brush");
    ui::Checkbox("Connected only##draw.connected_only", &uiPrefs_.connectedOnly);
    ui::HelpAction(*this, "draw.connected_only");
    ImGui::SameLine();
    ui::Checkbox("View falloff##draw.view_falloff", &uiPrefs_.viewFalloff);
    ui::HelpAction(*this, "draw.view_falloff");
    const bool facingRow = newerMenuRows() || uiPrefs_.contactFacing; // (a row after 0.13.0: Classic keeps its old rows unless asked)
    const bool visibleRow = newerMenuRows() || uiPrefs_.visibleOnly;  // (a row after 0.15.0, the same)
    float facingEdge = 0.0f; // where Contact facing's box and label end on screen
    if (facingRow) {
        ui::Checkbox("Contact facing##draw.contact_facing", &uiPrefs_.contactFacing);
        facingEdge = ImGui::GetItemRectMax().x;
        ui::HelpAction(*this, "draw.contact_facing");
    }
    if (visibleRow) { // (beside Contact facing when the tray is wide enough, else on its own line: the tray keeps its length)
        const char* label = tr("Visible surface only");
        const ImGuiStyle& st = ImGui::GetStyle();
        const float need = ImGui::CalcTextSize(label).x + ImGui::GetFrameHeight() + st.ItemInnerSpacing.x + st.ItemSpacing.x;
        const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        if (facingRow && facingEdge + need <= right) ImGui::SameLine();
        ui::Checkbox("Visible surface only##draw.visible_surface", &uiPrefs_.visibleOnly);
        ui::HelpAction(*this, "draw.visible_surface");
    }
    if (newerMenuRows() || uiPrefs_.surfaceDistance) { // (a row after 0.15.7: Classic keeps its old rows unless asked)
        ui::Checkbox("Surface distance##draw.surface_distance", &uiPrefs_.surfaceDistance);
        ui::HelpAction(*this, "draw.surface_distance");
    }
    if (facingRow && uiPrefs_.contactFacing) ui::SliderInside("##facing_angle", &uiPrefs_.facingAngle, 30.0f, 180.0f, "Facing angle %.0f");
    if (newerMenuRows() || uiPrefs_.blendParts) { // (a row after 0.15.1: Classic keeps its old rows unless asked)
        ui::Checkbox("Blend across Parts##draw.blend_parts", &uiPrefs_.blendParts);
        ui::HelpAction(*this, "draw.blend_parts");
    }
    if (!activeRecipe() && brushAccumulates(brush_)) { // (the brushes that pile up under overlap: not the grabs, Smooth, Layer...)
        ui::Checkbox("Accumulate##draw.accumulate", &accumulate_);
        ui::HelpAction(*this, "draw.accumulate");
    }
    ImGui::Checkbox(tr("Smooth keeps volume##smooth_keep_volume"), &smoothKeepVolume_);
    ui::HelpText("Smooth keeps volume", nullptr,
                 "The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth "
                 "that also flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to "
                 "switch to the other smooth for the rest of the stroke.",
                 "Brush");
    ImGui::Checkbox(tr("Smooth face group borders only##smooth_group_borders"), &smoothGroupBorders_);
    ui::HelpText("Smooth face group borders only", nullptr,
                 "The Smooth brush (and Shift) straightens the borders between face groups and leaves everything "
                 "else alone: a jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. "
                 "Corners where three groups meet stay where they are.",
                 "Brush");
    if (BrushRecipe* recipe = doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size())
                                  ? &doc_.brushes[size_t(doc_.activeBrush)]
                                  : nullptr) {
        if (subpalette("brush.recipe", (std::string(tr("Edit recipe:")) + " " + recipe->name).c_str())) {
            tray::Section section;
            drawRecipeEditor(*recipe);
            if (!pendingRename_.empty()) {
                runCommand("brush_rename", {{"to", pendingRename_}});
                pendingRename_.clear();
            }
        }
    }
    if (subpalette("brush.auto_masking", "Auto-masking")) {
        tray::Section section;
        drawAutoMaskSection(); // PanelAutoMask.cpp
    }
    if (subpalette("brush.cloth_options", "Cloth")) {
        tray::Section section;
        drawClothSection(); // PanelCloth.cpp
    }
    if (subpalette("brush.kelvinlet", "Kelvinlet & Capture")) {
        tray::Section section;
        drawKelvinletSection(); // PanelKelvinlet.cpp
    }
    if (subpalette("brush.vdm", "Vector Displacement")) {
        tray::Section section;
        drawVdmSection(); // PanelVdm.cpp
    }
    drawBrushGrid(*this, GridMode::Palette);
}

void App::drawPalette_Draw() {
    const tray::Style style; // quiet check marks
    ImGui::SetNextItemWidth(-1);
    drawSizeSlider("##drawsize", "Draw",
                   "Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px; "
                   "Ctrl+Shift+right-drag scrubs it finely. Right-click: Show brush size in mm.");
    ui::ActionButton(*this, "brush.world_size", ImVec2(-1, 0));
    ImGui::SetNextItemWidth(-1);
    drawZIntensitySlider("##strength");
    if (!paintMode_) { // (in Paint mode the Intensity above is the Colour intensity, #164)
        ImGui::SetNextItemWidth(-1);
        float rgb = rgbIntensity_ * 100.0f;
        ui::DefaultNextOf(rgbIntensity_, 100.0f); // (right-click: Reset to default, ValueReset.h)
        if (ui::SliderInside("##rgbintensity", &rgb, 1.0f, 100.0f, "Colour intensity %.0f")) rgbIntensity_ = rgb / 100.0f;
        ui::HelpTextKey(*this, "Colour intensity", "ui.rgb_popup", "How strongly painting colours the surface (1-100); Ctrl+click to type.", "Draw");
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##paintblend", (std::string(tr("Blend")) + ": " + brushBlendLabel(paintBlend_)).c_str())) {
        for (int m = 0; m < kBrushBlendCount; ++m)
            if (ImGui::Selectable(brushBlendLabel(uint8_t(m)), paintBlend_ == m) && paintBlend_ != m)
                runCommand("brush_paint_blend", {{"mode", std::string(brushBlendId(uint8_t(m)))}});
        ImGui::EndCombo();
    }
    ui::HelpText("Blend", nullptr,
                 "How painted colour mixes with the colour already there, with the paint layers' maths (Multiply, Screen, "
                 "Overlay, ...); Erase paints back to white. Each brush keeps its own.",
                 "Draw");
    ImGui::SetNextItemWidth(-1);
    float focal = focalShift_ * 100.0f;
    ui::DefaultNextOf(focalShift_, 100.0f);
    if (ui::SliderInside("##focalshift", &focal, -100.0f, 100.0f, "Falloff %.0f")) focalShift_ = focal / 100.0f;
    ui::HelpTextKey(*this, "Falloff", "ui.focal_popup",
                 "The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows "
                 "where the brush works at half strength.",
                 "Draw");
    // The same looks as the top shelf: Sculpt | Paint is a mode (the accent), Raise | Lower a choice (raised grey),
    // the rest options (dark chips, an underline when on). Sliders stay neutral, so the accent marks one thing.
    ImGui::Dummy(ImVec2(0, 2.0f * uiScale_));
    segmented(*this, {"draw.sculpt", "draw.paint"});
    segmented(*this, {"draw.raise", "draw.lower"});
    drawOptionRow(*this, {"draw.rgb", "draw.front_faces"});
    tray::GroupLabel(*this, "Dynamic topology");
    drawOptionRow(*this, {"draw.dynamic"});
    ImGui::SetNextItemWidth(-1);
    drawDetailSlider("##dyntopo_detail_palette");
    if (ui::Checkbox("Constant detail", &uiPrefs_.dyntopoConstantDetail))
        doc_.sculptor.dyntopo.constantDetail = uiPrefs_.dyntopoConstantDetail;
    ui::HelpText("Constant detail", nullptr,
                 "Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one "
                 "size for the whole mesh, set by Detail. A preference (saved automatically).",
                 "Draw > Dynamic topology");
    {
        float remesh = doc_.sculptor.dyntopo.smoothRemesh * 100.0f;
        ImGui::SetNextItemWidth(-1);
        const char* shown = remesh <= 0.5f ? "Smooth remesh: none (smooth only)" : "Smooth remesh %.0f";
        if (ui::SliderInside("##dyntopo_smooth_remesh", &remesh, 0.0f, 100.0f, shown)) {
            doc_.sculptor.dyntopo.smoothRemesh = std::clamp(remesh / 100.0f, 0.0f, 1.0f);
            uiPrefs_.dyntopoSmoothRemesh = doc_.sculptor.dyntopo.smoothRemesh;
        }
        ui::HelpText("Smooth remesh", nullptr,
                     "How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also "
                     "simplifies, merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only "
                     "smooths and the triangles stay as they are. A preference (saved automatically).",
                     "Draw > Dynamic topology");
        const float third = (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
        const struct {
            const char* label;
            float value;
        } presets[] = {{"Smooth only##sr0", 0.0f}, {"Light##sr50", 0.5f}, {"Simplify##sr100", 1.0f}};
        for (int k = 0; k < 3; ++k) {
            if (k) ImGui::SameLine();
            if (ImGui::Button(presets[k].label, ImVec2(k == 2 ? -1.0f : third, 0))) {
                doc_.sculptor.dyntopo.smoothRemesh = presets[k].value;
                uiPrefs_.dyntopoSmoothRemesh = presets[k].value;
            }
        }
    }
    if (doc_.sculptor.dyntopo.enabled && !dyntopoBlocker(doc_.mesh).empty() && doc_.mesh.multires) {
        hint(*this, "This Part has subdivision levels, so strokes don't remesh it. Freeze Levels keeps the level shown "
             "as one plain mesh (Ctrl+Z brings the levels back).");
        actionRow(*this, {"draw.dynamic_freeze"});
    }
    // Lens (#26): the perspective view's focal length in mm on a 36 x 24 mm frame (vertical field of view); saved
    // with the project as the camera's fov_y.
    tray::GroupLabel(*this, "Camera");
    {
        drawLensControls();
        // The corner gizmo (CornerGizmo.cpp): the X / Y / Z axes (the Classic layout's default), the orientation
        // widget (the SculptForge layout's), or hidden. The View Figure sits under either.
        hint(*this, "Corner gizmo");
        segmented(*this, {"view.corner_axes", "view.corner_widget", "view.corner_off"});
        hint(*this, "Position");
        segmented(*this, {"view.corner_top_left", "view.corner_top_right"});
        bool figure = uiPrefs_.showViewFigure && (!calm2027() || (uiPrefs_.preview2027Hidden & 8)); // ticked only while it is shown
        if (ui::Checkbox("View Figure##draw.view_figure", &figure)) setShowViewFigure(figure);
        ui::HelpText("View Figure", nullptr,
                     "Show a small shaded head in the corner of the canvas that turns with the view. Click it to look "
                     "from the nearest side (front, back, left, right, top or bottom).",
                     "Draw > Camera");
        // What the figure is: the head, a built-in anvil, a model of yours, or a built-in skull (the active Part or an .obj file, kept small).
        segmented(*this, {"view.figure_head", "view.figure_planar", "view.figure_skull", "view.figure_anvil", "view.figure_model"});
        ui::ActionButton(*this, "view.figure_from_part", ImVec2(-1, 0));
        ui::ActionButton(*this, "view.figure_from_file", ImVec2(-1, 0));
        hint(*this, "Gizmo size");
        segmented(*this, {"view.gizmo_small", "view.gizmo_medium", "view.gizmo_large"});
        hint(*this, "Transform gizmo"); // the handles' size, lines, opacity and fade (Gizmo.cpp)
        drawGizmoLook("_cam");
        ui::Checkbox("Screencast keys##draw.screencast_keys", &uiPrefs_.screencastKeys);
        ui::HelpText("Screencast keys", nullptr,
                     "For talks and tutorials: show the keys, mouse buttons and pen buttons you press in a small stack at the "
                     "bottom right of the canvas, each fading a moment after you let go. Off by default. Nothing you type "
                     "into a text field is ever shown.",
                     "Draw > Camera");
    }
    // Tablet: the same Pressure > Strength / Size toggles as the top shelf (not checkboxes), and the pen state as
    // a hint line.
    tray::GroupLabel(*this, "Tablet");
    drawOptionRow(*this, {"draw.pressure_strength", "draw.pressure_size"});
    if (penSeen_) {
        char pen[48];
        std::snprintf(pen, sizeof pen, "Pen pressure: %.2f", uiPrefs_.tablet.curve.apply(penTracker_.raw()));
        hint(*this, pen);
    } else {
        hint(*this, "No pen detected");
    }
}

void App::drawPalette_Edit() {
    const ui::TouchRows rows(ui::kTouchRowPitch * uiScale_); // (fingers: every row a 48 dp target)
    const std::string undoText = doc_.undo.canUndo() ? std::string(tr("Undo")) + " " + doc_.undo.undoLabel() : std::string(tr("Undo"));
    const std::string redoText = doc_.canRedo() ? std::string(tr("Redo")) + " " + doc_.redoLabel() : std::string(tr("Redo"));
    const bool keys = !ui::TouchShortcutsHidden(uiScale_);
    ImGui::BeginDisabled(!undoAvailable());
    if (ImGui::MenuItem((undoText + "##edit.undo").c_str(), keys ? "Ctrl+Z" : nullptr)) runCommand("undo");
    ImGui::EndDisabled();
    ui::HelpAction(*this, "edit.undo");
    ImGui::BeginDisabled(!redoAvailable());
    if (ImGui::MenuItem((redoText + "##edit.redo").c_str(), keys ? "Ctrl+Shift+Z" : nullptr)) runCommand("redo");
    ImGui::EndDisabled();
    ui::HelpAction(*this, "edit.redo");
    menuAction(*this, "brush.paste");
    // The Classic layout has Preferences as its own palette; Edit is where people look first (#144).
    if (!sculptForgeLayout()) {
        ImGui::Separator();
        const std::string shortcut = actions().shortcutText("ui.palette.preferences");
        const std::string label = std::string(tr("Preferences")) + "...##edit.preferences";
        const Action* a = actions().find("ui.palette.preferences");
        if (ImGui::MenuItem(label.c_str(), shortcut.empty() ? nullptr : shortcut.c_str()) && a && a->run) {
            actions().touch(a->id);
            a->run();
        }
        ui::HelpAction(*this, "ui.palette.preferences");
        // My Panel is on the bar only once it holds something or sits in a tray; Edit is where it is found.
        const std::string myLabel = std::string(tr("My Panel")) + "...##edit.mypanel";
        const std::string myKey = actions().shortcutText("ui.my_panel");
        if (ImGui::MenuItem(myLabel.c_str(), myKey.empty() ? nullptr : myKey.c_str())) {
            dropdown_ = "mypanel";
            openDropdown_ = true;
        }
        ui::HelpAction(*this, "ui.my_panel");
    }
    // A tablet: the interface size one tap away (the same slider as Preferences > Interface > UI scale), for a screen
    // where the automatic size is not the one wanted (a Discord report 12-03: no way found to make it smaller).
    if (touchSizeControls()) {
        ImGui::Separator();
        const std::string sizeLabel = std::string(tr("Interface size")) + "...##edit.ui_size";
        if (ImGui::MenuItem(sizeLabel.c_str())) openPreferencesSection("preferences.interface");
        ImGui::SetItemTooltip("%s", tr("The size of text and buttons, the same as Preferences > Interface > UI scale."));
    }
}

const App::SizeBounds& App::sizeBounds() {
    if (doc_.sculptor.strokeActive() || solverBusy()) return sizeBounds_; // (holds still during a stroke)
    uint64_t key = doc_.undo.baseRevision() * 0x9E3779B97F4A7C15ull ^ (uint64_t(doc_.activePart) << 40) ^
                   uint64_t(doc_.mesh.vertexCount()) ^ (uint64_t(doc_.parts.size()) << 56);
    for (size_t i = 0; i < doc_.parts.size(); ++i)
        if (!doc_.parts[i].visible) key ^= 0xC2B2AE3D27D4EB4Full * (i + 1);
    if (key == sizeBounds_.key) return sizeBounds_;
    sizeBounds_.key = key, sizeBounds_.part = doc_.mesh.bounds();
    ++sizeWalks_;
    return sizeBounds_;
}

// The visible Parts' box, worked out when the export line asks for it.
const AABB& App::visibleSizeBounds() {
    sizeBounds();
    // (while a stroke runs or is still worked through its thread writes the points: the old box until then, as the Part's)
    if (sizeBounds_.visibleKey == sizeBounds_.key || doc_.sculptor.strokeActive() || solverBusy()) return sizeBounds_.visible;
    sizeBounds_.visibleKey = sizeBounds_.key;
    // The only Part, shown where it stands and without array copies, is the whole scene: the same box, not walked again.
    if (doc_.partCount() == 1 && doc_.parts[0].visible && !doc_.parts[0].moved() && partArrayCopies(doc_, 0).empty()) sizeBounds_.visible = sizeBounds_.part;
    else sizeBounds_.visible = doc_.visibleBounds(), ++sizeWalks_;
    return sizeBounds_.visible;
}

// File > Import / Export (#148): the size the exports write, in the Units preference, and the unit STL, OBJ and PLY
// numbers are written in (the unit-less file the scene was opened from, else each format's convention).
void App::drawExportSizeLine() {
    const AABB b = uiPrefs_.exportActivePartOnly ? sizeBounds().part : visibleSizeBounds();
    if (!b.valid()) return;
    ImGui::TextDisabled("%s", (std::string(tr("Export size")) + ": " + formatSize(b.extent(), lengthUnit())).c_str());
    const LengthUnit* stl = unitForScale(doc_.unitlessExportScale("stl"));
    const LengthUnit* obj = unitForScale(doc_.unitlessExportScale("obj"));
    const std::string from = doc_.unitlessFormat.empty() ? std::string()
                                                         : " (as the " + doc_.unitlessFormat + " it was opened from)";
    const std::string help = "The visible Parts' width x height x depth. Every export keeps this size: STL writes " +
                             std::string(stl ? stl->id : "custom units") + ", OBJ and PLY write " +
                             std::string(obj ? obj->id : "custom units") + from +
                             ", glTF and USD metres, FBX centimetres. Units: Preferences > Interface.";
    ui::HelpText("Export size", nullptr, help.c_str(), "File");
}

// The Export button's list (Tool panel): the export formats of File > Import / Export, one click each (every one asks where to save).
void App::drawExportFormats() {
    if (exportFormatsRequested_) {
        exportFormatsRequested_ = false;
        ImGui::OpenPopup("##exportformats");
    }
    if (!ImGui::BeginPopup("##exportformats")) return;
    for (const char* id : {"file.export_obj", "file.export_stl", "file.export_glb", "file.export_lods", "file.export_usd",
                           "file.export_fbx_plain", "file.export_fbx"})
        menuAction(*this, id);
    ImGui::EndPopup();
}

// File > Import / Export > Active Part only (GH #184): OBJ, STL, glTF, LOD chain, USD, FBX and the Unreal export write the
// active Part alone, shown or not; off (the default): every visible Part, as always. Saved with the preferences.
// A row after 0.14: Classic keeps its File menu as it was unless asked (Show newer menu rows); once on, it stays reachable.
void App::drawExportActiveOnly(bool fingerRow) {
    if (!newerMenuRows() && !uiPrefs_.exportActivePartOnly) return;
    bool& on = uiPrefs_.exportActivePartOnly;
    if (fingerRow) { // a row as high as its neighbours, the box at its end: a tap a little low opened Export OBJ's save dialog
        const ui::TouchRows rows(ui::TouchRows::Pitch(uiScale_));
        if (ImGui::Selectable(tr("Active Part only"), false, ImGuiSelectableFlags_NoAutoClosePopups)) on = !on;
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        const float box = ImGui::GetFontSize() * 1.1f, x = hi.x - box - ImGui::GetFontSize() * 0.2f, y = std::round((lo.y + hi.y - box) * 0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRect(ImVec2(x, y), ImVec2(x + box, y + box), ImGui::GetColorU32(ImGuiCol_TextDisabled), 3.0f * uiScale_, 0, std::max(1.0f, uiScale_));
        if (on) ImGui::RenderCheckMark(dl, ImVec2(x + box * 0.2f, y + box * 0.2f), ImGui::GetColorU32(ImGuiCol_CheckMark), box * 0.6f);
    } else {
        ui::Checkbox(tr("Active Part only"), &on);
    }
    ui::HelpText("Active Part only", nullptr,
                 "Exports write only the active Part (even if it is hidden), not every visible Part.",
                 "File");
    ui::PinControl("Active Part only");
}

// A phone or an iPad (owner 12-13, the File menu on a Pixel): no Blender, Maya, 3ds Max, ArtCraft or Unreal on the same device to swap
// files with through a folder, no USD file another app rewrites, no renderer to start, no phone to link (it is the phone), and no Quit
// (the system closes apps there). Those rows are left out; every export and the project items stay.
#if defined(__ANDROID__) || defined(SF_IOS)
constexpr bool kDesktopExchange = false;
#else
constexpr bool kDesktopExchange = true;
#endif

// A tablet, 600 points or more on its short side (an 8-inch one too; an iPad's narrow split view is a phone) (owner 12-31, iPad 12.9: "the file menu needs to be more compact"): rows a true 48 dp apart, and Import and Export each
// folded behind one row, so the whole menu is on screen at once. Every row of the long list is in one of the two. Phones and the mouse: the long list.
void App::drawPalette_File() {
    const bool tablet = ui::TouchLayout() && shortSidePoints() >= 600.0f && myPanelSection_.empty(); // (My Panel looks for a pinned control here: a folded list would hide it)
    const ui::TouchPitch pitch(tablet ? ui::kTouchRowPitch * unitsPerPoint() : 0.0f);
    menuAction(*this, "file.new_sphere");
    menuAction(*this, "file.new_plane");
    if (const ui::TouchRows rows(ui::TouchRows::Pitch(uiScale_)); ImGui::BeginMenu(tr("New from Starter Mesh"))) {
        menuAction(*this, "head.new"); // the Parametric Head first: shaped with sliders (PanelParamHead.cpp)
        for (const StarterMesh& m : starterMeshes()) {
            if (ImGui::MenuItem((std::string(m.name) + "##starter." + m.id).c_str())) {
                const std::string id = m.id;
                confirmDiscard([this, id] { runCommand("new_starter_mesh", {{"name", id}}); });
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", m.description);
        }
        ImGui::Separator();
        menuAction(*this, "file.new_starter");
        ImGui::EndMenu();
    }
    ImGui::Separator();
    menuAction(*this, "file.open");
    drawFileMenuProjectItems(); // Open Recent, Save, Save As, autosave
    const auto watchUsd = [this] {
        if (kDesktopExchange && (newerMenuRows() || usdWatch_.active())) // File > Watch USD file (PanelUsdWatch.cpp); Classic: with the newer rows, or while one is watched
            menuAction(*this, usdWatch_.active() ? "file.stop_watch_usd" : "file.watch_usd");
    };
    const auto exports = [this] {
        for (const char* id : {"file.export_obj", "file.export_stl", "file.export_glb", "file.export_lods", "file.export_usd",
                               "file.export_fbx_plain", "file.export_fbx"})
            menuAction(*this, id);
        if (kDesktopExchange) menuAction(*this, "file.export_turntable"); // an MP4 or a GIF through ffmpeg: desktop only (PanelTurntable.cpp)
        if (kDesktopExchange) menuAction(*this, "file.send_unreal");
        menuAction(*this, "file.save_splats");
        if (kDesktopExchange && policy::renderBridgeAllowed() && (newerMenuRows() || renderBridgeSetUp())) menuAction(*this, "file.render_with"); // (PanelRenderBridge.cpp)
    };
    const bool forgeNotes = newerMenuRows() || forgeNotesLoaded(); // Forge Notes (PanelForgeNotes.cpp); Classic: with the newer rows
    if (tablet) {
        ImGui::Separator();
        // Unfolded in place, not a list flying out: upright that had no room beside the menu and lay over its own row, the way back.
        const int frame = ImGui::GetFrameCount();
        if (frame > fileMenuFrame_ + 1) fileMenuOpen_ = 0; // (the menu has just opened: both folded)
        fileMenuFrame_ = frame;
        const auto fold = [this](int which, const char* name, const char* id) {
            const ui::TouchRows rows(ui::TouchRows::Pitch(uiScale_));
            const bool open = fileMenuOpen_ == which;
            if (ImGui::Selectable((std::string(tr(name)) + id).c_str(), open, ImGuiSelectableFlags_NoAutoClosePopups)) {
                fileMenuOpen_ = open ? 0 : which;
                fileMenuScroll_ = open ? 0 : 3; // (the rows count in the scroll range from the next frame on)
            }
            const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            const float size = ImGui::GetFontSize();
            ImGui::RenderArrow(ImGui::GetWindowDrawList(), ImVec2(hi.x - size * 1.2f, (lo.y + hi.y - size) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text),
                               open ? ImGuiDir_Down : ImGuiDir_Right);
            if (fileMenuOpen_ == which && fileMenuScroll_ > 0 && --fileMenuScroll_ == 0) ImGui::SetScrollHereY(0.0f); // (a short screen: its rows come into view)
            return fileMenuOpen_ == which;
        };
        const float indent = ImGui::GetFontSize();
        if (fold(1, "Import", "##file.import_menu")) {
            ImGui::Indent(indent);
            menuAction(*this, "file.import", "Append as Part");
            watchUsd();
            if (forgeNotes) menuAction(*this, "file.import_forge_notes");
            menuAction(*this, "pack.install"); // a review screen first (PanelPacks.cpp)
            ImGui::Unindent(indent);
        }
        if (fold(2, "Export", "##file.export_menu")) {
            ImGui::Indent(indent);
            drawExportSizeLine();
            drawExportActiveOnly(true);
            exports();
            if (forgeNotes) menuAction(*this, "file.export_forge_notes");
            ImGui::Unindent(indent);
        }
    } else {
        tray::GroupLabel(*this, "Import / Export");
        drawExportSizeLine();
        drawExportActiveOnly();
        menuAction(*this, "file.import");
        watchUsd();
        exports();
        if (forgeNotes) {
            menuAction(*this, "file.export_forge_notes");
            menuAction(*this, "file.import_forge_notes");
        }
        menuAction(*this, "pack.install"); // a review screen first (PanelPacks.cpp)
    }
    if (kDesktopExchange) {
        ImGui::Separator();
        drawBridgeMenu();
        drawBlenderMenu(); // the Blender bridge (PanelBlender.cpp)
        drawMayaMenu(); // the Maya bridge (PanelMaya.cpp)
        drawMaxMenu(); // the 3ds Max bridge (PanelMax.cpp)
        if (newerMenuRows() || !uiPrefs_.artcraftFolder.empty() || !uiPrefs_.artcraftSendFolder.empty()) // (Classic: with the newer rows)
            drawArtCraftMenu(); // ArtCraft models in and out as files (PanelArtCraft.cpp)
        menuAction(*this, "file.capture_phone"); // the phone link (PanelPhone.cpp)
    }
    if (uiPrefs_.forgeDeck) menuAction(*this, "file.forge_deck"); // Forge Deck prototype (PanelDeck.cpp): Preferences > Experimental
#ifndef SF_IOS
    ImGui::Separator();
    menuAction(*this, "file.quit");
#endif
}

void App::drawPalette_Generate() {
    const tray::Style style; // quiet check marks
    if (ai::aiEnabled()) {
        actionRow(*this, {"ui.generate3d"});
        hint(*this, "Image or text to a sculptable 3D model: Hugging Face (free), fal.ai, Meshy, your ComfyUI server, your own "
             "command, or an offline blockout.");
    } else if (ai::aiAvailable()) { // (a build with no AI at all says nothing about it)
        hint(*this, "AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.");
    }
    tray::GroupLabel(*this, "From an image");
    if (ImGui::Button(tr(refImage_.empty() ? "Choose image...##generate" : "Change image...##generate"), ImVec2(-1, 0))) {
        static const SDL_DialogFileFilter filters[] = {{"Images", "png;jpg;jpeg;bmp;tga;psd;gif"}, {"All files", "*"}};
        sf::dialogs::openFile(
            [](void* user, const char* const* files, int) {
                if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::OpenImage, files[0]);
            },
            this, window_, filters, 2, nullptr, false);
    }
    ui::HelpText("Choose image", nullptr, "A sketch, concept, logo, photo or height map (or drop one on the window).", "Generate");
    ImGui::BeginDisabled(refImage_.empty());
    const float third = (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    if (ImGui::Button(tr("Relief"), ImVec2(third, 0)))
        runCommand("image_relief", {{"path", refImagePath_},
                                    {"depth", double(reliefDepth_)},
                                    {"resolution", double(reliefDetail_)},
                                    {"invert", reliefInvert_}});
    ui::HelpText("Relief", nullptr, "Light areas rise: logos, coins, emblems, height maps.", "Generate");
    ImGui::SameLine();
    if (ImGui::Button(tr("Inflate"), ImVec2(third, 0)))
        runCommand("image_inflate", {{"path", refImagePath_},
                                     {"thickness", double(inflateThickness_)},
                                     {"resolution", double(inflateDetail_)},
                                     {"subdivisions", 2.0}});
    ui::HelpText("Inflate", nullptr, "Inflates the outline into a rounded blockout.", "Generate");
    ImGui::SameLine();
    if (ImGui::Button(tr("Stamp"), ImVec2(third, 0))) projectImageFromView();
    ui::HelpText("Stamp", nullptr, "Projects the image onto the model from this view as surface detail.", "Generate");
    ImGui::EndDisabled();
    if (ai::aiEnabled() && subpalette("generate.ai", "AI brush provider")) {
        tray::Section section;
        drawAiSettings();
    }
}

void App::drawPalette_Help() {
    const ui::TouchRows rows(ui::kTouchRowPitch * uiScale_); // (fingers: every row a 48 dp target)
    // Search help at the top: the same box and results as the right-click QuickMenu. Typing replaces the list below with
    // the results; clearing it (or Back to menu) brings the menu back.
    {
        const HelpSearch::Drawn d = helpSearch_.draw(*this, "help", ImGui::GetContentRegionAvail().x, false);
        if (d.done && !dropdown_.empty()) {
            dropdown_.clear();
            ImGui::CloseCurrentPopup();
        }
        if (d.active) return;
        ImGui::Separator();
    }
    menuAction(*this, "help.search");
    menuAction(*this, "help.controls");
    menuAction(*this, "help.guide");
    menuAction(*this, "help.first_sculpt");
    menuAction(*this, "help.quick_tour");
    menuAction(*this, "help.whats_new");
    menuAction(*this, "help.check_updates");
    menuAction(*this, "ui.command_palette");
    menuAction(*this, "help.connect_ai"); // only while AI is on (PanelAi.cpp registers it)
    menuAction(*this, "help.website");
    menuAction(*this, "help.discord");
    menuAction(*this, "help.report");
    menuAction(*this, "help.log");
    menuAction(*this, "help.log_copy"); // (Android keeps the folder out of the Files app: testers paste the log instead)
    menuAction(*this, "help.perf_trace");
    menuAction(*this, "help.feedback");
    menuAction(*this, "help.benchmark");
    ImGui::Separator();
    menuAction(*this, kSiteMembershipShown ? "help.support" : "help.membership"); // (a store build: its own; F-Droid: none)
    menuAction(*this, "help.about");
}

void App::drawPalette_Preferences() {
    const tray::Style style; // quiet check marks
    // The sub-palettes come from Config.cpp (Store / Restore UI, interface preferences, hotkeys, Library).
    if (subpalette("preferences.config", "Saving & Layouts")) {
        tray::Section section;
        config::drawConfigSection(*this);
        ImGui::TextDisabled("%s", tr("Layout"));
        for (int i = 1; i <= 3; ++i) {
            ImGui::SameLine();
            ui::ActionButton(*this, ("ui.preset." + std::to_string(i)).c_str(), ImVec2(ImGui::GetFrameHeight() * 1.4f, 0));
        }
        // Each shelf on its own, any combination (Tab over a shelf hides it; its tab on the canvas edge brings it back).
        ImGui::TextDisabled("%s", tr("Shelves"));
        for (const char* id : {"ui.shelf.top", "ui.shelf.left", "ui.shelf.right", "ui.shelf.bottom"}) {
            const Action* a = actions().find(id);
            if (!a) continue;
            bool on = a->checked && a->checked();
            if (ImGui::Checkbox((std::string(tr(a->label.c_str())) + "##" + id).c_str(), &on) && a->run) a->run();
            ui::HelpAction(*this, id);
        }
    }
    if (subpalette("preferences.interface", "Interface")) {
        tray::Section section;
        config::drawInterfaceSection(*this);
    }
    if (subpalette("preferences.input", "Input")) {
        tray::Section section;
        drawInputSection();
    }
    if (subpalette("preferences.cursor", "Cursor")) {
        tray::Section section;
        drawCursorSection();
    }
    if (subpalette("preferences.hints", "Hints")) {
        tray::Section section;
        drawHintsSection();
    }
    if (subpalette("preferences.experimental", "Experimental")) {
        tray::Section section;
        drawExperimentalSection();
    }
    if (subpalette("preferences.hotkeys", "Hotkeys")) {
        tray::Section section;
        config::drawHotkeysSection(*this);
    }
    if (subpalette("preferences.navigation", "Navigation")) {
        tray::Section section;
        config::drawNavigationSection(*this);
    }
    if (subpalette("preferences.display", "Display")) {
        tray::Section section;
        drawBackgroundControls("prefs");
        ImGui::Spacing();
        drawViewEffectsControls("prefs");
    }
    if (subpalette("preferences.library", "Library")) {
        tray::Section section;
        config::drawLibraryBrowserSection(*this);
    }
    if (subpalette("preferences.tablet", "Tablet")) {
        tray::Section section;
        Demo::pushScope("Tablet"); // (UI tests: past_right:Tablet)
        drawTabletSection();
        Demo::popScope();
    }
    if (subpalette("preferences.performance", "Performance")) {
        tray::Section section;
        drawPerformanceSection();
    }
    if (subpalette("preferences.ai", "AI")) {
        tray::Section section;
        drawAiPrefs(); // the switch (PanelAi.cpp)
        if (ai::aiAvailable()) drawAiStudioPrefs(); // what the studio's policy manages, the studio sign-in, the audit log (PanelAi.cpp)
        if (ai::aiEnabled()) {
            ImGui::SeparatorText(tr("Provider"));
            drawAiSettings(); // the brush provider: presets, endpoint, key (keychain)
            ImGui::Spacing();
            drawAiPrefsSection(); // the Hugging Face token
        }
    }
    if ((newerMenuRows() || python().enabled()) && subpalette("preferences.scripts", "Scripts")) {
        tray::Section section;
        drawPythonPrefs(); // Enable Python scripts (PanelPython.cpp)
    }
    if ((newerMenuRows() || renderBridgeSetUp()) && subpalette("preferences.render_bridge", "Render bridge")) {
        tray::Section section;
        drawRenderBridgePrefs(); // the render helper, the image editor, the Renders folder (PanelRenderBridge.cpp)
    }
    if (subpalette("preferences.updates", "Updates")) {
        tray::Section section;
        drawUpdatesSection();
    }
    if (discordPresenceAvailable() && subpalette("preferences.integrations", "Integrations")) {
        tray::Section section;
        drawIntegrationsPrefs(); // Show SculptForge on Discord (PanelIntegrations.cpp)
    }
    if (membershipBuild() && subpalette("preferences.membership", storebilling::ownOffered() ? "Purchase and restore" : "Membership")) {
        tray::Section section;
        drawStoreMembershipPrefs(); // a store build's membership (PanelStoreMembership.cpp)
    }
    if (kSiteMembershipShown && subpalette("preferences.support", "Support")) {
        tray::Section section;
        drawSupportPrefs(); // the support card at launch (PanelSupportCard.cpp)
    }
    if (subpalette("preferences.autosave", "Autosave")) {
        tray::Section section;
        ImGui::SetNextItemWidth(-1);
        tray::SliderInt("##autosave", &autosaveMinutes_, 0, 60, autosaveMinutes_ ? "Every %d min" : "Autosave off");
        if (ImGui::IsItemDeactivatedAfterEdit()) saveProjectPrefs();
        ui::HelpText("Autosave", nullptr, "Save a recovery copy this often (0 = off). Restored after a crash.",
                     "Preferences > Autosave");
    }
}

void App::drawPalette_Render() {
    const tray::Style style; // quiet check marks
    ImGui::Checkbox(tr("Wireframe"), &renderSettings_.wireframe);
    ui::HelpAction(*this, "view.wireframe");
    ImGui::Checkbox(tr("Show Mesh"), &renderSettings_.showMesh);
    ui::HelpAction(*this, "view.mesh");
    ImGui::Checkbox(tr("Show Vertex Paint"), &renderSettings_.showVertexPaint);
    ui::HelpAction(*this, "view.vertexpaint");
    ImGui::Checkbox(tr("Show Mask"), &renderSettings_.showMask);
    ui::HelpAction(*this, "view.mask");
    ImGui::Checkbox(tr("Show Face Groups##render"), &renderSettings_.showFaceGroups);
    ui::HelpAction(*this, "view.facegroups");
    if (renderSettings_.showFaceGroups) perTriangleNote();
    if (ImGui::Checkbox(tr("Floor grid##render"), &renderSettings_.floorGrid))
        uiPrefs_.floorGrid = renderSettings_.floorGrid; // (a preference: on in every session until turned off)
    ui::HelpAction(*this, "view.floor_grid");
    if (newerMenuRows() || uiPrefs_.floorGridFixed) { // (a row after 0.13.0: Classic keeps its old rows unless asked; once on, it stays reachable)
        ImGui::Checkbox(tr("Floor grid at Y=0##render"), &uiPrefs_.floorGridFixed);
        ui::HelpAction(*this, "view.floor_grid_fixed");
    }
    if (newerMenuRows() || uiPrefs_.showSymmetryLine) { // (as Floor grid at Y=0: Classic keeps its old rows; its Transform palette has the toggle)
        ImGui::Checkbox(tr("Show symmetry line##render"), &uiPrefs_.showSymmetryLine);
        ui::HelpAction(*this, "view.symmetry_line");
    }
    bool xray = renderSettings_.xray;
    if (ui::Checkbox("X-Ray##render", &xray)) runCommand("xray", {{"on", xray}});
    ui::HelpAction(*this, "view.xray");
    drawSeeThroughSlider("##seethrough_render");
    ImGui::BeginDisabled(doc_.splats.empty());
    ImGui::Checkbox(tr("Show Splats"), &renderSettings_.showSplats);
    ImGui::EndDisabled();
    ui::HelpAction(*this, "view.splats");
    bool lockCamera = uiPrefs_.airStrokes; // #62: drags on the background start strokes (Shift+L)
    if (ui::Checkbox("Lock camera##view.lock_camera", &lockCamera)) uiPrefs_.airStrokes = lockCamera;
    ui::HelpAction(*this, "input.toggle_air_strokes");
    ImGui::TextDisabled("%s", tr("Orbit lock"));
    ui::Segmented(*this, {"view.orbit_lock_free", "view.orbit_lock_y", "view.orbit_lock_x", "view.orbit_lock_z"});
    drawBackgroundControls("render");
    ImGui::TextDisabled("%s", tr("View resolution"));
    ui::Segmented(*this, {"perf.res_100", "perf.res_75", "perf.res_50"});
    drawViewsSection();
    drawSplitViewSection(); // View > Split view (SplitView.cpp)
    drawReferencesSection(); // View > Reference images (ReferenceImages.cpp)
    drawFrozenViewsSection(); // View > Frozen views (ReferenceImages.cpp)
    actionRow(*this, {"view.frame", "view.fullscreen"});
    actionRow(*this, {"view.clean"});
    if (!touchLayout()) { // View > Hide all panels, and (in focus mode, the menu bar still there) Show all panels
        ui::ActionButton(*this, layout_.focusMode ? "ui.focus_mode_off" : "ui.focus_mode", ImVec2(-1, 0), ui::Look::IconLabel);
        ui::HelpAction(*this, layout_.focusMode ? "ui.focus_mode_off" : "ui.focus_mode");
    }
    if (uiPrefs_.preview2027) drawPanelToggles2027(); // (View > Panels: each panel on its own, the owner's "toggle stuff off for more space")
    actionRow(*this, {"ui.library", "ui.console"}); // (the SculptForge layout's View menu: they left the shelf)
    // Benches (View > Benches, PanelBenches.cpp): in Classic this is where they are; Ctrl+1 to Ctrl+5 switch from anywhere.
    tray::GroupLabel(*this, "Benches");
    for (const char* id : {"ui.bench.sculpt", "ui.bench.paint", "ui.bench.pose", "ui.bench.topology", "ui.bench.render"})
        ui::ActionButton(*this, id, ImVec2(-1, 0), ui::Look::IconLabel);
    actionRow(*this, {"ui.bench.tabs", "ui.bench.new"});
    actionRow(*this, {"ui.bench.reset"});
    actionRow(*this, {"ui.bench.export"});
}

void App::drawLensControls() {
    float mm = fovToFocal(camera_.fovY);
    ImGui::SetNextItemWidth(-1);
    char format[48];
    std::snprintf(format, sizeof format, "%s %%.0f mm (%.0f deg)", tr("Lens"), double(glm::degrees(camera_.fovY)));
    if (ui::SliderInside("##focallength", &mm, kMinFocalMm, kMaxFocalMm, format, ImGuiSliderFlags_Logarithmic))
        camera_.fovY = focalToFov(clampFocal(mm));
    ui::HelpText("Lens", nullptr,
                 "The viewport's lens in millimetres, as on a full-frame camera (35 mm film, 24 mm tall frame): short "
                 "(15-35 mm) exaggerates perspective, long (85-300 mm) flattens it, which helps judge proportions. The "
                 "field of view in degrees is beside it. Orthographic views don't use it. Saved with the project; "
                 "Ctrl+click to type.",
                 "View > Lens");
    const int count = int(std::size(kFocalPresetsMm));
    const float w = (ImGui::GetContentRegionAvail().x - float(count - 1) * ImGui::GetStyle().ItemSpacing.x) / float(count);
    for (int i = 0; i < count; ++i) {
        if (i) ImGui::SameLine();
        char label[24];
        std::snprintf(label, sizeof label, "%.0f##focal%d", double(kFocalPresetsMm[i]), i);
        if (ImGui::Button(label, ImVec2(w, 0))) camera_.fovY = focalToFov(kFocalPresetsMm[i]);
    }
}

void App::drawViewsSection() {
    tray::GroupLabel(*this, "Views");
    Demo::pushScope("Views");
    segmented(*this, {"view.front", "view.back", "view.left", "view.right", "view.top", "view.bottom"});
    actionRow(*this, {"view.three_quarter", "view.silhouette"});
    const float saveW = ImGui::CalcTextSize(tr("Save View")).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - saveW - ImGui::GetStyle().ItemSpacing.x);
    const bool enter = ImGui::InputTextWithHint("##viewname", tr("name (optional)"), savedViewName_, sizeof savedViewName_,
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ui::ActionButton(*this, "view.save_view", ImVec2(-1, 0)) || enter) {
        if (enter) saveView(savedViewName_);
    }
    int remove = -1;
    for (size_t i = 0; i < savedViews_.size(); ++i) {
        ImGui::PushID(int(i));
        const float x = ImGui::GetFrameHeight();
        const bool last = int(i) == lastSavedView_;
        // The key that goes to it (1-9 where the style leaves them free) leads its name.
        std::string label = savedViews_[i].name;
        if (i < 9)
            if (const std::string key = actions_.shortcutText("view.recall_" + std::to_string(i + 1)); !key.empty())
                label = key + "  " + label;
        if (last) ImGui::PushStyleColor(ImGuiCol_Button, theme::toggleOn);
        if (ImGui::Button((label + "##go").c_str(), ImVec2(ImGui::GetContentRegionAvail().x - 2.0f * (x + 2.0f), 0))) restoreView(int(i));
        if (last) ImGui::PopStyleColor();
        ui::HelpText("Saved view", nullptr,
                     "Go to this saved view (Numpad 0 goes to the last one used; the key before its name goes to it). "
                     "Right-click to rename it, set it to the current view, or delete it.",
                     "View > Views");
        ImGui::OpenPopupOnItemClick("##viewmenu", ImGuiPopupFlags_MouseButtonRight);
        ImGui::SameLine(0.0f, 2.0f);
        // (the same menu from a button: a right-click is not something a finger, a pen or a first look finds)
        if (ImGui::Button(ICON_LC_ELLIPSIS "##viewmore", ImVec2(x, 0))) ImGui::OpenPopup("##viewmenu");
        ui::HelpText("Rename or update", nullptr, "Rename this view, or set it to the current view.", "View > Views");
        if (ImGui::BeginPopup("##viewmenu")) {
            static char renameBuf[48];
            if (ImGui::IsWindowAppearing()) {
                std::snprintf(renameBuf, sizeof renameBuf, "%s", savedViews_[i].name.c_str());
                if (!touchLayout()) ImGui::SetKeyboardFocusHere(); // (a finger may want the menu, not the on-screen keyboard)
            }
            ImGui::SetNextItemWidth(160.0f * uiScale_);
            if (ImGui::InputText("##viewrename", renameBuf, sizeof renameBuf, ImGuiInputTextFlags_EnterReturnsTrue)) {
                renameView(int(i), renameBuf);
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::MenuItem(tr("Rename"))) {
                renameView(int(i), renameBuf);
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::MenuItem(tr("Set to the current view"))) updateView(int(i));
            if (ImGui::MenuItem(tr("Delete"))) remove = int(i);
            ImGui::EndPopup();
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (ImGui::Button("x##del", ImVec2(-1, 0))) remove = int(i);
        ui::HelpText("Delete view", nullptr, "Forget this saved view.", "View > Views");
        ImGui::PopID();
    }
    if (remove >= 0) deleteView(remove);
    tray::GroupLabel(*this, "Lens");
    drawLensControls();
    Demo::popScope();
}

void App::drawPalette_Script() {
    const bool any = actions_.find("ui.console") || actions_.find("script.run_file");
    actionRow(*this, {"ui.console"});
    actionRow(*this, {"script.run_file"});
    actionRow(*this, {"script.copy_session", "script.clear_console"});
    drawPythonScripts(); // the .py files in the Scripts folder (PanelPython.cpp)
    if (!any)
        hint(*this, "Every action is a script command: run them with --script \"subdivide; remesh resolution=200\" or the "
             "sculptforge-cli tool.");
}

void App::drawPalette_Stroke() {
    drawStrokeGrid(*this, GridMode::Palette); // Pickers.cpp, as in the stroke picker
    drawOptionRow(*this, {"stroke.continuous"});
    drawOptionRow(*this, {"stroke.roll"}); // Roll (core/RollStroke.h), and its Width when it is on
    if (alphaOptions_.roll) drawOptionRow(*this, {"stroke.roll_width"});
}

void App::drawPalette_Tool() {
    const tray::Style style; // quiet check marks
    const float s = uiScale_;
    // Header: the active Part and its size, then Open / Save / Import.
    {
        const Part& st = doc_.activePartInfo();
        if (fontBold_) ImGui::PushFont(fontBold_);
        ImGui::TextUnformatted(st.name.c_str());
        if (fontBold_) ImGui::PopFont();
        char tris[64];
        std::snprintf(tris, sizeof tris, "%zu tris", doc_.mesh.triangleCount());
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(tris).x);
        ui::Readout("##part.tris", tris);
        ui::HelpText("Triangle count", nullptr, "How many triangles the active Part has at its current level. Hold Alt and drag it into My Panel to keep it in view.",
                     "Tool");
        // The Part's size, width x height x depth, in the Units preference (#148).
        if (const AABB b = sizeBounds().part; b.valid()) {
            ImGui::TextDisabled("%s", formatSize(b.extent(), lengthUnit()).c_str());
            ui::HelpText("Part size", nullptr,
                         "The active Part's width x height x depth (X, Y, Z). The unit is set in Preferences > Interface > "
                         "Units; STL exports write it in millimetres.",
                         "Tool");
        }
        actionRow(*this, {"file.open", "file.save", "file.import", "file.export"});
        drawExportFormats();
        ImGui::Dummy(ImVec2(0, 2.0f * s));
    }
    // By what you do (fix/ip-palettes): make the Parts, shape them (levels, remesh, reshape, cut, layers), mask and
    // group, paint and texture, then bake and export; how the viewport looks last. The ids stay (saved layouts).
    // The sections as a table (2027 pins): drawn in this Bench's own order, the pinned ones first (layout_.toolSections), the rest in code order.
    // The table also tells the "All tools" row every section's id and title, drawn or left out.
    std::vector<ToolSection> secs;
    auto sec = [&](const char* id, const char* title, std::function<void()> draw) { secs.push_back({id, title, std::move(draw)}); };
    sec("tool.part", "Parts", [&] { if (subpalette("tool.part", "Parts")) {
        tray::Section section;
        Demo::pushScope("Parts");
        drawPartsContents();
        Demo::popScope();
        partsGroup2027("p27g.extract", "Extract", [this] { drawExtractContents(); }); // PanelExtract.cpp
        if (calm2027() && newerMenuRows()) {
            const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            partsGroup2027("p27g.solidify", "Solidify", [this, half] { drawSolidifyContents(half); });
            partsGroup2027("p27g.strips", "Panel strips", [this, half] { drawPanelStripsContents(half); },
                           panel_.source != 2 && !doc_.mesh.hasMask() && !doc_.mesh.hasFaceGroups() ? tr("Mask or pick a Face group first") : nullptr);
        }
        Demo::pushScope("Project");
        partsGroup2027("p27g.project", "Project", [this] { drawProjectContents(); }); // ProjectAll (PanelRetopo.cpp)
        Demo::popScope();
    } });
    sec("tool.param_head", "Parametric Head", [&] { if (subpalette("tool.param_head", "Parametric Head")) { // (near the top, under Parts: the owner, 12-20)
        tray::Section section;
        drawParamHeadContents(); // PanelParamHead.cpp
    } });
    sec("tool.garments", "Garments", [&] { if (subpalette("tool.garments", "Garments")) {
        tray::Section section;
        Demo::pushScope("Garments");
        drawGarmentsContents(); // PanelGarments.cpp
        Demo::popScope();
    } });
    sec("tool.forgespheres", "Forge Spheres", [&] { if (subpalette("tool.forgespheres", "Forge Spheres")) {
        tray::Section section;
        Demo::pushScope("Forge Spheres");
        drawForgeSpheresContents(); // PanelForge Spheres.cpp
        Demo::popScope();
    } });
    sec("tool.tube", "Tube", [&] { if (subpalette("tool.tube", "Tube")) {
        tray::Section section;
        Demo::pushScope("Tube");
        drawTubeContents(); // PanelTube.cpp
        Demo::popScope();
    } });
    sec("tool.geometry", "Geometry", [&] { if (subpalette("tool.geometry", "Geometry")) {
        tray::Section section;
        Demo::pushScope("Geometry");
        drawGeometrySection(); // PanelGeometry.cpp
        Demo::popScope();
    } });
    sec("tool.polygon", "Polygon", [&] { if (subpalette("tool.polygon", "Polygon")) {
        tray::Section section;
        Demo::pushScope("Polygon");
        drawPolygonContents(); // Polygon mode: Points / Edges / Faces and the operations (PanelPolygon.cpp)
        Demo::popScope();
    } });
    sec("tool.remesh", "Remesh", [&] { if (subpalette("tool.remesh", "Remesh")) {
        tray::Section section;
        // QRemesh (quad retopology) first: its one home (Tool > Geometry has a link here).
        ImGui::PushID("remesh_qremesh");
        Demo::pushScope("QRemesh");
        drawQRemeshContents();
        Demo::popScope();
        ImGui::PopID();
        tray::GroupLabel(*this, "Voxel Remesh");
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (voxelRemesh_) { // remeshing in the background (PanelRetopo.cpp)
            ImGui::ProgressBar(voxelRemesh_->progress->load(), ImVec2(half, 0), tr("Remeshing..."));
            ui::HelpText("Voxel Remesh", nullptr,
                         "Remeshing in the background (with a painted texture: Auto UV of the new surface, then the "
                         "texture projected onto it). The result replaces the Part when it's done.",
                         "Tool > Remesh");
        } else {
            ui::ActionButton(*this, "geometry.remesh", ImVec2(half, 0));
            ui::HelpAction(*this, "geometry.remesh");
        }
        ImGui::SameLine();
        drawVoxelResolution(); // the slider (4-4096) and the estimate under it (PanelRetopo.cpp)
        if (voxelRemesh_) {
            if (ImGui::Button(tr("Cancel##voxelremesh"), ImVec2(half, 0))) voxelRemesh_->cancel->store(true);
            ui::HelpText("Cancel", nullptr, "Stop the remesh; the Part stays as it is.", "Tool > Remesh");
        } else {
            ImGui::Checkbox(tr("Keep Masked##remesh"), &voxelKeepMasked_);
            ui::HelpText("Keep Masked", nullptr, kKeepMaskedHelp, "Tool > Remesh");
            if (hasTexture(doc_.mesh)) {
                ImGui::SameLine();
                drawKeepTextureCheckbox("Keep Texture##remesh", "Tool > Remesh"); // only for a painted Part
            }
            ImGui::Checkbox(tr("Keep Face Groups##remesh"), &voxelKeepGroups_); // (its own row: three boxes don't fit a tray)
            ui::HelpText("Keep Face Groups", nullptr, kKeepGroupsHelp, "Tool > Remesh");
        }
        drawQuickRemeshContents(); // Quick Remesh, Remesh after each stroke (#121, PanelRetopo.cpp)
    } });
    sec("tool.deformation", "Reshape", [&] { if (subpalette("tool.deformation", "Reshape")) {
        tray::Section section;
        Demo::pushScope("Reshape");
        drawDeformationContents(); // Smooth, Relax, Polish, Balloon, Size, Stack (PanelExtract.cpp)
        Demo::popScope();
    } });
    // Added after 0.13.0: in the Classic layout only with Show newer menu rows (next to Drape, which it also holds).
    if (newerMenuRows()) sec("tool.cloth", "Cloth", [&] { if (subpalette("tool.cloth", "Cloth")) {
        tray::Section section;
        drawClothPanel(); // PanelCloth.cpp
    } });
    sec("tool.drape", "Drape", [&] { if (subpalette("tool.drape", "Drape")) {
        tray::Section section;
        drawDrapeSection(); // PanelDrape.cpp
    } });
    sec("tool.cut", "Cut", [&] { if (subpalette("tool.cut", "Cut")) {
        tray::Section section;
        drawCutSection(); // PanelCut.cpp
    } });
    sec("tool.layers", "Layers", [&] { if (subpalette("tool.layers", "Layers")) {
        tray::Section section;
        Demo::pushScope("Layers");
        drawLayersContents();
        Demo::popScope();
    } });
    sec("tool.face", "Facial Shapes", [&] { if (subpalette("tool.face", "Facial Shapes")) {
        tray::Section section;
        Demo::pushScope("Facial Shapes");
        drawFaceContents(); // PanelFace.cpp
        Demo::popScope();
    } });
    sec("tool.masking", "Masking", [&] { if (subpalette("tool.masking", "Masking")) {
        tray::Section section;
        drawMaskingSection();
    } });
    sec("tool.facegroups", "Face Groups", [&] { if (subpalette("tool.facegroups", "Face Groups")) {
        tray::Section section;
        drawFaceGroupsSection();
    } });
    sec("tool.visibility", "Visibility", [&] { if (subpalette("tool.visibility", "Visibility")) {
        tray::Section section;
        drawVisibilitySection();
    } });
    sec("tool.selection_sets", "Selection Sets", [&] { if (subpalette("tool.selection_sets", "Selection Sets")) {
        tray::Section section;
        drawSelectionSetsSection();
    } });
    sec("tool.paint_layers", "Paint Layers", [&] { if (subpalette("tool.paint_layers", "Paint Layers")) {
        tray::Section section;
        Demo::pushScope("Paint Layers");
        drawPaintLayersContents();
        Demo::popScope();
    } });
    sec("tool.texture", "Texture Image", [&] { if (subpalette("tool.texture", "Texture Image")) {
        tray::Section section;
        Demo::pushScope("Texture Image");
        drawTextureMapContents();
        Demo::popScope();
    } });
    sec("tool.bake", "Bake", [&] { if (subpalette("tool.bake", "Bake")) {
        tray::Section section;
        Demo::pushScope("Bake");
        drawBakeContents();
        Demo::popScope();
    } });
    sec("tool.export", "Export", [&] { if (subpalette("tool.export", "Export")) {
        tray::Section section;
        Demo::pushScope("Game Ready");
        drawGameExportContents();
        Demo::popScope();
    } });
    sec("tool.display", "Viewport Look", [&] { if (subpalette("tool.display", "Viewport Look")) {
        tray::Section section;
        ImGui::Checkbox(tr("Wireframe##display"), &renderSettings_.wireframe);
        ui::HelpAction(*this, "view.wireframe");
        ImGui::SameLine();
        ImGui::Checkbox(tr("Mask##display"), &renderSettings_.showMask);
        ui::HelpAction(*this, "view.mask");
        ImGui::SameLine();
        ImGui::Checkbox(tr("Groups##display"), &renderSettings_.showFaceGroups);
        ui::HelpAction(*this, "view.facegroups");
        if (renderSettings_.showFaceGroups) perTriangleNote();
        if (ImGui::Checkbox(tr("Backface culling##display"), &renderSettings_.backfaceCulling))
            uiPrefs_.backfaceCulling = renderSettings_.backfaceCulling; // the default for the next session
        ui::HelpText("Backface culling", nullptr,
                     "Don't draw the back faces of the model: faster on dense meshes, and you see through the openings "
                     "of open meshes (a scan, a garment) instead of their inside. Brushes then work only on faces you "
                     "can see. Off by default; saved automatically, projects keep their own.",
                     "Tool > Viewport Look");
        if (ImGui::Checkbox(tr("Floor grid##display"), &renderSettings_.floorGrid))
            uiPrefs_.floorGrid = renderSettings_.floorGrid;
        ui::HelpAction(*this, "view.floor_grid");
        if (newerMenuRows() || uiPrefs_.floorGridFixed) { // (as the View row above)
            ImGui::Checkbox(tr("Floor grid at Y=0##display"), &uiPrefs_.floorGridFixed);
            ui::HelpAction(*this, "view.floor_grid_fixed");
        }
        ImGui::ColorEdit3(tr("Material colour"), &renderSettings_.baseColor.x, ImGuiColorEditFlags_NoInputs);
        ui::HelpText("Material colour", nullptr, "Colour of the Studio material (the clay colour).", "Tool > Viewport Look");
        drawShadingControls();
    } });
    // After Viewport Look so a section that grew the palette never pushes the older ones out of view (the detached Tool window).
    sec("tool.morph", "Morph", [&] { if (subpalette("tool.morph", "Morph")) {
        tray::Section section;
        drawMorphSection();
    } });
    sec("tool.stored_masks", "Stored Masks", [&] { if (subpalette("tool.stored_masks", "Stored Masks")) {
        tray::Section section;
        drawSelectionSetsSection(true);
    } });
    // Added after 0.13.0: in the Classic layout only with Show newer menu rows (or while a Scatter is still live). Last,
    // so the rows above sit in the same place in both looks.
    if ((newerMenuRows() || scatterRevision_)) sec("tool.scatter", "Scatter", [&] { if (subpalette("tool.scatter", "Scatter")) {
        tray::Section section;
        Demo::pushScope("Scatter");
        drawScatterContents(); // PanelScatter.cpp
        Demo::popScope();
    } });
    runToolSections(secs);
}

// Radial symmetry (#63): the toggle with Local, then the count and the axis.
void App::drawRadialSymmetryControls() {
    segmented(*this, {"transform.symmetry_radial", "transform.symmetry_local"});
    if (symmetry_.local) {
        actionRow(*this, {"transform.set_local_axes"});
        actionRow(*this, {"transform.reset_local_axes"});
    }
    ImGui::BeginDisabled(!symmetry_.radialEnabled);
    ImGui::SetNextItemWidth(-FLT_MIN);
    tray::SliderInt("##radialcount", &symmetry_.radial, 2, Symmetry::kMaxRadial, tr("Radial Copies %d"));
    ui::HelpText("Radial Copies", nullptr,
                 "How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With "
                 "X, Y or Z on too, each mirror image gets its copies.",
                 "Transform > Symmetry");
    segmented(*this, {"transform.radial_axis_x", "transform.radial_axis_y", "transform.radial_axis_z"});
    ImGui::EndDisabled();
}

void App::drawPalette_Transform() {
    const tray::Style style; // quiet check marks
    ImGui::TextDisabled("%s", tr("Gizmo"));
    drawGizmoContents(false);
    ImGui::TextDisabled("%s", tr("Symmetry"));
    segmented(*this, {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z"});
    drawRadialSymmetryControls();
    actionRow(*this, {"view.symmetry_line"}); // (next to the symmetry buttons: a member's request)
    actionRow(*this, {"view.frame", "part.solo"});
    actionRow(*this, {"view.wire"});
}

} // namespace sf
