// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mannequins (core/Mannequins.h, requested by nana on Discord): ready-made posable figures, each a Forge Sphere Part with named
// joints. Library > Tool > Mannequins (thumbnails rendered from the figures' own files) and F3 insert them; Tool >
// Forge Spheres > Pose has Pose mode (PanelForgeSpheres.cpp: a drag turns a joint's branch about its parent, Shift
// twists it), the pose list (the starter poses for the figure, then the poses saved in <library>/Poses) and Save Pose.
#include "app/App.h"
#include "app/Demo.h"
#include "app/Palettes.h"
#include "app/Ui.h"

#include "core/Mannequins.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace sf {

namespace {

constexpr const char* kPosePath = "Tool > Forge Spheres";

std::string posesFolder(const LibraryRoots& r) { return r.user.empty() ? std::string() : r.user + "/Poses"; }

// A file name from what the artist typed: letters, digits, spaces, dashes and underscores (others become "_").
std::string poseFileName(const std::string& name) {
    std::string out;
    for (unsigned char c : name)
        out += std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c >= 0x80 ? char(c) : '_';
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out.empty() ? "Pose" : out.substr(0, 60);
}

} // namespace

void App::registerMannequinUiActions() {
    auto add = [this](const char* id, const char* label, const char* figure, const char* description) {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = kPosePath;
        a.description = description;
        a.command = "mannequin_insert";
        const std::string f = figure;
        a.run = [this, f] {
            const int before = doc_.activePart;
            runCommand("mannequin_insert", {{"figure", f}});
            if (forgesphereActive() && doc_.activePart != before) {
                forgesphereReturnPart_ = before; // a brush or Esc goes back to it, as after New Forge Sphere
                forgesphereMode_ = ForgeSphereMode::Pose;
                frameView(sceneBounds());
            }
        };
        actions_.add(std::move(a));
    };
    add("mannequin.body_neutral", "Mannequin: Adult Body (Neutral)", "body-neutral",
        "Insert a posable adult figure, 7.5 heads tall, between the male and female builds. Drag its joints in Pose "
        "mode, pick a starter pose, then Make Mesh to sculpt it.");
    add("mannequin.body_male", "Mannequin: Adult Body (Male)", "body-male",
        "Insert a posable adult man, 7.75 heads tall, with broad shoulders and narrow hips.");
    add("mannequin.body_female", "Mannequin: Adult Body (Female)", "body-female",
        "Insert a posable adult woman, 7.25 heads tall, with wider hips and a narrower waist.");
    add("mannequin.hand", "Mannequin: Hand", "hand",
        "Insert a posable right hand: a wrist, a palm and three joints per finger and thumb (poses: Open, Fist, Point).");
    add("mannequin.head", "Mannequin: Head", "head",
        "Insert a posable head on its neck, with a jaw that opens and eyes, nose, brow, cheeks and ears to place.");
    add("mannequin.quadruped", "Mannequin: Four-legged Animal", "quadruped",
        "Insert a posable four-legged animal: spine, neck, head, ears, a three-joint tail and four legs down to the paws.");
    add("mannequin.bird", "Mannequin: Bird", "bird",
        "Insert a posable perching bird with folded wings, a tail and three toes forward and one back.");

    Action lib;
    lib.id = "mannequin.library";
    lib.label = "Mannequins...";
    lib.palette = kPosePath;
    lib.description = "Ready-made posable figures (adult bodies, a hand, a head, a four-legged animal, a bird) in the "
                      "Library: double-click one to add it as a Forge Sphere Part, pose it, then Make Mesh.";
    lib.run = [this] { showMannequins(); };
    actions_.add(std::move(lib));

    Action save;
    save.id = "pose.save";
    save.label = "Save Pose";
    save.palette = kPosePath;
    save.description = "Save the figure's pose under the name beside it, in the library's Poses folder. It shows in the "
                       "pose list for this and every figure of the same kind.";
    save.command = "pose_save";
    save.enabled = [this] { return forgesphereActive() && !mannequinPoseOf(doc_.mesh.forgespheres, "").joints.empty(); };
    save.run = [this] {
        const std::string folder = posesFolder(library_);
        if (folder.empty()) {
            status_ = "Save Pose: there is no library folder (Preferences > Library)";
            return;
        }
        const std::string name = poseFileName(poseName_);
        runCommand("pose_save", {{"name", name}, {"path", folder + "/" + name + kPoseExtension}, {"overwrite", true}}); // the same name: updated
        if (lastCommandOk_) status_ = "Saved pose \"" + name + "\" in the library's Poses folder";
        savedPosesAt_ = 0; // list the folder again
    };
    actions_.add(std::move(save));
}

std::vector<std::string> App::savedPoses() const {
    // The panel asks every frame: the folder is listed again once a second at most (and after Save Pose).
    const uint64_t now = SDL_GetTicks();
    if (savedPosesAt_ != 0 && now - savedPosesAt_ < 1000) return savedPosesCache_;
    savedPosesAt_ = now;
    std::vector<std::string>& out = savedPosesCache_;
    out.clear();
    const std::string folder = posesFolder(library_);
    if (folder.empty()) return out;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(pathFromUtf8(folder), ec)) {
        if (!e.is_regular_file(ec) || pathToUtf8(e.path().extension()) != kPoseExtension) continue;
        out.push_back(pathToUtf8(e.path()));
    }
    std::sort(out.begin(), out.end());
    return out;
}

void App::drawMannequinPoseContents() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float full = ImGui::GetContentRegionAvail().x;
    const float half = (full - style.ItemSpacing.x) * 0.5f;
    tray::GroupLabel(*this, "Pose");
    ui::ActionButton(*this, "forgesphere.pose", ImVec2(half, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "mannequin.library", ImVec2(-1, 0));
    const std::vector<ForgeSphere>& s = doc_.mesh.forgespheres;
    const std::string family = mannequinFamily(s);
    if (family.empty() && std::none_of(s.begin(), s.end(), [](const ForgeSphere& z) { return !z.name.empty(); })) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Pose mode turns any sphere about its parent. Mannequins also have named joints and poses."));
        ImGui::PopTextWrapPos();
        return;
    }
    // The pose list: the starter poses for this kind of figure, then the saved ones.
    struct Item {
        std::string label, pose, path;
    };
    std::vector<Item> items;
    for (const MannequinPose& p : mannequinStarterPoses(family)) items.push_back({tr(p.name.c_str()), p.name, ""});
    for (const std::string& path : savedPoses()) items.push_back({stemUtf8(path), "", path});
    if (items.empty()) {
        ImGui::TextDisabled("%s", tr("No poses yet: Save Pose adds one."));
    } else {
        poseChoice_ = std::clamp(poseChoice_, 0, int(items.size()) - 1);
        ImGui::SetNextItemWidth(half);
        if (ImGui::BeginCombo("##posepick", items[size_t(poseChoice_)].label.c_str())) {
            for (int k = 0; k < int(items.size()); ++k) {
                if (k > 0 && items[size_t(k)].pose.empty() && !items[size_t(k - 1)].pose.empty()) ImGui::Separator();
                if (ImGui::Selectable(items[size_t(k)].label.c_str(), k == poseChoice_)) poseChoice_ = k;
            }
            ImGui::EndCombo();
        }
        ui::HelpText("Pose list", nullptr,
                     "The starter poses for this figure, then the poses saved in the library's Poses folder. Apply "
                     "turns every joint the pose names; link lengths stay, so a pose fits every figure of its kind.",
                     kPosePath);
        ImGui::SameLine();
        if (ImGui::Button(tr("Apply Pose"), ImVec2(-1, 0))) {
            const Item& it = items[size_t(poseChoice_)];
            if (it.path.empty()) runCommand("pose_set", {{"pose", it.pose}});
            else runCommand("pose_set", {{"path", it.path}});
        }
        ui::HelpText("Apply Pose", nullptr, "Put the figure in the pose picked beside it, as one undo step.", kPosePath);
    }
    ImGui::SetNextItemWidth(half);
    ImGui::InputTextWithHint("##posename", tr("Pose name"), poseName_, sizeof(poseName_));
    ImGui::SameLine();
    ui::ActionButton(*this, "pose.save", ImVec2(-1, 0));
    if (const int sel = forgesphereSelection(); sel >= 0 && !s[size_t(sel)].name.empty()) {
        std::string joint = s[size_t(sel)].name;
        std::replace(joint.begin(), joint.end(), '_', ' ');
        ImGui::TextDisabled("%s: %s", tr("Joint"), joint.c_str());
    }
}

void App::showMannequins() {
    if (!ensureMannequinFiles()) {
        status_ = "The mannequin files could not be written (see the log); F3 \"Mannequin\" still inserts them";
        return;
    }
    libraryBrowser_.showFolder(LibraryTab::Tool, library_.mannequins);
}

bool App::ensureMannequinFiles() {
    if (library_.mannequins.empty()) return false;
    if (mannequinFilesTried_) return std::filesystem::exists(pathFromUtf8(library_.mannequins));
    mannequinFilesTried_ = true;
    std::string err;
    if (writeMannequinFiles(library_.mannequins, err)) return true;
    SDL_Log("Mannequins: %s", err.c_str());
    return false;
}

} // namespace sf
