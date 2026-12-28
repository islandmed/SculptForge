// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Silhouette view (View > Silhouette view; Founding member request): a small floating window with the model as a flat
// dark outline on a light ground, from the main view's direction (it follows an orbit live) or from a saved view. It
// costs nothing while closed. Open, it renders the visible Parts' coverage once into a window-sized picture (at most
// 512 px a side) only when the view's direction or lens, the scene or the window's size change (not on a pan or zoom:
// the outline is refitted to the scene, so it doesn't change with them), and never while a stroke or another edit drag
// runs (it follows when that ends, as the Part thumbnails do: no render spike in the middle of a stroke on a floor-tier GPU).
#include "app/App.h"

#include "app/I18n.h"
#include "app/Ui.h"
#include "render/CameraViews.h"
#include "render/GL.h"

#include <imgui.h>

#include <algorithm>
#include <cstring>

namespace sf {

namespace {

constexpr int kMinSide = 8, kMaxSide = 512;
constexpr double kMinInterval = 1.0 / 30.0;   // a turning view re-renders at most this often
constexpr ImU32 kLight = IM_COL32(236, 236, 232, 255), kDark = IM_COL32(24, 24, 28, 255);

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
uint64_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

} // namespace

void App::clearSilhouette() {
    if (silhouetteTex_) gl::DeleteTextures(1, &silhouetteTex_);
    silhouetteTex_ = 0;
    silhouetteKey_ = 0;
    silhouetteW_ = silhouetteH_ = 0;
}

Camera App::silhouetteView() const {
    if (silhouetteSource_ >= 0 && silhouetteSource_ < int(savedViews_.size())) return savedViews_[size_t(silhouetteSource_)].camera;
    return camera_;
}

// Once a frame while the window is open, from the buffers syncScene just brought up to date.
void App::updateSilhouette() {
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    // Moving the camera is followed live; any other drag (a stroke, the gizmo) is caught up with when it ends.
    const bool editDrag = drag_ != Drag::None && drag_ != Drag::Orbit && drag_ != Drag::Pan && drag_ != Drag::Zoom &&
                          drag_ != Drag::Roll && drag_ != Drag::NavWidget;
    // (A stroke on its way to the card, share by share: a picture of the mesh would send the rest of it in one long frame.)
    if (afterLiftBusy() || (silhouetteTex_ && (editDrag || doc_.sculptor.strokeActive() || strokeFinishing_ || solverBusy()))) {
        redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, now + 0.25) : now + 0.25; // (come back once it has settled)
        return;
    }
    const Camera view = silhouetteView();
    const int w = silhouetteWantW_, h = silhouetteWantH_;
    // (no bounds in the key: they walk every vertex, and only a change of shape, which the revision has, moves them)
    uint64_t key = renderer_.shapeRevision(); // (what is on screen changed shape: any upload, Part, copy or place)
    for (float f : {view.yaw, view.pitch, view.roll, view.fovY}) key = mix(key, bits(f));
    key = mix(key, uint64_t(view.ortho) + 2 * uint64_t(w) + 4099 * uint64_t(h));
    if (silhouetteTex_ && key == silhouetteKey_) return;
    if (silhouetteTex_ && now - silhouetteAt_ < kMinInterval) {
        redrawAt_ = redrawAt_ > 0.0 ? std::min(redrawAt_, silhouetteAt_ + kMinInterval) : silhouetteAt_ + kMinInterval;
        return;
    }
    silhouetteAt_ = now;
    silhouetteKey_ = key;
    const AABB scene = sceneBounds();
    const Camera cam = silhouetteCamera(view, scene, float(w) / float(h));

    std::vector<uint8_t> rgba;
    std::string error;
    if (!scene.valid() || !renderer_.renderSilhouette(cam, w, h, renderSettings_, rgba, error))
        rgba.assign(size_t(w) * size_t(h) * 4, 0); // nothing drawn (all hidden, or no GPU mesh yet): an empty ground
    size_t inked = 0;
    for (size_t i = 0; i < rgba.size(); i += 4) {
        rgba[i] = rgba[i + 1] = rgba[i + 2] = 255; // (the ink is the window's tint)
        inked += rgba[i + 3] > 127;
    }
    silhouetteCoverage_ = float(inked) / float(std::max<size_t>(rgba.size() / 4, 1));
    if (!silhouetteTex_) gl::GenTextures(1, &silhouetteTex_);
    gl::BindTexture(GL_TEXTURE_2D, silhouetteTex_);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    gl::BindTexture(GL_TEXTURE_2D, 0);
    silhouetteW_ = w;
    silhouetteH_ = h;
    ++silhouetteRenders_;
}

void App::drawSilhouette() {
    const float scale = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // First time: the bottom left of the clear canvas (the top has the corner gizmo and the History strip; on a narrow
    // touch screen the shelves lie over the canvas's sides).
    const CanvasRect whole = canvasRect(), canvas = clearOfOverlaidShelves(whole);
    const glm::vec4 area = freeCanvasArea(); // (of `whole`: clear of the strips above and below)
    const float top = whole.y + whole.h * area.y, bottom = whole.y + whole.h * area.w;
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + canvas.x + 16 * scale, vp->Pos.y + bottom - 16 * scale), ImGuiCond_FirstUseEver,
                            ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(260 * scale, canvas.w * 0.6f), std::min(330 * scale, (bottom - top) * 0.6f)),
                             ImGuiCond_FirstUseEver); // (a phone's canvas is small)
    ImGui::SetNextWindowSizeConstraints(ImVec2(140 * scale, 150 * scale), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::Begin((std::string(tr("Silhouette view")) + "##silhouette").c_str(), &showSilhouette_,
                      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::End();
        return;
    }
    ui::TitleCloseHit(&showSilhouette_); // (a finger's 44 px on a touch layout)
    // From: the view you are working in, or one of the saved views (a fixed angle to check against).
    if (silhouetteSource_ >= int(savedViews_.size())) silhouetteSource_ = -1;
    ImGui::SetNextItemWidth(-1);
    const std::string current = silhouetteSource_ < 0 ? tr("From the view") : savedViews_[size_t(silhouetteSource_)].name;
    if (ImGui::BeginCombo("##silhouettesource", current.c_str())) {
        if (ImGui::Selectable(tr("From the view"), silhouetteSource_ < 0)) silhouetteSource_ = -1;
        for (int i = 0; i < int(savedViews_.size()); ++i)
            if (ImGui::Selectable((savedViews_[size_t(i)].name + "##sv" + std::to_string(i)).c_str(), silhouetteSource_ == i))
                silhouetteSource_ = i;
        ImGui::EndCombo();
    }
    ui::HelpText("Silhouette from", nullptr,
                 "From the view: the outline follows the view as you orbit. Or pick a saved view to keep checking the "
                 "model against one fixed angle while you work from another.",
                 "View > Silhouette view");

    // Flip (mirror it left to right: fresh eyes on the form and the symmetry) and Invert (light on dark).
    ui::Checkbox("Flip##silhouette.flip", &silhouetteFlip_);
    ui::HelpText("Flip", nullptr, "Mirror the outline left to right: a quick way to see the form with fresh eyes.",
                 "View > Silhouette view");
    ImGui::SameLine();
    ui::Checkbox("Invert##silhouette.invert", &silhouetteInvert_);
    ui::HelpText("Invert", nullptr, "A light outline on a dark ground instead.", "View > Silhouette view");

    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::Dummy(ImVec2(std::max(avail.x, 8.0f), std::max(avail.y, 8.0f))); // (not a button: dragging the picture moves the window)
    const ImVec2 end(at.x + std::max(avail.x, 8.0f), at.y + std::max(avail.y, 8.0f));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(at, end, silhouetteInvert_ ? kDark : kLight, theme::rounding(3.0f * scale));
    if (silhouetteTex_)
        dl->AddImage(ImTextureID(uintptr_t(silhouetteTex_)), at, end, ImVec2(silhouetteFlip_ ? 1.0f : 0.0f, 0), ImVec2(silhouetteFlip_ ? 0.0f : 1.0f, 1),
                     silhouetteInvert_ ? kLight : kDark);
    // The size the next render should have: the picture's own in framebuffer pixels (so it is never stretched), at
    // most 512 px a side.
    const ImVec2 fb = ImGui::GetIO().DisplayFramebufferScale;
    const float longest = std::max((end.x - at.x) * fb.x, (end.y - at.y) * fb.y);
    const float shrink = longest > kMaxSide ? kMaxSide / longest : 1.0f;
    auto side = [shrink](float px) { return std::clamp(int(px * shrink + 0.5f), kMinSide, kMaxSide); };
    silhouetteWantW_ = side((end.x - at.x) * fb.x);
    silhouetteWantH_ = side((end.y - at.y) * fb.y);
    if (silhouetteWantW_ != silhouetteW_ || silhouetteWantH_ != silhouetteH_) redrawIn(0.0); // (rendered next frame)
    ImGui::End();
}

} // namespace sf
