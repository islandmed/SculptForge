// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The shader programs a stroke needs, made before it. They go to the driver with the app's first frame (aheadHand), which asks nothing back; the draws that
// finish them are made in the frame that opens a heavy model, else while the view rests, never within a second of a stroke: that is when the next one
// begins. This is the ONE place that lists them (strokeNeeds): the press, the picture under the
// pen, the draft while it moves, the view turned with strokes still waiting, and the undo of a Micro level. A program is made by DRAWING with it, into a
// target of the kind it will be used on: many drivers finish a program only at its first draw, for the target's format and samples (1.76 s at the first
// press of a new install, 12-27). Whatever comes to need a program of its own in a stroke gets a line in strokeNeeds; strokeProgramsLate() counts
// those that were missed.
#include "render/CardShader.h"
#include "render/Renderer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace sf {

namespace {

constexpr int kFactsTarget = 63;       // AheadStep::target: what drawFacts draws into; else the samples a pixel
constexpr double kFrameMs = 8.0;       // a frame begins no further program after so much work on them
constexpr double kRestSeconds = 0.15;  // the view stands still for so long first: a program of an empty shader cache can take half a second
constexpr double kHandMs = 5.0;        // a program that took longer to hand over and is done then was built meanwhile
constexpr double kAfterStroke = 1.0;   // seconds after a stroke with no program made
constexpr int kSide = 16;              // the targets' size: what is drawn there is never seen
constexpr GLenum kDrawFramebufferBinding = 0x8CA6, kViewport = 0x0BA2, kRgba16UI = 0x8D76, kRgbaInteger = 0x8D99, kRgba16F = 0x881A, kHalfFloat = 0x140B, kUnsignedShort = 0x1403;

double msSince(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

bool logged() {
    static const bool log = std::getenv("SF_FRAME_LOG") != nullptr;
    return log;
}

} // namespace

// `features`: those the Part is drawn with now, no stroke on it. `samples`: the view's.
std::vector<Renderer::AheadStep> Renderer::strokeNeeds(const MeshSlot& s, int features, int samples) const {
    using What = AheadStep::What;
    std::vector<AheadStep> all;
    if (s.micro) { // a big undo: the clusters whose shading waits (drawMicro)
        all.push_back({What::Mesh, features | liveBits(), samples, false});
    } else {
        const bool perTriangle = features & (kPrim | kTextured | kNormalMap), textured = features & (kTextured | kNormalMap);
        if (!textured || pictureAhead_) {
            all.push_back({What::Mesh, features | kGhost, samples, false});                    // strokes on their way to the mesh, a Move drag
            if (samples > 1) all.push_back({What::Mesh, features | kGhost, 1, false});         // ... and the view turning under them
        }
        if (!perTriangle) {                                                                    // the draft of a stroke (extraClusters_)
            for (const int n : {samples, 1}) {                                                 // (Turbo draws a stroke without antialiasing)
                all.push_back({What::Mesh, features | kFlat, n, false});
                all.push_back({What::Mesh, features | kGhost | kFlat, n, false});
                if (samples == 1) break;
            }
        }
        if (pictureAhead_ && !picture_.failed()) { // the press of a stroke on the picture, with nothing waiting and with strokes waiting
            all.push_back({What::Mesh, features | kFacts, kFactsTarget, true});
            all.push_back({What::Mesh, features | kFacts | kGhost, kFactsTarget, true});
            all.push_back({What::Mesh, kFacts, kFactsTarget, true});                           // (drawFacts asks for this one first)
            for (int k = 0; k < ScreenPicture::kAheadParts; ++k) all.push_back({What::Picture, k, 0, true});
        }
    }
    std::erase_if(all, [&](const AheadStep& a) { return aheadDone_.contains(aheadKey(a)) || (a.what == What::Mesh && programs_[meshProgramKey(a.features)].failed); });
    return all;
}

int Renderer::aheadKey(const AheadStep& a) {
    return (a.what == AheadStep::What::Picture ? 1 << 24 : 0) | (a.what == AheadStep::What::Picture ? a.features : meshProgramKey(a.features)) << 8 | a.target;
}

static bool neverAhead() { // (to compare)
    static const bool never = std::getenv("SF_NO_STROKE_WARM") != nullptr;
    return never;
}

bool Renderer::aheadMay(const RenderSettings& settings) const {
    return !neverAhead() && !thumbnailPass_ && !factsPass_ && !settings.fullDetail && !settings.motionProxy && !settings.stroking && settings.stillSeconds >= kRestSeconds && aheadSpent_ < kFrameMs &&
           msSince(strokeAt_) >= kAfterStroke * 1000.0;
}

bool Renderer::aheadOpens(const MeshSlot& s, const RenderSettings& settings) const {
    const bool first = aheadSoon_ && aheadWaits_ && !aheadShown_; // (the app's own first model: no view was up before it)
    return s.strokeFrames == 0 && (pictureAhead_ || s.micro || first) && !neverAhead() && !thumbnailPass_ && !factsPass_ && !settings.fullDetail && !settings.stroking;
}

// Once a look: what strokes on a plain or a painted model will want in it, a Micro level's two, and the picture's.
void Renderer::aheadHand(const RenderSettings& settings) {
    if (settings.stroking) strokeAt_ = std::chrono::steady_clock::now();
    const int look = settings.pbr() && envTexture_ ? kPbr : 0;
    if (!aheadSoon_ || neverAhead() || settings.fullDetail || settings.stroking || !aheadHanded_.insert(look).second) return;
    const auto start = std::chrono::steady_clock::now();
    // Some drivers build a program while it is handed over, whatever is asked (Mesa: all of these 2.5 s, 12-28): it took a while and is done the moment it
    // is back. Then no more go at the start: the frame that first shows a model makes what that model needs. NVIDIA takes a while too, but goes on behind our back.
    std::vector<int> all{kFacts, look | kFacts | kGhost, look | kGhost, look | kFlat, look | kGhost | kFlat};
    for (const int more : {kFacts, kFacts | kGhost, kGhost, kFlat, kGhost | kFlat}) all.push_back(look | kPaint | more);
    for (const int more : {0, int(kTiles), int(kWide), kTiles | kWide}) all.push_back(look | kMicro | more), all.push_back(look | kMicro | more | liveBits());
    for (size_t k = 0; k < all.size() && !aheadWaits_; ++k) {
        const auto at = std::chrono::steady_clock::now();
        handMesh(all[k]);
        aheadWaits_ = msSince(at) > kHandMs && meshHanded(all[k]);
    }
    if (!aheadWaits_ && !picture_.failed()) picture_.hand(); // (the dearest)
    if (logged()) SDL_Log("stroke programs: %zu with the driver, handed over in %.1f ms", handed_.size(), msSince(start));
}

void Renderer::aheadTook(const AheadStep& a, double ms) {
    aheadDone_.insert(aheadKey(a));
    aheadSpent_ += ms;
    if (logged()) SDL_Log("stroke program made at rest in %.1f ms (%s 0x%x, target %d)", ms, a.what == AheadStep::What::Picture ? "picture" : "mesh", unsigned(a.features), a.target);
}

// A stroke draws with a program that strokeNeeds had not made ready: that frame pays for it.
void Renderer::aheadUsed(int features) {
    const AheadStep a{AheadStep::What::Mesh, features, factsPass_ ? kFactsTarget : drawnSamples(), factsPass_};
    if (!aheadDone_.insert(aheadKey(a)).second) return;
    ++aheadLate_;
    if (logged()) SDL_Log("stroke program made late, by the stroke (mesh 0x%x, target %d)", unsigned(meshProgramKey(features)), a.target);
}

// Within drawSlot, the Part's buffers ready to draw. `use` sets a program and its uniforms.
void Renderer::aheadOfStroke(const MeshSlot& s, int features, const RenderSettings& settings, const std::function<void(const MeshProgram*)>& use) {
    const bool opens = aheadOpens(s, settings);
    if (thumbnailPass_ || settings.fullDetail) return;
    aheadShown_ = true;
    if (s.strokeFrames++ < 1 && !opens) return; // (the frame that first shows a light model isn't made slower)
    if ((features & kTextured) && !s.texturedChecked) return;                  // (the driver has yet to take its texture)
    const auto layout = s.order.clusters();
    uint32_t one = 0;
    while (one < s.drawCount.size() && s.drawCount[one] == 0) ++one;
    if (one >= s.drawCount.size() || one >= layout.size()) return;
    const std::vector<AheadStep> needs = strokeNeeds(s, features, drawnSamples());
    aheadPicture_ = std::none_of(needs.begin(), needs.end(), [](const AheadStep& a) { return a.picture; });
    aheadWanted_ |= !neverAhead() && (!needs.empty() || !s.strokeUploaded);
    if (!aheadWaits_)
        for (const AheadStep& a : needs)
            if (a.what == AheadStep::What::Mesh) handMesh(a.features);
    if (!opens && !aheadMay(settings)) return;
    if (!s.strokeUploaded) { // a stroke uploads' path, once: some drivers move the buffer at the first (nothing changes)
        const auto start = std::chrono::steady_clock::now();
        std::vector<PackedVertex> verts(layout[one].vertexCount);
        if (!verts.empty()) {
            const GLintptr at = GLintptr(size_t(layout[one].firstVertex) * sizeof(PackedVertex));
            const GLsizeiptr bytes = GLsizeiptr(verts.size() * sizeof(PackedVertex));
            gl::BindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
            gl::GetBufferSubData(GL_ARRAY_BUFFER, at, bytes, verts.data());
            gl::BufferSubData(GL_ARRAY_BUFFER, at, bytes, verts.data());
            gl::BindBuffer(GL_ARRAY_BUFFER, 0);
        }
        s.strokeUploaded = true;
        aheadSpent_ += msSince(start);
    }
    if (std::none_of(needs.begin(), needs.end(), [](const AheadStep& a) { return a.what == AheadStep::What::Mesh; })) return; // (nor is the driver asked anything)
    GLint fbo = 0, box[4] = {};
    gl::GetIntegerv(kDrawFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, box);
    const size_t drawn = lastDrawn_;
    bool any = false;
    for (const AheadStep& a : needs) {
        if (a.what != AheadStep::What::Mesh) continue; // (aheadOfPicture's)
        if (!opens && aheadSpent_ >= kFrameMs) break;
        if (!opens && !meshHanded(a.features)) continue; // (the driver is still at it)
        const auto start = std::chrono::steady_clock::now();
        const MeshProgram* p = meshProgram(a.features);
        AheadTarget to;
        if (p && p == &programs_[meshProgramKey(a.features)] && makeAheadTarget(to, a.target)) { // (else a simpler one stands in, and it has a line of its own)
            gl::Viewport(0, 0, kSide, kSide);
            use(p);
            gl::BindVertexArray(s.vao);
            drawClusters(s, {one}, GL_TRIANGLES, DrawPart::Triangles, a.features & (kPrim | kTextured | kNormalMap) ? p->primBase : -1);
            if (s.coarse && s.coarseVao && one < s.coarse->clusters.size() && !(a.features & (kTextured | kNormalMap))) { // (a heavy model turning: its coarse levels, whose points lie otherwise)
                const CoarseLevels::Lod& l = s.coarse->clusters[one];
                gl::BindVertexArray(s.coarseVao);
                if (l.count[0]) gl::DrawElementsBaseVertex(GL_TRIANGLES, GLsizei(l.count[0]), GL_UNSIGNED_INT, reinterpret_cast<const void*>(size_t(l.first[0]) * sizeof(uint32_t)), 0);
                gl::BindVertexArray(s.vao);
            }
        }
        dropAheadTarget(to);
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
        aheadTook(a, msSince(start));
        any = true;
    }
    if (any) gl::Viewport(box[0], box[1], box[2], box[3]);
    lastDrawn_ = drawn;
    if (opens) { // (what is left, and whether a press finds all of it: known now, not in the next frame)
        const std::vector<AheadStep> left = strokeNeeds(s, features, drawnSamples());
        aheadPicture_ = std::none_of(left.begin(), left.end(), [](const AheadStep& a) { return a.picture; });
        aheadWanted_ = !left.empty();
    }
}

// A mask's own program, once there is a mask and the others are made: a press before it is there draws as on a model without one. Never as a model opens.
void Renderer::aheadOfMask(bool opens, const RenderSettings& settings, const PictureSurface::Look& look) {
    const AheadStep a{AheadStep::What::Picture, ScreenPicture::kMaskedPart, 0, false};
    if (!activeMasked() || aheadDone_.contains(aheadKey(a))) return;
    aheadWanted_ = true;
    for (int k = 0; k < ScreenPicture::kAheadParts; ++k)
        if (!aheadDone_.contains(aheadKey({AheadStep::What::Picture, k, 0, true}))) return;
    if (opens || !aheadMay(settings)) return;
    const auto start = std::chrono::steady_clock::now();
    picture_.handMasked();
    if (picture_.maskedHanded()) picture_.ahead(ScreenPicture::kMaskedPart, look), aheadTook(a, msSince(start));
    else aheadSpent_ += msSince(start); // (the driver is still at it)
}

// Before the view is drawn (the picture's programs leave textures and the depth test as they like).
void Renderer::aheadOfPicture(const RenderSettings& settings) {
    aheadSpent_ = 0.0;
    bool opens = false;
    for (const DrawItem& i : drawList_)
        for (const MeshSlot& s : slots_) opens |= i.active && s.id == i.id && aheadOpens(s, settings);
    if (!pictureAhead_ || pictureHeld_ || picture_.failed() || (pictureFrom_.z == 0 && !opens)) return;
    const PictureSurface::Look look = opens ? pictureLook(settings) : pictureLook_;
    if (!look.material.drawable()) return;
    for (int k = 0; k < ScreenPicture::kAheadParts && (opens || aheadMay(settings)); ++k) {
        const AheadStep a{AheadStep::What::Picture, k, 0, true};
        if (aheadDone_.contains(aheadKey(a))) continue;
        const auto start = std::chrono::steady_clock::now();
        if (!opens && !picture_.handed()) { // (the driver is still at them)
            aheadWanted_ = true;
            break;
        }
        picture_.ahead(k, look);
        aheadTook(a, msSince(start));
    }
    aheadOfMask(opens, settings, look);
    aheadCarried_ = aheadSpent_;
}

void Renderer::aheadOfCard(const RenderSettings& settings) {
    cardWanted_ = false;
    if (grab_.steps()) return; // (a drag has them)
    const MeshSlot* slot = nullptr;
    for (const MeshSlot& s : slots_)
        if (cardAhead_ != 0 && s.id == cardAhead_ && !s.micro && !s.outOfMemory && s.patches.empty()) slot = &s;
    if (!slot) {
        if (cardKept_.bytes()) cardKept_.release();
        if (cardAhead_ == 0) cardKept_.askAgain();
        return;
    }
    const size_t slots = slot->order.size();
    if (slot->fresh || slots == 0 || !vertexIdHasBase_ || neverAhead()) return;
    if (cardKept_.ready(slots) || cardKept_.refused(slots)) {
        const bool room = cardKept_.ready(slots) && (cardBesideWanted_ ? !cardKept_.beside() && !cardKept_.besideRefused() : cardKept_.beside());
        if (!cardPick_.wanted() && !room) return;
        cardWanted_ = true;
        if (!aheadMay(settings)) return;
        if (cardPick_.wanted()) cardWanted_ = cardPick_.rest({slot->vao, slot->grid.origin, slot->grid.step}, kCardUnit) || room;
        else cardWanted_ = cardKept_.restBeside(cardBesideWanted_);
        return;
    }
    cardWanted_ = true;
    if (!aheadMay(settings)) return;
    cardWanted_ = cardKept_.rest(slots, {slot->vao, slot->grid.origin, slot->grid.step}) || cardPick_.wanted();
}

bool Renderer::makeAheadTarget(AheadTarget& t, int target) {
    gl::GenFramebuffers(1, &t.fbo);
    if (target == kFactsTarget) {
        gl::GenTextures(3, t.textures);
        const auto texture = [&](int k, GLint format, GLenum from, GLenum type) {
            gl::BindTexture(GL_TEXTURE_2D, t.textures[k]);
            gl::TexImage2D(GL_TEXTURE_2D, 0, format, kSide, kSide, 0, from, type, nullptr);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        };
        GLint bound = 0; // (of the unit in use)
        gl::GetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
        texture(0, GLint(kRgba16UI), kRgbaInteger, kUnsignedShort);
        texture(1, GLint(kRgba16F), GL_RGBA, kHalfFloat);
        texture(2, GLint(GL_DEPTH_COMPONENT24), 0x1902 /* GL_DEPTH_COMPONENT */, GL_FLOAT);
        gl::BindTexture(GL_TEXTURE_2D, GLuint(bound));
        gl::BindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.textures[0], 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + 1, GL_TEXTURE_2D, t.textures[1], 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.textures[2], 0);
        const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
        gl::DrawBuffers(2, both);
    } else {
        gl::GenRenderbuffers(2, t.buffers);
        for (int k = 0; k < 2; ++k) {
            gl::BindRenderbuffer(GL_RENDERBUFFER, t.buffers[k]);
            gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, target, k ? GL_DEPTH_COMPONENT24 : GL_RGBA8, kSide, kSide); // (as viewTarget: also with one sample)
        }
        gl::BindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t.buffers[0]);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.buffers[1]);
    }
    return gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void Renderer::dropAheadTarget(AheadTarget& t) {
    if (t.fbo) gl::DeleteFramebuffers(1, &t.fbo);
    if (t.textures[0]) gl::DeleteTextures(3, t.textures);
    if (t.buffers[0]) gl::DeleteRenderbuffers(2, t.buffers);
    t = {};
}

} // namespace sf
