// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A model added from a file is always seen (a print-size STL is 0.2 units tall: inside the start sphere there was nothing
// to see, and it looked broken). Only the ways in a person uses come here; scripts and AI tools run part_append as before.
//  * Start sphere nobody has touched: it steps aside (hidden, not deleted).
//  * Real work and the new Part hidden inside or behind it: the new Part is shown alone.
//  * Far smaller / larger than what's there: a line offers Scale to fit.
// Nothing is moved or resized unless asked, and the whole import is one undo step.
#include "app/App.h"

#include "app/I18n.h"
#include "app/Ui.h"
#include "core/Parts.h"
#include "core/Undo.h"
#include "core/Units.h"

#include <imgui_internal.h>


#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

constexpr float kFarSize = 4.0f; // "far smaller / larger": 4 times either way

float largestSide(const AABB& b) {
    const glm::vec3 e = b.extent();
    return std::max({e.x, e.y, e.z});
}

// Can any of the new Parts be seen past the old ones? Rays from the view to a few hundred of their points: enclosed by
// or behind what was there, they are all stopped. A horn poking out of a head is not, even inside the head's box.
// (Boxes can't tell those apart: putting the artist's own sculpt away for a horn that shows would be worse than nothing.)
bool buried(Document& doc, const Camera& cam, const std::vector<int>& added) {
    constexpr size_t kPoints = 400;
    const glm::mat4 viewProj = cam.projection() * cam.view();
    size_t total = 0, seen = 0;
    for (int i : added) {
        const std::vector<glm::vec3>& pos = doc.partMesh(i).positions;
        const glm::mat4 place = doc.parts[size_t(i)].transform;
        const size_t stride = std::max<size_t>(1, pos.size() / kPoints);
        for (size_t v = 0; v < pos.size(); v += stride) {
            const glm::vec3 at(place * glm::vec4(pos[v], 1.0f));
            const glm::vec4 clip = viewProj * glm::vec4(at, 1.0f);
            if (clip.w <= 0.0f) continue;
            glm::vec3 origin, dir;
            cam.screenRay(clip.x / clip.w + 1.0f, 1.0f - clip.y / clip.w, 2.0f, 2.0f, origin, dir);
            RayHit hit;
            ++total;
            if (nearestPartOnRayExcept(doc, origin, dir, added, hit) < 0 || hit.t >= glm::dot(at - origin, dir)) ++seen;
        }
    }
    return total > 0 && seen * 50 < total; // (under 2 %: a speck through a gap is still not seen)
}

std::string commaList(const std::vector<int>& v) {
    std::string out;
    for (int i : v) out += (out.empty() ? "" : ",") + std::to_string(i);
    return out;
}

std::string xyz(glm::vec3 v) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.9g,%.9g,%.9g", double(v.x), double(v.y), double(v.z));
    return buf;
}

} // namespace

void App::appendModelFile(const std::string& path, Args args) {
    args["path"] = path;
    std::vector<uint32_t> before;
    std::vector<int> shown;
    AABB old;
    for (int i = 0; i < doc_.partCount(); ++i) {
        before.push_back(doc_.parts[size_t(i)].id);
        const AABB b = doc_.partBounds(i);
        if (!doc_.parts[size_t(i)].visible || !b.valid()) continue;
        shown.push_back(i);
        old.expand(b.min);
        old.expand(b.max);
    }
    const bool startSphere = startSphereUntouched();
    const Camera view = camera_;

    UndoBatchScope batch(true);
    runCommand("part_append", args);
    if (!lastCommandOk_) return;
    importFit_ = {};
    // (an import that was undone cannot come back once something new is done, and its ids may be used again)
    const std::vector<int> stages = importStages();
    for (size_t i = stages.size(); i-- > 0;)
        if (stages[i] == 0) importViews_.erase(importViews_.begin() + long(i));

    std::vector<int> added;
    AABB fresh;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (std::find(before.begin(), before.end(), doc_.parts[size_t(i)].id) != before.end()) continue;
        added.push_back(i);
        const AABB b = doc_.partBounds(i);
        if (!b.valid()) continue;
        fresh.expand(b.min);
        fresh.expand(b.max);
    }
    if (added.empty() || !fresh.valid() || !old.valid()) {
        frameView(sceneBounds());
        return;
    }
    // (the old Parts' indices moved if the new ones went in above them)
    std::vector<int> others;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (doc_.parts[size_t(i)].visible && std::find(before.begin(), before.end(), doc_.parts[size_t(i)].id) != before.end())
            others.push_back(i);
    const float newSide = largestSide(fresh), oldSide = largestSide(old);
    const bool farSize = newSide > 0.0f && oldSide > 0.0f && (newSide * kFarSize < oldSide || oldSide * kFarSize < newSide);

    frameView(sceneBounds());
    const bool hidden = !others.empty() && buried(doc_, camera_, added); // as the view stands with everything in it
    importViews_.push_back({{}, view, largestSide(fresh), false});
    for (int i : added) importViews_.back().added.push_back(doc_.parts[size_t(i)].id);
    if (importViews_.size() > 16) importViews_.erase(importViews_.begin());
    if (!hidden && !farSize) return;

    const bool putAway = (startSphere || hidden) && !others.empty();
    if (putAway) {
        for (int i : others) importFit_.hidden.push_back(doc_.parts[size_t(i)].id);
        for (uint32_t id : importFit_.hidden) importAway_.emplace_back(id, true);
        const std::string status = status_;
        runCommand("part_visibility_set", {{"indices", commaList(others)}, {"visible", false}});
        status_ = status;
    }
    if (putAway) { // (a Part that shows on the sculpt keeps the view that has both)
        frameView(fresh);
        importViews_.back().solo = true;
    }
    importFit_.sphere = startSphere;
    for (int i : added) importFit_.added.push_back(doc_.parts[size_t(i)].id);
    importFit_.name = doc_.parts[size_t(added.front())].name;
    importFit_.newSide = newSide;
    importFit_.oldSide = oldSide;
    importFit_.oldCentre = old.center();
    importFit_.oldMaxX = old.max.x;
    importFit_.offer = farSize;
}

AABB App::partsBounds(const std::vector<uint32_t>& ids) const {
    AABB b;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (std::find(ids.begin(), ids.end(), doc_.parts[size_t(i)].id) == ids.end()) continue;
        const AABB part = doc_.partBounds(i);
        if (!part.valid()) continue;
        b.expand(part.min);
        b.expand(part.max);
    }
    return b;
}

std::vector<int> App::importStages() const {
    std::vector<int> out;
    for (const ImportView& v : importViews_) {
        const AABB b = partsBounds(v.added);
        out.push_back(!b.valid() ? 0 : std::abs(largestSide(b) - v.newSide) <= v.newSide * 0.01f ? 1 : 2);
    }
    return out;
}

// After an undo or redo: an import taken back gives the old view back, and so on the way forward again.
void App::followImportUndo(const std::vector<int>& was) {
    const std::vector<int> now = importStages();
    for (size_t i = 0; i < was.size() && i < now.size(); ++i) {
        if (now[i] == was[i]) continue;
        if (now[i] == 0)
            camera_ = importViews_[i].before;
        else
            frameView(now[i] == 1 && importViews_[i].solo ? partsBounds(importViews_[i].added) : sceneBounds());
    }
}

bool App::startSphereUntouched() const {
    return doc_.partCount() == 1 && doc_.path.empty() && startSphereId_ != 0 && doc_.parts[0].id == startSphereId_ &&
           doc_.partUndo(0).revision() == startSphereRevision_;
}

void App::showImportHidden() {
    std::vector<int> back;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (std::find(importFit_.hidden.begin(), importFit_.hidden.end(), doc_.parts[size_t(i)].id) != importFit_.hidden.end())
            back.push_back(i);
    if (!back.empty()) runCommand("part_visibility_set", {{"indices", commaList(back)}, {"visible", true}});
    importFit_.hidden.clear();
}

// The new Part(s) as large as what was there: in the start sphere's place, or beside real work (on +X, as Append's
// primitives land) with everything shown again. One undo step.
void App::scaleImportToFit() {
    const ImportFit fit = importFit_;
    const float factor = fit.oldSide / fit.newSide;
    std::vector<int> added;
    AABB fresh;
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (std::find(fit.added.begin(), fit.added.end(), doc_.parts[size_t(i)].id) == fit.added.end()) continue;
        added.push_back(i);
        const AABB b = doc_.partBounds(i);
        fresh.expand(b.min);
        fresh.expand(b.max);
    }
    if (added.empty() || !fresh.valid()) return;
    const glm::vec3 pivot = fresh.center();
    glm::vec3 to = fit.oldCentre;
    if (!fit.sphere) to.x = fit.oldMaxX + fresh.extent().x * factor * 0.6f;
    const int active = doc_.activePart;
    {
        UndoBatchScope batch(true);
        if (!fit.sphere) showImportHidden();
        for (int i : added) {
            if (doc_.activePart != i) runCommand("part_select", {{"index", double(i)}});
            runCommand("transform", {{"scale", double(factor)}, {"pivot", xyz(pivot)}, {"translate", xyz(to - pivot)}, {"masked", false}});
        }
        if (doc_.activePart != active) runCommand("part_select", {{"index", double(active)}});
    }
    importFit_.offer = false;
    frameView(sceneBounds());
    if (!fit.sphere) importFit_ = {};
}

// The line under the view after such an import.
void App::drawImportFit(const CanvasRect& c) {
    (void)c;
    // Something put away is back (Show sphere, its eye, Unhide all): a view framed on a small Part would be inside it.
    bool back = false;
    for (auto& [id, was] : importAway_) {
        bool hidden = false;
        for (const Part& p : doc_.parts) hidden = hidden || (p.id == id && !p.visible);
        back = back || (was && !hidden);
        was = hidden;
    }
    if (back && partEnclosing(doc_, camera_.position()) >= 0) frameView(sceneBounds());
    if (importFit_.added.empty()) return;
    bool there = false, stillHidden = false;
    for (int i = 0; i < doc_.partCount(); ++i) {
        const Part& p = doc_.parts[size_t(i)];
        there = there || p.id == importFit_.added.front();
        stillHidden = stillHidden || (!p.visible && std::find(importFit_.hidden.begin(), importFit_.hidden.end(), p.id) !=
                                                        importFit_.hidden.end());
    }
    if (!stillHidden) importFit_.hidden.clear(); // (shown again, by undo or the Parts list)
    if (!there || (!importFit_.offer && importFit_.hidden.empty())) { // undone, another scene, or nothing left to say
        importFit_ = {};
        return;
    }
    if (firstLoadTurn_ != FirstLoadNote::None) return; // (a first-load note has the place; this one waits)
    // (the 2027 layout's brush bar floats over the canvas's foot: the line goes above it, never over Size and Intensity)
    if (const ImGuiWindow* bar = ImGui::FindWindowByName("##bar2027"); bar && (bar->Active || bar->WasActive)) noteBottom_ = bar->Pos.y;
    const bool open = beginNote("##importfit", FirstLoadNote::None, 520.0f, ImGuiWindowFlags_NoTitleBar);
    noteBottom_ = 0.0f;
    if (open) {
        const ImVec2 btn(0.0f, ui::TouchHit(0.0f));
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        bool first = true;
        auto button = [&](const char* label) {
            const float w = ImGui::CalcTextSize(label, nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
            if (!first) {
                ImGui::SameLine();
                if (ImGui::GetCursorPosX() + w > right) ImGui::NewLine();
            }
            first = false;
            return ImGui::Button(label, btn);
        };
        if (importFit_.offer)
            ImGui::TextWrapped(tr("%s is %s across, your sculpt is %s."), importFit_.name.c_str(),
                               formatLength(importFit_.newSide, lengthUnit()).c_str(),
                               formatLength(importFit_.oldSide, lengthUnit()).c_str());
        if (!importFit_.hidden.empty())
            ImGui::TextWrapped("%s", importFit_.sphere ? tr("The start sphere is hidden.") : tr("Only the new Part is shown."));
        if (importFit_.offer) {
            if (button(tr("Scale to fit##importfit"))) scaleImportToFit();
            if (button(tr("Keep real size##importfit"))) importFit_.offer = false;
        }
        if (!importFit_.hidden.empty()) {
            if (button(importFit_.sphere ? tr("Show sphere##importfit") : tr("Show all Parts##importfit"))) showImportHidden();
            if (!importFit_.offer && button(tr("Close##importfit"))) importFit_ = {};
        }
    }
    endNote();
}

} // namespace sf
