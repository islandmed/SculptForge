// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// "Write a script for me" (app/PanelScriptWizard.cpp): the request to the artist's own AI provider, the reply taken
// apart, the warnings about what a script reaches for, and saving it. The model's reply is untrusted text: nothing
// here runs it. The warnings are advice (a script is a program), never a sandbox or a promise that one is harmless.
#pragma once

#include "ai/BrushAssistant.h"
#include "ai/Consent.h"
#include "core/Commands.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace sf::ai::wizard {

inline constexpr size_t kMaxCode = 64 * 1024;

// The artist's own provider (never the Free tier): a server and a model, a key where the preset needs one, and a
// studio policy that allows it.
bool providerReady(const AiSettings& s);
// The first-use notice's target: the Brush Lab's host (one Allow covers both), saying what this sends.
SendTarget target(const AiSettings& s);

const std::set<std::string>& localCommands(); // the commands a local provider is told about
// Fixed text: the scripting API and the built-in commands. Takes no scene, no paths, no live command registry, so no
// plugin's or user's names can get into it. COMPACT (a model on this computer, often with a small context): names only.
std::string systemPrompt(bool compact);
// HISTORY is the requests typed in the wizard (with followUp's script) and the model's own replies, nothing else.
std::string requestBody(const AiSettings& s, const std::vector<ChatMessage>& history);

// What to send for a change: the typed words, and the script on show when it isn't the model's last reply (the artist
// edited it or went back to another one).
std::string followUp(const std::string& request, const std::string& shown, const std::string& replied);

// The next turn of the talk. HELD_WITH is the address it went to so far: for another URL, HISTORY and REPLIED start
// over, so only the words and the SHOWN script go there.
void addRequest(std::vector<ChatMessage>& history, std::string& replied, std::string& heldWith, const std::string& url,
                const std::string& words, const std::string& shown);

struct Reply {
    bool ok = false;
    std::string summary; // the model's words, control characters stripped
    std::string code;    // the first fenced block, invisible characters written out as escapes
    bool hadHidden = false;
    std::string raw; // for the history
    std::string error;
};
Reply parseReply(const AiSettings& s, long status, const std::string& body);
// The reply's text (no HTTP): the summary and the fenced block.
Reply splitReply(const std::string& text);
// Blocking (a worker thread). Refuses like the AI Brush: AI off, studio policy, first-use notice; follows no redirect;
// the key is in no error text.
Reply request(const AiSettings& s, const std::vector<ChatMessage>& history);

// The host (and port) of a provider address, as the window names it: never the name and password before "@".
std::string hostShown(const std::string& url);

// Control, bidi and invisible characters written out as \uXXXX (newline and tab stay; CR becomes newline).
// CHANGED is set when a hidden one was there.
std::string visible(const std::string& text, bool* changed = nullptr);

struct Warning {
    const char* format; // English, one %s at most (shown through tr())
    std::string subject;
    std::string text() const;
    bool operator==(const Warning& o) const { return text() == o.text(); }
};
// SCENE_ONLY says whether a command name touches the scene and nothing else; without one, every sf.run warns.
std::vector<Warning> warnings(const std::string& code, const std::function<bool(const std::string&, const Args&)>& sceneOnly);

// The two clicks of Run. What runs is the text that was on the button's first press, never a later edit; a script
// with a warning asks every time, one without only until the first such yes (ACKED).
struct RunGate {
    std::string pending; // the snapshot being asked about ("" = not asking)
    // True: run CODE now. False: ask (pending holds the snapshot).
    bool press(const std::string& code, bool warned, bool acked);
    // The second click. True: run `pending`. False: the text changed since, so it asks again about CODE.
    bool confirm(const std::string& code);
    void cancel() { pending.clear(); }
};

// A file name (no extension) that is only a name: no folders, no leading dot or underscore, no reserved names.
std::string cleanName(const std::string& name);
// Creates FOLDER/<cleanName>.py and nothing else: false (with ERROR) when it exists. PATH receives it.
bool save(const std::string& folder, const std::string& name, const std::string& code, std::string& path, std::string& error);

} // namespace sf::ai::wizard
