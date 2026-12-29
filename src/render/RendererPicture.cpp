// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The material the held picture is shaded anew with (render/PictureShade.h): what drawSlot gave the mesh shader for the Part under the brush.
#include "render/Renderer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <tuple>

namespace sf {

// (Not ambientOcclusion and shadows: the app turns them off by itself while a stroke runs. Nor floorHeight: it follows the model.)
bool Renderer::sameLook(const RenderSettings& a, const RenderSettings& b) {
    const auto of = [](const RenderSettings& s) {
        return std::tie(s.baseColor, s.showVertexPaint, s.colorTintsMaterial, s.materialTint, s.showTexture, s.showMask, s.maskDarkness, s.maskColorCustom, s.maskColor, s.showFaceGroups,
                        s.litsphere, s.unlit, s.flatShading, s.shading, s.environment, s.environmentRotation, s.environmentFixedToView, s.exposure, s.toneMap, s.pbrRoughness, s.pbrMetallic, s.pbrCavity,
                        s.lightYaw, s.lightPitch, s.lightIntensity, s.lightAmbient, s.xray, s.wireframe, s.backfaceCulling, s.floorGrid, s.gradientBackground, s.backgroundColor,
                        s.gradientCentre, s.gradientEdge, s.environmentBackground, s.backgroundBlur, s.occlusionInLitSphere, s.aoStrength, s.aoSoftness, s.shadowSoftness, s.shadowStrength);
    };
    const auto light = [](const ViewLight& l) { return std::tie(l.yaw, l.pitch, l.color, l.intensity); };
    return of(a) == of(b) && std::equal(a.lights.begin(), a.lights.end(), b.lights.begin(), b.lights.end(), [&](const ViewLight& x, const ViewLight& y) { return light(x) == light(y); });
}

PictureSurface::Look Renderer::pictureLook(const RenderSettings& settings) const {
    using Kind = PictureMaterial::Kind;
    PictureSurface::Look look;
    PictureMaterial& m = look.material;
    const MeshSlot* s = nullptr;
    for (const DrawItem& i : drawList_)
        for (const MeshSlot& slot : slots_)
            if (i.active && slot.id == i.id) s = &slot;
    const int litsphere = litsphereOf(activeLitSphere_, settings);
    m.kind = settings.pbr() && envTexture_ ? Kind::Pbr : litsphereTexture(litsphere) ? Kind::LitSphere : Kind::Studio;
    m.litsphere = m.kind == Kind::LitSphere ? litsphereTexture(litsphere) : 0;
    m.lightRot = lightRotation(settings.lightYaw, settings.lightPitch);
    m.lightLevels = {std::max(settings.lightIntensity, 0.0f), std::max(settings.lightAmbient, 0.0f)};
    m.lights = std::min(int(settings.lights.size()), int(m.lightDirs.size()));
    const float balance = viewLightsBalance(settings.lights);
    for (int i = 0; i < m.lights; ++i) {
        const ViewLight& l = settings.lights[size_t(i)];
        m.lightDirs[size_t(i)] = viewLightDirection(l.yaw, l.pitch);
        m.lightColours[size_t(i)] = glm::max(l.color, glm::vec3(0.0f)) * (std::max(l.intensity, 0.0f) * balance);
    }
    m.environment = envTexture_, m.brdf = brdfTexture_;
    m.rough = std::clamp(settings.pbrRoughness, 0.0f, 1.0f), m.metal = std::clamp(settings.pbrMetallic, 0.0f, 1.0f);
    m.cavity = std::clamp(settings.pbrCavity, 0.0f, 1.0f);
    m.environmentLevels = float(kEnvLevels - 1), m.exposure = settings.exposure, m.toneMap = int(settings.toneMap);
    for (size_t i = 0; i < m.sh.size(); ++i) m.sh[i] = envSh_.c[i];
    m.viewToEnvironment = frameViewToEnv_;
    // The colour: one for the whole Part, or paint's, a texture's, face groups'. (A Lit Sphere without them leaves the base colour out.)
    const bool colours = s && s->hasColors && !s->micro, textured = s && perTriangleViews() && s->hasUvs && !s->texturedFailed && s->paintTexture;
    const glm::vec3 tint = settings.colorTintsMaterial && !settings.pbr() && !(s && s->hasColors) ? settings.materialTint : glm::vec3(1.0f);
    m.colour = m.kind == Kind::LitSphere ? tint : settings.baseColor * tint;
    look.pixelColour = (settings.showVertexPaint && (colours || (textured && settings.showTexture))) || settings.showFaceGroups || (s && (s->overlayColors || (s->overlay && s->overlay->checker)));
    look.pixelSurface = textured && settings.showVertexPaint && settings.showTexture && s->ormTexture;
    return look;
}

struct Renderer::FrameShown {
    uint64_t scene = 0;
    glm::ivec3 from{0};
    glm::ivec4 window{0}, source{0}, to{0}, rect{0};
    glm::vec4 surround{0.0f};
    float scale = 1.0f;
    glm::mat4 view{1.0f}, proj{1.0f};
    PictureSurface::Look look;
    RenderSettings settings;
    std::vector<DrawItem> items;
    std::array<size_t, 2> drawn{};
    std::array<bool, 6> how{};
    std::array<uint64_t, 2> uploads{};
    bool same(const FrameShown& o) const {
        const auto of = [](const FrameShown& f) {
            return std::tie(f.scene, f.from, f.window, f.source, f.to, f.rect, f.surround, f.scale, f.view, f.proj, f.look, f.settings.ambientOcclusion, f.settings.shadows, f.settings.floorHeight, f.drawn, f.how);
        };
        // (SF_PICTURE_AHEAD=blind, for the test: as if nothing said that a texture has other contents; the check must see it.)
        static const bool blind = [] { const char* v = std::getenv("SF_PICTURE_AHEAD"); return v && std::string_view(v) == "blind"; }();
        if (uploads != o.uploads && !blind) return false;
        const auto item = [](const DrawItem& i) { return std::tie(i.id, i.active, i.flat, i.litsphere, i.moved, i.model, i.glass, i.ghost); };
        return scene != 0 && from.z != 0 && of(*this) == of(o) && Renderer::sameLook(settings, o.settings) &&
               std::equal(items.begin(), items.end(), o.items.begin(), o.items.end(), [&](const DrawItem& a, const DrawItem& b) { return item(a) == item(b); });
    }
};

Renderer::FrameShown Renderer::frameShown(uint64_t scene) const {
    static const bool restless = [] { const char* v = std::getenv("SF_PICTURE_AHEAD"); return v && std::string_view(v) == "restless"; }(); // (for the test: as if every frame sent something)
    static uint64_t each = 0;
    return {scene, pictureFrom_, pictureWindow_, pictureSource_, pictureTo_, pictureRect_, pictureSurround_, pictureScale_, frameView_, frameProj_, pictureLook_, pictureSettings_, drawList_,
            {lastDrawn_, lastCoarseClusters_}, {previewOnly_, stillWanted_, proxyUsed_, occlusionDrawn_, floorGridDrawn_, !ghost_.dabs.empty()},
            {gl::textureUploads() + (restless ? ++each : 0), gl::bufferUploads()}};
}

struct Renderer::ViewDrawn {
    glm::mat4 view{1.0f}, proj{1.0f};
    glm::ivec4 window{0}, pane{0};
    glm::vec3 surround{0.0f};
    int samples = 0;
    float scale = 1.0f;
    RenderSettings settings;
    size_t budget = 0, onMesh = 0;
    uint64_t waitingSets = 0; // setWaiting(): strokes taken away send nothing
    std::vector<DrawItem> items;
    uint64_t slots = 0; // slotsNow()
    std::array<uint64_t, 2> uploads{};
    GLuint target = 0;
    bool same(const ViewDrawn& o) const {
        const auto where = [](const ViewDrawn& v) { return std::tie(v.view, v.proj, v.window, v.pane, v.surround, v.samples, v.scale, v.target); };
        const auto more = [](const ViewDrawn& v) { // (what sameLook leaves out, as nothing of a held picture depends on it)
            const RenderSettings& s = v.settings;
            return std::tie(v.budget, v.onMesh, v.waitingSets, s.showMesh, s.showMicro, s.dimInactive, s.motionProxy, s.fullDetail, s.floorHeight, s.microTargetPx, s.ambientOcclusion, s.shadows, s.xrayOpacity,
                            s.glassRefraction);
        };
        const auto item = [](const DrawItem& i) { return std::tie(i.id, i.active, i.flat, i.litsphere, i.moved, i.model, i.glass, i.ghost); };
        const auto shadows = [](const ViewLight& x, const ViewLight& y) { return x.shadows == y.shadows; };
        if (where(*this) != where(o)) return false;
        // (SF_VIEW_STANDS=blind, for the test: as if nothing but the camera could change a view; the check must see it.)
        static const bool blind = [] { const char* v = std::getenv("SF_VIEW_STANDS"); return v && std::string_view(v) == "blind"; }();
        return blind || (uploads == o.uploads && slots == o.slots && more(*this) == more(o) && sameLook(settings, o.settings) &&
                         std::equal(settings.lights.begin(), settings.lights.end(), o.settings.lights.begin(), o.settings.lights.end(), shadows) &&
                         std::equal(items.begin(), items.end(), o.items.begin(), o.items.end(), [&](const DrawItem& a, const DrawItem& b) { return item(a) == item(b); }));
    }
};

// What a Part's drawing goes by that may change without anything being sent: a mask taken away, a texture let go, a Part that lost its room.
uint64_t Renderer::slotsNow() const {
    uint64_t h = 14695981039346656037ull;
    const auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const MeshSlot& s : slots_) {
        for (const bool b : {s.hasColors, s.hasMask, s.hasGroups, s.hasUvs, s.overlayColors, s.overlay != nullptr, s.textureIgnoresColors, s.hasTangents, s.normalFlipGreen, s.outOfMemory, s.anyHidden, s.fresh}) add(b);
        for (const uint64_t v : {uint64_t(s.id), s.layoutSerial, s.editSerial, uint64_t(s.drawnTriangles), uint64_t(s.patches.size()), uint64_t(s.paintTexture), uint64_t(s.ormTexture), uint64_t(s.normalTexture),
                                 uint64_t(s.matNormalTexture), uint64_t(s.emissiveTexture), uint64_t(s.pbrPlanes), s.overlaySerial})
            add(v);
    }
    return h;
}

Renderer::ViewDrawn Renderer::viewNow(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings) const {
    return {camera.view(), camera.projection(), window, {viewport.x, viewport.y, viewport.w, viewport.h}, viewport.surround, samples, scale, settings, triangleBudget(settings), waitingOnMesh_, waitingSets_, drawList_, slotsNow(),
            {gl::textureUploads(), gl::bufferUploads() - sentUnseen_}, viewFbo_};
}

bool Renderer::viewStands(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings) const {
    static const bool off = [] { const char* v = std::getenv("SF_VIEW_STANDS"); return v && *v == '0'; }();
    // (viewSpoiled_: the target is no longer that view. The rest is drawn from numbers no upload tells of.)
    return !off && viewMayStand_ && viewAsDrawn_ && !captureShown(settings) && references_.empty() && !viewSpoiled_ && pictureFrom_ == glm::ivec3(viewW_, viewH_, viewSamples_) && ghost_.dabs.empty() && screenStroke_.dabs.empty() && viewNow(camera, window, viewport, samples, scale, settings).same(*viewAsDrawn_);
}

// Only a view that is finished: no coarse level left in it, no better one to come, and nothing in it that is drawn from more than viewNow() knows.
// None with a splat capture in it: on a real card (RTX 3060, D3D12) 50 of 400 such were not the same to the bit when drawn again.
void Renderer::keepViewDrawn(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings) {
    viewAsDrawn_.reset();
    if (!viewMayStand_ || captureShown(settings) || settings.motionProxy || viewCoarse_ || previewOnly_ || stillWanted_ || !ghost_.dabs.empty() || !screenStroke_.dabs.empty() || !references_.empty() || glassDrawnLast_)
        return;
    for (const DrawItem& i : drawList_)
        for (const MeshSlot& s : slots_)
            if (s.id == i.id && s.micro) return;
    viewAsDrawn_ = std::make_shared<const ViewDrawn>(viewNow(camera, window, viewport, samples, scale, settings));
    viewOccluded_ = occlusionDrawn_;
}

std::vector<uint8_t> Renderer::resolvedView() const {
    std::vector<uint8_t> rgba(size_t(viewW_) * size_t(viewH_) * 4);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_);
    gl::ReadPixels(0, 0, viewW_, viewH_, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    return rgba;
}

bool Renderer::finishAhead(const Camera& camera) {
    if (drawList_.size() > 1) {
        viewSpoiled_ = true;
        if (!drawBehind(camera)) return false;
    }
    picture_.ask();
    return true;
}

bool Renderer::pictureAhead(const Camera& camera, uint64_t scene, double now, std::vector<float>& depth) {
    Rest here{scene, camera.view(), camera.projection()};
    if (!(here == rest_)) rest_ = here;
    if (rest_.given) return true; // (what is there already can still be taken)
    if (!rest_.asking) rest_.since = now;
    const bool done = stepAhead(camera, scene, now, depth);
    // A second of a still view without two frames alike; or three seconds at whatever step (a frame may well take a second by itself: alike, its next step is the picture).
    const double asked = now - rest_.since;
    const bool never = !done && (asked > 3.0 || (asked > 1.0 && ahead_ == Ahead::None && !steady_));
    if (never || rest_.taken >= 3) {
        rest_.given = true, rest_.asking = false;
        SDL_Log("picture stroke: no picture is taken at rest here until something changes: %s after %.1f s (sent since the start: %llu to textures, %llu to buffers)", never ? "none can be had" : "it was taken three times", asked, static_cast<unsigned long long>(gl::textureUploads()),
                static_cast<unsigned long long>(gl::bufferUploads()));
        return true;
    }
    rest_.asking = !done;
    aheadAsked_ += !done;
    return done;
}

bool Renderer::stepAhead(const Camera& camera, uint64_t scene, double now, std::vector<float>& depth) {
    static const bool off = [] { const char* v = std::getenv("SF_PICTURE_AHEAD"); return v && *v == '0'; }();
    if (off || pictureHeld_ || scene == 0 || pictureFrom_.z == 0 || camera.view() != frameView_ || camera.projection() != frameProj_ || !ghost_.dabs.empty()) return true;
    const FrameShown shown = frameShown(scene);
    if (ahead_ != Ahead::None && !shown.same(*aheadOf_)) ahead_ = Ahead::None;
    if (ahead_ == Ahead::No || ahead_ == Ahead::Ready) return true;
    static const bool timed = std::getenv("SF_STROKE_LOG") != nullptr; // (with the card's share: it is waited for)
    const auto lap = [&](size_t step, auto&& work) {
        if (timed) gl::Finish();
        const Uint64 t0 = SDL_GetTicksNS();
        const std::array<uint64_t, 2> sent = {gl::textureUploads(), gl::bufferUploads()};
        const bool ok = work();
        if (const std::array<uint64_t, 2> own = {gl::textureUploads() - sent[0], gl::bufferUploads() - sent[1]}; own[0] + own[1]) { // (what the step itself sent is no change)
            FrameShown of = *aheadOf_;
            of.uploads[0] += own[0], of.uploads[1] += own[1];
            aheadOf_ = std::make_shared<const FrameShown>(std::move(of));
        }
        if (timed) gl::Finish();
        aheadMs_[step] = double(SDL_GetTicksNS() - t0) * 1e-6;
        return ok;
    };
    if (ahead_ == Ahead::None) {
        // Not while anything changes: only once it has been the same for a moment.
        steady_ = seen_ && shown.same(*seen_);
        if (!steady_) seen_ = std::make_shared<const FrameShown>(shown), seenAt_ = now;
        if (now - seenAt_ < 0.15 || viewSpoiled_) return false;
        aheadOf_ = seen_;
        const bool taken = viewFbo_ && pictureFrom_ == glm::ivec3(viewW_, viewH_, viewSamples_) && pictureLook_.material.drawable() &&
                           lap(0, [&] { return picture_.take(viewFbo_, viewResolveFbo_, viewW_, viewH_, pictureRect_, [this] { return drawFacts(); }); }) && picture_.hasFacts();
        ahead_ = taken ? Ahead::Taken : Ahead::No;
        return !taken;
    }
    if (ahead_ == Ahead::Taken) return ahead_ = lap(1, [&] { return finishAhead(camera); }) ? Ahead::Asked : Ahead::No, ahead_ == Ahead::No;
    if (!lap(2, [&] { return picture_.read(depth, false); })) return false;
    ahead_ = Ahead::Ready;
    ++aheadTaken_, ++rest_.taken;
    SDL_Log("picture stroke: number %zu taken at rest: the view and the model's facts %.1f ms, the other Parts %.1f, the depths fetched %.1f%s", aheadTaken_, aheadMs_[0], aheadMs_[1], aheadMs_[2],
            timed ? "" : " (without the card's share)");
    return true;
}

bool Renderer::takeAhead(const Camera& camera, uint64_t scene, std::vector<float>& depth) {
    if (ahead_ < Ahead::Taken || pictureFrom_.z == 0 || camera.view() != frameView_ || camera.projection() != frameProj_ || !frameShown(scene).same(*aheadOf_)) return false;
    if (ahead_ == Ahead::Taken && !finishAhead(camera)) return false;
    aheadGiven_ = ahead_ == Ahead::Ready ? aheadTaken_ : 0;
    if (ahead_ != Ahead::Ready && !picture_.read(depth, true)) return false;
    ahead_ = Ahead::None;
    if (depth.size() != size_t(pictureRect_.z) * size_t(pictureRect_.w)) return false;
    // SF_PICTURE_AHEAD=check: the same work done now, as without it, and compared to the byte.
    static const bool check = [] { const char* v = std::getenv("SF_PICTURE_AHEAD"); return v && (std::string_view(v) == "check" || std::string_view(v) == "blind"); }();
    if (!check) return true;
    if (viewSpoiled_) return SDL_Log("picture stroke: the picture taken ahead is not checked, no frame since"), true;
    const auto before = picture_.all();
    std::vector<float> now;
    if (!picture_.hold(viewFbo_, viewResolveFbo_, viewW_, viewH_, pictureRect_, now, [this] { return drawFacts(); }) || (drawList_.size() > 1 && !drawBehind(camera)))
        return SDL_Log("picture stroke: the picture taken ahead is not checked, none to be had now"), false;
    const auto after = picture_.all();
    size_t depths = 0, others = 0;
    for (size_t i = 0; i < now.size(); ++i) depths += now[i] != depth[i];
    std::array<size_t, 5> apart{};
    const std::array<size_t, 5> each = {4, 8, 16, 4, 4};
    for (size_t k = 0; k < apart.size(); ++k) {
        if (before[k].size() != after[k].size()) { apart[k] = now.size(); }
        else
            for (size_t i = 0; i < before[k].size(); i += each[k])
                if ((k != 1 && k != 2) || now[i / each[k]] < 1.0f) apart[k] += std::memcmp(&before[k][i], &after[k][i], each[k]) != 0; // (facts are of the surface alone)
        others += apart[k];
    }
    SDL_Log("picture stroke: the picture taken ahead beside one taken now: %s, %zu pixels: depth %zu, colour %zu, facts %zu, tint %zu, behind %zu, its depth %zu not the same", depths + others ? "NOT THE SAME" : "the same to the bit",
            now.size(), depths, apart[0], apart[1], apart[2], apart[3], apart[4]);
    return true;
}

} // namespace sf
