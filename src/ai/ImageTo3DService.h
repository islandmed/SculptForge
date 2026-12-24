// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Real image-to-3D reconstruction through hosted models, with your own key:
//  - fal.ai: one key for TRELLIS.2 (Microsoft), Hunyuan3D 3.1 (Tencent),
//    Meshy 7.5, Meshy 6, Hyper3D Rodin 2.5 and other models, billed per generation
//  - Hugging Face Spaces: free public demos of TRELLIS.2, Hunyuan3D 2 / 2.1 and
//    Stable Fast 3D on shared GPUs (daily quota; a free HF token raises it)
//  - Meshy: direct API
// plus the local options (your own generator command, or offline silhouette
// inflation, which is only a rough blockout).
//
// The image is prepared first (subject cropped from a transparent background
// and centred, scaled to <= 1024 px) and sent inline as a data URI; the
// resulting GLB is downloaded for import. Nothing is uploaded unless a hosted
// service is selected.
#pragma once

#include "ai/BrushAssistant.h"
#include "core/AiProvenance.h"
#include "ai/Generator3D.h"
#include "core/Json.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace sf::ai {

struct GenerationProgress {
    std::atomic<bool> cancel{false};
    std::atomic<int> percent{-1}; // -1 = unknown
    int candidate = 0;            // which of one generation's candidates this is (0 = A); set before it starts

    void setStatus(std::string text) {
        std::lock_guard lock(mutex_);
        status_ = std::move(text);
    }
    std::string status() const {
        std::lock_guard lock(mutex_);
        return status_;
    }

private:
    mutable std::mutex mutex_;
    std::string status_;
};

struct ServiceModel {
    const char* id;
    const char* label;
};
// Curated fal.ai image-to-3D models (any other fal model id also works).
const std::vector<ServiceModel>& falModels();

// The models worth starting with, in the order Generate 3D's "Recommended" list shows them: what each costs per
// generation (list prices, they change: see kPricesChecked), a line on its quality, and where to get a key. Choosing one
// sets the service and its model. Free ones show the Space's health (ai/SpaceHealth.h). No affiliate or referral tags:
// the key links are the providers' own pages.
struct RecommendedModel {
    const char* service; // generatorService
    const char* model;   // the service's model id ("" = nothing to set)
    const char* label;
    const char* price;   // "$0.20", "about $0.30", "Free"
    const char* note;    // one line on what it is good at
    const char* keyUrl;  // where to make a key ("" = none needed)
    bool text;           // also text to 3D
};
const std::vector<RecommendedModel>& recommendedModels();
// The list price of one generation with these settings ("$0.25-0.35", "~$0.20"), from the Recommended list; "" for a free
// or local service, or a model the list doesn't price.
std::string generationPrice(const AiSettings& settings, bool text);
// When those prices were read from the providers' public pricing pages (Tripo: 20 credits an image, 10 a text, at about
// $0.01 a credit; Stability: 4 credits; fal: the model pages). The panel shows it: "List prices as of 2026-11-13".
inline constexpr const char* kPricesChecked = "2026-11-13";

// Free models on Hugging Face Spaces (shared GPUs; a free HF token raises the daily quota).
// An input a step must fill, found by its label (else its component type) wherever the Space puts it (GradioSlot).
struct HfSlot {
    const char* label;
    const char* type;
    const char* arg; // as in HfStep::args
    bool optional = false;
};
struct HfStep {
    const char* api;
    std::vector<std::string> args; // "$IMG" = the uploaded image, "$OUT<n>" = first output of step n, else JSON
    std::vector<HfSlot> slots = {}; // filled first; `args` then take the remaining inputs in order, the rest = the Space's defaults
};
struct HfPreset {
    const char* id;
    const char* label;
    const char* space; // https://<space>.hf.space
    std::vector<HfStep> steps;
};
const std::vector<HfPreset>& hfPresets();
// A Hunyuan3D model (Hugging Face preset or fal.ai id): its licence's territory note is shown where it's chosen.
bool hunyuanModel(std::string_view id);
extern const char* kHunyuanLicenceNote;
// TRELLIS.2's Space needs a Hugging Face token; without one it stops with this message (no other model runs).
extern const char* kTrellisNoTokenNote;
// The preset that runs for these settings (image presets, or text presets when `text`). An unknown id gets the
// first preset; TRELLIS.2 never falls back to another model: without a token runHuggingFace stops with kTrellisNoTokenNote.
const HfPreset& resolveHfPreset(const AiSettings& settings, bool text, std::string* note = nullptr);
// Free text-to-3D models ("$PROMPT" in step args is the description).
const std::vector<HfPreset>& hfTextPresets();

// The provenance tag (core/AiProvenance.h) a model generated with these settings gets: the public provider's name
// ("Hugging Face", "fal.ai", "Meshy", "Hyper3D", "Tripo", "ComfyUI", "Your generator command"), the model when it is one
// of the built-in ids (a typed id may name the user's own deployment: no model then), today's date, this SculptForge
// version, role kGenerated. Never a host, URL, path, workflow or key name: the tag ends up in files people share. Empty
// for the offline blockout (not AI).
AiProvenance generateProvenance(const AiSettings& settings, bool text);

// Blocking; run on a worker thread. Writes `<outputStem>.glb` (or .obj) and
// returns its path in `outputPath`.
GeneratorResult generate3D(const AiSettings& settings, const std::string& imagePath, const std::string& outputStem,
                           GenerationProgress* progress = nullptr);

// Text to 3D: same services (Hugging Face, fal.ai, Meshy); untextured shapes for sculpting.
GeneratorResult generate3DFromText(const AiSettings& settings, const std::string& prompt, const std::string& outputStem,
                                   GenerationProgress* progress = nullptr);

// Tests: answers generate3D / generate3DFromText in place of every service, after the same checks (the AI switch, the
// studio policy), so a UI test never reaches the network. `candidate` is the progress's (0 = A; 0 without one): the
// candidates run on parallel threads, so their order of arrival is not theirs. {} = the services again.
using GeneratorStub = std::function<GeneratorResult(int candidate, const std::string& outputStem)>;
void setGeneratorStubForTests(GeneratorStub stub);

// Hyper3D Rodin on fal.ai: image or text to 3D on one endpoint.
bool rodinModel(std::string_view id);
// The fal.ai model text to 3D runs: the chosen one when it takes text (Rodin), else Hunyuan3D 3.1 Rapid.
std::string falTextModel(const std::string& falModel);

// Pieces exposed for tests.
std::string meshyTextBody(const std::string& model, const std::string& prompt);
std::string falTextBody(const std::string& prompt, const std::string& model = {});
// The image as sent to services: a plain backdrop (flat, a vignette, a rounded plate) cut out first unless CUTPLAINBACKGROUND is
// off, then the subject framed on a square, <= 1024 px, PNG. `keepAspect` (the local ComfyUI workflow) frames it on the
// picture's own proportions instead of a square (padded, never cropped or stretched), up to `maxSide` px (1024-2048).
bool prepareImagePng(const std::string& imagePath, std::string& png, std::string& error, bool cutPlainBackground = true,
                     bool keepAspect = false, int maxSide = 1024);
bool prepareImageDataUri(const std::string& imagePath, std::string& dataUri, std::string& error, bool cutPlainBackground = true);
std::string falSubmitBody(const std::string& model, const std::string& dataUri);
std::string meshySubmitBody(const std::string& model, const std::string& dataUri);
// Finds the model file URL in a service result; `extension` gets ".glb" or ".obj".
std::string findModelUrl(const Json& result, std::string* extension);
std::string base64Encode(const uint8_t* data, size_t size);

} // namespace sf::ai
