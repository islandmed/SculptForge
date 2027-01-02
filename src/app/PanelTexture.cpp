// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Texture Image sub-palette (Tool palette): texture painting on UVs (core/Texture.h). Auto UV unwraps the
// Part on a worker thread (core/AutoUv.h, xatlas); New gives it a 1K-8K texture, after which the Paint
// brush, Rgb sculpting, fills and the Paint Layers palette work on the texture (the Vertex / Texture toggle
// switches back). Vertex paint <-> Texture convert, Import / Export load and save PNGs, Show UVs draws the
// texture with the UV layout over it. Everything but Auto UV and the file dialogs goes through commands,
// so it is undoable and scriptable.
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Demo.h"
#include "app/Ui.h"
#include "app/TextureSizeCombo.h"

#include "core/VertexPaint.h"
#include "core/TextureTransfer.h"

#include <IconsLucide.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <atomic>
#include <filesystem>
#include <future>
#include <memory>
#include <thread>
#include <utility>
#include <unordered_map>

namespace sf {

namespace {

constexpr const char* kPath = "Tool > Texture Image";
constexpr const int* kSizes = ui::kTextureSizes; // 1K, 2K, 4K, 8K, 16K (opt-in)
constexpr int kLastSize = ui::kTextureSizeCount - 1;

// File dialogs answer on another thread: they leave the chosen path here for pollAutoUv.
enum TextureFile { kExportTexture, kImportTexture };
struct TextureDialog {
    App* app = nullptr;
    TextureFile kind = kExportTexture;
};
TextureDialog g_dialogs[2];
std::mutex g_fileMutex;
std::vector<std::pair<TextureFile, std::string>> g_files;

// A big texture's PNG export runs on a worker over a shared snapshot of the texture (an edit meanwhile copies it first:
// mutableTexture), with progress and Cancel; small ones go through the texture_export command as ever.
constexpr int kBackgroundExportSide = 8192;

// The size "Decimate a copy" reduces to after an Auto UV that ran out of time: a detailed head of this size unwraps in
// about a minute.
constexpr size_t kCopyTriangles = 150000;

std::string elapsedText(std::chrono::steady_clock::time_point since) {
    const int s = int(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - since).count());
    char text[16];
    std::snprintf(text, sizeof text, "%d:%02d", s / 60, s % 60);
    return text;
}

const char* stageText(AutoUvStage stage) {
    switch (stage) {
    case AutoUvStage::Reading: return tr("Reading the mesh");
    case AutoUvStage::Cutting: return tr("Cutting into islands");
    case AutoUvStage::Growing: return tr("Growing islands");
    case AutoUvStage::Merging: return tr("Merging islands");
    case AutoUvStage::Flattening: return tr("Flattening islands");
    case AutoUvStage::Packing: return tr("Packing islands");
    case AutoUvStage::Quads: return tr("Keeping quads whole");
    }
    return "";
}
struct ExportJob {
    std::future<bool> done;
    std::shared_ptr<std::atomic<float>> progress = std::make_shared<std::atomic<float>>(0.0f);
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::string> error = std::make_shared<std::string>();
    std::string path;
};
std::unique_ptr<ExportJob> g_exportJob;

const SDL_DialogFileFilter kPngFilter[] = {{"PNG image", "png"}};
const SDL_DialogFileFilter kImageFilters[] = {{"Images", "png;jpg;jpeg;tga;bmp;psd"}, {"All files", "*"}};

void SDLCALL onTextureFile(void* user, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    auto* d = static_cast<TextureDialog*>(user);
    std::string path = files[0];
    if (d->kind == kExportTexture && std::filesystem::path(std::u8string(path.begin(), path.end())).extension().empty())
        path += ".png";
    std::lock_guard lock(g_fileMutex);
    g_files.push_back({d->kind, std::move(path)});
}

// Line segments of the UV layout in 0..1: every triangle edge on small meshes, only the UV island borders
// (edges whose two sides have different UVs, or no other side) on big ones.
std::vector<glm::vec2> uvLayoutLines(const Mesh& m) {
    std::vector<glm::vec2> out;
    const size_t nt = m.triangleCount();
    if (m.uvs.size() != nt * 3) return out;
    if (nt <= 20000) {
        out.reserve(nt * 6);
        for (size_t t = 0; t < nt; ++t)
            for (int e = 0; e < 3; ++e) out.insert(out.end(), {m.uvs[t * 3 + size_t(e)], m.uvs[t * 3 + size_t(e + 1) % 3]});
        return out;
    }
    std::unordered_map<uint64_t, uint32_t> edges; // (a, b) with a < b -> corner index of the edge's start
    edges.reserve(nt * 2);
    auto key = [](uint32_t a, uint32_t b) { return a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a; };
    std::vector<uint8_t> matched(nt * 3, 0);
    for (uint32_t t = 0; t < nt; ++t)
        for (int e = 0; e < 3; ++e) {
            const uint32_t a = m.triangles[t][e], b = m.triangles[t][(e + 1) % 3];
            const uint32_t corner = t * 3 + uint32_t(e);
            auto [it, inserted] = edges.try_emplace(key(a, b), corner);
            if (inserted) continue;
            // The twin: same UVs at both ends means the edge is inside an island.
            const uint32_t o = it->second, ot = o / 3, oe = o % 3;
            const glm::vec2 oa = m.uvs[o], ob = m.uvs[ot * 3 + (oe + 1) % 3];
            const glm::vec2 ua = m.uvs[corner], ub = m.uvs[t * 3 + uint32_t(e + 1) % 3];
            const bool same = m.triangles[ot][oe] == a ? (oa == ua && ob == ub) : (oa == ub && ob == ua);
            if (same) matched[o] = matched[corner] = 1;
        }
    for (uint32_t c = 0; c < nt * 3; ++c)
        if (!matched[c]) out.insert(out.end(), {m.uvs[c], m.uvs[(c / 3) * 3 + (c % 3 + 1) % 3]});
    return out;
}

} // namespace

void App::registerTextureUiActions() {
    auto add = [this](const char* id, const char* label, const char* palette, std::function<void()> run,
                      std::function<bool()> checked, std::function<bool()> enabled, const char* description,
                      const char* command = "") {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = palette;
        a.run = std::move(run);
        a.checked = std::move(checked);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    auto textured = [this] { return hasTexture(doc_.mesh); };
    add("draw.paint_vertex", "Vertex", "Draw", [this] { runCommand("paint_target", {{"target", std::string("vertex")}}); },
        [this] { return !paintsTexture(doc_.mesh); }, textured,
        "Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a "
        "texture (Tool > Texture Image).");
    add("draw.paint_texture", "Texture", "Draw", [this] { runCommand("paint_target", {{"target", std::string("texture")}}); },
        [this] { return paintsTexture(doc_.mesh); }, textured,
        "Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint "
        "brush, Rgb sculpting, fills and Paint Layers all work on it.");
    // Shown on the top shelf and in the Color palette while painting a Part that has no texture yet.
    add("draw.new_texture", "New Texture", "Draw", [this] { startNewTexture(); }, nullptr,
        [this] { return !autoUv_ && doc_.mesh.triangleCount() > 0; },
        "Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) "
        "so paint goes into texels instead of vertices, and the detail comes from the texture, not the mesh. "
        "Without UVs, Auto UV unwraps the model first (in the background, with its progress in the status bar).",
        "texture_create");
    add("view.texture", "Texture", "Render", [this] { renderSettings_.showTexture = !renderSettings_.showTexture; },
        [this] { return renderSettings_.showTexture; }, nullptr,
        "Show the painted texture on the model (multiplied over the material, like vertex paint).");
    add("texture.auto_uv", "Auto UV", kPath, [this] { startAutoUv(); }, nullptr,
        [this] { return !autoUv_ && doc_.mesh.triangleCount() > 0; },
        "Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
        "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
        "uv_auto");
    add("texture.new", "New Texture", kPath,
        [this] { runCommand("texture_create", {{"size", std::to_string(kSizes[std::clamp(textureSizeChoice_, 0, kLastSize)])}}); },
        nullptr, [this] { return doc_.mesh.hasUvs(); },
        "Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. "
        "Replaces an existing texture (undoable).",
        "texture_create");
    add("texture.show_uvs", "Show UVs", kPath, [this] { showUvView_ = !showUvView_; }, [this] { return showUvView_; },
        [this] { return doc_.mesh.hasUvs(); }, "Show the texture with the UV layout drawn over it, below these buttons.");
    add("texture.from_vertexpaint", "Vertex Paint > Texture", kPath, [this] { runCommand("texture_from_vertexpaint"); }, nullptr,
        [this] { return doc_.mesh.hasUvs() && doc_.mesh.hasColors(); },
        "Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
        "texture_from_vertexpaint");
    add("texture.ignore_vertex_color", "Ignore vertex colour", kPath,
        [this] { runCommand("texture_ignore_vertex_color", {{"ignore", !doc_.mesh.texture->ignoreVertexColor}}); },
        [this] { return hasTexture(doc_.mesh) && doc_.mesh.texture->ignoreVertexColor; }, textured,
        "Leave the Part's vertex colours out while it has a texture. They multiply the texture's colour otherwise, so a "
        "texture baked from the vertex paint (Vertex Paint > Texture) looks twice as dark with the vertex paint still on. "
        "Off: as before. Saved in the project.",
        "texture_ignore_vertex_color");
    add("texture.to_vertexpaint", "Texture > Vertex Paint", kPath, [this] { runCommand("vertexpaint_from_texture"); }, nullptr,
        textured,
        "Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
        "vertexpaint_from_texture");
    add("texture.export", "Export Texture...", kPath,
        [this] { sf::dialogs::saveFile(onTextureFile, &g_dialogs[kExportTexture], window_, kPngFilter, 1, nullptr); },
        nullptr, textured, "Save the texture (every visible layer composited) as a PNG image.", "texture_export");
    add("texture.import", "Import Texture...", kPath,
        [this] { sf::dialogs::openFile(onTextureFile, &g_dialogs[kImportTexture], window_, kImageFilters, 2, nullptr, false); },
        nullptr, [this] { return doc_.mesh.hasUvs(); },
        "Load an image as the Part's texture (replacing its layers; undoable).", "texture_import");
    add("texture.delete", "Delete Texture", kPath, [this] { runCommand("texture_delete"); }, nullptr,
        [this] { return doc_.mesh.texture != nullptr; },
        "Remove the Part's texture (undoable). Painting goes back to the vertices.", "texture_delete");
    add("geometry.keep_texture", "Keep Texture", "Tool > Remesh", [this] { keepTexture_ = !keepTexture_; },
        [this] { return keepTexture_; }, nullptr,
        "Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
        "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging "
        "Parts keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
        "");
    for (int i = 0; i < 2; ++i) g_dialogs[i] = {this, TextureFile(i)};
}

void App::drawKeepTextureCheckbox(const char* id, const char* path) {
    ImGui::Checkbox(id, &keepTexture_);
    ui::HelpText("Keep Texture", nullptr,
                 "Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto "
                 "it from the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is "
                 "dropped. Scripts: keep_texture=false.",
                 path);
}

void App::startNewTexture() {
    if (autoUv_ || doc_.mesh.triangleCount() == 0) return;
    if (!doc_.mesh.hasUvs()) {
        startAutoUv();
        textureAfterAutoUv_ = autoUv_ != nullptr; // pollAutoUv makes the texture when the UVs are in
        return;
    }
    runCommand("texture_create", {{"size", std::to_string(kSizes[std::clamp(textureSizeChoice_, 0, kLastSize)])}});
}

void App::decimateCopyForAutoUv() {
    if (waitsForStrokes("decimated copy", [this] { decimateCopyForAutoUv(); })) return;
    autoUvTooDetailed_ = {};
    runCommand("part_duplicate");
    if (!lastCommandOk_) return;
    runCommand("decimate", {{"triangles", double(kCopyTriangles)}}); // (a number: text reads as the minimum)
    if (lastCommandOk_)
        status_ = "Made a decimated copy: run Auto UV on it, then bake the original's detail onto it";
}

CommandResult App::startAutoUvCommand(const Args& a) {
    if (doc_.mesh.triangleCount() == 0) return {false, "There is no mesh to unwrap"};
    if (autoUv_) return {false, "Auto UV is already running"};
    // (resolution as the core command reads it: core/TextureCommands.cpp)
    const int res = a.contains("resolution") ? int(argNumber(a, "resolution", kDefaultTextureSize))
                    : doc_.mesh.texture       ? std::max(doc_.mesh.texture->width, doc_.mesh.texture->height)
                                              : kDefaultTextureSize;
    startAutoUv(res, argBool(a, "keep_texture", true), true, argNumber(a, "time_limit", autoUvTimeLimit));
    return {true, "Auto UV: unwrapping " + std::to_string(doc_.mesh.triangleCount()) + " triangles in the background"};
}

void App::startAutoUv(int resolution, bool keepTexture, bool command, double timeLimit) {
    if (autoUv_ || doc_.mesh.triangleCount() == 0) return;
    commandResult_.reset();
    autoUvTooDetailed_ = {};
    auto job = std::make_unique<AutoUvJob>();
    job->keepTexture = keepTexture;
    job->command = command;
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->stage = std::make_shared<std::atomic<AutoUvStage>>(AutoUvStage::Reading);
    job->started = std::chrono::steady_clock::now();
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<AutoUvResult>();
    job->error = std::make_shared<std::string>();
    job->part = doc_.activePartInfo().id;
    job->triangles = doc_.mesh.triangleCount();
    job->hadUvs = doc_.mesh.hasUvs();
    const int res = resolution > 0       ? resolution
                    : doc_.mesh.texture ? std::max(doc_.mesh.texture->width, doc_.mesh.texture->height)
                                        : kSizes[std::clamp(textureSizeChoice_, 0, kLastSize)];
    std::promise<bool> promise;
    job->done = promise.get_future();
    std::thread([promise = std::move(promise), positions = doc_.mesh.positions, triangles = doc_.mesh.triangles, mates = autoUvQuadMates(doc_.mesh), res,
                 progress = job->progress, stage = job->stage, cancel = job->cancel, result = job->result, error = job->error,
                 timeLimit]() mutable {
        const bool ok = computeAutoUv(positions, triangles, res, *result, *error, [&](float f) {
            progress->store(f);
            return !cancel->load();
        }, mates, timeLimit, stage.get());
        promise.set_value(ok);
    }).detach();
    autoUv_ = std::move(job);
    status_ = "Auto UV: unwrapping " + std::to_string(doc_.mesh.triangleCount()) + " triangles...";
}

void App::pollAutoUv() {
    std::vector<std::pair<TextureFile, std::string>> files;
    {
        std::lock_guard lock(g_fileMutex);
        files.swap(g_files);
    }
    for (const auto& [kind, path] : files) {
        if (kind == kExportTexture && hasTexture(doc_.mesh) && !g_exportJob &&
            std::max(doc_.mesh.texture->width, doc_.mesh.texture->height) >= kBackgroundExportSide) {
            auto job = std::make_unique<ExportJob>();
            job->path = path;
            std::promise<bool> promise;
            job->done = promise.get_future();
            std::thread([promise = std::move(promise), snapshot = doc_.mesh.texture, path, progress = job->progress,
                         cancel = job->cancel, error = job->error]() mutable {
                const bool ok = saveTexturePng(*snapshot, path, *error, [&](float f) {
                    progress->store(f);
                    return !cancel->load();
                });
                snapshot.reset();
                promise.set_value(ok);
                wakeMainLoop();
            }).detach();
            g_exportJob = std::move(job);
            status_ = "Exporting the texture...";
            continue;
        }
        runCommand(kind == kExportTexture ? "texture_export" : "texture_import", {{"path", path}});
    }
    if (g_exportJob) {
        if (g_exportJob->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            status_ = "Exporting the texture: " + std::to_string(int(g_exportJob->progress->load() * 100.0f)) + "%";
        } else {
            const std::unique_ptr<ExportJob> job = std::move(g_exportJob);
            const bool ok = job->done.get();
            status_ = ok ? "Saved the texture to " + job->path
                         : *job->error == "Cancelled" ? std::string("Texture export cancelled") : "Texture export failed: " + *job->error;
        }
    }

    if (!autoUv_) return;
    // Cancel: the job is dropped now; the detached worker sees it at its next tick and stops (it owns copies of what it
    // reads, and its result goes nowhere).
    const bool cancelled = autoUv_->cancel->load();
    if (!cancelled && autoUv_->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        status_ = std::string("Auto UV: ") + autoUvStageName(autoUv_->stage->load()) + " " +
                  std::to_string(int(autoUv_->progress->load() * 100.0f)) + "%, " + elapsedText(autoUv_->started);
        return;
    }
    if (jobWaitsForStroke()) return; // (the result lands when the stroke ends)
    const std::unique_ptr<AutoUvJob> job = std::move(autoUv_);
    const bool makeTexture = std::exchange(textureAfterAutoUv_, false);
    // The uv_auto command's result, for whoever waits on it (console, AI link, UI test) and the console's log.
    auto finish = [&](bool ok, const std::string& message) {
        status_ = message;
        if (!job->command) return;
        commandResult_ = CommandResult{ok, message};
        console_.print(ok ? Console::Kind::Result : Console::Kind::Error, message);
        console_.seenStatus(status_);
        if (!ok) SDL_Log("uv_auto failed: %s", message.c_str());
    };
    if (cancelled) {
        textureAfterAutoUv_ = false;
        finish(false, "Auto UV was cancelled");
        return;
    }
    if (!job->done.get()) {
        if (job->result->timedOut) autoUvTooDetailed_ = {job->part, job->triangles, job->hadUvs};
        finish(false, *job->error);
        return;
    }
    // The Part it unwrapped may be inactive now, or changed topology meanwhile.
    int index = -1;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (doc_.parts[size_t(i)].id == job->part) index = i;
    if (index < 0 || doc_.partMesh(index).triangleCount() != job->triangles) {
        finish(false, "Auto UV skipped: the mesh changed while it was being unwrapped");
        return;
    }
    const JobPart part(*this, index);
    Mesh m = doc_.mesh;
    // A painted texture and its layers move onto the new UVs, in the same undo step (core/TextureTransfer.h).
    const std::string note = setUvsKeepingTexture(m, std::move(job->result->uvs), job->keepTexture);
    doc_.replaceMeshUndoable(std::move(m), "Auto UV");
    uvLinesKey_ = 0;
    uvEditorChanged();
    updateTitle();
    const std::string islands = "Auto UV: " + std::to_string(job->result->charts) + " UV islands";
    if (job->command) {
        finish(true, islands + note);
        return;
    }
    if (makeTexture && !hasTexture(doc_.mesh)) {
        runCommand("texture_create", {{"size", std::to_string(kSizes[std::clamp(textureSizeChoice_, 0, kLastSize)])}});
        if (hasTexture(doc_.mesh)) status_ = islands + ", new " + std::to_string(doc_.mesh.texture->width / 1024) +
                                             "K texture: paint goes into it";
        return;
    }
    status_ = islands + (!note.empty() ? note : hasTexture(doc_.mesh) ? "" : ". Now make a texture: New Texture");
}

void App::drawTextureMapContents() {
    const Mesh& m = doc_.mesh;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;

    // Status line: UVs, texture size, where paint goes.
    if (autoUv_) {
        // (the stage and the running time move even while a long stage's percent sits)
        ImGui::TextWrapped("%s  %s", stageText(autoUv_->stage->load()), elapsedText(autoUv_->started).c_str());
        ImGui::ProgressBar(autoUv_->progress->load(), ImVec2(half, 0));
        ui::HelpText("Auto UV", nullptr, "Unwrapping the Part in the background; you can keep working.", kPath);
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##autouv"), ImVec2(-1, 0))) autoUv_->cancel->store(true);
    } else if (!m.hasUvs()) {
        ImGui::TextDisabled("%s", tr("No UVs: Auto UV makes them"));
    } else if (!hasTexture(m)) {
        ImGui::TextDisabled("%s", tr("UVs, no texture yet"));
    } else {
        const PaintTexture& t = *m.texture;
        ImGui::TextDisabled(tr(t.layers.empty() ? "%dx%d texture, %d layer" : "%dx%d texture, %d layers"), t.width, t.height,
                            int(t.layers.size()) + 1);
    }

    // (decimated, remeshed, undone to another mesh or unwrapped some other way: the hint is over)
    if (const auto& t = autoUvTooDetailed_; t.part != 0 && t.part == doc_.activePartInfo().id &&
                                            (t.triangles != m.triangleCount() || t.hadUvs != m.hasUvs()))
        autoUvTooDetailed_ = {};
    if (!autoUv_ && autoUvTooDetailed_.part != 0 && autoUvTooDetailed_.part == doc_.activePartInfo().id) {
        ImGui::TextWrapped("%s", tr("Auto UV stopped: this mesh is too detailed for it at this size. Nothing was lost, the mesh and its UVs are as before. Next: decimate a copy, unwrap that, and bake the detail onto it."));
        if (m.triangleCount() > kCopyTriangles) {
            if (ImGui::Button(tr("Decimate a copy"), ImVec2(-1, 0))) decimateCopyForAutoUv();
            ui::DelayedTooltip("Duplicates this Part and reduces the copy to 150,000 triangles. The original stays.");
        }
        if (ImGui::Button(tr("Run without time limit"), ImVec2(-1, 0))) startAutoUv(0, true, false, 0.0);
    }

    ui::ActionButton(*this, "texture.auto_uv", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "texture.show_uvs", ImVec2(-1, 0));
    ui::ActionButton(*this, "ui.uv_editor", ImVec2(-1, 0), ui::Look::IconLabel);

    ImGui::SetNextItemWidth(half);
    const int sizeLayers = doc_.mesh.texture ? int(doc_.mesh.texture->layers.size()) : 0;
    ui::TextureSizeCombo(
        "##texsize", &textureSizeChoice_, [sizeLayers](int size) { return textureSizeProblem(size, sizeLayers); },
        ui::kTextureSizeCount, [sizeLayers](int size) { return textureSizeNote(size, sizeLayers); });
    ui::HelpText("Texture size", nullptr,
                 "Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses "
                 "more memory (8K: 256 MB per layer).",
                 kPath);
    ImGui::SameLine();
    ui::ActionButton(*this, "texture.new", ImVec2(-1, 0));
    {
        ImGui::PushTextWrapPos(0.0f);
        // What the chosen big size is for and costs, on screen while it is chosen.
        if (const std::string note = textureSizeNote(kSizes[std::clamp(textureSizeChoice_, 0, kLastSize)], sizeLayers); !note.empty())
            ImGui::TextDisabled("%s", note.c_str());
        // Once a 16K stroke has been slow: what helps, for as long as the Part carries that texture.
        if (slowTextureHint_ && hasTexture(m) && std::max(m.texture->width, m.texture->height) >= kLargeTextureSize)
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "%s", textureSlowHint().c_str());
        ImGui::PopTextWrapPos();
    }

    if (hasTexture(m) && renderer_.textureRejected(doc_.meshKey(doc_.activePart))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "%s",
                           tr("This graphics chip rejected drawing the texture on the model. Painting still goes into the texture "
                              "(see it in the UV view or export it). Help > Copy log to clipboard shows what failed."));
        ImGui::PopTextWrapPos();
    } else if (hasTexture(m) && renderer_.textureNotShown(doc_.meshKey(doc_.activePart))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "%s",
                           tr("This graphics chip cannot show the texture on a model this dense. Painting still goes into the texture "
                              "(see it in the UV view or export it); lower the triangle count to see it on the model."));
        ImGui::PopTextWrapPos();
    }
    if (hasTexture(m)) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Paint into"));
        ImGui::SameLine();
        ImGui::PushID("paint_into_texture"); // (the panels share a tray: one ID scope each)
        ui::Segmented(*this, {"draw.paint_vertex", "draw.paint_texture"});
        ImGui::PopID();
    }
    ui::ActionButton(*this, "texture.from_vertexpaint", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "texture.to_vertexpaint", ImVec2(-1, 0));
    if (hasTexture(m) && m.hasColors()) ui::ActionButton(*this, "texture.ignore_vertex_color", ImVec2(-1, 0));
    ui::ActionButton(*this, "texture.import", ImVec2(half, 0));
    ImGui::SameLine();
    if (g_exportJob) {
        ImGui::ProgressBar(g_exportJob->progress->load(), ImVec2(half * 0.5f, 0));
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##texexport"), ImVec2(-1, 0))) g_exportJob->cancel->store(true);
    } else {
        ui::ActionButton(*this, "texture.export", ImVec2(-1, 0));
    }
    ui::ActionButton(*this, "texture.delete", ImVec2(half, 0));
    if (hasTexture(m)) {
        ImGui::SameLine();
        ImGui::Checkbox(tr("Show texture"), &renderSettings_.showTexture);
        ui::HelpAction(*this, "view.texture");
        perTriangleNote();
    }

    // UV view: the texture (or a dark square) with the UV layout over it, v = 0 at the bottom.
    if (showUvView_ && m.hasUvs()) {
        const float side = ImGui::GetContentRegionAvail().x;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const GLuint tex = hasTexture(m) ? renderer_.paintTexture(doc_.meshKey(doc_.activePart)) : 0;
        if (tex) dl->AddImage(ImTextureID(uintptr_t(tex)), p, ImVec2(p.x + side, p.y + side), ImVec2(0, 1), ImVec2(1, 0));
        else dl->AddRectFilled(p, ImVec2(p.x + side, p.y + side), IM_COL32(40, 40, 46, 255));
        const uint64_t key = (uint64_t(doc_.activePartInfo().id) << 40) ^ uint64_t(uintptr_t(m.uvs.data())) ^ m.uvs.size();
        if (key != uvLinesKey_) {
            uvLines_ = uvLayoutLines(m);
            uvLinesKey_ = key;
        }
        const size_t step = std::max<size_t>(1, uvLines_.size() / 2 / 150000) * 2; // cap what one frame draws
        const ImU32 col = tex ? IM_COL32(20, 20, 30, 150) : IM_COL32(150, 200, 255, 150);
        auto at = [&](const glm::vec2& uv) { return ImVec2(p.x + uv.x * side, p.y + (1.0f - uv.y) * side); };
        dl->PushClipRect(p, ImVec2(p.x + side, p.y + side), true);
        for (size_t i = 0; i + 1 < uvLines_.size(); i += step) dl->AddLine(at(uvLines_[i]), at(uvLines_[i + 1]), col, 1.0f);
        dl->PopClipRect();
        dl->AddRect(p, ImVec2(p.x + side, p.y + side), IM_COL32(90, 90, 100, 255));
        ImGui::Dummy(ImVec2(side, side));
        ui::HelpText("UV view", nullptr,
                     "The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; "
                     "the texture fills in here.",
                     kPath);
    }
    drawTextureChannelsContents(); // Material Channels: toggles, solo view, Export Maps (PanelPbr.cpp)
}

} // namespace sf
