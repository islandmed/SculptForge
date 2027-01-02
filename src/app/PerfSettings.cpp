// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The four experimental Performance settings, kept safe (rules and numbers: PerfSafety.h):
//  * setPerfPref: the one way any of them turns on. A setting this scene and computer can't carry stays off and says why.
//  * tickPerfGuard: once a second while one is on, a scene that has outgrown the memory switches it off for now (the
//    preference stays; it comes back when the memory does).
//  * rollBackPerfTrial / clearPerfTrial: a setting turned on is "in trial" until a session closes normally. A start that
//    finds the last session ended without closing (CrashLog.h previousCrashed) turns the trial's settings back off, writes
//    it to the log and shows a note with a way to turn them back on (12-20: the app vanished on the owner's laptop after
//    all four were turned on and the benchmark ran again; no note, no core dump).
#include "app/App.h"
#include "app/CrashLog.h"
#include "app/FirstLoad.h"
#include "app/HwProfileUi.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/HardwareProfile.h"
#include "core/MemoryGuard.h"
#include "render/GL.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace sf {

namespace {

bool& prefOf(UiPrefs& p, bool PerfFlags::* which) {
    if (which == &PerfFlags::keepStrokesEditable) return p.keepStrokesEditable;
    if (which == &PerfFlags::backgroundPreview) return p.backgroundPreview;
    return p.fastUpload;
}

PerfFlags flagsOf(const UiPrefs& p) {
    PerfFlags f;
    f.keepStrokesEditable = p.keepStrokesEditable;
    f.backgroundPreview = p.backgroundPreview;
    f.fastUpload = p.fastUpload;
    return f;
}

constexpr bool PerfFlags::*kAll[] = {&PerfFlags::keepStrokesEditable, &PerfFlags::backgroundPreview, &PerfFlags::fastUpload};

std::string reasonFor(const PerfVerdict& v, const PerfFlags& which) {
    const std::string name = perfFlagNames(which);
    for (const std::string& r : v.reasons)
        if (r.rfind(name + ":", 0) == 0) return r.substr(name.size() + 2);
    return v.reasons.empty() ? std::string("not enough memory") : v.reasons.front();
}

} // namespace

PerfMachine App::perfMachine() const {
    PerfMachine m;
    m.sceneTriangles = sceneTrianglesWithMicro();
    for (int i = 0; i < doc_.partCount(); ++i)
        if (const Mesh& part = doc_.partMesh(i); doc_.parts[size_t(i)].visible && part.micro)
            perfAddMicro(m, part.triangleCount(), microTriangleCount(part), size_t(part.micro->samples), part.micro->hasMask());
    m.totalRamBytes = totalMemoryBytes();
    m.freeRamBytes = availableMemoryBytesCached();
    m.unifiedMemory = hwProfile_ && perfSharesMemory(hwProfile_->profile.hardware.gpuKind);
    m.bufferStorage = gl::BufferStorage != nullptr;
    return m;
}

// Why this setting can't be turned on now ("" = it can, or it is on): Preferences > Performance greys it out and says so.
std::string App::perfPrefRefusal(bool PerfFlags::* which) const {
    PerfFlags want = flagsOf(uiPrefs_), one;
    if (want.*which) return {};
    want.*which = one.*which = true;
    const PerfVerdict v = perfSafety(perfMachine(), want);
    if (v.allowed.*which) return {};
    const std::string name = perfFlagNames(one) + ":";
    PerfRefusal r = v.refusals.front();
    for (size_t i = 0; i < v.reasons.size(); ++i)
        if (v.reasons[i].rfind(name, 0) == 0) r = v.refusals[i];
    char text[512];
    const std::string need = perfGigabytes(r.need), may = perfGigabytes(r.may), of = perfGigabytes(r.of);
    switch (r.why) {
    case PerfRefusal::Why::Driver: return tr("Not now: this graphics driver has no persistent buffers.");
    case PerfRefusal::Why::SmallComputer:
        std::snprintf(text, sizeof text, tr("Not now: this computer has %s of memory; this setting needs 8 GB or more."), of.c_str());
        break;
    case PerfRefusal::Why::Free:
        std::snprintf(text, sizeof text, tr("Not now: needs about %s, and only %s of the %s free may be used."), need.c_str(), may.c_str(), of.c_str());
        break;
    case PerfRefusal::Why::Total:
        std::snprintf(text, sizeof text, tr("Not now: needs about %s, and only %s of this computer's %s may be used."), need.c_str(), may.c_str(), of.c_str());
        break;
    }
    return text;
}

bool App::setPerfPref(bool PerfFlags::* which, bool on, bool announce) {
    bool& pref = prefOf(uiPrefs_, which);
    PerfFlags one;
    one.*which = true;
    const std::string name = perfFlagNames(one);
    std::string said = name; // the status line's own wording: "Fast upload on" (the first letter capital, the rest not)
    for (size_t i = 1; i < said.size(); ++i) said[i] = char(std::tolower(static_cast<unsigned char>(said[i])));
    if (!on) {
        pref = false;
        uiPrefs_.perfTrial.*which = false;
        if (announce) status_ = said + " off";
        return true;
    }
    if (pref) return true;
    PerfFlags want = flagsOf(uiPrefs_);
    want.*which = true;
    const PerfVerdict v = perfSafety(perfMachine(), want);
    if (!(v.allowed.*which)) {
        const std::string why = reasonFor(v, one);
        status_ = "Not turned on: " + name + " - " + why;
        SDL_Log("Performance: %s not turned on (%s)", name.c_str(), why.c_str());
        return false;
    }
    pref = true;
    uiPrefs_.perfTrial.*which = true; // on trial until a session closes normally
    uiPrefs_.perfRolledBack.*which = false;
    if (announce) status_ = said + " on";
    std::string err;
    if (!uiConfigPath().empty()) saveUiPrefs(err); // now, not in half a second: a crash soon after must find the trial on disk
    return true;
}

void App::tickPerfGuard() {
    const PerfFlags prefs = flagsOf(uiPrefs_);
    if (!prefs.any()) {
        perfGuardOff_ = PerfFlags();
        perfGuardWhy_.clear();
        return;
    }
    const double now = ImGui::GetTime(); // (the frame clock: a UI test's frames run faster than the wall clock)
    if (perfGuardAt_ >= 0.0 && now - perfGuardAt_ < 1.0) return;
    perfGuardAt_ = now;
    if (doc_.sculptor.strokeActive()) return; // (never flips under a stroke)
    PerfMachine m = perfMachine();
    // A setting that went off comes back only with some room to spare (15 %), so the edge doesn't flap.
    if (perfGuardOff_.any() && m.freeRamBytes > 0) m.freeRamBytes = size_t(double(m.freeRamBytes) * 0.85);
    const PerfVerdict v = perfSafety(m, prefs);
    PerfFlags off;
    for (bool PerfFlags::* f : kAll) off.*f = prefs.*f && !(v.allowed.*f);
    if (off == perfGuardOff_) return;
    perfGuardOff_ = off;
    perfGuardWhy_.clear();
    for (const std::string& r : v.reasons) perfGuardWhy_ += (perfGuardWhy_.empty() ? "" : "\n") + r;
    if (off.any()) {
        status_ = "Off for now: " + perfFlagNames(off) + " (this scene is too big for the free memory; they come back when there is room)";
        SDL_Log("Performance: %s off for now: %s", perfFlagNames(off).c_str(), perfGuardWhy_.c_str());
    } else {
        SDL_Log("Performance: the settings that were off for now are on again");
    }
}

void App::setPerfSessionAsleep(bool asleep) {
    const bool now = asleep && uiPrefs_.perfTrial.any();
    if (uiPrefs_.perfSessionAsleep == now) return;
    uiPrefs_.perfSessionAsleep = now;
    std::string err;
    if (!uiConfigPath().empty()) saveUiPrefs(err); // now: the app may be ended at any moment from here
}

bool App::restorePerfRolledBack() {
    PerfFlags back;
    perfRestoreRefused_.clear();
    for (bool PerfFlags::* f : kAll) {
        if (!(uiPrefs_.perfRolledBack.*f)) continue;
        if (setPerfPref(f, true, false)) {
            back.*f = true;
            uiPrefs_.perfRolledBack.*f = false;
        } else {
            perfRestoreRefused_ += (perfRestoreRefused_.empty() ? "" : "\n") + status_; // it stays off, and stays listed
        }
    }
    if (!perfRestoreRefused_.empty()) return false; // (the status line keeps the refusal)
    status_ = perfFlagNames(back) + " on again";
    return true;
}

// The version and graphics driver this start runs with. (UI tests: SF_TEST_ENGINE_ON=... stands for another one.)
static std::string versionAndDriver() {
    if (const char* v = std::getenv("SF_TEST_ENGINE_ON"); v && *v) return v;
    std::string s = SCULPTFORGE_VERSION;
    for (const GLenum what : {GL_RENDERER, GL_VERSION})
        if (const char* v = reinterpret_cast<const char*>(gl::GetString(what))) s += std::string(" | ") + v;
    return s;
}

// Strokes on the picture (ScreenFirst.cpp) have no switch: a session that crashed after using them turns them off for the next one, and they are
// back at the start after it. The first session to use them again crashes too: off until SculptForge or the graphics driver is another one.
void App::rollBackPictureStrokes(bool crashed) {
    const std::string now = versionAndDriver();
    const bool used = std::exchange(uiPrefs_.pictureTrial, false);
    bool changed = used;
    pictureOff_ = false;
    if (used && crashed) {
        pictureOff_ = true;
        if (std::exchange(uiPrefs_.pictureCrashedOnce, !uiPrefs_.pictureCrashedOnce)) uiPrefs_.pictureOffFor = now;
        SDL_Log("The last session ended without closing and had used strokes on the picture: off %s", uiPrefs_.pictureOffFor.empty() ? "for this session" : "with this version and graphics driver");
    } else if (used) {
        uiPrefs_.pictureCrashedOnce = false; // (it closed: proven)
    }
    if (!uiPrefs_.pictureOffFor.empty()) {
        pictureOff_ = uiPrefs_.pictureOffFor == now;
        if (!pictureOff_) {
            uiPrefs_.pictureOffFor.clear();
            changed = true;
        }
    }
    pictureOffSaid_ = false;
    std::string err;
    if (changed && !uiConfigPath().empty()) saveUiPrefs(err);
}

// Said when a start is through (its own steps have a word each) and at the first stroke that goes the slower way: a restored sculpt's word came between.
// Short: the status line shows it whole.
void App::sayPictureOff() {
    if (!pictureOff_) return;
    status_ = uiPrefs_.pictureOffFor.empty() ? "Crashed: slower strokes until restart" : "Crashed twice: slower until an update";
    statusWholeFor_ = status_;
}

void App::rollBackPerfTrial() {
    struct Unmark { // (last: what it led to is in ui.json by then)
        App& app;
        ~Unmark() { app.screenFirstUnmark(); }
    } unmark{*this};
    // Android and iPadOS end a background app without a word (no closing line in the log): that session ended normally.
    if (uiPrefs_.perfSessionAsleep) {
        uiPrefs_.perfSessionAsleep = false;
        rollBackPictureStrokes(false);
        uiPrefs_.perfTrial = PerfFlags();
        std::string err;
        if (!uiConfigPath().empty()) saveUiPrefs(err);
        return;
    }
    // (UI tests: SF_TEST_LAST_SESSION_CRASHED=1 says the last session did not close, as `restart` starts again; =engine: and had used strokes
    // on the picture, for a real start, which reads no ui.json in a test)
    const char* forced = std::getenv("SF_TEST_LAST_SESSION_CRASHED");
    const bool engine = forced && std::strcmp(forced, "engine") == 0;
    uiPrefs_.pictureTrial |= engine;
    const bool crashed = crashlog::previousCrashed() || engine || (forced && *forced == '1');
    if (crashed && screenFirstWasMarked()) uiPrefs_.pictureTrial = true;
    rollBackPictureStrokes(crashed);
    if (!crashed) return; // the last session closed: whatever it had on is proven
    const PerfFlags off = perfRollback(flagsOf(uiPrefs_), uiPrefs_.perfTrial);
    if (!off.any()) {
        uiPrefs_.perfTrial = PerfFlags();
        return;
    }
    for (bool PerfFlags::* f : kAll)
        if (off.*f) prefOf(uiPrefs_, f) = false;
    uiPrefs_.perfRolledBack = off;
    uiPrefs_.perfTrial = PerfFlags();
    perfRollbackNoteOpen_ = true;
    SDL_Log("The last start crashed: %s turned back off (Preferences > Performance turns them back on)", perfFlagNames(off).c_str());
    std::string err;
    if (!uiConfigPath().empty()) saveUiPrefs(err);
}

void App::clearPerfTrial() {
    uiPrefs_.perfTrial = PerfFlags();
    if (std::exchange(uiPrefs_.pictureTrial, false)) uiPrefs_.pictureCrashedOnce = false;
    screenFirstUnmark();
}

void App::drawPerfRollbackNote() {
    if (!perfRollbackNoteOpen_ || !noteTurn(FirstLoadNote::PerfRollback)) return;
    bool open = true;
    ui::PushRole(theme::Role::Warning);
    const bool began = beginNote("The last start crashed##perfrollback", FirstLoadNote::PerfRollback, 500.0f, 0, &open);
    ui::PopRole();
    if (began) {
        ui::RoleStrip(theme::Role::Warning);
        ui::TitleCloseHit(&open);
        ImGui::TextWrapped("%s", "SculptForge didn't close properly last time, so these settings are turned back off:");
        ImGui::Spacing();
        ImGui::Bullet();
        ImGui::TextWrapped("%s", perfFlagNames(uiPrefs_.perfRolledBack).c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", "They are experimental; the log (Help > Open log folder) says what happened. Restore turns them back on, "
                           "here or any time in Preferences > Performance.");
        if (!perfRestoreRefused_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::danger);
            ImGui::TextWrapped("%s", perfRestoreRefused_.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        if (ImGui::Button(tr("Restore"), ImVec2(0.0f, ui::TouchHit(0.0f)))) {
            if (restorePerfRolledBack()) open = false; // (refused ones keep the note up, with why)
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Performance settings##bigmesh"), ImVec2(0.0f, ui::TouchHit(0.0f)))) {
            openPerformancePrefs();
            open = false;
        }
        ImGui::SameLine();
        if (ui::DismissButton(tr("Got it##bigmesh"))) open = false;
    }
    endNote();
    if (!open) perfRollbackNoteOpen_ = false;
}

} // namespace sf
