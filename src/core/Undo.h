// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/BVH.h"
#include "core/Dyntopo.h"
#include "core/Mesh.h"
#include "core/Micro.h"
#include "core/Multires.h"
#include "core/ThreadPool.h"
#include "core/TileImage.h"

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace sf {

// Sparse old values of one mesh array: values[i] belongs to element indices[i].
template <class T>
struct UndoChannel {
    std::vector<uint32_t> indices;
    std::vector<T> values;

    bool empty() const { return indices.empty(); }
    void add(uint32_t index, const T& value) {
        indices.push_back(index);
        values.push_back(value);
    }
    // Exchanges the stored values with `target`, so the channel then holds the inverse.
    void swapWith(std::vector<T>& target) {
        for (size_t i = 0; i < indices.size(); ++i) std::swap(target[indices[i]], values[i]);
    }
    // swapWith() in parallel, for channels that list each element once (positions: strokes, transforms).
    void swapWithUnique(std::vector<T>& target) {
        poolFor(indices.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) std::swap(target[indices[i]], values[i]);
        }, 1 << 14);
    }
    size_t bytes() const { return indices.size() * (sizeof(uint32_t) + sizeof(T)); }
};

// The paint-layer stack (core/PaintLayer.h) before a layer edit; applying swaps
// it with the mesh's, so it then holds the inverse. `propertiesOnly` steps
// (opacity, blend, visibility, lock, name) keep just the layer settings and
// the active layer; the others keep every layer's pixels too.
struct PaintStackUndo {
    bool propertiesOnly = false;
    std::vector<glm::vec3> colors, base;
    std::vector<PaintLayer> layers;
    int active = -1;

    static PaintStackUndo capture(const Mesh& mesh, bool propertiesOnly = false);
    void swapWith(Mesh& mesh);
    size_t bytes() const;
};

// Texels of one RGBA8 texture array (core/Texture.h) as 64x64 tiles: only the listed tiles are stored, each
// as its texels or, when they are all the same, as one RGBA value (a blank layer's tile costs 4 bytes).
struct PackedTexels {
    uint32_t id = 0;               // which array: TextureLayer::id, 0 = Base (the texture without layers)
    std::vector<uint32_t> tiles;   // tile index (row-major, sorted)
    std::vector<uint32_t> offsets; // where tile i's bytes start in `data`; offsets.back() == data.size()
    std::vector<uint8_t> data;
    size_t bytes() const { return data.size() + (tiles.size() + offsets.size()) * sizeof(uint32_t); }
};

// Old texels of the 64x64 tiles a texture-paint stroke touched in one layer (core/Texture.h);
// applying swaps them with the texture.
// Material channels (core/TextureChannels.h) are kept per (layer, channel) as the old tile pointers of the
// channel's TileImage: nothing is copied, the tiles are shared with the image until it overwrites them.
struct TextureChannelTiles {
    int layer = -1;      // -1 = Base
    uint8_t channel = 0; // Channel
    std::vector<uint32_t> tiles;
    std::vector<std::shared_ptr<TileImage::Tile>> old; // per tile; null = the image's fill
    size_t bytes() const;
};
struct TextureTileUndo {
    int layer = -1;
    PackedTexels texels; // base colour (no tiles when the stroke painted only material channels)
    std::vector<TextureChannelTiles> channels;
    void swapWith(Mesh& mesh);
    size_t bytes() const;
};

// The texture before a texture edit (create, delete, layer edits, conversions, fills). captureTexture
// (core/Texture.h) holds the whole old texture; commit() (finishTextureUndo) then keeps only what the edit
// changed: the layer settings, and per layer the tiles that differ from the texture after the edit (layers
// are matched by TextureLayer::id). Applying rebuilds that texture from the mesh's and swaps.
struct TextureStackUndo {
    // Uncommitted: the whole texture. Committed: its size, settings and layers without texels. Null = no texture.
    std::shared_ptr<PaintTexture> texture;
    std::vector<PackedTexels> planes; // committed: [0] = Base, then one per layer
    bool committed = false;
    bool paintToTexture = false;
    void commit(const Mesh& mesh); // `mesh` holds the texture after the edit
    void swapWith(Mesh& mesh);
    size_t bytes() const;
};

// The UVs and UV flags (seams, pins; core/Uv.h) before a UV edit. capture() holds the whole arrays; commit()
// (with the mesh after the edit) keeps only the corners that changed when that is smaller. Applying swaps them
// with the mesh's, so the record then holds the inverse.
struct UvUndo {
    bool sparse = false;
    std::vector<glm::vec2> uvs;      // whole: the old array (empty = the mesh had none)
    std::vector<uint8_t> flags;      // whole: the old flags (empty = none)
    UndoChannel<glm::vec2> uvCorners; // sparse: old UVs of changed corners
    UndoChannel<uint8_t> flagCorners; // sparse: old flags of changed corners
    static std::unique_ptr<UvUndo> capture(const Mesh& mesh);
    void commit(const Mesh& mesh);
    void swapWith(Mesh& mesh);
    size_t bytes() const;
};

// The Selection Sets list before a set was stored, renamed, deleted or picked as the Morph target
// (core/SelectionSets.h); applying swaps it with the mesh's. Sets are immutable and shared, so this holds pointers.
struct SelectionSetsUndo {
    std::shared_ptr<const SelectionSetList> list;
    size_t bytes() const; // what only this step keeps alive
};

// The skeleton before a pose (core/Skeleton.h): applying swaps it with the mesh's (shared, immutable).
struct SkinUndo {
    std::shared_ptr<const SkinRig> rig;
};

// Adding or removing a whole Part (Extract's Accept; core/Document.h). Applied by the undo / redo commands,
// which see the whole scene: the record itself leaves the mesh alone.
struct PartStep;
struct MicroInkStep;
// The transform and per-vertex weights of a transform step (core/MeshTransform.h), kept on Pose Mesh steps so
// Figure Pose can replay them at full resolution (core/FigurePose.h).
struct TransformOp;

// "The active paint layer" for UndoRecord::captureColors.
inline constexpr int kActivePaintLayer = -2;

// One undoable step: any mix of sparse channels, or a full mesh snapshot
// (topology/layer-set changes; the snapshot holds every attribute).
//  - positions: the stroke's target array (positions, layer base or a layer's
//    offsets; see Mesh::layerTarget), selected by `layer`; layerOffsets: every
//    layer's offsets too (transforms). Each lists a vertex at most once.
//  - mask / colors: per-vertex mask and vertex paint. `colors` holds the paint
//    target of `paintLayer` (Mesh::colors without paint layers, else Base for
//    -1 or that layer's colours, with its coverage in `paintAlpha`)
//  - paint: the whole paint-layer stack (layer add / delete / merge / settings)
//  - hidden / face groups: per-triangle visibility and group ids
//  - textureTiles / texture: texture-paint tiles of one layer, or the whole texture
//  - subdiv: a subdivision level step or level edit (core/Multires.h), applied on its own
//  - topology: the slots a dynamic-topology stroke changed (core/Dyntopo.h), applied before the channels
//  - part: a Part added to the scene (Extract), taken out on undo and put back on redo
//  - micro: the grid tiles a stroke on a micro level changed, or a whole micro level (core/Micro.h)
//  - ink: an edit or removal of a stroke a micro level keeps editable (core/MicroHistory.h), applied on its own
//  - uvs: per triangle corner texture coordinates (restoring a selection set's UVs)
//  - sets: the Selection Sets list (core/SelectionSets.h)
//  - creases: per triangle corner edge creases (core/EdgeSelect.h)
//  - transformOp / group: see below (bookkeeping only; nothing to apply)
// Polygon mode's selection on either side of an operation (core/PolyOps.h): one Undo puts back the mesh AND what was
// selected, one Redo what the operation left selected. Ids are the mesh's own (triangles, vertices, edges as vertex
// pairs); `element` is a PolyElement.
struct PolySelSnapshot {
    uint8_t element = 2;
    std::vector<uint32_t> points, faces;
    std::vector<glm::uvec2> edges;
};
struct PolySelUndo {
    PolySelSnapshot before, after;
};

// Record old values before changing them (ensureX() the attribute first);
// undo allocates a missing attribute so values can always be restored.
struct UndoRecord {
    std::string label;
    int layer = -1;
    UndoChannel<glm::vec3> positions;
    // Transforms (core/MeshTransform.h) move the base and every sculpt layer together: with `positions` on the
    // base (layer -1), layerOffsets[i] holds the old offsets of layer i for the same vertices.
    std::vector<UndoChannel<glm::vec3>> layerOffsets;
    UndoChannel<float> mask;
    UndoChannel<glm::vec3> colors;
    int paintLayer = -1;
    UndoChannel<float> paintAlpha;
    std::unique_ptr<PaintStackUndo> paint;
    UndoChannel<uint8_t> hidden;
    UndoChannel<uint32_t> facegroups;
    std::unique_ptr<TextureTileUndo> textureTiles;
    std::unique_ptr<TextureStackUndo> texture;
    std::unique_ptr<Mesh> mesh;
    std::unique_ptr<BVH> meshBvh; // with `mesh`: its tree, when the step that made it had one (applying swaps it too)
    std::unique_ptr<SubdivUndo> subdiv;
    std::unique_ptr<TopologyUndo> topology;
    std::shared_ptr<PartStep> part; // (shared: PartStep is defined in core/Document.h)
    std::unique_ptr<UvUndo> uv;           // UVs, seams and pins (UV Editor, core/Uv.h)
    // Micro-displacement tiles of a stroke, or a micro level added / removed (core/Micro.h). Shared: a stroke kept
    // editable (Forge Ink, core/MicroHistory.h) keeps the same tiles in its record, and replaying it rewrites them here.
    std::shared_ptr<MicroUndo> micro;
    std::shared_ptr<MicroInkStep> ink;    // an edit or removal of a kept stroke (core/MicroHistory.h)
    UndoChannel<glm::vec2> uvs;           // per corner (index = triangle * 3 + corner)
    std::unique_ptr<SelectionSetsUndo> sets;
    std::unique_ptr<SkinUndo> skin;       // the skeleton and pose before a pose step (core/Skeleton.h)
    std::unique_ptr<PartFrame> frame;     // Mesh::frame before this step (undo and redo swap it with the mesh's)
    std::shared_ptr<PolySelUndo> polySel; // a Polygon mode op: the selection before and after (undoOnce / redoOnce restore it)
    UndoChannel<float> creases;           // per corner, like `uvs`
    std::shared_ptr<const TransformOp> transformOp; // a Pose Mesh transform (core/FigurePose.h); not applied by undo
    // Steps pushed together on several Parts' histories (Figure Pose's Apply) share a non-zero id: the undo and
    // redo commands take every Part's top step with that id as one step.
    uint64_t group = 0;
    // Stamped by UndoStack::push. `seq` orders every step of every Part's history (never reused); `batch` is the id of
    // the UndoBatchScope the step was pushed in (0 = none): the undo and redo commands take the steps of one batch
    // together (an AI agent's batch, a checkpoint restore; core/UndoBatch.h).
    uint64_t seq = 0, batch = 0;

    bool empty() const {
        return positions.empty() && mask.empty() && colors.empty() && paintAlpha.empty() && hidden.empty() &&
               facegroups.empty() && !mesh && !paint && !textureTiles && !texture && !subdiv && !topology && !part && !micro && !ink &&
               uvs.empty() && !sets && !skin && !uv && creases.empty() && !frame;
    }
    // Only a micro level's tiles or a kept stroke's edit: the base mesh (points, faces, mask...) is untouched.
    bool microOnly() const {
        return (micro || ink) && positions.empty() && layerOffsets.empty() && mask.empty() && colors.empty() && paintAlpha.empty() &&
               hidden.empty() && facegroups.empty() && !mesh && !paint && !textureTiles && !texture && !subdiv && !topology && !part &&
               uvs.empty() && !sets && !uv && creases.empty();
    }
    size_t approxBytes() const;
    // approxBytes() without the kept tree: what the byte budget counts, so a tree (a fifth of a 10M triangle mesh
    // step) doesn't push the remesh step it saves a rebuild for out of the history.
    size_t budgetBytes() const { return approxBytes() - (meshBvh ? meshBvh->memoryBytes() : 0); }

    // Convenience snapshots of whole attributes (or of `elements` only), e.g.
    // before "mask all", "invert mask", "fill color" or "hide group".
    static UndoRecord captureMask(const Mesh& mesh, std::string label, std::span<const uint32_t> verts = {});
    // captureColors records the paint target of `paintLayer` (default: the active paint layer).
    static UndoRecord captureColors(const Mesh& mesh, std::string label, std::span<const uint32_t> verts = {},
                                    int paintLayer = kActivePaintLayer);
    static UndoRecord captureHidden(const Mesh& mesh, std::string label, std::span<const uint32_t> tris = {});
    static UndoRecord captureFaceGroups(const Mesh& mesh, std::string label, std::span<const uint32_t> tris = {});
};

// Watches an UndoStack: the Sculpt Timeline (core/Timeline.h) keeps its history tree in step with it. Held by the
// stack (UndoStack::listener), so it moves with it (each Part's history has its own).
struct UndoListener {
    virtual ~UndoListener() = default;
    // A step was pushed (it is the stack's last undo step); `discardedRedo` holds the redo steps the push is about
    // to drop (redo_.back() is the next redo) and may be moved from.
    virtual void undoPushed(UndoRecord& pushed, std::deque<UndoRecord>& discardedRedo) = 0;
    // Around UndoStack::undo / redo applying `r` to `mesh`.
    virtual void undoApplying(UndoRecord& r, Mesh& mesh, bool isUndo) = 0;
    virtual void undoApplied(UndoRecord& r, Mesh& mesh, bool isUndo) = 0;
    virtual void undoDroppedOldest() = 0; // the byte budget dropped the oldest undo step
    virtual void undoCleared() = 0;
    // The shape changed outside the history (UndoStack::dropRedo): nothing but the way back may be kept.
    virtual void redoDropped(std::deque<UndoRecord>& discardedRedo) = 0;
};

// Where steps are being pushed from: while a scope is open, every step pushed (on any Part's history) carries its id.
// Ids come from the same counter as step numbers, so they never repeat.
uint64_t nextUndoSeq();
class UndoBatchScope {
public:
    UndoBatchScope();
    // `join`: inside a batch already open, its steps keep that batch's id (one undo step with the rest of it).
    explicit UndoBatchScope(bool join);
    ~UndoBatchScope();
    UndoBatchScope(const UndoBatchScope&) = delete;
    UndoBatchScope& operator=(const UndoBatchScope&) = delete;
    uint64_t id() const { return id_; }
private:
    uint64_t id_, previous_;
};
// A place in the whole scene's history (core/UndoBatch.h): for every Part's history (by mesh key) the `seq` of its top
// applied step (0 = none), plus what the scene looked like then. No copies of the scene: going back is undo.
struct HistoryMark {
    uint64_t epoch = 0; // Document::historyEpoch when made
    uint64_t hash = 0;  // sceneHash() when made, of the scope below
    bool everything = false; // HashScope::Everything (a checkpoint) rather than Mesh (a batch)
    std::map<uint32_t, uint64_t> tops;
    std::shared_ptr<const struct PartListState> parts; // a checkpoint's: the list's shading, folders, order, what is shown (core/UndoBatch.h)
};

class Timeline;

class UndoStack {
    friend class Timeline; // moves steps between undo and redo without applying them (core/Timeline.h)
public:
    UndoStack() : revision_(freshRevision()) {}
    UndoStack(UndoStack&&) = default; // move-only (records own mesh snapshots)
    UndoStack& operator=(UndoStack&&) = default;
    UndoStack(const UndoStack&) = delete;
    UndoStack& operator=(const UndoStack&) = delete;
    void push(UndoRecord record);
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    const std::string& undoLabel() const { return undo_.back().label; }
    const std::string& redoLabel() const { return redo_.back().label; }
    size_t undoCount() const { return undo_.size(); }
    size_t redoCount() const { return redo_.size(); }
    const UndoRecord* redoStep(size_t back) const { return back < redo_.size() ? &redo_[redo_.size() - 1 - back] : nullptr; }
    // The step the next undo / redo applies (null if none): after undo() the undone step is lastRedo().
    UndoRecord* lastUndo() { return undo_.empty() ? nullptr : &undo_.back(); }
    UndoRecord* lastRedo() { return redo_.empty() ? nullptr : &redo_.back(); }
    // The undo step BACK places below the top (0 = the next undo), or null.
    const UndoRecord* undoStep(size_t back) const { return back < undo_.size() ? &undo_[undo_.size() - 1 - back] : nullptr; }

    // Every step, undo side then redo side (oldest first within each): a walk that stamps batch ids puts them back with it.
    template <class F> void forEachStep(F&& f) {
        for (UndoRecord& r : undo_) f(r);
        for (UndoRecord& r : redo_) f(r);
    }
    bool hasStep(uint64_t seq) const {
        const auto is = [&](const UndoRecord& r) { return r.seq == seq; };
        return std::any_of(undo_.begin(), undo_.end(), is) || std::any_of(redo_.begin(), redo_.end(), is);
    }
    // The `seq` of the last step the byte budget dropped from the bottom (0 = none has been): with every undo step
    // undone, the Part is exactly as that step left it. A history position is "after step N" (0 = the very start).
    uint64_t retainedBase() const { return retainedBase_; }
    // The position this history is at now: the top applied step, or the retained base when none is left.
    uint64_t topSeq() const { return undo_.empty() ? retainedBase_ : undo_.back().seq; }
    // Whether undoing / redoing can bring this history to "after step `seq`": it holds that step, or the steps below
    // it were dropped (it IS the base). Position 0 is reachable only while nothing has been dropped.
    bool reaches(uint64_t seq) const { return seq == retainedBase_ || hasStep(seq); }

    // Both rebuild/refit the BVH as needed.
    bool undo(Mesh& mesh, BVH& bvh);
    bool redo(Mesh& mesh, BVH& bvh);
    void clear(); // (a Document's own: Document::clearHistory, so its marks know)
    // Forgets what was undone (and a Sculpt Timeline's side branches). For a change the history does not record (a Parametric slider reshaping the figure):
    // redoing across it would write old positions onto the new shape.
    void dropRedo();
    // Bumped by every push, undo and redo (unsaved-changes tracking, and the key of whatever is worked out from the mesh).
    // Every new or cleared history starts at a number no other one in this process had: counted from 0 each time, the same
    // project opened again had the count of the one before it, and its size line, Mesh Check and more stayed the old model's.
    // Never 0, and never kept in a file.
    uint64_t revision() const { return revision_; }
    // revision() without the pushes, undos and redos of microOnly() steps: changes when the base mesh may have (#184: a
    // stroke on a micro level re-counted Merge by Distance over every base point, ~300 ms at its end on 2.6M points).
    uint64_t baseRevision() const { return revision_ - microRevisions_; }
    // Memory the undo steps hold (UndoRecord::approxBytes), as counted against byteBudget.
    size_t undoBytes() const;

    // What the history may hold. 0 (the default) follows the computer: undoBudgetBytes (core/MemoryGuard.h), asked on
    // every push; any other value is fixed (the pose history never drops: max).
    size_t byteBudget = 0;
    size_t budget() const; // the figure in force now (Preferences > Performance)
    // What the budget did since the last call, for the status line: steps dropped, and whether the one step left is
    // over the budget on its own (a whole-mesh step is kept anyway), and whether a dropped step was a Figure Pose's end
    // or one of its Parts' posed steps (Ctrl+Z can't bring that pose back any more). Empty = nothing to say.
    struct Notice {
        size_t dropped = 0;
        bool lastStepOver = false;
        bool poseLost = false;
        bool any() const { return dropped || lastStepOver || poseLost; }
    };
    Notice takeNotice();
    size_t droppedTotal() const { return droppedTotal_; }
    bool lastStepOverBudget() const { return lastStepOver_; }
    std::shared_ptr<UndoListener> listener; // the Sculpt Timeline (core/Timeline.h), if one watches this history

private:
    static void apply(UndoRecord& r, Mesh& mesh, BVH& bvh);
    static uint64_t freshRevision();
    void enforceBudget();

    std::deque<UndoRecord> undo_, redo_;
    uint64_t revision_, microRevisions_ = 0, retainedBase_ = 0;
    size_t droppedPending_ = 0, droppedTotal_ = 0;
    bool lastStepOver_ = false, overPending_ = false, poseLostPending_ = false;
};

} // namespace sf
