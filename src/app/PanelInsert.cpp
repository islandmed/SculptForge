// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Insert brushes: the primitives and insert sets as brushes (picker, bottom shelf, keys, Search), the Insert bar shown
// while one is chosen (add as a Part of its own or into this one, where the Gizmo's pivot lands, masking, Done), and
// picking where a press puts the piece. The placing itself is insert_primitive / insert_mesh (core/Parts.cpp).
#include "app/App.h"
#include "app/Pickers.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "app/LibraryBrowser.h"
#include "core/Mannequins.h"
#include "core/Multires.h"
#include "core/Parts.h"
#include "core/Undo.h"
#include "core/Primitives.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace sf {

void App::registerInsertActions() {
    auto add = [this](std::string id, std::string label, const char* icon, std::string description, std::function<void()> run,
                      std::function<bool()> checked = nullptr) {
        Action a;
        a.id = std::move(id);
        a.label = std::move(label);
        a.icon = icon;
        a.palette = "Brush > Insert";
        a.description = std::move(description);
        a.run = std::move(run);
        a.checked = std::move(checked);
        actions_.add(std::move(a));
    };
    for (const std::string& t : insertShapeTypes()) {
        const std::string source = "shape:" + t;
        add("brush.insert_" + t, "Insert " + insertShapeLabel(t), ICON_LC_BOX,
            "Press on the model and drag: the shape is put there, sized and turned by the drag.",
            [this, source, t] {
                BrushItem item;
                item.kind = BrushItem::Kind::Insert;
                item.path = source;
                item.name = insertShapeLabel(t);
                PickerUi::select(*this, item);
            },
            [this, source] { return insertTileActive(source); });
    }
    add("insert.new_part", "Insert as a new Part", nullptr,
        "On: what an Insert brush puts down is a Part of its own, placed on whichever Part you press on. Off: it joins "
        "the active Part as a new face group.",
        [this] { setInsertNewPart(!insertNewPart()); }, [this] { return insertNewPart(); });
    const char* const pivots[] = {"insert.pivot_base", "insert.pivot_click", "insert.pivot_centre"};
    const char* const names[] = {"Insert pivot: base", "Insert pivot: clicked point", "Insert pivot: centre"};
    const char* const about[] = {"After an insert the Gizmo's pivot sits at the foot of the new piece, its axes along the surface.",
                                 "After an insert the Gizmo's pivot sits on the point you pressed, its axes along the surface.",
                                 "After an insert the Gizmo's pivot sits at the centre of the new piece."};
    for (int i = 0; i < 3; ++i)
        add(pivots[i], names[i], nullptr, about[i], [this, i] { uiPrefs_.insertPivotAt = i; },
            [this, i] { return uiPrefs_.insertPivotAt == i; });
}

bool App::insertNewPart() const { return insertForcePart_ || uiPrefs_.insertNewPart; }

void App::setInsertNewPart(bool on) {
    insertForcePart_ = false;
    uiPrefs_.insertNewPart = on;
}

void App::stopInsert() {
    insertType_.clear();
    insertForcePart_ = false;
}

void App::chainInsertUndo() {
    // Each Part keeps its own history: taking a piece away has to land on the Part that was active before the press
    // (often the piece placed last), or its step is out of reach of the next Ctrl+Z.
    if (UndoRecord* r = doc_.undo.lastUndo(); r && r->part && insertFrom_ && doc_.activePartInfo().id != insertFrom_)
        r->part->returnTo = insertFrom_;
    insertFrom_ = 0;
}

// The surface an Insert press lands on. New-Part mode takes whichever visible Part is in front (and makes it the active
// one when `select`, so the piece is placed in its space); otherwise only the active Part, as brushes do.
bool App::insertPick(float x, float y, RayHit& hit, bool select) {
    if (insertNewPart()) {
        RayHit there;
        const int part = pickPartExact(x, y, &there);
        if (select) insertFrom_ = doc_.activePartInfo().id;
        if (part >= 0 && part != doc_.activePart) {
            if (select) {
                runCommand("part_select", {{"index", double(part)}});
                return pick(x, y, hit);
            }
            // (the preview: the same point, seen in the active Part's space)
            const glm::mat4 to = glm::inverse(doc_.activePartInfo().transform) * doc_.parts[size_t(part)].transform;
            hit = there;
            hit.position = glm::vec3(to * glm::vec4(there.position, 1.0f));
            hit.normal = glm::normalize(glm::mat3(to) * there.normal);
            return true;
        }
    }
    return pick(x, y, hit);
}

void App::styleInsertArgs(Args& args) const {
    args["size"] = argNumber(args, "size", 0.2) * double(insertRollScale_);
    args["twist"] = argNumber(args, "twist", 0.0) + double(insertRollTurn_);
    args["conform"] = double(insertConform_);
    args["sink"] = double(insertSink_);
}

void App::rollInsert() {
    const auto unit = [this] { return float(insertRng_() >> 8) / float(1u << 24); }; // [0, 1), the same everywhere
    const float a = unit(), b = unit();
    insertRollScale_ = 1.0f + insertSizeJitter_ * (2.0f * a - 1.0f);
    insertRollTurn_ = insertTurnJitter_ * (2.0f * b - 1.0f);
}

// After a piece went in: the set moves on as Variations says, and the next size and turn are rolled.
void App::advanceInsert() {
    rollInsert();
    if (!insertSetActive() || insertVary_ == 0) return;
    const std::string said = status_; // (the insert's own line stays; the set window shows which comes next)
    const int count = int(insertSet_.items.size());
    selectInsertSetItem(insertVary_ == 1 ? insertSet_.index + 1 : int(insertRng_() % uint32_t(count)));
    status_ = said;
}

// The visible Part right under the pointer (no near-miss tolerance: a piece lands where you press), or -1.
int App::pickPartExact(float x, float y, RayHit* hit) {
    return pickPartAt(doc_, [this](float px, float py, glm::vec3& o, glm::vec3& d) { canvasRay(px, py, o, d); }, x, y, 0.0f, -1, hit);
}

bool App::dropPartOnModel(float x, float y, Args what) {
    RayHit hit;
    const int part = pickPartExact(x, y, &hit);
    if (part < 0) return false;
    const DrawingPanels atOnce(*this, false); // (where it was let go is read from the model as it stands)
    insertFrom_ = doc_.activePartInfo().id;
    if (part != doc_.activePart) runCommand("part_select", {{"index", double(part)}});
    what["x"] = double(hit.position.x);
    what["y"] = double(hit.position.y);
    what["z"] = double(hit.position.z);
    what["nx"] = double(hit.normal.x);
    what["ny"] = double(hit.normal.y);
    what["nz"] = double(hit.normal.z);
    static const char* const kPivots[] = {"base", "click", "centre"};
    what["pivot"] = std::string(kPivots[uiPrefs_.insertPivotAt]);
    runCommand("part_append", withSymmetryArgs(std::move(what)));
    if (lastCommandOk_) chainInsertUndo();
    return true;
}

namespace {
// The Insert shape a Library primitive is ("sphere"), or "" for one Insert has no tile for (the plane).
std::string primitiveInsertShape(const AssetEntry& e) {
    std::string type = primitiveName(Primitive(e.index));
    for (char& c : type) c = char(std::tolower(static_cast<unsigned char>(c)));
    const std::vector<std::string>& shapes = insertShapeTypes();
    return std::find(shapes.begin(), shapes.end(), type) == shapes.end() ? std::string() : type;
}
} // namespace

bool App::canPlaceFromLibrary(const AssetEntry& e) const {
    if (e.kind == AssetKind::Primitive) return !primitiveInsertShape(e).empty();
    if (e.kind != AssetKind::Mesh) return false;
    std::string ext = pathToUtf8(pathFromUtf8(e.path).extension());
    for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (ext != ".obj" && ext != ".ply" && ext != ".glb" && ext != ".gltf") return false; // (insert_mesh's formats)
    return !mannequinForPath(library_.mannequins, e.path);                              // (a posable figure, not a piece)
}

bool App::armInsertFromLibrary(const AssetEntry& e) {
    if (!canPlaceFromLibrary(e)) return false;
    leaveDrawModes();
    if (e.kind == AssetKind::Primitive) {
        startInsertTile("shape:" + primitiveInsertShape(e));
    } else {
        insertType_ = "mesh";
        insertMeshKey_ = "file";
        insertMeshValue_ = e.path;
        status_ = "Insert " + e.name + ": drag on the model to place it as a new Part. Esc or a brush stops.";
    }
    insertForcePart_ = true;
    return true;
}

// The Insert bar, shown while an Insert brush is chosen: the set's pieces (for a set), then the options and Done.
void App::drawInsertBar() {
    if (insertType_.empty() || insertType_ == "cutter") return;
    // An open tray or phone sheet has the screen (the tray holds the Insert shapes): the bar comes back when it closes.
    if (uiPrefs_.preview2027 && (p27_.barTray != 0 || p27_.sheet != 0)) return;
    const float s = uiScale_, tile = 72.0f * s;
    const CanvasRect c = wholeCanvasRect();
    // Bottom left of the canvas, above the bottom bar: the Brush button stays free to pick another shape.
    float floor = c.y + c.h;
    if (uiPrefs_.preview2027 && p27_.dock.h > 0.0f) floor = std::min(floor, p27_.dock.y);
    floor -= 12.0f * s;
    ImGui::SetNextWindowPos(ImVec2(c.x + 12.0f * s, floor), ImGuiCond_Appearing, ImVec2(0.0f, 1.0f));
    const float room = std::max(floor - c.y - 12.0f * s, tile);
    ImGui::SetNextWindowSizeConstraints(ImVec2(tile * 2.5f, 0),
                                        ImVec2(tile * 6.2f, ui::TouchLayout() ? room : std::min(room, c.h * 0.7f)));
    bool open = true;
    const std::string title = std::string(tr("Insert")) + "###insertbar";
    if (ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing)) {
        if (insertSetActive()) {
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
        } else {
            std::string what = insertMeshKey_ == "file" ? pathToUtf8(pathFromUtf8(insertMeshValue_).stem()) : insertMeshValue_;
            if (insertType_ != "mesh") what = tr(insertShapeLabel(insertType_).c_str());
            ImGui::TextUnformatted(what.c_str());
        }
        ImGui::Separator();
        const float h = std::max(ImGui::GetFrameHeight(), ui::TouchLayout() ? 44.0f * s : 0.0f);
        const float labelW = std::max({ImGui::CalcTextSize(tr("Add to")).x, ImGui::CalcTextSize(tr("Pivot")).x,
                                       ImGui::CalcTextSize(tr("Mask")).x,
                                       insertSetActive() ? ImGui::CalcTextSize(tr("Variations")).x : 0.0f}) + 12.0f * s;
        const float sliderW = std::max({ImGui::CalcTextSize(tr("Conform")).x, ImGui::CalcTextSize(tr("Sink depth")).x,
                                        ImGui::CalcTextSize(tr("Random size")).x, ImGui::CalcTextSize(tr("Random turn")).x}) +
                              12.0f * s;
        // One labelled row of choices, the chosen one filled.
        const auto row = [&](const char* name, std::initializer_list<const char*> choices, std::initializer_list<const char*> tips, int chosen) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", tr(name));
            int picked = -1, i = 0;
            for (const char* choice : choices) {
                if (i == 0) ImGui::SameLine(labelW);
                else ImGui::SameLine(0.0f, 2.0f * s);
                const bool on = i == chosen;
                if (on) {
                    ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
                    ImGui::PushStyleColor(ImGuiCol_Text, theme::textOnAccent);
                }
                const std::string label = std::string(tr(choice)) + "###" + choice;
                if (ImGui::Button(label.c_str(), ImVec2(0.0f, h))) picked = i;
                if (on) ImGui::PopStyleColor(3);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr(tips.begin()[i]));
                ++i;
            }
            return picked;
        };
        if (const int p = row("Add to", {"This Part", "New Part"},
                              {"The piece joins the active Part as a new face group.",
                               "The piece is a Part of its own, placed on whichever Part you press on."},
                              insertNewPart() ? 1 : 0);
            p >= 0)
            setInsertNewPart(p == 1);
        if (const int p = row("Pivot", {"Base", "Clicked point", "Centre"},
                              {"The Gizmo's pivot lands at the foot of the new piece.",
                               "The Gizmo's pivot lands on the point you pressed.",
                               "The Gizmo's pivot lands at the centre of the new piece."},
                              uiPrefs_.insertPivotAt);
            p >= 0)
            uiPrefs_.insertPivotAt = p;
        if (!insertNewPart()) {
            if (const int p = row("Mask", {"Nothing", "Piece", "Original"},
                                  {"Insert changes no mask.", "The inserted piece is masked.",
                                   "The model that was there is masked, the new piece is free."},
                                  uiPrefs_.insertMask);
                p >= 0)
                uiPrefs_.insertMask = p;
        }
        const auto slider = [&](const char* name, float* v, float lo, float hi, float reset, const char* format, const char* tip) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", tr(name));
            ImGui::SameLine(sliderW);
            ImGui::SetNextItemWidth(-1.0f);
            const bool changed = ImGui::SliderFloat((std::string("###") + name).c_str(), v, lo, hi, format, ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tr(tip));
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                *v = reset;
                rollInsert();
            }
            if (changed) rollInsert();
        };
        const bool folds = ui::TouchLayout();
        const auto done = [&](const std::string& label) {
            if (ImGui::Button((label + "###Done").c_str(), ImVec2(-1.0f, h))) open = false;
        };
        // Touch: Done sits beside More, above what More opens, so it never scrolls out of a finger's reach.
        if (folds) {
            const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ImGui::Button((std::string(tr("More")) + "###More").c_str(), ImVec2(half, h))) insertMore_ = !insertMore_;
            ImGui::SameLine();
            done(tr("Done"));
        }
        if (!folds || insertMore_) {
            slider("Conform", &insertConform_, 0.0f, 1.0f, 0.0f, "%.2f",
                   "How far the piece bends to hug the surface: 0 keeps its shape, 1 follows the surface. Right-click resets.");
            slider("Sink depth", &insertSink_, -1.0f, 1.0f, -0.5f, "%.2f",
                   "In the piece's heights: -0.5 half in, 0 resting on the surface, -1 wholly under. Right-click resets.");
            if (insertSetActive()) {
                if (const int p = row("Variations", {"Same item", "Next in set", "Random from set"},
                                      {"Every press places the item shown.", "Each press places the next item of the set.",
                                       "Each press places a random item of the set."},
                                      insertVary_);
                    p >= 0)
                    insertVary_ = p;
            }
            slider("Random size", &insertSizeJitter_, 0.0f, 0.5f, 0.0f, "%.2f",
                   "Each piece comes a little larger or smaller, by up to this share. Right-click resets.");
            slider("Random turn", &insertTurnJitter_, 0.0f, 180.0f, 0.0f, "%.0f",
                   "Each piece is turned about the surface normal by up to this many degrees. Right-click resets.");
        }
        if (!insertNewPart() && subdivLevelCount(doc_.mesh) > 0)
            ImGui::TextWrapped("%s", tr("This Part has levels: the piece becomes a new Part, so no level changes."));
        if (!folds) done(std::string(tr("Done")) + "  (Esc)");
        // It opened anchored by its bottom but grows downward (a set after a single shape, Variations): keep it on the canvas.
        const ImVec2 pos = ImGui::GetWindowPos();
        const float over = pos.y + ImGui::GetWindowSize().y - floor;
        if (over > 0.5f) ImGui::SetWindowPos(ImVec2(pos.x, pos.y - over));
    }
    ImGui::End();
    if (!open) {
        stopInsert();
        status_ = "Insert off";
    }
}

} // namespace sf
