// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Boolean preview in the view (App.h, boolPreview_). While two or more shown Parts have a Boolean, the view draws their
// result in their place. The result is worked out on another thread from copies of the Parts' shapes, whenever any of
// them changes (its history, its place, its Boolean, or its vertices this frame). While a stroke or a gizmo drag
// changes an operand, runs follow it back to back when they are quick (live); when the last one took longer than a
// frame budget, the last result stays and the Part being moved or sculpted is drawn as it is over it, until the edit
// ends and the result of the release lands. (Sculpting the base itself: the Parts are drawn as they are meanwhile.
// Switching the whole view back to the Parts would upload every one of them again: half a second on a 5M base.)

#include "app/App.h"
#include "app/BooleanPreview.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

namespace sf {

namespace {

constexpr double kLiveMs = 120.0; // runs this quick follow an edit live

uint64_t mix(uint64_t h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h;
}

} // namespace

void App::updateBooleanPreview() {
    if (!booleanPreview_) {
        if (boolPreview_ && !boolPreview_->job.valid()) boolPreview_.reset();
        return;
    }
    const std::vector<int> parts = booleanPartIndices(doc_);
    if (parts.size() < 2) {
        if (boolPreview_ && !boolPreview_->job.valid()) boolPreview_.reset();
        else if (boolPreview_) boolPreview_->shown = {};
        return;
    }
    if (!boolPreview_) boolPreview_ = std::make_unique<BooleanPreviewState>();
    BooleanPreviewState& p = *boolPreview_;
    // What the result depends on.
    const bool interacting = drag_ == Drag::Stroke || drag_ == Drag::Gizmo;
    bool editing = false;
    uint64_t sig = 0x51F0B001ull;
    for (int i : parts) {
        const Part& s = doc_.parts[size_t(i)];
        const Mesh& m = doc_.partMesh(i);
        sig = mix(sig, s.id);
        sig = mix(sig, uint64_t(s.boolean));
        {
            uint32_t bits;
            std::memcpy(&bits, &s.booleanBlend, sizeof bits);
            sig = mix(sig, bits);
        }
        sig = mix(sig, doc_.partUndo(i).revision());
        sig = mix(sig, m.vertexCount() * 31 + m.triangleCount());
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) {
                float f = s.transform[c][r];
                uint32_t bits;
                std::memcpy(&bits, &f, sizeof bits);
                sig = mix(sig, bits);
            }
        // (Only the active Part's vertices change under a stroke or a drag; the others' dirty marks wait for an
        // upload that doesn't come while the result stands in for them.)
        if (interacting && doc_.checkedOut(i) && (m.dirtyBegin < m.dirtyEnd || m.topologyDirty)) editing = true;
    }
    if (editing) ++p.edits;
    if (interacting || editing) sig = mix(sig, p.edits);
    // A finished run.
    if (p.job.valid() && p.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        BooleanPreviewResult r = p.job.get();
        if (r.cancelled) { // (stopped for a newer state: keep what is shown, and start the run for the new state below)
            p.started = 0;
        } else {
            p.lastMs = r.ms;
            p.closedBase = r.closedBase;
            ++p.finished;
            p.shown = std::move(r);
        }
    } else if (p.job.valid() && p.blended && sig != p.started) {
        p.cancel->store(true); // a blended run for a state that has gone: stop it, a new one follows
    }
    const char* liveEnv = std::getenv("SF_BOOLEAN_LIVE_MS"); // (UI tests: runs this quick follow an edit; 0 = never)
    const bool slow = p.lastMs > (liveEnv && *liveEnv ? std::atof(liveEnv) : kLiveMs);
    const bool behind = interacting && slow && p.shown.signature != sig;
    const bool baseEdited = doc_.activePart == parts.front();
    p.raw = behind && baseEdited;
    p.rawPart = behind && !baseEdited ? doc_.activePartInfo().id : 0;
    if (p.job.valid() || sig == p.started) return;
    if (interacting && slow) return; // (the release starts the exact run)
    p.started = sig;
    p.cancel = std::make_shared<std::atomic<bool>>(false);
    std::vector<BooleanOperand> ops = booleanOperands(doc_, true);
    p.blended = false;
    for (size_t k = 1; k < ops.size(); ++k) p.blended = p.blended || ops[k].blend > 0.0f;
    BooleanSceneOptions o = booleanOptions_;
    o.weld = true;
    o.cleanTouching = false; // (a few needles in a preview cost nothing; the exact run cleans them)
    o.voxelResolution = 128; // (the preview's fallback: quick)
    o.blendSegments = 4;     // (the fillet: coarser than Make Boolean Mesh's, quick)
    // The base's closed check reads all of it: once per shape of it (a drag moves the others; a stroke keeps its triangles).
    const Mesh& baseMesh = doc_.partMesh(parts.front());
    const uint64_t baseKey = mix(mix(mix(0xBA5Eull, doc_.parts[size_t(parts.front())].id), doc_.partUndo(parts.front()).revision()),
                                 baseMesh.vertexCount() * 31 + baseMesh.triangleCount());
    o.baseClosed = p.closedBase == baseKey;
    std::vector<uint32_t> ids;
    for (int i : parts) ids.push_back(doc_.parts[size_t(i)].id);
    p.job = std::async(std::launch::async, [ops = std::move(ops), o, sig, ids = std::move(ids), cancel = p.cancel, baseKey]() mutable {
        BooleanPreviewResult r;
        const auto t0 = std::chrono::steady_clock::now();
        Mesh out;
        BooleanInfo info;
        o.cancel = cancel.get();
        if (combineOperands(std::move(ops), o, out, r.error, &info)) {
            out.topologyDirty = true;
            r.mesh = std::make_shared<Mesh>(std::move(out));
            r.voxel = info.voxel;
            if (info.voxel) r.error = info.exactError;
            else r.closedBase = baseKey; // (an exact result: every operand was closed)
        } else if (info.cancelled) {
            r.cancelled = true;
            r.error.clear();
        }
        r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        r.signature = sig;
        r.ids = std::move(ids);
        return r;
    });
}

Mesh* App::booleanPreviewMesh() {
    if (!booleanPreview_ || !boolPreview_ || boolPreview_->raw || !boolPreview_->shown.mesh) return nullptr;
    // Only while the Parts it stands for still all take part (one hidden or set to None since: wait for the next run).
    const std::vector<int> parts = booleanPartIndices(doc_);
    if (parts.size() != boolPreview_->shown.ids.size()) return nullptr;
    for (size_t k = 0; k < parts.size(); ++k)
        if (doc_.parts[size_t(parts[k])].id != boolPreview_->shown.ids[k]) return nullptr;
    return boolPreview_->shown.mesh.get();
}

bool App::booleanPreviewDrawn(uint32_t partId) const {
    if (!booleanPreview_ || !boolPreview_ || boolPreview_->raw || !boolPreview_->shown.mesh) return false;
    if (partId == boolPreview_->rawPart) return false; // (being moved or sculpted: drawn as it is)
    const auto& ids = boolPreview_->shown.ids;
    return std::find(ids.begin(), ids.end(), partId) != ids.end();
}

} // namespace sf
