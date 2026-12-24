// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Material > Material sets: the material library (core/MaterialSet.h) in the Material palette, the same in both
// setups (Classic's tray and the SculptForge setup's Render menu share the palette's body):
//   - a grid of the sets, each a sphere the app renders wearing it (ThumbnailCache::materialSet, cached on disk; a
//     new import is a new picture), with a search by name;
//   - click picks a set, double-click or Apply to Part puts it on the active Part, dragging a tile onto a Part in the
//     view puts it on that Part; Remove takes it off; Bake to texture lays it into the Part's paint channels;
//   - the worn set's Pattern size, Rotation and Blend: live on the Part while dragging, one undo step on release;
//   - Import set...: a folder of PNGs, then a pop-up listing which file is which channel (and which were left out, and
//     why) before anything is copied.
// Everything that changes the scene runs material_set, so it is undoable and scriptable.
#include "app/App.h"
#include "app/I18n.h"
#include "app/NativeDialog.h"
#include "app/Palettes.h"
#include "app/Theme.h"
#include "app/Thumbnails.h"
#include "app/UiServe.h"
#include "app/Ui.h"

#include "core/MaterialSet.h"
#include "core/MaterialSetPreview.h"
#include "core/Texture.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace sf {

namespace {

constexpr const char* kPath = "Material > Material sets";
constexpr float kTile = 60.0f;  // logical px: the smallest tile; the row's spare width is shared out
constexpr float kDragStart = 6.0f; // logical px the pointer moves before a press becomes a drag

// The panel's state (one App per process).
struct MaterialSetUi {
    char filter[64] = "";
    std::string selected; // id
    // A tile being dragged toward a Part.
    std::string pressId;
    ImVec2 pressAt{0, 0};
    bool dragging = false;
    // A slider being dragged: the Part's values before the drag (put back before the one undoable change).
    bool editing = false;
    PartMaterialSet before;
    // Import: the folder the dialog answered (any thread), then the plan shown in the pop-up.
    std::mutex chosenMutex;
    std::string chosen;
    bool importOpen = false;
    bool scrollToSelected = false; // a set just imported: bring its tile into view
    std::string importFolder;
    MaterialImportPlan plan;
    char importName[64] = "";
    int normalGreen = 0; // 0 up (OpenGL), 1 down (DirectX): asked only when the normal file's name doesn't say
};
MaterialSetUi& state() {
    static MaterialSetUi s;
    return s;
}

void SDLCALL onFolderChosen(void*, const char* const* files, int) {
    if (!files || !files[0]) return;
    std::lock_guard<std::mutex> lock(state().chosenMutex);
    state().chosen = files[0];
}

// A bundled set's name and line in the interface language (tools/i18n/coverage.py lists them); a user's set as named.
const char* shownName(const MaterialSet& m) { return m.builtin ? tr(m.name.c_str()) : m.name.c_str(); }
const char* shownDescription(const MaterialSet& m) { return m.builtin ? tr(m.description.c_str()) : m.description.c_str(); }

bool matches(const MaterialSet& m, const char* filter) {
    if (!filter[0]) return true;
    const auto lower = [](std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string f = lower(filter);
    return lower(m.name).find(f) != std::string::npos || lower(shownName(m)).find(f) != std::string::npos ||
           lower(m.id).find(f) != std::string::npos;
}

// `text` cut to `width` with "..." at the end (whole UTF-8 characters), or as it is when it fits.
std::string fitted(const char* text, float width) {
    std::string t = text;
    if (ImGui::CalcTextSize(t.c_str()).x <= width) return t;
    while (!t.empty()) {
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back(); // continuation bytes
        if (!t.empty()) t.pop_back(); // then the character's lead byte (or one ASCII character)
        if (ImGui::CalcTextSize((t + "...").c_str()).x <= width) return t + "...";
    }
    return t;
}

// `text` on at most two lines of `width`: broken between words (or between characters for a word, or a script without
// spaces, too wide for a line), the second line shortened with "..." when the rest doesn't fit.
std::vector<std::string> twoLines(const char* text, float width) {
    const std::string t = text;
    if (ImGui::CalcTextSize(t.c_str()).x <= width) return {t};
    // The longest start that fits: at a space if there is one, else at a character boundary.
    size_t cut = 0, lastSpace = std::string::npos;
    for (size_t i = 0; i < t.size();) {
        size_t next = i + 1;
        while (next < t.size() && (static_cast<unsigned char>(t[next]) & 0xC0) == 0x80) ++next;
        if (ImGui::CalcTextSize(t.c_str(), t.c_str() + next).x > width) break;
        if (t[i] == ' ') lastSpace = i;
        cut = next;
        i = next;
    }
    if (lastSpace != std::string::npos && lastSpace > 0 && cut < t.size()) cut = lastSpace;
    if (cut == 0) return {fitted(text, width)};
    std::string rest = t.substr(cut);
    while (!rest.empty() && rest.front() == ' ') rest.erase(rest.begin());
    return {t.substr(0, cut), fitted(rest.c_str(), width)};
}

std::string folderName(const std::string& path) {
    std::string p = path;
    while (!p.empty() && (p.back() == '/' || p.back() == '\\')) p.pop_back();
    const size_t slash = p.find_last_of("/\\");
    return slash == std::string::npos ? p : p.substr(slash + 1);
}

} // namespace

void resetMaterialSetGlobals() {
    // The next script has a library folder of its own: list it afresh, with no decoded images or grid state left over.
    MaterialSetUi& ui = state();
    ui.filter[0] = '\0';
    ui.selected.clear();
    ui.pressId.clear();
    ui.dragging = ui.editing = ui.importOpen = ui.scrollToSelected = false;
    ui.importFolder.clear();
    ui.plan = {};
    ui.importName[0] = '\0';
    ui.normalGreen = 0;
    {
        std::lock_guard<std::mutex> lock(ui.chosenMutex);
        ui.chosen.clear();
    }
    forgetMaterialSetPlanes();
    refreshMaterialSets();
}

void App::applyMaterialSetTo(const std::string& id, int part) {
    // The set shows in the PBR view: switch to it, as picking a set means wanting to see it.
    if (!renderSettings_.pbr()) runCommand("viewport_shading", {{"mode", std::string("pbr")}});
    Args args{{"action", std::string("apply")}, {"name", id}};
    if (part >= 0) args["part"] = double(part); // (a number is an index; text is a Part's name)
    // The pattern sized to the Part (core/MaterialSetPreview.h patternSizeFor): a head and a full figure show the same grain.
    const int index = part >= 0 && part < doc_.partCount() ? part : doc_.activePart;
    // The Part's size where the projection measures it: its own frame (Mesh::frame) divides by the frame's scale.
    const Mesh& mesh = doc_.partMesh(index);
    const AABB b = mesh.bounds();
    const float size = b.valid() ? glm::length(b.max - b.min) / std::max(mesh.frame.scale, 1e-9f) : 0.0f;
    if (const MaterialSet* set = findMaterialSet(id)) args["tile_scale"] = double(patternSizeFor(*set, size));
    runCommand("material_set", args);
}

void App::drawMaterialSetLibrary() {
    MaterialSetUi& ui = state();
    const float s = uiScale_;
    const auto& sets = materialSets();
    Part& active = doc_.activePartInfo();
    const PartMaterialSet& worn = active.materialSet();

    // Search, and Import set... at the end of the line.
    const float importW = ui::ButtonWidth(tr("Import set...##matset.import"));
    ImGui::SetNextItemWidth(std::max(60.0f * s, ImGui::GetContentRegionAvail().x - importW - ImGui::GetStyle().ItemSpacing.x));
    ImGui::InputTextWithHint("##matsetfilter", tr("Search"), ui.filter, sizeof ui.filter);
    ui::HelpText("Search material sets", nullptr, "Show only the sets whose name contains this text.", kPath);
    ImGui::SameLine();
    if (ImGui::Button(tr("Import set...##matset.import"))) sf::dialogs::openFolder(onFolderChosen, nullptr, window_, nullptr, false);
    ui::HelpText("Import set", nullptr,
                 "Make a material set from a folder of PNG images, one per channel, named by what they hold: basecolor "
                 "(or albedo, diffuse, color), roughness, metallic, normal (with _gl or _dx), height (or displacement), "
                 "ao, emissive, opacity. You see which file goes where before anything is copied; the set is kept in "
                 "your library.",
                 kPath);

    // The grid.
    const float avail = ImGui::GetContentRegionAvail().x;
    const float gap = 4.0f * s;
    const int cols = std::max(2, int((avail + gap) / (kTile * s + gap)));
    const float tile = std::floor((avail - gap * float(cols - 1)) / float(cols));
    const float nameH = 2.0f * ImGui::GetTextLineHeight(); // (two lines for every tile: the rows stay even)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    int shown = 0;
    for (const MaterialSet& m : sets) {
        if (m.retired || !matches(m, ui.filter)) continue;
        if (shown % cols) ImGui::SameLine(0.0f, gap);
        ++shown;
        ImGui::PushID(m.id.c_str());
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton(("##matset_" + m.id).c_str(), ImVec2(tile, tile + nameH + 2.0f * s)); // (UI tests: ##matset_<id>)
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p1(p0.x + tile, p0.y + tile);
        if (ImGui::IsItemActivated()) {
            ui.selected = m.id;
            ui.pressId = m.id;
            ui.pressAt = ImGui::GetIO().MousePos;
        }
        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) applyMaterialSetTo(m.id, -1);
        {
            ui::TileLiftScope lift{ui::BeginTileLift(p0, p1)};
            dl->AddRectFilled(p0, p1, theme::u32(theme::tile), theme::rounding(4.0f * s));
            if (const ImTextureID tex = thumbs_.materialSet(m))
                dl->AddImageRounded(tex, p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, theme::rounding(4.0f * s));
            else // (being rendered: a quiet disc where the ball will be)
                dl->AddCircleFilled(ImVec2((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f), tile * 0.4f, theme::u32(theme::header));
            if (ui.selected == m.id)
                dl->AddRect(p0, p1, theme::u32(theme::accent), theme::rounding(4.0f * s), 0, 1.5f * s);
            if (worn.id == m.id) { // the active Part wears it: a check in the corner
                const float r = 7.0f * s;
                const ImVec2 c(p1.x - r - 2.0f * s, p0.y + r + 2.0f * s);
                dl->AddCircleFilled(c, r, theme::u32(theme::accent));
                ui::CentredGlyph(dl, ImGui::GetFont(), ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), IM_COL32_WHITE, ICON_LC_CHECK);
            }
        }
        if (ui.scrollToSelected && ui.selected == m.id) {
            ImGui::SetScrollHereY(0.5f);
            ui.scrollToSelected = false;
        }
        // The name under the tile, on two lines when it is wider (the tooltip has it whole).
        float y = p1.y + 1.0f * s;
        for (const std::string& line : twoLines(shownName(m), tile)) {
            const float lineW = ImGui::CalcTextSize(line.c_str()).x;
            dl->AddText(ImVec2(p0.x + std::max(0.0f, (tile - lineW) * 0.5f), y),
                        theme::u32(ui.selected == m.id ? theme::textBright : theme::text), line.c_str());
            y += ImGui::GetTextLineHeight();
        }
        if (hovered && !ui.dragging) {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(shownName(m));
            if (!m.description.empty()) ImGui::TextDisabled("%s", shownDescription(m));
            if (!m.license.empty() || !m.source.empty())
                ImGui::TextDisabled("%s%s%s", m.license.c_str(), m.license.empty() || m.source.empty() ? "" : ", ", m.source.c_str());
            ImGui::TextDisabled("%s", tr("Double-click: put it on the Part. Drag it onto a Part in the view."));
            ImGui::EndTooltip();
        }
        if (!m.builtin && ImGui::BeginPopupContextItem("##matsetctx")) {
            if (ImGui::Selectable(tr("Remove from library"))) {
                if (ui.selected == m.id) ui.selected.clear();
                const std::string id = m.id;
                ImGui::EndPopup();
                ImGui::PopID();
                runCommand("material_set", {{"action", std::string("delete")}, {"name", id}});
                return; // (the list changed)
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (!shown) ImGui::TextDisabled("%s", sets.empty() ? tr("No material sets") : tr("No set matches the search"));

    // What the buttons act on: the picked set, else the one the Part wears.
    const MaterialSet* picked = findMaterialSet(ui.selected.empty() ? worn.id : ui.selected);
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ImGui::BeginDisabled(!picked);
    if (ImGui::Button(tr("Apply to Part##matset.apply"), ImVec2(half, 0)) && picked) applyMaterialSetTo(picked->id, -1);
    ImGui::EndDisabled();
    ui::HelpText("Apply to Part", nullptr,
                 "Put the picked set on the active Part. It needs no UVs: the images are projected from three sides in "
                 "the Part's own space, so they follow it when it moves. Shows in the PBR view (switched on for you).",
                 kPath);
    ImGui::SameLine();
    ImGui::BeginDisabled(worn.empty());
    if (ImGui::Button(tr("Remove##matset.remove"), ImVec2(-1, 0))) runCommand("material_set", {{"action", std::string("remove")}});
    ImGui::EndDisabled();
    ui::HelpText("Remove material set", nullptr, "Take the set off the active Part.", kPath);

    if (worn.empty()) {
        ui.editing = false; // (the set came off mid-drag: undo or a script; nothing to put back)
        return;
    }
    // The worn set's projection, live on the Part while dragging, one undo step when let go.
    const MaterialSet* wornSet = findMaterialSet(worn.id);
    ImGui::TextDisabled(tr("On %s: %s"), active.name.c_str(), wornSet ? shownName(*wornSet) : worn.id.c_str());
    bool anyActive = false, released = false;
    auto slider = [&](const char* id, float* field, float lo, float hi, const char* fmt, ImGuiSliderFlags flags) {
        ImGui::SetNextItemWidth(-1);
        float v = *field;
        const PartMaterialSet start = active.materialSet();
        if (ui::SliderInside(id, &v, lo, hi, fmt, flags)) *field = v;
        if (ImGui::IsItemActivated()) {
            ui.editing = true;
            ui.before = start;
        }
        anyActive = anyActive || ImGui::IsItemActive();
        released = released || ImGui::IsItemDeactivated();
    };
    PartMaterialSet& live = active.editMaterialSet();
    slider("##matsettile", &live.tileScale, 0.1f, 100.0f, tr("Pattern size %.2f"), ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Pattern size", nullptr, "How far one repeat of the images spans, in scene units. Smaller: finer detail.", kPath);
    slider("##matsetrot", &live.rotation, -180.0f, 180.0f, tr("Rotation %.0f"), 0);
    ui::HelpText("Rotation", nullptr, "Turn the images on every side, in degrees.", kPath);
    slider("##matsetblend", &live.blendSharpness, 1.0f, 16.0f, tr("Blend %.1f"), 0);
    ui::HelpText("Blend", nullptr,
                 "Where the three projections meet: low blends them softly over a wide band, high keeps the band narrow.",
                 kPath);
    if (ui.editing && released && !anyActive) {
        ui.editing = false;
        const PartMaterialSet after = live;
        live = ui.before; // (the command records the change from here: one undo step)
        if (!(after == ui.before))
            runCommand("material_set", {{"action", std::string("set")},
                                        {"tile_scale", double(after.tileScale)},
                                        {"rotation", double(after.rotation)},
                                        {"blend", double(after.blendSharpness)}});
    }

    // Bake to texture: needs the Part's texture (UVs).
    const bool texture = hasTexture(doc_.mesh);
    ImGui::BeginDisabled(!texture);
    if (ImGui::Button(tr("Bake to texture##matset.bake"), ImVec2(-1, 0))) runCommand("material_set", {{"action", std::string("bake")}});
    ImGui::EndDisabled();
    if (!texture && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", tr("Needs a texture: Tool > Texture Image (UVs first)."));
    ui::HelpText("Bake to texture", nullptr,
                 "Lay the set into the Part's texture as a Fill layer (base colour, roughness, metallic, normal), so it "
                 "exports with the model and you can paint over it. The set comes off the Part. Needs UVs and a texture.",
                 kPath);
}

void App::drawMaterialSetPopups() {
    MaterialSetUi& ui = state();
    const ImGuiIO& io = ImGui::GetIO();
    const float s = uiScale_;

    // A tile dragged out of the grid follows the pointer; let go over a Part, the Part wears it.
    if (!ui.pressId.empty()) {
        const ImVec2 d(io.MousePos.x - ui.pressAt.x, io.MousePos.y - ui.pressAt.y);
        if (!ui.dragging && ImGui::IsMouseDown(ImGuiMouseButton_Left) && d.x * d.x + d.y * d.y > kDragStart * kDragStart * s * s)
            ui.dragging = true;
        const MaterialSet* m = findMaterialSet(ui.pressId);
        if (ui.dragging && m) {
            const float t = 56.0f * s;
            const ImVec2 a(io.MousePos.x - t * 0.5f, io.MousePos.y - t * 0.5f), b(a.x + t, a.y + t);
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            if (const ImTextureID tex = thumbs_.materialSet(*m)) fg->AddImage(tex, a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 230));
            else fg->AddCircleFilled(ImVec2(io.MousePos.x, io.MousePos.y), t * 0.4f, theme::u32(theme::header));
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (ui.dragging && m && canvasRect().contains(io.MousePos.x, io.MousePos.y) && !ui::FloatingWindowAt(io.MousePos) &&
                !ImGui::GetCurrentContext()->HoveredWindow) {
                const int part = pickPart(io.MousePos.x, io.MousePos.y);
                if (part >= 0) applyMaterialSetTo(m->id, part);
                else status_ = std::string(tr("Drop a material set on a Part"));
            }
            ui.pressId.clear();
            ui.dragging = false;
        }
    }

    // Import: the folder came back from the dialog; plan it and ask.
    {
        std::string folder;
        {
            std::lock_guard<std::mutex> lock(ui.chosenMutex);
            folder.swap(ui.chosen);
        }
        if (!folder.empty()) {
            ui.importFolder = folder;
            ui.plan = planMaterialImport({folder});
            const std::string name = folderName(folder);
            std::snprintf(ui.importName, sizeof ui.importName, "%s", name.c_str());
            ui.normalGreen = 0;
            ui.importOpen = true;
            ImGui::OpenPopup("##matsetimport");
        }
    }
    // A fixed width in the middle of the window: the notes wrap instead of widening it past the screen.
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // (centred every frame: its height is known only after the first)
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(480.0f * s, vp->Size.x - 32.0f * s), 0.0f), ImGuiCond_Always);
    if (ImGui::BeginPopupModal("##matsetimport", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize)) {
        ImGui::TextUnformatted(tr("Import material set"));
        ImGui::TextDisabled("%s", folderName(ui.importFolder).c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ui.importFolder.c_str());
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##matsetname", tr("Name"), ui.importName, sizeof ui.importName);
        ImGui::Spacing();
        bool hasNormal = false;
        if (ImGui::BeginTable("##matsetfiles", 2, ImGuiTableFlags_SizingStretchProp)) {
            for (const MaterialImportFile& f : ui.plan.files) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(folderName(f.path).c_str());
                ImGui::TableNextColumn();
                if (f.recognised) {
                    ImGui::TextUnformatted(tr(channelFormat(int(f.channel)).label));
                    hasNormal = hasNormal || f.channel == Channel::Normal;
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ImGui::TextWrapped("%s", f.note.c_str());
                    ImGui::PopStyleColor();
                }
            }
            ImGui::EndTable();
        }
        if (ui.plan.files.empty()) ImGui::TextDisabled("%s", tr("No PNG images in this folder."));
        if (hasNormal && ui.plan.normalGreen < 0) { // the name doesn't say which way green goes
            ImGui::TextUnformatted(tr("Normal map style"));
            ImGui::RadioButton(tr("OpenGL (green up)"), &ui.normalGreen, 0);
            ImGui::SameLine();
            ImGui::RadioButton(tr("DirectX (green down)"), &ui.normalGreen, 1);
        }
        ImGui::Spacing();
        const bool can = ui.plan.recognised() > 0 && ui.importName[0];
        ImGui::BeginDisabled(!can);
        if (ImGui::Button(tr("Import##matset.import_go"), ImVec2(120.0f * s, 0))) {
            Args args{{"action", std::string("import")}, {"path", ui.importFolder}, {"name", std::string(ui.importName)}};
            if (hasNormal && ui.plan.normalGreen < 0) args["normal_green"] = std::string(ui.normalGreen ? "down" : "up");
            runCommand("material_set", args);
            // The new set is the last of the library's with this name: pick it.
            for (const MaterialSet& m : materialSets())
                if (!m.builtin && m.name == ui.importName) {
                    ui.selected = m.id;
                    ui.scrollToSelected = true;
                }
            ui.importOpen = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##matset.import_cancel"), ImVec2(120.0f * s, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ui.importOpen = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace sf
