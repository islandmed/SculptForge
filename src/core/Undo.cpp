// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Undo.h"

#include "core/Document.h"
#include "core/FigurePose.h"
#include "core/MemoryGuard.h"
#include "core/MeshTransform.h"
#include "core/MicroHistory.h"
#include "core/SelectionSets.h"

#include <algorithm>
#include <atomic>
#include <utility>

namespace sf {

namespace {

// What a whole mesh held by a step costs (the vertex and triangle arrays and their attributes).
size_t meshBytes(const Mesh& m) {
    return m.vertexCount() * ((2 + (m.base.empty() ? 0 : 1 + m.layers.size())) * sizeof(glm::vec3) + 8 * sizeof(uint32_t)) +
           m.triangleCount() * (sizeof(glm::uvec3) + sizeof(glm::vec3) + 4 * sizeof(uint32_t)) + m.mask.size() * sizeof(float) +
           m.colors.size() * sizeof(glm::vec3) + m.facegroups.size() * sizeof(uint32_t) + m.hidden.size() +
           m.uvs.size() * sizeof(glm::vec2) + m.quadPartners.size() * sizeof(uint32_t) + m.creases.size() * sizeof(float);
}

} // namespace

size_t UndoRecord::approxBytes() const {
    size_t bytes = positions.bytes() + mask.bytes() + colors.bytes() + paintAlpha.bytes() + hidden.bytes() +
                   facegroups.bytes() + (paint ? paint->bytes() : 0) +
                   (textureTiles ? textureTiles->bytes() : 0) + (texture ? texture->bytes() : 0) +
                   (subdiv ? subdiv->bytes() : 0) + (topology ? topology->bytes() : 0) +
                   (micro ? micro->bytes() : 0) + (ink ? ink->bytes() : 0) + uvs.bytes() + (sets ? sets->bytes() : 0) + (uv ? uv->bytes() : 0) +
                   creases.bytes() + (transformOp ? transformOp->bytes() : 0);
    for (const auto& l : layerOffsets) bytes += l.bytes();
    if (mesh) bytes += meshBytes(*mesh);
    // A deleted Part (Document::removePartUndoable) stays in its step: counted, so the budget lets it go in time.
    if (part && part->stashed && part->stashed->data.use_count() == 1)
        bytes += part->stashed->data->mesh.memoryBytes() + part->stashed->data->undo.undoBytes() + // (what it holds now)
                 part->stashed->data->bvh.memoryBytes(); // (empty for a Pose Mesh: Document::applyPartStep lets it go)
    if (part && part->pose) bytes += part->pose->rest.capacity() * sizeof(glm::vec3); // (Figure Pose's rest positions)
    if (meshBvh) bytes += meshBvh->memoryBytes();
    if (mesh) {
        bytes += mesh->paintBase.size() * sizeof(glm::vec3);
        for (const auto& l : mesh->paintLayers) bytes += l.color.size() * sizeof(glm::vec3) + l.alpha.size() * sizeof(float);
    }
    return bytes;
}

namespace {

// Records `get(i)` for the listed elements, or for all `count` when `which` is empty.
template <class T, class Get>
void captureChannel(UndoChannel<T>& ch, size_t count, std::span<const uint32_t> which, Get get) {
    if (which.empty()) {
        ch.indices.resize(count);
        ch.values.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            ch.indices[i] = i;
            ch.values[i] = get(i);
        }
        return;
    }
    for (uint32_t i : which) ch.add(i, get(i));
}

} // namespace

UndoRecord UndoRecord::captureMask(const Mesh& mesh, std::string label, std::span<const uint32_t> verts) {
    UndoRecord r;
    r.label = std::move(label);
    captureChannel(r.mask, mesh.vertexCount(), verts, [&](uint32_t v) { return mesh.maskAt(v); });
    return r;
}

UndoRecord UndoRecord::captureColors(const Mesh& mesh, std::string label, std::span<const uint32_t> verts,
                                     int paintLayer) {
    UndoRecord r;
    r.label = std::move(label);
    if (mesh.paintLayers.empty()) {
        captureChannel(r.colors, mesh.vertexCount(), verts, [&](uint32_t v) { return mesh.colorAt(v); });
        return r;
    }
    if (paintLayer == kActivePaintLayer) paintLayer = mesh.activePaintLayer;
    if (paintLayer < -1 || paintLayer >= int(mesh.paintLayers.size())) paintLayer = -1;
    r.paintLayer = paintLayer;
    if (paintLayer < 0) {
        captureChannel(r.colors, mesh.vertexCount(), verts, [&](uint32_t v) { return mesh.paintBase[v]; });
        return r;
    }
    const PaintLayer& l = mesh.paintLayers[size_t(paintLayer)];
    captureChannel(r.colors, mesh.vertexCount(), verts, [&](uint32_t v) { return l.color[v]; });
    captureChannel(r.paintAlpha, mesh.vertexCount(), verts, [&](uint32_t v) { return l.alpha[v]; });
    return r;
}

PaintStackUndo PaintStackUndo::capture(const Mesh& mesh, bool propertiesOnly) {
    PaintStackUndo s;
    s.propertiesOnly = propertiesOnly;
    s.active = mesh.activePaintLayer;
    if (!propertiesOnly) {
        s.colors = mesh.colors;
        s.base = mesh.paintBase;
        s.layers = mesh.paintLayers;
        return s;
    }
    for (const PaintLayer& l : mesh.paintLayers) {
        PaintLayer p;
        p.name = l.name;
        p.opacity = l.opacity;
        p.blend = l.blend;
        p.visible = l.visible;
        p.locked = l.locked;
        s.layers.push_back(std::move(p));
    }
    return s;
}

void PaintStackUndo::swapWith(Mesh& mesh) {
    std::swap(active, mesh.activePaintLayer);
    if (!propertiesOnly) {
        // Painted <-> unpainted changes which vertex attributes the renderer uploads.
        if (colors.empty() != mesh.colors.empty()) mesh.topologyDirty = true;
        std::swap(colors, mesh.colors);
        std::swap(base, mesh.paintBase);
        std::swap(layers, mesh.paintLayers);
        mesh.markAllDirty();
        return;
    }
    for (size_t i = 0; i < layers.size() && i < mesh.paintLayers.size(); ++i) {
        PaintLayer& a = layers[i];
        PaintLayer& b = mesh.paintLayers[i];
        std::swap(a.name, b.name);
        std::swap(a.opacity, b.opacity);
        std::swap(a.blend, b.blend);
        std::swap(a.visible, b.visible);
        std::swap(a.locked, b.locked);
    }
    compositePaintAll(mesh);
}

size_t PaintStackUndo::bytes() const {
    size_t n = (colors.size() + base.size()) * sizeof(glm::vec3) + layers.size() * sizeof(PaintLayer);
    for (const auto& l : layers) n += l.color.size() * sizeof(glm::vec3) + l.alpha.size() * sizeof(float);
    return n;
}

UndoRecord UndoRecord::captureHidden(const Mesh& mesh, std::string label, std::span<const uint32_t> tris) {
    UndoRecord r;
    r.label = std::move(label);
    captureChannel(r.hidden, mesh.triangleCount(), tris, [&](uint32_t t) { return uint8_t(mesh.triangleHidden(t)); });
    return r;
}

UndoRecord UndoRecord::captureFaceGroups(const Mesh& mesh, std::string label, std::span<const uint32_t> tris) {
    UndoRecord r;
    r.label = std::move(label);
    captureChannel(r.facegroups, mesh.triangleCount(), tris, [&](uint32_t t) { return mesh.facegroupAt(t); });
    return r;
}

namespace {
std::atomic<uint64_t> gSeq{0}, gBatch{0};
} // namespace

uint64_t nextUndoSeq() { return ++gSeq; }
UndoBatchScope::UndoBatchScope() : id_(nextUndoSeq()), previous_(gBatch.exchange(id_)) {}
UndoBatchScope::UndoBatchScope(bool join)
    : id_(join && gBatch.load() ? gBatch.load() : nextUndoSeq()), previous_(gBatch.exchange(id_)) {}
UndoBatchScope::~UndoBatchScope() { gBatch = previous_; }

uint64_t UndoStack::anotherForgotten() {
    static std::atomic<uint64_t> last{0};
    return ++last;
}

void UndoStack::push(UndoRecord record) {
    if (record.empty()) return;
    record.seq = nextUndoSeq();
    record.batch = gBatch.load();
    microRevisions_ += record.microOnly();
    undo_.push_back(std::move(record));
    if (listener) listener->undoPushed(undo_.back(), redo_);
    redo_.clear();
    ++revision_;
    forgotten_ = anotherForgotten();
    enforceBudget();
}

// Swaps the record's state with the mesh, so the record now holds the inverse.
void UndoStack::apply(UndoRecord& r, Mesh& mesh, BVH& bvh) {
    if (r.subdiv) {
        if (r.sets) std::swap(mesh.selectionSets, r.sets->list); // (levels removed took the sets that fit none of the rest)
        applySubdivUndo(*r.subdiv, mesh, bvh);
        return;
    }
    if (r.ink) { // (replays strokes on the micro level: the base doesn't move)
        r.ink->swapWith(mesh, bvh);
        return;
    }
    if (r.micro) r.micro->swapWith(mesh); // (the base doesn't move: no BVH work)
    if (r.sets) std::swap(mesh.selectionSets, r.sets->list);
    if (r.skin) std::swap(mesh.skin, r.skin->rig);
    if (r.frame) std::swap(*r.frame, mesh.frame);
    if (r.mesh) {
        std::swap(*r.mesh, mesh);
        mesh.topologyDirty = true;
        // The tree of the mesh that goes comes along: a rebuild is seconds at 10M triangles.
        if (r.meshBvh && r.meshBvh->nodeCount()) bvh.swapTree(*r.meshBvh);
        else bvh.build(mesh);
        return;
    }
    if (r.topology) {
        // A dynamic-topology stroke: its slots back, then what follows from them (the other channels name
        // slots it didn't touch).
        r.topology->swapWith(mesh);
        mesh.rebuildTopology();
        std::vector<uint32_t> restored;
        for (uint32_t v : r.topology->reevaluate)
            if (v < mesh.vertexCount()) restored.push_back(v);
        if (!restored.empty() && !mesh.layers.empty()) mesh.evaluate(restored);
        if (!restored.empty() && !mesh.paintLayers.empty()) compositePaint(mesh, restored);
        mesh.recomputeAllNormals();
        // The slots it changed leave, join or refit in the tree (a stroke's few thousand, not the whole mesh).
        bvh.syncTopologyChange(mesh, r.topology->triangleSlots, r.topology->vertexSlots);
    }
    if (!r.positions.empty()) {
        r.positions.swapWithUnique(mesh.layerTarget(r.layer));
        for (size_t i = 0; i < r.layerOffsets.size() && i < mesh.layers.size(); ++i)
            r.layerOffsets[i].swapWithUnique(mesh.layers[i].delta);
        mesh.evaluate(r.positions.indices);
        mesh.updateNormalsForUpload(r.positions.indices);
        // Refits only grow boxes: after moving much of the mesh (a transform), tighten the whole tree instead.
        if (r.positions.indices.size() * 4 > mesh.vertexCount()) bvh.refitAll(mesh);
        else bvh.refit(mesh, r.positions.indices);
    }
    if (!r.mask.empty()) {
        r.mask.swapWith(mesh.ensureMask());
        for (uint32_t v : r.mask.indices) mesh.markMaskDirty(v);
        // Nothing masked any more: no mask, as Clear Mask leaves it (what asks hasMask() would go on as if something were).
        const bool some = std::any_of(r.mask.indices.begin(), r.mask.indices.end(), [&](uint32_t v) { return mesh.mask[v] != 0.0f; });
        if (!some && std::all_of(mesh.mask.begin(), mesh.mask.end(), [](float m) { return m == 0.0f; })) mesh.clearMask(), mesh.markAllMaskDirty();
    }
    if (r.paint) r.paint->swapWith(mesh);
    if (r.uv) r.uv->swapWith(mesh);
    if (!r.creases.empty()) {
        r.creases.swapWith(mesh.ensureCreases());
        if (std::all_of(mesh.creases.begin(), mesh.creases.end(), [](float c) { return c == 0.0f; })) mesh.clearCreases();
    }
    if (r.texture) r.texture->swapWith(mesh);
    if (r.textureTiles) r.textureTiles->swapWith(mesh);
    if (!r.colors.empty()) {
        const int layer = r.paintLayer;
        if (mesh.paintLayers.empty()) {
            r.colors.swapWith(mesh.ensureColors());
        } else if (layer < 0 || layer >= int(mesh.paintLayers.size())) {
            r.colors.swapWith(mesh.paintBase);
        } else {
            r.colors.swapWith(mesh.paintLayers[size_t(layer)].color);
            if (!r.paintAlpha.empty()) r.paintAlpha.swapWith(mesh.paintLayers[size_t(layer)].alpha);
        }
        compositePaint(mesh, r.colors.indices); // marks them dirty
    }
    // Picking reads `hidden` directly, so the BVH needs no update.
    if (!r.hidden.empty()) {
        r.hidden.swapWith(mesh.ensureHidden());
        // None hidden any more: no list, as before the first hiding (what asks hasHidden() would go on as if some were).
        const bool some = std::any_of(r.hidden.indices.begin(), r.hidden.indices.end(), [&](uint32_t t) { return mesh.hidden[t] != 0; });
        if (!some && std::all_of(mesh.hidden.begin(), mesh.hidden.end(), [](uint8_t h) { return h == 0; })) mesh.clearHidden();
        mesh.facesDirty = true;
    }
    if (!r.facegroups.empty()) {
        r.facegroups.swapWith(mesh.ensureFaceGroups());
        mesh.facesDirty = true;
    }
    if (!r.uvs.empty()) {
        if (mesh.uvs.size() != mesh.triangleCount() * 3) mesh.uvs.assign(mesh.triangleCount() * 3, glm::vec2(0.0f));
        r.uvs.swapWith(mesh.uvs);
        mesh.facesDirty = true;
        mesh.topologyDirty = true;
    }
}

size_t SelectionSetsUndo::bytes() const {
    if (!list) return 0;
    size_t total = 0;
    for (const auto& s : list->sets)
        if (s.use_count() == 1) total += s->bytes();
    return total;
}

std::unique_ptr<UvUndo> UvUndo::capture(const Mesh& mesh) {
    auto u = std::make_unique<UvUndo>();
    u->uvs = mesh.uvs;
    u->flags = mesh.uvFlags;
    return u;
}

void UvUndo::commit(const Mesh& mesh) {
    // Sparse when the arrays keep their sizes and under half of the corners changed.
    if (sparse || uvs.size() != mesh.uvs.size() || flags.size() != mesh.uvFlags.size()) return;
    UndoChannel<glm::vec2> cu;
    UndoChannel<uint8_t> cf;
    for (uint32_t c = 0; c < uvs.size(); ++c)
        if (uvs[c] != mesh.uvs[c]) cu.add(c, uvs[c]);
    for (uint32_t c = 0; c < flags.size(); ++c)
        if (flags[c] != mesh.uvFlags[c]) cf.add(c, flags[c]);
    if (cu.bytes() + cf.bytes() >= (uvs.size() * sizeof(glm::vec2) + flags.size()) / 2) return;
    uvCorners = std::move(cu);
    flagCorners = std::move(cf);
    std::vector<glm::vec2>().swap(uvs);
    std::vector<uint8_t>().swap(flags);
    sparse = true;
}

void UvUndo::swapWith(Mesh& mesh) {
    if (sparse) {
        if (mesh.uvs.size() >= mesh.triangleCount() * 3) uvCorners.swapWith(mesh.uvs);
        if (mesh.uvFlags.size() >= mesh.triangleCount() * 3) flagCorners.swapWith(mesh.uvFlags);
    } else {
        std::swap(uvs, mesh.uvs);
        std::swap(flags, mesh.uvFlags);
    }
    mesh.facesDirty = true; // the renderer's per-triangle UVs
}

size_t UvUndo::bytes() const {
    return uvs.size() * sizeof(glm::vec2) + flags.size() + uvCorners.bytes() + flagCorners.bytes();
}

bool UndoStack::undo(Mesh& mesh, BVH& bvh) {
    if (undo_.empty()) return false;
    UndoRecord r = std::move(undo_.back());
    undo_.pop_back();
    if (listener) listener->undoApplying(r, mesh, true);
    apply(r, mesh, bvh);
    redo_.push_back(std::move(r));
    if (listener) listener->undoApplied(redo_.back(), mesh, true);
    ++revision_;
    microRevisions_ += redo_.back().microOnly();
    return true;
}

bool UndoStack::redo(Mesh& mesh, BVH& bvh) {
    if (redo_.empty()) return false;
    UndoRecord r = std::move(redo_.back());
    redo_.pop_back();
    if (listener) listener->undoApplying(r, mesh, false);
    apply(r, mesh, bvh);
    undo_.push_back(std::move(r));
    if (listener) listener->undoApplied(undo_.back(), mesh, false);
    ++revision_;
    microRevisions_ += undo_.back().microOnly();
    return true;
}

void UndoStack::dropRedo() {
    forgotten_ = anotherForgotten();
    if (listener) listener->redoDropped(redo_); // (also with nothing to redo: a timeline keeps side branches)
    if (redo_.empty()) return;
    redo_.clear();
    ++revision_;
}

void UndoStack::clear() {
    forgotten_ = anotherForgotten();
    undo_.clear();
    redo_.clear();
    retainedBase_ = 0;
    if (listener) listener->undoCleared();
}

size_t UndoStack::undoBytes() const {
    size_t total = 0;
    for (const auto& r : undo_) total += r.approxBytes();
    return total;
}

size_t UndoStack::budget() const { return byteBudget ? byteBudget : undoBudgetBytes(undoBytes()); }

UndoStack::Notice UndoStack::takeNotice() {
    Notice n{droppedPending_, overPending_, poseLostPending_};
    droppedPending_ = 0;
    overPending_ = false;
    poseLostPending_ = false;
    return n;
}

void UndoStack::enforceBudget() {
    size_t total = 0;
    for (const auto& r : undo_) total += r.budgetBytes();
    const size_t limit = byteBudget ? byteBudget : undoBudgetBytes(total);
    const size_t before = droppedPending_;
    while (undo_.size() > 1 && total > limit) {
        total -= undo_.front().budgetBytes();
        // (a pose's end, or a Part's step of it: undo can't bring that pose back now; the status line says so)
        if (undo_.front().group || (undo_.front().part && undo_.front().part->isPose)) poseLostPending_ = true;
        retainedBase_ = undo_.front().seq;
        undo_.pop_front();
        ++droppedPending_;
        ++droppedTotal_;
        if (listener) listener->undoDroppedOldest();
    }
    const bool over = undo_.size() == 1 && total > limit;
    if (over && (!lastStepOver_ || droppedPending_ != before)) overPending_ = true;
    lastStepOver_ = over;
}

} // namespace sf
