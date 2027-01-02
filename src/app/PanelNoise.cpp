// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tool > Reshape > Noise (core/Noise.h; public queue row "Noise panel"): Make Noise opens the Noise window, where a source
// (Bumps, Ridges, Cells or an alpha), its scale, strength, detail, curve and what the mask does are set while the active
// Part shows the result (a copy drawn in its place: nothing changes until Apply, so the undo history, saving and
// exporting never see a preview). Apply runs noise_apply (one undo step, on the micro level when there is one); Mask and
// Unmask run mask_by_noise. Presets: a few built in, and your own saved as .sfnoise files in the Library's Noise folder.
#include "app/App.h"
#include "app/Demo.h"
#include "app/I18n.h"
#include "app/Palettes.h"
#include "app/Ui.h"
#include "core/AlphaCatalog.h"
#include "core/BrushAlpha.h"
#include "core/Json.h"
#include "core/Micro.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace sf {

namespace {

namespace fs = std::filesystem;

constexpr const char* kNoisePath = "Tool > Reshape > Noise";
// A preview update slower than this follows a slider when it is let go, not while it moves.
constexpr double kNoiseLiveMs = 40.0;
// Past these the preview is off (its copy would double the memory of a very dense Part): Apply, then undo to compare.
constexpr size_t kNoisePreviewVertices = 8000000;
constexpr size_t kNoisePreviewMicroSamples = 60000000;

struct BuiltinPreset {
    const char* name;
    NoiseType type;
    float scale, strength;
    int detail;
};
// Starting points: fine skin, creases, rough stone, rounded pebbles, a hammered dent pattern.
const BuiltinPreset kPresets[] = {
    {"Fine Pores", NoiseType::Bumps, 300.0f, 0.08f, 2},
    {"Wrinkles", NoiseType::Ridges, 60.0f, 0.25f, 3},
    {"Rough Stone", NoiseType::Bumps, 25.0f, 0.8f, 5},
    {"Pebbles", NoiseType::Cells, 30.0f, 0.6f, 1},
    {"Hammered", NoiseType::Cells, 80.0f, -0.15f, 1},
};

const char* const kTypeHelp =
    "Bumps: soft rolling bumps. Ridges: sharp creases between soft hollows (wrinkles, veins, cracked earth). Cells: "
    "rounded cells like pebbles, scales or hammered metal. Alpha: an alpha tiled over the surface from three sides.";

// A preset file name from what was typed: letters, digits, spaces, '-' and '_' only.
std::string presetFileName(const std::string& typed) {
    std::string out;
    for (char c : typed)
        if (std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_' || (c & 0x80)) out += c;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out;
}

std::string lowerAscii(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

std::string App::noisePresetFolder() const { return library_.user.empty() ? std::string() : library_.user + "/Noise"; }

void App::noiseRun(const char* command, Args extra) {
    Args a = noise_.settings.toArgs();
    for (auto& [k, v] : extra) a[k] = v;
    afterStrokes("noise", [this, name = std::string(command), a] {
        runCommand(name, a);
        noise_.note = status_;
    });
}

Mesh* App::noisePreviewMesh() { return noise_.shown.get(); }

void App::updateNoisePreview() {
    NoiseUi& nz = noise_;
    const Mesh& m = doc_.mesh;
    auto drop = [&](std::string why) {
        nz.shown.reset();
        nz.revision = ~uint64_t(0);
        if (!why.empty()) nz.note = std::move(why);
    };
    if (!nz.open || !nz.preview || cleanView_) return drop({});
    // Only on the sculpt itself, between strokes and commands (a stroke shows on the Part as it is drawn).
    if (doc_.sculptor.strokeActive() || &displayedMesh() != &doc_.mesh || solverBusy() || m.vertexCount() == 0 ||
        !m.forgespheres.empty() || !m.tube.empty())
        return drop({});
    if (m.vertexCount() > kNoisePreviewVertices ||
        (m.micro && (m.micro->focus || m.micro->tiles || size_t(m.micro->baseTriangles) * m.micro->samples > kNoisePreviewMicroSamples)))
        return drop(tr("No preview on a Part this dense: Apply, then undo to compare"));
    const uint32_t part = doc_.activePartInfo().id;
    const uint64_t microRev = m.micro ? m.micro->revision : 0;
    if (!nz.shown || nz.revision != doc_.undo.revision() + microRev || nz.part != part || nz.vertices != m.vertexCount()) {
        // A fresh copy of the Part (its micro level a copy of its own: the preview never touches the Part's).
        nz.shown = std::make_unique<Mesh>(m);
        if (m.micro) {
            nz.shown->micro = std::make_shared<MicroMesh>(*m.micro);
            nz.shown->micro->markAllDirty();
        }
        nz.shown->topologyDirty = true;
        nz.revision = doc_.undo.revision() + microRev;
        nz.part = part;
        nz.vertices = m.vertexCount();
        nz.fresh = true;
    }
    // A catalogue alpha picked a moment ago shows as its tile; the full one, made in the background, redraws the preview.
    bool arrived = false;
    if (nz.alpha && nz.alpha->pending) {
        BrushAlpha full = *nz.alpha;
        if (BrushAlpha::finishCreature(full, false)) nz.alpha = std::make_shared<const BrushAlpha>(std::move(full)), arrived = true;
    }
    if (!nz.fresh && !arrived && nz.shownSettings == nz.target) return;
    const auto t0 = std::chrono::steady_clock::now();
    std::shared_ptr<const BrushAlpha> alpha;
    if (nz.target.type == NoiseType::Alpha && nz.shownSettings.alpha == nz.target.alpha && !nz.fresh) alpha = nz.alpha;
    NoiseField f(nz.target, m.bounds(), alpha, false);
    if (!f.bindMesh(m)) {
        nz.note = f.error;
        nz.shownSettings = nz.target;
        return;
    }
    nz.alpha = f.alpha();
    if (m.micro) {
        noiseMicro(m, *nz.shown->micro, f);
    } else {
        nz.shown->positions = noisePositions(m, f);
        nz.shown->recomputeAllNormals();
        nz.shown->markAllDirty();
    }
    nz.shownSettings = nz.target;
    nz.fresh = false;
    nz.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    nz.note.clear();
}

void App::drawNoiseSection() {
    Demo::pushScope("Noise");
    tray::GroupLabel(*this, "Noise");
    if (ImGui::Button(tr("Make Noise...##noise_open"), ImVec2(-1, 0))) {
        noise_.open = !noise_.open;
        noise_.target = noise_.settings;
        noise_.fresh = true;
    }
    ui::HelpText("Make Noise", nullptr,
                 "Opens the Noise window: procedural noise or an alpha over the whole Part, with a curve, a live "
                 "preview, Mask and Unmask by noise and presets, then Apply.",
                 kNoisePath);
    Demo::popScope();
}

void App::drawNoiseWindow() {
    NoiseUi& nz = noise_;
    if (!nz.open) return;
    const float s = uiScale_;
    ImGui::SetNextWindowSize(ImVec2(340.0f * s, 0.0f), ImGuiCond_Appearing);
    const CanvasRect cr = wholeCanvasRect();
    ImGui::SetNextWindowPos(ImVec2(cr.x + cr.w - 360.0f * s, cr.y + 60.0f * s), ImGuiCond_Appearing);
    if (!ImGui::Begin(tr("Noise##noise_window"), &nz.open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    Demo::pushScope("Noise");
    NoiseSettings& st = nz.settings;
    const float full = 320.0f * s;
    const float half = (full - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    const bool live = nz.ms < kNoiseLiveMs;
    // A slider's change goes to the preview at once while it is quick, else when the slider is let go.
    const auto slid = [&] { return live ? ImGui::IsItemEdited() : ImGui::IsItemDeactivatedAfterEdit(); };
    bool changed = false;

    // Presets: the built-in ones, then yours (Library > Noise).
    ImGui::SetNextItemWidth(full);
    if (ImGui::BeginCombo("##noise_preset", nz.preset.empty() ? tr("Presets") : nz.preset.c_str())) {
        for (const BuiltinPreset& p : kPresets) {
            if (ImGui::Selectable((std::string(tr(p.name)) + "##noise_preset_" + p.name).c_str(), nz.preset == tr(p.name))) {
                st = NoiseSettings();
                st.type = p.type, st.scale = p.scale, st.strength = p.strength, st.detail = p.detail;
                nz.preset = tr(p.name);
                changed = true;
            }
        }
        const std::string folder = noisePresetFolder();
        std::error_code ec;
        if (!folder.empty() && fs::is_directory(pathFromUtf8(folder), ec)) {
            std::vector<fs::path> files;
            for (const auto& e : fs::directory_iterator(pathFromUtf8(folder), ec))
                if (e.path().extension() == ".sfnoise") files.push_back(e.path());
            std::sort(files.begin(), files.end());
            if (!files.empty()) ImGui::Separator();
            for (const fs::path& f : files) {
                const std::string name = pathToUtf8(f.stem());
                if (!ImGui::Selectable((name + "##noise_user").c_str(), nz.preset == name)) continue;
                std::ifstream in(f, std::ios::binary);
                std::stringstream text;
                text << in.rdbuf();
                Json j;
                std::string err;
                if (Json::parse(text.str(), j, err)) {
                    st = NoiseSettings::fromJson(j["noise"]);
                    nz.preset = name;
                    changed = true;
                } else {
                    nz.note = name + ": " + err;
                }
            }
        }
        ImGui::EndCombo();
    }
    ui::HelpText("Presets", nullptr,
                 "Starting points (Fine Pores, Wrinkles, Rough Stone, Pebbles, Hammered), then the presets you saved, "
                 "kept in the Library's Noise folder.",
                 kNoisePath);

    // Source.
    ImGui::SetNextItemWidth(half);
    if (ImGui::BeginCombo("##noise_type", tr(noiseTypeName(st.type)))) {
        for (int t = 0; t < kNoiseTypeCount; ++t)
            if (ImGui::Selectable((std::string(tr(noiseTypeName(NoiseType(t)))) + "##noise_type_" + noiseTypeName(NoiseType(t))).c_str(),
                                  int(st.type) == t))
                st.type = NoiseType(t), changed = true;
        ImGui::EndCombo();
    }
    ui::HelpText("Noise type", nullptr, kTypeHelp, kNoisePath);
    ImGui::SameLine();
    if (st.type == NoiseType::Alpha) {
        ImGui::SetNextItemWidth(-1);
        const std::string shownAlpha = st.alpha.find_first_of("/\\.") != std::string::npos ? stemUtf8(st.alpha) : st.alpha;
        if (ImGui::BeginCombo("##noise_alpha", shownAlpha.c_str(), ImGuiComboFlags_HeightLarge)) {
            const BrushAlpha& brush = doc_.brushAlpha;
            const std::string brushAlpha = brush.path.empty() ? brush.name : brush.path;
            // (Round has no pattern: nothing to tile)
            if (ImGui::Selectable(tr("The brush's alpha##noise_alpha_brush"), st.alpha == brushAlpha,
                                  brush.empty() ? ImGuiSelectableFlags_Disabled : 0))
                st.alpha = brushAlpha, changed = true;
            ImGui::Separator();
            static char filter[64] = "";
            if (ImGui::IsWindowAppearing()) filter[0] = 0; // (each opening starts with the whole list)
            // Typing goes to the search, not to the shortcuts (not on touch: it would raise the screen keyboard).
            if (ImGui::IsWindowAppearing() && !touchLayout()) ImGui::SetKeyboardFocusHere();
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##noise_alpha_filter", tr(ICON_LC_SEARCH "  Filter alphas"), filter, sizeof filter);
            // One Esc still closes the list: the focused search box would otherwise take the first one for itself.
            if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
            const std::string f = lowerAscii(filter);
            const auto item = [&](const char* name) {
                if (ImGui::Selectable((std::string(name) + "##noise_alpha_" + name).c_str(), st.alpha == name))
                    st.alpha = name, changed = true;
            };
            const auto heading = [](const char* text) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::SeparatorText(text);
                ImGui::PopStyleColor();
            };
            // The ones that repeat on every side first, by family (names only: nothing is drawn until one is picked).
            static const std::vector<const CatalogAlpha*> seamless = noiseSeamlessAlphas();
            const char* family = "";
            for (const CatalogAlpha* c : seamless) {
                if (!f.empty() && lowerAscii(c->name).find(f) == std::string::npos && lowerAscii(c->family).find(f) == std::string::npos &&
                    lowerAscii(tr(c->family)).find(f) == std::string::npos)
                    continue;
                if (std::strcmp(family, c->family) != 0) heading(tr(family = c->family));
                item(c->name);
            }
            // The patterns made as single stamps: their faded edges draw a grid when tiled.
            bool headed = false;
            for (const BrushAlpha& a : BrushAlpha::builtins()) {
                if (a.empty() || !BrushAlpha::builtinGroup(a.name).empty()) continue; // (patterns only; Creature Skin is huge)
                if (!f.empty() && lowerAscii(a.name).find(f) == std::string::npos) continue;
                if (!headed) heading(tr("Stamps (edges show when tiled)")), headed = true;
                item(a.name.c_str());
            }
            ImGui::EndCombo();
        }
        ui::HelpText("Alpha", nullptr,
                     "The alpha tiled over the surface: a built-in pattern, or the brush's alpha (load an image as the "
                     "brush's alpha to use your own).",
                     kNoisePath);
    } else {
        ImGui::SetNextItemWidth(-1);
        tray::SliderInt("##noise_detail", &st.detail, 1, 6, tr("Detail %d"));
        changed |= slid();
        ui::HelpText("Detail", nullptr, "Layers of finer noise on top (each twice as fine and half as strong).", kNoisePath);
    }

    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##noise_scale", &st.scale, 1.0f, 2000.0f, tr("Scale %.0f"), ImGuiSliderFlags_Logarithmic);
    changed |= slid();
    ui::HelpText("Scale", nullptr, "How many noise features fit across the Part: higher is finer.", kNoisePath);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ui::SliderInside("##noise_strength", &st.strength, -5.0f, 5.0f, tr("Strength %.2f%%"));
    changed |= slid();
    ui::HelpText("Strength", nullptr,
                 "The largest offset, in percent of the Part's size. Below 0 the noise goes the other way (bumps "
                 "become dents).",
                 kNoisePath);
    ImGui::SetNextItemWidth(half);
    ui::SliderInside("##noise_magnify", &st.maskMagnify, 0.0f, 10.0f, tr("Mask Magnify %.1f"));
    changed |= slid();
    ui::HelpText("Mask Magnify", nullptr,
                 "What the mask does: 0 keeps masked areas as they are (as brushes do), 1 ignores the mask, above 1 "
                 "makes the noise that many times stronger where it is masked.",
                 kNoisePath);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    int seed = int(st.seed);
    tray::SliderInt("##noise_seed", &seed, 1, 999, tr("Seed %d"));
    st.seed = uint32_t(seed);
    changed |= slid();
    ui::HelpText("Seed", nullptr, "Another seed gives another pattern with the same settings.", kNoisePath);
    const bool uvMode = st.type == NoiseType::Alpha && st.throughUvs;
    ImGui::BeginDisabled(uvMode);
    changed |= ui::Checkbox(tr("Symmetric##noise_symmetric"), &st.symmetric);
    ImGui::EndDisabled();
    ui::HelpText("Symmetric", nullptr, "The same noise on both sides of X = 0, for a symmetric model.", kNoisePath);
    if (st.type == NoiseType::Alpha) {
        // (off and greyed without UVs; a preset that has it on can still be turned off)
        const bool hasUvs = doc_.mesh.hasUvs();
        ImGui::SameLine(half + ImGui::GetStyle().ItemSpacing.x + ImGui::GetStyle().WindowPadding.x);
        ImGui::BeginDisabled(!hasUvs && !st.throughUvs);
        changed |= ui::Checkbox(tr("Through UVs##noise_uvs"), &st.throughUvs);
        ImGui::EndDisabled();
        ui::HelpText("Through UVs", nullptr,
                     "Tiles the alpha along the Part's UVs instead of from three sides, and joins the island borders "
                     "so no seam shows. Needs UVs (Tool > UV > Unwrap).",
                     kNoisePath);
    }

    // The curve: the noise's value (left to right) to the height it gives (bottom to top; the middle line is no change).
    ImGui::TextDisabled("%s", tr("Curve"));
    {
        ImGui::PushID("noise_curve");
        bool moving = false, done = false;
        drawCurveGraph(st.curve, full, std::round(full * 0.45f), nz.curveDrag, moving, done);
        ui::HelpText("Noise curve", nullptr,
                     "Shapes the noise: its value (left to right) becomes the height (bottom to top), and the middle "
                     "is no change. Flatten the top for plateaus, the bottom for pits only. Drag a point; double-click "
                     "to add one (up to 5); right-click a point to remove it.",
                     kNoisePath);
        const ImVec2 mid = ImGui::GetItemRectMin(), size = ImGui::GetItemRectSize();
        ImGui::GetWindowDrawList()->AddLine(ImVec2(mid.x, mid.y + size.y * 0.5f), ImVec2(mid.x + size.x, mid.y + size.y * 0.5f),
                                            IM_COL32(255, 255, 255, 60));
        changed |= done || (moving && live);
        ImGui::PopID();
    }
    if (ImGui::Button(tr("Straight##noise_curve_reset"), ImVec2(half, 0))) st.curve = PressurePoints::linear(), changed = true;
    ui::HelpText("Straight curve", nullptr, "Sets the curve back to a straight line (the noise as it is).", kNoisePath);
    ImGui::SameLine();
    if (ui::Checkbox(tr("Preview##noise_preview"), &nz.preview) && nz.preview) nz.fresh = true;
    ui::HelpText("Preview", nullptr,
                 "Shows the noise on the Part while you set it. Nothing changes until Apply: the preview is not in the "
                 "undo history and is never saved or exported.",
                 kNoisePath);

    // Actions.
    if (ImGui::Button(tr("Apply##noise_apply"), ImVec2(full, 0))) {
        noiseRun("noise_apply");
        if (lastCommandOk_) nz.preview = false; // (else the preview would show the noise twice: on again to add more)
    }
    ui::HelpText("Apply", nullptr,
                 "Adds the noise to the active Part (its micro level when it has one) as one undo step. Preview goes off: "
                 "turn it on again to add more on top.",
                 kNoisePath);
    if (ImGui::Button(tr("Mask by noise##noise_mask"), ImVec2(half, 0))) noiseRun("mask_by_noise");
    ui::HelpText("Mask by noise", nullptr,
                 "Masks the Part by the noise (the curve's height: high is masked), adding to the mask it has.", kNoisePath);
    ImGui::SameLine();
    if (ImGui::Button(tr("Unmask by noise##noise_unmask"), ImVec2(-1, 0))) noiseRun("mask_by_noise", {{"unmask", true}});
    ui::HelpText("Unmask by noise", nullptr, "Removes mask where the noise is high.", kNoisePath);

    // Save a preset (Library > Noise).
    ImGui::SetNextItemWidth(half);
    ImGui::InputTextWithHint("##noise_preset_name", tr("Preset name"), nz.presetName, sizeof nz.presetName);
    ui::HelpText("Preset name", nullptr, "The name to save these settings under.", kNoisePath);
    ImGui::SameLine();
    const std::string fileName = presetFileName(nz.presetName);
    ImGui::BeginDisabled(fileName.empty() || noisePresetFolder().empty());
    if (ImGui::Button(tr("Save preset##noise_save"), ImVec2(-1, 0))) {
        std::error_code ec;
        fs::create_directories(pathFromUtf8(noisePresetFolder()), ec);
        Json j = Json::object();
        j.set("sculptforge_noise", Json(1));
        j.set("noise", st.toJson());
        std::ofstream out(pathFromUtf8(noisePresetFolder() + "/" + fileName + ".sfnoise"), std::ios::binary | std::ios::trunc);
        out << j.dump(true);
        nz.note = out.good() ? std::string(tr("Saved preset")) + " " + fileName : std::string(tr("Could not save the preset"));
        if (out.good()) nz.preset = fileName;
    }
    ImGui::EndDisabled();
    ui::HelpText("Save preset", nullptr,
                 "Saves these settings as a preset in the Library's Noise folder, listed under Presets from then on.",
                 kNoisePath);

    if (!nz.note.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", nz.note.c_str());
        ImGui::PopTextWrapPos();
    }
    if (changed) nz.target = st;
    Demo::popScope();
    ImGui::End();
}

} // namespace sf
