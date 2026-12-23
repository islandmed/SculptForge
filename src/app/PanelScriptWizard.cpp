// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// "Write a script for me" (File > Script; ai/ScriptWizard.h): the artist describes it, their own AI provider writes
// Python, the artist reads and edits it, then presses Run or Save. Nothing here runs a script on its own, and no
// command, macro or AI tool reaches this window: it is only ever clicked.
// Desktop only: phone, tablet and store builds may not run code written elsewhere, so they never show it.
#include "app/App.h"

#include "app/I18n.h"
#include "app/Python.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "ai/AiPolicy.h"
#include "ai/Providers.h"
#include "ai/ScriptWizard.h"
#include "link/AiLinkSession.h"

#include <IconsLucide.h>
#include <imgui.h>

#include <cstdio>
#include <cstring>
#include <thread>

#ifndef SF_STORE_BILLING
#define SF_STORE_BILLING 0
#endif

namespace sf {

namespace wiz = ai::wizard;

namespace {

#if defined(__ANDROID__) || defined(SF_IOS) || SF_STORE_BILLING
constexpr bool kBuilt = false;
#else
constexpr bool kBuilt = true;
#endif

constexpr size_t kBuffer = 4 * wiz::kMaxCode;

void dim(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

std::string warningText(const wiz::Warning& w) {
    char line[400];
    std::snprintf(line, sizeof line, tr(w.format), w.subject.c_str());
    return line;
}

} // namespace

struct ScriptWizardUi {
    struct Version {
        std::string code, summary;
        bool hadHidden = false;
    };
    bool open = false;
    Version previous;           // what a new reply or Start over replaced
    std::string replied, asked; // the model's last script; the words now being answered
    std::string heldWith;       // the address `history` went to
    // In the boxes' ImGui ids: text put there from outside must not be written over by a box that has the keyboard.
    int codeBox = 0, requestBox = 0;
    char request[4000] = {};
    std::vector<char> code = std::vector<char>(kBuffer, 0);
    char name[64] = "my script";
    std::string summary, error, saved;
    bool hadHidden = false;
    std::vector<ai::ChatMessage> history; // the requests typed here and the model's replies: nothing else is sent
    std::future<wiz::Reply> pending;
    wiz::RunGate gate;
    std::string checked; // the text `found` belongs to
    std::vector<wiz::Warning> found;
    bool checkedOnce = false;
};

bool App::scriptWizardBuilt() { return kBuilt; }

bool App::scriptWizardOffered() { return kBuilt && ai::aiEnabled() && python().allowed(); }

bool App::scriptWizardBusy() const { return wizard_ && wizard_->pending.valid(); }

void App::closeScriptWizard() {
    if (wizard_) wizard_->open = false;
}

void App::openScriptWizard() {
    if (!wizard_) wizard_ = std::make_shared<ScriptWizardUi>();
    wizard_->open = true;
}

// The Script palette's row.
void App::drawScriptWizardEntry() {
    if (!scriptWizardOffered()) return;
    if (wiz::providerReady(aiSettings_)) {
        if (ImGui::Button((std::string(ICON_LC_SPARKLES) + "  " + tr("Write a script for me...##wizard.open")).c_str(), ImVec2(-1, 0)))
            openScriptWizard();
        ui::HelpText("Write a script for me...", nullptr,
                     "Describe it in plain words; your AI provider writes a Python script that you read, then run.", "File > Script");
    } else {
        dim(tr("\"Write a script for me\" needs your own AI provider (a key, or a model on this computer)."));
        if (ImGui::Button(tr("Set up a provider##wizard"), ImVec2(-1, 0))) openPreferencesSection("preferences.ai"), revealAiProvider_ = ImGui::GetTime();
    }
}

void App::sendScriptRequest() {
    ScriptWizardUi& w = *wizard_;
    const std::string text = w.request;
    if (text.empty() || w.pending.valid() || !scriptWizardOffered() || !wiz::providerReady(aiSettings_)) return;
    if (!askToSend(wiz::target(aiSettings_), SendPanel::ScriptWizard, [this] { sendScriptRequest(); })) return;
    w.error.clear();
    w.saved.clear();
    w.asked = text;
    wiz::addRequest(w.history, w.replied, w.heldWith, ai::requestUrl(aiSettings_), text, w.code.data());
    auto promise = std::make_shared<std::promise<wiz::Reply>>();
    w.pending = promise->get_future();
    httpWorkers_.start([promise, settings = aiSettings_, history = w.history, stub = scriptStub_, wait = scriptStubSeconds_] {
        if (!stub.empty() && wait > 0) std::this_thread::sleep_for(std::chrono::duration<float>(wait)); // (UI tests)
        promise->set_value(stub.empty() ? wiz::request(settings, history) : wiz::splitReply(stub));
    });
}

// Every frame, window or not: a reply that waited for the window would keep the app busy for good.
void App::pollScriptWizard() {
    if (!wizard_ || !wizard_->pending.valid() || wizard_->pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    ScriptWizardUi& w = *wizard_;
    wiz::Reply r = w.pending.get();
    if (r.ok && r.code.size() >= kBuffer) r.ok = false, r.error = "The script is too long (over 64 KB).";
    if (!r.ok) {
        w.history.pop_back(); // only successful turns
        w.error = r.error;
        return;
    }
    w.history.push_back({ai::ChatMessage::Role::Assistant, r.raw, r.summary});
    if (w.code[0]) w.previous = {w.code.data(), w.summary, w.hadHidden};
    std::snprintf(w.code.data(), w.code.size(), "%s", r.code.c_str());
    w.replied = r.code;
    w.summary = r.summary;
    w.hadHidden = r.hadHidden;
    w.gate.cancel();
    ++w.codeBox;
    if (w.asked == w.request) w.request[0] = 0, ++w.requestBox; // (words typed since stay)
}

void App::drawScriptWizard() {
    if (!wizard_ || !wizard_->open || !scriptWizardOffered()) return;
    ScriptWizardUi& w = *wizard_;

    const float scale = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const CanvasRect canvas = wholeCanvasRect();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + canvas.x + 16 * scale, vp->Pos.y + canvas.y + 16 * scale), ImGuiCond_FirstUseEver);
    char title[96];
    std::snprintf(title, sizeof title, "%s###wizard", tr("Write a script for me"));
    if (!beginPanel(title, &w.open, 520 * scale)) {
        ImGui::End();
        return;
    }
    if (!wiz::providerReady(aiSettings_)) {
        dim(tr("\"Write a script for me\" needs your own AI provider (a key, or a model on this computer)."));
        if (ImGui::Button(tr("Set up a provider##wizard.window"), ImVec2(-1, 0))) openPreferencesSection("preferences.ai"), revealAiProvider_ = ImGui::GetTime();
        ImGui::End();
        return;
    }
    dim(tr("Say what you want in plain words. Your AI provider writes a Python script; you read it, then run it."));
    char sends[600];
    std::snprintf(sends, sizeof sends, tr("Sends to: %s (your words, SculptForge's script reference and, when you ask for a change, the script shown)"),
                  wiz::hostShown(aiSettings_.endpoint).c_str());
    dim(sends);

    const bool busy = w.pending.valid();
    ImGui::TextUnformatted(tr(w.code[0] ? "Ask for a change" : "What should it do?"));
    ImGui::PushID(w.requestBox);
    ImGui::InputTextMultiline("##wizard.request", w.request, sizeof w.request, ImVec2(-1, 3.5f * ImGui::GetTextLineHeight()));
    ImGui::PopID();
    ImGui::BeginDisabled(busy || !w.request[0]);
    if (ui::AccentButton(tr(busy ? "Writing...##wizard" : "Write##wizard"), ImVec2(-1, 0))) sendScriptRequest();
    ImGui::EndDisabled();
    if (busy && ImGui::Button(tr("Cancel##wizard"), ImVec2(-1, 0))) {
        w.pending = {}; // (the reply, when it comes, is dropped)
        w.history.pop_back();
    }
    drawSendNotice(SendPanel::ScriptWizard);
    if (!w.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.6f, 0.4f, 1));
        ImGui::TextWrapped("%s", tr(w.error.c_str()));
        ImGui::PopStyleColor();
    }

    if (!w.previous.code.empty() && ImGui::Button(tr("Back to the previous script##wizard"), ImVec2(-1, 0))) {
        // (the two change places, so this one is kept too)
        const ScriptWizardUi::Version now{w.code.data(), w.summary, w.hadHidden};
        std::snprintf(w.code.data(), w.code.size(), "%s", w.previous.code.c_str());
        w.summary = w.previous.summary;
        w.hadHidden = w.previous.hadHidden;
        w.previous = now;
        w.saved.clear();
        w.gate.cancel();
        ++w.codeBox;
    }

    if (w.code[0]) {
        ImGui::SeparatorText(tr("What the model says about it"));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(w.summary.c_str()); // (the model's words: never a format string)
        ImGui::PopTextWrapPos();
        ImGui::SeparatorText(tr("The script (you can edit it)"));
        ImGui::PushID(w.codeBox);
        ImGui::InputTextMultiline("##wizard.code", w.code.data(), w.code.size(), ImVec2(-1, 14 * ImGui::GetTextLineHeight()),
                                  ImGuiInputTextFlags_AllowTabInput);
        const bool edited = ImGui::IsItemDeactivatedAfterEdit();
        ImGui::PopID();
        if (edited) { // pasted invisible characters are written out
            const std::string shown = wiz::visible(w.code.data(), &w.hadHidden);
            std::snprintf(w.code.data(), w.code.size(), "%s", shown.c_str());
        }
        const std::string code = w.code.data();
        if (!w.checkedOnce || code != w.checked) {
            static const CommandRegistry builtin;
            const link::AiLinkPolicy policy;
            w.found = wiz::warnings(code, [&](const std::string& n, const Args& written) {
                const Command* c = commands_.find(n);
                return c && builtin.find(n) && policy.sceneOnly(*c, written); // (the app's own additions always warn)
            });
            w.checked = code;
            w.checkedOnce = true;
        }
        if (w.hadHidden) ImGui::TextColored(theme::danger, "%s", tr("Hidden characters were written out as \\u codes."));
        for (const wiz::Warning& warning : w.found) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::danger);
            ImGui::TextWrapped("%s %s", ICON_LC_TRIANGLE_ALERT, warningText(warning).c_str());
            ImGui::PopStyleColor();
        }
        ImGui::TextWrapped("%s", tr("This script can read and change files on this computer. Read it before you run it."));

        PythonScripting& py = python();
        const bool warned = !w.found.empty() || w.hadHidden;
        std::string run;
        if (!py.enabled()) {
            if (ImGui::Button(tr("Turn on Python in Preferences > Scripts##wizard"), ImVec2(-1, 0)))
                openPreferencesSection("preferences.scripts");
        } else if (w.gate.pending.empty()) {
            if (ui::AccentButton(tr("Run##wizard"), ImVec2(-1, 0)) && w.gate.press(code, warned, py.wizardAcked())) run = code;
        } else {
            ImGui::TextWrapped("%s", tr("This runs code on your computer."));
            for (const wiz::Warning& warning : w.found) {
                ImGui::Bullet();
                ImGui::TextWrapped("%s", warningText(warning).c_str()); // (BulletText doesn't wrap)
            }
            const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ui::AccentButton(tr("Yes, run it##wizard"), ImVec2(half, 0)) && w.gate.confirm(code)) {
                run = w.gate.pending;
                w.gate.cancel();
                if (!warned) py.ackWizard();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Don't run##wizard"), ImVec2(half, 0))) w.gate.cancel();
        }

        ImGui::Spacing();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
        ImGui::InputText("##wizard.name", w.name, sizeof w.name);
        ImGui::SameLine();
        if (ImGui::Button(tr("Save to Scripts##wizard"), ImVec2(-1, 0))) {
            std::string path, err;
            if (wiz::save(py.scriptsFolder(), w.name, code, path, err)) w.saved = wiz::cleanName(w.name) + ".py", w.error.clear();
            else w.saved.clear(), w.error = err;
        }
        if (!w.saved.empty()) ImGui::TextDisabled(tr("Saved as %s, listed under File > Script"), w.saved.c_str());
        if (ImGui::Button(tr("Start over##wizard"), ImVec2(-1, 0))) {
            auto fresh = std::make_shared<ScriptWizardUi>(); // (a request still on its way is dropped)
            fresh->open = w.open;
            fresh->previous = {code, w.summary, w.hadHidden};
            fresh->codeBox = w.codeBox + 1, fresh->requestBox = w.requestBox + 1;
            wizard_ = fresh;
            ImGui::End();
            return;
        }
        if (!run.empty()) {
            ImGui::End();
            runPythonText(run);
            return;
        }
    }
    ImGui::End();
}

} // namespace sf
