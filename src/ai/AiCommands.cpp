// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/AiCommands.h"
#include "core/AuditLog.h"

#include "ai/AiPolicy.h"
#include "ai/BrushGalleryClient.h"
#include "ai/ComfyUI.h"
#include "ai/Consent.h"
#include "ai/ImageTo3DService.h"
#include "core/EnginePresets.h"
#include "core/Backdrop.h"
#include "core/OpControl.h"
#include "core/GeneratedRemesh.h"
#include "core/Texture.h"
#include "core/Voxel.h"
#include "link/UnrealLink.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <thread>

namespace sf::ai {

namespace {

std::optional<uint64_t> comfySeed(const Args& a) {
    if (!a.contains("seed")) return std::nullopt;
    return uint64_t(std::max(0.0, argNumber(a, "seed", 0.0)));
}

// remesh=quad (default) | voxel | false. true means quad, the default since 0.10.9.
bool remeshArg(const Args& a, GeneratedRemesh& mode, std::string& error) {
    mode = GeneratedRemesh::Quad;
    const auto it = a.find("remesh");
    if (it == a.end()) return true;
    if (const auto* s = std::get_if<std::string>(&it->second)) {
        if (generatedRemeshFromName(*s, mode)) return true;
        error = "remesh must be quad, voxel or false";
        return false;
    }
    mode = argBool(a, "remesh", true) ? GeneratedRemesh::Quad : GeneratedRemesh::Off;
    return true;
}

// Opens the generated file into the document and makes it sculptable; the message ends "- ready to sculpt".
CommandResult importGenerated(Document& doc, const Args& a, const GeneratorResult& r, GeneratedRemesh mode,
                              const std::string& what, const AiProvenance& provenance) {
    CommandResult opened = CommandRegistry().execute(doc, "open", {{"path", r.outputPath}});
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(std::u8string(r.outputPath.begin(), r.outputPath.end())), ec);
    if (!r.privateDir.empty()) std::filesystem::remove_all(std::filesystem::path(std::u8string(r.privateDir.begin(), r.privateDir.end())), ec);
    if (!opened.ok) return opened;
    doc.path.clear();
    doc.activePartInfo().name = "Generated"; // (not the temp file's name)
    BackdropRemoval backdrop;
    if (argBool(a, "remove_background", true)) removeFlatBackdrop(doc.mesh, &backdrop);
    GeneratedRemeshStats st;
    if (mode != GeneratedRemesh::Off) {
        std::string err;
        Mesh m;
        if (!remeshGenerated(doc.mesh, mode, std::clamp(int(argNumber(a, "resolution", 256)), 64, 512),
                             int(argNumber(a, "levels", 1)), m, err, &st))
            return {false, "Generated, but remeshing failed: " + err};
        doc.setMesh(std::move(m));
    } else {
        st.rawTriangles = doc.mesh.triangleCount();
    }
    if (!provenance.empty()) { // the tag (core/AiProvenance.h): the pass it is, as the app's Generate 3D sets it
        doc.activePartInfo().ai = provenance;
        doc.activePartInfo().ai.role = mode == GeneratedRemesh::Off ? AiProvenance::kGenerated : AiProvenance::kSculptingBase;
    }
    const std::string note = generatedRemeshNote(st, mode);
    return {true, "Generated a 3D model" + what + " (" + std::to_string(st.rawTriangles) + " triangles" +
                      (note.empty() ? std::string() : ", " + note) + ") - ready to sculpt" +
                      (backdrop.planes ? ". " + backdropRemovedNote(backdrop) : std::string()) +
                      (r.note.empty() ? std::string() : " " + r.note)};
}

} // namespace

bool prepareGenerateJob(const std::string& name, const Args& a, const AiSettings& settings, GenerateJob& job,
                        CommandResult& refused) {
    const bool text = name == "text_to_3d";
    AiSettings s = settings;
    s.cutImageBackground = argBool(a, "remove_background", true); // (a plain backdrop is cut out of the picture first, then a flat plane out of the model)
    if (a.contains("service")) s.generatorService = argString(a, "service");
    if (a.contains("url")) s.comfyUrl = argString(a, "url");
    if (text && (s.generatorService == "command" || s.generatorService == "inflate")) {
        refused = {false, "Text to 3D can't use '" + s.generatorService + "' (it works from an image); pass "
                          "service=huggingface, fal, meshy, hyper3d, tripo or comfyui"};
        return false;
    }
    if (a.contains("model")) {
        if (s.generatorService == "meshy") s.meshyModel = argString(a, "model");
        else if (s.generatorService == "hyper3d") s.hyper3dTier = argString(a, "model");
        else if (s.generatorService == "tripo") s.tripoModel = argString(a, "model");
        else if (s.generatorService == "stability") {} // (one model: SPAR3D)
        else if (s.generatorService == "fal") s.falModel = argString(a, "model");
        else s.hfModel = argString(a, "model");
    }
    const auto stem = std::filesystem::temp_directory_path() /
                      ((text ? "sculptforge_text_" : "sculptforge_generated_") +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto stemU8 = stem.u8string();
    const std::string out(stemU8.begin(), stemU8.end());
    GeneratedRemesh mode;
    std::string err;
    if (!remeshArg(a, mode, err)) {
        refused = {false, err};
        return false;
    }
    if (text && s.generatorService == "comfyui" && argString(a, "prompt").find_first_not_of(" \t\r\n") == std::string::npos) {
        refused = {false, "Describe the model you want"};
        return false;
    }
    job.work = [s, a, out, text](GenerationProgress* progress) -> GeneratorResult {
        const std::string input = argString(a, text ? "prompt" : "path");
        if (s.generatorService == "comfyui")
            return text ? comfy::run(s, argString(a, "workflow"), {}, input, out, progress, comfySeed(a))
                        : comfy::run(s, argString(a, "workflow"), input, {}, out, progress, comfySeed(a));
        return text ? generate3DFromText(s, input, out, progress) : generate3D(s, input, out, progress);
    };
    job.finish = [a, mode, text, provenance = generateProvenance(s, text)](Document& doc, GeneratorResult& r) -> CommandResult {
        if (!r.ok) return {false, r.error + (r.note.empty() ? std::string() : " " + r.note)};
        return importGenerated(doc, a, r, mode, text ? " from text" : "", provenance);
    };
    return true;
}

void recordGenerateRun(const std::string& name, const Args& a, const CommandResult& r, int64_t ms) {
    audit::Entry e;
    e.tool = "ai";
    e.command = name;
    e.args = audit::summarizeArgs(a);
    e.ok = r.ok;
    e.message = r.message;
    e.ms = ms;
    audit::record(e);
}

namespace {
CommandResult runGenerateJob(const std::string& name, Document& doc, const Args& a, const AiSettings& settings) {
    GenerateJob job;
    CommandResult refused;
    if (!prepareGenerateJob(name, a, settings, job, refused)) return refused;
    GeneratorResult r;
    if (!currentOpControl()) { // (the app, a script: nobody watches)
        r = job.work(nullptr);
        return job.finish(doc, r);
    }
    // An MCP call (core/OpControl.h): the generator runs on a helper thread while this one forwards its progress to the
    // agent and its Cancel to the generator (every service polls GenerationProgress::cancel).
    GenerationProgress progress;
    std::atomic<bool> finished{false};
    std::thread worker([&] {
        r = job.work(&progress);
        finished = true;
    });
    while (!finished) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (opCancelled()) progress.cancel = true;
        const int percent = progress.percent;
        opProgress(percent < 0 ? 0.0f : 0.9f * float(percent) / 100.0f, progress.status());
    }
    worker.join();
    if (opCancelled()) { // (whatever it made is not wanted: nothing is imported, the scene is as before)
        std::error_code ec;
        if (!r.outputPath.empty()) std::filesystem::remove(std::filesystem::path(std::u8string(r.outputPath.begin(), r.outputPath.end())), ec);
        if (!r.privateDir.empty()) std::filesystem::remove_all(std::filesystem::path(std::u8string(r.privateDir.begin(), r.privateDir.end())), ec);
        return {false, "Generation cancelled; the scene is unchanged"};
    }
    opProgress(0.95f, "Importing the model");
    return job.finish(doc, r);
}

} // namespace

void addAiFeatureCommands(CommandRegistry& registry, std::function<AiSettings()> settings) {
    // Every run goes into the audit log (core/AuditLog.h), from the app, a script, the CLI or an AI tool; with the
    // policy's audit.required, a run whose line can't be written is refused before anything is sent.
    auto add = [&registry](Command c) {
        c.run = [name = c.name, run = std::move(c.run)](Document& doc, const Args& a) -> CommandResult {
            audit::Entry e;
            e.tool = "ai";
            e.command = name;
            e.args = audit::summarizeArgs(a);
            const auto start = std::chrono::steady_clock::now();
            CommandResult r;
            if (std::string why; audit::required() && !audit::writable(&why)) r = {false, why};
            else r = run(doc, a);
            e.ok = r.ok;
            e.message = r.message;
            e.ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
            audit::record(e);
            return r;
        };
        registry.add(std::move(c));
    };
    using T = ParamSpec::Type;
    removeAiFeatureCommands(registry); // never twice
    add({"brush_ai",
                  "Design a brush from a description. Free by default (a hosted open model, no key); or "
                  "provider=anthropic (ANTHROPIC_API_KEY), or provider=openai-compatible endpoint=... model=... "
                  "for OpenAI, Ollama, LM Studio etc.",
                  {{"prompt", T::String, "What the brush should do, in an artist's words.", true},
                   {"provider", T::String, "'free', 'anthropic' or 'openai-compatible' (default: your saved settings).", false},
                   {"endpoint", T::String, "Override the API endpoint URL.", false},
                   {"model", T::String, "Override the model name.", false}},
                  [settings](Document& doc, const Args& a) -> CommandResult {
                      AiSettings s = settings();
                      if (a.contains("provider")) {
                          AiSettings d = AiSettings::defaults(AiSettings::providerFromName(argString(a, "provider")));
                          d.sendAllowed = s.sendAllowed; // (what the artist allowed, ai/Consent.h)
                          s = std::move(d);
                      }
                      if (a.contains("endpoint")) s.endpoint = argString(a, "endpoint");
                      if (a.contains("model")) s.model = argString(a, "model");
                      std::vector<ChatMessage> history = {composeUserMessage(argString(a, "prompt"), nullptr)};
                      BrushSuggestion r = requestBrush(s, history, nullptr);
                      if (!r.ok) return {false, r.error};
                      r.recipe.name = nameForReply(doc.brushes, r.recipe.name, {}); // (never over a brush of the artist's)
                      doc.activeBrush = doc.addBrush(r.recipe);
                      return {true, "'" + r.recipe.name + "': " + r.reply};
                  }});

    add({"image_to_3d",
                  "Reconstruct a full 3D model from one picture (character, creature, prop) and make it sculptable. "
                  "Free by default via Hugging Face Spaces (Hunyuan3D, TRELLIS.2, Stable Fast 3D; HF_TOKEN raises the "
                  "daily quota), paid via fal.ai (FAL_KEY) / Meshy (MESHY_API_KEY) / Hyper3D Rodin direct (service=hyper3d) / Tripo direct (service=tripo) / Stability SPAR3D, a quick look (service=stability, picture only), each with your key saved in Generate 3D, or any workflow on your own "
                  "ComfyUI (service=comfyui workflow=FILE). Replaces the scene. A transparent background works best."
                  " Reports progress and can be cancelled (the scene stays as it was).",
                  {{"path", T::String, "Image file (png, jpg...).", true},
                   {"service", T::String, "'huggingface' (free, default), 'fal', 'meshy', 'hyper3d' (Rodin direct, your Hyper3D key), 'tripo' (your Tripo key), 'stability' (SPAR3D, your Stability AI key), 'comfyui' (your ComfyUI server), 'command' (your generator) or 'inflate' (offline blockout).", false},
                   {"model", T::String, "huggingface: hunyuan3d-2.1 (default, no token), trellis-2 (needs HF_TOKEN, else hunyuan3d-2.1 runs), hunyuan3d-2-turbo, hunyuan3d-2, stable-fast-3d; fal: a model id such as fal-ai/trellis-2 or fal-ai/hyper3d/rodin/v2.5; hyper3d: a tier, Gen-2.5-Extreme-Low, Gen-2.5-Low (default), Gen-2.5-Medium, Gen-2.5-High or Gen-2.5-Extreme-High.", false},
                   {"workflow", T::String, "comfyui: API-format workflow file (default: your saved one, else the bundled one).", false},
                   {"url", T::String, "comfyui: server address. Default http://127.0.0.1:8188 or your saved one.", false},
                   {"seed", T::Number, "comfyui: seed for the workflow's sf_seed / seed inputs (default: random).", false},
                   {"remesh", T::String, "'quad' (default): clean quads for sculpting and subdividing (a voxel cleanup "
                                         "pass, Quad Remesh, then Divide with the detail projected back); 'voxel': an even "
                                         "watertight triangle surface; 'false': the raw mesh.", false},
                   {"resolution", T::Number, "Remesh detail (64-512): voxels across the model; quad picks about "
                                             "resolution^2/2 quads (256: 32768). Default 256.", false},
                   {"levels", T::Number, "quad: subdivision levels above the quad cage (0-2), projected onto the "
                                         "model. Default 1.", false},
                   {"remove_background", T::Bool, "Cut a plain backdrop (flat, a vignette, a rounded plate) out of the picture before sending, and drop a flat plane the background became (a wall behind or ground "
                                                  "under the subject; a relief or coin alone is kept). Default true.", false}},
                  [settings](Document& doc, const Args& a) -> CommandResult {
                      return runGenerateJob("image_to_3d", doc, a, settings());
                  }});

    add({"text_to_3d",
                  "Create a 3D model from a description and make it sculptable. Free by default via Hugging Face "
                  "(Hunyuan3D 2 / 2 mini Turbo; HF_TOKEN raises the daily quota), or paid via fal.ai (FAL_KEY) / "
                  "Meshy (MESHY_API_KEY) / Hyper3D Rodin direct (service=hyper3d) / Tripo direct (service=tripo), each with your key saved in Generate 3D, or a workflow on your own ComfyUI (service=comfyui workflow=FILE). Replaces the scene."
                  " Reports progress and can be cancelled (the scene stays as it was).",
                  {{"prompt", T::String, "One object, e.g. 'a stylised dragon head with curled horns'.", true},
                   {"service", T::String, "'huggingface' (free, default), 'fal', 'meshy', 'hyper3d' (Rodin direct, your Hyper3D key), 'tripo' (your Tripo key) or 'comfyui' (your ComfyUI server).", false},
                   {"model", T::String, "huggingface: hunyuan3d-2-turbo or hunyuan3d-2; fal: fal-ai/hyper3d/rodin/v2.5 (or /fast), "
                                         "else Hunyuan3D 3.1 Rapid; hyper3d: a Gen-2.5 tier (default Gen-2.5-Low); tripo: v3.1-20260211 (default) or v3.0-20250812.", false},
                   {"workflow", T::String, "comfyui: API-format workflow file (default: your saved one, else the bundled one).", false},
                   {"url", T::String, "comfyui: server address. Default http://127.0.0.1:8188 or your saved one.", false},
                   {"seed", T::Number, "comfyui: seed for the workflow's sf_seed / seed inputs (default: random).", false},
                   {"remesh", T::String, "'quad' (default): clean quads for sculpting and subdividing (a voxel cleanup "
                                         "pass, Quad Remesh, then Divide with the detail projected back); 'voxel': an even "
                                         "watertight triangle surface; 'false': the raw mesh.", false},
                   {"resolution", T::Number, "Remesh detail (64-512): voxels across the model; quad picks about "
                                             "resolution^2/2 quads (256: 32768). Default 256.", false},
                   {"levels", T::Number, "quad: subdivision levels above the quad cage (0-2), projected onto the "
                                         "model. Default 1.", false},
                   {"remove_background", T::Bool, "Cut a plain backdrop (flat, a vignette, a rounded plate) out of the picture before sending, and drop a flat plane the background became (a wall behind or ground "
                                                  "under the subject; a relief or coin alone is kept). Default true.", false}},
                  [settings](Document& doc, const Args& a) -> CommandResult {
                      return runGenerateJob("text_to_3d", doc, a, settings());
                  }});

    add({"comfyui_check",
                  "Check that a ComfyUI server answers (for service=comfyui) and show its version and GPU.",
                  {{"url", T::String, "Server address. Default http://127.0.0.1:8188 or your saved one.", false}},
                  [settings](Document&, const Args& a) -> CommandResult {
                      comfy::ServerInfo info;
                      std::string err;
                      const std::string url = comfy::normalizeUrl(argString(a, "url", settings().comfyUrl));
                      if (!checkSendAllowed(settings(), comfyTarget(url), err)) return {false, err}; // (a remote server)
                      if (!comfy::checkServer(url, info, err)) return {false, err};
                      return {true, info.summary() + " at " + url};
                  }});
}

void removeAiFeatureCommands(CommandRegistry& registry) {
    for (const std::string& name : aiCommandNames()) registry.remove(name);
}

void registerAiCommands(CommandRegistry& registry, std::function<AiSettings()> settings) {
    using T = ParamSpec::Type;
    registerBrushGalleryCommands(registry); // brush_gallery_search, brush_gallery_install (BrushGalleryClient.cpp)
    if (aiEnabled()) addAiFeatureCommands(registry, settings);

    registry.add({"unreal_editors", "List running Unreal Editors that SculptForge can send assets to (remote execution).",
                  {{"network", T::Bool, "Also look on other computers (Unreal needs Multicast TTL 1 and bind address 0.0.0.0).", false}},
                  [](Document&, const Args& a) -> CommandResult {
                      std::string err;
                      auto editors = link::findUnrealEditors(argBool(a, "network", false) ? link::UnrealEndpoint::network()
                                                                                         : link::UnrealEndpoint(),
                                                             1500, err);
                      if (editors.empty())
                          return {false, err.empty() ? "No Unreal Editor found. Enable the Python Editor Script Plugin and "
                                                       "Project Settings > Python > Enable Remote Execution."
                                                     : err};
                      std::string msg;
                      for (const auto& e : editors)
                          msg += (msg.empty() ? "" : "; ") + e.projectName + " (UE " + e.engineVersion + ", " + e.machine +
                                 (e.local() ? "" : " at " + e.address) + ")";
                      return {true, msg};
                  }});

    registry.add({"unreal_send",
                  "Send the sculpt to the running Unreal Editor: exports an Unreal-ready FBX and imports or updates the "
                  "asset in the project (static mesh with LODs, or skeletal mesh with morph targets).",
                  {{"destination", T::String, "Content folder in the project. Default /Game/SculptForge.", false},
                   {"name", T::String, "Asset name (default SM_<document> or SK_<document>).", false},
                   {"height_cm", T::Number, "Model height in Unreal, in cm. Default: 1 unit = 1 m.", false},
                   {"lods", T::Number, "LOD levels for static meshes (1-8). Default 4.", false},
                   {"project", T::String, "Pick the editor with this project name when several are open.", false},
                   {"network", T::Bool, "Unreal runs on another computer (Unreal needs Multicast TTL 1 and bind address 0.0.0.0).", false}},
                  [](Document& doc, const Args& a) -> CommandResult {
                      UnrealExportOptions o;
                      o.folder = (std::filesystem::temp_directory_path() / "sculptforge_unreal").string();
                      o.assetName = argString(a, "name");
                      o.heightCm = float(argNumber(a, "height_cm", 0.0));
                      o.lods = int(argNumber(a, "lods", 4));
                      UnrealExportResult r;
                      std::string err;
                      if (!exportForUnreal(doc, o, r, err)) return {false, err};
                      link::UnrealImport import;
                      import.fbxPath = r.path;
                      import.destination = argString(a, "destination", "/Game/SculptForge");
                      import.assetName = r.assetName;
                      import.skeletal = r.skeletal;
                      import.lods = r.lodCount > 1;
                      if (hasTexture(doc.mesh) && !link::addUnrealMaterialMaps(*doc.mesh.texture, o.folder, import, err))
                          return {false, err};
                      std::string message;
                      const auto endpoint = argBool(a, "network", false) ? link::UnrealEndpoint::network() : link::UnrealEndpoint();
                      const bool ok = link::sendToUnreal(endpoint, import, message, argString(a, "project"));
                      return {ok, message};
                  }});
}

} // namespace sf::ai
