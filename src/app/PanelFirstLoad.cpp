// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first-load pop-ups in one place (FirstLoad.h has the rules): whose turn a note is, where a note sits and how big it
// reads, and the list of boxes the UI tests check for overlaps and the safe area.
#include "app/App.h"
#include "app/HwProfileUi.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>

namespace sf {

// The modal cards as a sheet: a phone (PhoneSheet.h), and any touch screen held upright, where the painted 920 px card came out a
// short strip with 12 px text.
bool App::sheetCards() const {
    if (phoneCards()) return true;
    if (!touchLayout()) return false;
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    return view.x < view.y;
}

FirstLoadState App::firstLoadState() const {
    FirstLoadState s;
    const bool scripted = options_.benchmark || !options_.benchmarkScript.empty() || !options_.demo.empty();
    s.blocked = showWelcome_ || supportCardOpen() || whatsNewOpen() || showWhatsNew_ || quickTourOpen_ || launchAppealOpen_ ||
                memberCard_ != MemberMoment::None || appealOpen_ || memberVerifying_ || storeGateBlocking() ||
                (hardwareCalibrating() && !calibrationQuiet()) || // (a quiet check has no box: the first start's card does not wait for it)
                doc_.sculptor.strokeActive() || ImGui::GetTopMostPopupModal() != nullptr;
    s.pendingLanguage = languageBar_ && language() == languageBarFor_;
    s.pendingTourOffer = quickTourOffer_ && !quickTourOpen_;
    s.pendingTierCard = hwProfile_ && !hwProfile_->calibrator && hwProfile_->tierCard && !scripted && !startSettling(); // (a new install: after the first moves)
    s.pendingNewLook = newLookCard_;
    s.pendingBigMesh = bigMeshTipOpen_;
    s.pendingPerfRollback = perfRollbackNoteOpen_;
    // The first session: one pop-up. (A crash's performance rollback still says so.)
    if (quietStart()) s.pendingLanguage = s.pendingTourOffer = s.pendingTierCard = s.pendingNewLook = false;
    return s;
}

bool App::firstLoadNotesPending() const { return sf::firstLoadNotesPending(firstLoadState()); }

// Called every frame before the notes draw: the one whose turn it is. When the note on screen goes away the next waits a beat.
void App::tickFirstLoad() {
    const double now = ImGui::GetTime();
    const FirstLoadNote want = firstLoadNextNote(firstLoadState());
    if (want != firstLoadTurn_) {
        if (firstLoadTurn_ != FirstLoadNote::None) {
            firstLoadTurn_ = FirstLoadNote::None;
            firstLoadBeatUntil_ = now + kFirstLoadBeat;
        } else if (now >= firstLoadBeatUntil_) {
            firstLoadTurn_ = want;
        }
        if (want != FirstLoadNote::None && firstLoadTurn_ == FirstLoadNote::None) redrawIn(kFirstLoadBeat);
    }
}

CanvasRect App::noteRoom() const {
    const CanvasRect safe = safeRect();
    const CanvasRect c = canvasRect();
    if (phoneCards()) {
        // A phone: the whole width (the strip between the shelves is narrow), but above the bottom shelf and under the bars while
        // that leaves room for a note; a phone held sideways has none to spare, so a note takes the whole safe area there.
        const float y0 = std::max(c.y, safe.y), y1 = std::min(c.y + c.h, safe.y + safe.h);
        if (y1 - y0 >= 380.0f * uiScale_ * 0.75f) return {safe.x, y0, safe.w, y1 - y0};
        return safe;
    }
    const float x0 = std::max(c.x, safe.x), y0 = std::max(c.y, safe.y);
    const float x1 = std::min(c.x + c.w, safe.x + safe.w), y1 = std::min(c.y + c.h, safe.y + safe.h);
    if (x1 - x0 < 64.0f || y1 - y0 < 64.0f) return safe;
    return {x0, y0, x1 - x0, y1 - y0};
}

// One note: bottom centre of the room, as wide as FirstLoad.h says, its text raised on a finger layout.
bool App::beginNote(const char* name, FirstLoadNote which, float logicalW, ImGuiWindowFlags extra, bool* open, float bgAlpha) {
    (void)which;
    const bool touch = touchLayout();
    const float s = uiScale_;
    CanvasRect room = noteRoom();
    if (noteBottom_ > room.y + 80.0f * s) room.h = std::min(room.h, noteBottom_ - room.y);
    const ImVec2 view = ImGui::GetIO().DisplaySize;
    const float margin = (touch ? 16.0f : 12.0f) * s;
    if (noteFitFor_ != name) { // (another note: the fit starts again)
        noteFitFor_ = name;
        noteFit_ = 1.0f;
    }
    noteTextScale_ = (room.h < 360.0f * s ? 1.0f : firstLoadTextBoost(touch, s)) * noteFit_; // (a sideways phone: no room for bigger text)
    const float w = firstLoadNoteWidth(touch, logicalW * std::max(noteTextScale_, 1.0f), s, room.w, std::min(view.x, view.y), margin);
    ImGui::SetNextWindowPos(ImVec2(room.x + room.w * 0.5f, room.y + room.h - margin), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    noteMaxH_ = std::max(room.h - 2.0f * margin, 80.0f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, noteMaxH_));
    if (bgAlpha >= 0.0f) ImGui::SetNextWindowBgAlpha(bgAlpha); // (negative: the surface's own)
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | extra;
    if (touch) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * s, 12.0f * s));
    const bool began = ImGui::Begin(name, open, flags);
    if (touch) ImGui::PopStyleVar();
    if (began) {
        if (noteTextScale_ != 1.0f) ImGui::SetWindowFontScale(noteTextScale_);
        noteBox(name);
    }
    return began;
}

// A note taller than its room (a long tip on a phone) shrinks its text a step a frame until it fits, so its buttons stay whole on screen.
void App::endNote() {
    if (noteMaxH_ > 0.0f) {
        const float need = ImGui::GetCursorPosY() + ImGui::GetStyle().WindowPadding.y; // (the whole content, clipped or not)
        if (need > noteMaxH_ + 1.0f) {
            noteFit_ = std::max(0.55f, noteFit_ * std::max(0.8f, noteMaxH_ / need * 0.98f));
            redrawIn(0.0);
        }
    }
    ImGui::End();
}

void App::noteBox(const char* id) {
    const ImVec2 p = ImGui::GetWindowPos(), z = ImGui::GetWindowSize();
    const int frame = ImGui::GetFrameCount();
    for (NoteBox& b : noteBoxes_)
        if (b.id == id) {
            b.rect = ImVec4(p.x, p.y, p.x + z.x, p.y + z.y);
            b.frame = frame;
            return;
        }
    noteBoxes_.push_back({id, ImVec4(p.x, p.y, p.x + z.x, p.y + z.y), frame});
}

} // namespace sf
