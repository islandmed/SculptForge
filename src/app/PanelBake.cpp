// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bake sub-palette (Tool palette): bakes maps from a high-poly source (one Part, or every visible one but
// the active) onto the active Part's UVs (core/Bake.h): tangent-space normal, object-space normal,
// displacement, AO, cavity and colour, at 1K-8K with ray distances, anti-aliasing and padding. The bake runs
// on a worker thread on copies of the meshes, with progress and Cancel, and writes PNGs (and a float EXR for
// displacement) into the output folder. The tangent-space normal map then shows on the low-poly in the viewport
// (the Renderer's normal map shader), so people can check it next to the high-poly. A bake run from the
// console or a script (the bake command) shows its normal map too.
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Demo.h"
#include "app/Ui.h"
#include "app/TextureSizeCombo.h"

#include "core/Bake.h"
#include "core/Micro.h"
#include "core/Multires.h"

#include <IconsLucide.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <thread>

namespace sf {

namespace {

constexpr const char* kPath = "Tool > Bake";
constexpr const int* kSizes = ui::kTextureSizes; // 1K, 2K, 4K, 8K, 16K (opt-in)
constexpr int kLastSize = ui::kTextureSizeCount - 1;

std::string utf8(const std::filesystem::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

std::string safeName(std::string name) {
    for (char& c : name)
        if (std::strchr("/\\:*?\"<>|", c)) c = '_';
    return name.empty() ? std::string("bake") : name;
}

uint64_t uvHash(const Mesh& m) {
    uint64_t h = 1469598103934665603ull ^ m.uvs.size();
    const auto* b = reinterpret_cast<const uint8_t*>(m.uvs.data());
    const size_t n = m.uvs.size() * sizeof(glm::vec2);
    for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

std::string fileUrl(const std::string& path) {
    std::string p = path;
    for (char& c : p)
        if (c == '\\') c = '/';
    std::string url = p.rfind('/', 0) == 0 ? "file://" : "file:///";
    const char* hex = "0123456789ABCDEF";
    for (unsigned char c : p) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) url += char(c);
        else url += {'%', hex[c >> 4], hex[c & 15]};
    }
    return url;
}

// An integer slider drawn like ui::SliderInside (label inside, thin accent grab).
bool sliderInt(const char* id, int* v, int lo, int hi, const char* format) {
    float f = float(*v);
    if (!ui::SliderInside(id, &f, float(lo), float(hi), format)) return false;
    *v = std::clamp(int(std::lround(f)), lo, hi);
    return true;
}

} // namespace

struct BakeUiState {
    BakeSettings settings;
    int sizeChoice = 1;          // 2K
    uint32_t source = 0;         // Part id to bake from; 0 = every visible Part but the active one
    int levelSource = 0;         // 1: the active Part's top subdivision level onto its lowest, 2: its micro level
    char folder[1024] = "";      // empty = beside the last export / the project / <library>/Bakes
    bool exr = true;
    bool preview = true;         // show the baked normal map on the low-poly
    float frontPct = 2.0f, rearPct = 2.0f, aoDistancePct = 5.0f;

    struct Job {
        std::future<bool> done;
        std::shared_ptr<std::atomic<float>> progress;
        std::shared_ptr<std::atomic<bool>> cancel;
        std::shared_ptr<BakeResult> result;
        std::shared_ptr<std::string> error;
        std::shared_ptr<std::vector<std::string>> files;
        uint32_t part = 0;
        size_t triangles = 0;
        std::string folder;
        bool preview = true; // the bake is of the active Part as it is (no other level, no UDIM tiles)
        std::shared_ptr<int> tiles; // UDIM tiles baked (0: a plain bake)
    };
    std::unique_ptr<Job> job;

    // The last bake, shown on its Part while the mesh keeps its triangles and UVs.
    std::shared_ptr<const BakeResult> result;
    uint32_t part = 0;
    size_t triangles = 0;
    uint64_t uvKey = 0;
    const void* uvData = nullptr; // the UV array last checked against uvKey
    NormalMapView view;
    uint64_t serial = 0;
    std::vector<std::string> files;
    std::string writtenFolder; // where the last bake wrote its maps

    void show(uint32_t id, const Mesh& mesh, std::shared_ptr<const BakeResult> r, std::vector<std::string> written,
              std::string where) {
        result = std::move(r);
        part = id;
        triangles = mesh.triangleCount();
        uvKey = uvHash(mesh);
        uvData = mesh.uvs.data();
        files = std::move(written);
        writtenFolder = std::move(where);
        if (result && settings.autoDistance && result->diagonal > 0.0f) { // show what Auto measured
            frontPct = 100.0f * result->front / result->diagonal;
            rearPct = 100.0f * result->rear / result->diagonal;
        }
        view = NormalMapView();
        if (result && result->has(BakeMap::Normal)) {
            view.serial = ++serial;
            view.width = result->width;
            view.height = result->height;
            view.rgb = &result->normal;
            view.tangents = &result->tangents;
            view.flipGreen = result->flipGreen;
        }
    }
};

// File dialog answers arrive on another thread.
namespace {
std::mutex g_folderMutex;
std::string g_pickedFolder;
void SDLCALL onBakeFolder(void*, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (!files || !files[0]) return;
    std::lock_guard lock(g_folderMutex);
    g_pickedFolder = files[0];
}
} // namespace

const NormalMapView* App::bakeNormalMap(uint32_t id, const Mesh& mesh) {
    if (!bake_ || !bake_->preview || !bake_->result || bake_->part != id || !bake_->view.serial) return nullptr;
    BakeUiState& b = *bake_;
    if (mesh.triangleCount() != b.triangles || mesh.uvs.size() != b.result->tangents.size()) return nullptr;
    if (mesh.uvs.data() != b.uvData) { // the UV array moved (undo, a Part switch): same UVs?
        if (uvHash(mesh) != b.uvKey) return nullptr;
        b.uvData = mesh.uvs.data();
    }
    return &b.view;
}

bool App::bakeBusy() const { return bake_ && bake_->job; }

std::string App::bakedNormalMapFile(bool& directX) {
    if (!bake_ || !bake_->result || !bake_->view.serial) return {};
    for (int i = 0; i < doc_.partCount(); ++i) {
        const Part& st = doc_.parts[size_t(i)];
        if (st.id != bake_->part || !st.visible) continue;
        const Mesh& m = doc_.partMesh(i);
        if (m.triangleCount() != bake_->triangles || uvHash(m) != bake_->uvKey) return {};
        for (const std::string& f : bake_->files) {
            const std::string suffix = "_normal.png";
            if (f.size() >= suffix.size() && f.compare(f.size() - suffix.size(), suffix.size(), suffix) == 0 &&
                std::filesystem::exists(std::filesystem::path(std::u8string(f.begin(), f.end())))) {
                directX = bake_->result->flipGreen;
                return f;
            }
        }
    }
    return {};
}

double App::bakeTestValue(const std::string& name) {
    const BakeUiState* b = bake_.get();
    if (name == "bake_running") return b && b->job ? 1.0 : 0.0;
    if (name == "baked_maps") {
        int n = 0;
        for (int i = 0; b && b->result && i < kBakeMapCount; ++i) n += b->result->has(BakeMap(i));
        return n;
    }
    if (name == "bake_size") return b && b->result ? double(b->result->width) : 0.0;
    if (name == "bake_files") return b ? double(b->files.size()) : 0.0;
    if (name == "normal_map_preview") return bakeNormalMap(doc_.activePartInfo().id, displayedMesh()) ? 1.0 : 0.0;
    return std::numeric_limits<double>::quiet_NaN();
}

void App::registerBakeUiActions() {
    if (!bake_) bake_ = std::make_shared<BakeUiState>();
    auto add = [this](const char* id, const char* label, std::function<void()> run, std::function<bool()> checked,
                      std::function<bool()> enabled, const char* description, const char* command = "",
                      const char* icon = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = kPath;
        a.run = std::move(run);
        a.checked = std::move(checked);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    add("bake.run", "Bake", [this] { startBake(); }, nullptr,
        [this] { return !bake_->job && doc_.mesh.hasUvs() && (doc_.partCount() > 1 || bake_->levelSource); },
        "Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its "
        "UVs, in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) "
        "in the output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
        "bake");
    add("bake.again_suggested", "Bake Again with Suggested Distance", [this] {
            const BakeResult& r = *bake_->result;
            bake_->settings.autoDistance = false;
            bake_->frontPct = std::clamp(100.0f * r.suggestFront / r.diagonal, 0.1f, 20.0f);
            bake_->rearPct = std::clamp(100.0f * r.suggestRear / r.diagonal, 0.1f, 20.0f);
            startBake();
        },
        nullptr, [this] { return !bake_->job && bake_->result && bake_->result->hasSuggestion() && bake_->result->diagonal > 0.0f; },
        "Some texels of the last bake found no surface because the search distance was too short. Turn Auto distance "
        "off, set Front and Rear to the distances that reach the high-poly for them, and bake again.");
    add("bake.cancel", "Cancel Bake", [this] {
            if (bake_->job) bake_->job->cancel->store(true);
        },
        nullptr, [this] { return bake_->job != nullptr; }, "Stop the bake that is running. Nothing is written.");
    add("bake.preview", "Preview Normal Map", [this] { bake_->preview = !bake_->preview; },
        [this] { return bake_->preview; }, [this] { return bake_->result && bake_->result->has(BakeMap::Normal); },
        "Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
        "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.");
    add("bake.open_folder", "Open Folder", [this] {
            const std::string& dir = bake_->writtenFolder;
            if (!dir.empty() && !sf::dialogs::openUrl(fileUrl(dir).c_str())) status_ = "Couldn't open " + dir + ": " + SDL_GetError();
        },
        nullptr, [this] { return !bake_->writtenFolder.empty(); }, "Open the folder the last bake wrote its maps to.");
    add("bake.choose_folder", "Output Folder...",
        [this] { sf::dialogs::openFolder(onBakeFolder, nullptr, window_, nullptr, false); }, nullptr, nullptr,
        "Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, "
        "else Bakes in your library folder.",
        "", ICON_LC_FOLDER_OPEN);
    // A bake run as a command (console, scripts, UI tests) shows its normal map too.
    setBakeListener([this](const Document& doc, std::shared_ptr<const BakeResult> r, const std::vector<std::string>& files) {
        const std::string folder = files.empty() ? std::string() : utf8(std::filesystem::path(std::u8string(files[0].begin(), files[0].end())).parent_path());
        bake_->show(doc.activePartInfo().id, doc.mesh, std::move(r), files, folder);
    });
}

void App::startBake() {
    BakeUiState& b = *bake_;
    if (b.job) return;
    // Source: the active Part's own levels, or other Parts (the chosen one, or every visible Part but this one).
    auto low = std::make_shared<Mesh>();
    auto sources = std::make_shared<std::vector<Mesh>>();
    std::vector<int> idx;
    std::string err;
    if (b.levelSource) {
        Mesh high;
        if (!bakeLevelSources(doc_.mesh, b.levelSource == 1 ? "subdivision" : "micro", *low, high, err)) {
            status_ = err;
            return;
        }
        sources->push_back(std::move(high));
    } else {
        if (!doc_.mesh.hasUvs()) {
            status_ = "Bake needs UVs on this Part (the low-poly): Tool > Texture Image > Auto UV";
            return;
        }
        std::string source = "all";
        for (int i = 0; i < doc_.partCount(); ++i)
            if (b.source && doc_.parts[size_t(i)].id == b.source) source = doc_.parts[size_t(i)].name;
        if (!bakeSourceParts(doc_, source, idx, err)) {
            status_ = err;
            return;
        }
    }
    if (doc_.sculptor.strokeActive()) endStroke();
    BakeSettings st = b.settings;
    st.size = kSizes[std::clamp(b.sizeChoice, 0, kLastSize)];
    st.front = b.frontPct / 100.0f;
    st.rear = b.rearPct / 100.0f;
    st.aoDistance = b.aoDistancePct / 100.0f;
    if (!st.maps) {
        status_ = "Tick at least one map to bake";
        return;
    }
    // Where the maps go.
    std::string folder = b.folder;
    if (folder.empty()) folder = lastExportFolder_;
    if (folder.empty() && !doc_.path.empty()) folder = defaultBakeFolder(doc_);
    if (folder.empty() && !library_.user.empty()) folder = library_.user + "/Bakes";
    if (folder.empty()) folder = utf8(std::filesystem::temp_directory_path() / "SculptForge Bakes");

    auto job = std::make_unique<BakeUiState::Job>();
    job->progress = std::make_shared<std::atomic<float>>(0.0f);
    job->cancel = std::make_shared<std::atomic<bool>>(false);
    job->result = std::make_shared<BakeResult>();
    job->error = std::make_shared<std::string>();
    job->files = std::make_shared<std::vector<std::string>>();
    job->part = doc_.activePartInfo().id;
    job->triangles = doc_.mesh.triangleCount();
    job->folder = folder;
    // The worker bakes copies, so sculpting can go on meanwhile.
    if (!b.levelSource) {
        *low = doc_.mesh;
        for (int i : idx) sources->push_back(doc_.partMesh(i));
    }
    job->preview = !b.levelSource && udimTiles(*low).empty();
    job->tiles = std::make_shared<int>(0);
    std::promise<bool> promise;
    job->done = promise.get_future();
    std::thread([promise = std::move(promise), low, sources, st, folder, name = safeName(doc_.activePartInfo().name),
                 exr = b.exr, progress = job->progress, cancel = job->cancel, result = job->result, error = job->error,
                 files = job->files, tiles = job->tiles]() mutable {
        std::vector<const Mesh*> src;
        for (const Mesh& m : *sources) src.push_back(&m);
        std::vector<BakeResult> results;
        bool ok = bakeMapsUdim(*low, src, st, results, *error, [&](float f) {
            progress->store(f);
            return !cancel->load();
        });
        for (size_t i = 0; ok && i < results.size(); ++i) {
            std::vector<std::string> written;
            ok = saveBakeMaps(results[i], folder, name, exr, written, *error, [&](float) { return !cancel->load(); }); // (Cancel works while the files are written too)
            files->insert(files->end(), written.begin(), written.end());
        }
        if (ok) {
            *tiles = results.size() > 1 || results.front().udim ? int(results.size()) : 0;
            *result = std::move(results.front());
        }
        promise.set_value(ok);
    }).detach();
    b.job = std::move(job);
    status_ = b.levelSource ? "Baking " + std::to_string(st.size) + " maps from the " +
                                  (b.levelSource == 1 ? "top subdivision level" : "micro level") + "..."
                            : "Baking " + std::to_string(st.size) + " maps from " + std::to_string(idx.size()) + " Part" +
                                  (idx.size() == 1 ? "" : "s") + "...";
}

void App::pollBake() {
    if (!bake_) return;
    BakeUiState& b = *bake_;
    {
        std::lock_guard lock(g_folderMutex);
        if (!g_pickedFolder.empty()) {
            std::snprintf(b.folder, sizeof b.folder, "%s", g_pickedFolder.c_str());
            g_pickedFolder.clear();
        }
    }
    if (!b.job) return;
    if (b.job->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        status_ = "Baking: " + std::to_string(int(b.job->progress->load() * 100.0f)) + "%";
        return;
    }
    const std::unique_ptr<BakeUiState::Job> job = std::move(b.job);
    if (!job->done.get()) {
        status_ = *job->error == "Cancelled" ? std::string("Bake cancelled") : "Bake failed: " + *job->error;
        return;
    }
    int index = -1;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (doc_.parts[size_t(i)].id == job->part) index = i;
    if (job->preview && index >= 0 && doc_.partMesh(index).triangleCount() == job->triangles)
        b.show(job->part, doc_.partMesh(index), job->result, *job->files, job->folder);
    else
        b.files = *job->files, b.writtenFolder = job->folder;
    status_ = bakeSummary(*job->result) + (*job->tiles ? " (" + std::to_string(*job->tiles) + " UDIM tiles)" : std::string()) +
              ". Saved to " + job->folder;
}

void App::drawBakeContents() {
    BakeUiState& b = *bake_;
    const Mesh& m = doc_.mesh;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float x0 = ImGui::GetCursorPosX(); // line start, inside the section indent
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;

    // What the maps go onto.
    if (!m.hasUvs()) {
        ImGui::TextDisabled("%s", tr("No UVs: Tool > Texture Image > Auto UV"));
    } else {
        ImGui::TextDisabled(tr("Onto %s (%zu tris, UVs)"), doc_.activePartInfo().name.c_str(), m.triangleCount());
    }
    ui::HelpText("Low-poly", nullptr,
                 "Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or "
                 "from Auto UV in Tool > Texture Image), and keep the high-poly Part(s) visible.",
                 kPath);

    // Source.
    std::string current = "All visible Parts";
    bool found = false;
    for (int i = 0; i < doc_.partCount(); ++i)
        if (b.source && doc_.parts[size_t(i)].id == b.source && i != doc_.activePart) {
            current = doc_.parts[size_t(i)].name;
            found = true;
        }
    if (!found) b.source = 0;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Source"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    const bool hasLevels = subdivLevelCount(m) >= 2, hasMicroLevel = hasMicro(m);
    if (b.levelSource == 1 && !hasLevels) b.levelSource = 0;
    if (b.levelSource == 2 && !hasMicroLevel) b.levelSource = 0;
    if (b.levelSource == 1) current = "Own top subdivision level";
    if (b.levelSource == 2) current = "Own micro level";
    if (ImGui::BeginCombo("##bakesource", current.c_str())) {
        if (hasLevels && ImGui::Selectable(tr("Own top subdivision level##level"), b.levelSource == 1)) b.levelSource = 1, b.source = 0;
        if (hasMicroLevel && ImGui::Selectable(tr("Own micro level##micro"), b.levelSource == 2)) b.levelSource = 2, b.source = 0;
        if (ImGui::Selectable(tr("All visible Parts"), b.source == 0 && !b.levelSource)) b.source = 0, b.levelSource = 0;
        for (int i = 0; i < doc_.partCount(); ++i) {
            if (i == doc_.activePart) continue;
            const Part& st = doc_.parts[size_t(i)];
            ImGui::PushID(int(st.id));
            if (ImGui::Selectable(st.name.c_str(), b.source == st.id && !b.levelSource)) b.source = st.id, b.levelSource = 0;
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ui::HelpText("Source", nullptr,
                 "The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), "
                 "or this Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its "
                 "base. Hidden faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
                 kPath);

    // Maps, two columns.
    static const char* kMapHelp[kBakeMapCount] = {
        "Tangent-space normal map (MikkTSpace tangents, as Blender, Unreal, Unity and Godot compute them). Shown on "
        "the model after baking.",
        "Object-space normal map: the high-poly's normals in model space (no tangents).",
        "Distance from the low-poly to the high-poly along its normal: a 16-bit PNG with mid-grey = 0 (the scale is "
        "reported when the bake finishes) and a 32-bit EXR in world units.",
        "Ambient occlusion: how much of the sky each point of the high-poly sees. Darker in creases and folds.",
        "Cavity: the high-poly's fine surface curvature. Mid-grey on smooth surfaces, dark in cracks, light on ridges.",
        "Colour transfer: the source's vertex paint, or its painted texture.",
        "Curvature: the high-poly's surface bend at the radius below: mid-grey flat, bright on convex edges, dark in "
        "concave ones. Drives edge wear.",
        "Thickness: how far rays travel through the high-poly before leaving it. Dark where it is thin (ears, fins, "
        "edges). Drives subsurface and translucency.",
        "Position: each point's place in the bounding box as colour, 16-bit. Drives gradients and noise that ignore "
        "UV seams.",
        "ID: a flat colour per face group of the high-poly, for selecting areas in other programs.",
    };
    for (int i = 0; i < kBakeMapCount; ++i) {
        if (i % 2) {
            ImGui::SameLine();
            ImGui::SetCursorPosX(x0 + half + style.ItemSpacing.x); // the right column, inside the section indent
        }
        bool on = (b.settings.maps & (1u << i)) != 0;
        if (ImGui::Checkbox(bakeMapLabel(BakeMap(i)), &on)) b.settings.maps = on ? b.settings.maps | (1u << i) : b.settings.maps & ~(1u << i);
        ui::HelpText(bakeMapLabel(BakeMap(i)), nullptr, kMapHelp[i], kPath);
    }

    // Size and anti-aliasing.
    ImGui::SetNextItemWidth(half);
    ui::TextureSizeCombo("##bakesize", &b.sizeChoice, [this, &b](int size) { return bakeSizeProblem(size, b.settings.maps); });
    ui::HelpText("Map size", nullptr,
                 "Width and height of the maps: 1K, 2K (the default), 4K, 8K or 16K. Bake time and memory grow with the area "
                 "(an 8K bake holds about 200 MB per map while it runs; 16K is four times that and only offered where the "
                 "memory fits).",
                 kPath);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    sliderInt("##bakeaa", &b.settings.samples, 1, 4, "AA %.0fx");
    ui::HelpText("Anti-aliasing", nullptr,
                 "Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs "
                 "16 rays per texel.",
                 kPath);

    // Ray distances.
    ImGui::Checkbox(tr("Auto distance"), &b.settings.autoDistance);
    ui::HelpText("Auto distance", nullptr,
                 "Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just "
                 "that far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
                 kPath);
    ImGui::BeginDisabled(b.settings.autoDistance);
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##bakefront", &b.frontPct, 0.1f, 20.0f, "Front %.1f%%", ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Max Frontal Distance", nullptr,
                 "How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box "
                 "diagonal). Raise it when details that stick out come out flat or missing.",
                 kPath);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##bakerear", &b.rearPct, 0.1f, 20.0f, "Rear %.1f%%", ImGuiSliderFlags_Logarithmic);
    ui::HelpText("Max Rear Distance", nullptr,
                 "How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail "
                 "is missing; lower it when rays reach the far side of thin parts.",
                 kPath);
    ImGui::EndDisabled();

    ImGui::SetNextItemWidth(half);
    sliderInt("##bakepad", &b.settings.padding, 0, 32, "Padding %.0f px");
    ui::HelpText("Padding", nullptr,
                 "Texels filled around each UV island with the island's edge colours, so seams don't show once the maps "
                 "are mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
                 kPath);
    ImGui::SameLine();
    const char* greens[] = {tr("OpenGL (Y+)"), tr("DirectX (Y-)")};
    int green = b.settings.flipGreen ? 1 : 0;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##bakegreen", &green, greens, 2)) b.settings.flipGreen = green == 1;
    ui::HelpText("Normal map convention", nullptr,
                 "OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
                 "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
                 kPath);

    if (b.settings.maps & bakeBit(BakeMap::AmbientOcclusion)) {
        ImGui::SetNextItemWidth(half);
        sliderInt("##bakeaorays", &b.settings.aoRays, 8, 256, "AO rays %.0f");
        ui::HelpText("AO rays", nullptr, "Rays per texel for ambient occlusion: more is smoother and slower.", kPath);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##bakeaodist", &b.aoDistancePct, 0.5f, 50.0f, "AO reach %.1f%%", ImGuiSliderFlags_Logarithmic);
        ui::HelpText("AO reach", nullptr,
                     "How far away geometry still occludes, as a percentage of the model's size. Short: only creases "
                     "darken. Long: whole cavities and the insides of shapes darken too.",
                     kPath);
    }

    // Output.
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - style.ItemSpacing.x);
    ImGui::InputTextWithHint("##bakefolder", tr(lastExportFolder_.empty() ? "Output folder (default: project / library)"
                                                                       : "Output folder (default: last export's)"),
                             b.folder, sizeof b.folder);
    ui::HelpText("Output folder", nullptr,
                 "Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. "
                 "Empty: beside your last export, else the project's folder, else Bakes in your library folder.",
                 kPath);
    ImGui::SameLine();
    ui::ActionButton(*this, "bake.choose_folder", ImVec2(ImGui::GetFrameHeight(), 0), ui::Look::Icon);
    ImGui::Checkbox(tr("EXR displacement"), &b.exr);
    ui::HelpText("EXR displacement", nullptr,
                 "Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real "
                 "distances). The 16-bit PNG is always written.",
                 kPath);

    // Bake / progress.
    if (b.job) {
        ImGui::ProgressBar(b.job->progress->load(), ImVec2(half, 0), tr("Baking..."));
        ui::HelpText("Baking", nullptr, "Baking on every core in the background; you can keep working.", kPath);
        ImGui::SameLine();
        ui::ActionButton(*this, "bake.cancel", ImVec2(-1, 0));
    } else {
        ui::ActionButton(*this, "bake.run", ImVec2(-1, 0));
    }

    // The last bake.
    if (b.result) {
        const BakeResult& r = *b.result;
        ImGui::TextDisabled(tr("%dx%d in %.1f s from %zu tris"), r.width, r.height, r.seconds, r.sourceTriangles);
        if (r.has(BakeMap::Displacement))
            ImGui::TextDisabled(tr("Displacement: mid-grey = 0, white = +%.4g"), double(r.displacementScale));
        if (r.autoDistance && r.diagonal > 0.0f)
            ImGui::TextDisabled(tr("Auto distance: Front %.1f%%, Rear %.1f%%"), double(100.0f * r.front / r.diagonal),
                                double(100.0f * r.rear / r.diagonal));
        if (r.missRatio() >= BakeResult::kMissWarn) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(ui::color::danger));
            if (r.hasSuggestion() && r.diagonal > 0.0f)
                ImGui::TextWrapped(tr("%.1f%% of the map found no surface: raise the search distance to Front %.1f%%, Rear %.1f%%"),
                                   double(100.0f * r.missRatio()), double(100.0f * r.suggestFront / r.diagonal),
                                   double(100.0f * r.suggestRear / r.diagonal));
            else
                ImGui::TextWrapped(tr("%.1f%% of texels found no surface: raise Front / Rear"), double(100.0f * r.missRatio()));
            ImGui::PopStyleColor();
            if (r.hasSuggestion()) ui::ActionButton(*this, "bake.again_suggested", ImVec2(-1, 0));
        }
        ImGui::Checkbox(tr("Preview Normal Map"), &b.preview);
        ui::HelpAction(*this, "bake.preview");
        ImGui::SameLine();
        ui::ActionButton(*this, "bake.open_folder", ImVec2(-1, 0));
    }
}

} // namespace sf
