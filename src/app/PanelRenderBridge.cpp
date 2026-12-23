// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Render with...: a still of the scene from a Hydra render delegate the artist already has, through the render
// helper they chose (OpenUSD's usdrecord; ai/RenderBridge.h, docs/design/render-bridge.md). The Render window picks the
// renderer (the helper's own list), the size and the format, runs the helper as its own program (the view stays
// responsive; Stop ends it), shows the still, keeps it in the Renders folder and opens it in the image editor chosen
// in Preferences > Render bridge. Nothing runs until a helper is set up: a found usdrecord is only offered, and a
// helper whose file changed since it was confirmed asks again. A studio policy can turn it all off.
// The same window offers Eevee through the artist's own Blender (ai/RenderBlender.h; opt-in, confirmed once, SHA-pinned):
// a hero still, or a turntable of frames that plays here as a loop, in one of four looks (studio, rim, outdoor, studio clay).
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/OpenUrl.h"
#include "app/Ui.h"

#include "ai/RenderBlender.h"
#include "ai/RenderBridge.h"
#include "core/EnvironmentMath.h"
#include "core/ManagedPolicy.h"
#include "core/Parts.h"
#include "render/GL.h"

#include <IconsLucide.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <future>
#include <limits>
#include <mutex>

namespace sf {

namespace {

namespace rb = renderbridge;
namespace bl = renderbridge::blender;
namespace fs = std::filesystem;
constexpr const char* kPath = "File > Render with";

fs::path fsPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

// Native dialog answers (any thread).
enum class Pick { Helper, Editor, Folder, SaveAs, Blender };
std::mutex g_pickMutex;
std::vector<std::pair<Pick, std::string>> g_picked;
void SDLCALL onPicked(void* userdata, const char* const* files, int) {
    wakeMainLoop();
    if (!files || !files[0]) return;
    std::lock_guard lock(g_pickMutex);
    g_picked.emplace_back(Pick(reinterpret_cast<intptr_t>(userdata)), files[0]);
}
void* pickTag(Pick p) { return reinterpret_cast<void*>(intptr_t(p)); }

// The environment the user started us with (an AppImage's own entries removed), for the programs we start.
std::vector<std::string> userEnvironment() {
    std::vector<std::string> env = opener::cleanEnvironment(opener::startupEnvironment());
    if (env.empty()) env = ai::currentEnvironment(); // (Windows, macOS: no AppImage, nothing captured)
    return env;
}

} // namespace

// "Is this program still the one the user confirmed?" for drawing, every frame. The real check hashes the whole file (Blender's
// exe is over 100 MB: 0.16.14 did it on every frame the Render window was open, which is the laggy cursor), so the window asks
// this instead: the hash is redone only when the file's size or time changed (or the path / confirmed hash did). Starting a
// program still runs the full check (Settings::helperTrusted / blenderTrusted).
struct TrustCache {
    std::string path, sha;
    std::uintmax_t size = 0;
    long long mtime = 0;
    bool known = false, ok = false;
    int hashes = 0; // (how many full hashes were made: a test reads it)
    template <class Full> bool get(const std::string& p, const std::string& confirmed, Full full) {
        if (p.empty() || confirmed.empty()) return false;
        std::error_code ec;
        const std::uintmax_t sz = fs::file_size(fsPath(p), ec);
        const long long mt = ec ? 0 : (long long)fs::last_write_time(fsPath(p), ec).time_since_epoch().count();
        if (ec) return known = false, ok = false; // (gone: not the confirmed file; looked at again next frame)
        if (!known || p != path || confirmed != sha || sz != size || mt != mtime) {
            path = p, sha = confirmed, size = sz, mtime = mt, known = true;
            ok = full();
            ++hashes;
        }
        return ok;
    }
};

struct RenderBridgeUi {
    rb::Settings settings;
    TrustCache helperTrust, blenderTrust;
    bool helperTrustedUi() { return helperTrust.get(settings.helper, settings.helperSha256, [&] { return settings.helperTrusted(); }); }
    bool blenderTrustedUi() { return blenderTrust.get(settings.blender, settings.blenderSha256, [&] { return settings.blenderTrusted(); }); }
    std::string settingsPath; // "" = not saved (UI tests)
    bool open = false;        // the Render window
    // The helper's abilities, read (--help) on a worker after it was confirmed.
    rb::HelperInfo info;
    bool probed = false;
    std::future<rb::HelperInfo> probing;
    // A helper waiting for the user's yes: found on PATH, chosen, or changed since it was confirmed.
    std::string confirmPath;
    bool confirmChanged = false;
    bool renderAfterConfirm = false;
    bool renderAfterProbe = false;
    rb::Job job;
    // Eevee through Blender: what it said about itself (--version, on a worker, after it was confirmed), the prompt for a
    // Blender waiting for the user's yes, the job, and the turntable's frames being kept and previewed.
    bl::Info binfo;
    bool bprobed = false;
    std::future<bl::Info> bprobing;
    std::string bconfirmPath;
    bool bconfirmChanged = false;
    bool bRenderAfterConfirm = false;
    bool bRenderAfterProbe = false;
    bl::Job bjob;
    bl::FrameStrip strip;
    bool lastEevee = false;   // the last render was Eevee's
    bool turntable = false;   // ... and a turntable
    bool keptIsFolder = false;
    int playShown = -1;       // the preview frame in the texture
    rb::State state() const { return lastEevee ? bjob.state() : job.state(); }
    bool anyRunning() const {
        return job.state() == rb::State::Running || bjob.state() == rb::State::Running || strip.running();
    }
    bool eevee() const { return settings.backend == "eevee"; }
    std::string message;      // the last outcome, shown in the window
    std::string kept;         // the finished still in the Renders folder
    std::string shown;        // the image the texture shows
    unsigned texture = 0;
    int texW = 0, texH = 0;

    void save() {
        if (!settingsPath.empty()) settings.save(settingsPath);
    }
    std::string rendersDir() const { return settings.rendersDir.empty() ? rb::defaultRendersDir() : settings.rendersDir; }
};

namespace {

// The window's image: `image` (at most 2048 on a side, whatever the GPU takes) as the texture; the window shapes itself by
// `shapeW` x `shapeH`.
void showImage(RenderBridgeUi& ui, const Image& image, int shapeW, int shapeH) {
    const Image shown = image.downscaled(2048); // (fits any GPU's texture limit; the file keeps every pixel)
    if (!ui.texture) gl::GenTextures(1, &ui.texture);
    gl::BindTexture(GL_TEXTURE_2D, ui.texture);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), shown.width, shown.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                   shown.rgba.data());
    gl::BindTexture(GL_TEXTURE_2D, 0);
    ui.texW = shapeW;
    ui.texH = shapeH;
}


// --- Eevee lighting options (Render window > Lighting options): the Eevee settings one to one, edited in `l` ---

float toSrgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f; }
float toLinear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

// A colour swatch that edits a linear colour as the sRGB the eye expects. True when it changed.
bool colourEdit(const char* id, glm::vec3& linear) {
    float c[3] = {toSrgb(linear.x), toSrgb(linear.y), toSrgb(linear.z)};
    if (!ImGui::ColorEdit3(id, c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) return false;
    linear = {toLinear(c[0]), toLinear(c[1]), toLinear(c[2])};
    return true;
}

bool combo(const char* id, const char* current, const std::vector<std::pair<std::string, std::string>>& items, std::string& value) {
    bool changed = false;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(id, tr(current))) {
        for (const auto& [key, label] : items)
            if (ImGui::Selectable(tr(label.c_str()), value == key) && value != key) {
                value = key;
                changed = true;
            }
        ImGui::EndCombo();
    }
    return changed;
}

// The viewport's lighting as plain numbers for lightingFromViewport: its added lights, else the Lit Sphere / studio light.
bl::ViewportLighting viewportLightingOf(const RenderSettings& s) {
    bl::ViewportLighting v;
    if (s.pbr() && environmentCount() > 0) v.environment = environments()[size_t(std::clamp(s.environment, 0, environmentCount() - 1))].id;
    for (const ViewLight& x : s.lights) v.lights.push_back({x.yaw, x.pitch, x.color, x.intensity, x.shadows});
    v.balance = viewLightsBalance(s.lights);
    v.mainYaw = s.lightYaw, v.mainPitch = s.lightPitch, v.mainIntensity = s.lightIntensity, v.mainAmbient = s.lightAmbient;
    if (!s.pbr()) v.litSphere = s.litsphere;
    v.exposure = s.exposure;
    v.toneMap = toneMapId(s.toneMap);
    v.environmentRotation = s.environmentRotation;
    return v;
}

// How much the lighting box gives up so the Render window ends on the screen: what the window ran past the screen's bottom
// last frame (long translations, a short screen), given back as room returns. The buttons below the box then stay in view.
float gEeveeBoxShrink = 0.0f;
// How much more the box could give up last frame (0: at its floor, or not drawn): an overrun past that moves the window up.
float gEeveeBoxRoom = 0.0f;

bool drawLightingOptions(bl::EeveeLighting& l, const char* path, const RenderSettings& viewport) {
    bool changed = false;
    if (!ImGui::CollapsingHeader(tr("Lighting options"))) return false;
    ImGui::PushID("eevee_lighting");
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("These are Eevee's own lighting settings. Use viewport lighting (below) copies the viewport's lighting into them."));
    ImGui::PopTextWrapPos();

    // The settings scroll in a box of their own, so the window stays on the screen; the buttons below the box stay in view.
    const float fullBox = std::clamp(ImGui::GetMainViewport()->Size.y * 0.30f, 180.0f, 560.0f);
    const float boxFloor = std::min(fullBox, 4.0f * ImGui::GetFrameHeightWithSpacing());
    const float boxHeight = std::max(boxFloor, fullBox - gEeveeBoxShrink);
    gEeveeBoxRoom = boxHeight - boxFloor;
    ImGui::BeginChild("##eevee_scroll", ImVec2(0, boxHeight), ImGuiChildFlags_Borders);
    ImGui::SetNextItemWidth(-1);
    changed |= ui::SliderInside("##exposure", &l.exposure, -5.0f, 5.0f, "Exposure %+.1f EV");
    ui::HelpText("Exposure", nullptr, "Eevee's exposure in stops (EV): up brightens the whole render, down darkens it. 0 is the look's own.", path);
    int n = 0;
    std::vector<std::pair<std::string, std::string>> views;
    const char* const* ids = bl::eeveeViewTransforms(n);
    for (int i = 0; i < n; ++i) views.push_back({ids[i], bl::eeveeViewTransformLabel(ids[i])});
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("View transform"));
    ImGui::SameLine();
    changed |= combo("##view_transform", bl::eeveeViewTransformLabel(l.viewTransform), views, l.viewTransform);
    ui::HelpText("View transform", nullptr,
                 "How Eevee turns light into the picture's colours. Standard keeps your colours as painted; Filmic and AgX roll the "
                 "highlights off and look softer.",
                 path);
    ui::DelayedTooltip("How Eevee turns light into the picture's colours. Standard keeps your colours as painted; Filmic and AgX roll the "
                 "highlights off and look softer.");

    ImGui::SeparatorText(tr("World"));
    std::vector<std::pair<std::string, std::string>> worlds;
    ids = bl::eeveeWorldTypes(n);
    for (int i = 0; i < n; ++i) worlds.push_back({ids[i], bl::eeveeWorldLabel(ids[i])});
    changed |= combo("##world_type", bl::eeveeWorldLabel(l.worldType), worlds, l.worldType);
    ui::HelpText("World", nullptr,
                 "What surrounds the model: a flat colour, a built-in environment (sky, sunset, overcast, softboxes) or HDRI, the light "
                 "of a viewport environment (smoothed: no sharp reflections). It lights the model and fills the background.",
                 path);
    ui::DelayedTooltip("What surrounds the model: a flat colour, a built-in environment (sky, sunset, overcast, softboxes) or HDRI, the light "
                 "of a viewport environment (smoothed: no sharp reflections). It lights the model and fills the background.");
    if (l.worldType == "hdri") { // which of the viewport's environments (their names, as Material > Viewport Shading lists them)
        const auto& envs = environments();
        const int e = findEnvironment(l.environment);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("HDRI"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##hdri", e >= 0 ? envs[size_t(e)].label.c_str() : l.environment.c_str())) {
            for (int i = 0; i < int(envs.size()); ++i)
                if (ImGui::Selectable((envs[size_t(i)].label + "##hdri" + std::to_string(i)).c_str(), i == e) && i != e) {
                    l.environment = envs[size_t(i)].id;
                    changed = true;
                }
            ImGui::EndCombo();
        }
        ui::HelpText("HDRI", nullptr, "The viewport environment whose light this world gives (Material > Viewport Shading lists them).", path);
    }
    changed |= colourEdit("##world_colour", l.worldColour);
    ImGui::SameLine();
    if (l.worldType == "colour") ImGui::TextUnformatted(tr("World colour"));
    else ImGui::TextUnformatted(tr("Environment tint"));
    ImGui::SetNextItemWidth(-1);
    changed |= ui::SliderInside("##world_strength", &l.worldStrength, 0.0f, 5.0f, "World strength %.2f");
    ui::HelpText("World strength", nullptr, "How much light the world gives. Less makes deeper shadows; more fills them in.", path);
    const bool turns = l.worldType == "sunset" || l.worldType == "softboxes" || l.worldType == "hdri";
    ImGui::BeginDisabled(!turns);
    ImGui::SetNextItemWidth(-1);
    changed |= ui::SliderInside("##world_rotation", &l.worldRotation, -180.0f, 180.0f, "Environment rotation %+.0f°");
    ImGui::EndDisabled();
    ui::HelpText("Environment rotation", nullptr,
                 "Turns the environment about the up axis, moving its bright sun or softboxes around the model. Only Sunset, "
                 "Softboxes and HDRI have a bright side to turn; the others look the same from every side.",
                 path);
    ui::DelayedTooltip("Turns the environment about the up axis, moving its bright sun or softboxes around the model. Only Sunset, "
                 "Softboxes and HDRI have a bright side to turn; the others look the same from every side.");

    ImGui::SeparatorText(tr("Lights"));
    ImGui::SetNextItemWidth(-1);
    changed |= ui::SliderInside("##light_strength", &l.lightStrength, 0.0f, 4.0f, "All lights x%.2f");
    ui::HelpText("All lights", nullptr, "A multiplier over every light's power below (1 = as set).", path);
    ImGui::SetNextItemWidth(-1);
    changed |= ui::SliderInside("##light_angle", &l.lightAngle, -180.0f, 180.0f, "Turn all lights %+.0f°");
    ui::HelpText("Turn all lights", nullptr, "Turns every light around the model together, keeping how they sit against each other.", path);
    int removeAt = -1;
    for (size_t i = 0; i < l.lights.size(); ++i) {
        bl::EeveeLight& x = l.lights[i];
        ImGui::PushID(int(i));
        changed |= ImGui::Checkbox("##on", &x.on);
        ui::HelpText("Light on", nullptr, "Switch this light on or off.", path);
        ImGui::SameLine();
        const std::string title = std::string(tr("Light")) + " " + std::to_string(i + 1) + " - " + tr(bl::eeveeKindLabel(x.kind));
        if (ImGui::TreeNodeEx((title + "###light").c_str(), i == 0 ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None)) {
            for (const char* k : {"area", "sun", "point"}) {
                if (k != std::string("area")) ImGui::SameLine();
                if (ImGui::RadioButton((std::string(tr(bl::eeveeKindLabel(k))) + "##kind").c_str(), x.kind == k) && x.kind != k) {
                    x.kind = k;
                    if (x.kind == "sun") x.power = 3.0f, x.size = 2.5f;
                    else x.power = 100.0f, x.size = 1.5f;
                    changed = true;
                }
            }
            ui::HelpText("Light kind", nullptr,
                         "Area: a soft panel facing the model. Sun: parallel light from far away. Point: a small bulb. Changing the kind "
                         "sets a usual power and size.",
                         path);
            ImGui::SetNextItemWidth(-1);
            changed |= ui::SliderInside("##azimuth", &x.azimuth, -180.0f, 180.0f, "Angle %+.0f°");
            ui::HelpText("Light angle", nullptr, "Where the light sits around the model: 0 in front, + to the right, 180 behind.", path);
            ImGui::SetNextItemWidth(-1);
            changed |= ui::SliderInside("##elevation", &x.elevation, -90.0f, 90.0f, "Height %+.0f°");
            ui::HelpText("Light height", nullptr, "How high the light is: 0 level with the model, 90 straight above.", path);
            if (x.kind != "sun") {
                ImGui::SetNextItemWidth(-1);
                changed |= ui::SliderInside("##distance", &x.distance, 1.0f, 12.0f, "Distance %.1f");
                ui::HelpText("Light distance", nullptr, "How far the light is, in model sizes. Moving it never changes how bright it is.", path);
            }
            ImGui::SetNextItemWidth(-1);
            if (x.kind == "sun") changed |= ui::SliderInside("##power", &x.power, 0.0f, 20.0f, "Strength %.2f");
            else changed |= ui::SliderInside("##power", &x.power, 0.0f, 3000.0f, "Power %.0f", ImGuiSliderFlags_Logarithmic);
            ui::HelpText("Light power", nullptr, "How strong the light is (watts for a model of size 1; the sun: its strength).", path);
            ImGui::SetNextItemWidth(-1);
            if (x.kind == "sun") changed |= ui::SliderInside("##size", &x.size, 0.0f, 30.0f, "Softness %.1f°");
            else changed |= ui::SliderInside("##size", &x.size, 0.05f, 6.0f, "Size %.2f");
            ui::HelpText("Light size", nullptr, "A bigger light makes softer shadows (the sun: how wide it looks, in degrees).", path);
            changed |= colourEdit("##colour", x.colour);
            ImGui::SameLine();
            ImGui::TextUnformatted(tr("Light colour"));
            changed |= ImGui::Checkbox(tr("Shadows##light"), &x.shadow);
            ui::HelpText("Light shadows", nullptr, "This light casts a shadow of the model.", path);
            ImGui::SameLine();
            if (ImGui::Button(tr("Remove light"))) removeAt = int(i);
            ui::HelpText("Remove light", nullptr, "Delete this light from the list.", path);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    if (removeAt >= 0) {
        l.lights.erase(l.lights.begin() + removeAt);
        changed = true;
    }
    ImGui::EndChild();
    if (ImGui::Button(tr("Use viewport lighting"), ImVec2(-1, 0))) {
        const std::string look = l.look;
        l = bl::lightingFromViewport(viewportLightingOf(viewport), l);
        l.look = look;
        changed = true;
    }
    ui::HelpText("Use viewport lighting", nullptr,
                 "Copy the viewport's lighting into these options: its lights (direction, colour, strength, shadow on or off), "
                 "exposure and tone map, and the light of its PBR environment or its Lit Sphere.",
                 path);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("ACES becomes Filmic, 0.7 EV brighter to match. An HDRI or Lit Sphere comes as its soft light, without sharp reflections; shadow strength, ambient occlusion and roughness are not read."));
    ImGui::PopTextWrapPos();
    ImGui::BeginDisabled(l.lights.size() >= size_t(bl::kMaxEeveeLights));
    if (ImGui::Button(tr("Add light"), ImVec2(ImGui::GetContentRegionAvail().x * 0.5f - 2.0f, 0))) {
        bl::EeveeLight x;
        x.azimuth = -40.0f, x.elevation = 35.0f, x.power = 100.0f, x.size = 1.5f;
        l.lights.push_back(x);
        changed = true;
    }
    ImGui::EndDisabled();
    ui::HelpText("Add light", nullptr, "Add another light (up to 8).", path);
    ImGui::SameLine();
    if (ImGui::Button(tr("Reset to look"), ImVec2(-1, 0))) {
        l = bl::presetLighting(l.look);
        changed = true;
    }
    ui::HelpText("Reset to look", nullptr, "Put every lighting value back to the look chosen above (Studio, Rim or Outdoor).", path);
    ImGui::PopID();
    if (changed) bl::clampLighting(l);
    return changed;
}

} // namespace

bool App::renderBridgeSetUp() const {
    return renderBridge_ && (!renderBridge_->settings.helper.empty() || !renderBridge_->settings.blender.empty());
}

void App::registerRenderBridgeUi() {
    renderBridge_ = std::make_shared<RenderBridgeUi>();
    RenderBridgeUi& r = *renderBridge_;
    if (!uiConfigDeterministic_) { // UI tests never read or write the artist's settings
        r.settingsPath = rb::defaultSettingsPath();
        r.settings = rb::Settings::load(r.settingsPath);
    } else {
        r.settings.rendersDir = "sf_ui_renders"; // (the working directory: never the artist's Pictures folder)
    }
    using T = ParamSpec::Type;
    const auto withEevee = [](std::vector<ParamSpec> keys) { // (the Eevee lighting keys, shared with sculptforge-cli)
        std::vector<ParamSpec> eevee = bl::eeveeParams();
        keys.insert(keys.end(), eevee.begin(), eevee.end());
        return keys;
    };
    commands_.add({"render_bridge",
                   "Render a still of the visible Parts from the current view with a Hydra render delegate, through "
                   "the render helper set up in Preferences > Render bridge (OpenUSD's usdrecord). Runs in the "
                   "background; the still shows in the Render window, is kept in the Renders folder and opens in the "
                   "image editor when that is on. backend=eevee renders with the Blender set up in Preferences > Render "
                   "bridge instead: mode=still (a hero still) or mode=turntable (frames, kept in a folder in the Renders "
                   "folder), in the look studio, rim, outdoor or studio_clay. A studio policy can turn this off.",
                   withEevee({{"renderer", T::String, "A renderer the helper lists. Default: the one chosen in the Render window.", false},
                    {"backend", T::String, "hydra (a render helper's renderers, default) or eevee (Blender).", false},
                    {"look", T::String, "Eevee lighting: studio, rim, outdoor or studio_clay.", false},
                    {"mode", T::String, "Eevee: still (default) or turntable.", false},
                    {"frames", T::Number, "Eevee turntable frames (2-120). Default 36.", false},
                    {"width", T::Number, "Width in pixels (16-16384).", false},
                    {"height", T::Number, "Height in pixels (16-16384).", false},
                    {"format", T::String, "png or exr.", false},
                    {"light", T::Bool, "The studio light (key, fill, rim, dome; Hydra). Eevee lights: lights, light_strength.", false}}),
                   [this](Document& doc, const Args& a) -> CommandResult {
                       RenderBridgeUi& ui = *renderBridge_;
                       if (a.count("backend")) {
                           const std::string b = argString(a, "backend");
                           if (b != "hydra" && b != "eevee") return {false, "backend must be hydra or eevee"};
                           ui.settings.backend = b;
                       }
                       if (a.count("look")) {
                           bl::Look look;
                           if (!bl::parseLook(argString(a, "look"), look)) return {false, "look must be studio, rim, outdoor or studio_clay"};
                           ui.settings.look = bl::lookId(look);
                       }
                       {   // The Eevee lighting keys go into the project's lighting (the Render window shows them).
                           bool any = a.count("look") > 0;
                           for (const ParamSpec& p : bl::eeveeParams()) any = any || a.count(p.name) > 0;
                           if (any) {
                               bl::EeveeLighting light = bl::documentLighting(doc, ui.settings.look);
                               if (const std::string bad = bl::applyEeveeArgs(light, a); !bad.empty()) return {false, bad};
                               bl::storeDocumentLighting(doc, light);
                               ui.settings.look = light.look;
                           }
                       }
                       if (a.count("frames")) ui.settings.frames = std::clamp(int(argNumber(a, "frames", 36)), 2, bl::kMaxFrames);
                       if (ui.eevee()) {
                           const std::string m = argString(a, "mode", "still");
                           if (m != "still" && m != "turntable") return {false, "mode must be still or turntable"};
                           ui.turntable = m == "turntable";
                       }
                       if (a.count("renderer")) ui.settings.renderer = argString(a, "renderer");
                       const int maxSide = ui.eevee() ? bl::kMaxSide : 16384; // (Eevee renders are at most 4096 a side)
                       if (a.count("width")) ui.settings.width = std::clamp(int(argNumber(a, "width", 1920)), 16, maxSide);
                       if (a.count("height")) ui.settings.height = std::clamp(int(argNumber(a, "height", 1080)), 16, maxSide);
                       if (a.count("width") || a.count("height")) ui.settings.matchView = false;
                       if (a.count("format")) {
                           const std::string f = argString(a, "format");
                           if (f != "png" && f != "exr") return {false, "format must be png or exr"};
                           ui.settings.format = f;
                       }
                       if (a.count("light")) ui.settings.studioLight = argBool(a, "light", true);
                       return startRenderBridge();
                   }});
    commands_.add({"render_bridge_cancel", "Stop the render that is running (Render with...).", {},
                   [this](Document&, const Args&) -> CommandResult {
                       RenderBridgeUi& ui = *renderBridge_;
                       if (ui.bjob.state() == rb::State::Running) {
                           ui.bjob.cancel();
                           ui.message = "Render stopped";
                           return {true, "Render stopped"};
                       }
                       if (ui.job.state() != rb::State::Running) return {true, "No render is running"};
                       ui.job.cancel();
                       ui.message = "Render stopped";
                       return {true, "Render stopped"};
                   }});

    auto add = [this](const char* id, const char* label, const char* icon, std::function<void()> run,
                      std::function<bool()> enabled, const char* description, const char* command) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = kPath;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    auto allowed = [] { return policy::renderBridgeAllowed(); };
    add("file.render_with", "Render with... (preview)", ICON_LC_APERTURE,
        [this] {
            if (policy::renderBridgeAllowed()) renderBridge_->open = true;
        },
        allowed,
        "Render a still from this view with a renderer you have installed (any Hydra render delegate your USD tools "
        "find), then see it here, keep it and open it in your image editor.",
        "render_bridge");
    add("render.start", "Render", ICON_LC_APERTURE, [this] { runCommand("render_bridge"); },
        [this] { return policy::renderBridgeAllowed() && !renderBridge_->anyRunning(); },
        "Render the visible Parts from the current view with the chosen renderer.", "render_bridge");
    add("render.stop", "Stop", ICON_LC_X, [this] { runCommand("render_bridge_cancel"); },
        [this] { return renderBridge_->job.state() == rb::State::Running || renderBridge_->bjob.state() == rb::State::Running; },
        "Stop the render.", "render_bridge_cancel");
    add("render.eevee_still", "Hero Still", ICON_LC_APERTURE,
        [this] { runCommand("render_bridge", {{"backend", std::string("eevee")}, {"mode", std::string("still")}}); },
        [this] { return policy::renderBridgeAllowed() && !renderBridge_->anyRunning(); },
        "One still of this view with Eevee, in the look you picked (it saves a PNG in the Renders folder).", "render_bridge");
    add("render.eevee_turntable", "Turntable", ICON_LC_ROTATE_3D,
        [this] { runCommand("render_bridge", {{"backend", std::string("eevee")}, {"mode", std::string("turntable")}}); },
        [this] { return policy::renderBridgeAllowed() && !renderBridge_->anyRunning(); },
        "A turn around the model with Eevee, in the look you picked: the frames are saved in a folder in the Renders "
        "folder and play here as a loop.",
        "render_bridge");
    add("render.use_eevee", "Use Eevee (Blender)", ICON_LC_APERTURE,
        [this] {
            renderBridge_->settings.backend = "eevee";
            renderBridge_->save();
        },
        allowed, "Render with Eevee through your own Blender 3.6 or newer: a hero still or a turntable.", "");
    add("render.use_hydra", "Back to Renderers", ICON_LC_UNDO_2,
        [this] {
            renderBridge_->settings.backend = "hydra";
            renderBridge_->save();
        },
        [this] { return renderBridge_->eevee() && !renderBridge_->anyRunning(); },
        "Go back to the renderers your render helper finds.", "");
    add("render.choose_blender", "Choose Blender...", nullptr,
        [this] { dialogs::openFile(onPicked, pickTag(Pick::Blender), window_, nullptr, 0, nullptr, false); }, allowed,
        "Choose your Blender (3.6 or newer). It runs as its own program, headless, only to render; nothing runs "
        "until you choose it.",
        "");
    add("render.use_found_blender", "Use Found", nullptr,
        [this] {
            RenderBridgeUi& ui = *renderBridge_;
            ui.bconfirmPath = bl::foundBlender();
            ui.bconfirmChanged = false;
        },
        [] { return policy::renderBridgeAllowed() && !bl::foundBlender().empty(); },
        "Use the Blender found on your computer (you confirm it before it runs).", "");
    add("render.open_editor", "Open in Image Editor", ICON_LC_IMAGE, [this] { openRenderInEditor(); },
        [this] { return !renderBridge_->kept.empty() && !renderBridge_->keptIsFolder; },
        "Open the still in the image editor chosen in Preferences > Render bridge (else your system's default).", "");
    add("render.show_folder", "Show Folder", ICON_LC_FOLDER_OPEN,
        [this] {
            const std::string dir = renderBridge_->keptIsFolder ? renderBridge_->kept : renderBridge_->rendersDir();
            std::string url = dir.rfind('/', 0) == 0 ? "file://" : "file:///";
            url += dir;
            if (!dialogs::openUrl(url.c_str())) status_ = "Renders are kept in " + dir;
        },
        [this] { return !renderBridge_->kept.empty(); }, "Open the folder the stills are kept in.", "");
    add("render.save_as", "Save As...", ICON_LC_SAVE,
        [this] {
            const bool exr = fsPath(renderBridge_->kept).extension() == ".exr";
            static const SDL_DialogFileFilter png[] = {{"PNG image", "png"}}, exr_[] = {{"OpenEXR image", "exr"}};
            dialogs::saveFile(onPicked, pickTag(Pick::SaveAs), window_, exr ? exr_ : png, 1, nullptr);
        },
        [this] { return !renderBridge_->kept.empty() && !renderBridge_->keptIsFolder; }, "Save a copy of the still somewhere else.",
        "");
    add("render.choose_helper", "Choose Helper...", nullptr,
        [this] { dialogs::openFile(onPicked, pickTag(Pick::Helper), window_, nullptr, 0, nullptr, false); }, allowed,
        "Choose the program that renders: OpenUSD's usdrecord (from your USD install, a USD Python bundle or your "
        "studio's tools). It runs as its own program with the renderers your USD install finds.",
        "");
    add("render.use_found", "Use Found", nullptr,
        [this] {
            RenderBridgeUi& ui = *renderBridge_;
            ui.confirmPath = rb::foundHelper();
            ui.confirmChanged = false;
        },
        [] { return policy::renderBridgeAllowed() && !rb::foundHelper().empty(); },
        "Use the usdrecord found on your PATH (you confirm it before it runs).", "");
    add("render.choose_editor", "Choose Editor...", nullptr,
        [this] { dialogs::openFile(onPicked, pickTag(Pick::Editor), window_, nullptr, 0, nullptr, false); }, nullptr,
        "Choose the image editor finished stills open in: any program.", "");
    add("render.clear_editor", "System Default", nullptr,
        [this] {
            renderBridge_->settings.editor.clear();
            renderBridge_->save();
        },
        [this] { return !renderBridge_->settings.editor.empty(); },
        "Open stills with your system's default program for images.", "");
    add("render.choose_folder", "Choose Folder...", nullptr,
        [this] { dialogs::openFolder(onPicked, pickTag(Pick::Folder), window_, nullptr, false); }, nullptr,
        "Choose where finished stills are kept.", "");
}

// Starts a render with the window's settings from the current view, or asks to confirm the helper first.
CommandResult App::startRenderBridge() {
    RenderBridgeUi& ui = *renderBridge_;
    std::string why;
    if (!policy::renderBridgeAllowed(&why)) return {false, why};
    if (ui.anyRunning()) return {false, "A render is already running - Stop it first"};
    ui.open = true;
    if (ui.eevee()) { // Eevee through Blender: confirmed once (SHA-256), then asked what it is, then rendered
        if (ui.settings.blender.empty()) {
            ui.message = "Set up Blender first (Choose Blender... in the Render window)";
            return {false, ui.message};
        }
        if (!ui.settings.blenderTrusted()) { // changed (or never confirmed): the user says yes again before it runs
            ui.bconfirmPath = ui.settings.blender;
            ui.bconfirmChanged = true;
            ui.bRenderAfterConfirm = true;
            return {true, "Blender changed since you confirmed it - confirm it to render"};
        }
        if (!ui.bprobed) {
            if (!ui.bprobing.valid())
                ui.bprobing = std::async(std::launch::async, [path = ui.settings.blender, sha = ui.settings.blenderSha256,
                                                              env = userEnvironment()] { return bl::probe(path, sha, env); });
            ui.bRenderAfterProbe = true;
            return {true, "Asking Blender for its version, then rendering"};
        }
        if (!ui.binfo.ok) {
            ui.message = ui.binfo.error;
            return {false, ui.message};
        }
        bl::Request req;
        if (!bl::parseLook(ui.settings.look, req.look)) req.look = bl::Look::Studio;
        req.lighting = bl::documentLighting(doc_, ui.settings.look); // (the project's, else the look's)
        bl::parseLook(req.lighting.look, req.look);
        req.mode = ui.turntable ? bl::Mode::Turntable : bl::Mode::Still;
        req.frames = ui.settings.frames;
        const CanvasRect c = canvasRect();
        req.width = std::clamp(ui.settings.width, 16, bl::kMaxSide);
        req.height = ui.settings.matchView && c.w > 0 && c.h > 0
                         ? std::clamp(int(std::lround(req.width * c.h / c.w)), 16, bl::kMaxSide)
                         : std::clamp(ui.settings.height, 16, bl::kMaxSide);
        req.view.cameraToWorld = glm::inverse(camera_.view());
        req.view.fovY = camera_.fovY;
        req.view.ortho = camera_.ortho;
        req.view.orthoHalfHeight = camera_.distance * std::tan(camera_.fovY * 0.5f);
        req.view.shift = camera_.shift;
        req.view.nearClip = camera_.distance * 0.01f;
        req.view.farClip = camera_.distance * 100.0f;
        const auto objects = visiblePartObjects(doc_, true);
        AABB box;
        for (const MeshObjectRef& o : objects) {
            const AABB b = o.mesh->bounds();
            for (int k = 0; k < 8; ++k)
                box.expand(glm::vec3(o.transform * glm::vec4(k & 1 ? b.max.x : b.min.x, k & 2 ? b.max.y : b.min.y,
                                                             k & 4 ? b.max.z : b.min.z, 1.0f)));
        }
        if (!objects.empty()) {
            req.boxMin = box.min;
            req.boxMax = box.max;
        }
        std::string err;
        if (!ui.bjob.start(ui.settings.blender, ui.settings.blenderSha256, ui.binfo, req, objects, doc_.assetName(),
                           userEnvironment(), err)) {
            ui.message = err;
            return {false, err};
        }
        ui.lastEevee = true;
        ui.message.clear();
        return {true, std::string("Rendering ") + (ui.turntable ? "a turntable" : "a hero still") + " with Eevee (" +
                          bl::lookLabel(req.look) + ")"};
    }
    ui.lastEevee = false;
    if (ui.settings.helper.empty()) {
        ui.message = "Set up a render helper first (Preferences > Render bridge)";
        return {false, ui.message};
    }
    if (!ui.settings.helperTrusted()) { // changed (or never confirmed): the user says yes again before it runs
        ui.confirmPath = ui.settings.helper;
        ui.confirmChanged = true;
        ui.renderAfterConfirm = true;
        return {true, "The render helper changed since you confirmed it - confirm it to render"};
    }
    if (!ui.probed) { // (a first render: read what the helper can do on a worker, then render)
        if (!ui.probing.valid())
            ui.probing = std::async(std::launch::async, [path = ui.settings.helper, sha = ui.settings.helperSha256,
                                                          env = userEnvironment()] { return rb::probeTrusted(path, sha, env); });
        ui.renderAfterProbe = true;
        return {true, "Reading what the render helper can do, then rendering"};
    }
    if (!ui.info.ok) {
        ui.message = ui.info.error;
        return {false, ui.message};
    }
    rb::Request req;
    req.renderer = ui.settings.renderer;
    if (!req.renderer.empty() && std::find(ui.info.renderers.begin(), ui.info.renderers.end(), req.renderer) == ui.info.renderers.end())
        req.renderer.clear(); // (the helper no longer lists it: its default)
    const CanvasRect c = canvasRect();
    req.width = ui.settings.width;
    req.height = ui.settings.matchView && c.w > 0 && c.h > 0 ? std::clamp(int(std::lround(req.width * c.h / c.w)), 16, 16384)
                                                             : ui.settings.height;
    req.format = ui.settings.format;
    req.studioLight = ui.settings.studioLight;
    req.view.cameraToWorld = glm::inverse(camera_.view());
    req.view.fovY = camera_.fovY;
    req.view.ortho = camera_.ortho;
    req.view.orthoHalfHeight = camera_.distance * std::tan(camera_.fovY * 0.5f);
    req.view.shift = camera_.shift;
    req.view.nearClip = camera_.distance * 0.01f;
    req.view.farClip = camera_.distance * 100.0f;
    std::string err;
    if (!ui.job.start(ui.settings.helper, ui.info, req, visiblePartObjects(doc_, true), doc_.assetName(), userEnvironment(), err)) {
        ui.message = err;
        return {false, err};
    }
    ui.message.clear();
    return {true, "Rendering " + std::to_string(req.width) + " x " + std::to_string(req.height) +
                      (req.renderer.empty() ? "" : " with " + req.renderer)};
}

void App::openRenderInEditor() {
    RenderBridgeUi& ui = *renderBridge_;
    if (ui.kept.empty()) return;
    if (ui.settings.editor.empty()) {
        std::string url = ui.kept.rfind('/', 0) == 0 ? "file://" : "file:///";
        url += ui.kept;
        if (!dialogs::openUrl(url.c_str())) status_ = "Saved " + ui.kept;
        return;
    }
    std::string program = ui.settings.editor;
    std::vector<std::string> args = {ui.kept};
#ifdef __APPLE__
    if (fsPath(program).extension() == ".app") { // an application bundle: Launch Services opens the file with it
        args = {"-a", program, ui.kept};
        program = "/usr/bin/open";
    }
#endif
    ai::ChildProcess editor;
    editor.setEnvironment(rb::cleanEnvironment(userEnvironment()));
    std::string err;
    if (!editor.start(program, args, "", {}, err)) {
        status_ = "Couldn't open the image editor: " + err;
        return;
    }
    editor.detach(); // (it runs on after us)
    status_ = "Opened in " + utf8(fsPath(ui.settings.editor).filename());
}

void App::pollRenderBridge() {
    if (!renderBridge_) return;
    RenderBridgeUi& ui = *renderBridge_;
    std::vector<std::pair<Pick, std::string>> picked;
    {
        std::lock_guard lock(g_pickMutex);
        picked.swap(g_picked);
    }
    for (auto& [kind, path] : picked) {
        switch (kind) {
        case Pick::Helper: { // chosen in a file dialog: the choice is the confirmation, its fingerprint is kept
            std::error_code ec;
            const std::string abs = utf8(fs::absolute(fsPath(path), ec));
            ui.settings.helper = abs;
            ui.settings.helperSha256 = rb::fileFingerprint(abs);
            ui.save();
            ui.probed = false;
            ui.message.clear(); // ("Set up a render helper first" is answered; the probe says if it can't run)
            ui.probing = std::async(std::launch::async, [abs, sha = ui.settings.helperSha256, env = userEnvironment()] {
                return rb::probeTrusted(abs, sha, env);
            });
            status_ = "Render helper: " + abs;
            break;
        }
        case Pick::Blender: { // chosen in a file dialog: the choice is the confirmation, its fingerprint is kept
            std::error_code ec;
            const std::string abs = bl::resolveProgram(utf8(fs::absolute(fsPath(path), ec)));
            ui.settings.blender = abs;
            ui.settings.blenderSha256 = rb::fileFingerprint(abs);
            ui.settings.backend = "eevee";
            ui.save();
            ui.bprobed = false;
            ui.message.clear();
            ui.bprobing = std::async(std::launch::async, [abs, sha = ui.settings.blenderSha256, env = userEnvironment()] {
                return bl::probe(abs, sha, env);
            });
            status_ = "Blender: " + abs;
            break;
        }
        case Pick::Editor:
            ui.settings.editor = path;
            ui.save();
            status_ = "Image editor: " + path;
            break;
        case Pick::Folder:
            ui.settings.rendersDir = path;
            ui.save();
            status_ = "Renders are kept in " + path;
            break;
        case Pick::SaveAs: {
            std::error_code ec;
            fs::copy_file(fsPath(ui.kept), fsPath(path), fs::copy_options::overwrite_existing, ec);
            status_ = ec ? "Couldn't save " + path + ": " + ec.message() : "Saved " + path;
            break;
        }
        }
    }
    if (ui.probing.valid() && ui.probing.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        ui.info = ui.probing.get();
        ui.probed = true;
        if (!ui.info.ok) ui.message = ui.info.error;
        else if (!ui.settings.renderer.empty() &&
                 std::find(ui.info.renderers.begin(), ui.info.renderers.end(), ui.settings.renderer) == ui.info.renderers.end())
            ui.settings.renderer.clear();
        if (ui.renderAfterProbe) {
            ui.renderAfterProbe = false;
            if (ui.info.ok) runCommand("render_bridge");
        }
    }
    if (ui.bprobing.valid() && ui.bprobing.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        ui.binfo = ui.bprobing.get();
        ui.bprobed = true;
        if (!ui.binfo.ok) ui.message = ui.binfo.error;
        if (ui.bRenderAfterProbe) {
            ui.bRenderAfterProbe = false;
            if (ui.binfo.ok) startRenderBridge();
        }
    }
    pollEevee();
    if (ui.job.state() != rb::State::Running) return;
    const rb::State st = ui.job.poll();
    if (st == rb::State::Running) return;
    if (st == rb::State::Failed) {
        ui.message = ui.job.error();
        status_ = "Render failed (see the Render window)";
        return;
    }
    if (st != rb::State::Done) return;
    Image image;
    std::string err;
    if (!rb::loadImage(ui.job.image(), image, err)) {
        ui.message = err;
        status_ = "Render failed: " + err;
        return;
    }
    ui.kept = rb::keepRender(ui.job.image(), ui.rendersDir(), doc_.assetName(), err);
    if (ui.kept.empty()) ui.kept = ui.job.image(); // (still shown and openable from the job folder)
    showImage(ui, image, image.width, image.height);
    ui.keptIsFolder = false;
    ui.playShown = -1;
    ui.shown = ui.kept;
    char secs[32];
    std::snprintf(secs, sizeof secs, "%.1f", ui.job.elapsedSeconds());
    ui.message = "Saved " + ui.kept;
    status_ = "Rendered in " + std::string(secs) + " s: " + ui.kept;
    if (ui.settings.openInEditor) openRenderInEditor();
}

// Eevee: the job's end (a still is read once, safely, shown and kept; a turntable's frames go to the strip, which keeps them
// in a folder and previews them one at a time), then the turntable's loop.
void App::pollEevee() {
    RenderBridgeUi& ui = *renderBridge_;
    if (ui.bjob.state() == rb::State::Running) {
        const rb::State st = ui.bjob.poll();
        if (st == rb::State::Failed) {
            ui.message = ui.bjob.error();
            status_ = "Render failed (see the Render window)";
        } else if (st == rb::State::Done && ui.bjob.mode() == bl::Mode::Still) {
            std::string bytes, err;
            Image image;
            if (!bl::readJobFile(ui.bjob.still(), bytes, err) || !bl::decodeJobImage(bytes, image, err)) {
                ui.message = err;
                status_ = "Render failed: " + err;
                return;
            }
            ui.kept = rb::keepRenderBytes(bytes, ".png", ui.rendersDir(), doc_.assetName(), err);
            if (ui.kept.empty()) {
                ui.message = err;
                status_ = "Couldn't keep the render: " + err;
                return;
            }
            showImage(ui, image, image.width, image.height);
            ui.keptIsFolder = false;
            ui.playShown = -1;
            ui.shown = ui.kept;
            char secs[32];
            std::snprintf(secs, sizeof secs, "%.1f", ui.bjob.elapsedSeconds());
            ui.message = "Saved " + ui.kept;
            status_ = "Rendered in " + std::string(secs) + " s: " + ui.kept;
            if (ui.settings.openInEditor) openRenderInEditor();
        } else if (st == rb::State::Done) { // a turntable
            ui.strip.start(ui.bjob.frames(), ui.rendersDir(), doc_.assetName());
            ui.kept = ui.strip.folder();
            ui.keptIsFolder = true;
            ui.playShown = -1;
            ui.shown.clear();
            ui.message = ui.kept.empty() ? ui.strip.error() : "Saving " + std::to_string(ui.bjob.frames().size()) + " frames in " + ui.kept;
            status_ = ui.message;
        }
    }
    if (!ui.keptIsFolder || ui.kept.empty()) return;
    const int n = ui.strip.ready();
    if (n > 0 && ui.open) { // the loop: 12 frames a second over the previews made so far
        const int index = int(double(SDL_GetTicksNS()) * 1e-9 * 12.0) % n;
        if (index != ui.playShown) {
            if (const auto f = ui.strip.frame(index)) {
                showImage(ui, *f, f->width, f->height);
                ui.playShown = index;
                ui.shown = ui.kept;
            }
        }
        redrawIn(1.0 / 12.0);
    }
    if (!ui.strip.running() && ui.message.rfind("Saving", 0) == 0) {
        const std::string err = ui.strip.error();
        ui.message = err.empty() ? "Saved " + std::to_string(ui.strip.ready()) + " frames in " + ui.kept : err;
        status_ = err.empty() ? ui.message : "Frames not saved: " + err;
    }
}

void App::shutdownRenderBridge() {
    if (renderBridge_ && renderBridge_->texture) gl::DeleteTextures(1, &renderBridge_->texture);
    if (renderBridge_) renderBridge_->texture = 0;
}

bool App::renderBridgeBusy() const { return renderBridge_ && renderBridge_->anyRunning(); }

double App::renderBridgeTestValue(const std::string& name) {
    const double none = std::numeric_limits<double>::quiet_NaN();
    if (!renderBridge_) return none;
    RenderBridgeUi& ui = *renderBridge_;
    if (name == "render_bridge_state") return double(int(ui.state())); // 0 idle, 1 running, 2 done, 3 failed, 4 stopped
    if (name == "render_bridge_eevee") return ui.eevee() ? 1.0 : 0.0;
    if (name == "render_bridge_blender_ready") return ui.blenderTrustedUi() ? 1.0 : 0.0;
    if (name == "render_bridge_trust_hashes") return double(ui.blenderTrust.hashes + ui.helperTrust.hashes);
    if (name == "render_bridge_blender_version") return ui.binfo.ok ? double(ui.binfo.version.major * 100 + ui.binfo.version.minor) : 0.0;
    if (name == "render_bridge_blender_confirm") return ui.bconfirmPath.empty() ? 0.0 : 1.0;
    if (name == "render_bridge_frames") return double(ui.strip.ready());
    if (name == "render_bridge_frames_done") return double(ui.bjob.framesDone());
    if (name == "render_bridge_window") return ui.open ? 1.0 : 0.0;
    if (name == "render_bridge_above_view") { // px the window's top sits above the 3D view (over the menus or tool bar); 0 = under them
        const ImGuiWindow* w = ImGui::FindWindowByName(tr("Render##render_bridge"));
        return w && ui.open ? std::max(0.0, double(canvasRect().y - w->Pos.y)) : 0.0;
    }
    if (name == "render_bridge_confirm") return ui.confirmPath.empty() ? 0.0 : 1.0;
    if (name == "render_bridge_ready") return ui.helperTrustedUi() ? 1.0 : 0.0;
    if (name == "render_bridge_renderers") return double(ui.info.renderers.size());
    if (name == "render_bridge_shown") return ui.texture && !ui.shown.empty() ? double(ui.texW) : 0.0;
    if (name == "render_bridge_exposure" || name == "render_bridge_world_rotation" || name == "render_bridge_lights" ||
        name == "render_bridge_light0_azimuth" || name == "render_bridge_world_hdri") {
        const bl::EeveeLighting l = bl::documentLighting(doc_, ui.settings.look);
        if (name == "render_bridge_world_hdri") return l.worldType == "hdri" ? 1.0 : 0.0;
        if (name == "render_bridge_exposure") return double(l.exposure);
        if (name == "render_bridge_world_rotation") return double(l.worldRotation);
        if (name == "render_bridge_lights") return double(l.lights.size());
        return l.lights.empty() ? none : double(l.lights[0].azimuth);
    }
    if (name == "render_bridge_command") return commands_.find("render_bridge") ? 1.0 : 0.0;
    return none;
}

// Preferences > Render bridge: the helper, the image editor, where stills are kept.
void App::drawRenderBridgePrefs() {
    if (!renderBridge_) return;
    RenderBridgeUi& ui = *renderBridge_;
    std::string why;
    if (!policy::renderBridgeAllowed(&why)) {
        ImGui::TextDisabled("%s", tr("Turned off by your studio's policy"));
        return;
    }
    const float avail = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    auto pathRow = [](const char* label, const std::string& path, const char* none) {
        ImGui::TextUnformatted(tr(label));
        ImGui::SameLine();
        if (path.empty()) ImGui::TextDisabled("%s", tr(none));
        else ImGui::TextDisabled("%s", utf8(fsPath(path).filename()).c_str());
        if (!path.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", path.c_str());
    };
    pathRow("Render helper", ui.settings.helper, "not set up");
    if (!ui.settings.helper.empty() && !ui.helperTrustedUi())
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.4f, 1.0f), "%s", tr("Changed since you confirmed it"));
    ui::ActionButton(*this, "render.choose_helper", ImVec2((avail - gap) * 0.5f, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "render.use_found", ImVec2(-1, 0));
    pathRow("Blender (for Eevee)", ui.settings.blender, "not set up");
    if (!ui.settings.blender.empty() && !ui.blenderTrustedUi())
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.4f, 1.0f), "%s", tr("Changed since you confirmed it"));
    ui::ActionButton(*this, "render.choose_blender", ImVec2((avail - gap) * 0.5f, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "render.use_found_blender", ImVec2(-1, 0));
    pathRow("Image editor", ui.settings.editor, "system default");
    ui::ActionButton(*this, "render.choose_editor", ImVec2((avail - gap) * 0.5f, 0));
    ImGui::SameLine();
    ui::ActionButton(*this, "render.clear_editor", ImVec2(-1, 0));
    pathRow("Renders folder", ui.rendersDir(), "");
    ui::ActionButton(*this, "render.choose_folder", ImVec2(-1, 0));
}

void App::drawRenderBridgeOverlay() {
    if (!renderBridge_) return;
    RenderBridgeUi& ui = *renderBridge_;
    const float s = uiScale_;
    const CanvasRect c = canvasRect();
    if (!policy::renderBridgeAllowed()) {
        ui.open = false;
        ui.confirmPath.clear();
        ui.bconfirmPath.clear();
    }
    // The Blender prompt: nothing runs until the user says yes to this exact file.
    if (!ui.bconfirmPath.empty()) {
        ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + c.h * 0.4f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(460 * s, 0), ImGuiCond_Always);
        if (ImGui::Begin("##render_blender_confirm", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove)) {
            ImGui::TextUnformatted(tr(ui.bconfirmChanged ? "Blender changed" : "Use this Blender?"));
            ImGui::Spacing();
            ImGui::TextWrapped("%s", ui.bconfirmPath.c_str());
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", tr(ui.bconfirmChanged
                                            ? "This file is different from the one you confirmed (an update, or something "
                                              "replaced it). SculptForge runs it only if you say so."
                                            : "SculptForge runs this program as a separate process, without a window, only "
                                              "to render with Eevee. It starts with Blender's factory settings: none of "
                                              "your add-ons or scripts. Only use one you trust."));
            ImGui::PopStyleColor();
            ImGui::Spacing();
            const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ImGui::Button(tr("Use This Blender##render"), ImVec2(half, 0))) {
                const std::string path = ui.bconfirmPath;
                ui.settings.blender = path;
                ui.settings.blenderSha256 = rb::fileFingerprint(path);
                ui.settings.backend = "eevee";
                ui.save();
                ui.bconfirmPath.clear();
                ui.bprobed = false;
                ui.message.clear();
                if (ui.bRenderAfterConfirm) {
                    ui.bRenderAfterConfirm = false;
                    startRenderBridge();
                } else {
                    ui.bprobing = std::async(std::launch::async, [path, sha = ui.settings.blenderSha256, env = userEnvironment()] {
                        return bl::probe(path, sha, env);
                    });
                }
                status_ = "Blender: " + path;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel##blender_confirm"), ImVec2(-1, 0))) {
                ui.bconfirmPath.clear();
                ui.bRenderAfterConfirm = false;
            }
        }
        ImGui::End();
    }
    // The helper prompt: nothing runs until the user says yes to this exact file.
    if (!ui.confirmPath.empty()) {
        ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + c.h * 0.4f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(460 * s, 0), ImGuiCond_Always);
        if (ImGui::Begin("##render_helper_confirm", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove)) {
            ImGui::TextUnformatted(tr(ui.confirmChanged ? "The render helper changed" : "Use this render helper?"));
            ImGui::Spacing();
            ImGui::TextWrapped("%s", ui.confirmPath.c_str());
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", tr(ui.confirmChanged
                                            ? "This file is different from the one you confirmed (an update, or something "
                                              "replaced it). SculptForge runs it only if you say so."
                                            : "SculptForge runs this program as a separate process to render, with the "
                                              "renderers your USD install finds. Only use one you trust."));
            ImGui::PopStyleColor();
            ImGui::Spacing();
            const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (ImGui::Button(tr("Use This Helper##render"), ImVec2(half, 0))) {
                const std::string path = ui.confirmPath;
                ui.settings.helper = path;
                ui.settings.helperSha256 = rb::fileFingerprint(path);
                ui.save();
                ui.confirmPath.clear();
                ui.probed = false;
                ui.message.clear();
                if (ui.renderAfterConfirm) {
                    ui.renderAfterConfirm = false;
                    runCommand("render_bridge");
                } else {
                    ui.probing = std::async(std::launch::async, [path, sha = ui.settings.helperSha256, env = userEnvironment()] {
                        return rb::probeTrusted(path, sha, env);
                    });
                }
                status_ = "Render helper: " + path;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel##render_confirm"), ImVec2(-1, 0))) {
                ui.confirmPath.clear();
                ui.renderAfterConfirm = false;
            }
        }
        ImGui::End();
    }
    if (!ui.open) return;
    ImGui::SetNextWindowSize(ImVec2(420.0f * s, 0.0f), ImGuiCond_Appearing);
    // (full-width rows never grow it; never taller than the room under the menu and tool bars: the rest scrolls)
    const float roomH = ImGui::GetMainViewport()->Pos.y + ImGui::GetMainViewport()->Size.y - c.y;
    ImGui::SetNextWindowSizeConstraints(ImVec2(380.0f * s, 0.0f), ImVec2(460.0f * s, std::max(200.0f * s, roomH)));
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w - 440.0f * s, c.y + 50.0f * s), ImGuiCond_Appearing);
    // NoSavedSettings: no position or size of this window is ever stored in imgui.ini, so a bad one can't come back at the next
    // start. No sideways scrolling: the window fits its content's width (the full-width rows never grow it); 0.16.14 let a row
    // spill past the right edge and a stray scroll then hid the left of every row, for good. Up and down it scrolls only when it
    // is taller than the screen even after the lighting box shrank and the window moved up (a short screen, a render shown).
    if (!ImGui::Begin(tr("Render##render_bridge"), &ui.open,
                      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }
    if (ImGui::GetScrollX() != 0.0f) ImGui::SetScrollX(0.0f);
    {   // On the screen, always: a dragged-away or old position is pulled back so the title bar (and its close button) can be reached.
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImVec2 pos = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        float x = pos.x, y = pos.y;
        clampWindowIntoArea(x, y, size.x, size.y, vp->Pos.x, vp->Pos.y, vp->Size.x, vp->Size.y, ImGui::GetFrameHeight());
        // The height the window wants (ImGui caps an auto-sized window at the screen and clips the rest inside it)
        const ImGuiWindow* w = ImGui::GetCurrentWindow();
        const float wantH = std::max(size.y, w->ContentSizeIdeal.y + w->WindowPadding.y * 2.0f + w->DecoOuterSizeY1 + w->DecoOuterSizeY2);
        float over = y + wantH - (vp->Pos.y + vp->Size.y);  // > 0: the bottom rows are off the screen
        // What the box can't take (at its floor, options closed, the screen made shorter with the window open) moves the window
        // up, never above the 3D view's top (the menus, tool bar and status line stay in view): the way back and Render stay in view.
        const float up = std::min(std::max(0.0f, over - gEeveeBoxRoom), std::max(0.0f, y - c.y));
        if (up > 0.5f) y -= up, over -= up;
        if (x != pos.x || y != pos.y) ImGui::SetWindowPos(ImVec2(x, y));
        if (over > 0.5f || over < -1.5f) gEeveeBoxShrink = std::clamp(gEeveeBoxShrink + over + (over > 0.0f ? 1.0f : 0.0f), 0.0f, 560.0f);
        gEeveeBoxRoom = 0.0f;  // set again if the box is drawn this frame
    }
    const bool running = ui.job.state() == rb::State::Running || ui.bjob.state() == rb::State::Running;
    const bool busy = ui.anyRunning();
    const float avail = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    if (!ui.eevee() && ui.settings.helper.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + avail);
        ImGui::TextUnformatted(tr("Renders go through a render helper you already have: OpenUSD's usdrecord, with any "
                                  "Hydra renderer your USD install finds. Choose it once:"));
        ImGui::PopTextWrapPos();
        ui::ActionButton(*this, "render.choose_helper", ImVec2((avail - gap) * 0.5f, 0));
        ImGui::SameLine();
        ui::ActionButton(*this, "render.use_found", ImVec2(-1, 0));
        ImGui::Spacing();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + avail);
        ImGui::TextDisabled("%s", tr("Or, with Blender 3.6 or newer on this computer: a hero still or a turntable with Eevee."));
        ImGui::PopTextWrapPos();
        ui::ActionButton(*this, "render.use_eevee", ImVec2(-1, 0), ui::Look::IconLabel);
    } else {
        ImGui::BeginDisabled(busy);
        // Renderer: what the helper lists ("" = its default), and Eevee through Blender.
        if (!ui.probed && !ui.probing.valid() && ui.helperTrustedUi())
            ui.probing = std::async(std::launch::async, [path = ui.settings.helper, sha = ui.settings.helperSha256,
                                                          env = userEnvironment()] { return rb::probeTrusted(path, sha, env); });
        if (ui.eevee() && !ui.bprobed && !ui.bprobing.valid() && ui.blenderTrustedUi())
            ui.bprobing = std::async(std::launch::async, [path = ui.settings.blender, sha = ui.settings.blenderSha256,
                                                          env = userEnvironment()] { return bl::probe(path, sha, env); });
        const std::string current = ui.eevee()                      ? std::string(tr("Eevee (Blender)"))
                                    : ui.settings.renderer.empty() ? std::string(tr("Default"))
                                                                   : ui.settings.renderer;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##renderer", current.c_str())) {
            if (ImGui::Selectable(tr("Default##renderer"), !ui.eevee() && ui.settings.renderer.empty())) {
                ui.settings.renderer.clear();
                ui.settings.backend = "hydra";
                ui.save();
            }
            for (const std::string& n : ui.info.renderers)
                if (ImGui::Selectable(n.c_str(), !ui.eevee() && n == ui.settings.renderer)) {
                    ui.settings.renderer = n;
                    ui.settings.backend = "hydra";
                    ui.save();
                }
            ImGui::Separator();
            if (ImGui::Selectable(tr("Eevee (Blender)##renderer"), ui.eevee())) {
                ui.settings.backend = "eevee";
                ui.save();
            }
            ImGui::EndCombo();
        }
        ui::HelpText("Renderer", nullptr,
                     "The Hydra renderers your render helper finds (its own plugin paths), or Eevee through your own Blender "
                     "(3.6 or newer: a hero still or a turntable). Default is the helper's own (the fast preview renderer "
                     "that comes with OpenUSD).",
                     kPath);
        if (ui.probing.valid() && !ui.eevee()) ImGui::TextDisabled("%s", tr("Looking for renderers..."));
        if (ui.eevee()) {
            if (ui.settings.blender.empty()) {
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + avail);
                ImGui::TextUnformatted(tr("Eevee renders through your own Blender (3.6 or newer), started without a window "
                                          "only to render. Choose it once:"));
                ImGui::PopTextWrapPos();
            } else {
                ImGui::TextUnformatted(tr("Blender"));
                ImGui::SameLine();
                ImGui::TextDisabled("%s", ui.binfo.ok ? ui.binfo.version.str().c_str() : utf8(fsPath(ui.settings.blender).filename()).c_str());
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ui.settings.blender.c_str());
                if (!ui.blenderTrustedUi())
                    ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.4f, 1.0f), "%s", tr("Changed since you confirmed it"));
                else if (ui.bprobing.valid())
                    ImGui::TextDisabled("%s", tr("Asking Blender which version it is..."));
            }
            ui::ActionButton(*this, "render.choose_blender", ImVec2((avail - gap) * 0.5f, 0));
            ImGui::SameLine();
            ui::ActionButton(*this, "render.use_found_blender", ImVec2(-1, 0));
        }
        // Size: width, then the height (from the view's shape, or typed).
        const int maxSide = ui.eevee() ? bl::kMaxSide : 16384;
        ImGui::SetNextItemWidth((avail - gap) * 0.5f);
        if (ImGui::InputInt("##rwidth", &ui.settings.width, 0)) ui.settings.width = std::clamp(ui.settings.width, 16, maxSide);
        if (ImGui::IsItemDeactivatedAfterEdit()) ui.save();
        ui::HelpText("Width", nullptr, "Width of the still in pixels.", kPath);
        ImGui::SameLine();
        ImGui::BeginDisabled(ui.settings.matchView);
        ImGui::SetNextItemWidth(-1);
        int height = ui.settings.height;
        const CanvasRect cv = canvasRect();
        if (ui.settings.matchView && cv.w > 0) height = std::clamp(int(std::lround(ui.settings.width * cv.h / cv.w)), 16, maxSide);
        if (ImGui::InputInt("##rheight", &height, 0)) ui.settings.height = std::clamp(height, 16, maxSide);
        if (ImGui::IsItemDeactivatedAfterEdit()) ui.save();
        ImGui::EndDisabled();
        ui::HelpText("Height", nullptr, "Height of the still in pixels (from the view's shape while Match view is on).", kPath);
        if (ImGui::Checkbox(tr("Match view##render"), &ui.settings.matchView)) ui.save();
        ui::HelpText("Match view", nullptr, "The still has the viewport's shape; off: the width and height you type.", kPath);
        if (ui.eevee()) {
            // Look: three starting points for the lighting below (Blender renders: key/fill/rim lights, dark rim lights, sun and sky).
            bl::EeveeLighting light = bl::documentLighting(doc_, ui.settings.look);
            bool lightChanged = false;
            ImGui::TextUnformatted(tr("Look"));
            for (const bl::Look l : {bl::Look::Studio, bl::Look::Rim, bl::Look::Outdoor, bl::Look::StudioClay}) {
                if (l != bl::Look::StudioClay) ImGui::SameLine();
                const std::string label = std::string(tr(bl::lookLabel(l))) + "##look";
                if (ImGui::RadioButton(label.c_str(), light.look == bl::lookId(l))) {
                    light = bl::presetLighting(l);
                    lightChanged = true;
                }
            }
            ui::HelpText("Look", nullptr,
                         "Starting points that fill the lighting options below. Studio: soft key, fill and rim lights on a grey room. Rim: "
                         "a dark room with two strong back lights. Outdoor: sun and sky. Studio clay: soft softbox light with a blue rim, for a plasticine clay look.",
                         kPath);
            lightChanged |= drawLightingOptions(light, kPath, renderSettings_);
            if (lightChanged) {
                bl::storeDocumentLighting(doc_, light);
                if (ui.settings.look != light.look) {
                    ui.settings.look = light.look;
                    ui.save();
                }
            }
            ImGui::SetNextItemWidth(-1);
            if (ImGui::SliderInt("##rframes", &ui.settings.frames, 2, bl::kMaxFrames, tr("Turntable: %d frames"))) {
                ui.settings.frames = std::clamp(ui.settings.frames, 2, bl::kMaxFrames);
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) ui.save();
            ui::HelpText("Turntable frames", nullptr, "How many frames one turn around the model has (2 to 120).", kPath);
        } else {
            if (ImGui::Checkbox(tr("Studio light##render"), &ui.settings.studioLight)) ui.save();
            ui::HelpText("Studio light", nullptr,
                         "Key, fill and rim lights that turn with the camera, and a soft white sky. Off: the renderer's own "
                         "camera light.",
                         kPath);
            bool exr = ui.settings.format == "exr";
            if (ImGui::RadioButton(tr("PNG##render"), !exr)) ui.settings.format = "png", ui.save();
            ImGui::SameLine();
            if (ImGui::RadioButton(tr("EXR##render"), exr)) ui.settings.format = "exr", ui.save();
            ui::HelpText("Format", nullptr, "PNG for previews; EXR (linear, high dynamic range) for compositing.", kPath);
        }
        if (ImGui::Checkbox(tr("Open in editor when done##render"), &ui.settings.openInEditor)) ui.save();
        ui::HelpText("Open in editor when done", nullptr,
                     "Open each finished still in your image editor (Preferences > Render bridge).", kPath);
        ImGui::EndDisabled();
        if (running) {
            char line[64];
            const int t = int(ui.job.state() == rb::State::Running ? ui.job.elapsedSeconds() : ui.bjob.elapsedSeconds());
            std::snprintf(line, sizeof line, tr("Rendering %d:%02d"), t / 60, t % 60);
            ImGui::TextUnformatted(line);
            ImGui::SameLine(avail * 0.6f);
            ui::ActionButton(*this, "render.stop", ImVec2(-1, 0), ui::Look::IconLabel);
            if (ui.bjob.state() == rb::State::Running && ui.bjob.mode() == bl::Mode::Turntable) {
                char frame[48];
                std::snprintf(frame, sizeof frame, tr("Frame %d / %d"), ui.bjob.framesDone(), ui.bjob.framesExpected());
                ImGui::ProgressBar(float(ui.bjob.framesDone()) / float(std::max(1, ui.bjob.framesExpected())), ImVec2(-1, 0), frame);
            }
        } else if (ui.eevee()) {
            ImGui::BeginDisabled(busy);
            ui::ActionButton(*this, "render.eevee_still", ImVec2((avail - gap) * 0.5f, 0), ui::Look::IconLabel);
            ImGui::SameLine();
            ui::ActionButton(*this, "render.eevee_turntable", ImVec2(-1, 0), ui::Look::IconLabel);
            ImGui::EndDisabled();
            ui::ActionButton(*this, "render.use_hydra", ImVec2(-1, 0), ui::Look::IconLabel);
        } else {
            ui::ActionButton(*this, "render.start", ImVec2(-1, 0), ui::Look::IconLabel);
        }
    }
    if (!ui.message.empty()) {
        const bool good = ui.state() == rb::State::Done || ui.state() == rb::State::Cancelled || ui.state() == rb::State::Idle;
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + avail);
        if (good) ImGui::TextDisabled("%s", ui.message.c_str());
        else ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.4f, 1.0f), "%s", ui.message.c_str());
        ImGui::PopTextWrapPos();
    }
    if (ui.texture && ui.texW > 0 && ui.texH > 0) {
        // The picture takes what is left of the screen under it, less the rows of buttons below it, so the window stays on the
        // display and Open in Image Editor, Show Folder and Save As are never pushed off the bottom (1440x900 at Normal size).
        const ImGuiViewport* screen = ImGui::GetMainViewport();
        const float below = 3.0f * (ImGui::GetFrameHeightWithSpacing() + 2.0f * s) + 2.0f * ImGui::GetTextLineHeightWithSpacing() +
                            ImGui::GetStyle().WindowPadding.y + 12.0f * s;
        const float room = screen->Pos.y + screen->Size.y - ImGui::GetCursorScreenPos().y - below;
        const float w = avail, h = std::min({w * float(ui.texH) / float(ui.texW), 480.0f * s, std::max(room, 64.0f * s)});
        const float iw = h * float(ui.texW) / float(ui.texH);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (w - iw) * 0.5f);
        ImGui::Image(ImTextureID(uintptr_t(ui.texture)), ImVec2(iw, h));
        if (ui.keptIsFolder && ui.playShown >= 0) {
            char frame[64];
            std::snprintf(frame, sizeof frame, tr("Turntable, frame %d / %d"), ui.playShown + 1, ui.strip.total());
            ImGui::TextDisabled("%s", frame);
        }
        ui::ActionButton(*this, "render.open_editor", ImVec2(-1, 0), ui::Look::IconLabel);
        ui::ActionButton(*this, "render.show_folder", ImVec2((avail - gap) * 0.5f, 0), ui::Look::IconLabel);
        ImGui::SameLine();
        ui::ActionButton(*this, "render.save_as", ImVec2(-1, 0), ui::Look::IconLabel);
    }
    ImGui::End();
}

} // namespace sf
