// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Document.h"

#include "core/FigurePose.h"
#include "core/Multires.h"
#include "core/Parts.h"
#include "core/SelectionSets.h"
#include "core/ThreadPool.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <memory>
#include <new>

namespace sf {

Document::Document() {
    parts.emplace_back();
    parts.back().id = 1;
    parts.back().data->key = 1;
    parts.back().name = "Sculpt";
}

uint32_t Document::newPartId(Part& p) {
    p.id = nextPartId_++;
    if (!p.data->key) p.data->key = p.id;
    return p.id;
}

void Document::setMesh(Mesh m, std::string name, BVH* built) {
    sculptor.dynamicTopology().forgetCutEnds();
    mesh = std::move(m);
    mesh.topologyDirty = true;
    if (built) bvh = std::move(*built);
    else bvh.build(mesh);
    clearHistory();
    activeLayer = -1;
    bvhDirty = false;
    bridgeName.clear();
    unitlessScale = 0.0;
    unitlessFormat.clear();
    qremeshGuides.clear();
    partFolders.clear();
    parts.clear();
    parts.emplace_back();
    newPartId(parts.back());
    parts.back().name = name.empty() ? "Sculpt" : std::move(name);
    activePart = 0;
    extractPreview = {};
    markClean();
}

bool Document::dirty() const {
    if (modified || undo.revision() != cleanRevision_ || splatsVersion != cleanSplatsVersion_) return true;
    for (int i = 0; i < partCount(); ++i)
        if (!checkedOut(i) && parts[size_t(i)].data->undo.revision() != parts[size_t(i)].data->cleanRevision) return true;
    return false;
}

void Document::markClean() {
    modified = false;
    cleanRevision_ = undo.revision();
    cleanSplatsVersion_ = splatsVersion;
    for (int i = 0; i < partCount(); ++i)
        if (!checkedOut(i)) parts[size_t(i)].data->cleanRevision = parts[size_t(i)].data->undo.revision();
}

BVH& Document::partBvh(int i) {
    if (checkedOut(i)) {
        syncBvh();
        return bvh;
    }
    PartData& d = *parts[size_t(i)].data;
    if (d.bvhDirty || (d.bvh.nodeCount() == 0 && d.mesh.triangleCount())) {
        d.bvh.build(d.mesh);
        d.bvhDirty = false;
    }
    return d.bvh;
}

void Document::selectPart(int i) {
    if (i < 0 || i >= partCount() || i == activePart) return;
    if (checkedOut(i)) { // a linked copy of the active Part: its data is checked out already
        activePart = i;
        return;
    }
    uvSelection.clear();
    edgeSelection.clear();
    polySelection.clear();
    // Check the active Part back in, then check `i` out. Swapping keeps each
    // mesh's GPU dirty state, so the renderer doesn't re-upload anything.
    auto swapIn = [this](PartData& s) {
        std::swap(mesh, s.mesh);
        std::swap(bvh, s.bvh);
        std::swap(undo, s.undo);
        std::swap(activeLayer, s.activeLayer);
        std::swap(bridgeName, s.bridgeName);
        std::swap(qremeshGuides, s.qremeshGuides);
        std::swap(bvhDirty, s.bvhDirty);
        std::swap(cleanRevision_, s.cleanRevision);
    };
    sculptor.dynamicTopology().forgetCutEnds();
    swapIn(*parts[size_t(activePart)].data);
    subdivReleaseCache(parts[size_t(activePart)].data->mesh); // only the active Part keeps cached levels
    activePart = i;
    swapIn(*parts[size_t(i)].data);
    if (bvh.nodeCount() == 0 && mesh.triangleCount()) bvhDirty = true; // built on first use
    syncBvh();
}

int Document::addPart(Mesh m, std::string name, bool select, int at, BVH* built) {
    Part s;
    newPartId(s);
    s.name = uniquePartName(name.empty() ? "Part" : name);
    s.data->mesh = std::move(m);
    s.data->mesh.topologyDirty = true;
    if (built) s.data->bvh = std::move(*built);
    else s.data->bvh.build(s.data->mesh);
    const int index = at < 0 || at > partCount() ? partCount() : at;
    parts.insert(parts.begin() + index, std::move(s));
    if (index <= activePart) ++activePart;
    modified = true;
    if (select) selectPart(index);
    return index;
}

void Document::replaceActiveMesh(Mesh m) {
    sculptor.dynamicTopology().forgetCutEnds();
    mesh = std::move(m);
    mesh.topologyDirty = true;
    bvh.build(mesh);
    bvhDirty = false;
    clearHistory();
    cleanRevision_ = ~uint64_t(0); // unsaved until the next save
    activeLayer = -1;
    modified = true;
}

bool Document::removePart(int i) {
    if (partCount() <= 1 || i < 0 || i >= partCount()) return false;
    if (i == activePart) selectPart(i + 1 < partCount() ? i + 1 : i - 1);
    parts.erase(parts.begin() + i);
    if (activePart > i) --activePart;
    modified = true;
    return true;
}

bool Document::removePartUndoable(int i, const std::string& label) {
    if (partCount() <= 1 || i < 0 || i >= partCount()) return false;
    const bool wasActive = i == activePart;
    const bool solo = wasActive && soloOn(); // (the solo Part is going: the one that becomes active is shown instead)
    if (wasActive) selectPart(i + 1 < partCount() ? i + 1 : i - 1); // (its data is checked back in before it is taken)
    auto step = std::make_shared<PartStep>();
    step->id = parts[size_t(i)].id;
    step->at = i;
    step->wasActive = wasActive;
    step->stashed = std::make_unique<Part>(std::move(parts[size_t(i)])); // (applyPartStep: undo puts it back, redo takes it again)
    parts.erase(parts.begin() + i);
    if (activePart > i) --activePart;
    step->returnTo = activePartInfo().id;
    if (solo) { // (in the delete's own step: undo hides it again)
        Part& s = parts[size_t(activePart)];
        step->vis.emplace_back(s.id, s.visible, s.shownBeforeSolo);
        s.visible = true;
    }
    UndoRecord r;
    r.label = label;
    r.part = std::move(step);
    undo.push(std::move(r));
    modified = true;
    return true;
}

bool Document::editVisibility(const std::string& label, const std::function<void()>& change) {
    std::vector<std::tuple<uint32_t, bool, int8_t>> was;
    was.reserve(parts.size());
    for (const Part& s : parts) was.emplace_back(s.id, s.visible, s.shownBeforeSolo);
    change();
    auto step = std::make_shared<PartStep>(); // each changed Part's state before (applyPartStep swaps it)
    step->isVisibility = true;
    step->id = activePartInfo().id;
    for (size_t k = 0; k < parts.size() && k < was.size(); ++k) {
        const Part& s = parts[k];
        if (s.visible != std::get<1>(was[k]) || s.shownBeforeSolo != std::get<2>(was[k])) step->vis.push_back(was[k]);
    }
    if (step->vis.empty()) return false;
    UndoRecord r;
    r.label = label;
    r.part = std::move(step);
    undo.push(std::move(r));
    modified = true;
    return true;
}

void Document::renamePart(int i, const std::string& name, const std::string& label) {
    if (i < 0 || i >= partCount() || parts[size_t(i)].name == name) return;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(i)].id;
    r.part->isName = true;
    r.part->name = parts[size_t(i)].name;
    parts[size_t(i)].name = name;
    undo.push(std::move(r));
    modified = true;
}

void Document::soloFollowsNew(PartStep& step) {
    for (int k = 0; k < partCount(); ++k) {
        Part& s = parts[size_t(k)];
        if (k == activePart || !s.visible) continue;
        step.vis.emplace_back(s.id, true, s.shownBeforeSolo);
        s.visible = false;
    }
}

void Document::recordPartAdded(int at, uint32_t returnTo, const std::string& label, bool solo) {
    if (at < 0 || at >= partCount()) return;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(at)].id;
    r.part->at = at;
    r.part->returnTo = returnTo;
    if (solo) soloFollowsNew(*r.part);
    undo.push(std::move(r));
    modified = true;
}

void Document::movePart(int i, int direction) {
    const int j = i + (direction < 0 ? -1 : 1);
    if (i < 0 || j < 0 || i >= partCount() || j >= partCount()) return;
    std::swap(parts[size_t(i)], parts[size_t(j)]);
    if (activePart == i) activePart = j;
    else if (activePart == j) activePart = i;
    modified = true;
}

int Document::movePartTo(int i, int target, bool below) {
    if (i < 0 || target < 0 || i >= partCount() || target >= partCount()) return -1;
    UndoRecord r;
    r.label = "Move Part";
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(i)].id;
    r.part->isOrder = true;
    for (const Part& s : parts) r.part->order.emplace_back(s.id, s.folder);
    const uint32_t activeId = activePartInfo().id, targetId = parts[size_t(target)].id, folder = parts[size_t(target)].folder;
    Part moving = std::move(parts[size_t(i)]);
    parts.erase(parts.begin() + i);
    const int t = partIndex(targetId) + (below ? 1 : 0); // (the target's place once the Part is out)
    parts.insert(parts.begin() + t, std::move(moving));
    parts[size_t(t)].folder = folder;
    activePart = partIndex(activeId);
    modified = true;
    std::vector<std::pair<uint32_t, uint32_t>> now;
    for (const Part& s : parts) now.emplace_back(s.id, s.folder);
    if (now == r.part->order) return -1; // dropped where it was
    partUndo(activePart).push(std::move(r));
    return t;
}

bool Document::soloHides() const {
    for (const Part& s : parts)
        if (!s.visible && s.shownBeforeSolo == 1) return true;
    return soloOn();
}

bool Document::soloOn() const {
    if (partCount() < 2 || !activePartInfo().visible) return false;
    for (int i = 0; i < partCount(); ++i)
        if (i != activePart && parts[size_t(i)].visible) return false;
    return true;
}

int Document::partIndex(uint32_t id) const {
    for (int i = 0; i < partCount(); ++i)
        if (parts[size_t(i)].id == id) return i;
    return -1;
}

bool Document::applyPartStep(PartStep& step) {
    if (step.isOrder) { // swap the list's order and folders with the stored ones
        std::vector<std::pair<uint32_t, uint32_t>> now;
        for (const Part& s : parts) now.emplace_back(s.id, s.folder);
        if (step.order.size() != parts.size()) return false;
        const uint32_t activeId = activePartInfo().id;
        std::vector<Part> sorted;
        for (const auto& [id, folder] : step.order) {
            const int k = partIndex(id);
            if (k < 0) return false;
            sorted.push_back(std::move(parts[size_t(k)]));
            sorted.back().folder = folder;
            parts[size_t(k)].id = 0; // (moved from: never found again)
        }
        parts = std::move(sorted);
        step.order = std::move(now);
        activePart = partIndex(activeId);
        modified = true;
        return true;
    }
    if (step.isTransform || step.isArray) {
        const int i = partIndex(step.id);
        if (i < 0) return false;
        if (step.isTransform) std::swap(parts[size_t(i)].transform, step.transform);
        else std::swap(parts[size_t(i)].array, step.array);
        if (step.isTransform) syncMirrors(); // (a mirror copy follows the Part an undo moved, and the other way)
        modified = true;
        return true;
    }
    if (step.isFollow) { // Move apart / Re-mirror: swap the flag and the copy's transform with the stored ones
        const int i = partIndex(step.id);
        if (i < 0 || !parts[size_t(i)].mirrorData) return false;
        Part& copy = parts[size_t(i)];
        std::swap(copy.mirrorData->follow, step.follow);
        std::swap(copy.transform, step.transform);
        if (const int s = partIndex(copy.mirrorOf); s >= 0) copy.mirrorData->sourceSeen = parts[size_t(s)].transform;
        copy.mirrorData->selfSeen = copy.transform;
        modified = true;
        return true;
    }
    if (step.isName) {
        const int i = partIndex(step.id);
        if (i < 0) return false;
        std::swap(parts[size_t(i)].name, step.name);
        modified = true;
        return true;
    }
    if (step.isVisibility) {
        for (auto& [id, visible, before] : step.vis) {
            const int k = partIndex(id);
            if (k < 0) continue; // (deleted since)
            std::swap(parts[size_t(k)].visible, visible);
            std::swap(parts[size_t(k)].shownBeforeSolo, before);
        }
        modified = true;
        return true;
    }
    if (step.isLitsphere) {
        for (auto& [id, value] : step.lit) {
            const int k = partIndex(id);
            if (k >= 0) std::swap(parts[size_t(k)].litsphere, value); // (deleted since: skipped)
        }
        modified = true;
        return true;
    }
    if (step.isGlass) {
        const int i = partIndex(step.id);
        if (i < 0) return false;
        std::swap(parts[size_t(i)].glass, step.glass);
        modified = true;
        return true;
    }
    // An add made during Solo (soloFollowsNew): the others go back, or out again. Only once the step is sure to go
    // through (an undo that can't apply must not change what is shown), and on redo with every copy back in the list.
    auto swapShown = [&] {
        for (auto& [id, visible, before] : step.vis)
            if (const int k = partIndex(id); k >= 0) {
                std::swap(parts[size_t(k)].visible, visible);
                std::swap(parts[size_t(k)].shownBeforeSolo, before);
            }
    };
    auto showHid = [&](bool show) {
        for (uint32_t id : step.hid)
            if (const int k = partIndex(id); k >= 0) parts[size_t(k)].visible = show;
    };
    if (step.stashed) { // redo: put it back where it was (with the other copies and their folder, lowest place first)
        if (step.folderId && partFolderIndex(step.folderId) < 0) {
            partFolders.insert(partFolders.begin() + std::clamp(step.folderAt, 0, int(partFolders.size())), step.folder);
        }
        std::vector<std::pair<int, Part>> back = std::move(step.moreStashed);
        step.moreStashed.clear();
        if (step.isPose && step.stashed->data) { // (put away without what can be rebuilt: see the take-out below)
            step.stashed->data->mesh.rebuildTopology();
            step.stashed->data->bvhDirty = true; // (built when it is checked out)
        }
        back.emplace_back(step.at, std::move(*step.stashed));
        step.stashed.reset();
        std::stable_sort(back.begin(), back.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& [place, part] : back) {
            const int at = std::clamp(place, 0, partCount());
            parts.insert(parts.begin() + at, std::move(part));
            if (at <= activePart) ++activePart;
            partMesh(at).topologyDirty = true;
        }
        swapShown();
        showHid(false);
        if (step.isPose && step.pose && !figurePose) std::swap(figurePose, step.pose); // (another pose running: a plain Part)
        modified = true;
        return true;
    }
    const int i = partIndex(step.id);
    if (i < 0 || partCount() <= 1) return false;
    for (uint32_t id : step.copies)
        if (partIndex(id) < 0) return false; // (one of the copies was deleted since: the step can't take the rest away cleanly)
    if (i == activePart) { // a linked copy (its history is its group's): another Part of the group takes over
        int other = -1;
        for (int k = 0; k < partCount() && other < 0; ++k)
            if (k != i && checkedOut(k)) other = k;
        if (other < 0 && step.returnTo) other = partIndex(step.returnTo);
        if (other < 0 || other == i) return false;
        selectPart(other);
    }
    swapShown();
    showHid(true);
    step.at = i;
    step.moreStashed.clear();
    for (uint32_t id : step.copies) step.moreStashed.emplace_back(partIndex(id), Part{}); // (places with every copy in)
    step.stashed = std::make_unique<Part>(std::move(parts[size_t(i)]));
    parts.erase(parts.begin() + i);
    if (activePart > i) --activePart;
    std::vector<size_t> byPlace(step.moreStashed.size());
    for (size_t k = 0; k < byPlace.size(); ++k) byPlace[k] = k;
    std::sort(byPlace.begin(), byPlace.end(), [&](size_t a, size_t b) { return step.moreStashed[a].first > step.moreStashed[b].first; });
    for (size_t k : byPlace) { // (highest first: the places below don't move)
        const int at = partIndex(step.copies[k]);
        step.moreStashed[k].second = std::move(parts[size_t(at)]);
        parts.erase(parts.begin() + at);
        if (activePart > at) --activePart;
    }
    if (step.folderId) {
        if (const int f = partFolderIndex(step.folderId); f >= 0) {
            step.folder = partFolders[size_t(f)];
            step.folderAt = f;
            partFolders.erase(partFolders.begin() + f);
        }
    }
    if (step.isPose && !step.pose && figurePose && figurePose->poseMesh == step.id) std::swap(figurePose, step.pose);
    // The Pose Mesh waits in undo (cto 12-19: up to 2M triangles): its tree and adjacency go, rebuilt when it comes back.
    if (step.isPose && step.stashed->data && step.stashed->data.use_count() == 1) {
        step.stashed->data->bvh = BVH();
        step.stashed->data->bvhDirty = true;
        step.stashed->data->mesh.releaseTopology();
    }
    modified = true;
    return true;
}

bool Document::awayRedoValid() const {
    return awayRedo.step && awayRedo.step->stashed && partIndex(awayRedo.step->id) < 0 &&
           awayRedo.activeId == activePartInfo().id && awayRedo.at == stackMark(undo);
}

bool Document::canRedo() const {
    return undo.canRedo() || awayRedoValid() || redoSwitchValid() || figurePoseRedoHost(*this) >= 0;
}

bool Document::redoSwitchValid() const {
    if (!redoSwitch.restoredId || activePartInfo().id != redoSwitch.restoredId || stackMark(undo) != redoSwitch.restored)
        return false;
    const int back = partIndex(redoSwitch.backId);
    return back >= 0 && back != activePart && stackMark(parts[size_t(back)].data->undo) == redoSwitch.back &&
           parts[size_t(back)].data->undo.canRedo();
}

const std::string& Document::redoLabel() const {
    if (const int host = figurePoseRedoHost(*this); host >= 0) return partUndo(host).redoLabel();
    if (redoSwitchValid()) return parts[size_t(partIndex(redoSwitch.backId))].data->undo.redoLabel();
    return awayRedoValid() ? awayRedo.step->stashed->data->undo.redoLabel() : undo.redoLabel();
}

bool Document::extractPreviewCurrent() const {
    if (!extractPreview.id) return false;
    const int i = partIndex(extractPreview.id);
    return i >= 0 && i != activePart && activePartInfo().id == extractPreview.source &&
           undo.revision() == extractPreview.revision;
}

void Document::dropExtractPreview(bool staleOnly) {
    if (!extractPreview.id || (staleOnly && extractPreviewCurrent())) return;
    const int i = partIndex(extractPreview.id);
    extractPreview = {};
    if (i >= 0) removePart(i);
}

int Document::findPart(const std::string& name) const {
    for (int i = 0; i < partCount(); ++i)
        if (parts[size_t(i)].name == name) return i;
    return -1;
}

std::string Document::uniquePartName(const std::string& wanted) const {
    if (findPart(wanted) < 0) return wanted;
    for (int n = 2;; ++n) {
        std::string candidate = wanted + " " + std::to_string(n);
        if (findPart(candidate) < 0) return candidate;
    }
}

std::string Document::duplicatePartName(const std::string& source) const {
    // The base: the source without a ".NN" number of its own (two or more digits after a dot, as the copies get).
    std::string base = source;
    size_t digits = 2; // the copies' width: two, or the source's own when it has more ("Cube.001" -> "Cube.002")
    const size_t dot = base.rfind('.');
    if (dot != std::string::npos && dot + 3 <= base.size() &&
        std::all_of(base.begin() + long(dot) + 1, base.end(), [](unsigned char ch) { return std::isdigit(ch) != 0; })) {
        digits = std::max(digits, base.size() - dot - 1);
        base.erase(dot);
    }
    if (base.empty()) base = "Part";
    for (int n = 1;; ++n) {
        std::string number = std::to_string(n);
        if (number.size() < digits) number.insert(0, digits - number.size(), '0');
        const std::string candidate = base + "." + number;
        if (findPart(candidate) < 0) return candidate;
    }
}

uint32_t Document::addPartFolder(const std::string& name) {
    PartFolder f;
    f.id = nextFolderId_++;
    f.name = uniqueFolderName(name.empty() ? "Folder" : name);
    partFolders.push_back(std::move(f));
    modified = true;
    return partFolders.back().id;
}

int Document::partFolderIndex(uint32_t id) const {
    for (size_t i = 0; i < partFolders.size(); ++i)
        if (partFolders[i].id == id) return int(i);
    return -1;
}

int Document::findPartFolder(const std::string& name) const {
    for (size_t i = 0; i < partFolders.size(); ++i)
        if (partFolders[i].name == name) return int(i);
    return -1;
}

void Document::removePartFolder(uint32_t id) {
    const int f = partFolderIndex(id);
    if (f < 0) return;
    for (Part& s : parts)
        if (s.folder == id) s.folder = 0;
    partFolders.erase(partFolders.begin() + f);
    modified = true;
}

int Document::setPartFolder(int i, uint32_t id) {
    if (i < 0 || i >= partCount() || (id && partFolderIndex(id) < 0)) return i;
    if (parts[size_t(i)].folder == id) return i;
    parts[size_t(i)].folder = id;
    modified = true;
    int last = -1; // the folder's last other Part
    for (int k = 0; k < partCount(); ++k)
        if (k != i && id && parts[size_t(k)].folder == id) last = k;
    if (last < 0) return i;
    const uint32_t activeId = activePartInfo().id;
    const int to = last < i ? last + 1 : last; // where it lands once taken out
    if (to < i) std::rotate(parts.begin() + to, parts.begin() + i, parts.begin() + i + 1);
    else if (to > i) std::rotate(parts.begin() + i, parts.begin() + i + 1, parts.begin() + to + 1);
    activePart = partIndex(activeId);
    return to;
}

std::string Document::uniqueFolderName(const std::string& wanted) const {
    if (findPartFolder(wanted) < 0) return wanted;
    for (int n = 2;; ++n) {
        std::string candidate = wanted + " " + std::to_string(n);
        if (findPartFolder(candidate) < 0) return candidate;
    }
}

AABB Document::partBounds(int i) const {
    const AABB local = partMesh(i).bounds();
    const glm::mat4& t = parts[size_t(i)].transform;
    if (!local.valid() || !parts[size_t(i)].moved()) return local;
    AABB b;
    for (int c = 0; c < 8; ++c)
        b.expand(glm::vec3(t * glm::vec4(c & 1 ? local.max.x : local.min.x, c & 2 ? local.max.y : local.min.y,
                                         c & 4 ? local.max.z : local.min.z, 1.0f)));
    return b;
}

namespace {

// The vertices of one Part that a shown triangle uses, in the scene (the Part's transform applied): each(f) is called for them block by
// block, on every core.
struct ShownVertices {
    const Mesh* mesh;
    bool moved;
    glm::mat4 transform;
    bool all;
    std::vector<uint32_t> some; // with hidden triangles: those left, in the order the triangles name them

    ShownVertices(const Mesh& m, const Part& part) : mesh(&m), moved(part.moved()), transform(part.transform), all(!m.hasHidden()) {
        if (all) return;
        std::vector<uint8_t> seen(m.positions.size(), 0);
        for (size_t k = 0; k < m.triangles.size(); ++k) {
            if (m.triangleHidden(uint32_t(k))) continue;
            for (int c = 0; c < 3; ++c)
                if (const uint32_t v = m.triangles[k][c]; !seen[v]) seen[v] = 1, some.push_back(v);
        }
    }
    // A `Block` per fixed block of vertices takes its points; join(block) then sees the blocks in order, so the result is the one a single
    // loop gives, on any number of threads.
    template <class Block, class Take, class Join> void each(const Block& start, Take&& take, Join&& join) const {
        constexpr size_t kBlock = size_t(1) << 16;
        const size_t n = all ? mesh->positions.size() : some.size();
        std::vector<Block> blocks((n + kBlock - 1) / kBlock, start);
        poolFor(n, [&](size_t b, size_t e) {
            Block block = start;
            for (size_t i = b; i < e; ++i) {
                const glm::vec3& p = mesh->positions[all ? i : some[i]];
                take(block, moved ? glm::vec3(transform * glm::vec4(p, 1.0f)) : p);
            }
            blocks[b / kBlock] = block;
        }, kBlock, 2);
        for (const Block& block : blocks) join(block);
    }
};

} // namespace

void Document::shownSphere(int only, glm::vec3& centre, float& radius, const std::vector<int>& skip) const {
    std::vector<ShownVertices> shown;
    for (int i = 0; i < partCount(); ++i)
        if (only < 0 ? parts[size_t(i)].visible && std::find(skip.begin(), skip.end(), i) == skip.end() : i == only)
            shown.emplace_back(partMesh(i), parts[size_t(i)]);
    AABB box;
    for (const ShownVertices& s : shown)
        s.each(AABB(), [](AABB& b, const glm::vec3& p) { b.expand(p); }, [&](const AABB& b) { box.expand(b); });
    centre = glm::vec3(0.0f);
    radius = -1.0f;
    if (!box.valid()) return;
    // The box's middle is the centre of a ball that holds every point, but a lopsided shape (half a head) needs a smaller one
    // off-centre: the centre steps toward the farthest point a few times (Badoiu-Clarkson, step 1/(k+1)); the radius is
    // always the true farthest distance, so nothing is ever outside, and the best of the passes is kept.
    centre = box.center();
    radius = -1.0f;
    glm::vec3 c = centre;
    struct Farthest {
        float r2 = 0.0f;
        glm::vec3 point{0.0f};
    };
    for (int k = 1; k <= 6; ++k) {
        Farthest far{0.0f, c};
        for (const ShownVertices& s : shown)
            s.each(far, [&c](Farthest& f, const glm::vec3& p) {
                const glm::vec3 d = p - c;
                const float d2 = glm::dot(d, d);
                if (d2 > f.r2) f.r2 = d2, f.point = p;
            }, [&](const Farthest& f) { if (f.r2 > far.r2) far = f; });
        if (radius < 0.0f || std::sqrt(far.r2) < radius) centre = c, radius = std::sqrt(far.r2);
        c += (far.point - c) / float(k + 1);
    }
}

std::string Document::buriedPartNote(uint32_t* otherId) const {
    if (!activePartInfo().visible) return {};
    const size_t mine = std::max<size_t>(mesh.triangleCount(), 1);
    AABB a; // (worked out only once there is a Part that much denser: the pen's touch on a dense Part walks no vertex for this)
    auto count = [](size_t n) {
        return n >= 1'000'000 ? std::to_string(n / 100'000 / 10) + "." + std::to_string(n / 100'000 % 10) + "M"
                              : std::to_string(n / 1000) + "k";
    };
    for (int i = 0; i < partCount(); ++i) {
        if (i == activePart || !parts[size_t(i)].visible) continue;
        const size_t theirs = partMesh(i).triangleCount();
        if (theirs < mine * 20) continue;
        if (!a.valid()) a = partBounds(activePart);
        if (!a.valid()) return {};
        const AABB b = partBounds(i);
        if (!b.valid()) continue;
        const glm::vec3 slack = glm::vec3(0.05f * glm::length(b.extent()));
        if (!glm::all(glm::greaterThanEqual(a.min, b.min - slack)) || !glm::all(glm::lessThanEqual(a.max, b.max + slack))) continue;
        if (otherId) *otherId = parts[size_t(i)].id;
        return "You're sculpting '" + activePartInfo().name + "' (" + count(mine) + ") inside '" + parts[size_t(i)].name + "' (" +
               count(theirs) + "): the strokes poke through it. Pick the other Part, or hide this one.";
    }
    return {};
}

AABB Document::visibleBounds(const std::vector<int>& skip) const {
    AABB b;
    for (int i = 0; i < partCount(); ++i) {
        if (!parts[size_t(i)].visible || !partMesh(i).vertexCount() || std::find(skip.begin(), skip.end(), i) != skip.end()) continue;
        b.expand(partBounds(i));
        // Its array's copies are shown too (core/PartArray.h).
        if (const std::vector<glm::mat4> copies = partArrayCopies(*this, i); !copies.empty()) {
            const AABB local = partMesh(i).bounds();
            for (const glm::mat4& t : copies)
                for (int c = 0; c < 8; ++c)
                    b.expand(glm::vec3(t * glm::vec4(c & 1 ? local.max.x : local.min.x, c & 2 ? local.max.y : local.min.y,
                                                     c & 4 ? local.max.z : local.min.z, 1.0f)));
        }
    }
    return b;
}

int Document::linkCount(int i) const {
    int n = 0;
    for (const Part& p : parts) n += p.data == parts[size_t(i)].data ? 1 : 0;
    return n;
}

int Document::addLink(int i, std::string name, const glm::mat4& transform, int at) {
    Part s;
    s.data = parts[size_t(i)].data;
    newPartId(s);
    s.name = uniquePartName(name.empty() ? parts[size_t(i)].name : name);
    s.transform = transform;
    at = at < 0 || at > partCount() ? partCount() : at;
    parts.insert(parts.begin() + at, std::move(s));
    if (at <= activePart) ++activePart;
    modified = true;
    return at;
}

int Document::linkedDuplicate(int i, const glm::vec3& offset) {
    int first = i; // named after the group's first Part: "Body link", "Body link 2", ...
    for (int k = 0; k < partCount(); ++k)
        if (parts[size_t(k)].data == parts[size_t(i)].data) {
            first = k;
            break;
        }
    const int at = addLink(i, parts[size_t(first)].name + " link",
                           glm::translate(glm::mat4(1.0f), offset) * parts[size_t(i)].transform, i + 1);
    copyPartLook(at, at - 1);
    selectPart(at);
    // One step in the shared history: undo takes the copy away again (applyPartStep).
    UndoRecord r;
    r.label = "Linked Duplicate";
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(at)].id;
    r.part->at = at;
    undo.push(std::move(r));
    modified = true;
    return at;
}

void Document::copyPartLook(int to, int from) {
    Part& d = parts[size_t(to)];
    const Part& f = parts[size_t(from)];
    d.visible = f.visible;
    d.shading = f.shading;
    d.litsphere = f.litsphere;
    d.glass = f.glass;
    d.boolean = f.boolean;
    d.booleanBlend = f.booleanBlend;
    d.ai = f.ai;
    d.recipe = f.recipe;
}

int Document::mirrorCopy(int i, int axis, const glm::vec3& plane) {
    axis = std::clamp(axis, 0, 2);
    // The reflection across the plane through `plane`, normal to the axis: T(plane) * flip * T(-plane).
    glm::vec3 flip(1.0f);
    flip[axis] = -1.0f;
    const glm::mat4 mirror = glm::translate(glm::mat4(1.0f), plane) * glm::scale(glm::mat4(1.0f), flip) *
                             glm::translate(glm::mat4(1.0f), -plane);
    std::string base = parts[size_t(i)].name;
    for (int k = 0; k < partCount(); ++k) // (named after the group's first Part, as Linked Duplicates are)
        if (parts[size_t(k)].data == parts[size_t(i)].data) {
            base = parts[size_t(k)].name;
            break;
        }
    const glm::mat4 place = mirror * parts[size_t(i)].transform;
    const int at = addLink(i, base + " mirror", place, i + 1);
    copyPartLook(at, at - 1);
    Part& c = parts[size_t(at)];
    c.mirrorOf = parts[size_t(i)].id;
    c.mirrorData = std::make_unique<Part::MirrorData>();
    c.mirrorData->plane = mirror;
    c.mirrorData->sourceSeen = parts[size_t(i)].transform;
    c.mirrorData->selfSeen = c.transform;
    selectPart(at);
    UndoRecord r; // as a Linked Duplicate: undo takes the copy away again (applyPartStep)
    r.label = "Mirror Copy";
    r.part = std::make_shared<PartStep>();
    r.part->id = c.id;
    r.part->at = at;
    undo.push(std::move(r));
    modified = true;
    return at;
}

int Document::mirrorPartner(int i) const {
    const Part& p = parts[size_t(i)];
    if (p.mirrorOf) return partIndex(p.mirrorOf);
    for (int k = 0; k < partCount(); ++k)
        if (parts[size_t(k)].mirrorOf == p.id) return k;
    return -1;
}

void Document::syncMirrors() {
    // Two passes: a mirror copy of a mirror copy follows its Part the same frame whatever their order in the list.
    for (int pass = 0; pass < 2; ++pass)
        for (int c = 0; c < partCount(); ++c) {
            Part& copy = parts[size_t(c)];
            if (!copy.mirrorOf) continue;
            const int s = partIndex(copy.mirrorOf);
            if (s < 0 || s == c || parts[size_t(s)].data != copy.data || !copy.mirrorData) { // (deleted, or made unique: just a moved Part now)
                copy.mirrorOf = 0;
                copy.mirrorData.reset();
                modified = true;
                continue;
            }
            Part& source = parts[size_t(s)];
            Part::MirrorData& m = *copy.mirrorData;
            if (!m.follow) { // (moved apart: each goes its own way; keep what was seen so Re-mirror and a load start from here)
                m.sourceSeen = source.transform;
                m.selfSeen = copy.transform;
                continue;
            }
            if (source.transform != m.sourceSeen) copy.transform = m.plane * source.transform; // (the Part moved: the copy follows)
            else if (copy.transform != m.selfSeen) source.transform = m.plane * copy.transform; // (the copy moved: the Part follows)
            else continue;
            m.sourceSeen = source.transform;
            m.selfSeen = copy.transform;
            modified = true;
        }
}

bool Document::setMirrorFollow(int i, bool follow) {
    if (i < 0 || i >= partCount()) return false;
    const int partner = mirrorPartner(i);
    if (partner < 0) return false;
    Part& copy = parts[size_t(parts[size_t(i)].mirrorOf ? i : partner)];
    if (!copy.mirrorData || copy.mirrorData->follow == follow) return false;
    const Part& source = parts[size_t(partIndex(copy.mirrorOf))];
    UndoRecord r;
    r.label = follow ? "Re-mirror" : "Move apart";
    r.part = std::make_shared<PartStep>();
    r.part->id = copy.id;
    r.part->isFollow = true;
    r.part->follow = copy.mirrorData->follow;
    r.part->transform = copy.transform;
    copy.mirrorData->follow = follow;
    if (follow) copy.transform = copy.mirrorData->plane * source.transform; // (Re-mirror: back to the mirrored place)
    copy.mirrorData->sourceSeen = source.transform;
    copy.mirrorData->selfSeen = copy.transform;
    partUndo(i).push(std::move(r));
    modified = true;
    return true;
}

bool Document::applyMirror(int i) {
    if (i < 0 || i >= partCount() || !parts[size_t(i)].mirrorOf) return false;
    syncMirrors();
    if (!parts[size_t(i)].mirrorOf) return false;
    Mesh placed = placedMesh(partMesh(i), parts[size_t(i)].transform);
    return makeUnique(i, &placed);
}

bool Document::makeUnique(int i, Mesh* instead) {
    if (i < 0 || i >= partCount() || linkCount(i) < 2) return false;
    auto own = std::make_shared<PartData>();
    own->key = nextPartId_++; // (a new GPU mesh: the group keeps its key)
    const bool active = i == activePart;
    const PartData& from = *parts[size_t(i)].data;
    own->mesh = instead ? std::move(*instead) : checkedOut(i) ? mesh : from.mesh;
    own->mesh.topologyDirty = true;
    if (instead) { // Apply (a mirror copy): the mirror is in the mesh now, so the Part stands where its geometry is
        parts[size_t(i)].transform = glm::mat4(1.0f);
    }
    parts[size_t(i)].mirrorOf = 0; // (its own mesh: nothing to mirror any more; the transform stays)
    parts[size_t(i)].mirrorData.reset();
    own->activeLayer = checkedOut(i) ? activeLayer : from.activeLayer;
    own->qremeshGuides = checkedOut(i) ? qremeshGuides : from.qremeshGuides;
    own->bvh.build(own->mesh);
    own->cleanRevision = ~uint64_t(0); // unsaved until the next save
    if (active) {
        // Check the group's data back in through another of its Parts, then this one's own copy out.
        int other = -1;
        for (int k = 0; k < partCount() && other < 0; ++k)
            if (k != i && checkedOut(k)) other = k;
        activePart = other;
        parts[size_t(i)].data = std::move(own);
        selectPart(i);
    } else {
        parts[size_t(i)].data = std::move(own);
    }
    modified = true;
    return true;
}

void Document::setPartTransform(int i, const glm::mat4& transform, const std::string& label) {
    if (i < 0 || i >= partCount() || parts[size_t(i)].transform == transform) return;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(i)].id;
    r.part->isTransform = true;
    r.part->transform = parts[size_t(i)].transform;
    parts[size_t(i)].transform = transform;
    partUndo(i).push(std::move(r));
    syncMirrors(); // (its mirror image follows)
    modified = true;
}

void Document::setPartArray(int i, ArraySpec array, const std::string& label) {
    if (i < 0 || i >= partCount()) return;
    clampArraySpec(array);
    if (array.rule == ArrayRule::None) array = ArraySpec(); // (no rule: nothing else of it is kept)
    if (parts[size_t(i)].array == array) return;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(i)].id;
    r.part->isArray = true;
    r.part->array = parts[size_t(i)].array;
    parts[size_t(i)].array = array;
    partUndo(i).push(std::move(r));
    modified = true;
}

void Document::setPartGlass(int i, const PartGlass& glass, const std::string& label) {
    if (i < 0 || i >= partCount() || parts[size_t(i)].glass == glass) return;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = parts[size_t(i)].id;
    r.part->isGlass = true;
    r.part->glass = parts[size_t(i)].glass;
    parts[size_t(i)].glass = glass;
    partUndo(i).push(std::move(r));
    modified = true;
}

int Document::addBrush(BrushRecipe recipe) {
    recipe.clamp();
    for (size_t i = 0; i < brushes.size(); ++i) {
        if (brushes[i].name == recipe.name) {
            // A session recipe with a library brush's name is an edit of that brush: it keeps its origin.
            if (recipe.origin.source == BrushSource::Session) recipe.origin = brushes[i].origin;
            brushes[i] = std::move(recipe);
            return int(i);
        }
    }
    brushes.push_back(std::move(recipe));
    return int(brushes.size()) - 1;
}

const char* shadingName(Shading s) {
    switch (s) {
    case Shading::Smooth: return "smooth";
    case Shading::Flat: return "flat";
    default: return "default";
    }
}

bool parseShading(const std::string& name, Shading& out) {
    for (Shading s : {Shading::Default, Shading::Smooth, Shading::Flat}) {
        std::string lower = name;
        for (char& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (lower == shadingName(s)) {
            out = s;
            return true;
        }
    }
    return false;
}

const char* partBooleanName(PartBoolean b) {
    switch (b) {
    case PartBoolean::Add: return "add";
    case PartBoolean::Subtract: return "subtract";
    case PartBoolean::Intersect: return "intersect";
    default: return "none";
    }
}

bool parsePartBoolean(const std::string& name, PartBoolean& out) {
    std::string lower = name;
    for (char& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "union") lower = "add";
    for (PartBoolean b : {PartBoolean::None, PartBoolean::Add, PartBoolean::Subtract, PartBoolean::Intersect})
        if (lower == partBooleanName(b)) {
            out = b;
            return true;
        }
    return false;
}

std::string Document::assetName() const {
    if (path.empty()) return "Sculpt";
    auto stem = std::filesystem::path(std::u8string(path.begin(), path.end())).stem().u8string();
    return std::string(stem.begin(), stem.end());
}

void Document::replaceMeshUndoable(Mesh m, std::string label, bool keepTree) {
    replaceMeshUndoable(std::move(m), std::move(label), keepTree, nullptr);
}

void Document::replaceMeshUndoable(Mesh m, std::string label, BVH tree) {
    replaceMeshUndoable(std::move(m), std::move(label), false, &tree);
}

void Document::replaceMeshUndoable(Mesh m, std::string label, bool keepTree, BVH* tree) {
    if (!m.selectionSets) m.selectionSets = mesh.selectionSets; // the Part keeps its sets (restoring checks they fit)
    if (m.frame.identity()) m.frame = mesh.frame; // and where it is (a remesh keeps Local symmetry's axes)
    if (!m.frozen) m.frozen = mesh.frozen; // and its frozen levels (a remesh of the base is what they are for)
    if (m.multires && !subdivMatches(m)) m.multires.reset();
    if (mesh.multires && !m.multires) {
        // A tool rebuilt the mesh from the current level: the levels go, the undo step keeps them.
        if (const std::string note = subdivDroppedNote(mesh); !note.empty())
            notice += (notice.empty() ? "" : "; ") + note + " (undo restores them)";
        subdivReleaseCache(mesh);
    }
    UndoRecord r;
    r.label = std::move(label);
    r.mesh = std::make_unique<Mesh>(std::move(mesh));
    // The old mesh keeps its tree (undo swaps it back instead of rebuilding one) when the caller says it is current.
    if (keepTree && !bvhDirty && bvh.nodeCount()) r.meshBvh = std::make_unique<BVH>(std::move(bvh));
    bvh = BVH();
    mesh = std::move(m);
    sculptor.dynamicTopology().forgetCutEnds();
    mesh.topologyDirty = true;
    // The sets stored for the old topology go (the step's old mesh keeps them: undo brings them back).
    if (const size_t stale = dropStaleSelectionSets(mesh)) addNotice(staleSelectionSetsNote(stale, true));
    try {
        if (tree && tree->nodeCount()) bvh = std::move(*tree);
        else bvh.build(mesh);
    } catch (const std::bad_alloc&) { // out of memory landing a big mesh: the Part goes back as it was, then the caller reports
        mesh = std::move(*r.mesh);
        bvhDirty = true;
        throw;
    }
    bvhDirty = false;
    undo.push(std::move(r));
    modified = true;
    if (activeLayer >= static_cast<int>(mesh.layers.size())) activeLayer = -1;
}

double Document::unitlessExportScale(const std::string& format) const {
    if (format == "stl") return unitlessFormat == "stl" && unitlessScale > 0.0 ? unitlessScale : 1000.0;
    return unitlessScale > 0.0 ? unitlessScale : 1.0;
}

} // namespace sf
