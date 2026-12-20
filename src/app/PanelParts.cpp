// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parts UI: the Parts panel (list with visibility toggles, inline
// rename, folders (#96), append / duplicate / delete / reorder / solo / merge / split) and
// the classic viewport gesture Alt+click to select a Part. Every action goes
// through the part_* commands (core/Parts.cpp).
#include "app/App.h"
#include "app/BooleanPreview.h"
#include "app/NativeDialog.h"
#include "io/BridgeProtocol.h"
#include "app/Demo.h"
#include "app/Theme.h"
#include "app/I18n.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include <IconsLucide.h>
#include "core/CutterPresets.h"
#include "core/FigurePose.h"
#include "core/ListAutoScroll.h"
#include "core/Units.h"
#include "core/Multires.h"
#include "app/PrimitiveIcons.h"
#include "core/PrimitiveKit.h"
#include "render/GL.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>
#include <cctype>
#include <cmath>
#include <cstring>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace sf {

namespace {

constexpr Uint64 kPartClickNs = 500000000ull; // a pen pressed longer than this isn't an Alt+click
constexpr int kListRows = 6;         // the list scrolls beyond this many Parts
// The Part list's colours; should become theme tokens (Theme.h).
// The recessed area behind the rows, a step below panelBg (the Classic look's #1c1c1f; other looks their shelf shade).
ImVec4 listWell() { return theme::classicGreys() ? theme::rgb(0x1c1c1f) : theme::shellBg; }
constexpr ImVec4 kRowSelected = theme::rgb(0xffffff, 0.09f); // the active row: lighter neutral, plus the accent bar
constexpr ImVec4 kRowHover = theme::rgb(0xffffff, 0.11f);
constexpr ImVec4 kRowPressed = theme::rgb(0xffffff, 0.14f);
constexpr ImVec4 kThumbWell = theme::rgb(0x000000, 0.22f); // behind a Part thumbnail (#43)

const SDL_DialogFileFilter kAppendFilters[] = {
    {"Models and projects", "obj;fbx;glb;gltf;ply;stl;" SF_BRIDGE_MESH_EXTS ";usda;usd;usdz;sfproj"}, {"All files", "*"}};
const SDL_DialogFileFilter kInsertFilters[] = {{"Meshes (OBJ, PLY, GLB)", "obj;ply;glb;gltf"}, {"All files", "*"}};

void SDLCALL onAppendChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    auto* req = static_cast<App::DialogRequest*>(userdata);
    req->app->queueFile(req->action, files[0]);
}

// "960", "12.3k", "1.25M": triangle counts that fit a narrow column.
std::string shortCount(size_t n) {
    char buf[32];
    if (n < 1000) std::snprintf(buf, sizeof buf, "%zu", n);
    else if (n < 100000) std::snprintf(buf, sizeof buf, "%.1fk", double(n) / 1e3);
    else if (n < 1000000) std::snprintf(buf, sizeof buf, "%.0fk", double(n) / 1e3);
    else std::snprintf(buf, sizeof buf, "%.2fM", double(n) / 1e6);
    return buf;
}

// An eye: open (almond and pupil) or closed (lower lid and lashes).
void drawEye(ImDrawList* dl, ImVec2 c, float size, bool open, ImU32 col) {
    const float w = size * 0.5f, h = size * 0.42f, t = std::max(1.0f, size * 0.09f);
    const ImVec2 l(c.x - w, c.y), r(c.x + w, c.y);
    if (open) {
        dl->AddBezierQuadratic(l, ImVec2(c.x, c.y - h * 1.6f), r, col, t);
        dl->AddBezierQuadratic(l, ImVec2(c.x, c.y + h * 1.6f), r, col, t);
        dl->AddCircleFilled(c, size * 0.2f, col);
        return;
    }
    dl->AddBezierQuadratic(l, ImVec2(c.x, c.y + h * 1.3f), r, col, t);
    for (float u : {-0.55f, 0.0f, 0.55f}) {
        const ImVec2 a(c.x + u * w, c.y + h * 0.62f * (1.0f - u * u * 0.5f));
        dl->AddLine(a, ImVec2(a.x + u * size * 0.12f, a.y + size * 0.22f), col, t);
    }
}

// Boolean mark (core/PartBoolean.h): a plus (Add), a bar (Subtract), two overlapping rings (Intersect), or a small
// ring (none).
void drawBooleanMark(ImDrawList* dl, ImVec2 c, float size, PartBoolean mode, ImU32 col) {
    const float r = size * 0.5f, t = std::max(1.0f, size * 0.14f);
    switch (mode) {
    case PartBoolean::Add:
        dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, t);
        dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), col, t);
        break;
    case PartBoolean::Subtract: dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, t); break;
    case PartBoolean::Intersect:
        dl->AddCircle(ImVec2(c.x - r * 0.38f, c.y), r * 0.62f, col, 0, t * 0.8f);
        dl->AddCircle(ImVec2(c.x + r * 0.38f, c.y), r * 0.62f, col, 0, t * 0.8f);
        break;
    default: dl->AddCircle(c, r * 0.3f, col, 0, t * 0.7f); break;
    }
}

const char* booleanLabel(PartBoolean mode) {
    switch (mode) {
    case PartBoolean::Add: return "Add";
    case PartBoolean::Subtract: return "Subtract";
    case PartBoolean::Intersect: return "Intersect";
    default: return "None";
    }
}

// Shading mark: a shaded disc (smooth) or a faceted hexagon (flat).
void drawShadeMark(ImDrawList* dl, ImVec2 c, float size, bool flat, ImU32 col) {
    const float r = size * 0.5f, t = std::max(1.0f, size * 0.11f);
    if (!flat) {
        dl->AddCircle(c, r, col, 0, t);
        dl->AddCircleFilled(ImVec2(c.x - r * 0.3f, c.y - r * 0.3f), r * 0.32f, col);
        return;
    }
    ImVec2 p[6];
    for (int k = 0; k < 6; ++k) {
        const float a = 3.14159265f / 3.0f * float(k) + 3.14159265f / 6.0f;
        p[k] = ImVec2(c.x + r * std::cos(a), c.y + r * std::sin(a));
    }
    dl->AddPolyline(p, 6, col, ImDrawFlags_Closed, t);
    dl->AddLine(c, p[1], col, t * 0.8f);
    dl->AddLine(c, p[3], col, t * 0.8f);
    dl->AddLine(c, p[5], col, t * 0.8f);
}

} // namespace

int App::pickPart(float x, float y, RayHit* out) {
    return pickPartAt(doc_, [this](float px, float py, glm::vec3& o, glm::vec3& d) { canvasRay(px, py, o, d); }, x, y, 0.0f,
                      doc_.activePart, out);
}

// The Part to select by a click: pickPart, and a thin or far Part a few points off the pointer counts (Discord, macOS:
// Alt+click often missed a Part until zoomed in close). Window points, so a Retina screen needs no scaling.
int App::pickPartNear(float x, float y, RayHit* out) {
    return pickPartAt(doc_, [this](float px, float py, glm::vec3& o, glm::vec3& d) { canvasRay(px, py, o, d); }, x, y,
                      kPartPickTolerance, doc_.activePart, out);
}

void App::partClickMove(float x, float y) {
    if (!partClickIsDrag(x - partClickX_, y - partClickY_)) return;
    // A drag, not a click: what an Alt+drag from here does on the active Part
    // (brushes ignore the others): an inverted stroke. The press is over another Part, so the view stays: the stroke
    // waits for the active Part's surface, as any press that starts off it (airStrokeTo).
    drag_ = Drag::None;
    partClickTarget_ = -1;
    partClickFrame_ = false;
    RayHit hit;
    if (previewLod_ < 0 && pick(partClickX_, partClickY_, hit)) {
        beginStroke(partClickX_, partClickY_, hit);
        if (drag_ == Drag::Stroke) strokeTo(x, y);
    } else if (previewLod_ < 0) {
        drag_ = Drag::AirStroke;
        airMask_ = false;
        airMoved_ = true;
        airX_ = partClickX_;
        airY_ = partClickY_;
        airStrokeTo(x, y);
    } else {
        drag_ = Drag::Pan;
        camera_.pan(x - partClickX_, y - partClickY_, canvasHeight());
    }
}

void App::partClickRelease() {
    // A pen pressed this long was held down to sculpt, not clicked (and Windows Ink's press-and-hold).
    const bool held = (dragFromPen_ || wintabPen_) && clickClockNs() - partClickNs_ > kPartClickNs;
    if (!held && partClickTarget_ >= 0 && partClickTarget_ < doc_.partCount()) {
        if (partClickTarget_ != doc_.activePart) {
            runCommand("part_select", {{"index", double(partClickTarget_)}});
            partSelected("Alt+click");
        }
        if (partClickFrame_) frameShown(doc_.activePart); // Shift+Alt+click: frame it too
    }
    partClickTarget_ = -1;
    partClickFrame_ = false;
}

// Every Part switch from the viewport or the list says which Part and how (an unexpected switch had users
// guessing which key they had hit).
Uint64 App::clickClockNs() const {
    return demo_ ? Uint64(double(demo_->clock()) * 1e9) : SDL_GetTicksNS(); // UI tests: the script's time
}

void App::partSelected(const char* how) {
    if (!lastCommandOk_) return;
    status_ = "Active Part: " + doc_.activePartInfo().name + " (" + how + ")";
}

// The Part-under-cursor key (Alt+Q in every input style, like Blender's Alt+Q; Discord user Ziel): the visible
// Part under the pointer becomes the one sculpted. The camera stays, and each Part keeps its own mask.
void App::sculptPartUnderCursor() {
    if (drag_ != Drag::None) return; // mid-stroke or mid-drag: switching would split it across two Parts
    const bool overCanvas = !ImGui::GetIO().WantCaptureMouse && canvasRect().contains(mouseX_, mouseY_);
    const int target = overCanvas ? pickPartNear(mouseX_, mouseY_) : -1;
    if (target < 0) {
        status_ = tr("No Part under the cursor");
        return;
    }
    if (target != doc_.activePart) {
        runCommand("part_select", {{"index", double(target)}});
        if (!lastCommandOk_) return;
    }
    char line[256];
    std::snprintf(line, sizeof line, tr("Sculpting: %s"), doc_.activePartInfo().name.c_str());
    status_ = line;
}

App::JobPart::JobPart(App& a, int index) : app(a) {
    if (index < 0 || index == app.doc_.activePart) return;
    back = app.doc_.activePartInfo().id;
    switched = true;
    app.doc_.selectPart(index);
}

App::JobPart::~JobPart() {
    if (!switched) return;
    const std::string done = app.doc_.activePartInfo().name;
    const int i = app.doc_.partIndex(back);
    if (i < 0 || i == app.doc_.activePart) return;
    app.doc_.selectPart(i);
    app.status_ += " (on " + done + "; " + app.doc_.activePartInfo().name + " stays the active Part)";
}

bool App::jobWaitsForStroke() const { return drag_ == Drag::Stroke || doc_.sculptor.strokeActive() || !dabQueue_.empty(); }

void App::updatePartThumbnails() {
    // #43: what each Part looks like now; the schedule picks at most one to render this frame, from the GPU
    // buffers syncScene just brought up to date (never a CPU render, never a re-upload: cheap on 30M+ meshes).
    std::vector<uint32_t> ids;
    ids.reserve(doc_.parts.size());
    const double now = double(SDL_GetTicksNS()) * 1e-9; // (the main loop's clock, as redrawAt_)
    for (int i = 0; i < doc_.partCount(); ++i) {
        // By mesh (Document::meshKey): linked copies (#94) show their shared mesh's one thumbnail, kept by its
        // first visible Part.
        const uint32_t mk = doc_.meshKey(i);
        if (std::find(ids.begin(), ids.end(), mk) != ids.end()) continue;
        int first = i;
        for (int k = i; k < doc_.partCount() && !doc_.parts[size_t(first)].visible; ++k)
            if (doc_.meshKey(k) == mk && doc_.parts[size_t(k)].visible) first = k;
        const Part& s = doc_.parts[size_t(first)];
        const Mesh& m = doc_.partMesh(i);
        const UndoStack& undo = doc_.partUndo(i);
        uint64_t key = undo.revision();
        for (uint64_t part : {uint64_t(m.triangleCount()), uint64_t(m.vertexCount()), uint64_t(s.visible),
                              uint64_t(s.shading), uint64_t(renderSettings_.litsphere + 1), uint64_t(renderSettings_.showVertexPaint)})
            key = key * 1099511628211ull ^ part;
        partThumbSchedule_.observe(mk, key, now);
        ids.push_back(mk);
    }
    for (uint32_t gone : partThumbSchedule_.keepOnly(ids))
        if (auto it = partThumbs_.find(gone); it != partThumbs_.end()) {
            gl::DeleteTextures(1, &it->second);
            partThumbs_.erase(it);
        }
    const bool busy = drag_ != Drag::None || strokeFinishing_ || solverBusy() || doc_.sculptor.strokeActive();
    uint32_t id = 0;
    double wakeAt = 0.0;
    if (partThumbSchedule_.due(now, busy, id, wakeAt)) {
        constexpr int kPixels = 96; // shown at about 34 px: crisp on HiDPI
        std::vector<uint8_t> rgba;
        std::string error;
        if (renderer_.renderPartThumbnail(id, 30.0f, -15.0f, kPixels, renderSettings_, rgba, error)) {
            unsigned& tex = partThumbs_[id];
            if (!tex) gl::GenTextures(1, &tex);
            gl::BindTexture(GL_TEXTURE_2D, tex);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
            gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), kPixels, kPixels, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
            gl::BindTexture(GL_TEXTURE_2D, 0);
        }
        partThumbSchedule_.rendered(id); // (one that couldn't render, e.g. hidden before its first upload, waits for a change)
        uint32_t next = 0;
        if (partThumbSchedule_.due(now, busy, next, wakeAt)) wakeAt = now; // another waiting: the next frame
    }
    if (wakeAt > 0.0) redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, wakeAt) : wakeAt;
}

void App::clearPartThumbnails() {
    for (auto& [id, tex] : partThumbs_) gl::DeleteTextures(1, &tex);
    partThumbs_.clear();
    partThumbSchedule_.keepOnly({});
}

void App::drawPartsContents() {
    partPanelShown_ = true; // its thumbnails keep up while it shows (updatePartThumbnails)
    const float scale = uiScale_;
    const int count = doc_.partCount();
    const int active = doc_.activePart;
    const ImGuiStyle& style = ImGui::GetStyle();
    {   // A finger or the pen starts a Part drag only after resting 0.5 s: one that moved first is scrolling the list.
        const ImGuiIO& io = ImGui::GetIO();
        // (Measured from where the pointer is 0.1 s into the press: a pen's first move can land a frame after its press.)
        if (!io.MouseDown[0]) partPressMoved_ = partPressSet_ = false;
        else if (!partPressSet_ && io.MouseDownDuration[0] >= 0.1f) partPressSet_ = true, partPressAt_ = io.MousePos;
        else if (partPressSet_ && io.MouseDownDuration[0] < 0.5f) {
            const float dx = io.MousePos.x - partPressAt_.x, dy = io.MousePos.y - partPressAt_.y;
            if (dx * dx + dy * dy > 64.0f * scale * scale) partPressMoved_ = true;
        }
    }

    // The ticked Parts (Ctrl/Shift+click) belong to the active Part they were made with: a pick elsewhere starts over.
    if (!partMarked_.empty() && partMarkedFor_ != doc_.activePartInfo().id) partMarked_.clear();
    partMarked_.erase(std::remove_if(partMarked_.begin(), partMarked_.end(), [&](uint32_t id) { return doc_.partIndex(id) < 0; }),
                      partMarked_.end());
    if (partAnchor_ && partMarkedFor_ != doc_.activePartInfo().id && partAnchor_ != doc_.activePartInfo().id) partAnchor_ = 0;

    // The list: name, levels, triangles, shading, eye. Row actions run after the loop (they change the list).
    bool rowClicked = false; // a row was clicked this frame: the list scrolls for nothing
    int selectIndex = -1, shadeIndex = -1, deleteIndex = -1, duplicateIndex = -1, renameIndex = -1, soloIndex = -1;
    std::vector<int> shownOrder; // the Parts the list shows, top to bottom (what a Shift+click range runs over)
    struct EyeRow { int part; float y0, y1; };
    std::vector<EyeRow> eyeRows; // each shown Part row's eye, top to bottom (the drag works out the rows it passed)
    int linkIndex = -1, uniqueIndex = -1; // Linked Duplicate / Make Unique from the right-click menu
    std::pair<int, int> mirrorCopy{-1, 0}; // Mirror Copy (Part, axis) from the right-click menu
    int booleanIndex = -1; // a Part's Boolean picked (its mark's menu, or the right-click menu)
    PartBoolean booleanMode = PartBoolean::None;
    std::string renameTo;
    // Folders (#96): pending actions on one, by name; a Part put into a folder ("" = out of its folder).
    PartFolderActions fa;
    int newFolderPart = -1;
    std::vector<int> newFolderMore; // the other Parts the new folder takes (the selection)
    // What the list shows, top to bottom: each folder's header where its first Part is, then (open) its Parts;
    // empty folders last.
    struct Row {
        int part = -1, folder = -1; // folder: the header (part < 0) or the folder this Part is in
    };
    std::vector<Row> rows;
    {
        std::vector<char> listed(doc_.partFolders.size(), 0);
        for (int i = 0; i < count; ++i) {
            const int f = doc_.partFolderIndex(doc_.parts[size_t(i)].folder);
            if (f < 0) {
                rows.push_back({i, -1});
                continue;
            }
            if (listed[size_t(f)]) continue;
            listed[size_t(f)] = 1;
            rows.push_back({-1, f});
            if (doc_.partFolders[size_t(f)].collapsed) continue;
            for (int k = i; k < count; ++k)
                if (doc_.parts[size_t(k)].folder == doc_.partFolders[size_t(f)].id) rows.push_back({k, f});
        }
        for (size_t f = 0; f < listed.size(); ++f)
            if (!listed[f]) rows.push_back({-1, int(f)});
    }
    for (const Row& row : rows)
        if (row.part >= 0) shownOrder.push_back(row.part);
    const ImVec2 cellPad(6.0f * scale, 4.0f * scale);
    // Each row starts with the Part's thumbnail (#43); the text is centred on its height.
    const float thumb = 30.0f * scale, lineH = ImGui::GetTextLineHeight();
    const float innerH = std::max(lineH, thumb), textDy = (innerH - lineH) * 0.5f;
    const float rowH = innerH + 2.0f * cellPad.y;
    const float folderH = lineH + 2.0f * cellPad.y + 2.0f * scale;
    const float indent = 14.0f * scale; // a folder's Parts, under its header
    float listH = 2.0f;
    for (size_t r = 0; r < rows.size() && r < size_t(kListRows); ++r) listH += rows[r].part < 0 ? folderH : rowH;
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, cellPad);
    // The list sits in a recessed well, no outline. The active row is a lighter neutral with the accent only as the
    // 2 px bar at its left edge (docs/ui-design.md §10), so it doesn't read as a dimmed orange fill.
    {
        const ImVec2 w0 = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(w0, ImVec2(w0.x + ImGui::GetContentRegionAvail().x, w0.y + listH),
                                                  ImGui::ColorConvertFloat4ToU32(listWell()), style.FrameRounding);
    }
    ImGui::PushStyleColor(ImGuiCol_Header, kRowSelected);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, kRowHover);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, kRowPressed);
    if (ImGui::BeginTable("##parts", 6, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX, ImVec2(-1, listH))) {
        const float eyeW = ImGui::GetTextLineHeight() * 1.2f;
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
        // Subdivision levels lists them ("Level 3/5"); empty for meshes without levels.
        bool anyLevels = false;
        for (int i = 0; i < count && !anyLevels; ++i) anyLevels = subdivLevelCount(doc_.partMesh(i)) > 0;
        ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthFixed, anyLevels ? ImGui::CalcTextSize("Level 8/8").x : 0.0f);
        ImGui::TableSetupColumn("tris", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("0.00M").x);
        ImGui::TableSetupColumn("boolean", ImGuiTableColumnFlags_WidthFixed, eyeW);
        ImGui::TableSetupColumn("shade", ImGuiTableColumnFlags_WidthFixed, eyeW);
        ImGui::TableSetupColumn("eye", ImGuiTableColumnFlags_WidthFixed, eyeW);
        partsScrollY_ = ImGui::GetScrollY(); // (for --ui-test: parts_scroll_y)
        // A Part dropped on a row: into that folder, or (on a Part outside folders) out of its folder.
        for (const Row& row : rows) {
            if (row.part < 0) {
                drawPartFolderRow(row.folder, folderH, cellPad, fa);
                continue;
            }
            const int i = row.part;
            const Part& s = doc_.parts[size_t(i)];
            const bool isActive = i == active;
            ImGui::PushID(int(s.id));
            ImGui::TableNextRow(ImGuiTableRowFlags_None, rowH);
            ImGui::TableSetColumnIndex(0);
            if (row.folder >= 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
            const ImVec2 thumbAt = ImGui::GetCursorScreenPos();
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + thumb + 6.0f * scale);
            if (renamingPart_ == s.id) {
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
                ImGui::SetNextItemWidth(-1);
                if (focusRename_) {
                    ImGui::SetKeyboardFocusHere();
                    focusRename_ = false;
                }
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, 0.0f));
                const bool enter = ImGui::InputText("##rename", renameBuffer_, sizeof renameBuffer_,
                                                    ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopStyleVar();
                if (enter || (ImGui::IsItemDeactivatedAfterEdit() && !ImGui::IsKeyPressed(ImGuiKey_Escape))) {
                    renameTo = renameBuffer_;
                    renameIndex = i;
                    renamingPart_ = 0;
                } else if (ImGui::IsItemDeactivated()) {
                    renamingPart_ = 0; // Escape or clicked away without a change
                }
            } else {
                if (!s.visible) ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
                ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
                // (Pressed itself, not through the shade mark or eye over it: two quick clicks on those aren't a
                // double-click on the row, so they don't start a rename.)
                const ImGuiSelectableFlags rowFlags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap |
                                                      ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoAutoClosePopups;
                const bool marked = partIsMarked(s.id);
                const bool rowPressed = ImGui::Selectable(s.name.c_str(), isActive || marked, rowFlags, ImVec2(0.0f, innerH));
                const SDL_Keymod mods = keyMods();
                const bool ctrlDown = (mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shiftDown = (mods & SDL_KMOD_SHIFT) != 0;
                if (rowPressed && ctrlDown && shiftDown) { // Ctrl+Shift+click: Solo this Part (again: the others come back)
                    soloIndex = i;
                    rowClicked = true;
                } else if (rowPressed && shiftDown) { // Shift+click: the range from the last row clicked, to this one
                    const auto at = [&](uint32_t id) { return int(std::find_if(shownOrder.begin(), shownOrder.end(), [&](int k) { return doc_.parts[size_t(k)].id == id; }) - shownOrder.begin()); };
                    const uint32_t from = partAnchor_ ? partAnchor_ : doc_.activePartInfo().id;
                    int a = at(from);
                    if (a >= int(shownOrder.size())) a = at(doc_.activePartInfo().id); // (its row is folded away: from the active Part)
                    const int b = at(s.id);
                    partMarked_.clear();
                    if (a < int(shownOrder.size())) {
                        partAnchor_ = doc_.parts[size_t(shownOrder[size_t(a)])].id;
                        for (int k = std::min(a, b); k <= std::max(a, b); ++k)
                            if (shownOrder[size_t(k)] != doc_.activePart) partMarked_.push_back(doc_.parts[size_t(shownOrder[size_t(k)])].id);
                        partMarkedFor_ = doc_.activePartInfo().id;
                    }
                } else if (rowPressed && ctrlDown && !isActive) { // Ctrl+click ticks a Part to go with the active one (copy, drag, folder)
                    if (marked) partMarked_.erase(std::find(partMarked_.begin(), partMarked_.end(), s.id));
                    else partMarked_.push_back(s.id);
                    partAnchor_ = s.id;
                    partMarkedFor_ = doc_.activePartInfo().id;
                } else if (rowPressed && !isActive) {
                    selectIndex = i;
                    partMarked_.clear();
                    partAnchor_ = s.id;
                    listedActivePart_ = s.id; // a click on a row never scrolls the list (the row is already under the pointer)
                    rowClicked = true;        // (nor to the old active Part, if its row is below this one and out of view this frame)
                }
                if (rowPressed && isActive && !ctrlDown && !shiftDown) partMarked_.clear(), partAnchor_ = s.id; // a plain click on the active row
                ImGui::PopStyleVar();
                if (!s.visible) ImGui::PopStyleColor();
                // #96: drag a Part onto a folder, or between rows to put it there. A finger or the pen starts the drag
                // after a half-second hold (a quicker touch is a tap or a scroll).
                const bool holdOk = !ui::PointerIsFingerOrPen() || (!partPressMoved_ && ImGui::GetIO().MouseDownDuration[0] >= 0.5f);
                if (holdOk && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
                    // The payload: this row's id, then the others selected with it (Shift/Ctrl+click), when it is one of them.
                    std::vector<uint32_t> carried{s.id};
                    const std::vector<int> selected = partSelection(i);
                    for (int k : selected)
                        if (k != i) carried.push_back(doc_.parts[size_t(k)].id);
                    ImGui::SetDragDropPayload("SF_PART", carried.data(), carried.size() * sizeof(uint32_t));
                    char text[256];
                    if (!partDragHint_.empty()) std::snprintf(text, sizeof text, "%s", partDragHint_.c_str());
                    else if (carried.size() > 1) std::snprintf(text, sizeof text, tr("Drag %d Parts between rows to move them, onto a folder to put them inside"), int(carried.size()));
                    else std::snprintf(text, sizeof text, "%s", tr("Drag between rows to move it, onto a folder to put it inside"));
                    partDragHint_.clear();
                    // Our own tooltip: left of the pointer, so it never covers the row's name (right of it where there is no room).
                    const ImVec2 mouse = ImGui::GetMousePos();
                    const float w = ImGui::CalcTextSize(text).x + 2.0f * style.WindowPadding.x;
                    const bool left = mouse.x - 24.0f * scale - w > 0.0f; // (off the rows: the list is usually at the screen's right edge)
                    ImGui::SetNextWindowPos(ImVec2(mouse.x + (left ? -24.0f : 24.0f) * scale, mouse.y - 10.0f * scale), ImGuiCond_Always, ImVec2(left ? 1.0f : 0.0f, 0.0f));
                    if (ImGui::BeginTooltip()) {
                        ImGui::TextUnformatted(text);
                        ImGui::EndTooltip();
                    }
                    ImGui::EndDragDropSource();
                }
                partReorderTarget(i, fa);
                if (isActive) {
                    const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
                    const float x = ImGui::TableGetCellBgRect(ImGui::GetCurrentTable(), 0).Min.x;
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, r0.y), ImVec2(x + 2.0f * scale, r1.y),
                                                              theme::u32(theme::accent));
                }
                if (rowPressed && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !ctrlDown && !shiftDown) { // (Shift/Ctrl clicks never rename)
                    renamingPart_ = s.id;
                    focusRename_ = true;
                    std::snprintf(renameBuffer_, sizeof renameBuffer_, "%s", s.name.c_str());
                }
                const int links = doc_.linkCount(i);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                    char linked[96] = "";
                    if (links > 1) std::snprintf(linked, sizeof linked, tr("\nLinked: %d Parts share this mesh"), links);
                    std::string more = linked;
                    if (!s.ai.empty()) { // the AI provenance tag (core/AiProvenance.h): model, host, date, pass
                        char ai[256];
                        std::snprintf(ai, sizeof ai, tr("AI: %s"), ui::AiProvenanceText(s.ai).c_str());
                        more += std::string("\n") + ai;
                    }
                    ImGui::BeginTooltip();
                    ImGui::Text(tr("%s\n%zu vertices, %zu triangles%s%s%s\nClick to select, double-click to rename"),
                                s.name.c_str(), doc_.partMesh(i).vertexCount(), doc_.partMesh(i).triangleCount(),
                                subdivLevelCount(doc_.partMesh(i)) ? ", " : "",
                                subdivLevelText(doc_.partMesh(i)).c_str(), more.c_str());
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
                    ImGui::TextDisabled("%s", tr("Shift+click: a range. Ctrl+click: add or remove. Ctrl+Shift+click: Solo (again: show all). Drag the selection to move it."));
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
                if (ImGui::BeginPopupContextItem("##row")) {
                    ImGui::TextDisabled("%s", s.name.c_str());
                    if (ImGui::MenuItem(tr("Rename"))) {
                        renamingPart_ = s.id;
                        focusRename_ = true;
                        std::snprintf(renameBuffer_, sizeof renameBuffer_, "%s", s.name.c_str());
                    }
                    if (ImGui::MenuItem(tr("Duplicate"), actions_.shortcutText("part.duplicate").c_str())) duplicateIndex = i;
                    if (!isActive && ImGui::MenuItem(tr("Duplicate together"), nullptr, marked)) { // (touch and pen: no Ctrl+click)
                        if (marked) partMarked_.erase(std::find(partMarked_.begin(), partMarked_.end(), s.id));
                        else partMarked_.push_back(s.id), partMarkedFor_ = doc_.activePartInfo().id;
                        partAnchor_ = s.id;
                    }
                    if (!isActive && ImGui::MenuItem(tr("Select up to here"))) { // (touch and pen: no Shift+click)
                        const auto at = [&](uint32_t id) { return int(std::find_if(shownOrder.begin(), shownOrder.end(), [&](int k) { return doc_.parts[size_t(k)].id == id; }) - shownOrder.begin()); };
                        const int a = at(partAnchor_ ? partAnchor_ : doc_.activePartInfo().id), b = at(s.id);
                        partMarked_.clear();
                        if (a < int(shownOrder.size()))
                            for (int k = std::min(a, b); k <= std::max(a, b); ++k)
                                if (shownOrder[size_t(k)] != doc_.activePart) partMarked_.push_back(doc_.parts[size_t(shownOrder[size_t(k)])].id);
                        partMarkedFor_ = doc_.activePartInfo().id;
                    }
                    if (ImGui::BeginMenu(tr("Folder"))) {
                        const std::vector<int> picked = partSelection(i); // (the selection when this row is part of it)
                        if (ImGui::MenuItem(tr("New folder"))) {
                            newFolderPart = i;
                            newFolderMore = picked;
                        }
                        if (!doc_.partFolders.empty()) ImGui::Separator();
                        for (const PartFolder& f : doc_.partFolders)
                            if (ImGui::MenuItem((f.name + "##to folder").c_str(), nullptr, s.folder == f.id && picked.size() < 2) &&
                                (s.folder != f.id || picked.size() > 1)) {
                                fa.part = i;
                                fa.parts = picked;
                                fa.partTo = f.name;
                            }
                        bool inFolder = s.folder != 0;
                        for (int k : picked) inFolder |= doc_.parts[size_t(k)].folder != 0;
                        if (inFolder) {
                            ImGui::Separator();
                            if (ImGui::MenuItem(tr("Out of the folder"))) {
                                fa.part = i;
                                fa.parts = picked;
                                fa.partTo.clear();
                            }
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::BeginMenu(tr("Boolean"))) {
                        for (PartBoolean m : {PartBoolean::None, PartBoolean::Add, PartBoolean::Subtract, PartBoolean::Intersect})
                            if (ImGui::MenuItem(tr(booleanLabel(m)), nullptr, s.boolean == m) && s.boolean != m) {
                                booleanIndex = i;
                                booleanMode = m;
                            }
                        ImGui::EndMenu();
                    }
                    if (ImGui::MenuItem(tr("Linked Duplicate"))) linkIndex = i;
                    if (ImGui::BeginMenu(tr("Mirror Copy"))) {
                        for (int a = 0; a < 3; ++a) {
                            const std::string axisText(1, char('X' + a));
                            char planeText[64];
                            std::snprintf(planeText, sizeof planeText, tr("%s plane"), axisText.c_str());
                            if (ImGui::MenuItem(planeText)) mirrorCopy = {i, a};
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::MenuItem(tr("Make Unique"), nullptr, false, links > 1)) uniqueIndex = i;
                    if (ImGui::MenuItem(tr("Delete..."), nullptr, false, count > 1)) deleteIndex = i;
                    ImGui::EndPopup();
                }
                if (isActive && listedActivePart_ != s.id && !rowClicked) {
                    // Chosen from outside the list (viewport pick, Alt+click, keys): scroll the least that shows it.
                    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
                    listedActivePart_ = s.id;
                }
            }
            {
                // The thumbnail, or a quiet placeholder until it's rendered (updatePartThumbnails).
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 t1(thumbAt.x + thumb, thumbAt.y + thumb);
                dl->AddRectFilled(thumbAt, t1, ImGui::ColorConvertFloat4ToU32(kThumbWell), theme::rounding(3.0f * scale));
                const auto tex = partThumbs_.find(doc_.meshKey(i));
                if (tex != partThumbs_.end() && tex->second)
                    dl->AddImageRounded(ImTextureID(uintptr_t(tex->second)), thumbAt, t1, ImVec2(0, 0), ImVec2(1, 1),
                                        IM_COL32(255, 255, 255, s.visible ? 255 : 110), theme::rounding(3.0f * scale));
                else
                    dl->AddCircle(ImVec2(thumbAt.x + thumb * 0.5f, thumbAt.y + thumb * 0.5f), thumb * 0.28f,
                                  ImGui::GetColorU32(style.Colors[ImGuiCol_TextDisabled]), 0, 1.0f * scale);
                // Linked copies (#94): a chain and the count on the thumbnail's corner, so a Part's name keeps the whole name
                // column (the badge used to sit at the name's end and print over it: member report, "Sphere 2 link" + badge).
                if (const int links = doc_.linkCount(i); links > 1) {
                    const std::string badge = std::string(ICON_LC_LINK) + std::to_string(links);
                    const float fs = ImGui::GetFontSize() * 0.75f;
                    const ImVec2 bs = ImGui::GetFont()->CalcTextSizeA(fs, 1e9f, 0.0f, badge.c_str());
                    const ImVec2 b1(t1.x + 1.0f * scale, t1.y + 1.0f * scale), b0(b1.x - bs.x - 6.0f * scale, b1.y - bs.y - 2.0f * scale);
                    dl->AddRectFilled(b0, b1, IM_COL32(18, 18, 20, 225), theme::rounding(3.0f * scale));
                    dl->AddText(ImGui::GetFont(), fs, ImVec2(b0.x + 3.0f * scale, b0.y + 1.0f * scale),
                                isActive ? ImGui::ColorConvertFloat4ToU32(theme::accent) : IM_COL32(226, 226, 232, 255), badge.c_str()); // (light on the dark chip in every theme)
                }
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
            if (const std::string levelText = subdivLevelText(doc_.partMesh(i)); !levelText.empty()) {
                ImVec4 col = style.Colors[isActive ? ImGuiCol_Text : ImGuiCol_TextDisabled];
                if (isActive) col.w *= 0.75f;
                ImGui::TextColored(col, "%s", levelText.c_str());
            }
            ImGui::TableSetColumnIndex(2);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
            const std::string tris = shortCount(doc_.partMesh(i).triangleCount());
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(tris.c_str()).x);
            ImVec4 trisCol = style.Colors[isActive ? ImGuiCol_Text : ImGuiCol_TextDisabled];
            if (isActive) trisCol.w *= 0.75f; // readable on the highlight
            ImGui::TextColored(trisCol, "%s", tris.c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
            {
                // How this Part takes part in the scene's Boolean: click for None / Add / Subtract / Intersect.
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const ImVec2 size(ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight());
                if (ImGui::InvisibleButton(("##boolean " + s.name).c_str(), size)) ImGui::OpenPopup("##boolean menu");
                const bool hovered = ImGui::IsItemHovered();
                if (hovered)
                    ImGui::SetTooltip(s.boolean == PartBoolean::None ? tr("%s: no Boolean. Click to add, subtract or intersect it")
                                                                     : tr("%s: Boolean %s. Click to change"),
                                      s.name.c_str(), tr(booleanLabel(s.boolean)));
                const ImU32 col = ImGui::GetColorU32(hovered                         ? style.Colors[ImGuiCol_ButtonHovered]
                                                     : s.boolean != PartBoolean::None ? style.Colors[ImGuiCol_Text]
                                                                                      : style.Colors[ImGuiCol_TextDisabled]);
                drawBooleanMark(ImGui::GetWindowDrawList(), ImVec2(at.x + size.x * 0.5f, at.y + size.y * 0.5f),
                                ImGui::GetTextLineHeight() * 0.62f, s.boolean, col);
                if (ImGui::BeginPopup("##boolean menu")) {
                    ImGui::TextDisabled("%s", tr("Boolean"));
                    for (PartBoolean m : {PartBoolean::None, PartBoolean::Add, PartBoolean::Subtract, PartBoolean::Intersect})
                        if (ImGui::MenuItem(tr(booleanLabel(m)), nullptr, s.boolean == m) && s.boolean != m) {
                            booleanIndex = i;
                            booleanMode = m;
                        }
                    ImGui::EndPopup();
                }
            }
            ImGui::TableSetColumnIndex(4);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
            {
                // Smooth / flat shading of this Part: click cycles Scene -> Smooth -> Flat (part_shading).
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const ImVec2 size(ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight());
                if (ImGui::InvisibleButton(("##shade " + s.name).c_str(), size)) shadeIndex = i;
                const bool hovered = ImGui::IsItemHovered();
                const bool flat = s.shading == Shading::Flat || (s.shading == Shading::Default && renderSettings_.flatShading);
                if (hovered)
                    ImGui::SetTooltip(tr(s.shading == Shading::Default ? "%s: shading as the scene (%s). Click: Smooth"
                                         : s.shading == Shading::Smooth ? "%s: smooth shading. Click: Flat"
                                                                        : "%s: flat shading. Click: as the scene"),
                                      s.name.c_str(), tr(renderSettings_.flatShading ? "flat" : "smooth"));
                const ImU32 col = ImGui::GetColorU32(hovered                       ? style.Colors[ImGuiCol_ButtonHovered]
                                                     : s.shading != Shading::Default ? style.Colors[ImGuiCol_Text]
                                                                                     : style.Colors[ImGuiCol_TextDisabled]);
                drawShadeMark(ImGui::GetWindowDrawList(), ImVec2(at.x + size.x * 0.5f, at.y + size.y * 0.5f),
                              ImGui::GetTextLineHeight() * 0.7f, flat, col);
            }
            ImGui::TableSetColumnIndex(5);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
            const ImVec2 eyePos = ImGui::GetCursorScreenPos();
            const ImVec2 eyeSize(ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight());
            ImGui::InvisibleButton(("##eye " + s.name).c_str(), eyeSize);
            const bool eyeHovered = ImGui::IsItemHovered();
            eyeRows.push_back({i, ImGui::GetItemRectMin().y, ImGui::GetItemRectMax().y});
            if (ImGui::IsItemActivated() && partEyeFrom_ < 0) { // pressed: a click, or the start of a drag down / up the column
                partEyeFrom_ = i, partEyeTarget_ = !s.visible, partEyeLongPressed_ = false, partEyeMoved_ = false, partEyeAlt_ = (keyMods() & SDL_KMOD_ALT) != 0;
                partEyeSet_.assign(1, i);
            }
            const bool dragging = partEyeFrom_ >= 0 && partEyeSet_.size() > 1;
            const bool inDrag = dragging && std::find(partEyeSet_.begin(), partEyeSet_.end(), i) != partEyeSet_.end();
            const bool shownNow = inDrag ? partEyeTarget_ : s.visible; // the drag's preview
            if (eyeHovered && !dragging)
                ImGui::SetTooltip(tr(s.visible ? "Hide %s\nAlt+click: show only this Part. Drag down or up to hide or show several."
                                               : "Show %s\nAlt+click: show only this Part. Drag down or up to hide or show several."),
                                  s.name.c_str());
            const ImU32 eyeCol = ImGui::GetColorU32(inDrag      ? style.Colors[ImGuiCol_Text] // (the eye's shape says what the drag sets)
                                                    : eyeHovered ? style.Colors[ImGuiCol_ButtonHovered]
                                                    : shownNow ? style.Colors[ImGuiCol_Text]
                                                               : style.Colors[ImGuiCol_TextDisabled]);
            drawEye(ImGui::GetWindowDrawList(), ImVec2(eyePos.x + eyeSize.x * 0.5f, eyePos.y + eyeSize.y * 0.5f),
                    ImGui::GetTextLineHeight() * 0.8f, shownNow, eyeCol);
            ImGui::PopID();
        }
        // A Part dragged to the list's top or bottom edge scrolls it by itself, faster the closer the pointer is to the edge
        // (and past it); mouse, pen and touch drags alike (all of them are this drag).
        if (const ImGuiPayload* dp = ImGui::GetDragDropPayload(); dp && dp->IsDataType("SF_PART") && ImGui::GetScrollMaxY() > 0.0f) {
            const ImGuiIO& io = ImGui::GetIO();
            const ImVec2 w0 = ImGui::GetWindowPos();
            const float w1x = w0.x + ImGui::GetWindowWidth(), w1y = w0.y + ImGui::GetWindowHeight();
            const float edge = std::min(rowH * 1.1f, 0.4f * (w1y - w0.y));
            if (io.MousePos.x >= w0.x - 2.0f * edge && io.MousePos.x <= w1x + 2.0f * edge) { // (over the list's column, a little past it)
                const float up = listAutoScrollSpeed(io.MousePos.y - w0.y, edge), down = listAutoScrollSpeed(w1y - io.MousePos.y, edge);
                const float speed = (down > 0.0f ? down : 0.0f) - (up > 0.0f ? up : 0.0f);
                if (speed != 0.0f) {
                    ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + speed * scale * std::min(io.DeltaTime, 0.05f), 0.0f, ImGui::GetScrollMaxY()));
                    const double now = double(SDL_GetTicksNS()) * 1e-9; // (a still pointer sends no events: keep drawing while it scrolls)
                    redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, now + 0.016) : now + 0.016;
                }
            }
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();

    if (renameIndex >= 0 && !renameTo.empty() && renameTo != doc_.parts[size_t(renameIndex)].name)
        runCommand("part_rename", {{"index", double(renameIndex)}, {"to", renameTo}});
    if (selectIndex >= 0) {
        runCommand("part_select", {{"index", double(selectIndex)}});
        partSelected("Parts list");
    }
    if (soloIndex >= 0) { // Ctrl+Shift+click on a row: it becomes the active Part, shown alone (the eye's Alt+click, from the row)
        if (soloIndex != doc_.activePart) {
            runCommand("part_select", {{"index", double(soloIndex)}});
            partSelected("Solo");
        }
        runCommand("part_solo", {{"index", double(doc_.activePart)}});
        partMarked_.clear();
    }
    if (partEyeFrom_ >= 0) { // the eye column: click, Alt+click (show only), drag (set a run), rest (finger / pen menu)
        const ImGuiIO& io = ImGui::GetIO();
        const auto rowOf = [&](int part) {
            for (size_t k = 0; k < eyeRows.size(); ++k)
                if (eyeRows[k].part == part) return int(k);
            return -1;
        };
        const int from = rowOf(partEyeFrom_);
        if (from < 0) { // its row went away (list changed under the press)
            partEyeFrom_ = -1, partEyeSet_.clear();
        } else if (io.MouseDown[0]) {
            if (!partEyeLongPressed_) {
                // The row nearest the pointer (rows are taller than their eye: the gaps between belong to a row too,
                // at any UI scale), so above or below the list is its first or last.
                int to = from;
                float best = 1e30f;
                for (size_t k = 0; k < eyeRows.size(); ++k) {
                    const float d = std::fabs(io.MousePos.y - 0.5f * (eyeRows[k].y0 + eyeRows[k].y1));
                    if (d < best) best = d, to = int(k);
                }
                const float dx = io.MousePos.x - io.MouseClickedPos[0].x, dy = io.MousePos.y - io.MouseClickedPos[0].y;
                if (dx * dx + dy * dy > 36.0f * scale * scale) partEyeMoved_ = true; // a drag, never a rest
                partEyeSet_.clear();
                for (int k = std::min(from, to); k <= std::max(from, to); ++k) partEyeSet_.push_back(eyeRows[size_t(k)].part);
                if (from > to) std::reverse(partEyeSet_.begin(), partEyeSet_.end());
                if (partEyeSet_.size() == 1 && !partEyeMoved_ && !partEyeAlt_ && ui::PointerIsFingerOrPen() && io.MouseDownDuration[0] >= 0.5f) {
                    partEyeLongPressed_ = true; // a finger or pen resting on the eye: Show only this / Show all
                    partEyeMenu_ = partEyeFrom_;
                    ImGui::OpenPopup("##parteyemenu");
                }
            }
        } else { // released
            const std::vector<int> set = partEyeSet_;
            const int part = partEyeFrom_;
            const bool longPressed = partEyeLongPressed_;
            partEyeFrom_ = -1, partEyeSet_.clear(), partEyeLongPressed_ = false;
            if (longPressed) {
            } else if (set.size() > 1) {
                std::string list;
                for (int p : set) list += (list.empty() ? "" : ",") + std::to_string(p);
                runCommand("part_visibility_set", {{"indices", list}, {"visible", partEyeTarget_}});
            } else if (partEyeAlt_) {
                runCommand("part_solo", {{"index", double(part)}});
            } else {
                runCommand("part_visibility", {{"index", double(part)}});
            }
        }
    }
    if (ImGui::BeginPopup("##parteyemenu")) { // a finger or pen resting on an eye
        const int p = partEyeMenu_;
        if (p >= 0 && p < doc_.partCount()) {
            if (ImGui::MenuItem(tr("Show only this"))) runCommand("part_solo", {{"index", double(p)}});
            if (ImGui::MenuItem(tr("Show all"))) runCommand("part_show_all");
        }
        ImGui::EndPopup();
    }
    if (shadeIndex >= 0) {
        const Shading now = doc_.parts[size_t(shadeIndex)].shading;
        const Shading next = now == Shading::Default ? Shading::Smooth : now == Shading::Smooth ? Shading::Flat : Shading::Default;
        runCommand("part_shading", {{"index", double(shadeIndex)}, {"mode", std::string(shadingName(next))}});
    }
    if (duplicateIndex >= 0) duplicateParts(duplicateIndex);
    if (booleanIndex >= 0)
        runCommand("part_boolean", {{"index", double(booleanIndex)}, {"mode", std::string(partBooleanName(booleanMode))}});
    const auto indexList = [](const std::vector<int>& which) {
        std::string list;
        for (int k : which) list += (list.empty() ? "" : ",") + std::to_string(k);
        return list;
    };
    if (newFolderPart >= 0) {
        runCommand("part_folder_new", {{"index", double(newFolderPart)}});
        const std::string made = doc_.partFolders.empty() ? std::string() : doc_.partFolders.back().name;
        if (lastCommandOk_ && newFolderMore.size() > 1 && !made.empty()) // the whole selection goes in
            runCommand("part_set_folder", {{"indices", indexList(newFolderMore)}, {"folder", made}});
        startFolderRename();
    }
    if (fa.part >= 0 && fa.parts.size() < 2) fa.parts = {fa.part};
    if (fa.part >= 0 && fa.reorderTo >= 0) {
        if (fa.parts.size() > 1)
            runCommand("part_reorder", {{"indices", indexList(fa.parts)}, {"target", double(fa.reorderTo)}, {"below", fa.reorderBelow}});
        else
            runCommand("part_reorder", {{"index", double(fa.part)}, {"target", double(fa.reorderTo)}, {"below", fa.reorderBelow}});
    } else if (fa.part >= 0 && fa.parts.size() > 1) {
        runCommand("part_set_folder", {{"indices", indexList(fa.parts)}, {"folder", fa.partTo}});
    } else if (fa.part >= 0 && fa.partTo != partFolderName(doc_.parts[size_t(fa.part)].folder))
        runCommand("part_set_folder", {{"index", double(fa.part)}, {"folder", fa.partTo}});
    if (!fa.toggle.empty()) runCommand("part_folder_visibility", {{"folder", fa.toggle}});
    if (!fa.duplicate.empty()) runCommand("part_duplicate", {{"folder", fa.duplicate}});
    if (!fa.collapse.empty()) runCommand("part_folder_collapse", {{"folder", fa.collapse}});
    if (!fa.rename.empty() && !fa.renameTo.empty() && fa.renameTo != fa.rename)
        runCommand("part_folder_rename", {{"folder", fa.rename}, {"to", fa.renameTo}});
    if (!fa.remove.empty()) runCommand("part_folder_delete", {{"folder", fa.remove}});
    if (!fa.gizmo.empty()) {
        // Move the whole folder: one of its Parts active, the gizmo's Folder option on, Move.
        const int f = doc_.findPartFolder(fa.gizmo);
        if (f >= 0 && doc_.activePartInfo().folder != doc_.partFolders[size_t(f)].id)
            for (int i = 0; i < doc_.partCount(); ++i)
                if (doc_.parts[size_t(i)].folder == doc_.partFolders[size_t(f)].id) {
                    runCommand("part_select", {{"index", double(i)}});
                    break;
                }
        gizmo_.folder = true;
        setGizmoMode(GizmoMode::Move);
        status_ = "Move " + fa.gizmo + ": drag the gizmo (its visible Parts move together; W again: back to Draw)";
    }
    if (linkIndex >= 0) runCommand("part_duplicate_linked", {{"index", double(linkIndex)}});
    if (uniqueIndex >= 0) runCommand("part_make_unique", {{"index", double(uniqueIndex)}});
    if (mirrorCopy.first >= 0)
        runCommand("part_mirror_copy", {{"index", double(mirrorCopy.first)}, {"axis", std::string(1, char('x' + mirrorCopy.second))},
                                        {"about", std::string(mirrorAboutPart_ ? "part" : "world")}});

    // Buttons act on the active Part.
    const std::string activeName = doc_.activePartInfo().name;
    int visibleCount = 0;
    for (const auto& s : doc_.parts) visibleCount += s.visible ? 1 : 0;
    auto confirm = [this](std::string title, std::string message, std::string button, std::string command) {
        partConfirm_ = {std::move(title), std::move(message), std::move(button), std::move(command)};
        partConfirm_.choices.clear();
        openPartConfirm_ = true;
    };
    if (deleteIndex >= 0) {
        if (deleteIndex != doc_.activePart) runCommand("part_select", {{"index", double(deleteIndex)}});
        confirm("Delete Part?", "Delete \"" + doc_.activePartInfo().name + "\"? Undo brings it back.", "Delete",
                "part_delete");
    }
    const float third = (ImGui::GetContentRegionAvail().x - 2 * style.ItemSpacing.x) / 3.0f;
    if (ImGui::Button(tr("Append"), ImVec2(third, 0))) ImGui::OpenPopup("##append");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("Add a new Part beside the model"));
    ui::PinControl("Append");
    if (ImGui::BeginPopup("##append")) {
        // Low-poly (core/PrimitiveKit.h): the cage Polygon mode starts from, instead of the dense sculpting mesh. A saved
        // choice; either way the primitive's settings stay editable in this panel until the Part is sculpted.
        ui::Checkbox(tr("Low-poly (Polygon mode)"), &uiPrefs_.appendLowPoly);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("New primitives come as a low-poly cage (12 segments, 1 ring, a 1-cell cube) for Polygon mode; "
                                       "off: the dense sculpting mesh. The settings stay editable below the list until you sculpt."));
        // Place at origin: the new Part's box centre on 0,0,0, so symmetry works at once (a row after 0.14: Classic keeps its
        // old rows unless asked; once on, it stays reachable). Covers a file appended through Append > From file too.
        if (newerMenuRows() || uiPrefs_.appendAtOrigin) {
            ui::Checkbox(tr("Place at origin"), &uiPrefs_.appendAtOrigin);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("New Parts land with the centre of their box on the world origin (0, 0, 0), so symmetry works at "
                                           "once; off: beside the visible model, on +X."));
        }
        // Pivot on the inserted piece: after Insert on the model the Gizmo (and its rotation) works about the new piece.
        if (newerMenuRows() || uiPrefs_.insertPivot) {
            ui::Checkbox(tr("Pivot on the inserted piece"), &uiPrefs_.insertPivot);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("After Insert on the model the Gizmo's pivot sits at the centre of the new piece, so it moves and "
                                           "turns about the piece; Undo puts the pivot back. Off: the pivot stays where it was."));
        }
        ImGui::Separator();
        const Args lowPoly{{"low_poly", uiPrefs_.appendLowPoly}, {"at_origin", uiPrefs_.appendAtOrigin}};
        auto append = [&](const char* type) {
            Args args = lowPoly;
            args["type"] = std::string(type);
            runCommand("part_append", args);
        };
        // Each kind with its outline icon (app/PrimitiveIcons.h) in the menu's icon column: the first ten here, the shape
        // pack in its sections (Rounded, Hard surface, Curves).
        const float iconSize = ImGui::GetFontSize();
        const std::string iconGap(size_t(std::ceil(iconSize / std::max(1.0f, ImGui::CalcTextSize(" ").x))), ' ');
        auto kind = [&](const std::string& t) {
            if (ImGui::MenuItemEx(tr(primitiveLabel(t)), iconGap.c_str())) append(t.c_str());
            const ImVec2 at = ImGui::GetItemRectMin();
            const float pad = 0.5f * (ImGui::GetItemRectSize().y - iconSize);
            drawPrimitiveIcon(ImGui::GetWindowDrawList(), ImVec2(at.x, at.y + pad), iconSize, t, ImGui::GetColorU32(ImGuiCol_Text));
        };
        const std::vector<PrimitiveGroup>& groups = primitiveGroups();
        for (const std::string& t : groups.front().types) kind(t); // #31
        for (size_t g = 1; g < groups.size(); ++g)
            if (ImGui::BeginMenu(tr(groups[g].label))) {
                for (const std::string& t : groups[g].types) kind(t);
                ImGui::EndMenu();
            }
        ImGui::Separator();
        if (ImGui::BeginMenu(tr("Insert on the model"))) { // #34: drag on the surface to place it
            // One choice: nothing, the piece (0.15.7's option) or the original model (the piece comes free to sculpt, split or group).
            if (ImGui::MenuItem(tr("Mask nothing##insertmasknone"), nullptr, uiPrefs_.insertMask == 0)) uiPrefs_.insertMask = 0;
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("Insert changes no mask."));
            if (ImGui::MenuItem(tr("Mask the inserted piece##insertmask"), nullptr, uiPrefs_.insertMask == 1)) uiPrefs_.insertMask = 1;
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("The inserted piece is masked, so brushes leave it alone while you sculpt around it. "
                                           "Clear the mask (Tool > Masking) to sculpt it too."));
            if (ImGui::MenuItem(tr("Mask the original##insertmaskoriginal"), nullptr, uiPrefs_.insertMask == 2)) uiPrefs_.insertMask = 2;
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("The model that was there is masked and the new piece is not, so you can sculpt it, split it or give it "
                                           "a face group at once. The model's own mask is replaced (Undo brings it back)."));
            ImGui::MenuItem(tr("Show a preview##insertpreview"), nullptr, &uiPrefs_.insertPreview);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("A ghost of the piece follows the pointer over the model. It is only a drawing until you let go; Esc drops it."));
            ImGui::Separator();
            for (const std::string& t : insertShapeTypes()) {
                const std::string label = insertShapeLabel(t);
                if (ImGui::MenuItem((label + "##insert").c_str(), nullptr, insertType_ == t)) // (Append's own Cone is beside it)
                    startInsertTile("shape:" + t);
            }
            ImGui::Separator();
            // Your own mesh (#34): a copy of another Part, or a model file you choose.
            if (ImGui::BeginMenu(tr("Active Part's copy..."), count > 1)) {
                for (int i = 0; i < count; ++i) {
                    if (i == active) continue;
                    const std::string& name = doc_.parts[size_t(i)].name;
                    const bool chosen = insertType_ == "mesh" && insertMeshKey_ == "part" && insertMeshValue_ == name;
                    if (ImGui::MenuItem((name + "##insertcopy" + std::to_string(i)).c_str(), nullptr, chosen)) {
                        insertType_ = "mesh";
                        insertMeshKey_ = "part";
                        insertMeshValue_ = name;
                        status_ = "Insert a copy of " + name + ": drag on the model to place it. Esc or a brush stops.";
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr(count > 1 ? "Insert a copy of another Part into the active one"
                                            : "Append another Part first"));
            if (ImGui::MenuItem(tr("From file...##insert")))
                sf::dialogs::openFile(onAppendChosen, &dialogRequests_[int(FileAction::InsertMesh)], window_,
                                       kInsertFilters, 2, nullptr, false);
            // Insert sets (kitbash sets): a file with several objects, or a folder of model files; a picker of
            // their thumbnails, [ and ] step through them.
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Insert set from file...")))
                sf::dialogs::openFile(onAppendChosen, &dialogRequests_[int(FileAction::InsertSet)], window_,
                                       kInsertFilters, 2, nullptr, false);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("A model file with several objects: insert them one at a time"));
            if (ImGui::MenuItem(tr("Insert set from folder...")))
                sf::dialogs::openFolder(onAppendChosen, &dialogRequests_[int(FileAction::InsertSet)], window_, nullptr, false);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("A folder of .obj, .ply or .glb files: insert them one at a time"));
            // The built-in sets (core/Parts.h): no file to pick.
            for (const BuiltinInsertSet& b : builtinInsertSets()) {
                const std::string path = std::string(kBuiltinInsertSetPrefix) + b.id;
                if (ImGui::MenuItem(tr(b.name), nullptr, insertSetActive() && insertSet_.path == path)) chooseInsertSet(path);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                    ImGui::SetTooltip("%s", tr(b.about));
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("From file...")))
            sf::dialogs::openFile(onAppendChosen, &dialogRequests_[int(FileAction::AppendPart)], window_,
                                   kAppendFilters, 2, nullptr, false);
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Duplicate"), ImVec2(third, 0))) duplicateParts();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(tr("Copy the active Part (%s)"), actions_.shortcutText("part.duplicate").c_str());
    ui::PinControl("Duplicate");
    ImGui::SameLine();
    ImGui::BeginDisabled(count < 2);
    if (ImGui::Button(tr("Delete..."), ImVec2(third, 0)))
        confirm("Delete Part?", "Delete \"" + activeName + "\"? Undo brings it back.", "Delete", "part_delete");
    ui::PinControl("Delete...");
    ImGui::EndDisabled();
    // Linked Duplicates (#94): copies sharing one mesh, each placed on its own.
    {
        const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) / 2.0f;
        ui::ActionButton(*this, "part.duplicate_linked", ImVec2(half, 0), ui::Look::IconLabel);
        ImGui::SameLine();
        ui::ActionButton(*this, "part.make_unique", ImVec2(half, 0), ui::Look::IconLabel);
    }
    // Mirror Copy: a linked copy standing as the mirror image of the active Part, following it live. X / Y / Z make it
    // across that plane; About picks the plane's place (the world's centre or this Part's own centre).
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Mirror Copy"));
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("A linked copy of the active Part standing as its mirror image across the X, Y or Z plane. Sculpt either and both "
                                       "change; move either and the other moves mirrored. Apply makes it real geometry."));
        ImGui::SameLine();
        const float axisW = ImGui::GetFrameHeight() * 1.2f;
        ImGui::BeginDisabled(doc_.mesh.triangleCount() == 0);
        for (int a = 0; a < 3; ++a) {
            const char axisText[] = {char('X' + a), 0};
            if (ImGui::Button((std::string(axisText) + "##mirror_copy_" + axisText).c_str(), ImVec2(axisW, 0)))
                runCommand("part_mirror_copy", {{"axis", std::string(1, char('x' + a))}, {"about", std::string(mirrorAboutPart_ ? "part" : "world")}});
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip(tr("Mirror copy across the %s plane"), axisText);
            ui::PinControl((std::string("Mirror copy ") + axisText).c_str());
            ImGui::SameLine();
        }
        ImGui::EndDisabled();
        ImGui::SetNextItemWidth(-1);
        const char* aboutNames[] = {tr("World centre"), tr("Part centre")};
        int about = mirrorAboutPart_ ? 1 : 0;
        if (ImGui::Combo("##mirror_about", &about, aboutNames, 2)) mirrorAboutPart_ = about == 1;
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Where the mirror plane goes: through the world's centre (0, 0, 0), or through the middle of this Part."));
    }
    if (const int partner = doc_.parts[size_t(doc_.activePart)].mirrorOf ? doc_.mirrorPartner(doc_.activePart) : -1; partner >= 0) {
        // The active Part is a Mirror Copy: say what it follows, with the way out beside it (Apply keeps the geometry,
        // Make Unique lets go but keeps the mirrored place; Ctrl+Z takes the copy away again).
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled(tr("Mirrors %s"), doc_.parts[size_t(partner)].name.c_str());
        ImGui::SameLine();
        if (ImGui::Button(tr("Apply##mirror_apply"))) runCommand("part_mirror_apply");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Make this copy real geometry: its own mesh, mirrored, no longer following. It can't be undone as a step; "
                                       "Make Unique lets go but keeps the mirrored place."));
        ui::PinControl("Apply mirror");
    }
    if (const int partner = doc_.mirrorPartner(doc_.activePart); partner >= 0) {
        // Either end of a Mirror Copy pair: Follow (ticked: a move or turn of either carries across mirrored) or move apart (unticked:
        // each is posed on its own; the shared mesh still mirrors and Local symmetry still works about the mesh's own centre
        // and axes), with Re-mirror beside it as the way back to the mirrored place. Ctrl+Z undoes either.
        const Part& copy = doc_.parts[size_t(doc_.parts[size_t(doc_.activePart)].mirrorOf ? doc_.activePart : partner)];
        bool follow = !copy.mirrorData || copy.mirrorData->follow;
        if (ImGui::Checkbox(tr("Follow##mirror_follow"), &follow))
            runCommand("part_mirror_follow", {{"index", double(doc_.activePart)}, {"follow", follow}});
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Ticked: move or turn either Part and the other goes mirrored. Untick to pose the copy on its own; sculpting "
                                       "still changes both, and Symmetry > Local still mirrors about the Part's own centre and axes."));
        ui::PinControl("Mirror follow");
        ImGui::SameLine();
        ImGui::BeginDisabled(follow);
        if (ImGui::Button(tr("Re-mirror##mirror_remirror"))) runCommand("part_mirror_follow", {{"index", double(doc_.activePart)}, {"follow", true}});
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Snap the copy back to the mirrored place of its Part and follow it again. Ctrl+Z undoes it."));
        ui::PinControl("Re-mirror");
    }
    drawPrimitiveSection();

    const float arrowW = ImGui::GetFrameHeight();
    ImGui::BeginDisabled(active <= 0);
    if (ImGui::ArrowButton("##up", ImGuiDir_Up)) runCommand("part_move", {{"direction", std::string("up")}});
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Move up the list"));
    ImGui::SameLine();
    ImGui::BeginDisabled(active >= count - 1);
    if (ImGui::ArrowButton("##down", ImGuiDir_Down)) runCommand("part_move", {{"direction", std::string("down")}});
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Move down the list"));
    ImGui::SameLine();
    if (ImGui::Button(ICON_LC_FOLDER_PLUS "###part_folder_new", ImVec2(arrowW, 0))) {
        runCommand("part_folder_new");
        startFolderRename();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("New folder with the active Part (drag Parts onto a folder to add them)"));
    ImGui::SameLine();
    // Solo and X-Ray side by side (#80), then Unhide all.
    // Solo and X-Ray as wide as their words (never clipped, at any UI scale); Unhide all takes the rest.
    const float pad = 2.0f * style.FramePadding.x + 4.0f * uiScale_;
    const float soloW = std::ceil(ImGui::CalcTextSize(tr("Solo")).x + pad), xrayW = std::ceil(ImGui::CalcTextSize(tr("X-Ray")).x + pad);
    const bool solo = count > 1 && visibleCount == 1 && doc_.activePartInfo().visible;
    ImGui::BeginDisabled(count < 2);
    if (solo) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
    if (ImGui::Button(tr("Solo"), ImVec2(soloW, 0))) runCommand("part_solo");
    if (solo) ImGui::PopStyleColor();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr(solo ? "Show the other Parts again" : "Show only the active Part"));
    ui::PinControl("Solo");
    ImGui::SameLine();
    const bool xray = renderSettings_.xray;
    if (xray) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
    if (ImGui::Button(tr("X-Ray"), ImVec2(xrayW, 0))) runCommand("xray");
    if (xray) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", xray ? tr("Draw the other Parts solid again") : tr("See through the other Parts to the active one"));
    ui::PinControl("X-Ray");
    ImGui::SameLine();
    ImGui::BeginDisabled(visibleCount == count);
    if (ImGui::Button(tr("Unhide all"), ImVec2(-1, 0))) runCommand("part_show_all");
    ui::PinControl("Unhide all");
    ImGui::EndDisabled();
    drawSeeThroughSlider("##seethrough_parts");

    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    // Parts that nearly coincide z-fight once merged (black dots): the confirm says so and offers Nudge apart / Voxel merge.
    auto overlapChoices = [&](float overlap, const char* command) {
        if (overlap <= 0.05f) return;
        char line[256];
        std::snprintf(line, sizeof line, tr("\n\nThese Parts nearly coincide over %d%% of their surface: merged as they are, the surfaces can flicker as black dots."),
                      int(std::round(overlap * 100.0f)));
        partConfirm_.message += line;
        partConfirm_.choices.push_back({tr("Nudge apart"), tr("Merge after moving the coinciding surface of the lower Part 0.2% of the size off the other"),
                                        command, Args{{"overlap", std::string("nudge")}}, "", {}});
        partConfirm_.choices.push_back({tr("Voxel merge"), tr("Merge, then rebuild the result as one even surface with a Voxel Remesh (300 voxels across)"),
                                        command, Args{}, "remesh", Args{{"resolution", 300.0}}});
    };
    ImGui::BeginDisabled(active >= count - 1);
    if (ImGui::Button(tr("Merge down..."), ImVec2(half, 0))) {
        confirm("Merge Down?",
                "Merge \"" + doc_.parts[size_t(std::min(active + 1, count - 1))].name + "\" into \"" + activeName +
                    "\"? This can't be undone,\nbut Split groups separates them again.",
                "Merge", "part_merge_down");
        overlapChoices(partsOverlapFraction(doc_, active, active + 1), "part_merge_down");
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Merge the active Part with the one below it"));
    ui::PinControl("Merge down...");
    ImGui::SameLine();
    ImGui::BeginDisabled(visibleCount < 2);
    if (ImGui::Button(tr("Merge visible..."), ImVec2(half, 0))) {
        confirm("Merge Visible?",
                "Merge the " + std::to_string(visibleCount) + " visible Parts into one? This can't be undone,\n"
                "but Split groups separates them again.",
                "Merge", "part_merge_visible");
        std::vector<int> shown;
        for (int i = 0; i < count; ++i)
            if (doc_.parts[size_t(i)].visible) shown.push_back(i);
        float overlap = 0.0f; // (every pair of the first few Parts, else each with the next)
        for (size_t x = 0; x < shown.size() && x < 8; ++x)
            for (size_t y = x + 1; y < shown.size() && (shown.size() <= 6 || y == x + 1); ++y)
                overlap = std::max(overlap, partsOverlapFraction(doc_, shown[x], shown[y]));
        overlapChoices(overlap, "part_merge_visible");
    }
                ui::PinControl("Merge visible...");
    ImGui::EndDisabled();

    // Figure Pose (core/FigurePose.h): pose every visible Part through one light Pose Mesh.
    if (figurePoseActive(doc_)) {
        if (ImGui::Button(tr("Apply Pose"), ImVec2(half, 0))) runCommand("figure_pose_apply");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Give every Part the Pose Mesh's moves at full resolution, as one undo step"));
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel Pose"), ImVec2(half, 0))) askCancelPose();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Drop the pose and show the Parts as they were. Ctrl+Z brings the pose back"));
    } else {
        ImGui::BeginDisabled(visibleCount < 1);
        // The Pose Mesh's size (figure_pose_begin triangles=N): fewer is lighter to pose, more keeps small Parts' detail.
        poseTriangles_ = std::clamp(poseTriangles_, int(kFigurePoseMinTriangles), int(kFigurePoseMaxTriangles));
        { // "Pose Mesh: up to 300,000 triangles": a budget (the Pose Mesh comes out a little under it), not this model's count
            std::string n = std::to_string(poseTriangles_);
            for (int i = int(n.size()) - 3; i > 0; i -= 3) n.insert(size_t(i), ",");
            char label[160];
            std::snprintf(label, sizeof label, tr("Pose Mesh: up to %s triangles"), n.c_str());
            ImGui::SetNextItemWidth(-1);
            tray::SliderInt("##pose_triangles", &poseTriangles_, int(kFigurePoseMinTriangles), int(kFigurePoseMaxTriangles), label,
                            ImGuiSliderFlags_Logarithmic);
            ui::HelpText("Pose Mesh size", nullptr,
                         "The most triangles the Pose Mesh uses: fewer is lighter to pose, more keeps small Parts' detail. Parts "
                         "smaller than their share keep their own.",
                         "Tool > Parts");
        }
        if (ImGui::Button(tr("Pose all Parts"), ImVec2(-1, 0)))
            runCommand("figure_pose_begin", {{"triangles", double(poseTriangles_)}});
        ui::PinControl("Pose all Parts");
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Pose the visible Parts together on one light Pose Mesh with the Gizmo and masks, "
                                       "then Apply Pose"));
    }

    // Skeleton and Pose (PanelSkeleton.cpp): a Part imported with a skeleton.
    if (doc_.mesh.skin) drawSkeletonControls(half);

    // More than one face group? Counted only when the active mesh changes.
    const uint64_t key = (uint64_t(doc_.activePartInfo().id) << 40) ^ (doc_.undo.revision() * 0x9E3779B97F4A7C15ull) ^
                         uint64_t(doc_.mesh.triangleCount());
    if (key != splitGroupsKey_) {
        splitGroupsKey_ = key;
        const auto& g = doc_.mesh.facegroups;
        splitGroupsPossible_ = g.size() == doc_.mesh.triangleCount() &&
                               std::any_of(g.begin(), g.end(), [&](uint32_t id) { return id != g.front(); });
    }
    ImGui::BeginDisabled(!splitGroupsPossible_);
    if (ImGui::Button(tr("Split groups"), ImVec2(half, 0))) runCommand("part_split_groups", {{"keep_mirrored", splitKeepMirrored_}});
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("One Part per face group"));
    ui::PinControl("Split groups");
    ImGui::SameLine();
    ImGui::BeginDisabled(doc_.mesh.triangleCount() == 0);
    if (ImGui::Button(tr("Split parts"), ImVec2(half, 0))) runCommand("part_split_parts", {{"keep_mirrored", splitKeepMirrored_}});
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("One Part per disconnected piece"));
    ui::PinControl("Split parts");
    // Split off what is hidden, masked or not masked into a new Part below (one undo step each): "Split" and three
    // short buttons, so the row fits the narrowest tray; Keep original below them copies instead.
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Split"));
        ImGui::SameLine();
        const float third = (ImGui::GetContentRegionAvail().x - 2.0f * style.ItemSpacing.x) / 3.0f;
        const bool masked = doc_.mesh.hasMask();
        auto splitButton = [&](const char* label, const char* command, bool enabled, const char* tip) {
            ImGui::BeginDisabled(!enabled);
            if (ImGui::Button(tr(label), ImVec2(third, 0)))
                runCommand(command, Args{{"keep", splitKeepOriginal_}, {"keep_mirrored", splitKeepMirrored_}});
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr(tip));
                ui::PinControl(label);
        };
        splitButton("Hidden##part_split", "part_split_hidden", doc_.mesh.hasHidden(),
                    "Split hidden: the hidden triangles become a new Part");
        ImGui::SameLine();
        splitButton("Masked##part_split", "part_split_masked", masked,
                    "Split masked: the masked triangles (average mask above 50%) become a new Part");
        ImGui::SameLine();
        splitButton("Unmasked##part_split", "part_split_unmasked", masked,
                    "Split unmasked: the unmasked triangles become a new Part; the masked ones stay");
        ImGui::Checkbox(tr("Keep original##part_split"), &splitKeepOriginal_);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Split copies the triangles into the new Part and leaves this Part as it is"));
        ui::PinControl("Keep original");
        ImGui::Checkbox(tr("Keep mirrored pieces together##part_split"), &splitKeepMirrored_);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("A piece and its mirror image across the X, Y or Z plane (from Insert or a Library append "
                                       "with Symmetry on) stay in one Part when you split. Off: they split apart."));
        ui::PinControl("Keep mirrored pieces together");
    }
    drawBooleanSection();
    drawArraySection();
    if (fontSmall_) ImGui::PushFont(fontSmall_);
    ImGui::TextDisabled("%s", tr("Alt+click a Part to select it"));
    if (fontSmall_) ImGui::PopFont();
}

// Primitive settings (core/PrimitiveKit.h): shown while the active Part is still exactly the primitive Append made.
// A slider applies when let go (one undo step each); the presets switch every setting at once. Rows added after 0.13.0:
// in the Classic layout only with Preferences > Interface > Show newer menu rows (Classic keeps its old rows unless asked).
void App::drawPrimitiveSection() {
    if (!newerMenuRows() || !primitiveFresh(doc_, doc_.activePart)) return;
    const PrimitiveSpec& spec = doc_.activePartInfo().data->primitive.spec();
    const uint64_t key = (uint64_t(doc_.activePartInfo().id) << 40) ^ doc_.undo.revision();
    if (key != primEditKey_) {
        primEditKey_ = key;
        primEdit_ = spec;
    }
    const PrimitiveControls c = primitiveControls(spec.type);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    tray::GroupLabel(*this, "Primitive");
    ui::HelpText("Primitive", nullptr,
                 "This Part is still the primitive Append made: change its segments, rings, caps, radius or height here and "
                 "it is built again (one undo step each). Sculpting, remeshing or editing its faces turns it into an "
                 "ordinary mesh and the settings go; undo brings them back. Moving it whole with the Gizmo keeps them.",
                 "Tool > Parts");
    auto apply = [&] {
        runCommand("part_primitive", {{"segments", double(primEdit_.segments)}, {"rings", double(primEdit_.rings)},
                                      {"caps", double(primEdit_.caps)}, {"quad_caps", primEdit_.quadCaps},
                                      {"radius", double(primEdit_.radius)}, {"radius2", double(primEdit_.radius2)},
                                      {"height", double(primEdit_.height)}, {"count", double(primEdit_.count)},
                                      {"count2", double(primEdit_.count2)}, {"amount", double(primEdit_.amount)}});
    };
    // The type, then the two presets: the Polygon-mode cage, or the dense sculpting mesh Append makes by default.
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr(primitiveLabel(spec.type)));
    const float presetW = std::max(ui::ButtonWidth(tr("Low-poly")), ui::ButtonWidth(tr("Dense")));
    ui::SameLineAt(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 2.0f * presetW - style.ItemSpacing.x);
    if (ImGui::Button(tr("Low-poly"), ImVec2(presetW, 0))) runCommand("part_primitive", {{"preset", std::string("lowpoly")}});
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("The low-poly cage for Polygon mode"));
    ImGui::SameLine();
    if (ImGui::Button(tr("Dense"), ImVec2(presetW, 0))) runCommand("part_primitive", {{"preset", std::string("dense")}});
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("The dense mesh for sculpting"));

    // The kind's own whole numbers first (teeth, sides, turns...), then the mesh's density, then its sizes; two to a
    // row where there are two.
    if (c.count) {
        ImGui::SetNextItemWidth(c.count2 ? half : -1.0f);
        tray::SliderInt("##prim_count", &primEdit_.count, c.countMin, c.countMax, tr(c.countLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.count2) {
        if (c.count) ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        tray::SliderInt("##prim_count2", &primEdit_.count2, c.count2Min, c.count2Max, tr(c.count2Label));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.segments) {
        ImGui::SetNextItemWidth(-1);
        tray::SliderInt("##prim_segments", &primEdit_.segments, c.segmentsMin, c.segmentsMax, tr(c.segmentsLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.rings) {
        ImGui::SetNextItemWidth(c.caps ? half : -1.0f);
        tray::SliderInt("##prim_rings", &primEdit_.rings, c.ringsMin, c.ringsMax, tr(c.ringsLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.caps) {
        if (c.rings) ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        tray::SliderInt("##prim_caps", &primEdit_.caps, c.capsMin, 8, tr("Cap rings %d"));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", c.capsMin > 0 ? tr("1: a fan; more: rings of quads, then a fan")
                                                  : tr("0: open ends; 1: a fan; more: rings of quads, then a fan"));
    }
    if (c.quadCaps) {
        if (ui::Checkbox(tr("Quad caps"), &primEdit_.quadCaps)) apply();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Caps as an all-quad grid with no pole (segments become a multiple of 4)"));
    }
    if (c.amount) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##prim_amount", &primEdit_.amount, c.amountMin, c.amountMax, tr(c.amountLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.radius) {
        ImGui::SetNextItemWidth(c.radius2 ? half : -1.0f);
        ui::SliderInside("##prim_radius", &primEdit_.radius, c.radiusMin, 1.0f, tr(c.radiusLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.radius2) {
        if (c.radius) ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##prim_radius2", &primEdit_.radius2, c.radius2Min, c.radius2Max, tr(c.radius2Label));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.height) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##prim_height", &primEdit_.height, c.heightMin, 1.0f, tr(c.heightLabel));
        if (ImGui::IsItemDeactivatedAfterEdit()) apply();
    }
    if (c.axis) { // the shape's axis: up, or along X / Z (a wheel, an eye)
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Axis"));
        ImGui::SameLine();
        const float axisW = (ImGui::GetContentRegionAvail().x - 2.0f * style.ItemSpacing.x) / 3.0f;
        for (int k = 0; k < 3; ++k) {
            if (k) ImGui::SameLine();
            const bool on = primEdit_.axis == k;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
            const char* label = k == 0 ? "X##prim_axis" : k == 1 ? "Y##prim_axis" : "Z##prim_axis";
            if (ImGui::Button(label, ImVec2(axisW, 0)) && !on) {
                primEdit_.axis = k;
                runCommand("part_primitive", {{"axis", std::string(k == 0 ? "x" : k == 1 ? "y" : "z")}});
            }
            if (on) ImGui::PopStyleColor();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("The shape's axis: up (Y), or along X or Z"));
    }
}

Args App::booleanArgs() const {
    return {{"weld", booleanOptions_.weld}, {"keep_groups", booleanOptions_.keepGroups}, {"cut_group", booleanOptions_.cutGroup}};
}

bool App::booleanMakeBlends() const {
    const std::vector<int> parts = booleanPartIndices(doc_);
    if (parts.size() < 2) return false;
    for (size_t k = 1; k < parts.size(); ++k)
        if (doc_.parts[size_t(parts[k])].booleanBlend > 0.0f) return true;
    return false;
}

// What a Make Boolean Mesh on a worker was made from: the Parts that take part, their histories (a stroke, a move or any
// other edit changes one), places, Booleans and blends. A result whose sources changed meanwhile is not used.
uint64_t App::booleanSourcesSignature() const {
    uint64_t h = 0x6D61B001ull;
    auto mix = [&](uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); };
    for (int i : booleanPartIndices(doc_)) {
        const Part& s = doc_.parts[size_t(i)];
        mix(s.id);
        mix(uint64_t(s.boolean));
        uint32_t bits;
        std::memcpy(&bits, &s.booleanBlend, sizeof bits);
        mix(bits);
        mix(doc_.partUndo(i).revision());
        mix(doc_.partMesh(i).vertexCount() * 31 + doc_.partMesh(i).triangleCount());
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) {
                float f = s.transform[c][r];
                std::memcpy(&bits, &f, sizeof bits);
                mix(bits);
            }
    }
    return h;
}

CommandResult App::startMakeBooleanCommand(const Args& args) {
    if (booleanMake_) return {false, "Make Boolean Mesh is already running"};
    BooleanSceneOptions options;
    std::string error;
    if (!booleanOptionsFromArgs(args, options, error)) return {false, error};
    const std::vector<int> sources = booleanPartIndices(doc_);
    if (sources.size() < 2) return {false, "Boolean: give at least two shown Parts a Boolean (Add, Subtract or Intersect)"};
    commandResult_.reset();
    auto job = std::make_unique<BooleanMakeJob>();
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<Mesh>();
    job->info = std::make_shared<BooleanInfo>();
    job->error = std::make_shared<std::string>();
    for (int i : sources) job->ids.push_back(doc_.parts[size_t(i)].id);
    job->signature = booleanSourcesSignature();
    job->start = std::chrono::steady_clock::now();
    std::promise<bool> promise;
    job->done = promise.get_future();
    // A detached thread on copies (as Auto UV and Quad Remesh): Cancel lets the job go at once and the thread stops at its
    // next check; it owns what it reads and writes, and its result goes nowhere.
    std::thread([promise = std::move(promise), operands = booleanOperands(doc_), options, progress = job->progress,
                 cancel = job->cancel, result = job->result, info = job->info, error = job->error]() mutable {
        BooleanSceneOptions o = options;
        o.progress = progress.get();
        o.cancel = cancel.get();
        Mesh out;
        BooleanInfo in;
        const bool ok = combineOperands(std::move(operands), o, out, *error, &in);
        if (ok) *result = std::move(out);
        *info = in;
        promise.set_value(ok);
    }).detach();
    booleanMake_ = std::move(job);
    status_ = "Make Boolean Mesh: blending " + std::to_string(sources.size()) + " Parts in the background...";
    return {true, status_};
}

void App::cancelMakeBoolean() {
    if (!booleanMake_) return;
    booleanMake_->cancel->store(true);
    booleanMake_.reset();
    status_ = "Make Boolean Mesh cancelled";
    commandResult_ = CommandResult{false, status_};
    console_.print(Console::Kind::Error, status_);
    console_.seenStatus(status_);
}

void App::pollMakeBoolean() {
    if (!booleanMake_) return;
    if (booleanMake_->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        status_ = "Make Boolean Mesh: blending " + std::to_string(int(booleanMake_->progress->load() * 100.0f)) + "%";
        return;
    }
    if (jobWaitsForStroke()) return; // (the result lands when the stroke ends)
    const std::unique_ptr<BooleanMakeJob> job = std::move(booleanMake_);
    // The command's result, for whoever waits on it (console, AI link, UI test) and the console's log.
    auto finish = [&](bool ok, const std::string& message) {
        status_ = message;
        lastCommandOk_ = ok;
        commandResult_ = CommandResult{ok, message};
        console_.print(ok ? Console::Kind::Result : Console::Kind::Error, message);
        console_.seenStatus(status_);
        if (!ok) SDL_Log("make_boolean_mesh failed: %s", message.c_str());
    };
    if (!job->done.get()) {
        finish(false, *job->error);
        return;
    }
    // The Parts must still be what it was made from: anything that changed one (an edit, a move, a Boolean or blend
    // setting) makes the result stale, and the Parts stay as they are.
    const std::vector<int> sources = booleanPartIndices(doc_);
    bool same = booleanSourcesSignature() == job->signature && sources.size() == job->ids.size();
    for (size_t k = 0; same && k < sources.size(); ++k) same = doc_.parts[size_t(sources[k])].id == job->ids[k];
    if (!same) {
        finish(false, "Make Boolean Mesh skipped: the Parts changed while it was blending");
        return;
    }
    const CommandResult r =
        commitBooleanMesh(doc_, std::move(*job->result), *job->info, sources.size(), sources, "Make Boolean Mesh");
    finish(r.ok, r.message);
    clearLods();
    playingLayer_ = -1;
    updateTitle();
}

// Boolean (core/PartBoolean.h): Make Boolean Mesh with its options, and the live preview's switch and state.
void App::drawBooleanSection() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const size_t taking = booleanPartIndices(doc_).size();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Boolean"));
    ImGui::SameLine();
    const float optW = ImGui::GetFrameHeight() * 1.4f;
    ImGui::BeginDisabled(taking < 2 || booleanMake_);
    if (ImGui::Button(tr("Make Boolean Mesh"), ImVec2(ImGui::GetContentRegionAvail().x - optW - style.ItemSpacing.x, 0)))
        runCommand("make_boolean_mesh", booleanArgs());
        ui::PinControl("Make Boolean Mesh");
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal)) {
        if (taking < 2)
            ImGui::SetTooltip("%s", tr("Give two or more shown Parts a Boolean (the mark in each row: Add, Subtract or "
                                       "Intersect) to combine them, in list order"));
        else
            ImGui::SetTooltip(tr("Combine the %d Parts with a Boolean into a new Part, in list order. They stay as "
                                 "they are, hidden. One undo step"),
                              int(taking));
    }
    ImGui::SameLine();
    if (ImGui::Button("...##boolean options", ImVec2(-1, 0))) ImGui::OpenPopup("##boolean options");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("Make Boolean Mesh options"));
    if (ImGui::BeginPopup("##boolean options")) {
        ImGui::Checkbox(tr("Weld seams"), &booleanOptions_.weld);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("One closed surface. Off: each source keeps its own vertices along the cut (a hard edge)"));
        ImGui::Checkbox(tr("Keep face groups"), &booleanOptions_.keepGroups);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Each source keeps its face groups. Off: one face group per source"));
        ImGui::Checkbox(tr("New face group on cut faces"), &booleanOptions_.cutGroup);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("The faces a Subtract or Intersect Part leaves behind get a face group of their own"));
        ImGui::EndPopup();
    }
    if (booleanMake_) { // the blend on its worker: how far it is, and a way out
        const float done = booleanMake_->progress->load();
        char percent[16];
        std::snprintf(percent, sizeof percent, "%d%%", int(done * 100.0f));
        ImGui::ProgressBar(done, ImVec2(ImGui::GetContentRegionAvail().x * 0.6f, 0), percent);
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##booleanmake"), ImVec2(-1, 0))) cancelMakeBoolean();
    }
    ImGui::Checkbox(tr("Preview##boolean"), &booleanPreview_);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Show the result in the view in place of the Parts with a Boolean"));
    ui::PinControl("Boolean preview");
    ImGui::SameLine();
    if (fontSmall_) ImGui::PushFont(fontSmall_);
    ImGui::AlignTextToFramePadding();
    const BooleanPreviewState* p = boolPreview_.get();
    if (taking < 2) {
        ImGui::TextDisabled("%s", tr("Set a Boolean in two Parts' rows"));
    } else if (!booleanPreview_) {
        ImGui::TextDisabled("%s", tr("Preview off"));
    } else if (p && p->job.valid() && !p->shown.mesh && p->shown.error.empty()) {
        ImGui::TextDisabled("%s", tr("Working..."));
    } else if (p && !p->shown.mesh && !p->shown.error.empty()) {
        ImGui::TextColored(theme::danger, "%s", tr("Can't preview"));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p->shown.error.c_str());
    } else if (p && p->shown.mesh) {
        if (p->shown.voxel) {
            ImGui::TextDisabled("%s", tr("Voxel (a Part isn't closed)"));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p->shown.error.c_str());
        } else {
            ImGui::TextDisabled(tr("Exact, %d ms"), int(p->shown.ms + 0.5));
        }
    }
    if (fontSmall_) ImGui::PopFont();
    // Only once there is a Subtract or Intersect Part to see through (the panel stays as short as before without one).
    if (!booleanCutterParts(doc_).empty()) {
        ImGui::BeginDisabled(!booleanPreview_);
        ImGui::Checkbox(tr("See-through cutter"), &booleanGhost_);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("The Subtract or Intersect Part you pick is drawn see-through over the preview, so the cut "
                                       "shows under it while you move it (Esc during a Gizmo drag puts it back)"));
        ui::PinControl("See-through cutter");
    }
    drawBooleanBlendSlider();
    drawCutterSection();
}

std::string App::userCuttersFolder() const { return library_.user.empty() ? std::string() : library_.user + "/Cutters"; }

// The .obj files of the Library's Cutters folder, by name (a few hundred at most).
void App::listUserCutters() {
    userCutters_.clear();
    const std::string dir = userCuttersFolder();
    if (dir.empty()) return;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(pathFromUtf8(dir), ec), end; !ec && it != end && userCutters_.size() < 300; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        std::string ext = pathToUtf8(it->path().extension());
        for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
        const std::string name = pathToUtf8(it->path().filename());
        if (ext == ".obj" && !name.empty() && name[0] != '.') userCutters_.push_back(pathToUtf8(it->path()));
    }
    std::sort(userCutters_.begin(), userCutters_.end());
}

// Arms Insert on the model with a cutter: a click or a drag on the surface places it (App::onMouseUp).
void App::chooseCutter(const char* key, const std::string& value, const std::string& label) {
    insertType_ = "cutter";
    insertMeshKey_ = key;
    insertMeshValue_ = value;
    status_ = "Cutter " + label + ": click or drag on the model to place it (a drag sets its size). Esc or a brush stops.";
}

// Cutter presets (core/CutterPresets.h): a menu of ready-made cutters and your own, the size and depth they get on a
// click, and Save as cutter. A row added after 0.15: in the Classic layout only with Preferences > Interface > Show newer
// menu rows.
void App::drawCutterSection() {
    if (!newerMenuRows()) return;
    const ImGuiStyle& style = ImGui::GetStyle();
    const bool armed = insertType_ == "cutter";
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Cutter"));
    ImGui::SameLine();
    if (armed) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
    if (ImGui::Button(tr("Add cutter..."), ImVec2(-1, 0))) {
        listUserCutters();
        ImGui::OpenPopup("##cutter menu");
    }
    if (armed) ImGui::PopStyleColor();
    ui::PinControl("Add cutter");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Pick a cutter, then click or drag on the model: it is added as a Part set to Subtract, "
                                   "standing on the surface"));
    bool openSave = false;
    if (ImGui::BeginPopup("##cutter menu")) {
        for (const CutterPreset& p : cutterPresets()) {
            const bool on = armed && insertMeshKey_ == "preset" && insertMeshValue_ == p.id;
            if (ImGui::MenuItem(tr(p.label), nullptr, on)) chooseCutter("preset", p.id, tr(p.label));
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr(p.tip));
        }
        if (!userCutters_.empty()) {
            ImGui::Separator();
            ImGui::TextDisabled("%s", tr("Your cutters"));
            for (const std::string& path : userCutters_) {
                const std::string stem = pathToUtf8(pathFromUtf8(path).stem());
                const bool on = armed && insertMeshKey_ == "file" && insertMeshValue_ == path;
                if (ImGui::MenuItem((stem + "##usercutter" + path).c_str(), nullptr, on)) chooseCutter("file", path, stem);
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Save active Part as cutter..."), nullptr, false, !userCuttersFolder().empty())) openSave = true;
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Keep the active Part as a cutter in the Library's Cutters folder, to place again "
                                       "at any size. Its middle goes on the surface point"));
        ImGui::EndPopup();
    }
    if (openSave) ImGui::OpenPopup("##cutter save");
    if (ImGui::BeginPopup("##cutter save")) {
        ImGui::TextDisabled("%s", tr("Save as cutter"));
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
        ImGui::InputTextWithHint("##cutter_name", tr("Name"), cutterName_, sizeof cutterName_);
        // A file name: no separators or characters a system refuses, no dots or spaces at the ends.
        std::string file = cutterName_;
        for (char& ch : file)
            if (static_cast<unsigned char>(ch) < 32 || std::strchr("/\\:*?\"<>|", ch)) ch = '_';
        while (!file.empty() && (file.back() == ' ' || file.back() == '.')) file.pop_back();
        file.erase(0, file.find_first_not_of(" ."));
        ImGui::BeginDisabled(file.empty());
        if (ImGui::Button(tr("Save##cutter"), ImVec2(-1, 0))) {
            runCommand("cutter_save", {{"path", userCuttersFolder() + "/" + file + ".obj"}});
            cutterName_[0] = 0;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::EndPopup();
    }

    // What a click gives it: the width and the depth, in the Preferences' unit (0 = the scene's size, the cutter's depth).
    const LengthUnit& unit = lengthUnit();
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    const auto lengthDrag = [&](const char* id, float& scene, const char* label, const char* autoText, const char* tip) {
        float v = scene * float(unit.perMetre);
        const std::string fmt = scene > 0.0f ? std::string(label) + " %.3g " + unit.id : std::string(autoText);
        const float speed = std::max(v * 0.02f, float(unit.perMetre) * 0.0005f);
        ImGui::SetNextItemWidth(half);
        if (ImGui::DragFloat(id, &v, speed, 0.0f, float(unit.perMetre) * 1000.0f, fmt.c_str(), ImGuiSliderFlags_AlwaysClamp))
            scene = std::max(v, 0.0f) / float(unit.perMetre);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr(tip));
    };
    lengthDrag("##cutter_size", cutterSize_, tr("Cutter size"), tr("Cutter size: auto"),
               "The cutter's width (a round one's diameter) for a click. Auto: 6% of the scene. A drag on the model sets it by "
               "its length. Ctrl+click to type; 0 is auto");
    ImGui::SameLine();
    lengthDrag("##cutter_depth", cutterDepth_, tr("Cutter depth"), tr("Cutter depth: auto"),
               "How far the cutter goes below the surface. Auto: the cutter's own depth. Ctrl+click to type; 0 is auto");
}

// The active Part's Boolean blend (core/BooleanBlend.h): a soft fillet where it meets the Parts above it. The slider sets
// the Part's radius as it is dragged (the preview follows); letting go runs part_boolean, so scripts see the value.
void App::drawBooleanBlendSlider() {
    if (doc_.activePart < 0 || doc_.activePart >= doc_.partCount()) return;
    const std::vector<int> parts = booleanPartIndices(doc_);
    Part& active = doc_.parts[size_t(doc_.activePart)];
    const bool takes = std::find(parts.begin(), parts.end(), doc_.activePart) != parts.end();
    const bool base = takes && parts.front() == doc_.activePart;
    // The slider runs to a quarter of the scene, or half the Part's smallest side: a radius past that has the fillets of
    // the Part's two sides meet across it and its faces go saddle-shaped (artist-qa 11-24, a half-size box at 0.15).
    // The bounds read every vertex of every shown Part (every frame, they cost a dense scene most of its frame rate): only
    // while the slider can be used, and again only when a shown Part's history, size or place changes.
    float range = 1.0f;
    if (takes && !base) {
        uint64_t key = 0xB1E9D0ull + uint64_t(doc_.activePart);
        auto mix = [&](uint64_t v) { key ^= v + 0x9E3779B97F4A7C15ull + (key << 6) + (key >> 2); };
        for (int i = 0; i < doc_.partCount(); ++i) {
            const Part& p = doc_.parts[size_t(i)];
            if (!p.visible) continue;
            mix(p.id);
            mix(doc_.partUndo(i).revision());
            mix(doc_.partMesh(i).vertexCount());
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r) {
                    uint32_t bits;
                    std::memcpy(&bits, &p.transform[c][r], sizeof bits);
                    mix(bits);
                }
        }
        if (key != blendRange_.key) {
            const AABB box = doc_.visibleBounds();
            const float size = box.valid() ? std::max({box.extent().x, box.extent().y, box.extent().z}) : 2.0f;
            const AABB own = doc_.partBounds(doc_.activePart);
            const float side = own.valid() ? std::min({own.extent().x, own.extent().y, own.extent().z}) : size;
            blendRange_ = {key, std::min(size * 0.25f, side * 0.5f)};
        }
        range = blendRange_.max;
    }
    const float maxBlend = std::max(range, active.booleanBlend);
    float blend = active.booleanBlend;
    ImGui::BeginDisabled(!takes || base);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
    if (ImGui::SliderFloat(tr("Blend##boolean"), &blend, 0.0f, maxBlend, "%.3f", ImGuiSliderFlags_AlwaysClamp) &&
        active.booleanBlend != blend) {
        active.booleanBlend = cleanBooleanBlend(blend);
        doc_.modified = true;
    }
    const bool released = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal)) {
        if (!takes)
            ImGui::SetTooltip("%s", tr("Blend: a soft fillet where the active Part meets the Parts above it. Give it a "
                                       "Boolean first (the mark in its row)"));
        else if (base)
            ImGui::SetTooltip("%s", tr("Blend: a soft fillet where a Part meets the Parts above it. This Part is the base "
                                       "(the first with a Boolean): set the blend on the Parts below it"));
        else
            ImGui::SetTooltip(tr("Blend: a soft fillet of this radius (scene units) where %s meets the Parts above it. "
                                 "0 is sharp. Add fills the crease; Subtract and Intersect round the rim. Saved in the "
                                 "project; Make Boolean Mesh applies it"),
                              active.name.c_str());
    }
    if (released)
        runCommand("part_boolean", {{"mode", std::string(partBooleanName(active.boolean))}, {"blend", double(active.booleanBlend)}});
}

Args App::arrayArgs(const ArraySpec& s) const {
    auto vec = [](const glm::vec3& v) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "%g,%g,%g", double(v.x), double(v.y), double(v.z));
        return std::string(buf);
    };
    return {{"rule", std::string(arrayRuleName(s.rule))}, {"count", double(s.count)}, {"axis", std::string(1, char('x' + s.axis))},
            {"center", vec(s.center)}, {"span", double(s.span)}, {"radius", double(s.radius)}, {"offset", vec(s.offset)},
            {"grid", vec(glm::vec3(s.grid))}, {"spacing", vec(s.spacing)}, {"turns", double(s.turns)}, {"rise", double(s.rise)}};
}

// Array (core/PartArray.h): the active Part shown as copies placed by a rule, live until Apply. A row added after 0.14:
// in the Classic layout only with Preferences > Interface > Show newer menu rows. One row (the rule) until there is an
// array; then its settings, and Apply / Merge / Remove.
void App::drawArraySection() {
    if (!newerMenuRows()) return;
    static constexpr const char* kPath = "Tool > Parts";
    Part& part = doc_.activePartInfo();
    if (!arrayLive_) arrayEdit_ = part.array;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float full = ImGui::GetContentRegionAvail().x;
    const float half = (full - style.ItemSpacing.x) * 0.5f;
    const float third = (full - 2.0f * style.ItemSpacing.x) / 3.0f;
    // A slider held: the view follows (outside undo); let go: one part_array step from where it began.
    bool commit = false;
    const auto edited = [&] {
        if (ImGui::IsItemActivated() && !arrayLive_) arrayBefore_ = part.array;
        if (ImGui::IsItemEdited()) {
            if (!arrayLive_) arrayBefore_ = part.array;
            arrayLive_ = true;
            clampArraySpec(arrayEdit_);
            part.array = arrayEdit_;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
    };

    const char* const rules[] = {tr("None##array_rule"), tr("Radial##array_rule"), tr("Linear##array_rule"),
                                 tr("Grid##array_rule"), tr("Spiral##array_rule")};
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Array"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    const int rule = int(arrayEdit_.rule);
    if (ImGui::BeginCombo("##array_rule", rules[rule])) {
        for (int k = 0; k < 5; ++k)
            if (ImGui::Selectable(rules[k], k == rule) && k != rule) {
                if (k == 0) runCommand("part_array_remove");
                else runCommand("part_array", {{"rule", std::string(arrayRuleName(ArrayRule(k)))}});
            }
        ImGui::EndCombo();
    }
    ui::PinControl("Array");
    ui::HelpText("Array", nullptr,
                 "Copies of the active Part placed by a rule: a ring (Radial), a row (Linear), a Grid or a Spiral. They are "
                 "drawn from the Part's own mesh, so sculpting it changes every copy and they cost almost no memory. Apply "
                 "makes them linked Parts; Merge makes one mesh of them all. Each change is one undo step.",
                 kPath);
    if (arrayEdit_.rule == ArrayRule::None) return;

    const float size = std::max(doc_.partBounds(doc_.activePart).extent().x, 1e-3f);
    const float speed = size * 0.005f;
    ArraySpec& e = arrayEdit_;
    const bool turning = e.rule == ArrayRule::Radial || e.rule == ArrayRule::Spiral;
    if (e.rule != ArrayRule::Grid) {
        ImGui::SetNextItemWidth(turning ? half : -1.0f);
        tray::SliderInt("##array_count", &e.count, 2, 64, tr("Count %d"), ImGuiSliderFlags_Logarithmic);
        edited();
        ui::HelpText("Count", nullptr, "How many items, the Part itself included (Ctrl+click to type up to 1024).", kPath);
    }
    if (turning) {
        // The axis it turns about: X, Y or Z, as three small buttons.
        ImGui::SameLine();
        const float w = (ImGui::GetContentRegionAvail().x - 2.0f * style.ItemSpacing.x) / 3.0f;
        for (int a = 0; a < 3; ++a) {
            if (a) ImGui::SameLine();
            const bool on = e.axis == a;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
            const char* labels[] = {"X##array_axis", "Y##array_axis", "Z##array_axis"};
            if (ImGui::Button(labels[a], ImVec2(w, 0)) && !on) {
                ArraySpec next = e;
                next.axis = a;
                runCommand("part_array", arrayArgs(next));
            }
            if (on) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("%s", tr("The axis the copies turn about (through Centre)"));
        }
    }
    switch (e.rule) {
    case ArrayRule::Radial:
        ImGui::SetNextItemWidth(half);
        ui::SliderInside("##array_span", &e.span, 0.0f, 360.0f, tr("Span %.0f\xc2\xb0"));
        edited();
        ui::HelpText("Span", nullptr,
                     "The angle the copies spread over: 360 makes a closed ring; less puts the last copy at the end of it.", kPath);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ImGui::DragFloat("##array_radius", &e.radius, speed, -100.0f * size, 100.0f * size, tr("Radius %.3f"));
        edited();
        ui::HelpText("Radius", nullptr, "Moves the ring's centre away from the Part, so the ring gets wider.", kPath);
        break;
    case ArrayRule::Spiral:
        ImGui::SetNextItemWidth(third);
        ui::SliderInside("##array_turns", &e.turns, 0.25f, 8.0f, tr("Turns %.2f"));
        edited();
        ui::HelpText("Turns", nullptr, "Whole turns from the first item to the last.", kPath);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(third);
        ImGui::DragFloat("##array_rise", &e.rise, speed, -1000.0f * size, 1000.0f * size, tr("Rise %.3f"));
        edited();
        ui::HelpText("Rise", nullptr, "How far the last item is from the first along the axis.", kPath);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ImGui::DragFloat("##array_radius", &e.radius, speed, -100.0f * size, 100.0f * size, tr("Radius %.3f"));
        edited();
        ui::HelpText("Radius", nullptr, "Moves the spiral's centre away from the Part, so it gets wider.", kPath);
        break;
    case ArrayRule::Linear:
        ImGui::SetNextItemWidth(-1);
        ImGui::DragFloat3("##array_offset", &e.offset.x, speed, -1000.0f * size, 1000.0f * size, "%.3f");
        edited();
        ui::HelpText("Offset", nullptr, "From one item to the next: X, Y, Z in scene units.", kPath);
        break;
    case ArrayRule::Grid:
        ImGui::SetNextItemWidth(-1);
        ImGui::DragInt3("##array_grid", &e.grid.x, 0.1f, 1, 64, "%d");
        edited();
        ui::HelpText("Grid", nullptr, "Items along X, Y and Z (up to 1024 in all).", kPath);
        ImGui::SetNextItemWidth(-1);
        ImGui::DragFloat3("##array_spacing", &e.spacing.x, speed, -1000.0f * size, 1000.0f * size, "%.3f");
        edited();
        ui::HelpText("Spacing", nullptr, "From one item to the next along X, Y and Z, in scene units.", kPath);
        break;
    case ArrayRule::None: break;
    }
    if (turning) {
        ImGui::SetNextItemWidth(full - ui::ButtonWidth(tr("Origin##array_center")) - style.ItemSpacing.x);
        ImGui::DragFloat3("##array_center", &e.center.x, speed, -1000.0f * size, 1000.0f * size, "%.3f");
        edited();
        ui::HelpText("Centre", nullptr, "A point the axis goes through: X, Y, Z in scene units.", kPath);
        ImGui::SameLine();
        ImGui::BeginDisabled(e.center == glm::vec3(0.0f));
        if (ImGui::Button(tr("Origin##array_center"), ImVec2(-1, 0))) {
            ArraySpec next = e;
            next.center = glm::vec3(0.0f);
            runCommand("part_array", arrayArgs(next));
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s", tr("Put the centre back at the scene origin"));
    }
    if (commit) {
        part.array = arrayBefore_; // (the step goes from where the drag began)
        arrayLive_ = false;
        runCommand("part_array", arrayArgs(arrayEdit_));
    }
    // Over the copies' triangle limit (core/PartArray.h kMaxArrayTriangles): fewer are shown, and Apply is refused.
    if (const int shown = partArrayShownItems(doc_, doc_.activePart); shown < part.array.items())
        ImGui::TextWrapped(tr("Showing %d of %d items: the copies' triangle limit. Lower the count to Apply."), shown,
                           part.array.items());
    else if (const int glass = partArrayGlassItems(doc_, doc_.activePart); part.glass.active() && glass < part.array.items())
        ImGui::TextWrapped(tr("%d of %d copies are drawn as glass; the rest show solid. Lower the count to see them all as glass."), glass,
                           part.array.items()); // (kMaxArrayGlassItems, kGlassArrayTriangles)
    // Apply as linked Parts, Merge into one mesh, Remove.
    if (ImGui::Button(tr("Apply##array"), ImVec2(third, 0))) runCommand("part_array_apply");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr("Make the copies Parts: linked to this one (one shared mesh), each where it is shown"));
    ui::PinControl("Apply##array");
    ImGui::SameLine();
    ImGui::BeginDisabled(doc_.linkCount(doc_.activePart) > 1);
    if (ImGui::Button(tr("Merge##array"), ImVec2(third, 0))) runCommand("part_array_apply", {{"merge", true}});
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", tr(doc_.linkCount(doc_.activePart) > 1
                                       ? "This Part shares its mesh with linked Parts: Make Unique first, or Apply"
                                       : "Merge every copy into this Part's mesh (real geometry: one mesh)"));
    ui::PinControl("Merge##array");
    ImGui::SameLine();
    if (ImGui::Button(tr("Remove##array"), ImVec2(-1, 0))) runCommand("part_array_remove");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr("Take the array away (undo brings it back)"));
    ui::PinControl("Remove##array");
}

std::string App::partFolderName(uint32_t id) const {
    const int f = doc_.partFolderIndex(id);
    return f >= 0 ? doc_.partFolders[size_t(f)].name : std::string();
}

void App::startFolderRename() {
    if (!lastCommandOk_ || doc_.partFolders.empty()) return;
    const PartFolder& f = doc_.partFolders.back(); // (the one just made)
    renamingFolder_ = f.id;
    focusRename_ = true;
    std::snprintf(renameBuffer_, sizeof renameBuffer_, "%s", f.name.c_str());
}

// A folder's header row (#96): chevron, folder, name, its triangles and an eye for all its Parts. Click folds or
// opens it, double-click renames, right-click for the rest; actions come back by the folder's name.
void App::partDropTarget(const std::string& folder, PartFolderActions& fa) {
    if (!ImGui::BeginDragDropTarget()) return;
    if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("SF_PART", ImGuiDragDropFlags_AcceptBeforeDelivery);
        p && p->DataSize >= int(sizeof(uint32_t))) {
        const std::vector<int> carried = payloadParts(*p);
        if (!carried.empty()) {
            const int from = carried.front();
            char text[256];
            if (carried.size() > 1) std::snprintf(text, sizeof text, tr("Move %d Parts into %s"), int(carried.size()), folder.c_str());
            else std::snprintf(text, sizeof text, tr("Move %s into %s"), doc_.parts[size_t(from)].name.c_str(), folder.c_str());
            partDragHint_ = text;
            if (p->IsDelivery()) {
                fa.part = from;
                fa.parts = carried;
                fa.partTo = folder;
            }
        }
    }
    ImGui::EndDragDropTarget();
}

// A Part's row as a drop target: the upper half puts the dragged Part above this row, the lower half below it (it joins
// this row's folder, or none); a line shows where. A folder's own header takes the drop into the folder (partDropTarget).
// The Part indices a drag carries (its first is the row grabbed), the ones that still exist.
std::vector<int> App::payloadParts(const ImGuiPayload& p) const {
    std::vector<int> out;
    for (int k = 0; k < p.DataSize / int(sizeof(uint32_t)); ++k) {
        uint32_t id = 0;
        std::memcpy(&id, static_cast<const char*>(p.Data) + size_t(k) * sizeof id, sizeof id);
        const int i = doc_.partIndex(id);
        if (i >= 0) out.push_back(i);
    }
    return out;
}

std::vector<int> App::partSelection(int row) const {
    if (row < 0 || row >= doc_.partCount()) return {};
    if (row != doc_.activePart && !partIsMarked(doc_.parts[size_t(row)].id)) return {row};
    std::vector<int> out;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (i == doc_.activePart || partIsMarked(doc_.parts[size_t(i)].id)) out.push_back(i);
    return out;
}

void App::duplicateParts(int row) {
    std::string indices;
    auto add = [&](int i) { indices += (indices.empty() ? "" : ",") + std::to_string(i); };
    if (row >= 0 && !partIsMarked(doc_.parts[size_t(row)].id) && row != doc_.activePart) add(row); // (a row's own menu)
    else
        for (int i = 0; i < doc_.partCount(); ++i)
            if (i == doc_.activePart || partIsMarked(doc_.parts[size_t(i)].id)) add(i);
    partMarked_.clear();
    runCommand("part_duplicate", {{"indices", indices}});
}

void App::partReorderTarget(int row, PartFolderActions& fa) {
    if (!ImGui::BeginDragDropTarget()) return;
    const ImGuiPayload* p = ImGui::AcceptDragDropPayload("SF_PART", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
    const std::vector<int> carried = p && p->DataSize >= int(sizeof(uint32_t)) ? payloadParts(*p) : std::vector<int>();
    if (!carried.empty() && std::find(carried.begin(), carried.end(), row) == carried.end()) { // (not onto one of themselves)
        const int from = carried.front();
        {
            const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
            const bool below = ImGui::GetMousePos().y > (r0.y + r1.y) * 0.5f;
            const float y = below ? r1.y : r0.y;
            ImGuiTable* table = ImGui::GetCurrentTable(); // (the line spans the whole row, not the name column)
            const float x0 = ImGui::TableGetCellBgRect(table, 0).Min.x, x1 = ImGui::TableGetCellBgRect(table, table->ColumnsCount - 1).Max.x;
            ImGui::GetWindowDrawList()->AddLine(ImVec2(x0, y), ImVec2(x1, y), theme::u32(theme::accent), 2.0f * uiScale_);
            char text[256];
            if (carried.size() > 1) std::snprintf(text, sizeof text, tr(below ? "Move %d Parts below %s" : "Move %d Parts above %s"), int(carried.size()), doc_.parts[size_t(row)].name.c_str());
            else std::snprintf(text, sizeof text, tr(below ? "Move %s below %s" : "Move %s above %s"), doc_.parts[size_t(from)].name.c_str(), doc_.parts[size_t(row)].name.c_str());
            partDragHint_ = text;
            if (p->IsDelivery()) {
                fa.part = from;
                fa.parts = carried;
                fa.reorderTo = row;
                fa.reorderBelow = below;
            }
        }
    }
    ImGui::EndDragDropTarget();
}

void App::drawPartFolderRow(int fi, float rowH, ImVec2 cellPad, PartFolderActions& fa) {
    const PartFolder& f = doc_.partFolders[size_t(fi)];
    const ImGuiStyle& style = ImGui::GetStyle();
    const float scale = uiScale_;
    int members = 0, shown = 0;
    bool hasActive = false;
    size_t tris = 0;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (doc_.parts[size_t(i)].folder != f.id) continue;
        ++members;
        shown += doc_.parts[size_t(i)].visible ? 1 : 0;
        hasActive |= i == doc_.activePart;
        tris += doc_.partMesh(i).triangleCount();
    }
    const bool visible = shown > 0;
    const float textDy = (rowH - 2.0f * cellPad.y - ImGui::GetTextLineHeight()) * 0.5f;
    ImGui::PushID(int(f.id) ^ 0x46000000);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, rowH);
    ImGui::TableSetColumnIndex(0);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float iconW = ImGui::CalcTextSize(ICON_LC_FOLDER).x;
    const float textX = iconW * 2.0f + 8.0f * scale; // chevron, folder, then the name
    if (renamingFolder_ == f.id) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + textX);
        ImGui::SetNextItemWidth(-1);
        if (focusRename_) {
            ImGui::SetKeyboardFocusHere();
            focusRename_ = false;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, 0.0f));
        const bool enter = ImGui::InputText("##rename folder", renameBuffer_, sizeof renameBuffer_,
                                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        ImGui::PopStyleVar();
        if (enter || (ImGui::IsItemDeactivatedAfterEdit() && !ImGui::IsKeyPressed(ImGuiKey_Escape))) {
            fa.rename = f.name;
            fa.renameTo = renameBuffer_;
            renamingFolder_ = 0;
        } else if (ImGui::IsItemDeactivated()) {
            renamingFolder_ = 0;
        }
    } else {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + textX);
        if (!visible) ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
        if (ImGui::Selectable((f.name + "##folder").c_str(), false,
                              ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap |
                                  ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoAutoClosePopups)) {
            fa.collapse = f.name; // (a double-click's second click folds it back)
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { // the header's own (not its eye's)
                renamingFolder_ = f.id;
                focusRename_ = true;
                std::snprintf(renameBuffer_, sizeof renameBuffer_, "%s", f.name.c_str());
            }
        }
        if (!visible) ImGui::PopStyleColor();
        partDropTarget(f.name, fa);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            ImGui::SetTooltip("%s (%d)\n%s", f.name.c_str(), members,
                              f.collapsed ? tr("Click to open, double-click to rename, drag Parts onto it")
                                          : tr("Click to fold, double-click to rename, drag Parts onto it"));
        if (ImGui::BeginPopupContextItem("##folder row")) {
            ImGui::TextDisabled("%s", f.name.c_str());
            if (ImGui::MenuItem(tr("Rename"))) {
                renamingFolder_ = f.id;
                focusRename_ = true;
                std::snprintf(renameBuffer_, sizeof renameBuffer_, "%s", f.name.c_str());
            }
            if (ImGui::MenuItem(visible ? tr("Hide its Parts") : tr("Show its Parts"), nullptr, false, members > 0))
                fa.toggle = f.name;
            if (ImGui::MenuItem(tr("Move with the gizmo"), nullptr, false, shown > 0)) fa.gizmo = f.name;
            if (ImGui::MenuItem(tr("Duplicate folder"), nullptr, false, members > 0)) fa.duplicate = f.name;
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Remove folder (keep its Parts)"))) fa.remove = f.name;
            ImGui::EndPopup();
        }
        if (hasActive && f.collapsed) { // the active Part is folded away in here: the accent bar says so
            const ImVec2 r0 = ImGui::GetItemRectMin(), r1 = ImGui::GetItemRectMax();
            const float x = ImGui::TableGetCellBgRect(ImGui::GetCurrentTable(), 0).Min.x;
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, r0.y), ImVec2(x + 2.0f * scale, r1.y), theme::u32(theme::accent));
        }
    }
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 dim = ImGui::GetColorU32(style.Colors[ImGuiCol_TextDisabled]);
        const ImU32 text = ImGui::GetColorU32(style.Colors[visible ? ImGuiCol_Text : ImGuiCol_TextDisabled]);
        dl->AddText(at, dim, f.collapsed ? ICON_LC_CHEVRON_RIGHT : ICON_LC_CHEVRON_DOWN);
        dl->AddText(ImVec2(at.x + iconW + 4.0f * scale, at.y), text, f.collapsed ? ICON_LC_FOLDER : ICON_LC_FOLDER_OPEN);
    }
    ImGui::TableSetColumnIndex(2);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
    if (members) {
        const std::string t = shortCount(tris);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(t.c_str()).x);
        ImGui::TextDisabled("%s", t.c_str());
    }
    ImGui::TableSetColumnIndex(4);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + textDy);
    const ImVec2 eyePos = ImGui::GetCursorScreenPos();
    const ImVec2 eyeSize(ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight());
    ImGui::BeginDisabled(members == 0);
    if (ImGui::InvisibleButton(("##eye folder " + f.name).c_str(), eyeSize)) fa.toggle = f.name;
    ImGui::EndDisabled();
    const bool eyeHovered = ImGui::IsItemHovered();
    if (eyeHovered) ImGui::SetTooltip(tr(visible ? "Hide the Parts in %s" : "Show the Parts in %s"), f.name.c_str());
    const ImU32 eyeCol = ImGui::GetColorU32(eyeHovered ? style.Colors[ImGuiCol_ButtonHovered]
                                            : visible  ? style.Colors[ImGuiCol_Text]
                                                       : style.Colors[ImGuiCol_TextDisabled]);
    if (members)
        drawEye(ImGui::GetWindowDrawList(), ImVec2(eyePos.x + eyeSize.x * 0.5f, eyePos.y + eyeSize.y * 0.5f),
                ImGui::GetTextLineHeight() * 0.8f, visible, eyeCol);
    ImGui::PopID();
}

void App::drawSymmetryOriginHint() {
    // Only for plain mirror planes through the world's centre: Local symmetry follows the Part, so it can't be off it.
    if (symmetry_.local || !(symmetry_.x || symmetry_.y || symmetry_.z) || !hintShown("symmetry_off_plane")) return;
    if (doc_.mesh.vertexCount() == 0 || drag_ != Drag::None || previewLod_ >= 0) return;
    // The bounds of the active Part, worked out again only when it changed (not every frame of a big mesh).
    const std::array<uint64_t, 3> key = {doc_.undo.revision(), uint64_t(doc_.activePart), uint64_t(doc_.mesh.vertexCount())};
    if (key != symmetryBoundsKey_) {
        symmetryBoundsKey_ = key;
        const AABB b = doc_.mesh.bounds();
        symmetryOffPlane_ = false;
        const bool on[3] = {symmetry_.x, symmetry_.y, symmetry_.z};
        for (int a = 0; a < 3 && b.valid(); ++a) {
            const float extent = b.max[a] - b.min[a], centre = 0.5f * (b.max[a] + b.min[a]);
            // The plane misses the middle half of the Part: a Part beside the model, not one that straddles it.
            if (on[a] && extent > 1e-6f && std::fabs(centre) > 0.25f * extent) symmetryOffPlane_ = true;
        }
    }
    if (!symmetryOffPlane_) return;
    const uint32_t id = doc_.activePartInfo().id;
    const double now = ImGui::GetTime();
    const auto it = symmetryHintStart_.try_emplace(id, now).first;
    constexpr double kShownFor = 20.0; // once per Part: it goes by itself
    if (now - it->second > kShownFor) return;
    redrawIn(kShownFor - (now - it->second) + 0.1);
    const CanvasRect c = wholeCanvasRect();
    drawViewportHint("symmetry_off_plane",
                     tr("Symmetry is on, but this Part is off the mirror plane, so strokes won't mirror where you expect."),
                     IM_COL32(255, 196, 64, 255), c.y + timelineTopInset_ + 8.0f * uiScale_, "Center on origin",
                     [this] { runCommand("center_on_origin", {}); });
}

void App::drawSymmetryLine() {
    symmetryLinesDrawn_ = 0;
    if (!uiPrefs_.showSymmetryLine || cleanView_ || polyMode_ || previewLod_ >= 0) return;
    if (!(symmetry_.x || symmetry_.y || symmetry_.z) || doc_.mesh.vertexCount() == 0 || !doc_.activePartInfo().visible) return;
    // The active Part's bounds, worked out again only when it changed (not every frame of a big mesh).
    const std::array<uint64_t, 3> key = {doc_.undo.revision(), uint64_t(doc_.activePart), uint64_t(doc_.mesh.vertexCount())};
    if (key != symmetryLineKey_) {
        symmetryLineKey_ = key;
        symmetryLineBox_ = doc_.mesh.bounds();
    }
    if (!symmetryLineBox_.valid()) return;
    refreshSymmetryPivot();
    // Each plane: through the origin (Local: the Part's centre) with the world axis (Local: the Part's own) as its normal;
    // drawn as a square a little wider than the Part, centred on the Part's bounds. Edge-on (a front view for X) it is a line.
    const glm::vec3 centre = 0.5f * (symmetryLineBox_.min + symmetryLineBox_.max);
    const glm::vec3 size = symmetryLineBox_.max - symmetryLineBox_.min;
    const float half = 0.55f * std::max({size.x, size.y, size.z});
    if (!(half > 0.0f) || !std::isfinite(half)) return;
    const glm::vec3 origin = symmetry_.local ? symmetry_.pivot : glm::vec3(0.0f);
    const glm::mat3 frame = symmetry_.local ? symmetry_.frame : glm::mat3(1.0f);
    const bool on[3] = {symmetry_.x, symmetry_.y, symmetry_.z};
    static constexpr ImU32 kColour[3] = {IM_COL32(236, 96, 96, 255), IM_COL32(104, 204, 118, 255), IM_COL32(100, 156, 240, 255)}; // (the axis gizmo's X, Y, Z)
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const CanvasRect cr = canvasRect();
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const auto alpha = [](ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | (ImU32(a) << IM_COL32_A_SHIFT); };
    for (int a = 0; a < 3; ++a) {
        if (!on[a]) continue;
        const glm::vec3 n = frame[a], u = frame[(a + 1) % 3], v = frame[(a + 2) % 3];
        const glm::vec3 c = centre - n * glm::dot(n, centre - origin); // the Part's middle, put on the plane
        ImVec2 p[4];
        bool ok = true;
        const glm::vec3 corner[4] = {c - u * half - v * half, c + u * half - v * half, c + u * half + v * half, c - u * half + v * half};
        for (int k = 0; k < 4 && ok; ++k) ok = partProject(corner[k], p[k]);
        if (!ok) continue; // (behind the camera: a huge zoom)
        // (outline only: a tinted fill from a corner covers the model, and the far planes' edges draw over it)
        dl->AddQuad(p[0], p[1], p[2], p[3], alpha(kColour[a], 170), 1.5f * uiScale_);
        ++symmetryLinesDrawn_;
    }
    dl->PopClipRect();
}

const std::vector<std::string>& insertShapeTypes() {
    static const std::vector<std::string> types = {"sphere", "cube", "cylinder", "cone", "torus", "capsule", "pipe", "quadsphere"};
    return types;
}

std::string insertShapeLabel(const std::string& type) {
    if (type == "quadsphere") return "Quad Sphere";
    std::string label = type;
    if (!label.empty()) label[0] = char(std::toupper(static_cast<unsigned char>(label[0])));
    return label;
}

void App::startInsertTile(const std::string& source) {
    if (source == "set-file") {
        sf::dialogs::openFile(onAppendChosen, &dialogRequests_[int(FileAction::InsertSet)], window_, kInsertFilters, 2, nullptr, false);
    } else if (source == "set-folder") {
        sf::dialogs::openFolder(onAppendChosen, &dialogRequests_[int(FileAction::InsertSet)], window_, nullptr, false);
    } else if (source.rfind("set:", 0) == 0) {
        chooseInsertSet(source.substr(4));
    } else if (source.rfind("shape:", 0) == 0) {
        insertType_ = source.substr(6);
        insertMeshKey_.clear();
        insertMeshValue_.clear();
        status_ = "Insert " + insertShapeLabel(insertType_) + ": drag on the model to place it. Esc or a brush stops.";
    }
}

bool App::insertTileActive(const std::string& source) const {
    if (source.rfind("shape:", 0) == 0) return insertType_ == source.substr(6);
    if (source.rfind("set:", 0) == 0) return insertSetActive() && insertSet_.path == source.substr(4);
    return false;
}

void App::chooseInsertSet(const std::string& path) {
    InsertSetState set;
    std::string error;
    if (!listInsertSet(path, set.items, error)) {
        status_ = error;
        return;
    }
    set.path = path;
    insertSet_ = std::move(set);
    insertType_ = "mesh";
    insertMeshKey_ = "set";
    insertMeshValue_ = path;
    selectInsertSetItem(0);
}

void App::selectInsertSetItem(int index) {
    const int n = int(insertSet_.items.size());
    if (!n) return;
    insertSet_.index = ((index % n) + n) % n;
    status_ = "Insert " + insertSet_.items[size_t(insertSet_.index)].name + " (" + std::to_string(insertSet_.index + 1) +
              " of " + std::to_string(n) + "): drag on the model; [ and ] step through the set. Esc or a brush stops.";
}

// The insert set's picker: a thumbnail per item, the one a drag inserts outlined; open while inserting from a set.
void App::drawInsertSetPicker() {
    if (!insertSetActive()) return;
    const float s = uiScale_, tile = 72.0f * s;
    const CanvasRect c = wholeCanvasRect();
    // Bottom left of the canvas: clear of the timeline strip and the view figure at the top.
    ImGui::SetNextWindowPos(ImVec2(c.x + 12.0f * s, c.y + c.h - 12.0f * s), ImGuiCond_Appearing, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(tile * 2.5f, 0), ImVec2(tile * 5.6f, c.h * 0.7f));
    bool open = true;
    const std::string title = std::string(tr("Insert set")) + "###insertset";
    if (ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing)) {
        const auto set = pathFromUtf8(insertSet_.path).lexically_normal();
        std::string name = pathToUtf8(set.has_filename() ? set.filename() : set.parent_path().filename());
        const BuiltinInsertSet* builtin = nullptr;
        for (const BuiltinInsertSet& b : builtinInsertSets())
            if (insertSet_.path == std::string(kBuiltinInsertSetPrefix) + b.id) builtin = &b;
        if (builtin) name = tr(builtin->name);
        ImGui::TextDisabled("%s  (%d)", name.c_str(), int(insertSet_.items.size()));
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const int perRow = std::clamp(int(insertSet_.items.size()), 1, 5);
        for (size_t i = 0; i < insertSet_.items.size(); ++i) {
            const InsertSetItem& it = insertSet_.items[i];
            if (i % size_t(perRow)) ImGui::SameLine(0, spacing);
            const std::string id = "##insertset" + std::to_string(i);
            const std::string label = builtin ? tr(it.name) : it.name; // a built-in set's names are ours to translate
            if (AssetTile(id.c_str(), thumbs_.insertSetItem(it.file, it.object), ICON_LC_BOX, label, tile,
                          int(i) == insertSet_.index))
                selectInsertSetItem(int(i));
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", label.c_str());
        }
        AssetTileHoverGlow();
        ImGui::TextDisabled("%s", tr("[ / ] previous / next   Esc stops"));
    }
    ImGui::End();
    if (!open) {
        insertType_.clear();
        status_ = "Insert off";
    }
}

void App::askCancelPose() {
    const int moves = figurePoseMoves(doc_);
    if (moves == 0) { // nothing to lose (scripts call figure_pose_cancel directly)
        runCommand("figure_pose_cancel");
        return;
    }
    partConfirm_ = {"Discard the pose?",
                    "Drop the pose (" + std::to_string(moves) + (moves == 1 ? " move" : " moves") +
                        ") and show the Parts as they were?\nCtrl+Z brings it back.",
                    tr("Discard"), "figure_pose_cancel", tr("Keep posing")};
    openPartConfirm_ = true;
}

void App::drawPartPopups() {
    drawInsertSetPicker();
    const std::string popup = partConfirm_.title + "###" + partConfirm_.command;
    if (openPartConfirm_) {
        ImGui::OpenPopup(popup.c_str());
        openPartConfirm_ = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    // Deleting is the one that loses a Part; merging can't be undone and asks to be sure.
    const theme::Role role = partConfirm_.command == "part_delete" ? theme::Role::Danger : theme::Role::Warning;
    ui::PushRole(role);
    const bool began = ImGui::BeginPopupModal(popup.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopRole();
    if (!began) return;
    ui::RoleStrip(role);
    ImGui::TextUnformatted(partConfirm_.message.c_str());
    ImGui::Spacing();
    const float w = 110.0f * uiScale_;
    if (!partConfirm_.keep.empty()) { // the safe choice first: Enter and Esc keep, only a click on the other goes ahead
        const float kw = std::max(w, ImGui::CalcTextSize(partConfirm_.keep.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        if (ImGui::Button(partConfirm_.keep.c_str(), ImVec2(kw, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter) ||
            ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button(partConfirm_.button.c_str(), ImVec2(w, 0))) {
            ImGui::CloseCurrentPopup();
            runCommand(partConfirm_.command);
        }
        ImGui::EndPopup();
        return;
    }
    if (ImGui::Button(partConfirm_.button.c_str(), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
        ImGui::CloseCurrentPopup();
        runCommand(partConfirm_.command);
    }
    for (const PartConfirm::Choice& c : partConfirm_.choices) { // (the way out of a merge that would z-fight)
        ImGui::SameLine();
        if (ImGui::Button(c.label.c_str(), ImVec2(w, 0))) {
            ImGui::CloseCurrentPopup();
            runCommand(c.command, c.args);
            if (!c.then.empty() && lastCommandOk_) runCommand(c.then, c.thenArgs);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", c.tip.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel"), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// X-Ray's strength: how much the see-through Parts let through, 0% (solid) to 100% (a faint ghost); the default 70% is
// the look X-Ray always had. Display only (RenderSettings::xrayOpacity): nothing in the material, the mesh or an export
// reads it. Shown while X-Ray is on (the panels keep their layout otherwise); a reference image behind the model
// stays visible while sculpting.
void App::drawSeeThroughSlider(const char* id, bool alwaysShown, float width) {
    if (!renderSettings_.xray && !alwaysShown) return;
    ImGui::BeginDisabled(!renderSettings_.xray); // (the Quick Menu keeps its layout: the slider waits, grey, until X-Ray is on)
    float percent = std::round((1.0f - renderSettings_.xrayOpacity) * 100.0f);
    ImGui::SetNextItemWidth(width);
    if (ui::SliderInside(id, &percent, 0.0f, 100.0f, "See-through %.0f%%"))
        renderSettings_.xrayOpacity = std::clamp(1.0f - percent / 100.0f, kXrayMinOpacity, 1.0f);
    ui::HelpText("See-through", nullptr,
                 "How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the "
                 "view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with "
                 "the project; Ctrl+click to type.",
                 "Tool > Parts");
    ImGui::EndDisabled();
}

} // namespace sf
