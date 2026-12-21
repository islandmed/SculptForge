// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The calm first start: a new install opens straight on the lit scene with the brush ready, and asks one question, once, in a small
// bar that never blocks anything: "New to sculpting" or "I've sculpted before". New (also Esc, the close, or no answer for a while)
// keeps the first-moves hint; experienced offers, in one tap, the Classic sculpting keys or Blender keys (never switched silently).
// The answer is kept in ui.json (UiPrefs::startExperience) and changes in Preferences > Interface > Starting point.
#include "app/App.h"
#include "app/StartPick.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <IconsLucide.h>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdlib>

namespace sf {

namespace {
constexpr double kStartBarFoldSeconds = 120.0; // unanswered this long (drawn): it folds away as New, for good
}

// A real person's first start, or a test that asks to see it (`env SF_FIRST_MOVES 1`); never a demo, a recording or a benchmark.
bool App::calmStartAllowed() const {
    if (!options_.demo.empty() || !options_.recordPath.empty() || options_.benchmark || !options_.benchmarkScript.empty()) return false;
    return options_.uiTest.empty() || std::getenv("SF_FIRST_MOVES") != nullptr;
}

// This run is a new install's first start. (A test says so with `env SF_FIRST_MOVES 1`, set after the app began: asked each frame.)
bool App::calmStart() const {
    if (calmFirstStart_) return true;
    return !options_.uiTest.empty() && std::getenv("SF_FIRST_MOVES") != nullptr && calmStartAllowed();
}

bool App::startBarWanted() const {
    if (!calmStart() || cleanView_ || previewLod_ >= 0) return false;
    if (startPickPending()) return false; // (the interface choice first)
    if (quietStart()) return false;       // (that choice was the one question: the hint line teaches the rest)
    if (!startKeysOffer_ && uiPrefs_.startExperience >= 0) return false; // (answered, nothing left to offer)
    return !firstLoadState().blocked && !firstLoadNotesPending();
}

// The first session is still being set up: the bar is up, or the first-moves hint still teaches. The machine note and the membership
// card wait for it to end (a card in front of the first stroke is what this start is for); a long first session ends it too.
bool App::startSettling() const {
    if (!calmStart()) return false;
    if (startPickPending()) return ImGui::GetTime() < 600.0;
    if (startKeysOffer_ || uiPrefs_.startExperience < 0) return ImGui::GetTime() < 600.0;
    return hintShown("first_moves") && ImGui::GetTime() < 600.0;
}

void App::setStartExperience(int experience, bool offerKeys) {
    uiPrefs_.startExperience = std::clamp(experience, 0, 1);
    if (experience == 0) uiPrefs_.hiddenHints.erase("first_moves"); // new: the hint line teaches the first moves
    else uiPrefs_.hiddenHints.insert("first_moves");                // experienced: not told (Preferences > Hints brings it back)
    startKeysOffer_ = experience == 1 && offerKeys;
    redrawIn(0.0);
}

void App::answerStartBar(int experience) {
    setStartExperience(experience, true);
}

bool App::startBarEvent(const SDL_Event& e) {
    if (e.type != SDL_EVENT_KEY_DOWN || e.key.key != SDLK_ESCAPE || e.key.repeat) return false;
    if (!calmStart() || !(startBarShown_ || startPickShown_)) return false;
    if (ui::TextFieldFocused() || ImGui::GetTopMostPopupModal() != nullptr || drag_ != Drag::None) return false; // (Esc has its own job there)
    if (startPickShown_) answerStartPick();                // the interface choice: Esc keeps the highlighted one
    else if (startKeysOffer_) startKeysOffer_ = false;       // the keys offer: Esc keeps the keys as they are
    else if (uiPrefs_.startExperience < 0) answerStartBar(0); // the question: Esc is New
    return false; // (the key still does its own job)
}

void App::drawStartBar() {
    startBarShown_ = false;
    if (!calmSceneDone_ && calmStart()) { // (once, on the first frame: the lit scene and the Clay brush of a new install)
        calmSceneDone_ = true;
        applyCalmScene();
        if (quietStart()) {
            libraryBrowser_.setOpen(false);
            applyTouchStartState(); // (behind the card too)
        }
    }
    drawStartPick(); // the interface choice comes first; the question below waits for it
    if (!startBarWanted()) return;
    const bool offer = startKeysOffer_;
    if (startBarShownAt_ < 0.0) startBarShownAt_ = ImGui::GetTime();
    if (!offer && ImGui::GetTime() - startBarShownAt_ > kStartBarFoldSeconds) { // (ignored: New, and not asked again)
        answerStartBar(0);
        return;
    }
    startBarShown_ = true;
    const float s = uiScale_;
    const bool touch = touchLayout();
    const CanvasRect c = wholeCanvasRect();
    // The first-moves hint's top edge (it wraps on a narrow view): this bar sits just above it.
    float hintTop = c.y + c.h - ImGui::GetFrameHeight() - 20.0f * s;
    if (const ImGuiWindow* w = ImGui::FindWindowByName("##hint.first_moves"); w && w->Active && w->LastFrameActive >= ImGui::GetFrameCount() - 1)
        hintTop = w->Pos.y;
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, hintTop - 8.0f * s), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.86f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 6.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(6.0f * s));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::accent);
    if (touch) { // (a finger: every button 44 px tall)
        const float padY = std::max(ImGui::GetStyle().FramePadding.y, (ui::kMinTouchTarget - ImGui::GetFontSize()) * 0.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, padY));
    }
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    const bool open = ImGui::Begin("##startbar", nullptr, flags);
    if (open) {
        const float room = std::max(c.w - 32.0f * s, 160.0f * s) - 20.0f * s;
        const char* question = tr(offer ? "Use the keys you know?" : "Where are you starting from?");
        const std::string a = tr(offer ? "Classic sculpting keys" : "New to sculpting") + std::string("##startbar.a");
        const std::string b = tr(offer ? "Blender keys" : "I've sculpted before") + std::string("##startbar.b");
        const std::string keep = std::string(tr("Keep SculptForge keys")) + "##startbar.keep";
        const ImGuiStyle& st = ImGui::GetStyle();
        auto bw = [&](const std::string& l) { return ImGui::CalcTextSize(l.c_str(), nullptr, true).x + 2.0f * st.FramePadding.x; };
        const float close = ui::TouchHit(ImGui::GetFrameHeight());
        const float total = ImGui::CalcTextSize(question).x + bw(a) + bw(b) + (offer ? bw(keep) : 0.0f) + close + 5.0f * st.ItemSpacing.x + 12.0f * s;
        const bool oneLine = total <= room;
        ImGui::AlignTextToFramePadding();
        if (!oneLine) ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + room);
        ImGui::TextUnformatted(question);
        if (!oneLine) ImGui::PopTextWrapPos();
        if (oneLine) ImGui::SameLine(0.0f, 12.0f * s);
        if (!offer) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive)); // (New is the default answer; the keys offer has none)
        const bool first = ImGui::Button(a.c_str());
        if (!offer) ImGui::PopStyleColor();
        ImGui::SameLine();
        const bool second = ImGui::Button(b.c_str());
        bool kept = false;
        if (offer) {
            ImGui::SameLine();
            kept = ImGui::Button(keep.c_str());
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        const bool closed = ui::GlyphButton("##startbar.close", ICON_LC_X, ImVec2(close, close));
        ImGui::PopStyleColor();
        ui::HelpText("Close", "Esc",
                     offer ? "Keep the keys as they are. Preferences > Input changes them any time."
                           : "Same as New to sculpting. The question is not asked again; Preferences > Interface > Starting point changes it.");
        if (offer) {
            if (first) { setInputStyle(0); startInputStyle_ = 0; saveProjectPrefs(); status_ = "Keys: Classic sculpting keys (Preferences > Input changes them)"; }
            if (second) { setInputStyle(2); startInputStyle_ = 2; saveProjectPrefs(); status_ = "Keys: Blender (Preferences > Input changes them)"; }
            if (first || second || kept || closed) startKeysOffer_ = false;
        } else {
            if (first || closed) answerStartBar(0);
            else if (second) answerStartBar(1);
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(touch ? 4 : 3);
}

// The lit starting scene of a new install: a clay ball under three soft lights (key, fill, rim: balanced so together they add one
// light's worth) and the Clay brush, which lays a readable, soft ridge where Standard raises a faint one. Everything shipped
// already; an existing install keeps its own look and brush.
void App::applyCalmScene() {
    renderSettings_.lights = {viewLightPreset(ViewLight::Role::Key), viewLightPreset(ViewLight::Role::Fill), viewLightPreset(ViewLight::Role::Rim)};
    if (const Action* a = actions_.find("brush.clay"); a && a->run) a->run();
}

} // namespace sf
