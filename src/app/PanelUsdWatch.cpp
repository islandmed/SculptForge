// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Watch USD file...: a USD file another program keeps saving (io/UsdWatch.h) is opened as Parts, and each save
// reloads them. Checked once a second by looking at the file's time and size: local files only. A Part changed here
// is not replaced without asking.
#include "app/App.h"

#include "app/I18n.h"

#include <string>
#include <utility>

namespace sf {

void App::watchUsdFile(const std::string& path) {
    if (path.empty()) return;
    std::string message;
    if (!usdWatch_.start(doc_, path, !uiPrefs_.fixImportWinding, message)) {
        status_ = "Watch USD file: " + message;
        return;
    }
    clearLods();
    status_ = message;
    frameView(sceneBounds());
    updateTitle();
}

void App::stopUsdWatch() {
    usdWatch_.stop();
    status_ = "Stopped watching the USD file; its Parts stay as they are";
}

void App::pollUsdWatch() {
    if (!usdWatch_.active() || !modelMayChange(false)) return;
    // UI tests look every frame (their frames are simulated); the app once a second.
    const Uint64 now = SDL_GetTicksNS();
    const Uint64 interval = options_.uiTest.empty() ? 1'000'000'000ull : 0;
    if (usdWatchPollNs_ != 0 && now - usdWatchPollNs_ < interval) return;
    usdWatchPollNs_ = now;
    const UsdWatch::Result r = usdWatch_.poll(doc_, double(now) * 1e-9, !uiPrefs_.fixImportWinding);
    if (r.event == UsdWatch::Event::Idle) return;
    status_ = r.message;
    if (r.event != UsdWatch::Event::Failed) clearLods();
    if (r.event == UsdWatch::Event::Failed) SDL_Log("%s", r.message.c_str());
    if (r.event == UsdWatch::Event::Reloaded || r.event == UsdWatch::Event::Conflict) updateTitle();
}

void App::drawUsdWatchConfirm() {
    if (!usdWatch_.conflicted()) return;
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    if (!ImGui::Begin(tr("USD file changed"), &open,
                      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    ImGui::PushTextWrapPos(460 * s);
    ImGui::TextWrapped("%s", tr("The file was saved again, and these Parts were also changed here:"));
    for (const std::string& name : usdWatch_.conflicts(doc_)) ImGui::BulletText("%s", name.c_str());
    ImGui::TextWrapped("%s", tr("Reload from file replaces them with the file's version (Undo brings your changes back). "
                                "Keep mine leaves them as they are."));
    ImGui::PopTextWrapPos();
    bool reload = ImGui::Button(tr("Reload from file##usdwatch"), ImVec2(170 * s, 0));
    ImGui::SameLine();
    const bool keep = ImGui::Button(tr("Keep mine##usdwatch"), ImVec2(120 * s, 0)) || !open;
    ImGui::End();
    if (keep || (reload && modelMayChange(true))) {
        status_ = usdWatch_.resolve(doc_, reload);
        if (reload) clearLods();
        updateTitle();
    }
}

} // namespace sf
