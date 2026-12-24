// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/UndoBatch.h"

#include "core/FigurePose.h"
#include "core/PaintLayer.h"
#include "core/PolyOps.h"
#include "core/Reference.h"
#include "core/SelectionSets.h"
#include "core/Splats.h"

#include <algorithm>
#include <cstring>

namespace sf {

namespace {

// The Parts that have a history of their own: one index per PartData (linked copies share theirs).
std::vector<int> historyParts(const Document& doc) {
    std::vector<int> out;
    std::vector<const PartData*> seen;
    for (int i = 0; i < doc.partCount(); ++i) {
        const PartData* d = doc.parts[size_t(i)].data.get();
        if (std::find(seen.begin(), seen.end(), d) != seen.end()) continue;
        seen.push_back(d);
        out.push_back(i);
    }
    return out;
}

// The Part that was active, made active again when it still exists (a walk selects the Parts it needs).
struct KeepActive {
    Document& doc;
    uint32_t id;
    explicit KeepActive(Document& d) : doc(d), id(d.parts[size_t(d.activePart)].id) {}
    ~KeepActive() {
        const int i = doc.partIndex(id);
        if (i >= 0 && i != doc.activePart) doc.selectPart(i);
    }
};

// Takes the rest of batch `batch`: the newest of its steps (undo) or the oldest (redo) on any Part, until none is left.
void followBatch(Document& doc, uint64_t batch, bool isUndo) {
    for (int guard = 0; guard < (1 << 20); ++guard) {
        int best = -1;
        uint64_t bestSeq = 0;
        for (int i : historyParts(doc)) {
            const UndoStack& s = doc.partUndo(i);
            const UndoRecord* r = isUndo ? (s.canUndo() ? s.undoStep(0) : nullptr) : (s.canRedo() ? s.redoStep(0) : nullptr);
            if (!r || r->batch != batch) continue;
            if (best < 0 || (isUndo ? r->seq > bestSeq : r->seq < bestSeq)) best = i, bestSeq = r->seq;
        }
        if (best < 0) return;
        if (!doc.checkedOut(best)) doc.selectPart(best);
        if (!(isUndo ? undoOnce(doc) : redoOnce(doc))) return;
    }
}

std::map<uint32_t, uint64_t> topsOf(const Document& doc) {
    std::map<uint32_t, uint64_t> tops;
    for (int i : historyParts(doc)) tops[doc.meshKey(i)] = doc.partUndo(i).topSeq();
    return tops;
}

uint64_t targetOf(const HistoryMark& m, uint32_t key) {
    const auto it = m.tops.find(key);
    return it == m.tops.end() ? 0 : it->second;
}

// 64-bit hash of raw bytes, eight at a time.
struct Hasher {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    void word(uint64_t w) {
        h = (h ^ w) * 0xFF51AFD7ED558CCDull;
        h ^= h >> 31;
    }
    void bytes(const void* p, size_t n) {
        word(n);
        const auto* b = static_cast<const unsigned char*>(p);
        size_t i = 0;
        if (n >= 256) { // four independent chains, so the multiplies overlap (a mesh is hundreds of MB): ~3x the one-chain speed
            constexpr uint64_t kMul = 0xFF51AFD7ED558CCDull;
            uint64_t lane[4] = {h, h + 1, h + 2, h + 3};
            for (; i + 32 <= n; i += 32) {
                uint64_t w[4];
                std::memcpy(w, b + i, 32);
                for (int k = 0; k < 4; ++k) {
                    lane[k] = (lane[k] ^ w[k]) * kMul;
                    lane[k] ^= lane[k] >> 31;
                }
            }
            for (uint64_t l : lane) word(l);
        }
        for (; i + 8 <= n; i += 8) {
            uint64_t w;
            std::memcpy(&w, b + i, 8);
            word(w);
        }
        uint64_t tail = 0;
        if (i < n) std::memcpy(&tail, b + i, n - i);
        word(tail);
    }
    template <class T> void vec(const std::vector<T>& v) { bytes(v.data(), v.size() * sizeof(T)); }
    // An attribute that is empty, or holds only its default (undo allocates a missing one to restore it): the same hash.
    template <class T> void attribute(const std::vector<T>& v, const T& fill) {
        const bool plain = std::all_of(v.begin(), v.end(), [&](const T& x) { return std::memcmp(&x, &fill, sizeof(T)) == 0; });
        plain ? word(0xA77) : vec(v);
    }
    void str(const std::string& s) { bytes(s.data(), s.size()); }
    template <class T> void pod(const T& v) { bytes(&v, sizeof v); }
};

void hashSelectionSetContent(Hasher& h, const SelectionSetList* list) {
    h.word(list->sets.size());
    h.str(list->morphTarget);
    for (const auto& s : list->sets) {
        h.str(s->name);
        h.word(uint64_t(s->channels) | uint64_t(uint32_t(s->level)) << 32);
        h.word(uint64_t(s->vertexCount) | uint64_t(s->triangleCount) << 32);
        h.vec(s->maskRuns);
        h.vec(s->maskValues);
        h.vec(s->groupRuns);
        h.vec(s->paintRuns);
        h.vec(s->paintValues);
        h.vec(s->hiddenRuns);
        h.vec(s->uvs);
        h.vec(s->positions);
    }
}

void hashSelectionSets(Hasher& out, const SelectionSetList* list) {
    if (!list) return out.word(0x5E7);
    uint64_t kept = list->hashCache.value.load(std::memory_order_relaxed);
    if (!kept) {
        Hasher h;
        hashSelectionSetContent(h, list);
        kept = h.h | 1; // (never 0)
        list->hashCache.value.store(kept, std::memory_order_relaxed);
    }
    out.word(kept);
}

} // namespace

bool undoOnce(Document& doc) {
    doc.syncBvh(); // (a pending rebuild first: a whole-mesh step keeps the tree it swaps out)
    if (!doc.undo.undo(doc.mesh, doc.bvh)) return false;
    UndoRecord* r = doc.undo.lastRedo();
    const uint64_t group = r ? r->group : 0; // (taken first: a Part step may switch the active Part, and its history)
    if (r && r->part) {
        const std::shared_ptr<PartStep> step = r->part;
        const uint32_t was = doc.activePartInfo().id;
        doc.applyPartStep(*step);
        // The active Part went with its own history (not shared with the one active now): its redo is found from here.
        if (step->stashed && step->id == was && step->stashed->data != doc.parts[size_t(doc.activePart)].data) {
            if (doc.awayRedo.step) { // (one already waiting: this walk took two made Parts away; it comes back second)
                doc.awayRedoBelow.push_back(std::move(doc.awayRedo));
                if (doc.awayRedoBelow.size() > 64) doc.awayRedoBelow.erase(doc.awayRedoBelow.begin());
            }
            doc.awayRedo = {step, doc.activePartInfo().id, Document::stackMark(doc.undo)};
        }
        // A deleted active Part came back: it is the active Part again, and Redo returns to the neighbour that held the step.
        if (step->wasActive && !step->stashed && step->id != was) {
            if (const int back = doc.partIndex(step->id); back >= 0) {
                const Document::StackMark backMark = Document::stackMark(doc.undo);
                doc.selectPart(back);
                if (doc.redoSwitch.restoredId) { // (one already waiting: this walk brought back two; it comes second)
                    doc.redoSwitchBelow.push_back(doc.redoSwitch);
                    if (doc.redoSwitchBelow.size() > 64) doc.redoSwitchBelow.erase(doc.redoSwitchBelow.begin());
                }
                doc.redoSwitch = {step->id, was, Document::stackMark(doc.undo), backMark};
            }
        }
    }
    if (r && r->polySel && !r->part) polySelectionRestore(doc, r->polySel->before); // (a Polygon mode op: its selection too)
    if (group) undoGroupOnOtherParts(doc, group, true);
    doc.modified = true;
    return true;
}

static bool redoPlain(Document& doc);

bool redoOnce(Document& doc) {
    doc.syncBvh();
    if (doc.redoSwitchValid()) { // the delete's history is in the neighbour: go back to it, then redo
        const int back = doc.partIndex(doc.redoSwitch.backId);
        doc.redoSwitch = {};
        doc.selectPart(back);
        const bool ok = redoPlain(doc);
        if (ok && !doc.redoSwitchBelow.empty()) { // the next one waiting, when its Part is the active one now
            doc.redoSwitch = doc.redoSwitchBelow.back();
            doc.redoSwitchBelow.pop_back(); // (its marks stand as taken: new work since then keeps it dropped)
        }
        return ok;
    }
    return redoPlain(doc);
}

static bool redoPlain(Document& doc) {
    if (doc.awayRedoValid()) { // the made Part comes back first: it is the newest step undo took
        const std::shared_ptr<PartStep> step = std::move(doc.awayRedo.step);
        doc.awayRedo = {};
        if (!doc.applyPartStep(*step)) return false;
        doc.selectPart(doc.partIndex(step->id)); // (as it was when made); the step moves back into its own history
        doc.undo.redo(doc.mesh, doc.bvh);
        if (!doc.awayRedoBelow.empty()) { // the next one waiting, when this Part's history is where that one left it
            doc.awayRedo = std::move(doc.awayRedoBelow.back());
            doc.awayRedoBelow.pop_back();
        }
        doc.modified = true;
        return true;
    }
    if (!doc.undo.redo(doc.mesh, doc.bvh)) return false;
    UndoRecord* r = doc.undo.lastUndo();
    const uint64_t group = r ? r->group : 0;
    if (r && r->part) doc.applyPartStep(*r->part);
    if (r && r->polySel && !r->part) polySelectionRestore(doc, r->polySel->after);
    if (group) undoGroupOnOtherParts(doc, group, false);
    doc.modified = true;
    return true;
}

// A step that belongs to a batch is taken with the rest of it, newest (undo) or oldest (redo) first across every Part.
bool undoStepOrBatch(Document& doc) {
    const bool posing = figurePoseActive(doc);
    bool done = true;
    {
        const uint64_t batch = doc.undo.canUndo() ? doc.undo.undoStep(0)->batch : 0;
        KeepActive keep(doc);
        if (!batch) {
            done = undoOnce(doc);
            keep.id = doc.activePartInfo().id; // (a deleted active Part that came back is the active one: undoOnce chose it)
        } else followBatch(doc, batch, true);
    }
    if (!posing && figurePoseActive(doc)) figurePoseResumed(doc); // (the pose's end undone: back on the Pose Mesh)
    return done;
}

bool redoStepOrBatch(Document& doc) {
    if (const int host = figurePoseRedoHost(doc); host >= 0) { // a resumed pose, unchanged: redo ends it again
        doc.selectPart(host);
        return redoOnce(doc);
    }
    if (doc.awayRedoValid()) { // (the made Part is active again, as KeepActive would undo)
        if (!redoOnce(doc)) return false;
        const uint64_t batch = doc.undo.canUndo() ? doc.undo.undoStep(0)->batch : 0; // (the step just redone)
        for (int guard = 0; batch && guard < 256; ++guard) {
            {
                KeepActive keep(doc);
                followBatch(doc, batch, false); // (the rest of its batch: the Part's later steps, the other Parts it made)
            }
            // Another made Part of this batch still away: it comes back next (its step is in that Part's own history).
            const auto& away = doc.awayRedo;
            if (!doc.awayRedoValid() || !away.step->stashed->data->undo.canRedo() ||
                away.step->stashed->data->undo.redoStep(0)->batch != batch)
                break;
            if (!redoOnce(doc)) break;
        }
        return true;
    }
    const uint64_t batch = doc.undo.canRedo() ? doc.undo.redoStep(0)->batch : 0;
    KeepActive keep(doc);
    if (!batch) return redoOnce(doc);
    followBatch(doc, batch, false);
    return true;
}

uint64_t sceneHash(const Document& doc, HashScope scope) {
    const bool all = scope == HashScope::Everything;
    Hasher h;
    h.word(uint64_t(doc.partCount()));
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& p = doc.parts[size_t(i)];
        h.word(p.id);
        h.str(p.name);
        h.word(uint64_t(p.visible) | uint64_t(p.boolean) << 8 | uint64_t(p.shading) << 16 | uint64_t(p.folder) << 24);
        h.bytes(&p.transform, sizeof p.transform);
        if (p.array.rule != ArrayRule::None) { // (core/PartArray.h: only when there is one, so other scenes hash as before)
            const ArraySpec& a = p.array;
            h.word(uint64_t(a.rule) | uint64_t(uint32_t(a.count)) << 8 | uint64_t(a.axis) << 40);
            h.pod(a.center), h.pod(a.span), h.pod(a.radius), h.pod(a.offset), h.pod(a.grid), h.pod(a.spacing);
            h.pod(a.turns), h.pod(a.rise);
        }
        if (p.glass.active()) { // (nothing added for a scene without glass: its hash stays as it was)
            const float g[6] = {p.glass.transmission, p.glass.ior, p.glass.tint.x, p.glass.tint.y, p.glass.tint.z, p.glass.depth};
            h.bytes(g, sizeof g);
        }
        const Mesh& m = doc.partMesh(i);
        h.vec(m.positions);
        h.vec(m.triangles);
        h.attribute(m.mask, 0.0f);
        h.attribute(m.colors, glm::vec3(1.0f));
        h.attribute(m.facegroups, uint32_t(0));
        h.attribute(m.hidden, uint8_t(0));
        h.attribute(m.uvs, glm::vec2(0.0f));
        h.attribute(m.creases, 0.0f);
        h.vec(m.base);
        h.vec(m.paintBase);
        if (all) {
            h.vec(m.uvFlags);
            h.vec(m.quadPartners);
            h.word(uint64_t(uint32_t(m.activePaintLayer)));
            h.word(m.paintLayers.size());
            for (const PaintLayer& l : m.paintLayers) {
                h.str(l.name);
                h.vec(l.color);
                h.vec(l.alpha);
                h.word(uint64_t(l.blend) | uint64_t(l.visible) << 8 | uint64_t(l.locked) << 16);
                h.pod(l.opacity);
            }
            hashSelectionSets(h, m.selectionSets.get());
        }
        for (const SculptLayer& l : m.layers) {
            h.str(l.name);
            h.bytes(&l.weight, sizeof l.weight);
            h.vec(l.delta);
        }
    }
    if (all) {
        h.word(doc.partFolders.size());
        for (const PartFolder& f : doc.partFolders) {
            h.word(uint64_t(f.id) | uint64_t(f.collapsed) << 32);
            h.str(f.name);
        }
        h.word(doc.references.size());
        for (const ReferenceImage& r : doc.references) {
            h.str(r.name);
            h.str(r.path);
            h.word(uint64_t(r.mode) | uint64_t(r.plane) << 8 | uint64_t(r.flipX) << 16 | uint64_t(r.flipY) << 17 |
                   uint64_t(r.locked) << 18 | uint64_t(r.visible) << 19 | uint64_t(r.inRenders) << 20 | uint64_t(r.embed) << 21);
            h.pod(r.center);
            h.pod(r.origin);
            h.pod(r.height);
            h.pod(r.sceneHeight);
            h.pod(r.stretch);
            h.pod(r.opacity);
            if (r.image) {
                h.word(uint64_t(uint32_t(r.image->width)) | uint64_t(uint32_t(r.image->height)) << 32);
                h.vec(r.image->rgba);
            } else {
                h.word(0);
            }
        }
    }
    // Splats are not in the undo history at all: any change to them is a change outside it.
    h.word(doc.splats.size());
    if (!all) return h.h;
    const SplatCloud& sp = doc.splats;
    h.word(doc.splatsVersion);
    h.word(uint64_t(uint32_t(sp.shDegree)));
    h.vec(sp.positions);
    h.vec(sp.rotations);
    h.vec(sp.scales);
    h.vec(sp.opacities);
    h.vec(sp.sh);
    h.pod(sp.transform);
    h.str(sp.name);
    return h.h;
}

HistoryMark markHistory(const Document& doc, HashScope scope) {
    HistoryMark m;
    m.epoch = doc.historyEpoch;
    m.everything = scope == HashScope::Everything;
    m.hash = sceneHash(doc, scope);
    m.tops = topsOf(doc);
    if (m.everything) m.parts = std::make_shared<const PartListState>(doc);
    return m;
}

HistoryWalk walkToMark(Document& doc, const HistoryMark& mark, uint64_t groupId) {
    HistoryWalk w;
    if (mark.epoch != doc.historyEpoch) {
        w.problem = "the history was cleared since (a new scene, an open or a step that can't be undone)";
        return w;
    }
    KeepActive keep(doc);
    for (int guard = 0; guard < (1 << 20); ++guard) {
        int undoPart = -1, redoPart = -1;
        uint64_t undoSeq = 0, redoSeq = 0;
        for (int i : historyParts(doc)) {
            const UndoStack& s = doc.partUndo(i);
            const uint64_t target = targetOf(mark, doc.meshKey(i));
            if (s.canUndo() && s.undoStep(0)->seq > target && s.undoStep(0)->seq > undoSeq)
                undoPart = i, undoSeq = s.undoStep(0)->seq;
            if (s.canRedo() && s.redoStep(0)->seq <= target && (redoPart < 0 || s.redoStep(0)->seq < redoSeq))
                redoPart = i, redoSeq = s.redoStep(0)->seq;
        }
        const bool isUndo = undoPart >= 0;
        const int part = isUndo ? undoPart : redoPart;
        if (part < 0) break;
        if (!doc.checkedOut(part)) doc.selectPart(part);
        if (!(isUndo ? undoOnce(doc) : redoOnce(doc))) {
            w.problem = "a step could not be applied";
            return w;
        }
        isUndo ? ++w.undone : ++w.redone;
        if (groupId) {
            UndoRecord* r = isUndo ? doc.undo.lastRedo() : doc.undo.lastUndo();
            if (r) r->batch = groupId;
        }
    }
    if (topsOf(doc) != mark.tops) {
        const auto now = topsOf(doc);
        for (const auto& [key, top] : mark.tops)
            if (!now.contains(key)) w.problem = "a Part that was there is gone (removed by a command that can't be undone)";
        for (const auto& [key, top] : now)
            if (w.problem.empty() && !mark.tops.contains(key))
                w.problem = "a Part added since can't be taken away (made by a command that can't be undone)";
        if (w.problem.empty()) w.problem = "some steps were dropped by the undo memory budget";
        return w;
    }
    w.exact = true;
    return w;
}

std::string markUnreachable(const Document& doc, const HistoryMark& mark) {
    if (mark.epoch != doc.historyEpoch) return "the history was cleared since (a new scene, an open or a step that can't be undone)";
    for (int i : historyParts(doc)) {
        const uint64_t target = targetOf(mark, doc.meshKey(i));
        if (!doc.partUndo(i).reaches(target))
            return "its steps were replaced by newer edits or dropped by the undo memory budget";
    }
    return {};
}

HistoryRestore restoreToMark(Document& doc, const HistoryMark& mark, uint64_t groupId) {
    HistoryRestore out;
    if (std::string why = markUnreachable(doc, mark); !why.empty()) {
        out.problem = std::move(why);
        out.untouched = true;
        return out;
    }
    const HashScope scope = mark.everything ? HashScope::Everything : HashScope::Mesh;
    const HistoryMark before = markHistory(doc, scope);
    std::map<uint64_t, uint64_t> batchOf; // step seq -> batch id, as the walk restamps the steps it moves
    for (int i : historyParts(doc)) doc.partUndo(i).forEachStep([&](UndoRecord& r) { batchOf[r.seq] = r.batch; });

    static_cast<HistoryWalk&>(out) = walkToMark(doc, mark, groupId);
    if (out.exact && mark.parts) out.list = mark.parts->restore(doc); // (shading, folders, order: changed without an undo step)
    out.exact = out.exact && sceneHash(doc, scope) == mark.hash;
    if (out.exact) {
        if (out.list) doc.modified = true; // (as an undo: the file on disk may hold what was just taken back)
        return out;
    }
    out.list = false;

    out.offHistory = out.problem.empty();
    // Not there (steps the budget dropped, a Part a command that can't be undone made or removed, a scene changed outside
    // the history): go back to where we started, and stamp the steps with their own batch ids again.
    std::string problem = out.problem.empty() ? "the scene differs from the checkpoint (something in it was changed outside "
                                                "the undo history)"
                                              : out.problem;
    const HistoryWalk back = walkToMark(doc, before);
    if (before.parts) before.parts->restore(doc);
    for (int i : historyParts(doc))
        doc.partUndo(i).forEachStep([&](UndoRecord& r) {
            if (const auto it = batchOf.find(r.seq); it != batchOf.end()) r.batch = it->second;
        });
    out.untouched = back.exact && sceneHash(doc, scope) == before.hash;
    if (!out.untouched) problem += "; going back to where it was did not work out exactly (" + back.problem + ")";
    out.problem = std::move(problem);
    out.exact = false;
    out.undone = out.redone = 0;
    return out;
}

HistoryDistance distanceToMark(const Document& doc, const HistoryMark& mark) {
    HistoryDistance d;
    if (mark.epoch != doc.historyEpoch) return {-1, -1, false};
    for (int i : historyParts(doc)) {
        const UndoStack& s = doc.partUndo(i);
        const uint64_t target = targetOf(mark, doc.meshKey(i));
        for (size_t k = 0; k < s.undoCount(); ++k)
            if (s.undoStep(k)->seq > target) ++d.back;
        for (size_t k = 0; k < s.redoCount(); ++k)
            if (s.redoStep(k)->seq <= target) ++d.ahead;
    }
    return d;
}

} // namespace sf
