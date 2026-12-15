// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help > Connect your AI: one screen for every way SculptForge works with an AI - the AI Brush's provider (free, your
// ChatGPT plan, your own key, a model on this computer), Generate 3D's services and your own AI tool (Connect an AI
// tool, PanelConnectAi.cpp) - with what is sent to whom. Also Sign in with ChatGPT's account box (ai/ChatGpt.h), shared
// with the AI Brush's "AI provider" section, and the one-time "You're using your ChatGPT plan" note. Only while AI
// features are on: the action is registered in registerAiActions().
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/I18n.h"
#include "app/Ui.h"
#include "ai/AiPolicy.h"
#include "ai/ChatGpt.h"
#include "ai/Consent.h"
#include "ai/HttpWorkers.h"
#include "ai/Providers.h"
#include "core/ManagedPolicy.h"

#include <IconsLucide.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>

namespace sf {

// A sign-in, sign-out or model list on a worker (ai/ChatGpt.h); one at a time.
struct ChatGptJob {
    enum class Kind { SignIn, SignOut, Models };
    Kind kind = Kind::SignIn;
    std::atomic<bool> done{false}, cancel{false};
    std::mutex mutex;
    std::string url;     // the sign-in page: opened by the UI thread
    bool opened = false; // (UI thread only)
    bool ok = false;     // set before done
    std::string error;
    std::vector<ai::chatgpt::Model> models;
};

namespace {

void hint(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

void warn(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.6f, 0.4f, 1));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

} // namespace

void App::startChatGptSignIn(bool anotherAccount) {
    std::string why;
    if (!ai::aiRequestAllowed(ai::chatgpt::kPresetId, ai::chatgpt::kResponsesUrl, why)) {
        chatGptError_ = why;
        return;
    }
    chatGptError_.clear();
    auto job = std::make_shared<ChatGptJob>();
    job->kind = ChatGptJob::Kind::SignIn;
    chatGptJob_ = job;
    ai::chatgpt::Pages pages;
    pages.done = tr("Signed in. You can close this tab and go back to SculptForge.");
    pages.declined = tr("Sign-in was not completed. You can close this tab and go back to SculptForge.");
    httpWorkers_.start([job, anotherAccount, pages] {
        std::string error;
        const bool ok = ai::chatgpt::signIn(
            anotherAccount,
            [&job](const std::string& url) {
                std::lock_guard lock(job->mutex);
                job->url = url;
                return !job->cancel;
            },
            [&job] { return job->cancel.load(); }, pages, error);
        std::vector<ai::chatgpt::Model> models;
        if (ok) {
            std::string ignored; // (signed in either way; "Refresh models" asks again)
            models = ai::chatgpt::listModels(ignored);
        }
        std::lock_guard lock(job->mutex);
        job->ok = ok;
        job->error = error;
        job->models = std::move(models);
        job->done = true;
    });
}

void App::startChatGptSignOut() {
    auto job = std::make_shared<ChatGptJob>();
    job->kind = ChatGptJob::Kind::SignOut;
    chatGptJob_ = job;
    chatGptError_.clear();
    chatGptModels_.clear();
    chatUsageLimit_ = false;
    httpWorkers_.start([job] {
        std::string error;
        const bool ok = ai::chatgpt::signOut(error);
        std::lock_guard lock(job->mutex);
        job->ok = ok;
        job->error = error;
        job->done = true;
    });
}

void App::startChatGptModels() {
    auto job = std::make_shared<ChatGptJob>();
    job->kind = ChatGptJob::Kind::Models;
    chatGptJob_ = job;
    chatGptError_.clear();
    httpWorkers_.start([job] {
        std::string error;
        std::vector<ai::chatgpt::Model> models = ai::chatgpt::listModels(error);
        std::lock_guard lock(job->mutex);
        job->ok = !models.empty();
        job->error = error;
        job->models = std::move(models);
        job->done = true;
    });
}

void App::pollChatGptJob() {
    if (!chatGptJob_) return;
    ChatGptJob& job = *chatGptJob_;
    if (!job.done) {
        if (job.kind == ChatGptJob::Kind::SignIn && !ai::aiEnabled()) { // AI features off: the port closes too
            job.cancel = true;
            chatGptJob_.reset();
            return;
        }
        std::lock_guard lock(job.mutex);
        if (!job.opened && !job.url.empty() && !job.cancel) {
            if (options_.uiTest.empty()) sf::dialogs::openUrl(job.url.c_str()); // (UI tests never start a browser)
            job.opened = true;
        }
        redrawIn(0.1); // (the browser has the focus: keep looking for the answer)
        return;
    }
    const std::shared_ptr<ChatGptJob> finished = std::move(chatGptJob_);
    chatGptJob_.reset();
    std::lock_guard lock(finished->mutex);
    if (finished->cancel) return;
    chatGptError_ = finished->error;
    if (finished->kind == ChatGptJob::Kind::SignOut) {
        status_ = finished->ok ? tr("Signed out of ChatGPT") : finished->error.c_str();
        return;
    }
    if (!finished->ok) return;
    chatGptModels_ = finished->models;
    const bool known = std::any_of(chatGptModels_.begin(), chatGptModels_.end(),
                                   [&](const ai::chatgpt::Model& m) { return m.slug == aiSettings_.model; });
    if (aiSettings_.provider == ai::AiSettings::Provider::ChatGpt && !known && !chatGptModels_.empty())
        aiSettings_.model = chatGptModels_.front().slug;
    if (finished->kind == ChatGptJob::Kind::SignIn) {
        status_ = tr("Signed in with ChatGPT");
        saveAiSettings(); // the choice of provider stays
        if (!aiSettings_.chatGptNoticeShown) openChatGptNotice_ = true;
    }
}

void App::drawChatGptAccount() {
    const ai::chatgpt::Account account = ai::chatgpt::account();
    const bool busy = chatGptJob_ != nullptr;
    if (busy && chatGptJob_->kind == ChatGptJob::Kind::SignIn) {
        ImGui::TextWrapped("%s", tr("Your browser opened: sign in with ChatGPT there, then come back here."));
        if (ImGui::Button(tr("Open the sign-in page again"), ImVec2(-1, 0))) {
            std::lock_guard lock(chatGptJob_->mutex);
            chatGptJob_->opened = false;
        }
        if (ImGui::Button(tr("Cancel sign-in"), ImVec2(-1, 0))) {
            chatGptJob_->cancel = true;
            chatGptJob_.reset(); // (the worker closes its port within a moment)
        }
    } else if (account.signedIn) {
        const std::string who = account.email.empty() ? std::string(tr("Signed in with ChatGPT"))
                                                      : std::string(tr("Signed in as")) + " " + account.email;
        ImGui::TextWrapped(ICON_LC_CIRCLE_CHECK " %s", who.c_str());
        std::string shown = aiSettings_.model;
        for (const ai::chatgpt::Model& m : chatGptModels_)
            if (m.slug == aiSettings_.model) shown = m.name;
        ImGui::SetNextItemWidth(-ImGui::CalcTextSize(tr("Model")).x - ImGui::GetStyle().ItemInnerSpacing.x);
        if (ImGui::BeginCombo((std::string(tr("Model")) + "##chatgpt").c_str(), shown.empty() ? tr("Automatic") : shown.c_str())) {
            // Asked once per opening: a list that fails says why below instead of being asked again every frame.
            if (ImGui::IsWindowAppearing() && chatGptModels_.empty() && !busy) startChatGptModels();
            if (chatGptModels_.empty() && chatGptJob_) ImGui::TextDisabled("%s", tr("Loading models..."));
            for (const ai::chatgpt::Model& m : chatGptModels_)
                if (ImGui::Selectable(m.name.c_str(), m.slug == aiSettings_.model)) {
                    aiSettings_.model = m.slug;
                    saveAiSettings();
                }
            ImGui::EndCombo();
        }
        if (!aiSettingsInBrushLab_) { // (the Brush Lab says it by its prompt box)
            ImGui::TextUnformatted(tr("Using ChatGPT plan"));
            ImGui::SameLine();
            if (ImGui::SmallButton((std::string(tr("Manage usage")) + " " ICON_LC_EXTERNAL_LINK "##chatgpt").c_str()))
                sf::dialogs::openUrl(ai::chatgpt::kUsageUrl);
        }
        if (!account.kept) hint(tr("No system keychain on this computer: you'll sign in again after SculptForge quits."));
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(busy && chatGptJob_->kind == ChatGptJob::Kind::SignOut ? tr("Signing out...") : tr("Sign out of ChatGPT"),
                          ImVec2(-1, 0)))
            startChatGptSignOut();
        if (ImGui::Button(tr("Use a different ChatGPT account"), ImVec2(-1, 0))) startChatGptSignIn(true);
        ImGui::EndDisabled();
    } else {
        ImGui::TextWrapped("%s", tr("Use your ChatGPT plan: AI Brush requests count against the usage in your plan, with no "
                                    "API key. OpenAI offers this to eligible Plus and Pro plans."));
        ImGui::BeginDisabled(busy);
        if (ui::AccentButton(tr("Continue with ChatGPT"), ImVec2(-1, 0))) startChatGptSignIn(false);
        if (account.remembered && ImGui::Button(tr("Use a different ChatGPT account"), ImVec2(-1, 0))) startChatGptSignIn(true);
        ImGui::EndDisabled();
        hint(tr("Signs in on OpenAI's own page in your browser. SculptForge never sees your password; the sign-in is kept "
                "in your system keychain."));
    }
    if (!chatGptError_.empty()) warn(chatGptError_.c_str());
}

void App::drawAiSetup() {
    pollChatGptJob(); // (a sign-in finishes whether or not a window is open)
    if (openChatGptNotice_) {
        ImGui::OpenPopup("###chatgpt.plan");
        openChatGptNotice_ = false;
    }
    const float s = uiScale_;
    ImGui::SetNextWindowSize(ImVec2(std::min(360.0f * s, ImGui::GetMainViewport()->WorkSize.x - 16.0f * s), 0));
    if (ImGui::BeginPopupModal((std::string(tr("You're using your ChatGPT plan")) + "###chatgpt.plan").c_str(), nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("%s", tr("Eligible usage in this app uses your ChatGPT plan. Manage usage in your ChatGPT settings."));
        bool close = ImGui::Button(tr("Got it"), ImVec2(-1, 0));
        if (ImGui::Button((std::string(tr("Manage usage")) + " " ICON_LC_EXTERNAL_LINK "##notice").c_str(), ImVec2(-1, 0))) {
            sf::dialogs::openUrl(ai::chatgpt::kUsageUrl);
            close = true;
        }
        if (close) {
            aiSettings_.chatGptNoticeShown = true;
            saveAiSettings();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (!showAiSetup_) return;
    if (!ai::aiEnabled() || !ai::aiAvailable()) {
        showAiSetup_ = false;
        return;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!beginPanel((std::string(tr("Connect your AI")) + "###ai_setup").c_str(), &showAiSetup_, 540.0f * s)) {
        ImGui::End();
        return;
    }
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        showAiSetup_ = false;
    // The radio buttons on the button colour: an empty one must not vanish into the window (Classic).
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::GetStyleColorVec4(ImGuiCol_Button));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
    ImGui::TextWrapped("%s", tr("SculptForge works with the AI you choose. Free needs no account."));

    ImGui::SeparatorText(tr("AI Brush: describe a brush, AI builds it"));
    const std::string current = ai::providerId(aiSettings_);
    bool picked = false; // a click on a provider: bring its settings into view (a small window scrolls)
    if (ImGui::BeginTable("##providers", ImGui::GetContentRegionAvail().x > 420.0f * s ? 2 : 1, ImGuiTableFlags_SizingStretchSame)) {
        for (const ai::ProviderPreset& p : ai::providerPresets()) {
            ImGui::TableNextColumn();
            const bool allowed = policy::aiProviderAllowed(p.id);
            ImGui::BeginDisabled(!allowed);
            if (ImGui::RadioButton((std::string(tr(p.label)) + "##ai_setup." + p.id).c_str(), current == p.id)) {
                if (current != p.id) pickAiProvider(p.id);
                picked = true;
            }
            ImGui::EndDisabled();
            if (!allowed && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", ui::ManagedByText().c_str());
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::PushID("ai_setup_fields");
    drawAiProviderFields();
    ImGui::PopID();
    if (picked) ImGui::SetScrollHereY(1.0f);

    const ai::SendTarget target = ai::brushTarget(aiSettings_);
    ImGui::Spacing();
    ImGui::TextUnformatted(tr("What is sent, and to whom"));
    if (target.local)
        hint(tr("Your brush description and settings stay on this computer."));
    else if (!target.host.empty())
        hint((std::string(tr("Your brush description and the current brush settings go to")) + " " + target.host + ". " +
              tr("Never your model or your files."))
                 .c_str());
    if (ImGui::Button(tr("Open AI Brush"), ImVec2(-1, 0))) {
        showBrushLab_ = true;
        showAiSetup_ = false;
    }

    ImGui::SeparatorText(tr("3D models from a picture or text"));
    hint(tr("Hugging Face (free), fal.ai, Meshy, Hyper3D Rodin, Tripo, your ComfyUI or offline. Each asks before it sends your "
            "picture or words."));
    if (ImGui::Button(tr("Open Generate 3D"), ImVec2(-1, 0))) {
        showImageTo3D_ = true;
        showAiSetup_ = false;
    }

    if (policy::mcpAllowed()) {
        ImGui::SeparatorText(tr("Your own AI tool works in SculptForge"));
        hint(tr("Claude Code, Claude Desktop, Codex CLI, Cursor and others, on their own sign-in or plan. What the tool sees "
                "goes to its own AI service."));
        if (ImGui::Button((std::string(ICON_LC_PLUG " ") + tr("Connect an AI tool...") + "##ai_setup.tool").c_str(), ImVec2(-1, 0))) {
            showConnectAi_ = true;
            connectFromSetup_ = true;
            showAiSetup_ = false;
        }
    }
    ImGui::PopStyleColor(2);
    ImGui::Separator();
    if (ImGui::Button(tr("User guide: connect your AI"))) guide_.open("brush-lab.md#connect-your-own-ai");
    ImGui::SameLine();
    if (ImGui::Button((std::string(tr("Close")) + "##ai_setup").c_str())) showAiSetup_ = false;
    ImGui::End();
}

} // namespace sf
