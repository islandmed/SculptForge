// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Selection Sets (Tool > Selection Sets): any number of named snapshots of a Part's mask, face groups, vertex
// paint, visibility (hidden faces), UVs and shape (the morph target), each holding the channels it was stored
// with. A set is stored at the subdivision level the Part is at and restores at any level of the same stack: its
// values travel through the levels as the stack passes attributes on (core/Multires.h, subdivMapVertices ...),
// and the shape travels as an offset from the level's own shape, so the detail of the levels in between stays.
//
// Sets are compact: masks, vertex paint and visibility keep only runs of the elements that differ from the
// default (unmasked, white, shown), face groups are run-length coded, UVs and shapes are kept as they are. A set is
// immutable once made and shared (std::shared_ptr) by every copy of the mesh, so undo steps cost a pointer.
//
// Beyond sets combine (union, intersect, subtract) into new sets or onto the current mask and visibility,
// a quick set takes the visible faces, the Morph brush and Morph to Set pull the surface toward any set's shape
// (at any level), and every operation is a command, so Python (`sculptforge`), sculptforge-cli, MCP and the AI
// assistant push and pull sets too. Sets travel with projects (.sfproj), as their own `.sfsets` files, and in
// USD exports (GeomSubsets for visibility and face groups, primvars for the rest; read back on import).
#pragma once

#include "core/Mesh.h"

#include <glm/glm.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
struct Document;
class Json;

// What a set holds (bits).
enum SetChannel : uint32_t {
    kSetMask = 1,
    kSetFaceGroups = 2,
    kSetPaint = 4,       // vertex paint (Mesh::colors)
    kSetVisibility = 8,  // hidden faces
    kSetUvs = 16,
    kSetMorph = 32,      // the shape (vertex positions): the Morph brush's target
    kSetAllChannels = 63,
};
// "mask,face groups,paint,visibility,uvs,morph" (any order, also "all", "groups", "colors", "hidden", "shape").
bool parseSetChannels(const std::string& text, uint32_t& out, std::string& error);
std::string setChannelNames(uint32_t channels); // "mask, visibility"

// How a set's mask and visibility meet the current ones (restore) or another set's (combine). Visibility combines
// the shown faces: Union shows what either shows, Intersect what both show, Subtract what the first shows and the
// second doesn't.
enum class SetOp { Replace, Union, Intersect, Subtract };
bool parseSetOp(const std::string& text, SetOp& out);
const char* setOpName(SetOp op);

// Elements [start, start + length).
struct SetRun {
    uint32_t start = 0, length = 0;
};

struct SelectionSet {
    std::string name;
    uint32_t channels = 0;
    int level = 0;                              // the subdivision level it was stored at (0 without levels)
    uint32_t vertexCount = 0, triangleCount = 0; // of that level
    // Mask: runs of masked vertices and their values in run order (no values: every one is exactly 1).
    std::vector<SetRun> maskRuns;
    std::vector<float> maskValues;
    // Face groups: runs of triangles with one id (start = the id, length = how many).
    std::vector<SetRun> groupRuns;
    // Vertex paint: runs of vertices that aren't white, and their colours (linear RGB).
    std::vector<SetRun> paintRuns;
    std::vector<glm::vec3> paintValues;
    // Visibility: runs of hidden triangles.
    std::vector<SetRun> hiddenRuns;
    std::vector<glm::vec2> uvs;       // per triangle corner
    std::vector<glm::vec3> positions; // the shape

    bool has(uint32_t c) const { return (channels & c) != 0; }
    size_t bytes() const;
};

struct SelectionSetList {
    // The content hash undo's scene hash (core/UndoBatch.cpp) keeps here: a list is never changed once shared, so it is worked
    // out once. A copy (or a move) starts without it, so a list edited after being copied never carries a stale one.
    struct HashCache {
        mutable std::atomic<uint64_t> value{0}; // 0 = not worked out yet (relaxed: two threads working it out store the same number)
        HashCache() = default;
        HashCache(const HashCache&) {}
        HashCache(HashCache&&) noexcept {}
        HashCache& operator=(const HashCache&) { value.store(0, std::memory_order_relaxed); return *this; }
        HashCache& operator=(HashCache&&) noexcept { value.store(0, std::memory_order_relaxed); return *this; }
    } hashCache;
    std::vector<std::shared_ptr<const SelectionSet>> sets; // in the order they were made
    std::string morphTarget;                               // the set the Morph brush pulls toward ("" = none)
    int find(const std::string& name) const;               // index, or -1
    size_t bytes() const;
};

// A set's channels as plain arrays (only the channels in `channels`; the others stay empty).
struct SelectionSetData {
    uint32_t channels = 0;
    std::vector<float> mask;
    std::vector<uint32_t> facegroups;
    std::vector<glm::vec3> colors;
    std::vector<uint8_t> hidden;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec3> positions;
};

// The mesh's own channels (UVs only when it has them).
SelectionSet captureSelectionSet(const Mesh& mesh, std::string name, uint32_t channels);
// A set from arrays laid out for `vertexCount` / `triangleCount` (checked; error names the first that doesn't fit).
bool makeSelectionSet(std::string name, const SelectionSetData& data, uint32_t vertexCount, uint32_t triangleCount,
                      int level, SelectionSet& out, std::string& error);
// The set's arrays at the level it was stored at.
void decodeSelectionSet(const SelectionSet& s, uint32_t channels, SelectionSetData& out);
// The set's arrays at the mesh's current level (any level of its stack whose counts the set fits; see the file
// comment). False with `error` when it was stored on a different mesh.
bool selectionSetAt(const Mesh& mesh, const SelectionSet& s, uint32_t channels, SelectionSetData& out, std::string& error);
// True when selectionSetAt can place the set on this mesh.
bool selectionSetFits(const Mesh& mesh, const SelectionSet& s);
// Drops the sets that fit no level of the mesh (its topology changed: Decimate, a remesh, Dynamic strokes, removed
// levels ...), and the Morph target with them when its set goes; sets that still fit stay (a level change maps them).
// Returns how many went. A set is data sized for one topology: it is never kept for another.
size_t dropStaleSelectionSets(Mesh& mesh);
// "2 selection sets cleared: the mesh changed" (+ " (undo restores them)" when `undoable`).
std::string staleSelectionSetsNote(size_t count, bool undoable);

void combineMask(std::vector<float>& current, const std::vector<float>& other, SetOp op);
void combineHidden(std::vector<uint8_t>& current, const std::vector<uint8_t>& other, SetOp op);

// Binary form of one set (projects and .sfsets files): versioned, little-endian, with tagged sections that newer
// readers may add to (unknown ones are skipped). Unpacking checks every count and run against the set's counts.
std::vector<uint8_t> packSelectionSet(const SelectionSet& s);
bool unpackSelectionSet(const uint8_t* data, size_t size, SelectionSet& out, std::string& error);
// Name, channels, level and counts, for manifests (readers rely on the packed data, not on this).
Json selectionSetSummary(const SelectionSet& s);

// .sfsets: a stored ZIP with manifest.json and one packed set per entry, for pipelines and other files.
bool saveSelectionSets(const std::string& path, const SelectionSetList& list, std::string& error);
bool loadSelectionSets(const std::string& path, SelectionSetList& out, std::string& error);

// --- Undoable operations on the active Part (one undo step each; `message` for the status line) ---
bool storeSelectionSet(Document& doc, const std::string& name, uint32_t channels, std::string& message);
// Adds (or replaces, by name) a ready-made set.
bool addSelectionSet(Document& doc, SelectionSet set, const std::string& label, std::string& message);
// Restores the set's channels in `channels` (0 = all it holds but the shape). The shape is restored only when asked
// for (kSetMorph), within the mask. `op` applies to the mask and visibility.
bool restoreSelectionSet(Document& doc, const std::string& name, uint32_t channels, SetOp op, std::string& message);
bool renameSelectionSet(Document& doc, const std::string& name, const std::string& to, std::string& message);
bool deleteSelectionSet(Document& doc, const std::string& name, std::string& message);
bool combineSelectionSets(Document& doc, const std::string& a, const std::string& b, SetOp op, const std::string& into,
                          std::string& message);
// Stored-mask management: reorder, merge (union = per-vertex max of the masks, shown faces united), flatten (soft mask
// edges become hard 0/1 in place) and wipe (delete the named sets, or all, or only the mask-only ones). `names` are
// set names joined with '|'. One undo step each.
bool moveSelectionSet(Document& doc, const std::string& name, int position, std::string& message); // position: 1 = first
// `channels` limits the merge to the mask and/or visibility (0 = both, where every source holds them).
bool mergeSelectionSets(Document& doc, const std::vector<std::string>& names, const std::string& into, uint32_t channels,
                        std::string& message);
bool flattenSelectionSets(Document& doc, const std::vector<std::string>& names, std::string& message);
bool wipeSelectionSets(Document& doc, const std::vector<std::string>& names, bool maskOnly, std::string& message);
std::vector<std::string> splitSetNames(const std::string& text); // "A|B|C"
// Moves the surface `amount` (0..1, negative pushes away) of the way to the set's shape, scaled by 1 - mask.
bool morphToSelectionSet(Document& doc, const std::string& name, float amount, std::string& message);
bool setMorphTarget(Document& doc, const std::string& name, std::string& message);

// --- Tool > Morph: one stored shape per Part (the set "Morph Target", also the Morph brush's target) ---
// The sliders scale the move per axis of the Part (Width = X, Height = Y, Distance = Z), 0..1 each.
inline constexpr const char* kMorphTargetName = "Morph Target";
struct MorphAxes {
    float width = 1.0f, height = 1.0f, distance = 1.0f;
};
// Stores the Part's shape as the morph target (replaces the old one); one undo step.
bool storeMorphTarget(Document& doc, std::string& message);
// Deletes the Part's morph target (the shape the Morph brush pulls toward, whichever set it is); one undo step.
bool deleteMorphTarget(Document& doc, std::string& message);
// Swaps the surface with the morph target: the surface becomes the stored shape and the target (the set "Morph Target")
// becomes the shape it was. Positions only, the whole Part (mask and hidden faces hold nothing back, so a second Switch
// returns exactly); one undo step. Needs the same topology.
bool switchMorphTarget(Document& doc, std::string& message);
// "" when Switch can run, else why not in one plain line (no target, the mesh changed since it was stored...).
std::string morphSwitchBlocker(const Document& doc);
// Moves the surface `amount` (0..1) of the way from where it is to the morph target, scaled by 1 - mask, hidden
// faces and the axes; one undo step. amount 0 changes nothing, 1 puts every unmasked vertex on the stored shape.
bool applyMorph(Document& doc, float amount, const MorphAxes& axes, std::string& message);
// Moves each vertex onto the nearest point of the stored shape's surface within `distance` (fraction of its bounding
// box diagonal; see core/Projection.h), so detail sculpted since follows the target; one undo step.
bool projectMorph(Document& doc, float distance, std::string& message);

// The Morph slider: blends from the shape at begin() to the morph target, live. set(t) puts the surface at t (0 = as it
// was at begin(), 1 = the stored shape) and may be called any number of times; commit() then makes it one undo step
// (nothing when t is 0), cancel() puts the surface back.
class MorphBlend {
public:
    bool begin(Document& doc, const MorphAxes& axes, std::string& error);
    void set(Document& doc, float t);
    bool commit(Document& doc, std::string& message);
    void cancel(Document& doc);
    bool active() const { return active_; }

private:
    bool active_ = false;
    int layer_ = -1;
    float weight_ = 1.0f, t_ = 0.0f;
    std::vector<uint32_t> verts_;
    std::vector<glm::vec3> base_, delta_; // the layer's value before, and the full move (already scaled by influence and axes)
};

// selection_set_store, _restore, _rename, _delete, _move, _merge, _flatten, _wipe, _list, _combine, _from_visible, _morph_target, _morph,
// selection_sets_export, selection_sets_import; morph_store, morph_delete, morph_switch, morph_apply, morph_project.
void registerSelectionSetCommands(CommandRegistry& registry);

} // namespace sf
