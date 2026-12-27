// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The menus of a phone-sized touch window in the 2027 layout (App::phone2027): a top strip (File, the name and whether it is
// saved, Save) and one sheet that fills the window under it. The sheet shows the Menu's rows, or File, and pages below them;
// the way back is in the same place on every page ("Back to sculpting" at the thumb, "< Menu" one level up, Android's Back).
// Tablets and desktops draw none of this.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Demo.h"
#include "app/ItemNotes.h"
#include "app/Palettes.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/UiScale.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

extern float g_SfCheckSide, g_SfCheckSlop;
extern void (*g_SfPopupBegin)(ImGuiWindowFlags); // cmake/Dependencies.cmake's patch of imgui.cpp (global, as ImGui's)

namespace sf {

namespace {

// While the sheet's content is drawn: the room a sub-list takes. No pop-out boxes over the sheet on a phone.
struct PageRoom {
    bool on = false;
    ImVec2 pos, size;
    ImGuiID opener = 0; // the control whose list covers the page
} gPageRoom;

void placeSubList(ImGuiWindowFlags flags) {
    if (!gPageRoom.on || (flags & (ImGuiWindowFlags_Modal | ImGuiWindowFlags_Tooltip))) return;
    ImGui::SetNextWindowPos(gPageRoom.pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(gPageRoom.size, ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(gPageRoom.size, gPageRoom.size);
    if (!gPageRoom.opener) gPageRoom.opener = GImGui->LastItemData.ID;
}

// A row or a button fires on release, and only when the finger stayed put: a swipe that starts on it scrolls, never fires.
bool stillTap(float s) {
    return ImGui::IsItemDeactivated() && ImGui::IsItemHovered() && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < 100.0f * s * s;
}

// An outlined button with an icon and a word (File, Save, Search, < Menu).
bool labelled(const char* id, const char* icon, const char* label, ImVec2 size, ImU32 fill, ImU32 ink, float s, ImFont* font) {
    ImGui::InvisibleButton(id, size);
    const bool act = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, act ? theme::u32(theme::buttonPressed) : fill, 12.0f * s);
    dl->AddRect(a, b, theme::u32(theme::tileBorder), 12.0f * s, 0, std::max(1.0f, s));
    const ImVec2 is = ImGui::CalcTextSize(icon);
    const ImVec2 ts = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, label);
    const float x = std::floor((a.x + b.x - is.x - 8.0f * s - ts.x) * 0.5f);
    dl->AddText(ImVec2(x, std::floor((a.y + b.y - is.y) * 0.5f)), ink, icon);
    dl->AddText(font, font->FontSize, ImVec2(x + is.x + 8.0f * s, std::floor((a.y + b.y - ts.y) * 0.5f)), ink, label);
    ImGui::LogText("%s", label); // (UI tests read the words)
    return stillTap(s);
}

float labelledWidth(const char* icon, const char* label, ImFont* font, float s) {
    return ImGui::CalcTextSize(icon).x + 8.0f * s + font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, label).x + 32.0f * s;
}

struct Row {
    const char* key;   // the page it opens, and its id
    const char* icon;
    const char* title; // English; translated where drawn
    const char* line;  // the plain line under it, or nullptr
};

constexpr Row kMenuRows[] = {
    {"symmetry", ICON_LC_FLIP_HORIZONTAL, "Symmetry", "Left and right move together"},
    {"parts", ICON_LC_BOX, "Parts and mesh", "Add a part, more detail, remesh"},
    {"tools", ICON_LC_BRUSH, "Brush and tools", "Move, rotate, falloff, history, my layout"},
    {"stroke", ICON_LC_SPLINE, "Stroke", "How the brush follows your finger"},
    {"alpha", ICON_LC_IMAGE, "Alpha", "Stamps and textures for the brush"},
    {"draw", ICON_LC_PEN_TOOL, "Draw & Tablet", "Strength, add or subtract, pressure"},
    {"paint", ICON_LC_PALETTE, "Paint", "Colors and textures"},
    {"view", ICON_LC_EYE, "View", "Wireframe, grid, flat shading"},
    {"material", ICON_LC_SUN, "Material and light", "Clay, metal, skin"},
    {"settings", ICON_LC_SETTINGS, "Settings", "Fingers, text size, language"},
    {"help", ICON_LC_CIRCLE_HELP, "Help", "Guide, quick tour, report a problem"},
    {"more", ICON_LC_ELLIPSIS, "More", "Scripts, AI, splats"},
};

// The File sheet. "open", "saveas" and "import" act at once; the others are pages.
constexpr Row kFileRows[] = {
    {"open", ICON_LC_FOLDER_OPEN, "Open", "A project on this device"},
    {"new", ICON_LC_FILE_PLUS, "New", "Sphere, plane, starter mesh"},
    {"recent", ICON_LC_CLOCK, "Recent", "Projects you had open"},
    {"saveas", ICON_LC_SAVE, "Save As", "Under another name"},
    {"export", ICON_LC_UPLOAD, "Export", "OBJ, STL, glTF, USD, FBX"},
    {"import", ICON_LC_DOWNLOAD, "Import", "Bring a model into this project"},
    {"filemore", ICON_LC_ELLIPSIS, "More", "Snapshot and packs"},
};

// The Settings page: each row shows what it is set to. The last one holds everything, as the desktop's Preferences.
constexpr Row kSettingsRows[] = {
    {"input", ICON_LC_HAND, "Fingers and pen", "Touch, pen and gestures"},
    {"lefthanded", ICON_LC_ARROW_LEFT_RIGHT, "Left-handed", "Buttons move to the left side"},
    {"textsize", ICON_LC_A_LARGE_SMALL, "Size of text and buttons", nullptr},
    {"look", ICON_LC_PALETTE, "Look", nullptr},
    {"language", ICON_LC_GLOBE, "Language", nullptr},
    {"saving", ICON_LC_CLOCK, "Saving", nullptr},
    {"speed", ICON_LC_GAUGE, "Speed and memory", nullptr},
    {"allsettings", ICON_LC_ELLIPSIS, "More settings", "Navigation, updates, everything else"},
};

// The action a File row runs itself.
const char* rowAction(std::string_view key) {
    if (key == "open") return "file.open";
    if (key == "saveas") return "file.save_as";
    if (key == "import") return "file.import";
    return nullptr;
}

// What More holds. A key that names a palette opens it.
constexpr Row kMoreRows[] = {
    {"bench", ICON_LC_LAYOUT_GRID, "Workspaces", nullptr},
    {"edit", ICON_LC_PENCIL, "Edit", nullptr},
    {"brush", ICON_LC_BRUSH, "Brush", nullptr},
    {"transform", ICON_LC_MOVE_3D, "Symmetry & Gizmo", nullptr},
    {"script", ICON_LC_SQUARE_TERMINAL, "Scripts", nullptr},
    {"generate", ICON_LC_SPARKLES, "Generate 3D", nullptr},
    {"splats", ICON_LC_SPARKLE, "Gaussian Splats", nullptr},
    {"mypanel", ICON_LC_STAR, "My Panel", nullptr},
};

const Row* findRow(const std::string& key) {
    for (const Row& r : kMenuRows)
        if (key == r.key) return &r;
    for (const Row& r : kFileRows)
        if (key == r.key) return &r;
    for (const Row& r : kSettingsRows)
        if (key == r.key) return &r;
    for (const Row& r : kMoreRows)
        if (key == r.key) return &r;
    return nullptr;
}

// The palette a page shows, or nullptr for a page of its own.
const char* pagePalette(const std::string& page) {
    static constexpr std::pair<const char*, const char*> kMap[] = {
        {"parts", "tool"},     {"paint", "color"},   {"view", "render"},       {"material", "material"},
        {"allsettings", "preferences"}, {"help", "help"}, {"edit", "edit"}, {"brush", "brush"}, {"draw", "draw"},
        {"stroke", "stroke"}, {"alpha", "alpha"}, {"transform", "transform"}, {"script", "script"}, {"generate", "generate"},
        {"splats", "splats"}, {"mypanel", "mypanel"}};
    for (const auto& [key, palette] : kMap)
        if (page == key) return palette;
    return nullptr;
}

constexpr const char* kSymmetryActions[] = {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"};

} // namespace

void App::openPhoneMenu(const char* root) {
    phoneMenuPages_ = {root};
    phoneMenuAsk_ = true;
    redrawIn(0.0);
}

// Android's Back and Esc: one level up while a page below the first one is showing and nothing is open over the sheet.
bool App::phoneMenuUp() {
    const ImGuiContext* g = ImGui::GetCurrentContext();
    if (phoneMenuPages_.size() < 2 || !g || g->OpenPopupStack.Size != phoneMenuLevel_ + 1) return false;
    phoneMenuPages_.pop_back();
    redrawIn(0.0);
    return true;
}

// A tap on a strip button that began while the sheet was open: true as the finger lifts, if it stayed put and on the button.
bool App::stripTap(int button, const ImRect& at, float s) {
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsMouseClicked(0) && ImGui::GetFrameCount() - phoneSheetFrame_ <= 2 && at.Contains(io.MousePos)) phoneStripPress_ = button;
    return phoneStripPress_ == button && ImGui::IsMouseReleased(0) && at.Contains(io.MousePos) && io.MouseDragMaxDistanceSqr[0] < 100.0f * s * s;
}

void App::drawPhoneStrip(const ShellGeometry& shell) {
    const float s = fingerScale(); // (Compact makes text smaller, never a row under a finger)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 o(shell.title.x, shell.title.y);
    const float w = shell.title.w, h = shell.title.h, pad = 8.0f * s;
    ImFont* bold = fontBold_ ? fontBold_ : ImGui::GetFont();
    ImFont* small = fontSmall_ ? fontSmall_ : ImGui::GetFont();
    const SafeInsets in = safeInsets();
    const float left = std::max(o.x, in.l) + pad, right = std::min(o.x + w, ImGui::GetIO().DisplaySize.x - in.r) - pad;
    const float bh = std::min(h - 4.0f * s, 48.0f * s), y = std::floor(o.y + (h - bh) * 0.5f);
    dl->AddLine(ImVec2(o.x, o.y + h - 1.0f), ImVec2(o.x + w, o.y + h - 1.0f), theme::u32(theme::border));
    barSpans_.clear(); // (UI tests check that nothing overlaps)

    const float fileW = std::max(84.0f * s, labelledWidth(ICON_LC_FOLDER, tr("File"), bold, s));
    ImGui::SetCursorScreenPos(ImVec2(left, y));
    if (labelled("##phone.file", ICON_LC_FOLDER, tr("File"), ImVec2(fileW, bh), theme::u32(theme::button), theme::u32(theme::text), s, bold))
        openPhoneMenu("file");
    barSpans_.push_back({left, left + fileW});

    // With the sheet open the press on the strip only closes it, and the button under it never sees it: the tap is read here.
    const ImGuiIO& io = ImGui::GetIO();
    const bool fileTap = stripTap(1, ImRect(left, y, left + fileW, y + bh), s);
    if (fileTap) openPhoneMenu("file");

    const bool dirty = unsaved();
    const float saveW = std::max(84.0f * s, labelledWidth(ICON_LC_SAVE, tr("Save"), bold, s));
    ImGui::SetCursorScreenPos(ImVec2(right - saveW, y));
    const bool saveTap = stripTap(2, ImRect(right - saveW, y, right, y + bh), s);
    if (!io.MouseDown[0]) phoneStripPress_ = 0;
    if (labelled("##phone.save", ICON_LC_SAVE, tr("Save"), ImVec2(saveW, bh), dirty ? theme::u32(theme::accent, 0.22f) : theme::u32(theme::button),
                 theme::u32(theme::text), s, bold) ||
        saveTap) {
        if (const Action* a = actions_.find("file.save"); a && a->run) {
            actions_.touch(a->id);
            a->run();
        }
    }
    barSpans_.push_back({right - saveW, right});

    // The name, and in words whether what is on screen is in a file.
    const std::string name = doc_.path.empty()                      ? std::string(tr("Untitled"))
                             : extensionUtf8(doc_.path) == ".sfproj" ? stemUtf8(doc_.path)
                                                                     : fileNameUtf8(doc_.path);
    const char* state = doc_.path.empty() ? tr("Not saved yet") : dirty ? tr("Changes not saved") : tr("All saved");
    const float x0 = left + fileW + pad, x1 = right - saveW - pad, room = x1 - x0;
    if (room < 24.0f * s) return;
    const ImVec2 ss = small->CalcTextSizeA(small->FontSize, FLT_MAX, room, state);
    const float lineH = bold->FontSize, ty = std::floor(o.y + (h - lineH - ss.y) * 0.5f);
    std::string shownName = name;
    const auto widthOf = [&](const std::string& t) { return bold->CalcTextSizeA(bold->FontSize, FLT_MAX, 0.0f, t.c_str()).x; };
    if (widthOf(shownName) > room) { // too long for the strip: whole letters, then "..."
        std::string cut = name;
        while (!cut.empty() && widthOf(cut + "...") > room) {
            do cut.pop_back();
            while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80);
            if (!cut.empty() && static_cast<unsigned char>(cut.back()) >= 0xC0) cut.pop_back();
        }
        shownName = cut + "...";
    }
    const float nw = widthOf(shownName);
    const ImVec4 clip(x0, o.y, x1, o.y + h);
    dl->AddText(bold, bold->FontSize, ImVec2(std::floor(x0 + std::max(0.0f, (room - nw) * 0.5f)), ty), theme::u32(theme::textBright), shownName.c_str(), nullptr, 0.0f, &clip);
    dl->AddText(small, small->FontSize, ImVec2(std::floor(x0 + std::max(0.0f, (room - ss.x) * 0.5f)), ty + lineH),
                theme::u32(dirty || doc_.path.empty() ? theme::accent : theme::textDim), state, nullptr, room, &clip);
    ImGui::LogText("%s %s", name.c_str(), state);
    barSpans_.push_back({x0, x1});
}

void App::drawPhoneMenu() {
    if (!phone2027()) {
        phoneMenuPages_.clear();
        return;
    }
    if (phoneMenuAsk_) {
        ImGui::OpenPopup("##phonemenu");
        phoneMenuAsk_ = false;
    }
    if (phoneMenuPages_.empty()) return;
    const float s = fingerScale(), pad = 8.0f * s;
    const ImGuiIO& io = ImGui::GetIO();
    const SafeInsets in = safeInsets(), g = gestureInsets();
    const float left = std::max(in.l, g.l), right = io.DisplaySize.x - std::max(in.r, g.r);
    const float top = shell_.title.y + shell_.title.h, bottom = io.DisplaySize.y - std::max(in.b, g.b);
    ImGui::SetNextWindowPos(ImVec2(left, top));
    ImGui::SetNextWindowSize(ImVec2(right - left, bottom - top));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 16.0f * s);
    const bool open = ImGui::BeginPopup("##phonemenu", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar(2);
    if (!open) {
        phoneMenuPages_.clear();
        return;
    }
    phoneMenuLevel_ = GImGui->BeginPopupStack.Size - 1;
    ImGuiWindow* sheet = ImGui::GetCurrentWindow();
    p27_.sheet = 4;
    phoneSheetFrame_ = ImGui::GetFrameCount();
    p27_.sheetRect = {sheet->Pos.x, sheet->Pos.y, sheet->Size.x, sheet->Size.y};
    const std::string page = phoneMenuPages_.back();
    if (page != phoneMenuShown_) {
        ImGui::SetScrollY(0.0f);
        phoneMenuShown_ = page;
        phonePointerAway_ = true;
    }
    if (phonePointerAway_ && !io.MouseDown[0] && !io.MouseReleased[0]) { // (ImGui opens a sub-list on hover)
        ImGui::GetIO().MousePos = ImVec2(-FLT_MAX, -FLT_MAX); // (before this frame draws the new page)
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        phonePointerAway_ = false;
    }
    ImFont* bold = fontBold_ ? fontBold_ : ImGui::GetFont();
    const float inner = sheet->Size.x - 2.0f * pad;
    const bool sideways = io.DisplaySize.x > io.DisplaySize.y; // the way back goes into the header: more rows show
    const float headerH = 52.0f * s, footerH = sideways ? 0.0f : 56.0f * s;
    const ImVec2 origin = ImGui::GetCursorStartPos(); // (scrolled with the content)
    ImRect doneRect, backRect;                        // where "Back to sculpting" and a sub-list's "< page" were drawn

    g_SfPopupBegin = placeSubList;
    g_SfCheckSide = 24.0f * s;
    g_SfCheckSlop = 10.0f * s;
    gPageRoom = {true, ImVec2(sheet->Pos.x, sheet->Pos.y + headerH), ImVec2(sheet->Size.x, sheet->Size.y - headerH - footerH),
                 phoneSubList_ ? gPageRoom.opener : 0};
    ui::itemNotes().keepLabels = true; // (a sub-list is named after the control that opened it)

    // ---- the page -----------------------------------------------------------------------------------------------------------
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    const float contentMax = win->ContentRegionRect.Max.x, workMax = win->WorkRect.Max.x;
    win->ContentRegionRect.Max.x = win->WorkRect.Max.x = sheet->Pos.x + pad + inner; // (right-aligned things too)
    ImGui::SetCursorPos(ImVec2(pad, headerH)); // (no Indent or group: the window's padding is the margin, both sides)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 8.0f * s)); // (sub-lists keep off the edges too)
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, // sliders, buttons, fields: 48 dp
                                                           std::max(0.0f, (48.0f * s - ImGui::GetFontSize()) * 0.5f)));
    const float scroll = ImGui::GetScrollY();
    if (page == "menu" || page == "more" || page == "file" || page == "settings") {
        const Row* rows = page == "menu" ? kMenuRows : page == "file" ? kFileRows : page == "settings" ? kSettingsRows : kMoreRows;
        const int count = page == "menu"       ? int(std::size(kMenuRows))
                          : page == "file"     ? int(std::size(kFileRows))
                          : page == "settings" ? int(std::size(kSettingsRows))
                                               : int(std::size(kMoreRows));
        const bool wide = inner >= 600.0f * s; // (held sideways: two columns)
        const int across = wide ? 2 : 1;
        const float colW = std::floor((inner - float(across - 1) * pad) / float(across));
        const ImVec2 at = ImGui::GetCursorScreenPos();
        float y = at.y, rowTall = 0.0f;
        for (int i = 0; i < count; ++i) {
            const int col = i % across;
            if (col == 0 && i) {
                y += rowTall;
                rowTall = 0.0f;
            }
            ImGui::SetCursorScreenPos(ImVec2(at.x + float(col) * (colW + pad), y));
            const std::string value = phoneSettingValue(rows[i].key);
            const char* line = !value.empty() ? value.c_str() : rows[i].line ? tr(rows[i].line) : nullptr;
            rowTall = std::max(rowTall, drawPhoneRow(rows[i].key, rows[i].icon, tr(rows[i].title), line, colW));
        }
        ImGui::SetCursorScreenPos(ImVec2(at.x, y + rowTall));
        ImGui::Dummy(ImVec2(inner, 1.0f));
        if (page == "more") {
            if (mayaLink_ != nullptr && ImGui::Button(tr("Live link on"), ImVec2(inner, 48.0f * s))) stopMayaLink();
        }
    } else {
        ImGui::PushItemWidth(inner * 0.6f);
        if (page == "tools") {
            drawPhoneMoreSheet2027(inner, true);
        } else if (page == "new" || page == "export" || page == "filemore" || page == "recent") {
            const ui::TouchRows rows(ui::kTouchRowPitch * s);
            Demo::pushScope("File");
            if (page == "new") {
                drawFileNewItems(true);
            } else if (page == "export") {
                drawExportSizeLine();
                drawExportActiveOnly();
                drawFileExportItems();
            } else if (page == "recent") {
                if (recentFiles_.empty()) ImGui::TextDisabled("%s", tr("No recent files yet"));
                else drawRecentItems();
            } else {
                if (const Action* a = actions_.find("file.quicksave"); a && ImGui::MenuItem((std::string(trAction(a->id, a->label)) + "##file.quicksave").c_str()) && a->run)
                    a->run();
                if (ImGui::MenuItem(tr("Save Visible Parts As..."))) saveVisiblePartsAs();
                drawFileWatchItem();
                drawFileOtherItems();
#ifndef SF_IOS // (Apple's rule: an app never quits itself)
                if (const Action* a = actions_.find("file.quit"); a && ImGui::MenuItem((std::string(trAction(a->id, a->label)) + "##file.quit").c_str()) && a->run)
                    a->run();
#endif
            }
            Demo::popScope();
        } else if (page == "input" || page == "textsize" || page == "look" || page == "language" || page == "saving" || page == "speed") {
            const bool dense = page != "language" && !phoneSubList_; // (controls a finger tall each: rows touch, as the Menu's)
            const ui::TouchRows rows(dense ? 0.0f : ui::kTouchRowPitch * s);
            if (dense) ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * s, 2.0f * s));
            const tray::Style style;
            Demo::pushScope("Preferences");
            if (page == "input") {
                drawInputSection();
                drawTabletSection();
            } else if (page == "textsize") {
                drawMenuSizeControls();
            } else if (page == "look") {
                draw2027Options(false); // (Light first; the way out of this layout last)
                drawLookSection();
                if (uiPrefs_.preview2027 && !uiPrefs_.look2027NoEarlier)
                    ui::ActionButton(*this, "config.back_to_layout", ImVec2(-FLT_MIN, 0.0f), ui::Look::IconLabel);
            } else if (page == "language") {
                for (int i = 0; i < kLanguageCount; ++i) {
                    const Language lang = Language(i);
                    if (ImGui::MenuItem((std::string(languageName(lang)) + "##language." + languageCode(lang)).c_str(), nullptr,
                                        languageFromCode(uiPrefs_.language) == lang))
                        setInterfaceLanguage(lang);
                }
            } else if (page == "saving") {
                drawAutosaveSlider();
            } else {
                drawPerformanceSection();
            }
            Demo::popScope();
            if (dense) ImGui::PopStyleVar();
        } else if (page == "bench") {
            drawBenchChip(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y, 52.0f * s);
            ImGui::Dummy(ImVec2(inner, 52.0f * s));
        } else if (const char* palette = pagePalette(page)) {
            if (page == "help") ImGui::TextDisabled("%s", ("SculptForge " + appShownVersion().text()).c_str()); // (the strip has no version)
            const PaletteDef* def = findPalette(palette);
            if (def) {
                // Parts and mesh is buttons and its own rows, all a finger tall already: no extra air between them. (A list that
                // covers it still gets the finger's row pitch.)
                const bool framed = page == "parts" || page == "paint" || page == "view" || page == "material" || page == "draw" || page == "stroke" ||
                                    page == "alpha" || page == "transform" || page == "allsettings";
                const bool dense = framed && !phoneSubList_;
                const ui::TouchRows rows(dense ? 0.0f : ui::kTouchRowPitch * s);
                if (dense) ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * s, 2.0f * s));
                Demo::pushScope(def->name);
                if (def->scope) Demo::pushScope(def->scope);
                drawPaletteBody(palette);
                if (def->scope) Demo::popScope();
                Demo::popScope();
                if (dense) ImGui::PopStyleVar();
            }
        }
        ImGui::PopItemWidth();
    }
    ImGui::PopStyleVar(2);
    win->ContentRegionRect.Max.x = contentMax;
    win->WorkRect.Max.x = workMax;
    ImGui::Dummy(ImVec2(inner, footerH));

    // ---- the header and the way back, over the content and always in the same place -------------------------------------------
    const ImGuiWindowFlags fixed = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_PopupBg));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::SetCursorPos(ImVec2(origin.x, scroll));
    if (ImGui::BeginChild("##pm.header", ImVec2(inner, headerH), ImGuiChildFlags_AlwaysUseWindowPadding, fixed)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos();
        const float bh = 48.0f * s, by = a.y + std::floor((headerH - bh) * 0.5f);
        float tx = a.x + 4.0f * s;
        if (phoneSubList_) { // a sub-list covers the page: "< page" closes it (the press outside it does), and no more
            const Row* here = findRow(page);
            const char* name = page == "menu" ? tr("Menu") : page == "file" ? tr("File") : here ? tr(here->title) : "";
            const float bw = std::max(96.0f * s, labelledWidth(ICON_LC_CHEVRON_LEFT, name, bold, s));
            ImGui::SetCursorScreenPos(ImVec2(a.x, by));
            labelled("##pm.back", ICON_LC_CHEVRON_LEFT, name, ImVec2(bw, bh), theme::u32(theme::button), theme::u32(theme::text), s, bold);
            backRect = ImRect(a.x, by, a.x + bw, by + bh);
            tx = a.x + bw + 12.0f * s;
        } else if (phoneMenuPages_.size() > 1) {
            const std::string& up = phoneMenuPages_[phoneMenuPages_.size() - 2];
            const Row* r = findRow(up);
            const char* name = up == "menu" ? tr("Menu") : up == "file" ? tr("File") : r ? tr(r->title) : "";
            const float bw = std::max(96.0f * s, labelledWidth(ICON_LC_CHEVRON_LEFT, name, bold, s));
            ImGui::SetCursorScreenPos(ImVec2(a.x, by));
            if (labelled("##pm.back", ICON_LC_CHEVRON_LEFT, name, ImVec2(bw, bh), theme::u32(theme::button), theme::u32(theme::text), s, bold)) {
                phoneMenuPages_.pop_back();
                redrawIn(0.0);
            }
            tx = a.x + bw + 12.0f * s;
        }
        const float doneW = sideways ? labelledWidth(ICON_LC_BRUSH, tr("Back to sculpting"), bold, s) : 0.0f;
        const Row* r = findRow(page);
        std::string listName; // the control's own words, else "Choose"
        if (phoneSubList_) {
            const auto it = ui::itemNotes().idLabel.find(gPageRoom.opener);
            if (it != ui::itemNotes().idLabel.end()) listName = it->second.substr(0, it->second.find("##"));
            if (listName.empty()) listName = tr("Choose");
        }
        const char* title = phoneSubList_ ? listName.c_str() : page == "menu" ? tr("Menu") : page == "file" ? tr("File") : r ? tr(r->title) : "";
        float searchW = std::max(96.0f * s, labelledWidth(ICON_LC_SEARCH, tr("Search"), bold, s));
        const auto roomFor = [&](float search) { return std::max(1.0f, a.x + inner - search - 8.0f * s - (sideways ? doneW + 8.0f * s : 0.0f) - tx); };
        float size = bold->FontSize * 1.25f, longest = 0.0f; // the widest word, at that size
        for (const char* w = title; *w;) {
            const char* e = w;
            while (*e && *e != ' ') ++e;
            longest = std::max(longest, bold->CalcTextSizeA(size, FLT_MAX, 0.0f, w, e).x);
            w = *e ? e + 1 : e;
        }
        // A title never breaks inside a word: the letters get a little smaller first, then Search keeps its magnifier alone.
        const char* searchWord = tr("Search");
        const float smallest = bold->FontSize;
        if (longest > roomFor(searchW) && longest * smallest / size <= roomFor(searchW)) {
            const float fit = size * roomFor(searchW) / longest;
            longest = roomFor(searchW);
            size = fit;
        }
        if (longest > roomFor(searchW) + 0.5f || bold->CalcTextSizeA(size, FLT_MAX, roomFor(searchW), title).y > size * 2.5f) {
            searchW = 56.0f * s;
            searchWord = "";
        }
        const float titleRoom = roomFor(searchW);
        if (longest > titleRoom) size *= titleRoom / longest;
        ImFont* big = ImGui::GetFont();
        const ImVec2 ts = bold->CalcTextSizeA(size, FLT_MAX, titleRoom, title);
        dl->AddText(bold ? bold : big, size, ImVec2(tx, a.y + std::floor((headerH - ts.y) * 0.5f)), theme::u32(theme::textBright), title, nullptr, titleRoom);
        ImGui::LogText("%s", title);
        ImGui::SetCursorScreenPos(ImVec2(a.x + inner - searchW, by));
        if (labelled("##pm.search", ICON_LC_SEARCH, searchWord, ImVec2(searchW, bh), theme::u32(theme::button), theme::u32(theme::text), s, bold)) {
            phoneMenuPages_.clear();
            ImGui::CloseCurrentPopup();
            if (const Action* act = actions_.find("ui.command_palette"); act && act->run) act->run();
        }
        if (sideways) {
            ImGui::SetCursorScreenPos(ImVec2(a.x + inner - searchW - 8.0f * s - doneW, by));
            const ImVec2 q = ImGui::GetCursorScreenPos();
            doneRect = ImRect(q.x, q.y, q.x + doneW, q.y + bh);
            if (labelled("##pm.done", ICON_LC_BRUSH, tr("Back to sculpting"), ImVec2(doneW, bh), theme::u32(theme::accent), theme::u32(theme::textOnAccent), s, bold)) {
                phoneMenuPages_.clear();
                ImGui::CloseCurrentPopup();
            }
        }
        dl->AddLine(ImVec2(a.x, a.y + headerH - 1.0f), ImVec2(a.x + inner, a.y + headerH - 1.0f), theme::u32(theme::tileBorder));
    }
    ImGui::EndChild();
    if (!sideways) ImGui::SetCursorPos(ImVec2(origin.x, scroll + sheet->Size.y - footerH));
    if (!sideways && ImGui::BeginChild("##pm.footer", ImVec2(inner, footerH), ImGuiChildFlags_AlwaysUseWindowPadding, fixed)) {
        const ImVec2 a = ImGui::GetWindowPos();
        ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + 4.0f * s));
        const ImVec2 q = ImGui::GetCursorScreenPos();
            doneRect = ImRect(q.x, q.y, q.x + inner, q.y + 48.0f * s);
        if (labelled("##pm.done", ICON_LC_BRUSH, tr("Back to sculpting"), ImVec2(inner, 48.0f * s), theme::u32(theme::accent),
                     theme::u32(theme::textOnAccent), s, bold)) {
            phoneMenuPages_.clear();
            ImGui::CloseCurrentPopup();
        }
    }
    if (!sideways) ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    // Under a sub-list the header and the footer are not ImGui's to hit: their taps are read here.
    if (phoneSubList_ && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] < 100.0f * s * s) {
        if (backRect.Contains(io.MousePos))
            ImGui::ClosePopupToLevel(phoneMenuLevel_ + 1, true);
        else if (doneRect.Contains(io.MousePos)) {
            phoneMenuPages_.clear();
            ImGui::CloseCurrentPopup();
        }
    }
    gPageRoom.on = false;
    g_SfCheckSide = 0.0f;
    ui::itemNotes().keepLabels = false;
    const bool subList = GImGui->OpenPopupStack.Size > phoneMenuLevel_ + 1;
    if (subList != phoneSubList_) phonePointerAway_ = true;
    phoneSubList_ = subList;
    ImGui::EndPopup();
    openChosenRecent();
}

// One row of the Menu or of More; returns its height. The text wraps and the row grows with it: nothing is cut.
float App::drawPhoneRow(const char* key, const char* icon, const char* title, const char* line, float width) {
    const float s = fingerScale(); // (Compact makes text smaller, never a row under a finger)
    ImFont* bold = fontBold_ ? fontBold_ : ImGui::GetFont();
    ImFont* small = fontSmall_ ? fontSmall_ : ImGui::GetFont();
    const bool symmetry = std::string_view(key) == "symmetry", leftHanded = std::string_view(key) == "lefthanded";
    const bool toggle = symmetry || leftHanded;
    bool on = leftHanded && layout_.leftHanded;
    if (symmetry)
        for (const char* id : kSymmetryActions)
            if (const Action* a = actions_.find(id); a && a->checked && a->checked()) on = true;
    const float iconW = 42.0f * s, endW = toggle ? 64.0f * s : 28.0f * s;
    const float textW = std::max(1.0f, width - iconW - endW);
    const float th = bold->CalcTextSizeA(bold->FontSize, FLT_MAX, textW, title).y;
    const float lh = line ? small->CalcTextSizeA(small->FontSize, FLT_MAX, textW, line).y : 0.0f;
    const float h = std::max(48.0f * s, std::ceil(th + lh + 8.0f * s)); // (compact: 11-12 rows upright, none under a finger)
    ImGui::InvisibleButton((std::string("##pm.") + key).c_str(), ImVec2(width, h));
    const bool act = ImGui::IsItemActive();
    const bool tapped = stillTap(s);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (act) dl->AddRectFilled(a, b, theme::u32(theme::buttonPressed, 0.6f), 8.0f * s);
    dl->AddText(ImVec2(a.x + 8.0f * s, std::floor((a.y + b.y - ImGui::GetFontSize()) * 0.5f)), theme::u32(theme::accent), icon);
    const float ty = std::floor((a.y + b.y - th - lh) * 0.5f);
    dl->AddText(bold, bold->FontSize, ImVec2(a.x + iconW, ty), theme::u32(theme::textBright), title, nullptr, textW);
    if (line) dl->AddText(small, small->FontSize, ImVec2(a.x + iconW, ty + th), theme::u32(theme::textDim), line, nullptr, textW);
    if (toggle) {
        const float tw = 52.0f * s, tall = 30.0f * s;
        const ImVec2 p(b.x - tw - 8.0f * s, std::floor((a.y + b.y - tall) * 0.5f));
        dl->AddRectFilled(p, ImVec2(p.x + tw, p.y + tall), theme::u32(on ? theme::accent : theme::frameHover), tall * 0.5f);
        dl->AddCircleFilled(ImVec2(p.x + (on ? tw - tall * 0.5f : tall * 0.5f), p.y + tall * 0.5f), tall * 0.5f - 3.0f * s, IM_COL32_WHITE);
    } else if (!rowAction(key)) { // (a row that acts at once has no arrow)
        dl->AddText(ImVec2(b.x - 24.0f * s, std::floor((a.y + b.y - ImGui::GetFontSize()) * 0.5f)), theme::u32(theme::textDim), ICON_LC_CHEVRON_RIGHT);
    }
    dl->AddLine(ImVec2(a.x, b.y - 1.0f), ImVec2(b.x, b.y - 1.0f), theme::u32(theme::tileBorder, 0.7f));
    ImGui::LogText("%s", title);
    if (!tapped) return h;
    if (leftHanded) {
        layout_.leftHanded = !layout_.leftHanded;
    } else if (symmetry) {
        setPhoneSymmetry(!on);
    } else if (const char* id = rowAction(key)) {
        phoneMenuPages_.clear();
        ImGui::CloseCurrentPopup();
        if (const Action* a = actions_.find(id); a && a->run) {
            actions_.touch(a->id);
            runInteractive(a->run);
        }
    } else {
        phoneMenuPages_.push_back(key);
    }
    redrawIn(0.0);
    return h;
}

// What a Settings row is set to, or "" for a row with a fixed line.
std::string App::phoneSettingValue(const char* row) {
    const std::string_view key(row);
    char buf[64] = {};
    if (key == "textsize") {
        const int pct = menuSizePct();
        if (pct == kMenuSizeCompact) return tr("Compact");
        if (pct == kMenuSizeNormal) return tr("Normal");
        if (pct == std::min(kMenuSizeLarge, menuSizeMax())) return tr("Large");
        std::snprintf(buf, sizeof buf, "%d%%", pct);
        return buf;
    }
    if (key == "look") return uiPrefs_.preview2027Light ? tr("Light") : tr("Dark");
    if (key == "language") return languageName(languageFromCode(uiPrefs_.language));
    if (key == "saving") {
        if (!autosaveMinutes_) return tr("Autosave off");
        std::snprintf(buf, sizeof buf, tr("Every %d min"), autosaveMinutes_);
        return buf;
    }
    if (key == "speed") {
        const std::string tier = tierChipLabel();
        return tier.empty() ? std::string(tr("Automatic")) : std::string(tr(tier.c_str()));
    }
    return {};
}

// A phone or a tablet is not "this computer".
std::string App::deviceWords(std::string text) const {
    if (!(touchLayout() && phoneSizedWindow())) return text;
    for (const char* word : {"this computer", "This computer"})
        for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at))
            text.replace(at + 5, 8, "device");
    return text;
}

// Off remembers which axes were on, and on brings exactly those back (X when none was ever on).
void App::setPhoneSymmetry(bool on) {
    if (!on) phoneSymmetry_ = 0;
    for (int i = 0; i < 4; ++i) {
        const Action* x = actions_.find(kSymmetryActions[i]);
        if (!x || !x->run) continue;
        const bool was = x->checked && x->checked();
        if (!on && was) {
            phoneSymmetry_ |= 1 << i;
            x->run();
        } else if (on && !was && ((phoneSymmetry_ ? phoneSymmetry_ : 1) & (1 << i))) {
            x->run();
        }
    }
}

bool App::phoneSymmetryOn() const {
    for (const char* id : kSymmetryActions)
        if (const Action* x = actions_.find(id); x && x->checked && x->checked()) return true;
    return false;
}

// Size or Intensity on the bar: a sideways drag moves from the value there is (it never jumps), a tap opens a big slider with - and +.
void App::drawPhoneValue(const char* id, float width, float height, bool size) {
    const float s = fingerScale();
    float& value = size ? radiusPx_ : heldIntensity();
    const std::string name = size ? std::string() : std::string(tr(heldIntensityName().c_str()));
    const auto words = [&] {
        if (size) { // (drawSizeLabel is a slider's format: the number goes in here)
            char px[96];
            std::snprintf(px, sizeof px, drawSizeLabel(false).c_str(), double(radiusPx_));
            return std::string(px);
        }
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s %.0f", name.c_str(), double(value * 100.0f));
        return std::string(buf);
    };
    const auto ring = [&] { // where the new size shows: the middle of the view
        const CanvasRect c = canvasRect();
        sizeSliderRingAt_ = ImVec2(c.x + c.w * 0.5f, c.y + c.h * 0.5f);
        sizeSliderHeld_ = true;
        sizeSliderRingUntil_ = ImGui::GetTime() + 0.5;
    };
    ImGui::InvisibleButton(id, ImVec2(width, height));
    const ImGuiIO& io = ImGui::GetIO();
    const float slop = 8.0f * s;
    if (ImGui::IsItemActivated()) phoneValueStart_ = value;
    if (ImGui::IsItemActive() && io.MouseDragMaxDistanceSqr[0] >= slop * slop) {
        const float dx = io.MousePos.x - io.MouseClickedPos[0].x;
        if (size) { // 100 dp doubles or halves it
            value = std::clamp(phoneValueStart_ * std::pow(2.0f, dx / (100.0f * s)), float(kMinDrawSizePx), float(kMaxDrawSizePx));
            ring();
        } else // 220 dp is the whole range
            value = std::clamp(phoneValueStart_ + dx / (220.0f * s), 0.01f, 1.0f);
    }
    const std::string popup = std::string(id) + ".big";
    if (ImGui::IsItemDeactivated() && ImGui::IsItemHovered() && io.MouseDragMaxDistanceSqr[0] < slop * slop) ImGui::OpenPopup(popup.c_str());
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float part = size ? std::log(value / float(kMinDrawSizePx)) / std::log(float(kMaxDrawSizePx) / float(kMinDrawSizePx)) : value;
    dl->AddRectFilled(a, b, theme::u32(theme::frame), 6.0f * s);
    dl->AddRectFilled(a, ImVec2(a.x + width * std::clamp(part, 0.0f, 1.0f), b.y), theme::u32(theme::accent, 0.22f), 6.0f * s);
    const std::string text = words();
    const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
    const float px = ImGui::GetFontSize() * std::min(1.0f, (width - 6.0f * s) / std::max(ts.x, 1.0f));
    dl->AddText(ImGui::GetFont(), px, ImVec2(std::floor((a.x + b.x - ts.x * px / ImGui::GetFontSize()) * 0.5f), std::floor((a.y + b.y - px) * 0.5f)),
                theme::u32(theme::textBright), text.c_str());
    ImGui::LogText("%s", text.c_str());

    const float w = std::min(io.DisplaySize.x - 16.0f * s, 480.0f * s);
    ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - w) * 0.5f, a.y - 14.0f * s), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * s, 12.0f * s));
    if (ImGui::BeginPopup(popup.c_str(), ImGuiWindowFlags_NoMove)) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * s, 8.0f * s));
        ImGui::TextUnformatted(words().c_str());
        const ImVec2 step(56.0f * s, 56.0f * s);
        if (ImGui::Button("-##phone.value.less", step)) {
            value = size ? std::max(value / 1.1f, float(kMinDrawSizePx)) : std::max(value - 0.05f, 0.01f);
            if (size) ring();
        }
        ImGui::SameLine();
        float shown = size ? value : value * 100.0f;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, std::max(0.0f, (step.y - ImGui::GetFontSize()) * 0.5f)));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - step.x - ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::SliderFloat("##phone.value.slider", &shown, size ? float(kMinDrawSizePx) : 1.0f, size ? float(kMaxDrawSizePx) : 100.0f, "%.0f",
                               (size ? ImGuiSliderFlags_Logarithmic : 0) | ImGuiSliderFlags_AlwaysClamp))
            value = size ? shown : shown / 100.0f;
        if (size && ImGui::IsItemActive()) ring();
        ImGui::PopStyleVar();
        ImGui::SameLine();
        if (ImGui::Button("+##phone.value.more", step)) {
            value = size ? std::min(value * 1.1f, float(kMaxDrawSizePx)) : std::min(value + 0.05f, 1.0f);
            if (size) ring();
        }
        if (ImGui::Button((std::string(tr("Done")) + "##phone.value.done").c_str(), ImVec2(-FLT_MIN, 48.0f * s))) ImGui::CloseCurrentPopup();
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

float App::fingerScale() { return std::max(uiScale_, uiScale_ * 100.0f / float(std::max(1, menuSizePct()))); }

// Search on a phone with nothing typed: what was used last, then what a sculptor needs every day (never the A to Z list).
std::vector<std::string> App::phoneSearchStart() {
    if (!actions_.find("phone.left_handed")) {
        Action a;
        a.id = "phone.left_handed";
        a.label = "Left-handed";
        a.palette = "Preferences";
        a.icon = ICON_LC_ARROW_LEFT_RIGHT;
        a.description = "Buttons move to the left side";
        a.run = [this] { layout_.leftHanded = !layout_.leftHanded; };
        actions_.add(std::move(a));
    }
    if (!actions_.find("phone.symmetry")) { // the Menu's own switch, under its name (the desktop's entries are one per axis)
        Action a;
        a.id = "phone.symmetry";
        a.label = "Symmetry";
        a.palette = "Transform";
        a.icon = ICON_LC_FLIP_HORIZONTAL;
        a.description = "Left and right move together";
        a.checked = [this] {
            for (const char* id : kSymmetryActions)
                if (const Action* x = actions_.find(id); x && x->checked && x->checked()) return true;
            return false;
        };
        a.run = [this] {
            const Action* me = actions_.find("phone.symmetry");
            setPhoneSymmetry(!(me && me->checked()));
        };
        actions_.add(std::move(a));
    }
    std::vector<std::string> ids(actions_.recent().begin(), actions_.recent().end());
    if (ids.size() > 4) ids.resize(4);
    for (const char* id : {"file.open", "file.save_as", "phone.symmetry", "geometry.subdivide", "geometry.qremesh", "geometry.mirror_weld",
                           "view.timeline", "phone.left_handed", "file.import", "file.export_glb", "file.new_sphere", "view.frame"})
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    return ids;
}

} // namespace sf
