// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge Notes (core/ReviewPack.h): File > Export Forge Notes... writes the offline page a client marks up (no server,
// no account: the studio sends or hosts the folder); File > Import Forge Notes... shows the forge-notes.json that
// comes back as an overlay on the viewport (pen lines, arrows, circles, text, numbered pins) and the Forge Notes
// panel: its saved views (a click flies there), the pins with their comment threads and Resolved, and Play notes,
// which flies from view to view like a presentation (arrow keys step, Space pauses, Esc stops). The overlay never
// touches the mesh. Every text from the file is shown as text: TextUnformatted, "%s" or AddText, never a format.
#include "app/App.h"
#include "app/I18n.h"
#include "app/NativeDialog.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Parts.h"
#include "core/Utf8Path.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstring>
#include <filesystem>
#include <limits>

namespace sf {
namespace {

namespace fs = std::filesystem;
constexpr const char* kPath = "File > Import / Export";
constexpr float kPi = 3.14159265358979f;
constexpr int kStills = 6, kStillSize = 640;
constexpr float kStopSeconds = 5.0f; // Play notes: each stop's time before the next
const ImVec4 kWarning(0.94f, 0.72f, 0.30f, 1.0f);

ImU32 markColor(uint32_t rgb, float alpha) {
    return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, int(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
}

float easeInOut(float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    return k < 0.5f ? 2.0f * k * k : 1.0f - std::pow(-2.0f * k + 2.0f, 2.0f) / 2.0f;
}

// The page's camera to ours: the page's eye sits at target + distance * (sin yaw cos pitch, sin pitch, cos yaw cos
// pitch); Camera::position is target + R_y(yaw) R_x(pitch) (0, 0, distance), whose y is -sin(pitch).
float appPitch(float pagePitch) { return -pagePitch; }

void copyText(char* dst, size_t size, const std::string& src) {
    const size_t n = std::min(size - 1, src.size());
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

bool contains(const std::vector<std::string>& ids, const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

std::string kindLabel(ReviewMark::Kind k) {
    switch (k) {
    case ReviewMark::Kind::Arrow: return tr("Arrow");
    case ReviewMark::Kind::Circle: return tr("Circle");
    case ReviewMark::Kind::Text: return tr("Text");
    default: return tr("Pen");
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Export
// ---------------------------------------------------------------------------

void App::openForgeNotesExport() {
    ForgeNotesUi& f = forgeNotes_;
    if (!f.title[0]) copyText(f.title, sizeof f.title, doc_.assetName());
    f.exportOpen = true;
}

void App::drawForgeNotesExport() {
    ForgeNotesUi& f = forgeNotes_;
    if (!f.exportOpen) return;
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(520 * s, vp->WorkSize.x - 40), 0), ImGuiCond_Appearing);
    bool open = true;
    if (!ImGui::Begin(tr("Export Forge Notes"), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        f.exportOpen = open;
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(tr("One page your client opens in any browser, offline, with nothing to install. They draw on the "
                              "model, add arrows, circles, notes and pins, save views, and send you back forge-notes.json."));
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    const float field = -130 * s;
    ImGui::SetNextItemWidth(field);
    ImGui::InputText(tr("Title##forgenotes"), f.title, sizeof f.title);
    ImGui::SetNextItemWidth(field);
    ImGui::InputText(tr("Artist or studio##forgenotes"), f.artist, sizeof f.artist);
    ui::HelpText("Artist or studio", nullptr, "Shown in the page's header next to the title.", kPath);
    if (ImGui::Button(f.logoPath.empty() ? tr("Logo...##forgenotes") : tr("Change logo...##forgenotes"))) {
        static const SDL_DialogFileFilter filters[] = {{"Images", "png;jpg;jpeg;webp;bmp;tga"}, {"All files", "*"}};
        sf::dialogs::openFile(
            [](void* user, const char* const* files, int) {
                wakeMainLoop();
                if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::ForgeNotesLogo, files[0]);
            },
            this, window_, filters, 2, nullptr, false);
    }
    ui::HelpText("Logo", nullptr, "Your logo in the page's header (made at most 256 pixels; only the picture goes in).", kPath);
    if (!f.logoPath.empty()) {
        ImGui::SameLine();
        ImGui::TextUnformatted(fileNameUtf8(f.logoPath).c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Remove##forgenotes.logo"))) f.logoPath.clear();
    }
    ImGui::InputTextMultiline(tr("##forgenotes.notes"), f.notes, sizeof f.notes, ImVec2(-1, 90 * s));
    ui::HelpText("Notes", nullptr, "What you want the client to look at. The page shows it under Notes.", kPath);
    ImGui::SetNextItemWidth(field);
    ImGui::SliderInt(tr("Preview (thousand triangles)##forgenotes"), &f.previewK, 20, 500);
    ui::HelpText("Preview", nullptr,
                 "The model in the page: every visible Part decimated to its share of this. More shows finer detail; "
                 "less opens faster on a phone and makes a smaller file.",
                 kPath);
    const char* looks[] = {tr("Clay"), tr("Lit"), tr("Gold")};
    ImGui::SetNextItemWidth(field);
    ImGui::Combo(tr("Look##forgenotes"), &f.look, looks, 3);
    ui::HelpText("Look", nullptr, "How the page shows the model at first; your client can switch. Vertex paint shows in every look.", kPath);
    ui::Checkbox(tr("Turntable stills##forgenotes"), &f.stills);
    ui::HelpText("Turntable stills", nullptr, "Six pictures around the model, rendered as the viewport shows it.", kPath);
    // Before / after: an earlier version the client can wipe to.
    if (ImGui::Button(f.comparePath.empty() ? tr("Before / after...##forgenotes") : tr("Change earlier version...##forgenotes"))) {
        static const SDL_DialogFileFilter filters[] = {{"Models and projects", "glb;gltf;obj;fbx;sfproj"}, {"All files", "*"}};
        sf::dialogs::openFile(
            [](void* user, const char* const* files, int) {
                wakeMainLoop();
                if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::ForgeNotesCompare, files[0]);
            },
            this, window_, filters, 2, nullptr, false);
    }
    ui::HelpText("Before / after", nullptr,
                 "Add an earlier version (a model, a project, or an earlier Forge Notes folder's model_preview.glb): the "
                 "client drags a line across the model to compare it with this one.",
                 kPath);
    if (!f.comparePath.empty()) {
        ImGui::SameLine();
        ImGui::TextUnformatted(fileNameUtf8(f.comparePath).c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Remove##forgenotes.compare"))) f.comparePath.clear();
        ImGui::SetNextItemWidth(field);
        ImGui::InputTextWithHint(tr("Its name##forgenotes"), tr("Before"), f.compareLabel, sizeof f.compareLabel);
    }
    ui::Checkbox(tr("Include the full-resolution model##forgenotes"), &f.fullModel);
    ui::HelpText("Include the full-resolution model", nullptr,
                 "Also writes model_full.glb: your full-resolution mesh, which anyone with the folder can download. "
                 "Off: the client only gets the preview.",
                 kPath);
    // The page's size: float32 positions (a vertex per two triangles) and uint32 triangles, base64, plus the stills.
    const double tris = double(f.previewK) * 1000.0;
    const double modelTris = tris * (f.comparePath.empty() ? 1.0 : 1.5); // (the earlier version gets half)
    const double mb = (modelTris * 0.5 * 12.0 + modelTris * 12.0) * 4.0 / 3.0 / 1e6 + (f.stills ? kStills * 0.08 : 0.0) + 0.1;
    char size[96];
    std::snprintf(size, sizeof size, tr("notes.html: about %.0f MB"), std::max(1.0, mb));
    ImGui::TextDisabled("%s", size);
    if (mb > 25.0) {
        ImGui::SameLine();
        ImGui::TextColored(kWarning, "%s", tr("(too big for most email)"));
    }
    ImGui::Separator();
    const bool any = !visiblePartObjects(doc_, false, uiPrefs_.exportActivePartOnly).empty();
    ImGui::BeginDisabled(!any);
    if (ImGui::Button(tr("Choose folder and export..."), ImVec2(-1, 0))) {
        sf::dialogs::openFolder(
            [](void* user, const char* const* files, int) {
                wakeMainLoop();
                if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::ExportForgeNotes, files[0]);
            },
            this, window_, f.lastFolder.empty() ? nullptr : f.lastFolder.c_str(), false);
    }
    ImGui::EndDisabled();
    if (!f.lastPage.empty()) {
        ImGui::TextDisabled("%s", tr("Last written:"));
        ImGui::SameLine();
        ImGui::TextUnformatted(fileNameUtf8(fs::path(pathFromUtf8(f.lastPage)).parent_path().string()).c_str());
        if (ImGui::Button(tr("Open the page"))) sf::dialogs::openUrl(("file://" + f.lastPage).c_str());
        ImGui::SameLine();
        if (ImGui::Button(tr("Show the folder"))) sf::dialogs::openUrl(("file://" + f.lastFolder).c_str());
    }
    ImGui::End();
    f.exportOpen = open;
}

void App::exportForgeNotesTo(const std::string& folder) {
    ForgeNotesUi& f = forgeNotes_;
    std::error_code ec;
    const fs::path dir = pathFromUtf8(folder);
    fs::create_directories(dir / "stills", ec);
    // Stills first (the core command embeds what it finds): the viewport's look, a slow turn around the model.
    for (int i = 0; i < 64; ++i) {
        char name[32];
        for (const char* ext : {"png", "jpg"}) {
            std::snprintf(name, sizeof name, "turntable_%02d.%s", i, ext);
            fs::remove(dir / "stills" / name, ec); // an older pack's
        }
    }
    if (f.stills) {
        Camera cam = camera_;
        cam.frame(sceneBounds());
        cam.aspect = 1.0f;
        cam.roll = 0.0f;
        cam.ortho = false;
        cam.shift = glm::vec2(0.0f);
        cam.pitch = -glm::radians(12.0f);
        for (int i = 0; i < kStills; ++i) {
            cam.yaw = camera_.yaw + 2.0f * kPi * float(i) / float(kStills);
            Image img;
            std::string err;
            char name[32];
            std::snprintf(name, sizeof name, "turntable_%02d.jpg", i);
            if (!aiRenderView(cam, kStillSize, kStillSize, img, err, &renderSettings_) ||
                !img.saveJpg(pathToUtf8(dir / "stills" / name), 88, err)) {
                SDL_Log("Forge Notes still %d: %s", i, err.c_str());
                break;
            }
        }
    }
    runCommand("export_forge_notes", {{"folder", folder},
                                      {"title", std::string(f.title)},
                                      {"artist", std::string(f.artist)},
                                      {"logo", f.logoPath},
                                      {"notes", std::string(f.notes)},
                                      {"preview_triangles", double(f.previewK) * 1000.0},
                                      {"full_model", f.fullModel},
                                      {"only_active", uiPrefs_.exportActivePartOnly},
                                      {"compare", f.comparePath},
                                      {"look", std::string(f.look == 1 ? "lit" : f.look == 2 ? "gold" : "clay")},
                                      {"compare_label", std::string(f.compareLabel)}});
    if (lastCommandOk_) {
        f.lastFolder = folder;
        f.lastPage = pathToUtf8(dir / "notes.html");
    }
}

// ---------------------------------------------------------------------------
// Import and the panel
// ---------------------------------------------------------------------------

void App::importForgeNotes(const std::string& path) {
    ForgeNotesUi& f = forgeNotes_;
    ReviewFeedback fb;
    std::string err;
    size_t skipped = 0;
    if (!loadReviewFeedback(path, fb, err, &skipped)) {
        status_ = "Forge Notes: " + err;
        lastCommandOk_ = false;
        return;
    }
    playForgeNotes(false);
    f.fb = std::move(fb);
    f.path = path;
    f.skipped = skipped;
    f.loaded = f.show = f.windowOpen = true;
    f.dirty = false;
    f.selectedPin = -1;
    f.focus.clear();
    f.visView = glm::mat4(0.0f);
    lastCommandOk_ = true;
    status_ = "Forge Notes from " + reviewLabel(f.fb.reviewer.empty() ? std::string("a reviewer") : f.fb.reviewer, 40) + ": " +
              std::to_string(f.fb.views.size()) + " views, " + std::to_string(f.fb.pins.size()) + " pins, " +
              std::to_string(f.fb.marks.size()) + " marks" + (skipped ? " (" + std::to_string(skipped) + " unreadable items skipped)" : "");
}

void App::drawForgeNotesWindow() {
    ForgeNotesUi& f = forgeNotes_;
    if (!f.loaded || !f.windowOpen) return;
    const float s = uiScale_;
    // Inside the viewport's top right corner (not over a tray), as tall as what it lists, at most most of the view.
    const CanvasRect cr = canvasRect();
    ImGui::SetNextWindowPos(ImVec2(cr.x + cr.w - 16 * s, cr.y + 48 * s), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(300 * s, 0), ImVec2(380 * s, std::max(200.0f * s, cr.h * 0.7f)));
    bool open = true;
    if (!ImGui::Begin(tr("Forge Notes"), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        f.windowOpen = open;
        return;
    }
    const ReviewFeedback& fb = f.fb;
    if (!fb.reviewer.empty()) {
        ImGui::TextDisabled("%s", tr("From"));
        ImGui::SameLine();
        ImGui::TextUnformatted(reviewLabel(fb.reviewer, 60).c_str());
    }
    if (!fb.title.empty()) {
        ImGui::TextDisabled("%s", tr("On"));
        ImGui::SameLine();
        ImGui::TextUnformatted(reviewLabel(fb.title, 80).c_str());
    }
    ui::Checkbox(tr("Show on the model##forgenotes"), &f.show);
    ImGui::SameLine();
    if (ImGui::Button(f.playing ? tr("Stop") : tr("Play notes"))) playForgeNotes(!f.playing);
    ui::HelpText("Play notes", nullptr,
                 "Flies from note to note like a presentation: each saved view, then the pins outside them. Right and Left "
                 "arrows step, Space pauses, Esc stops.",
                 kPath);
    if (f.dirty) {
        ImGui::SameLine();
        if (ImGui::Button(tr("Save"))) {
            std::string err;
            if (saveReviewFeedback(f.path, fb, err)) {
                f.dirty = false;
                status_ = "Saved " + fileNameUtf8(f.path);
            } else status_ = "Forge Notes: " + err;
        }
        ui::HelpText("Save", nullptr, "Writes what you marked Resolved back into the notes file.", kPath);
    }
    if (f.skipped) ImGui::TextColored(kWarning, tr("%zu unreadable items were skipped"), f.skipped);

    if (!fb.views.empty() && ImGui::CollapsingHeader(tr("Views"), ImGuiTreeNodeFlags_DefaultOpen)) {
        for (size_t i = 0; i < fb.views.size(); ++i) {
            const ReviewView& v = fb.views[i];
            ImGui::PushID(int(i));
            const std::string label = reviewLabel(v.name.empty() ? "View " + std::to_string(i + 1) : v.name, 60);
            const bool current = f.playing && f.stop == int(i);
            if (ImGui::Selectable(("##view" + std::to_string(i)).c_str(), current)) {
                if (f.playing) forgeNotesShowStop(int(i));
                else {
                    f.focus = v.marks;
                    f.focus.insert(f.focus.end(), v.pins.begin(), v.pins.end());
                    forgeNotesFly(v.target, v.yaw, appPitch(v.pitch), v.distance, v.fovY);
                }
            }
            ImGui::SameLine(0, 0);
            ImGui::TextUnformatted(label.c_str());
            if (!v.author.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", reviewLabel(v.author, 40).c_str());
            }
            ImGui::PopID();
        }
        if (!f.focus.empty() && !f.playing && ImGui::SmallButton(tr("Show all markup"))) f.focus.clear();
    }
    if (!fb.pins.empty() && ImGui::CollapsingHeader(tr("Pins"), ImGuiTreeNodeFlags_DefaultOpen)) {
        for (size_t i = 0; i < f.fb.pins.size(); ++i) {
            ReviewPin& pin = f.fb.pins[i];
            ImGui::PushID(int(i) + 100000);
            if (ImGui::Checkbox("##resolved", &pin.resolved)) f.dirty = true;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Resolved"));
            ImGui::SameLine();
            const std::string head = std::to_string(i + 1) + ". " +
                                     (pin.thread.empty() ? std::string(tr("(no comment)")) : reviewLabel(pin.thread.front().text, 48));
            const bool openNode = ImGui::TreeNodeEx("##pin", f.selectedPin == int(i) ? ImGuiTreeNodeFlags_DefaultOpen : 0, "%s", head.c_str());
            if (ImGui::IsItemClicked()) {
                f.selectedPin = int(i);
                forgeNotesFlyToPoint(pin.position);
            }
            if (openNode) {
                ImGui::PushTextWrapPos(0.0f);
                for (const ReviewComment& c : pin.thread) {
                    ImGui::TextDisabled("%s  %s", reviewLabel(c.author, 40).c_str(), reviewLabel(c.created, 20).c_str());
                    ImGui::TextUnformatted(c.text.c_str());
                }
                ImGui::PopTextWrapPos();
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
    if (!fb.marks.empty() && ImGui::CollapsingHeader(tr("Markup"))) {
        for (size_t i = 0; i < fb.marks.size(); ++i) {
            const ReviewMark& m = fb.marks[i];
            ImGui::PushID(int(i) + 200000);
            ImGui::ColorButton("##c", ImGui::ColorConvertU32ToFloat4(markColor(m.color, 1.0f)), ImGuiColorEditFlags_NoTooltip,
                               ImVec2(10 * s, 10 * s));
            ImGui::SameLine();
            const std::string line = kindLabel(m.kind) + (m.author.empty() ? "" : "  " + reviewLabel(m.author, 40)) +
                                     (m.kind == ReviewMark::Kind::Text ? ": " + reviewLabel(m.text, 60) : "");
            if (ImGui::Selectable(line.c_str())) forgeNotesFlyToPoint(m.points[m.points.size() / 2]);
            ImGui::PopID();
        }
    }
    ImGui::Separator();
    if (ImGui::Button(tr("Close notes"))) {
        playForgeNotes(false);
        f.loaded = false;
        f.fb = {};
    }
    ImGui::End();
    f.windowOpen = open;
}

// ---------------------------------------------------------------------------
// Camera flights and Play notes
// ---------------------------------------------------------------------------

void App::forgeNotesFly(const glm::vec3& target, float yaw, float pitch, float distance, float fovY) {
    ForgeNotesUi::Fly& fl = forgeNotes_.fly;
    cancelCameraMove();
    camera_.roll = 0.0f;
    camera_.ortho = false;
    fl.target0 = camera_.target;
    fl.yaw0 = camera_.yaw;
    fl.pitch0 = camera_.pitch;
    fl.dist0 = camera_.distance;
    fl.fov0 = camera_.fovY;
    fl.target1 = target;
    fl.yaw1 = camera_.yaw + std::remainder(yaw - camera_.yaw, 2.0f * kPi); // the short way round
    fl.pitch1 = std::clamp(pitch, -1.55f, 1.55f);
    fl.dist1 = std::clamp(distance, 1e-4f, 1e6f);
    fl.fov1 = std::clamp(fovY, glm::radians(10.0f), glm::radians(100.0f)); // a view from any lens, without fisheye
    fl.t = 0.0f;
    fl.seconds = uiPrefs_.reduceMotion ? 0.0f : 0.9f;
    fl.active = true;
}

void App::forgeNotesFlyToPoint(const glm::vec3& p) {
    // Look at it from where the camera looks now, closer in: a fifth of the scene's size away.
    const AABB b = sceneBounds();
    const float size = b.valid() ? glm::length(b.max - b.min) : 1.0f;
    forgeNotesFly(p, camera_.yaw, camera_.pitch, std::min(camera_.distance, size * 0.6f), camera_.fovY);
}

namespace {
int stopCount(const ReviewFeedback& fb, std::vector<int>* loosePins = nullptr);
} // namespace

void App::updateForgeNotes(float dt) {
    ForgeNotesUi& f = forgeNotes_;
    ForgeNotesUi::Fly& fl = f.fly;
    if (fl.active) {
        fl.t += std::max(dt, 0.0f);
        const float u = fl.seconds <= 0.0f ? 1.0f : easeInOut(fl.t / fl.seconds);
        camera_.target = glm::mix(fl.target0, fl.target1, u);
        camera_.yaw = glm::mix(fl.yaw0, fl.yaw1, u);
        camera_.pitch = glm::mix(fl.pitch0, fl.pitch1, u);
        camera_.distance = fl.dist0 * std::pow(fl.dist1 / std::max(fl.dist0, 1e-6f), u);
        camera_.fovY = glm::mix(fl.fov0, fl.fov1, u);
        if (u >= 1.0f) fl.active = false;
    }
    // Play notes: a stop's time (and its callouts' entrance) starts when the camera arrives.
    if (f.playing && !fl.active) {
        f.stopTime += dt;
        if (!f.paused && f.stopTime > kStopSeconds && f.stop + 1 < stopCount(f.fb)) stepForgeNotes(1); // the last stays
    }
}

namespace {
// Play notes' stops: every view, then the pins no view holds.
int stopCount(const ReviewFeedback& fb, std::vector<int>* loosePins) {
    std::vector<int> loose;
    for (size_t i = 0; i < fb.pins.size(); ++i) {
        bool inView = false;
        for (const auto& v : fb.views) inView = inView || contains(v.pins, fb.pins[i].id);
        if (!inView) loose.push_back(int(i));
    }
    if (loosePins) *loosePins = loose;
    return int(fb.views.size() + loose.size());
}
} // namespace

void App::forgeNotesShowStop(int stop) {
    ForgeNotesUi& f = forgeNotes_;
    std::vector<int> loose;
    const int n = stopCount(f.fb, &loose);
    if (n == 0) return;
    stop = (stop % n + n) % n;
    f.stop = stop;
    f.stopTime = 0.0f;
    f.focus.clear();
    if (stop < int(f.fb.views.size())) {
        const ReviewView& v = f.fb.views[size_t(stop)];
        f.focus = v.marks;
        f.focus.insert(f.focus.end(), v.pins.begin(), v.pins.end());
        if (f.focus.empty()) f.focus.push_back("\x01"); // a view with no markup of its own shows none
        forgeNotesFly(v.target, v.yaw, appPitch(v.pitch), v.distance, v.fovY);
    } else {
        const ReviewPin& pin = f.fb.pins[size_t(loose[size_t(stop) - f.fb.views.size()])];
        f.focus.push_back(pin.id.empty() ? "\x02" : pin.id);
        f.selectedPin = loose[size_t(stop) - f.fb.views.size()];
        forgeNotesFlyToPoint(pin.position);
    }
}

void App::playForgeNotes(bool on) {
    ForgeNotesUi& f = forgeNotes_;
    if (on && (!f.loaded || stopCount(f.fb) == 0)) on = false;
    f.playing = on;
    f.paused = false;
    if (on) {
        f.show = true;
        forgeNotesShowStop(0);
    } else {
        f.stop = -1;
        f.focus.clear();
    }
}

void App::stepForgeNotes(int delta) {
    if (forgeNotes_.playing) forgeNotesShowStop(forgeNotes_.stop + delta);
}

bool App::forgeNotesKey(int key) {
    ForgeNotesUi& f = forgeNotes_;
    if (!f.playing) return false;
    switch (key) {
    case SDLK_RIGHT: case SDLK_DOWN: case SDLK_PAGEDOWN: stepForgeNotes(1); return true;
    case SDLK_LEFT: case SDLK_UP: case SDLK_PAGEUP: stepForgeNotes(-1); return true;
    case SDLK_SPACE: f.paused = !f.paused; return true;
    case SDLK_ESCAPE: playForgeNotes(false); return true;
    default: return false;
    }
}

// ---------------------------------------------------------------------------
// The overlay
// ---------------------------------------------------------------------------

void App::drawForgeNotesOverlay() {
    ForgeNotesUi& f = forgeNotes_;
    if (!f.loaded || !f.show) return;
    const ReviewFeedback& fb = f.fb;
    // Under every window and panel (the background list draws over the 3D view, below ImGui's windows).
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const CanvasRect cr = canvasRect();
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const float s = uiScale_;
    const glm::vec3 eye = camera_.position();

    // Whether the model hides a point: one ray per sample, again only when the view changed.
    const glm::mat4 view = camera_.projection() * camera_.view();
    const bool fresh = view != f.visView;
    if (fresh) {
        f.visView = view;
        f.visible.clear();
    }
    size_t sample = 0;
    auto shown = [&](const glm::vec3& p) -> bool {
        if (!fresh) return sample < f.visible.size() ? f.visible[sample++] != 0 : true;
        ImVec2 sp;
        bool vis = true;
        if (gizmoProject(p, sp) && cr.contains(sp.x, sp.y)) {
            RayHit hit;
            if (pickPart(sp.x, sp.y, &hit) >= 0) vis = glm::length(hit.position - eye) >= glm::length(p - eye) - 1e-3f * glm::length(p - eye) - 1e-4f;
        }
        f.visible.push_back(vis ? 1 : 0);
        ++sample;
        return vis;
    };
    auto focused = [&](const std::string& id) { return f.focus.empty() || contains(f.focus, id); };
    // Play notes: the stop's callouts grow in, one after another.
    auto appear = [&](size_t order) {
        if (f.fly.active) return 0.0f; // nothing while the camera flies: notes appear once it is there
        if (!f.playing) return 1.0f;
        return easeInOut((f.stopTime - 0.15f * float(order)) / 0.35f);
    };

    size_t order = 0;
    for (const ReviewMark& m : fb.marks) {
        if (!focused(m.id) || m.points.empty()) continue;
        const float a = appear(order++);
        if (a <= 0.0f) continue;
        const float w = std::clamp(m.width, 1.0f, 24.0f) * s;
        if (m.kind == ReviewMark::Kind::Stroke || m.kind == ReviewMark::Kind::Circle) {
            std::vector<glm::vec3> pts = m.points;
            if (m.kind == ReviewMark::Kind::Circle && m.points.size() > 2) {
                pts.erase(pts.begin()); // the ring as the page laid it on the surface
            } else if (m.kind == ReviewMark::Kind::Circle) {
                const glm::vec3 n = m.normal;
                const glm::vec3 u = glm::normalize(std::abs(n.y) < 0.9f ? glm::cross(n, glm::vec3(0, 1, 0)) : glm::cross(n, glm::vec3(1, 0, 0)));
                const glm::vec3 v = glm::cross(n, u);
                pts.clear();
                for (int i = 0; i <= 48; ++i) {
                    const float t = 2.0f * kPi * float(i) / 48.0f;
                    pts.push_back(m.points[0] + (u * std::cos(t) + v * std::sin(t)) * m.radius);
                }
            }
            // Visibility from up to 24 samples along the line; each segment takes its nearest sample's.
            const size_t step = std::max<size_t>(1, pts.size() / 24);
            std::vector<uint8_t> vis;
            for (size_t i = 0; i < pts.size(); i += step) vis.push_back(shown(pts[i]) ? 1 : 0);
            const size_t drawn = std::max<size_t>(2, size_t(float(pts.size()) * a));
            ImVec2 prev;
            bool havePrev = false;
            for (size_t i = 0; i < std::min(drawn, pts.size()); ++i) {
                ImVec2 p;
                if (!gizmoProject(pts[i], p)) {
                    havePrev = false;
                    continue;
                }
                if (havePrev) {
                    // Ink: the pen's pressure, and a taper at both ends (as the page draws it).
                    float k = 1.0f;
                    if (m.kind == ReviewMark::Kind::Stroke) {
                        const size_t n = pts.size(), taper = std::min<size_t>(8, n / 3);
                        const float t = taper ? std::min(1.0f, (float(std::min(i, n - 1 - i)) + 0.5f) / float(taper)) : 1.0f;
                        k = (i < m.widths.size() ? std::clamp(m.widths[i], 0.15f, 1.0f) : 1.0f) * (0.35f + 0.65f * std::sin(t * kPi * 0.5f));
                    }
                    // Ink with a dark edge, so it reads on light clay, dark paint or gold.
                    const bool v = vis[std::min(i / step, vis.size() - 1)] != 0;
                    const float lw = std::max(1.5f, w * k);
                    if (v) dl->AddLine(prev, p, IM_COL32(8, 8, 10, 170), lw + 3.0f * s);
                    dl->AddLine(prev, p, markColor(m.color, v ? 1.0f : 0.12f), lw); // behind the model: a faint hint
                }
                prev = p;
                havePrev = true;
            }
        } else if (m.kind == ReviewMark::Kind::Arrow && m.points.size() >= 2) {
            // The head is on the model; the shaft is drawn on the screen the way it was drawn, at a readable length
            // from any angle (as the page does: a tail in the air shrinks to nothing seen end on).
            ImVec2 t, h;
            const bool vis = shown(m.points[1]);
            if (!vis || !gizmoProject(m.points[1], h)) continue; // its spot is behind the model: not drawn
            float dx = -0.7f, dy = -0.7f, dlen = 1.0f;
            if (gizmoProject(m.points[0], t) && std::hypot(t.x - h.x, t.y - h.y) >= 12.0f * s) {
                dx = t.x - h.x;
                dy = t.y - h.y;
                dlen = std::hypot(dx, dy);
            }
            const float L = std::clamp(dlen, 70.0f * s, 220.0f * s) * a;
            const ImVec2 tail(h.x + dx / dlen * L, h.y + dy / dlen * L);
            const ImU32 col = markColor(m.color, vis ? 1.0f : 0.35f);
            const float aw = w + 1.0f * s;
            dl->AddLine(tail, h, IM_COL32(8, 8, 10, vis ? 170 : 60), aw + 3.0f * s);
            dl->AddLine(tail, h, col, aw);
            const float ux = -dx / dlen, uy = -dy / dlen, hs = 8.0f * s + aw * 2.0f;
            dl->AddTriangleFilled(h, ImVec2(h.x - ux * hs - uy * hs * 0.55f, h.y - uy * hs + ux * hs * 0.55f),
                                  ImVec2(h.x - ux * hs + uy * hs * 0.55f, h.y - uy * hs - ux * hs * 0.55f), col);
        } else if (m.kind == ReviewMark::Kind::Text) {
            ImVec2 p;
            const bool vis = shown(m.points[0]);
            if (!vis || !gizmoProject(m.points[0], p)) continue; // behind the model: not drawn
            const float alpha = a;
            const float wrap = 230.0f * s;
            const char* text = m.text.c_str();
            const ImVec2 ts = ImGui::CalcTextSize(text, text + m.text.size(), false, wrap);
            const float boxH = std::min(ts.y, ImGui::GetTextLineHeight() * 6.0f) + 10 * s;
            ImVec2 box(p.x + 28 * s, p.y - 28 * s - boxH);
            if (box.x + ts.x + 16 * s > cr.x + cr.w) box.x = p.x - 28 * s - ts.x - 16 * s;
            if (box.y < cr.y) box.y = p.y + 20 * s;
            dl->AddLine(p, ImVec2(box.x + (box.x > p.x ? 0.0f : ts.x + 16 * s), box.y + boxH * 0.5f), markColor(m.color, alpha), 2.0f * s);
            dl->AddRectFilled(box, ImVec2(box.x + ts.x + 16 * s, box.y + boxH), IM_COL32(18, 19, 22, int(235 * alpha)), 4 * s);
            dl->AddRectFilled(box, ImVec2(box.x + 3 * s, box.y + boxH), markColor(m.color, alpha));
            dl->PushClipRect(box, ImVec2(box.x + ts.x + 16 * s, box.y + boxH), true);
            dl->AddText(nullptr, 0.0f, ImVec2(box.x + 9 * s, box.y + 5 * s), IM_COL32(232, 233, 235, int(255 * alpha)), text,
                        text + m.text.size(), wrap);
            dl->PopClipRect();
            dl->AddCircleFilled(p, 4 * s, markColor(m.color, alpha));
        }
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hovered = -1;
    for (size_t i = 0; i < fb.pins.size(); ++i) {
        const ReviewPin& pin = fb.pins[i];
        if (!focused(pin.id)) continue;
        ImVec2 p;
        const bool vis = shown(pin.position);
        if (!gizmoProject(pin.position, p)) continue;
        const float a = appear(order++);
        if (a <= 0.0f) continue;
        const float r = 11.0f * s * (0.6f + 0.4f * a);
        const ImU32 fill = pin.resolved ? IM_COL32(107, 112, 121, int(255 * (vis ? 1.0f : 0.25f))) : theme::u32(theme::accent, vis ? 1.0f : 0.25f);
        dl->AddCircleFilled(p, r, fill);
        dl->AddCircle(p, r, IM_COL32(18, 19, 22, 255), 0, 2.0f * s);
        const std::string num = std::to_string(i + 1);
        const ImVec2 ns = ImGui::CalcTextSize(num.c_str());
        dl->AddText(ImVec2(p.x - ns.x * 0.5f, p.y - ns.y * 0.5f), IM_COL32(18, 19, 22, 255), num.c_str());
        const float dx = mouse.x - p.x, dy = mouse.y - p.y;
        if (dx * dx + dy * dy < r * r) hovered = int(i);
    }
    dl->PopClipRect();
    // A pin's thread on hover, and the current stop's caption while playing.
    if (hovered >= 0 && !ImGui::GetIO().WantCaptureMouse) {
        const ReviewPin& pin = fb.pins[size_t(hovered)];
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
        ImGui::TextDisabled("%s %d%s", tr("Pin"), hovered + 1, pin.resolved ? tr(" (resolved)") : "");
        for (const ReviewComment& c : pin.thread) {
            ImGui::TextDisabled("%s", reviewLabel(c.author, 40).c_str());
            ImGui::TextUnformatted(c.text.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    if (f.playing && f.stop >= 0) {
        std::string caption, sub;
        if (f.stop < int(fb.views.size())) {
            const ReviewView& v = fb.views[size_t(f.stop)];
            caption = reviewLabel(v.name, 80);
            sub = reviewLabel(v.author, 40);
        } else if (f.selectedPin >= 0 && f.selectedPin < int(fb.pins.size()) && !fb.pins[size_t(f.selectedPin)].thread.empty()) {
            const ReviewComment& c = fb.pins[size_t(f.selectedPin)].thread.front();
            caption = reviewLabel(c.text, 160);
            sub = reviewLabel(c.author, 40);
        }
        char counter[32];
        std::snprintf(counter, sizeof counter, "%d / %d%s", f.stop + 1, stopCount(fb), f.paused ? "  (paused)" : "");
        // The caption: a card at the bottom of the view that rises in with the stop.
        const float a = easeInOut(f.stopTime / 0.35f);
        ImFont* font = ImGui::GetFont();
        const float big = ImGui::GetFontSize() * 1.35f, small = ImGui::GetFontSize();
        const float wrap = std::min(cr.w - 80.0f * s, 640.0f * s);
        const ImVec2 ts = font->CalcTextSizeA(big, FLT_MAX, wrap, caption.c_str(), caption.c_str() + caption.size());
        const std::string meta = sub.empty() ? std::string(counter) : sub + "   " + counter;
        const ImVec2 ms = font->CalcTextSizeA(small, FLT_MAX, 0.0f, meta.c_str(), meta.c_str() + meta.size());
        const float w = std::max(ts.x, ms.x) + 36.0f * s, h = ts.y + ms.y + 26.0f * s;
        const ImVec2 p0(cr.x + (cr.w - w) * 0.5f, cr.y + cr.h - h - 28.0f * s + (1.0f - a) * 16.0f * s);
        ImDrawList* fg = ImGui::GetBackgroundDrawList();
        fg->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + h), IM_COL32(16, 17, 20, int(230 * a)), 10.0f * s);
        fg->AddRectFilled(p0, ImVec2(p0.x + 4.0f * s, p0.y + h), theme::u32(theme::accent, a), 10.0f * s, ImDrawFlags_RoundCornersLeft);
        if (!caption.empty())
            fg->AddText(font, big, ImVec2(p0.x + 18.0f * s, p0.y + 10.0f * s), IM_COL32(240, 241, 243, int(255 * a)), caption.c_str(),
                        caption.c_str() + caption.size(), wrap);
        fg->AddText(font, small, ImVec2(p0.x + 18.0f * s, p0.y + 14.0f * s + ts.y), IM_COL32(150, 156, 166, int(255 * a)), meta.c_str(),
                    meta.c_str() + meta.size());
    }
}

double App::forgeNotesTestValue(const std::string& name) const {
    const ForgeNotesUi& f = forgeNotes_;
    if (name == "forge_notes_loaded") return f.loaded ? 1.0 : 0.0;
    if (name == "forge_notes_pins") return double(f.fb.pins.size());
    if (name == "forge_notes_marks") return double(f.fb.marks.size());
    if (name == "forge_notes_views") return double(f.fb.views.size());
    if (name == "forge_notes_playing") return f.playing ? 1.0 : 0.0;
    if (name == "forge_notes_stop") return double(f.stop);
    if (name == "forge_notes_flying") return f.fly.active ? 1.0 : 0.0;
    if (name == "forge_notes_resolved") {
        double n = 0;
        for (const auto& p : f.fb.pins) n += p.resolved ? 1 : 0;
        return n;
    }
    return std::numeric_limits<double>::quiet_NaN();
}

} // namespace sf
