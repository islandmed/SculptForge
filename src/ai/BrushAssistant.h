// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bring-your-own-AI brush designer: turns an artist's description ("sharp
// wrinkles that fade out", "make it grittier") into a BrushRecipe. Free out of
// the box (a hosted open model, no account or key), or bring your own:
// Anthropic's API or any OpenAI-compatible endpoint (OpenAI, Ollama, LM
// Studio, OpenRouter, ...). The model only ever returns recipe data.
#pragma once

#include "core/BrushRecipe.h"

#include <string>
#include <vector>

namespace sf::ai {

struct AiSettings {
    // Preferences > AI > Enable AI features (ai/AiPolicy.h: SF_AI=off wins over it).
    bool enabled = true;
    // Preferences > AI > Let AI tools control this window (live mode, link/AiLink.h): off unless the user turns it on.
    bool liveControl = false;
    // Free: Pollinations' anonymous OpenAI-compatible endpoint (open models, no
    // key), falling back to a local Ollama if it is running.
    enum class Provider { Free, Anthropic, OpenAICompatible, ChatGpt }; // ChatGpt: your plan, signed in (ai/ChatGpt.h)
    Provider provider = Provider::Free;
    std::string preset;   // the provider preset (ai/Providers.h: "ollama", "litellm", ...); "" = from provider/endpoint
    std::string endpoint;
    std::string model;
    // Keys (apiKey, hfToken, falKey, meshyKey, hyper3dKey, tripoKey) are kept in the OS keychain (ai/Secrets.h), never in ai.json: these
    // fields hold one typed in this session, or read from an older ai.json (moved to the keychain at start-up).
    std::string apiKey; // Free: unused; empty = the keychain, then ANTHROPIC_API_KEY / OPENAI_API_KEY / the preset's
    std::string effort = "low";
    bool chatGptNoticeShown = false; // the one-time "You're using your ChatGPT plan" note
    // Image to 3D. service: "huggingface" (free Spaces), "fal", "meshy", "hyper3d" (Rodin direct), "tripo",
    // "comfyui" (your ComfyUI server), "command" (generatorCommand with
    // {input}/{output}) or "inflate" (offline).
    bool cutImageBackground = true; // this run only (not saved): a picture with a plain backdrop is cut out before sending (Image::withoutPlainBackground)
    std::string generatorService = "huggingface";
    std::string hfToken;  // empty = HF_TOKEN from the environment (optional; raises the free quota)
    std::string hfModel = "hunyuan3d-2.1"; // the default (hfPresets()[0]): free, no token
    bool hfModelChosen = false;   // the user picked hfModel; otherwise loading resets it to the current default
    bool hunyuanNoticeShown = false; // the one-time Hunyuan3D licence notice
    std::vector<std::string> sendAllowed; // services the artist allowed in the first-use notice (ai/Consent.h)
    std::string generatorCommand;
    std::string falKey;   // empty = FAL_KEY from the environment
    std::string falModel = "fal-ai/trellis-2";
    std::string falEndpoint = "https://queue.fal.run";
    std::string meshyKey; // empty = MESHY_API_KEY from the environment
    std::string meshyModel = "latest";
    std::string meshyEndpoint = "https://api.meshy.ai";
    std::string hyper3dKey;  // Hyper3D Rodin direct (ai/Hyper3D.h): the keychain only - no environment variable
    std::string hyper3dTier = "Gen-2.5-Low";
    std::string tripoKey;     // Tripo direct (ai/Tripo.h): the keychain only - no environment variable
    std::string tripoModel = "v3.1-20260211";
    std::string comfyUrl = "http://127.0.0.1:8188";
    int comfyMaxImageSide = 1024; // the picture sent to a ComfyUI workflow keeps its proportions, up to this many px (1024-2048)
    std::string comfyImageWorkflow; // API-format workflow files; empty = the bundled default
    std::string comfyTextWorkflow;
    std::string resolvedFalKey() const;
    std::string resolvedHfToken() const;
    std::string resolvedMeshyKey() const;
    std::string resolvedHyper3dKey() const; // typed in this session, else the keychain; never the environment
    std::string resolvedTripoKey() const;     // as resolvedHyper3dKey

    static AiSettings defaults(Provider provider);
    static Provider providerFromName(const std::string& name); // "free", "anthropic", "openai-compatible", "chatgpt"
    static const char* providerName(Provider provider);
    std::string resolvedKey() const;

    Json toJson() const;
    static AiSettings fromJson(const Json& j);
    // Stored in the user's config directory with owner-only permissions, without the keys.
    bool save(const std::string& path, std::string& error) const;
    static AiSettings load(const std::string& path);
};

struct ChatMessage {
    enum class Role { User, Assistant } role;
    std::string text;    // exactly what is sent to the model (history is append-only)
    std::string display; // what the chat panel shows
};

struct BrushSuggestion {
    bool ok = false;
    bool usageLimit = false; // a ChatGPT plan's limit is reached: offer "Manage usage"
    std::string reply; // short artist-facing explanation
    BrushRecipe recipe;
    std::string error;
};

// Where the app keeps ai.json (same location as SDL_GetPrefPath("SculptForge", "SculptForge")).
std::string defaultAiSettingsPath();

std::string brushSystemPrompt();
// The user turn to send: the artist's words plus the brush currently being edited.
ChatMessage composeUserMessage(const std::string& request, const BrushRecipe* current);
// The name a reply's brush is stored under so it never replaces one the artist has (Document::addBrush replaces by name: a refine
// that comes back with the refined brush's own name, or a new brush named like an existing one, used to overwrite it). A name that is
// free stays; a refined brush's own name becomes "<name> (refined)" (refining that copy again keeps updating the copy); any other
// taken name gets " (2)", " (3)"...
std::string nameForReply(const std::vector<BrushRecipe>& brushes, const std::string& name, const std::string& refinedFrom);

// Request pieces (exposed for tests).
std::string requestUrl(const AiSettings& s);
std::vector<std::string> requestHeaders(const AiSettings& s);
std::string buildRequestBody(const AiSettings& s, const std::vector<ChatMessage>& history);
// `rawAssistantJson` receives the model's JSON text, to append to the history.
BrushSuggestion parseResponse(const AiSettings& s, long httpStatus, const std::string& body,
                              std::string* rawAssistantJson = nullptr);

// Local model servers (blocking). `chatEndpoint` is an OpenAI-compatible
// .../v1/chat/completions URL; the model list comes from .../v1/models.
std::string modelsUrl(const std::string& chatEndpoint);
std::vector<std::string> listModels(const AiSettings& s, std::string& error);
// The smallest model a local Ollama has installed, or empty if none is running.
std::string smallestOllamaModel(std::string& error);

// The studio policy's gate for one AI request (core/ManagedPolicy.h): the provider, the address and, when the policy
// requires it, the studio sign-in. False with ERROR set (and nothing sent) when it may not go.
bool aiRequestAllowed(const std::string& providerId, const std::string& url, std::string& error);

// Blocking (run on a worker thread): sends the conversation, whose last
// message must be the user's, and returns a recipe.
BrushSuggestion requestBrush(const AiSettings& s, const std::vector<ChatMessage>& history,
                             std::string* rawAssistantJson);

} // namespace sf::ai
