// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Benches (Benches.h): switching, editing, resetting and sharing them. The tab strip itself is drawn in Shell.cpp
// (drawBenchBar). A switch only swaps App::layout_: the model, the brush, the mask, the selection and the camera are
// never touched, and the layout work is the same as a layout preset's (nothing is rebuilt or loaded).
#include "app/App.h"
#include "app/I18n.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <IconsLucide.h>

#include <algorithm>

namespace sf {

Bench* App::findBench(const std::string& id) {
    for (Bench& b : benches_.benches)
        if (b.id == id) return &b;
    return nullptr;
}

std::string App::benchShownName(const Bench& b) const {
    if (!b.builtIn()) return b.name;
    // (literal tr() calls: the translation tables' coverage check sees each name)
    return b.id == "paint" ? tr("Paint") : b.id == "pose" ? tr("Pose") : b.id == "topology" ? tr("Topology") : b.id == "render" ? tr("Render") : tr("Sculpt");
}

Json App::benchesJsonNow() const {
    BenchState s = benches_;
    for (Bench& b : s.benches)
        if (b.id == s.active) b.layout = toAutosaveJson(layout_);
    return benchesToJson(s);
}

// Our ui.json's "benches". A file from before Benches has none: its layout becomes the Sculpt Bench, untouched.
// An imported layout file (own false) replaces the layout in use, which is the active Bench's: the Benches stay.
void App::readBenches(const Json& j, bool own, bool hadLayout) {
    if (!own) return;
    benches_ = benchesFromJson(j);
    benchBeginner_ = false;
    (void)hadLayout;
}

// The calm 2027 layout folds the left rail and the brush row for the person, not for one Bench: a switch or a reset keeps them as they are
// on screen (else every Bench change would unfold them again).
void App::keepCalmShelves(UiLayout& next) const {
    constexpr int kCalmBits = (1 << kShelfLeft) | (1 << kShelfBottom);
    if (calm2027()) next.shelvesHidden = (next.shelvesHidden & ~kCalmBits) | (layout_.shelvesHidden & kCalmBits);
}

void App::switchBench(std::string id) {
    Bench* to = findBench(id);
    if (!to) {
        status_ = "No Bench " + id;
        lastCommandOk_ = false;
        return;
    }
    if (id != benches_.active) {
        if (Bench* from = findBench(benches_.active)) from->layout = toAutosaveJson(layout_);
        UiLayout next;
        std::string err;
        if (to->layout.isObject() && fromJson(to->layout, next, err, uiPrefs_.shellLayout)) keepPersonalLayout(next, layout_);
        else next = builtinBenchLayout(to->builtIn() ? id : "sculpt", uiPrefs_.shellLayout, layout_, benchBeginner_ && id == "sculpt", calm2027());
        next.rightTrayPeek = layout_.rightTrayPeek;
        keepCalmShelves(next);
        layout_ = std::move(next);
        benches_.active = id;
        collapsedPalettes_.clear();
        starredHere_.clear();
    tempShown_.clear();
        dropdown_.clear();
        updateCameraAspect();
        noteLayoutChanged();
    }
    uiPrefs_.hiddenHints.insert("benches"); // (a switch: the tabs are understood, their hint has done its job)
    if (to->mode == "paint") paintMode_ = true;
    else if (to->mode == "sculpt") paintMode_ = false;
    if (!uiPrefs_.benchTabs) status_ = std::string(tr("Bench:")) + " " + benchShownName(*to); // (the tabs show it already)
    lastCommandOk_ = true;
    redrawIn(0.0);
}

void App::resetBench(std::string id) {
    if (!findBench(id)) return;
    switchBench(id);
    if (!backUpBeforeReset("Reset Bench")) return;
    Bench* b = findBench(id);
    UiLayout fresh = builtinBenchLayout(b->builtIn() ? id : "sculpt", uiPrefs_.shellLayout, layout_, benchBeginner_ && id == "sculpt", calm2027());
    keepCalmShelves(fresh);
    layout_ = std::move(fresh);
    if (b->builtIn()) b->layout = Json();
    collapsedPalettes_.clear();
    dropdown_.clear();
    updateCameraAspect();
    noteLayoutChanged();
    status_ = std::string(tr("Bench reset:")) + " " + benchShownName(*b) + " - " + tr("Undo last reset brings back the one you had");
    lastCommandOk_ = true;
    noteResetDone();
}

std::string App::newBench(const std::string& copyOf, bool everyTool) {
    size_t users = 0;
    for (const Bench& b : benches_.benches) users += b.builtIn() ? 0 : 1;
    if (users >= kBenchMax) {
        status_ = "Up to 16 Benches of your own: delete one first";
        lastCommandOk_ = false;
        return {};
    }
    const std::string from = copyOf.empty() ? benches_.active : copyOf;
    Bench b;
    b.id = newBenchId(benches_);
    for (int n = 1;; ++n) { // "My Bench", "My Bench 2", ...
        b.name = std::string(tr("My Bench")) + (n > 1 ? " " + std::to_string(n) : std::string());
        if (std::none_of(benches_.benches.begin(), benches_.benches.end(), [&](const Bench& o) { return o.name == b.name; })) break;
    }
    if (const Bench* src = findBench(from)) {
        b.mode = src->mode;
        if (from == benches_.active) b.layout = toAutosaveJson(layout_);
        else b.layout = src->layout.isObject() ? src->layout
                                               : toAutosaveJson(builtinBenchLayout(from, uiPrefs_.shellLayout, layout_, false, calm2027()));
    } else {
        b.layout = toAutosaveJson(layout_);
    }
    const std::string id = b.id;
    benches_.benches.push_back(std::move(b));
    switchBench(id);
    if (everyTool) {
        layout_.toolSections.clear();
        noteLayoutChanged();
    }
    return id;
}

// This Bench's sections, top to bottom: its list, or (an empty list: every section) the Tool palette's own order.
std::vector<std::string> App::benchSectionOrder() const {
    if (!layout_.toolSections.empty()) return layout_.toolSections;
    if (toolSecTable_.empty()) return toolSectionsSeen_;
    std::vector<std::string> ids;
    for (const auto& [id, title] : toolSecTable_) ids.push_back(id);
    return ids;
}

void App::hideBenchSection(const std::string& id) {
    if (id.rfind("tool.", 0) != 0) return;
    if (layout_.toolSections.empty()) layout_.toolSections = benchSectionOrder(); // (all of them, as drawn)
    auto& v = layout_.toolSections;
    v.erase(std::remove(v.begin(), v.end(), id), v.end());
    if (v.empty()) v.push_back("tool.part"); // (an empty list means every section: Parts stays)
    auto& open = layout_.openSubpalettes;
    open.erase(std::remove(open.begin(), open.end(), id), open.end());
    tempShown_.erase(std::remove(tempShown_.begin(), tempShown_.end(), id), tempShown_.end());
    noteLayoutChanged();
    status_ = calm2027() ? tr("Hidden on this Bench - All tools at the bottom of the panel has it") // (the status is the one line of feedback)
                         : tr("Section hidden on this Bench - More sections at the bottom of the palette shows them all again");
    lastCommandOk_ = true;
}

void App::showAllBenchSections() {
    layout_.toolSections.clear(); // every section on this Bench (Reset this Bench brings the short list back)
    noteLayoutChanged();
    status_ = tr("Every Tool section is on this Bench now - right-click its tab > Reset this Bench for the short list");
    lastCommandOk_ = true;
}

bool App::deleteBench(std::string id) { // (by value: switchBench below changes benches_.active, which callers pass)
    const Bench* b = findBench(id);
    if (!b || b->builtIn()) return false;
    if (benches_.active == id) switchBench("sculpt");
    benches_.benches.erase(std::remove_if(benches_.benches.begin(), benches_.benches.end(), [&](const Bench& o) { return o.id == id; }),
                           benches_.benches.end());
    noteLayoutChanged();
    status_ = "Bench deleted";
    lastCommandOk_ = true;
    return true;
}

bool App::exportBench(const std::string& id, const std::string& path, std::string& err) {
    const Bench* b = findBench(id);
    if (!b) {
        err = "No Bench " + id;
        return false;
    }
    Bench copy = *b;
    if (id == benches_.active) copy.layout = toAutosaveJson(layout_);
    else if (!copy.layout.isObject()) copy.layout = toAutosaveJson(builtinBenchLayout(id, uiPrefs_.shellLayout, layout_, false, calm2027()));
    return writeJsonAtomic(path, benchFileJson(copy, benchShownName(*b)), err);
}

bool App::importBench(const std::string& path, std::string& err) {
    Bench b;
    if (!readBenchFile(path, uiPrefs_.shellLayout, b, err)) return false;
    size_t users = 0;
    for (const Bench& o : benches_.benches) users += o.builtIn() ? 0 : 1;
    if (users >= kBenchMax) {
        err = "Up to 16 Benches of your own: delete one first";
        return false;
    }
    b.id = newBenchId(benches_);
    const std::string id = b.id;
    benches_.benches.push_back(std::move(b));
    switchBench(id);
    return true;
}

void App::reorderBench(const std::string& id, int to) {
    auto& v = benches_.benches;
    size_t from = v.size(), firstUser = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i].id == id) from = i;
        if (v[i].builtIn()) firstUser = i + 1;
    }
    if (from >= v.size() || v[from].builtIn()) return;
    const size_t at = size_t(std::clamp(to, int(firstUser), int(v.size()) - 1));
    if (at == from) return;
    Bench b = std::move(v[from]);
    v.erase(v.begin() + std::ptrdiff_t(from));
    v.insert(v.begin() + std::ptrdiff_t(at), std::move(b));
    noteLayoutChanged();
}

void App::drawBenchHint() {
    if (!benchTabsShown() || cleanView_ || bench2027Base() || !viewportToast_.empty()) return; // (a note of the moment goes first; the 2027 row needs no hint)
    const CanvasRect c = wholeCanvasRect();
    drawViewportHint("benches", tr("Switch layouts for each stage of your work. Every tool stays in the menus and search."),
                     theme::u32(theme::textBright), c.y + timelineTopInset_ + 8.0f * uiScale_);
}

bool App::benchSectionHidden(const char* id) const {
    if (!drawingTray_ || std::string_view(id).rfind("tool.", 0) != 0) return false;
    if (std::find(toolSectionsSeen_.begin(), toolSectionsSeen_.end(), id) == toolSectionsSeen_.end()) toolSectionsSeen_.push_back(id);
    if (layout_.toolSections.empty()) return false;
    bool hidden = std::find(layout_.toolSections.begin(), layout_.toolSections.end(), id) == layout_.toolSections.end();
    if (allToolsOpen_ && calm2027()) // (a star in the open All tools list: nothing above the list moves until it closes)
        for (const auto& [sid, was] : starredHere_)
            if (sid == id) hidden = !was;
    if (hidden && !tempShown_.empty() && calm2027() && std::find(tempShown_.begin(), tempShown_.end(), id) != tempShown_.end())
        hidden = false; // shown for now from All tools: not pinned, not saved
    benchHidden_ += hidden ? 1 : 0;
    return hidden;
}

bool App::benchSectionPinned(const std::string& id) const {
    return layout_.toolSections.empty() || std::find(layout_.toolSections.begin(), layout_.toolSections.end(), id) != layout_.toolSections.end();
}

void App::pinBenchSection(const std::string& id) {
    if (id.rfind("tool.", 0) != 0 || layout_.toolSections.empty()) return; // (an empty list is every section: all pinned already)
    auto& v = layout_.toolSections;
    if (std::find(v.begin(), v.end(), id) == v.end() && v.size() < 64) v.push_back(id);
    tempShown_.erase(std::remove(tempShown_.begin(), tempShown_.end(), id), tempShown_.end());
    noteLayoutChanged();
    lastCommandOk_ = true;
}

void App::moveBenchSectionTo(const std::string& id, int to) {
    if (id.rfind("tool.", 0) != 0) return;
    if (layout_.toolSections.empty()) layout_.toolSections = benchSectionOrder(); // (every section, as drawn: now an order of its own)
    auto& v = layout_.toolSections;
    const auto it = std::find(v.begin(), v.end(), id);
    if (it == v.end()) return;
    const int from = int(it - v.begin());
    to = std::clamp(to, 0, int(v.size()) - 1);
    if (to == from) return;
    std::string moved = std::move(*it);
    v.erase(it);
    v.insert(v.begin() + to, std::move(moved));
    noteLayoutChanged();
    lastCommandOk_ = true;
}

void App::moveBenchSection(const std::string& id, int delta) {
    const std::vector<std::string> v = benchSectionOrder();
    const auto it = std::find(v.begin(), v.end(), id);
    if (it != v.end()) moveBenchSectionTo(id, int(it - v.begin()) + delta);
}

// The Tool sections in this Bench's order (2027): the pinned ones as listed, then the rest in code order. Also remembers every
// section's id and title (drawn or left out) for the All tools row.
void App::runToolSections(std::vector<ToolSection>& secs) {
    toolSecTable_.clear();
    for (const ToolSection& t : secs) toolSecTable_.emplace_back(t.id, t.title);
    std::vector<size_t> order;
    order.reserve(secs.size());
    std::vector<char> used(secs.size(), 0);
    if (calm2027() && !layout_.toolSections.empty())
        for (const std::string& id : layout_.toolSections)
            for (size_t i = 0; i < secs.size(); ++i)
                if (!used[i] && id == secs[i].id) {
                    used[i] = 1;
                    order.push_back(i);
                }
    for (size_t i = 0; i < secs.size(); ++i)
        if (!used[i]) order.push_back(i);
    const bool panel = drawingTray_ && myPanelSection_.empty(); // (My Panel and shelf controls redraw the palette with no headers)
    if (panel) headerRects_.clear();
    for (size_t i : order) secs[i].draw();
    // A grip drag in progress (Palettes.cpp subpalette): where it would land, and the drop.
    if (panel && !gripId_.empty()) {
        ImGuiIO& io = ImGui::GetIO();
        const int n = int(headerRects_.size());
        int slot = 0, self = -1; // the gap the header would drop into (before header `slot`), and where it is now
        for (int i = 0; i < n; ++i) {
            if (headerRects_[size_t(i)].first == gripId_) self = i;
            if (io.MousePos.y > (headerRects_[size_t(i)].second.first + headerRects_[size_t(i)].second.second) * 0.5f) slot = i + 1;
        }
        if (self < 0) {
            gripId_.clear();
        } else if (io.MouseDown[0]) {
            const float y = slot < n ? headerRects_[size_t(slot)].second.first : headerRects_.back().second.second;
            ImGui::GetForegroundDrawList()->AddLine(ImVec2(gripX0_, y), ImVec2(gripX1_, y), theme::u32(theme::accent), 2.0f * uiScale_);
            redrawIn(0.0);
        } else {
            moveBenchSectionTo(gripId_, slot - (self < slot ? 1 : 0));
            gripId_.clear();
        }
    }
}

void App::registerBenchActions() {
    // A Tool section's menu in a tray (a right-click, or a long press with a finger or the pen), the same on a section header, a button, a
    // slider or a tile: this Bench's own list. `entry` is what the menu is for ("section:tool.remesh", "control:tool.remesh/Key", "action:..."),
    // phase 0 the rows before Add to My Panel, phase 1 the rows after it and the shelves.
    ui::SetControlSeenSink([this](const std::string& section, const std::string& label) {
        if (!calm2027()) return;
        auto& v = toolLabels_[section];
        if (v.size() < 160 && std::find(v.begin(), v.end(), label) == v.end()) v.push_back(label);
    });
    ui::SetTouchPinShelves([this] { return !phone2027(); }); // (artist-qa 12-21: four rows to shelves a phone never shows were a dead end)
    ui::SetTouchPinSectionRows([this](const std::string& entry, int phase) {
        if (!drawingTray_ && !calm2027()) return;
        const float rowH = (touchLayout() ? 44.0f : 34.0f) * uiScale_;
        std::string sid;
        if (entry.rfind("section:", 0) == 0) sid = entry.substr(8);
        else if (entry.rfind("control:", 0) == 0) sid = entry.substr(8, entry.find('/') - 8);
        const bool tool = sid.rfind("tool.", 0) == 0;
        if (!calm2027()) { // Classic and the full preview: the rows as they were (a section header's, after Add to My Panel)
            if (phase != 1 || entry.rfind("section:", 0) != 0 || !tool) return;
            ImGui::Separator();
            if (ImGui::Selectable(tr(ICON_LC_EYE_OFF "  Hide on this Bench"), false, 0, ImVec2(0.0f, rowH))) hideBenchSection(sid);
            if (!layout_.toolSections.empty() && ImGui::Selectable(tr(ICON_LC_LIST "  Show all sections"), false, 0, ImVec2(0.0f, rowH)))
                showAllBenchSections();
            return;
        }
        if (phase == 0 && tool) {
            if (entry.rfind("section:", 0) != 0) { // (a control or tile in a section: the rows below are for its section)
                const char* title = sid.c_str();
                for (const auto& t : toolSecTable_)
                    if (t.first == sid) title = tr(t.second.c_str());
                ImGui::TextDisabled("%s", title);
            }
            const bool pinned = benchSectionPinned(sid);
            if (pinned) {
                if (ImGui::Selectable(tr("Hide from this Bench"), false, 0, ImVec2(0.0f, rowH))) hideBenchSection(sid);
            } else if (ImGui::Selectable(tr("Pin to this Bench"), false, 0, ImVec2(0.0f, rowH))) {
                pinBenchSection(sid);
            }
            const std::vector<std::string> v = benchSectionOrder();
            const auto it = std::find(v.begin(), v.end(), sid);
            const bool inList = pinned && it != v.end();
            ImGui::BeginDisabled(!inList || it == v.begin());
            if (ImGui::Selectable(tr("Move up"), false, 0, ImVec2(0.0f, rowH))) moveBenchSection(sid, -1);
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!inList || it + 1 == v.end());
            if (ImGui::Selectable(tr("Move down"), false, 0, ImVec2(0.0f, rowH))) moveBenchSection(sid, 1);
            ImGui::EndDisabled();
        } else if (phase == 1) {
            if (ImGui::Selectable(tr("Reset this Bench"), false, 0, ImVec2(0.0f, rowH))) resetBench(benches_.active);
        }
    });
    auto add = [this](std::string id, std::string label, const char* icon, std::string description, std::string palette, std::string shortcut,
                      std::function<void()> run, std::function<bool()> checked = nullptr) {
        Action a;
        a.id = std::move(id);
        a.label = std::move(label);
        a.icon = icon;
        a.description = std::move(description);
        a.palette = std::move(palette);
        a.shortcut = std::move(shortcut);
        a.run = std::move(run);
        a.checked = std::move(checked);
        actions_.add(std::move(a));
    };
    // One per built-in, in tab order (Benches.cpp), spelled out so the translation tables' coverage check sees each text.
    auto go = [this](std::string id) { return [this, id] { switchBench(id); }; };
    auto on = [this](std::string id) { return std::function<bool()>([this, id] { return benches_.active == id; }); };
    add("ui.bench.sculpt", "Bench: Sculpt", ICON_LC_HAND, "Shape the model: brushes, Parts, layers, remesh and masking.", "View > Benches",
        "Ctrl+1", go("sculpt"), on("sculpt"));
    add("ui.bench.paint", "Bench: Paint", ICON_LC_PAINTBRUSH, "Colour the model: Paint mode, the colour, paint layers and textures.",
        "View > Benches", "Ctrl+2", go("paint"), on("paint"));
    add("ui.bench.pose", "Bench: Pose", ICON_LC_PERSON_STANDING, "Pose and reshape: the gizmo, masks, Reshape and Morph.", "View > Benches",
        "Ctrl+3", go("pose"), on("pose"));
    add("ui.bench.topology", "Bench: Topology", ICON_LC_HEXAGON, "Rebuild the surface: remesh, Quad Remesh, polygons and face groups.",
        "View > Benches", "Ctrl+4", go("topology"), on("topology"));
    add("ui.bench.render", "Bench: Render", ICON_LC_CAMERA, "Show it off: materials, lighting, the background, turntable and export.",
        "View > Benches", "Ctrl+5", go("render"), on("render"));
    add("ui.bench.tabs", "Bench tabs", ICON_LC_PANEL_TOP,
        "Show the Bench tabs under the menu bar: one click switches the trays and shelves to a stage of your work (Sculpt, Paint, "
        "Pose, Topology, Render or your own). Every tool stays in the menus and F3.",
        "View > Benches", "", [this] {
            uiPrefs_.benchTabs = !uiPrefs_.benchTabs;
            updateCameraAspect();
        },
        [this] { return uiPrefs_.benchTabs; });
    add("ui.bench.new", "New Bench", ICON_LC_PLUS, "A Bench of your own, starting as a copy of this one. Right-click its tab to rename it.",
        "View > Benches", "", [this] { newBench(); });
    add("ui.bench.reset", "Reset this Bench", ICON_LC_ROTATE_CCW,
        "Put this Bench's trays and shelves back as they came (your own Bench: as Sculpt's). Undo last reset brings it back.",
        "View > Benches", "", [this] { resetBench(benches_.active); });
    add("ui.bench.export", "Save Bench as file...", ICON_LC_DOWNLOAD, "Save this Bench to a .sfbench file to share it.", "View > Benches", "",
        [this] { exportBenchDialog(benches_.active); });
    add("ui.bench.import", "Open Bench file...", ICON_LC_UPLOAD, "Add a Bench someone shared (a .sfbench file) as one of your own.",
        "View > Benches", "", [this] { importBenchDialog(); });
    commands_.add({"bench",
                   "Benches (View > Benches): switch to one, show or hide the tabs, make, reset or delete one.",
                   {{"name", ParamSpec::Type::String, "The Bench to switch to: sculpt, paint, pose, topology, render or a Bench of your own (its id or name).", false},
                    {"tabs", ParamSpec::Type::Bool, "Show the Bench tabs under the menu bar.", false},
                    {"new", ParamSpec::Type::Bool, "Make a Bench of your own, a copy of the active one, and switch to it.", false},
                    {"rename", ParamSpec::Type::String, "A new name for the active Bench (your own Benches only).", false},
                    {"reset", ParamSpec::Type::Bool, "Put the active Bench back as it came.", false},
                    {"delete", ParamSpec::Type::Bool, "Delete the active Bench (your own Benches only).", false},
                    {"hide_section", ParamSpec::Type::String, "Leave this Tool section (tool.geometry, ...) out of the active Bench's trays.", false},
                    {"all_sections", ParamSpec::Type::Bool, "Show every Tool section in the active Bench's trays.", false},
                    {"every_tool", ParamSpec::Type::Bool, "With new: the new Bench's trays show every Tool section.", false},
                    {"beginner", ParamSpec::Type::Bool, "As a new install: Sculpt's short Tool list (for tests).", false},
                    {"touch", ParamSpec::Type::Bool, "The tabs at finger size, as on a phone or tablet (for tests).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (a.contains("touch")) {
                           benchTouch_ = argBool(a, "touch", false);
                           updateCameraAspect();
                       }
                       if (a.contains("beginner")) {
                           benchBeginner_ = argBool(a, "beginner", false);
                           if (benches_.active == "sculpt")
                               layout_.toolSections = benchBeginner_ ? beginnerSculptSections() : std::vector<std::string>();
                       }
                       if (a.contains("tabs")) {
                           uiPrefs_.benchTabs = argBool(a, "tabs", true);
                           updateCameraAspect();
                       }
                       if (a.contains("name")) {
                           const std::string want = argString(a, "name");
                           std::string id;
                           for (const Bench& b : benches_.benches)
                               if (b.id == want || b.name == want || benchName(b) == want) id = b.id;
                           if (id.empty()) return {false, "No Bench " + want};
                           switchBench(id);
                       }
                       if (argBool(a, "new", false) && newBench("", argBool(a, "every_tool", false)).empty()) return {false, status_};
                       if (a.contains("rename")) {
                           Bench* b = findBench(benches_.active);
                           const std::string name = argString(a, "rename").substr(0, 40);
                           if (!b || b->builtIn() || name.empty()) return {false, "Only your own Benches can be renamed"};
                           b->name = name;
                           noteLayoutChanged();
                       }
                       if (a.contains("hide_section")) hideBenchSection(argString(a, "hide_section"));
                       if (argBool(a, "all_sections", false)) showAllBenchSections();
                       if (argBool(a, "reset", false)) resetBench(benches_.active);
                       if (argBool(a, "delete", false) && !deleteBench(benches_.active)) return {false, "Only your own Benches can be deleted"};
                       const Bench* b = findBench(benches_.active);
                       if (bench2027Base() && uiPrefs_.benchTabs) return {true, ""}; // (the Bench row shows it: no status text repeating the pill)
                       return {true, std::string("Bench: ") + (b ? benchShownName(*b) : benches_.active) +
                                         (uiPrefs_.benchTabs ? "" : " (tabs hidden)")};
                   }});
}

} // namespace sf
