// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ImageTo3DService.h"
#include "core/ManagedPolicy.h"
#include "ai/AiPolicy.h"

#include "ai/ComfyUI.h"
#include "ai/Consent.h"
#include "ai/GradioClient.h"
#include "ai/Hyper3D.h"
#include "ai/SpaceHealth.h"
#include "ai/Stability.h"
#include "ai/Tripo.h"
#include "ai/Http.h"
#include "core/Image.h"
#include "core/ImageTo3D.h"
#include "core/Pack.h"
#include "io/GltfIO.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

namespace sf::ai {

namespace {

constexpr int kPollSeconds = 3;
constexpr int kMaxMinutes = 20;

std::string apiError(const HttpResponse& r) {
    Json j;
    std::string err;
    std::string detail;
    if (Json::parse(r.body, j, err)) {
        if (j["detail"].isString()) detail = j["detail"].asString();
        else if (j["detail"].isArray() && j["detail"][0]["msg"].isString()) detail = j["detail"][0]["msg"].asString();
        else if (j["message"].isString()) detail = j["message"].asString();
        else if (j["error"].isString()) detail = j["error"].asString();
        else if (j["error"]["message"].isString()) detail = j["error"]["message"].asString();
    }
    if (detail.empty()) detail = r.body.substr(0, 300);
    switch (r.status) {
    case 401:
    case 403: return "The API key was rejected (" + detail + ")";
    case 402: return "Out of credits on this account (" + detail + ")";
    case 404: return "Model or endpoint not found - check the model id (" + detail + ")";
    case 429: return "Rate limited - wait a moment and try again (" + detail + ")";
    default: return "HTTP " + std::to_string(r.status) + ": " + detail;
    }
}

// Sleeps for `seconds`, returning false early if cancelled.
bool wait(GenerationProgress* p, int seconds) {
    for (int i = 0; i < seconds * 10; ++i) {
        if (p && p->cancel) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return !(p && p->cancel);
}

void status(GenerationProgress* p, const std::string& text, int percent = -1) {
    if (!p) return;
    p->setStatus(text);
    p->percent = percent;
}

bool download(const std::string& url, const std::string& outputStem, const std::string& extension,
              GeneratorResult& result, GenerationProgress* p) {
    status(p, "Downloading model...");
    HttpResponse r = httpRequest("GET", url, {}, {}, 300);
    if (!r.error.empty() || r.status < 200 || r.status >= 300 || r.body.empty()) {
        result.error = "Download failed: " + (r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error);
        return false;
    }
    const std::string path = outputStem + extension;
    std::ofstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    if (!f || !f.write(r.body.data(), std::streamsize(r.body.size()))) {
        result.error = "Cannot write " + path;
        return false;
    }
    result.ok = true;
    result.outputPath = path;
    return true;
}

GeneratorResult runFalRequest(const AiSettings& s, const std::string& model, const std::string& body,
                              const std::string& outputStem, GenerationProgress* p);

GeneratorResult runFal(const AiSettings& s, const std::string& imagePath, const std::string& outputStem,
                       GenerationProgress* p) {
    GeneratorResult result;
    if (s.resolvedFalKey().empty()) {
        result.error = "Add your fal.ai API key: paste it into Generate 3D > API key (get one at fal.ai/dashboard/keys), or set FAL_KEY";
        return result;
    }
    std::string uri;
    if (!prepareImageDataUri(imagePath, uri, result.error, s.cutImageBackground)) return result;
    return runFalRequest(s, s.falModel, falSubmitBody(s.falModel, uri), outputStem, p);
}

GeneratorResult runFalRequest(const AiSettings& s, const std::string& model, const std::string& body,
                              const std::string& outputStem, GenerationProgress* p) {
    GeneratorResult result;
    const std::string key = s.resolvedFalKey();
    if (key.empty()) {
        result.error = "Add your fal.ai API key: paste it into Generate 3D > API key (get one at fal.ai/dashboard/keys), or set FAL_KEY";
        return result;
    }
    const std::vector<std::string> headers = {"Authorization: Key " + key, "Content-Type: application/json"};
    std::string endpoint = s.falEndpoint;
    while (!endpoint.empty() && endpoint.back() == '/') endpoint.pop_back();

    status(p, "Sending to " + model + "...");
    HttpResponse r = httpPostJson(endpoint + "/" + model, headers, body, 120);
    if (!r.error.empty()) {
        result.error = "Could not reach fal.ai: " + r.error;
        return result;
    }
    if (r.status < 200 || r.status >= 300) {
        result.error = apiError(r);
        return result;
    }
    Json submitted;
    std::string err;
    if (!Json::parse(r.body, submitted, err) || !submitted["request_id"].isString()) {
        result.error = "Unexpected reply from fal.ai: " + r.body.substr(0, 200);
        return result;
    }
    // Status/result URLs use only the owner/app part of the model id; prefer the ones returned.
    const std::string requestId = submitted["request_id"].asString();
    const std::string app = model.substr(0, model.find('/', model.find('/') + 1));
    const std::string statusUrl = submitted["status_url"].isString() ? submitted["status_url"].asString()
                                                                       : endpoint + "/" + app + "/requests/" + requestId + "/status";
    const std::string resultUrl = submitted["response_url"].isString() ? submitted["response_url"].asString()
                                                                         : endpoint + "/" + app + "/requests/" + requestId;

    const auto start = std::chrono::steady_clock::now();
    while (true) {
        if (!wait(p, kPollSeconds)) {
            result.error = "Cancelled";
            return result;
        }
        if (std::chrono::steady_clock::now() - start > std::chrono::minutes(kMaxMinutes)) {
            result.error = "Timed out waiting for fal.ai";
            return result;
        }
        HttpResponse st = httpRequest("GET", statusUrl, headers, {}, 60);
        if (!st.error.empty()) continue; // transient network trouble: keep polling
        if (st.status < 200 || st.status >= 300) {
            result.error = apiError(st);
            return result;
        }
        Json js;
        if (!Json::parse(st.body, js, err)) continue;
        const std::string state = js["status"].asString();
        const int secs = int(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count());
        if (state == "IN_QUEUE")
            status(p, "Waiting in queue" + (js["queue_position"].isNumber()
                                                  ? " (position " + std::to_string(int(js["queue_position"].asNumber())) + ")"
                                                  : std::string()) + "... " + std::to_string(secs) + "s");
        else if (state == "IN_PROGRESS") status(p, "Reconstructing 3D model... " + std::to_string(secs) + "s");
        else if (state == "COMPLETED") break;
    }

    HttpResponse res = httpRequest("GET", resultUrl, headers, {}, 120);
    if (!res.error.empty() || res.status < 200 || res.status >= 300) {
        result.error = res.error.empty() ? apiError(res) : "Could not fetch the result: " + res.error;
        return result;
    }
    Json out;
    if (!Json::parse(res.body, out, err)) {
        result.error = "Unreadable result from fal.ai";
        return result;
    }
    std::string extension;
    const std::string url = findModelUrl(out, &extension);
    if (url.empty()) {
        result.error = "The result contained no model file: " + res.body.substr(0, 200);
        return result;
    }
    download(url, outputStem, extension, result, p);
    return result;
}

GeneratorResult runMeshyRequest(const AiSettings& s, const std::string& taskPath, const std::string& body,
                                const std::string& outputStem, GenerationProgress* p);

GeneratorResult runMeshy(const AiSettings& s, const std::string& imagePath, const std::string& outputStem,
                         GenerationProgress* p) {
    GeneratorResult result;
    if (s.resolvedMeshyKey().empty()) {
        result.error = "Add your Meshy API key: paste it into Generate 3D > API key (get one at meshy.ai > API), or set MESHY_API_KEY";
        return result;
    }
    std::string uri;
    if (!prepareImageDataUri(imagePath, uri, result.error, s.cutImageBackground)) return result;
    return runMeshyRequest(s, "/openapi/v1/image-to-3d", meshySubmitBody(s.meshyModel, uri), outputStem, p);
}

GeneratorResult runMeshyRequest(const AiSettings& s, const std::string& taskPath, const std::string& body,
                                const std::string& outputStem, GenerationProgress* p) {
    GeneratorResult result;
    const std::string key = s.resolvedMeshyKey();
    if (key.empty()) {
        result.error = "Add your Meshy API key: paste it into Generate 3D > API key (get one at meshy.ai > API), or set MESHY_API_KEY";
        return result;
    }
    const std::vector<std::string> headers = {"Authorization: Bearer " + key, "Content-Type: application/json"};
    std::string endpoint = s.meshyEndpoint;
    while (!endpoint.empty() && endpoint.back() == '/') endpoint.pop_back();
    const std::string tasks = endpoint + taskPath;

    status(p, "Sending to Meshy...");
    HttpResponse r = httpPostJson(tasks, headers, body, 120);
    if (!r.error.empty()) {
        result.error = "Could not reach Meshy: " + r.error;
        return result;
    }
    if (r.status < 200 || r.status >= 300) {
        result.error = apiError(r);
        return result;
    }
    Json submitted;
    std::string err;
    if (!Json::parse(r.body, submitted, err) || !submitted["result"].isString()) {
        result.error = "Unexpected reply from Meshy: " + r.body.substr(0, 200);
        return result;
    }
    const std::string taskUrl = tasks + "/" + submitted["result"].asString();
    const auto start = std::chrono::steady_clock::now();
    while (true) {
        if (!wait(p, kPollSeconds)) {
            result.error = "Cancelled (the Meshy task keeps running on their side)";
            return result;
        }
        if (std::chrono::steady_clock::now() - start > std::chrono::minutes(kMaxMinutes)) {
            result.error = "Timed out waiting for Meshy";
            return result;
        }
        HttpResponse st = httpRequest("GET", taskUrl, headers, {}, 60);
        if (!st.error.empty()) continue;
        if (st.status < 200 || st.status >= 300) {
            result.error = apiError(st);
            return result;
        }
        Json task;
        if (!Json::parse(st.body, task, err)) continue;
        const std::string state = task["status"].asString();
        const int pct = int(task["progress"].asNumber(-1));
        if (state == "SUCCEEDED") {
            std::string extension;
            const std::string url = findModelUrl(task["model_urls"], &extension);
            if (url.empty()) {
                result.error = "Meshy finished but returned no GLB";
                return result;
            }
            download(url, outputStem, extension, result, p);
            return result;
        }
        if (state == "FAILED" || state == "CANCELED") {
            const std::string msg = task["task_error"]["message"].asString();
            result.error = "Meshy " + state + (msg.empty() ? std::string() : ": " + msg);
            return result;
        }
        status(p, state == "PENDING" ? "Waiting in queue..." : "Reconstructing 3D model... " + std::to_string(std::max(pct, 0)) + "%",
               pct);
    }
}

// `imagePath` or `prompt` (text to 3D) - exactly one is used.
GeneratorResult runHuggingFace(const AiSettings& s, const std::string& imagePath, const std::string& prompt,
                               const std::string& outputStem, GenerationProgress* p, const HfPreset* chosen = nullptr) {
    GeneratorResult result;
    const bool text = !prompt.empty();
    const HfPreset* preset = chosen;
    if (!preset) {
        preset = &resolveHfPreset(s, text, &result.note);
        if (!result.note.empty()) status(p, result.note);
    }
    if (!text && std::string_view(preset->id) == "trellis-2" && s.resolvedHfToken().empty()) {
        result.error = kTrellisNoTokenNote; // stops here: nothing is sent, no other model runs
        return result;
    }
    status(p, "Connecting to " + std::string(preset->label) + "...");
    GradioClient client;
    if (!client.connect(preset->space, s.resolvedHfToken(), result.error)) return result;
    Json image;
    if (!text) {
        std::string png;
        if (!prepareImagePng(imagePath, png, result.error, s.cutImageBackground)) return result;
        if (!client.upload(png, "input.png", image, result.error)) return result;
    }

    std::vector<Json> firstOutputs;
    for (const auto& step : preset->steps) {
        if (p && p->cancel) {
            result.error = "Cancelled";
            return result;
        }
        auto resolve = [&](const std::string& a) {
            if (a == "$IMG") return image;
            if (a == "$PROMPT") return Json(prompt);
            if (a.rfind("$OUT", 0) == 0) {
                const size_t n = size_t(std::stoi(a.substr(4)));
                return n < firstOutputs.size() ? firstOutputs[n] : Json();
            }
            Json v;
            std::string err;
            Json::parse(a, v, err);
            return v;
        };
        std::vector<Json> args;
        for (const auto& a : step.args) args.push_back(resolve(a));
        std::vector<GradioSlot> slots;
        for (const auto& sl : step.slots) slots.push_back({sl.label, sl.type, resolve(sl.arg), sl.optional});
        std::vector<Json> outputs;
        if (!client.call(step.api, args, outputs, result.error, [&](const std::string& text) { status(p, text); }, slots,
                         [p] { return p && p->cancel.load(); })) {
            std::fprintf(stderr, "Generate 3D: %s (%s) '%s' failed: %s\n", preset->label, preset->space, step.api, result.error.c_str());
            result.error = std::string(preset->label) + ": " + result.error;
            return result;
        }
        Json first = outputs.empty() ? Json() : outputs[0];
        if (first.isObject() && first["value"].isObject()) first = first["value"]; // unwrap component updates
        firstOutputs.push_back(first);
    }
    const std::string url = client.lastModelUrl();
    if (url.empty()) {
        result.error = std::string(preset->label) + " finished without a model: try again or another provider";
        std::fprintf(stderr, "Generate 3D: %s (%s) finished OK but returned no model file (%zu outputs)\n", preset->label, preset->space,
                firstOutputs.size());
        return result;
    }
    status(p, "Downloading model...");
    std::string bytes;
    if (!client.download(url, bytes, result.error)) return result;
    std::string lower = url.substr(0, url.find('?'));
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    const std::string ext = lower.ends_with(".obj") ? ".obj" : lower.ends_with(".ply") ? ".ply" : ".glb";
    const std::string path = outputStem + ext;
    std::ofstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    if (!f || !f.write(bytes.data(), std::streamsize(bytes.size()))) {
        result.error = "Cannot write " + path;
        return result;
    }
    result.ok = true;
    result.outputPath = path;
    return result;
}

// The free Hunyuan3D Spaces take turns: when the chosen one is down or not answering, the next answers instead (a quota,
// a missing token or a Cancel doesn't move on: the others would say the same). Said in the result's note.
GeneratorResult runHuggingFaceWithFallback(const AiSettings& s, const std::string& imagePath, const std::string& prompt,
                                           const std::string& outputStem, GenerationProgress* p) {
    std::string note;
    const HfPreset& first = resolveHfPreset(s, !prompt.empty(), &note);
    GeneratorResult r = runHuggingFace(s, imagePath, prompt, outputStem, p, &first);
    r.note = note;
    // TRELLIS.2 never hands over to another model (the Hunyuan3D licence excludes the EU, UK and South Korea, where artists pick TRELLIS.2): when it can't run, its own error says so.
    if (r.ok || !hunyuanModel(first.id) || !gradioSpaceUnavailable(r.error)) return r;
    const auto& presets = prompt.empty() ? hfPresets() : hfTextPresets();
    for (const HfPreset& next : presets) {
        if (&next == &first || !hunyuanModel(next.id) || (p && p->cancel)) continue;
        status(p, std::string(first.label) + " isn't answering: trying " + next.label + "...");
        GeneratorResult again = runHuggingFace(s, imagePath, prompt, outputStem, p, &next);
        if (again.ok) {
            again.note = (note.empty() ? "" : note + " ") + std::string(first.label) + " wasn't answering; " + next.label + " ran instead.";
            return again;
        }
        if (!gradioSpaceUnavailable(again.error)) return again;
        r.error += "; " + again.error;
    }
    return r;
}

GeneratorResult runInflate(const std::string& imagePath, const std::string& outputStem, GenerationProgress* p) {
    GeneratorResult result;
    status(p, "Inflating silhouette...");
    Image img;
    if (!Image::load(imagePath, img, result.error)) return result;
    InflateOptions o;
    o.subdivisions = 2;
    Mesh m = inflateSilhouette(img, o, &result.error);
    if (m.triangleCount() == 0) return result;
    const std::string path = outputStem + ".glb";
    if (!saveGlb(path, m, "Inflated", result.error)) return result;
    result.ok = true;
    result.outputPath = path;
    return result;
}

} // namespace

const std::vector<ServiceModel>& falModels() {
    static const std::vector<ServiceModel> models = {
        {"fal-ai/trellis-2", "TRELLIS.2 (Microsoft) - detailed, open model"},
        {"fal-ai/hunyuan-3d/v3.1/pro/image-to-3d", "Hunyuan3D 3.1 Pro (Tencent)"},
        {"fal-ai/hunyuan-3d/v3.1/rapid/image-to-3d", "Hunyuan3D 3.1 Rapid (Tencent) - fast"},
        {"meshy/v7.5/image-to-3d", "Meshy 7.5"}, // (fal lists the newer Meshy models without the "fal-ai/" owner)
        {"fal-ai/meshy/v6/image-to-3d", "Meshy 6"},
        {"fal-ai/hyper3d/rodin/v2.5", "Rodin 2.5 (Hyper3D)"},
        {"fal-ai/hyper3d/rodin/v2.5/fast", "Rodin 2.5 Fast (Hyper3D) - cheaper"},
    };
    return models;
}

const std::vector<RecommendedModel>& recommendedModels() {
    // (labels are product names and prices are numbers: neither is translated; the notes are)
    static const std::vector<RecommendedModel> list = {
        {"tripo", tripo::kDefaultModel, "Tripo v3.1", "~$0.20", "About 2 minutes and 20 credits a picture (10 for text). Fast and good all-round.",
         tripo::kKeyUrl, true},
        {"stability", "", "Stability SPAR3D", "~$0.04", "A quick look: a rough shape in seconds, to sculpt over. Picture only.",
         stability::kKeyUrl, false},
        {"fal", "fal-ai/trellis-2", "TRELLIS.2 (fal.ai)", "$0.25-0.35", "Sharp, clean shapes with fine detail.",
         "https://fal.ai/dashboard/keys", true},
        {"fal", "fal-ai/hunyuan-3d/v3.1/pro/image-to-3d", "Hunyuan3D 3.1 (fal.ai)", "from $0.375",
         "Clean geometry. Not licensed in the EU, UK or South Korea.", "https://fal.ai/dashboard/keys", true},
        {"fal", "fal-ai/hyper3d/rodin/v2.5", "Rodin 2.5 (fal.ai)", "$0.40", "The most photographic look.",
         "https://fal.ai/dashboard/keys", true},
        {"huggingface", "hunyuan3d-2.1", "Hunyuan3D 2.1", "Free", "Shared GPUs with a daily allowance: no key, no account.", "", false},
        {"huggingface", "hunyuan3d-2-turbo", "Hunyuan3D 2 mini Turbo", "Free", "The fastest free one; works from text too.", "", true},
        {"huggingface", "trellis-2", "TRELLIS.2", "HF PRO", "The best detail; needs a Hugging Face PRO token.",
         "https://huggingface.co/settings/tokens", false},
    };
    return list;
}

std::string generationPrice(const AiSettings& s, bool text) {
    const std::string& svc = s.generatorService;
    if (svc == "tripo") return text ? "~$0.10" : "~$0.20"; // (10 credits a description, 20 a picture)
    if (svc == "stability") return text ? "" : "~$0.04"; // (4 credits a picture; pictures only)
    if (svc != "fal") return {};
    const std::string model = text ? falTextModel(s.falModel) : s.falModel;
    for (const RecommendedModel& m : recommendedModels())
        if (svc == m.service && model == m.model) return m.price;
    return {};
}

bool hunyuanModel(std::string_view id) {
    for (size_t i = 0; i + 7 <= id.size(); ++i) {
        std::string word(id.substr(i, 7));
        for (auto& c : word) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (word == "hunyuan") return true;
    }
    return false;
}

const char* kHunyuanLicenceNote =
    "Hunyuan3D models are under the Tencent Hunyuan Community License, which doesn't cover use in the EU, UK or "
    "South Korea. There, choose TRELLIS.2 (free token) or another model.";

const char* kTrellisNoTokenNote =
    "TRELLIS.2 needs a Hugging Face PRO token (Edit > Preferences > AI). Pick another model, e.g. Hunyuan3D 2.1 or Stable Fast 3D.";

const HfPreset& resolveHfPreset(const AiSettings& s, bool text, std::string* note) {
    const auto& presets = text ? hfTextPresets() : hfPresets();
    auto find = [&](std::string_view id) -> const HfPreset* {
        for (const auto& h : presets)
            if (id == h.id) return &h;
        return nullptr;
    };
    const HfPreset* preset = find(s.hfModel);
    if (!preset) preset = &presets[0];
    // The feed says this Space is switched off: the first that is up runs instead, with the reason (no hang).
    // (never from TRELLIS.2: no automatic switch to another model, the panel shows why Generate is off)
    if (health::of(preset->id).state == health::State::Off && std::string_view(preset->id) != "trellis-2") {
        const bool token = !s.resolvedHfToken().empty();
        for (const HfPreset& next : presets) {
            if (&next == preset || health::of(next.id).state == health::State::Off) continue;
            if (!text && std::string_view(next.id) == "trellis-2" && !token) continue;
            const std::string why = health::of(preset->id).note.empty() ? std::string("switched off") : health::of(preset->id).note;
            if (note) *note = std::string(preset->label) + " isn't available (" + why + "); " + next.label + " runs instead.";
            return next;
        }
    }
    return *preset;
}

std::string base64Encode(const uint8_t* data, size_t size) {
    static const char* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    for (size_t i = 0; i < size; i += 3) {
        const uint32_t n = uint32_t(data[i]) << 16 | (i + 1 < size ? uint32_t(data[i + 1]) << 8 : 0u) |
                           (i + 2 < size ? uint32_t(data[i + 2]) : 0u);
        out += chars[(n >> 18) & 63];
        out += chars[(n >> 12) & 63];
        out += i + 1 < size ? chars[(n >> 6) & 63] : '=';
        out += i + 2 < size ? chars[n & 63] : '=';
    }
    return out;
}

bool prepareImagePng(const std::string& imagePath, std::string& png, std::string& error, bool cutPlainBackground,
                     bool keepAspect, int maxSide) {
    Image img;
    if (!Image::load(imagePath, img, error)) return false;
    if (img.width < 16 || img.height < 16) {
        error = "The image is too small";
        return false;
    }
    // Reconstruction models work best with the subject centred and filling most of a square frame.
    // A picture with a plain backdrop (a flat colour, a vignette, a plate behind the object) is cut out first: the models
    // otherwise build the backdrop too (a plate came back as a slab through the model). Transparent pictures are left as they are.
    if (cutPlainBackground) {
        bool cut = false;
        Image cutout = img.withoutPlainBackground(&cut);
        if (cut) img = std::move(cutout);
    }
    Image framed = img.framedSubject(0.08f, !keepAspect).downscaled(std::clamp(maxSide, 256, 2048));
    std::vector<uint8_t> bytes;
    if (!framed.encodePng(bytes)) {
        error = "Could not encode the image";
        return false;
    }
    png.assign(bytes.begin(), bytes.end());
    return true;
}

bool prepareImageDataUri(const std::string& imagePath, std::string& dataUri, std::string& error, bool cutPlainBackground) {
    std::string png;
    if (!prepareImagePng(imagePath, png, error, cutPlainBackground)) return false;
    dataUri = "data:image/png;base64," + base64Encode(reinterpret_cast<const uint8_t*>(png.data()), png.size());
    return true;
}

// The image presets send an empty text prompt (the Space's own default is null) where the Space has one; 2.1's state input has none.
static const HfSlot kNoPrompt = {"Text Prompt", "textbox", "\"\"", true};

const std::vector<HfPreset>& hfTextPresets() {
    static const std::vector<HfPreset> presets = {
        {"hunyuan3d-2-turbo", "Hunyuan3D 2 mini Turbo (Tencent) - free, fast", "https://tencent-hunyuan3d-2mini-turbo.hf.space",
         {{"shape_generation", {}, {{"Text Prompt", "textbox", "$PROMPT"}}}}},
        {"hunyuan3d-2", "Hunyuan3D 2 (Tencent) - free", "https://tencent-hunyuan3d-2.hf.space",
         {{"shape_generation", {}, {{"Text Prompt", "textbox", "$PROMPT"}}}}},
    };
    return presets;
}

const std::vector<HfPreset>& hfPresets() {
    static const std::vector<HfPreset> presets = {
        // Hunyuan3D 2.1 first: the default, works with no token.
        {"hunyuan3d-2.1", "Hunyuan3D 2.1 (Tencent) - free, no token", "https://tencent-hunyuan3d-2-1.hf.space",
         {{"shape_generation", {}, {{"Image", "image", "$IMG"}, kNoPrompt}}}},
        {"trellis-2", "TRELLIS.2 (Microsoft, MIT) - Best detail (needs a Hugging Face PRO token)", "https://microsoft-trellis-2.hf.space",
         {{"start_session", {}},
          {"preprocess_image", {}, {{"", "image", "$IMG"}}},
          // 12-02: the Space merged image_to_3d + extract_glb into one generate_glb (image, seed, resolution, 12 sampler sliders, decimation, texture size).
          {"generate_glb", {}, {{"", "image", "$OUT1"}}}}},
        {"hunyuan3d-2-turbo", "Hunyuan3D 2 mini Turbo (Tencent) - free, fastest", "https://tencent-hunyuan3d-2mini-turbo.hf.space",
         {{"shape_generation", {}, {{"Image", "image", "$IMG"}, kNoPrompt}}}},
        {"hunyuan3d-2", "Hunyuan3D 2 (Tencent) - free", "https://tencent-hunyuan3d-2.hf.space",
         {{"shape_generation", {}, {{"Image", "image", "$IMG"}, kNoPrompt}}}},
        {"stable-fast-3d", "Stable Fast 3D (Stability AI) - free, quick and simple", "https://stabilityai-stable-fast-3d.hf.space",
         // As its UI does: check the background, remove it (fills the session state), then Run.
         {{"requires_bg_remove", {"$IMG", "0.85"}},
          {"run_button", {"\"Remove Background\"", "$IMG"}},
          {"run_button", {"\"Run\"", "$IMG"}}}},
    };
    return presets;
}

bool rodinModel(std::string_view id) { return id.find("hyper3d/rodin") != std::string_view::npos; }

std::string falTextModel(const std::string& falModel) {
    return rodinModel(falModel) ? falModel : std::string("fal-ai/hunyuan-3d/v3.1/rapid/text-to-3d");
}

namespace {
// Rodin's fields: a list of images, the mesh as GLB, no material (we sculpt the shape; skips texturing).
Json rodinBody() {
    Json body = Json::object();
    body.set("geometry_file_format", "glb");
    body.set("material", "None");
    return body;
}
} // namespace

std::string falSubmitBody(const std::string& model, const std::string& dataUri) {
    if (rodinModel(model)) {
        Json body = rodinBody();
        Json images = Json::array();
        images.push(dataUri);
        body.set("image_urls", images);
        return body.dump();
    }
    Json body = Json::object();
    const bool hunyuan = model.find("hunyuan") != std::string::npos;
    body.set(hunyuan ? "input_image_url" : "image_url", dataUri);
    if (model.find("hunyuan-3d/v3.1/rapid") != std::string::npos) body.set("enable_geometry", true); // shape only: we sculpt it
    if (model.find("meshy/") != std::string::npos) body.set("should_texture", false); // as the direct Meshy path: skip texturing time and credits
    return body.dump();
}

std::string meshySubmitBody(const std::string& model, const std::string& dataUri) {
    Json body = Json::object();
    body.set("image_url", dataUri);
    body.set("ai_model", model.empty() ? "latest" : model);
    body.set("should_texture", false); // SculptForge sculpts the shape; skip texturing time and credits
    Json formats = Json::array();
    formats.push("glb");
    body.set("target_formats", formats);
    return body.dump();
}

std::string findModelUrl(const Json& result, std::string* extension) {
    auto urlOf = [](const Json& j) -> std::string {
        if (j.isString()) return j.asString();
        if (j.isObject() && j["url"].isString()) return j["url"].asString();
        return {};
    };
    auto extOf = [](const std::string& url, const Json& file) {
        const std::string type = file.isObject() ? file["content_type"].asString() : std::string();
        std::string path = url.substr(0, url.find('?'));
        std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (path.ends_with(".obj") || type.find("obj") != std::string::npos) return std::string(".obj");
        return std::string(".glb");
    };
    // Known field names first (fal TRELLIS/Hunyuan/Meshy, Meshy direct).
    for (const char* key : {"model_glb", "model_mesh", "glb", "model_file", "mesh", "model_obj", "obj"}) {
        const std::string url = urlOf(result[key]);
        if (!url.empty()) {
            if (extension) *extension = extOf(url, result[key]);
            return url;
        }
    }
    if (result["model_urls"].isObject()) {
        if (std::string url = findModelUrl(result["model_urls"], extension); !url.empty()) return url;
    }
    // Otherwise any URL ending in .glb anywhere in the result.
    std::function<std::string(const Json&)> search = [&](const Json& j) -> std::string {
        if (j.isString()) {
            std::string path = j.asString().substr(0, j.asString().find('?'));
            if (path.size() > 4 && (path.ends_with(".glb") || path.ends_with(".GLB"))) return j.asString();
            return {};
        }
        if (j.isArray())
            for (const auto& item : j.items())
                if (auto u = search(item); !u.empty()) return u;
        if (j.isObject())
            for (const auto& [k, v] : j.members())
                if (auto u = search(v); !u.empty()) return u;
        return {};
    };
    const std::string url = search(result);
    if (!url.empty() && extension) *extension = ".glb";
    return url;
}

namespace {
// The studio policy's gate (core/ManagedPolicy.h ai.providers / ai.endpoints / requireSignIn) for the chosen service.
// "inflate" is offline and not AI: always allowed. "command" runs a local program: its provider id alone decides.
bool serviceAllowed(const AiSettings& s, std::string& error) {
    const std::string& svc = s.generatorService;
    if (svc == "inflate") return true;
    if (svc == "hyper3d") return aiRequestAllowed(svc, std::string(hyper3d::kApiBase) + "/rodin", error); // (pinned)
    if (svc == "tripo") return aiRequestAllowed(svc, std::string(tripo::kApiBase) + "/generation/image-to-model", error); // (pinned)
    if (svc == "stability") return aiRequestAllowed(svc, stability::kApiUrl, error); // (pinned)
    const std::string url = svc == "fal" ? s.falEndpoint : svc == "meshy" ? s.meshyEndpoint : svc == "comfyui" ? s.comfyUrl
                            : svc == "command" ? std::string() : std::string("https://huggingface.co/");
    if (url.empty()) return policy::aiProviderAllowed(svc, &error);
    return aiRequestAllowed(svc == "fal" || svc == "meshy" || svc == "comfyui" ? svc : "huggingface", url, error);
}

std::mutex stubMutex;
GeneratorStub stub;

// The test stub's answer, when one is set.
bool stubbed(const std::string& outputStem, const GenerationProgress* progress, GeneratorResult& result) {
    GeneratorStub s;
    {
        std::lock_guard lock(stubMutex);
        s = stub;
    }
    if (!s) return false;
    result = s(progress ? progress->candidate : 0, outputStem);
    return true;
}
} // namespace

void setGeneratorStubForTests(GeneratorStub s) {
    std::lock_guard lock(stubMutex);
    stub = std::move(s);
}

namespace {

bool paidService(const std::string& svc) {
    return svc == "fal" || svc == "meshy" || svc == "hyper3d" || svc == "tripo" || svc == "stability";
}

// Worth another provider: the service was unreachable, timed out or was busy (not a bad key, no credits or a refusal,
// which any other provider would not share and the artist must fix). The direct providers say so (result.transient);
// the older ones by the words they have always used.
bool transientFailure(const GeneratorResult& r) {
    return r.transient || r.error.rfind("Could not reach ", 0) == 0 || r.error.rfind("Timed out waiting for ", 0) == 0;
}

// A paid service that couldn't be reached falls back to the free Hugging Face models, and only if the artist already
// allowed them (their first-use notice): never to another paid service, so nothing is billed the artist didn't choose.
// Anything else (a bad key, no credits, a refusal, Cancel) is reported as it is. The note says what ran instead.
GeneratorResult withFreeFallback(const AiSettings& s, GeneratorResult r, const std::string& imagePath, const std::string& prompt,
                                 const std::string& outputStem, GenerationProgress* p) {
    if (r.ok || !paidService(s.generatorService) || !transientFailure(r) || (p && p->cancel)) return r;
    AiSettings free = s;
    free.generatorService = "huggingface";
    std::string why;
    if (!serviceAllowed(free, why) || !checkSendAllowed(free, generateTarget(free, !prompt.empty()), why)) {
        r.error += ". The free models were not tried (" + why + ")";
        return r;
    }
    const HfPreset& next = resolveHfPreset(free, !prompt.empty());
    if (health::of(next.id).state == health::State::Off) { // (the feed says they're down too: no second hang)
        r.error += ". The free models are " + health::reason(health::of(next.id)) + " too";
        return r;
    }
    status(p, "That service isn't answering: trying " + std::string(next.label) + "...");
    GeneratorResult again = runHuggingFaceWithFallback(free, imagePath, prompt, outputStem, p);
    if (again.ok) {
        again.note = r.error + ". " + next.label + " ran instead (free).";
        return again;
    }
    r.error += ". The free model didn't answer either: " + again.error;
    return r;
}

GeneratorResult generate3DOnce(const AiSettings& s, const std::string& imagePath, const std::string& outputStem,
                               GenerationProgress* progress);
GeneratorResult generate3DFromTextOnce(const AiSettings& s, const std::string& prompt, const std::string& outputStem,
                                       GenerationProgress* progress);

} // namespace

AiProvenance generateProvenance(const AiSettings& s, bool text) {
    AiProvenance p;
    const std::string& svc = s.generatorService;
    if (svc == "inflate") return p; // offline geometry, not AI
    // The tag goes into projects and exports people post and sell (input 11-24): the public provider's name and the model's,
    // never a host, URL, path, workflow or key name. A model id the user typed (fal.ai's Model id, a model= argument, ai.json)
    // may name their own deployment (reviewer-2 11-24): only ids from the built-in lists are written, else no model at all.
    // A ComfyUI run is "ComfyUI" with no model (the workflow is the user's).
    if (svc == "command") p.provider = "Your generator command";
    else if (svc == "fal") {
        p.provider = "fal.ai";
        const std::string id = text ? falTextModel(s.falModel) : s.falModel;
        bool known = id == falTextModel(""); // the fixed text-to-3D model
        for (const ServiceModel& m : falModels()) known = known || id == m.id;
        if (known) p.model = id;
    } else if (svc == "meshy") {
        p.provider = "Meshy";
        if (s.meshyModel.empty() || s.meshyModel == "latest") p.model = "Meshy (latest)";
    } else if (svc == "hyper3d") {
        p.provider = "Hyper3D";
        for (const hyper3d::Tier& t : hyper3d::tiers())
            if (s.hyper3dTier == t.id) p.model = "Hyper3D Rodin " + s.hyper3dTier;
    } else if (svc == "tripo") {
        p.provider = "Tripo";
        for (const tripo::Model& m : tripo::models()) // (not resolvedModel: an unknown id would read as the default)
            if (s.tripoModel == m.id) p.model = "Tripo " + s.tripoModel;
    } else if (svc == "stability") {
        p.provider = "Stability AI";
        p.model = "Stable Point Aware 3D";
    } else if (svc == "comfyui") {
        p.provider = "ComfyUI";
    } else { // the free Space that runs ("Hunyuan3D 2.1 (Tencent) - free, no token" -> its name)
        p.provider = "Hugging Face";
        std::string label = resolveHfPreset(s, text).label;
        if (const size_t dash = label.find(" - "); dash != std::string::npos) label.erase(dash);
        p.model = label;
    }
    p.date = aiProvenanceToday();
    p.app = appVersion();
    p.role = AiProvenance::kGenerated;
    return p;
}

GeneratorResult generate3D(const AiSettings& s, const std::string& imagePath, const std::string& outputStem,
                           GenerationProgress* progress) {
    return withFreeFallback(s, generate3DOnce(s, imagePath, outputStem, progress), imagePath, {}, outputStem, progress);
}

GeneratorResult generate3DFromText(const AiSettings& s, const std::string& prompt, const std::string& outputStem,
                                   GenerationProgress* progress) {
    return withFreeFallback(s, generate3DFromTextOnce(s, prompt, outputStem, progress), {}, prompt, outputStem, progress);
}

namespace {

GeneratorResult generate3DOnce(const AiSettings& s, const std::string& imagePath, const std::string& outputStem,
                               GenerationProgress* progress) {
    if (!aiEnabled()) return {false, {}, aiOffError()};
    if (std::string why; !serviceAllowed(s, why)) return {false, {}, why};
    if (s.generatorService == "huggingface" && s.hfModel == "trellis-2" && s.resolvedHfToken().empty())
        return {false, {}, kTrellisNoTokenNote}; // before any consent question: nothing is sent, no other model runs
    if (std::string why; !generateKeyMissing(s) && !checkSendAllowed(s, generateTarget(s, false), why))
        return {false, {}, why}; // nothing sent before Allow (ai/Consent.h)
    if (GeneratorResult r; stubbed(outputStem, progress, r)) return r;
    if (s.generatorService == "meshy") return runMeshy(s, imagePath, outputStem, progress);
    if (s.generatorService == "hyper3d") return hyper3d::run(s, imagePath, {}, progress);
    if (s.generatorService == "tripo") return tripo::run(s, imagePath, {}, progress);
    if (s.generatorService == "stability") return stability::run(s, imagePath, progress);
    if (s.generatorService == "command") {
        status(progress, "Running your generator...");
        return runGenerator(s.generatorCommand, imagePath, outputStem + ".glb");
    }
    if (s.generatorService == "inflate") return runInflate(imagePath, outputStem, progress);
    if (s.generatorService == "fal") return runFal(s, imagePath, outputStem, progress);
    if (s.generatorService == "comfyui") return comfy::run(s, {}, imagePath, {}, outputStem, progress);
    return runHuggingFaceWithFallback(s, imagePath, {}, outputStem, progress);
}

} // namespace

std::string meshyTextBody(const std::string& model, const std::string& prompt) {
    Json body = Json::object();
    body.set("mode", "preview"); // untextured shape: what we sculpt
    body.set("prompt", prompt.substr(0, 800));
    body.set("ai_model", model.empty() ? "latest" : model);
    return body.dump();
}

std::string falTextBody(const std::string& prompt, const std::string& model) {
    if (rodinModel(model)) {
        Json body = rodinBody();
        body.set("prompt", prompt.substr(0, 800));
        return body.dump();
    }
    Json body = Json::object();
    body.set("prompt", prompt.substr(0, 200));
    body.set("enable_geometry", true); // shape only
    return body.dump();
}

namespace {

GeneratorResult generate3DFromTextOnce(const AiSettings& s, const std::string& prompt, const std::string& outputStem,
                                       GenerationProgress* progress) {
    if (!aiEnabled()) return {false, {}, aiOffError()};
    if (std::string why; !serviceAllowed(s, why)) return {false, {}, why};
    if (std::string why; !generateKeyMissing(s) && !checkSendAllowed(s, generateTarget(s, true), why))
        return {false, {}, why};
    GeneratorResult result;
    if (prompt.find_first_not_of(" \t\r\n") == std::string::npos) {
        result.error = "Describe the model you want";
        return result;
    }
    if (stubbed(outputStem, progress, result)) return result;
    if (s.generatorService == "hyper3d") return hyper3d::run(s, {}, prompt, progress);
    if (s.generatorService == "tripo") return tripo::run(s, {}, prompt, progress);
    if (s.generatorService == "stability") return stability::run(s, {}, progress); // (says it needs a picture)
    if (s.generatorService == "meshy") return runMeshyRequest(s, "/openapi/v2/text-to-3d", meshyTextBody(s.meshyModel, prompt), outputStem, progress);
    if (s.generatorService == "fal")
        return runFalRequest(s, falTextModel(s.falModel), falTextBody(prompt, s.falModel), outputStem, progress);
    if (s.generatorService == "comfyui") return comfy::run(s, {}, {}, prompt, outputStem, progress);
    if (s.generatorService == "command" || s.generatorService == "inflate") {
        result.error = "Text to 3D needs Hugging Face (free), fal.ai, Meshy, Hyper3D, Tripo or ComfyUI - pick one of those services";
        return result;
    }
    return runHuggingFaceWithFallback(s, {}, prompt, outputStem, progress);
}

} // namespace

} // namespace sf::ai
