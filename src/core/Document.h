// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/AiProvenance.h"
#include "core/BVH.h"
#include "core/BrushAlpha.h"
#include "core/BrushRecipe.h"
#include "core/EdgeSelect.h"
#include "core/GnmHeadParams.h"
#include "core/Json.h"
#include "core/LitSphere.h"
#include "core/Mesh.h"
#include "core/PartArray.h"
#include "core/PartGlass.h"
#include "core/PolyMode.h"
#include "core/PrimitiveKit.h"
#include "core/QRemeshGuides.h"
#include "core/Reference.h"
#include "core/RepeatLink.h"
#include "core/Sculpt.h"
#include "core/Splats.h"
#include "core/Stencil.h"
#include "core/TextureChannels.h"
#include "core/Undo.h"
#include "core/Uv.h"
#include "core/Vdm.h"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

namespace sf {

// How a Part is shaded in the view: as the scene says (the Material palette's Flat shading), or always smooth
// or always flat (faceted: every polygon's own face normal). Display only; saved in projects.
enum class Shading : uint8_t { Default, Smooth, Flat };
const char* shadingName(Shading s);           // "default", "smooth", "flat"
bool parseShading(const std::string& name, Shading& out);

// How a Part takes part in the scene's Boolean (core/MeshBoolean.h, the Parts list's Boolean column): not at all, or
// added to, subtracted from or intersected with the Parts above it, in list order (the first one taking part is the
// base). The view shows the result live; Make Boolean Mesh turns it into a Part of its own.
enum class PartBoolean : uint8_t { None, Add, Subtract, Intersect };
const char* partBooleanName(PartBoolean b); // "none", "add", "subtract", "intersect"
bool parsePartBoolean(const std::string& name, PartBoolean& out);

// What a Part is made of: its mesh, attributes, layers and undo history. Shared (reference counted) by the Parts
// of one link group (Linked Duplicate, #94): sculpting, painting or masking any of them edits this one mesh, and
// they share its history. `key` names it for the renderer (one GPU mesh per PartData): the id of the Part it
// was made for.
struct PartData {
    Mesh mesh;
    BVH bvh;
    UndoStack undo;
    int activeLayer = -1;
    std::string bridgeName;
    bool bvhDirty = false;
    uint64_t cleanRevision = 0;
    std::vector<QRemeshGuide> qremeshGuides; // QRemesh Guides (core/QRemeshGuides.h)
    PrimitiveState primitive; // the settings of a Part from Append, while its mesh is still the generated one (core/PrimitiveKit.h)
    uint32_t key = 0;
};

// The material set a Part wears (core/MaterialSet.h): the set's id and the Part's own projection values (copied from
// the set when applied, edited per Part). Shown by triplanar projection in the PBR view; empty id = none. Saved in projects
// as an optional key (older versions ignore it).
struct PartMaterialSet {
    std::string id;
    float tileScale = 1.0f;      // scene units one tile of the images spans
    float rotation = 0.0f;       // degrees
    float blendSharpness = 4.0f; // triplanar blend (1 soft .. 16 hard)
    bool empty() const { return id.empty(); }
    bool operator==(const PartMaterialSet&) const = default;
};

// One object in the scene, like a classic Part: a body, the eyes, the
// teeth, a sword. Each keeps its own mesh, attributes, layers and undo
// history (its PartData, shared with its linked copies). The active Part is "checked out" into Document::mesh /
// bvh / undo, so every tool and command keeps working on the active one; its PartData holds only the key until
// a Part with other data is selected.
// A Boolean blend radius that came from outside (a project file, a command, the UI): finite, 0 or more, at most
// kMaxBooleanBlend (far beyond any scene: the Boolean itself also caps a blend at the operands' bounding diagonal, so no
// value asks for more work than the meshes hold). NaN and negatives are 0 (sharp).
inline constexpr double kMaxBooleanBlend = 1.0e6;
inline float cleanBooleanBlend(double v) { return v > 0.0 ? float(std::min(v, kMaxBooleanBlend)) : 0.0f; }

struct Part {
    uint32_t id = 0; // stable for the session (renderer slots, UI selection)
    std::string name;
    bool visible = true;
    // While Solo is on: whether this Part was shown when Solo began (Solo's exit puts it back exactly). -1 = not
    // remembered (a Part made during Solo, or Solo is off).
    int8_t shownBeforeSolo = -1;
    Shading shading = Shading::Default; // per-Part override of the scene's shading
    // Its own Lit Sphere material (part_material, the material picker's This Part): kLitSphereScene = the scene's
    // material (the default), -1 = Studio, else a Lit Sphere index (core/LitSphere.h). Saved in projects.
    int litsphere = kLitSphereScene;
    PartGlass glass; // glass, water or diamond (core/PartGlass.h); transmission 0 = an ordinary Part
    PartBoolean boolean = PartBoolean::None; // its part in the scene's Boolean
    // The Boolean's blend where this Part meets what the Parts above it made (core/BooleanBlend.h): the radius of
    // the soft fillet in scene units, 0 = sharp. Saved in projects.
    float booleanBlend = 0.0f;
    uint32_t folder = 0;                // the PartFolder it's in (its id), 0 = none
    // Where the mesh is in the scene: world = transform * mesh position. Identity unless the Part is a linked copy
    // moved on its own (or was one: Make Unique keeps it). A similarity (rotation, translation, uniform scale).
    glm::mat4 transform{1.0f};
    // The material set it wears (core/MaterialSet.h). Out of line, as mirrorData: most Parts wear none, and a Part stays small.
    std::unique_ptr<PartMaterialSet> worn;
    const PartMaterialSet& materialSet() const { static const PartMaterialSet none; return worn ? *worn : none; }
    PartMaterialSet& editMaterialSet() { if (!worn) worn = std::make_unique<PartMaterialSet>(); return *worn; }
    void setMaterialSet(const PartMaterialSet& s) {
        // (never freed once made: a panel may hold materialSet() across the command that takes the set off)
        if (worn || !(s == PartMaterialSet())) editMaterialSet() = s;
    }
    // Mirror copy (Document::mirrorCopy): this linked copy stands as the mirror image of Part `mirrorOf` (its id; 0 = not a
    // mirror copy) across a world plane: transform = mirror * (that Part's transform), kept in step both ways (moving either
    // moves the other mirrored; Document::syncMirrors). The reflection has determinant -1: the only Parts whose transform is
    // not a similarity. Kept out of line (hundreds of linked copies cost about one mesh: a Part stays small).
    uint32_t mirrorOf = 0;
    struct MirrorData {
        glm::mat4 plane{1.0f};                                    // the reflection (world)
        glm::mat4 sourceSeen{1.0f}, selfSeen{1.0f};              // both transforms as the last sync left them (who moved leads)
        // False = "Move apart": the copy and its Part are moved and turned each on their own (the link no longer carries a move across),
        // while the shared mesh stays mirrored and Local symmetry still works about the mesh's own pivot and axes. Re-mirror
        // (Document::setMirrorFollow) snaps the copy back to the mirrored place and sets it again. Saved (optional key).
        bool follow = true;
    };
    std::unique_ptr<MirrorData> mirrorData; // set while mirrorOf is
    const glm::mat4& mirrorPlane() const { static const glm::mat4 none(1.0f); return mirrorData ? mirrorData->plane : none; }
    // Array (core/PartArray.h): copies of this Part placed by a rule, drawn from its mesh until Apply. Not shared by
    // its linked copies; saved in projects (optional key).
    ArraySpec array;
    RepeatLink repeat; // while `repeat.curve` is not 0: made by Repeat along curve and laid again as its curve changes (core/Tube.h)
    AiProvenance ai; // set when Generate 3D (or image_to_3d / text_to_3d) made it; empty otherwise (core/AiProvenance.h)
    std::shared_ptr<PartData> data = std::make_shared<PartData>();
    Part() = default;
    Part(Part&&) = default;
    Part& operator=(Part&&) = default;
    Part(const Part&) = delete; // (a copy would share the data: a link; Document::linkedDuplicate makes those)
    Part& operator=(const Part&) = delete;
    bool moved() const { return transform != glm::mat4(1.0f); }
    // Drawn as a mirror image (a mirror copy, or Make Unique'd from one): its transform reflects, so its winding turns.
    bool reflected() const { return glm::determinant(glm::mat3(transform)) < 0.0f; }
};

// A folder in the Parts list (#96): a name the list groups its Parts under, so they hide, show and move
// together. Display and organisation only; saved in projects (optional keys, older versions ignore them).
struct PartFolder {
    uint32_t id = 0; // stable for the session; Part::folder points here
    std::string name;
    bool collapsed = false; // the list shows only its header
};

// An undo step that added Part `id` at list position `at` (UndoRecord::part): `stashed` holds the Part
// while it's undone. With `isTransform` it instead moved Part `id` (a linked copy): `transform` holds the
// other transform (undo and redo swap it with the Part's). With `isMaterialSet` it changed the
// material set Part `id` wears: `materialSet` holds the other one (swapped the same way).
struct FigurePoseState; // core/FigurePose.h

struct PartStep {
    uint32_t id = 0;
    int at = 0;
    std::unique_ptr<Part> stashed;
    bool isTransform = false;
    glm::mat4 transform{1.0f};
    bool isMaterialSet = false;
    PartMaterialSet materialSet;
    // With `isArray` it instead changed Part `id`'s array: `array` holds the other one (swapped like `transform`).
    bool isArray = false;
    ArraySpec array;
    // With `isGlass` it instead changed Part `id`'s glass (Document::setPartGlass): `glass` holds the other look.
    bool isGlass = false;
    PartGlass glass;
    // With `isOrder` it instead reordered the list (Document::movePartTo): `order` holds the other order, (Part id,
    // folder id) top to bottom, swapped like `transform`.
    bool isOrder = false;
    std::vector<std::pair<uint32_t, uint32_t>> order;
    // With `isVisibility` it instead showed or hid several Parts (part_visibility_set, the eye column's drag): `vis` holds
    // each one's other state (Part id, visible, shownBeforeSolo), swapped like `transform`.
    bool isVisibility = false;
    std::vector<std::tuple<uint32_t, bool, int8_t>> vis;
    // With `isLitsphere` it instead changed the Lit Sphere material of one or more Parts (part_material): `lit` holds each
    // one's other value (Part id, Part::litsphere), swapped like `transform`.
    bool isLitsphere = false;
    std::vector<std::pair<uint32_t, int>> lit;
    // Parts the step hid when it added Part `id` (Make Boolean Mesh hides its sources): undo shows them again, redo
    // hides them. `returnTo`: when Part `id` is the active one (and no linked copy can take over), undo makes this
    // Part active before taking it away.
    std::vector<uint32_t> hid;
    uint32_t returnTo = 0;
    // Duplicate Part of several Parts or a folder (part_duplicate): Part `id` is the last copy, the active one; the other
    // copies are in `copies` (their ids; while undone, `moreStashed` holds them with their list positions) and
    // `folderId` is the new folder (0 = none; `folder` and `folderAt` hold it while undone). One step takes them all.
    std::vector<uint32_t> copies;
    std::vector<std::pair<int, Part>> moreStashed;
    uint32_t folderId = 0;
    PartFolder folder;
    int folderAt = 0;
    // Figure Pose's end (Apply or Cancel, core/FigurePose.h): Part `id` is the Pose Mesh and `pose` the pose; undo puts
    // both back (the pose resumes), redo takes them out again (swapped with Document::figurePose).
    bool isPose = false;
    std::shared_ptr<FigurePoseState> pose;
    // With `isName` it instead renamed Part `id` (Document::renamePart): `name` holds the other name (swapped like `transform`).
    bool isName = false;
    std::string name;
    // Set when the step deleted Part `id` while it was the active one (Document::removePartUndoable): undo makes it the active
    // Part again (undoOnce), and Redo goes back to the Part that was active then.
    bool wasActive = false;
    // With `isFollow` it instead changed the Mirror Copy `id`'s follow flag (Document::setMirrorFollow): `follow` holds the other
    // flag and `transform` the copy's other transform (Re-mirror snaps it), both swapped like `transform` above.
    bool isFollow = false;
    bool follow = true;
};

// Extract's preview (core/ExtractMirror.h): Part `id`, made from the mask of Part `source` as it was at
// that Part's undo revision `revision`, shown until Accept turns it into an undoable step. id 0 = none.
struct ExtractPreview {
    uint32_t id = 0, source = 0;
    uint64_t revision = 0;
};


// Everything that makes up the open scene: the mesh, its acceleration
// structure and edit history. UI-independent so it can be driven by tests,
// scripts or an AI assistant through the command registry.
struct Document {
    std::optional<ParametricHead> parametricHead; // the Parametric Head sliders (core/GnmHead.h), saved with the project
    // The active Part's working data (see Part).
    Mesh mesh;
    BVH bvh;
    UndoStack undo;
    // Which history this is: a new number (never repeated, whatever other Documents do: a file import has a scratch one of its
    // own) whenever the history is cleared (a new scene, an open), so marks made before it know their steps are gone.
    uint64_t historyEpoch = nextUndoSeq();
    void clearHistory() {
        undo.clear();
        historyEpoch = nextUndoSeq();
    }
    std::vector<std::pair<std::string, HistoryMark>> checkpoints; // named places in the history (MCP checkpoint_save)
    Sculptor sculptor;
    std::string path; // empty until saved/loaded
    bool modified = false; // set by edits the undo stack doesn't see (e.g. layer weights)
    int activeLayer = -1; // sculpt layer strokes write into (-1 = base)
    // Recipe brush library (built-ins, studio and user library brushes, loaded .sfbrush files,
    // AI-made brushes; see core/BrushLibrary.h). Each recipe records its origin.
    std::vector<BrushRecipe> brushes = builtinBrushRecipes();
    int activeBrush = -1; // index into `brushes`, -1 = use a built-in brush type
    BrushAlpha brushAlpha; // stamp shaping every brush's falloff (empty = round); brush_set_alpha
    Stencil stencil;       // the image over the view the brushes work through (#155; stencil_load, core/Stencil.h)
    std::vector<ReferenceImage> references; // pictures in the view to sculpt against (reference_add, core/Reference.h)
    glm::vec3 paintColor{0.22f, 0.22f, 0.22f}; // current vertex paint colour (linear RGB; see set_color); a mid grey
    // Material texture painting (core/TextureChannels.h): what the Paint brush lays on the material channels
    // (paint_material; its colour is paintColor), and the channel the view shows on its own (channel_view).
    BrushMaterial paintMaterial;
    Channel channelView = Channel::BaseColor;
    // Vector displacement maps for the VDM brush (core/Vdm.h): the built-ins, then the studio and user
    // library's .sfvdm files and any loaded this session. `brushVdm` is the one the VDM brush stamps.
    std::vector<std::shared_ptr<const VectorDisplacement>> vdms = builtinVdms();
    std::shared_ptr<const VectorDisplacement> brushVdm = builtinVdms().front();
    // Adds or replaces (by name) a recipe and returns its index. Replacing with a
    // BrushSource::Session recipe keeps the existing brush's origin.
    int addBrush(BrushRecipe recipe);
    // Gaussian splats shown alongside the mesh (a capture used as reference or
    // source, or the sculpt converted for splat viewers). Not part of undo.
    SplatCloud splats;
    uint64_t splatsVersion = 0; // bump after editing `splats` so views re-upload
    void splatsChanged() { ++splatsVersion; }
    bool bvhDirty = false; // set after whole-mesh deformations (e.g. layer weights)
    // Part name of a mesh that came  (Bridge), so sending it back updates that Part.
    std::string bridgeName;
    // The unit-less file (STL, OBJ, PLY; core/Units.h) the scene was opened from: numbers per metre in it (1000
    // for millimetres) and its format ("stl", "obj", "ply"). OBJ and PLY exports write in that unit, STL exports
    // too when it was an STL (else millimetres), so a part comes out at the size and numbers it went in with.
    // 0 / empty = no such file: each format's default (OBJ, PLY metres; STL millimetres).
    double unitlessScale = 0.0;
    std::string unitlessFormat;
    // File units per metre for an export to `format` ("stl", "obj", "ply") under the rules above.
    double unitlessExportScale(const std::string& format) const;
    // QRemesh Guides of the active Part: curves QRemesh's edge loops follow (core/QRemeshGuides.h). Not part
    // of undo (Delete Last / Clear remove them); editing them sets `modified`.
    std::vector<QRemeshGuide> qremeshGuides;
    // The UV Editor's selection on the active Part (core/Uv.h); dropped when another Part is picked or the
    // triangles change (UvSelection::valid). Not part of undo.
    UvSelection uvSelection;
    // Edges selected on the active Part's base level (core/EdgeSelect.h, Geometry > Edges); dropped like uvSelection.
    EdgeSelection edgeSelection;
    // Polygon mode's points / edges / faces on the active Part (core/PolyMode.h, Tool > Polygon); dropped like the others.
    PolySelection polySelection;

    void syncBvh() {
        if (bvhDirty) bvh.build(mesh);
        bvhDirty = false;
    }
    // Asset name derived from the document path (for exports).
    std::string assetName() const;

    // App-owned state saved in projects (camera, render, brush, symmetry, ...):
    // the app fills it before saving and applies it after opening; the core
    // keeps it as loaded so CLI and scripts round-trip it unchanged.
    Json projectSettings = Json::object();
    // Files the app keeps inside the project (the custom Lit Sphere the view uses: "lit spheres/<name>.png"), by name.
    // Saved under attachments/ and loaded back as they were; names are letters, digits, space . _ - and '/'.
    std::map<std::string, std::vector<uint8_t>> projectFiles;

    // Unsaved changes: any undoable edit (in any Part), splat edit or
    // `modified` since the last markClean() (save, open, new scene).
    bool dirty() const;
    void markClean();

    // --- Parts. There is always at least one; `parts[activePart]` is the
    // active one (its data lives in mesh / bvh / undo above). Adding, removing,
    // reordering and merging Parts is not undoable; it sets
    // `modified`.
    std::vector<Part> parts; // one "Sculpt" Part to start with
    Document();
    int activePart = 0;
    int partCount() const { return int(parts.size()); }
    // The Lit Sphere Part i is shaded with: its own, or `scene` (RenderSettings::litsphere) when it follows the scene.
    int partLitSphere(int i, int scene) const {
        const int own = parts[size_t(i)].litsphere;
        return own == kLitSphereScene ? scene : own;
    }
    Part& activePartInfo() { return parts[size_t(activePart)]; }
    const Part& activePartInfo() const { return parts[size_t(activePart)]; }
    // True when Part `i`'s data is the one checked out (the active Part, or a Part linked to it).
    bool checkedOut(int i) const { return parts[size_t(i)].data == parts[size_t(activePart)].data; }
    // The mesh, BVH (built if stale) and history of Part `i`, active or not (a linked copy's are its group's).
    Mesh& partMesh(int i) { return checkedOut(i) ? mesh : parts[size_t(i)].data->mesh; }
    const Mesh& partMesh(int i) const { return checkedOut(i) ? mesh : parts[size_t(i)].data->mesh; }
    BVH& partBvh(int i);
    UndoStack& partUndo(int i) { return checkedOut(i) ? undo : parts[size_t(i)].data->undo; }
    const UndoStack& partUndo(int i) const { return checkedOut(i) ? undo : parts[size_t(i)].data->undo; }
    // The renderer's key for Part `i`'s mesh (shared by linked copies: one GPU mesh).
    uint32_t meshKey(int i) const { return parts[size_t(i)].data->key; }
    // --- Linked Duplicates (#94): Parts sharing one mesh, each with its own transform.
    // How many Parts share Part `i`'s mesh (1 = not linked).
    int linkCount(int i) const;
    // Adds a Part sharing Part `i`'s mesh and history at `at` (-1 = end), placed by `transform`; not undoable, not
    // selected. Returns its index.
    int addLink(int i, std::string name, const glm::mat4& transform, int at = -1);
    // Adds a Part sharing Part `i`'s mesh and history, after it, offset by `offset` (world units), and makes it
    // active; one undoable step in the shared history. Returns its index.
    int linkedDuplicate(int i, const glm::vec3& offset);
    // What a new copy of Part `from` shares with it, set on Part `to`: visibility, shading, glass, Boolean, AI tag.
    void copyPartLook(int to, int from);
    // Gives Part `i` its own copy of the mesh (a fresh history), breaking its link; it keeps its transform.
    // False when it isn't linked.
    // With `instead` (Apply, below) the mesh it gets is that one.
    bool makeUnique(int i, Mesh* instead = nullptr);
    // Mirror copy: a linked copy of Part `i` standing as its mirror image across the plane normal to `axis` (0 X, 1 Y, 2 Z)
    // through `plane` (world units; the origin, or the Part's centre). It follows the Part as they move and as either is sculpted;
    // one undoable step. Made active; returns its index.
    int mirrorCopy(int i, int axis, const glm::vec3& plane);
    // Apply: the mirror copy `i` becomes real geometry, its own mesh (the mirrored mesh, with the Part's transform folded in) and a
    // fresh history, no longer following. False when it isn't a mirror copy.
    bool applyMirror(int i);
    // The Part `i` mirrors, or that mirrors Part `i` (the other end of a mirror pair), -1 for none.
    int mirrorPartner(int i) const;
    // Mirror Copy `i` (or the Part it mirrors): follow = false lets the pair be moved and turned apart; follow = true is Re-mirror, the
    // copy snaps back to the mirrored place of its Part and the pair follows again. One undo step. False when `i` has no mirror
    // partner, or nothing would change.
    bool setMirrorFollow(int i, bool follow);
    // Puts mirror copies back in step with the Parts they mirror (after a move, an undo, a load) and lets go of those whose Part
    // is gone or no longer shares their mesh. Cheap: a loop over the Parts, nothing when there is no mirror copy.
    void syncMirrors();
    // Sets Part `i`'s transform as an undoable step in its history (`label`).
    void setPartTransform(int i, const glm::mat4& transform, const std::string& label);
    // Sets Part `i`'s array (core/PartArray.h) as an undoable step in its history; nothing when it's the same.
    void setPartArray(int i, ArraySpec array, const std::string& label);
    // Part `i`'s glass look as `glass`, as one undo step (in that Part's history). No step when it is unchanged.
    void setPartGlass(int i, const PartGlass& glass, const std::string& label);
    // Makes Part `i` the one tools and commands edit.
    void selectPart(int i);
    // Inserts a Part at `at` (-1 = end of the list), made active when `select`; returns its index. `built`:
    // the mesh's BVH, built already (moved from; null = built here).
    int addPart(Mesh m, std::string name, bool select = true, int at = -1, BVH* built = nullptr);
    // Replaces the active Part's mesh outside undo (its history is cleared), e.g. after a merge.
    void replaceActiveMesh(Mesh m);
    // Removes Part `i` (never the last one); the active one moves to a neighbour if needed.
    bool removePart(int i);
    // removePart as one undo step (in the history of the Part that is active afterwards): undo puts the Part back with its
    // data, its own history, its place in the list and its folder. The step holds the mesh until the history lets it go.
    bool removePartUndoable(int i, const std::string& label = "Delete Part");
    // Runs `change` (which may only show or hide Parts and set their Solo memory) and records what it changed as ONE undo step
    // in the active Part's history (isVisibility): undo and redo swap every changed Part's state. A change that leaves
    // everything as it was records nothing. Returns whether anything changed.
    bool editVisibility(const std::string& label, const std::function<void()>& change);
    // Renames Part `i` to exactly `name` (callers make it unique), as one undo step in the active Part's history.
    void renamePart(int i, const std::string& name, const std::string& label = "Rename Part");
    // Records that Part `at` was just added (addPart), as one undo step in the active Part's history: undo takes it away,
    // redo brings it back. `returnTo`: the Part that was active before, made active again by undo when the new one is.
    void recordPartAdded(int at, uint32_t returnTo, const std::string& label = "Append Part", bool solo = false);
    // Moves Part `i` one place up (-1) or down (+1) in the list.
    void movePart(int i, int direction);
    // Drag-reorder: Part `i` goes just above (or below) Part `target` and joins its folder (or none), one undo step.
    // Returns the Part's new index, -1 when nothing changed.
    int movePartTo(int i, int target, bool below);
    // Index of the Part called `name` (exact match, first one), or -1.
    int findPart(const std::string& name) const;
    // Index of the Part with this id, or -1.
    int partIndex(uint32_t id) const;
    // Solo is on: two or more Parts and only the active one is shown (the Solo button, the chip over the canvas and
    // part_select, which hands the solo to the Part picked next, read this).
    bool soloOn() const;
    // Solo's label and Exit: soloOn(), or a Part is still hidden by Solo (a route that added a second shown Part:
    // Mirror Copy, Linked Duplicate, ...). part_solo with no Part named then ends Solo.
    bool soloHides() const;
    // Solo stays on when a Part is added: every Part but the active (new) one goes out, kept in the add's own undo step
    // (`step.vis`), so one undo brings back the Part before it as it was.
    void soloFollowsNew(PartStep& step);
    // Undoes or redoes a PartStep: takes the Part out of the list into the step, or puts it back. False
    // when there was nothing to do (the Part was deleted since, or it's the active or the last one).
    bool applyPartStep(PartStep& step);
    // A Part that undo took away along with its own history (Make Boolean Mesh: the step is in the new Part's history
    // and undo makes `activeId` active): the step Redo brings back from there. Valid while that Part's history is
    // as undo left it (`revision`); undoOnce sets it, redoOnce uses it.
    // Where a history stands.
    struct StackMark { // (not the revision: that also counts the undo and redo that bring a history back here)
        uint64_t top = 0, redoTop = 0;
        size_t redos = 0;
        bool operator==(const StackMark&) const = default;
    };
    static StackMark stackMark(const UndoStack& u) {
        return {u.topSeq(), u.redoCount() ? u.redoStep(0)->seq : 0, u.redoCount()};
    }
    struct AwayRedo {
        std::shared_ptr<PartStep> step;
        uint32_t activeId = 0;
        StackMark at; // that Part's history then: its own undo and redo in between comes back to it, new work does not
    } awayRedo;
    // Older ones, when one undo walk (a batch) took several made Parts away: each is the newest again once the one above it
    // is back (redoOnce). The most recent 64 are kept; each holds its Part.
    std::vector<AwayRedo> awayRedoBelow;
    // Undo of a deleted active Part makes it the active Part again (PartStep::wasActive); the step stays in the history of the
    // Part that was active then (`backId`). While both histories stand where they stood then (`restored`, `back`: their own
    // undo and redo in between comes back to it, new work does not), Redo goes back to `backId` first. undoOnce sets it,
    // redoOnce uses it.
    struct RedoSwitch {
        uint32_t restoredId = 0, backId = 0;
        StackMark restored, back;
    } redoSwitch;
    // Older ones, when one undo walk brought back several deleted Parts: each is the newest once the one above it is redone.
    std::vector<RedoSwitch> redoSwitchBelow;
    bool redoSwitchValid() const;
    // Whether Redo has a step: the active Part's own, or the made Part undo took away (awayRedo).
    bool canRedo() const;
    const std::string& redoLabel() const;
    bool awayRedoValid() const;

    // The Figure Pose in progress (core/FigurePose.h), null when none. Not saved in projects.
    std::shared_ptr<FigurePoseState> figurePose;

    // The Extract preview waiting for Accept, if any (see ExtractPreview).
    ExtractPreview extractPreview;
    // True while the preview Part exists, its source is active and unchanged since.
    bool extractPreviewCurrent() const;
    // Removes the preview Part (if any); `staleOnly`: only when it's no longer current.
    void dropExtractPreview(bool staleOnly = false);

    // --- Part folders (#96). Not undoable either; changes set `modified`.
    std::vector<PartFolder> partFolders;
    // Adds a folder (its name made unique) and returns its id.
    uint32_t addPartFolder(const std::string& name);
    // Index of the folder with this id / name (exact match), or -1.
    int partFolderIndex(uint32_t id) const;
    int findPartFolder(const std::string& name) const;
    // Removes a folder; its Parts stay, outside any folder.
    void removePartFolder(uint32_t id);
    // Puts Part `i` into folder `id` (0 = out of any folder). Joining a folder moves the Part to just below the
    // folder's last Part, so a folder's Parts stay together in the list; returns the Part's new index.
    int setPartFolder(int i, uint32_t id);
    // A folder name not used yet ("Folder", "Folder 2", ...).
    std::string uniqueFolderName(const std::string& wanted) const;

    // A name not used by any Part yet ("Eye", "Eye 2", ...).
    std::string uniquePartName(const std::string& wanted) const;
    // The name for a copy of the Part called `source`: numbered, "Head" -> "Head.01", "Head.02", ... (the lowest number
    // not in use; a source that is itself numbered, "Head.01", counts from its base, so copies of copies never stack;
    // a wider number, "Cube.001", keeps its width).
    std::string duplicatePartName(const std::string& source) const;
    // Bounds of every visible Part (in the scene: transforms applied), without the Parts listed in `skip` (the Boolean's
    // cutters while the view doesn't draw them: booleanCutterParts, core/Parts.h).
    AABB visibleBounds(const std::vector<int>& skip = {}) const;
    // Bounds of Part `i` in the scene (its transform applied).
    AABB partBounds(int i) const;
    // The smallest sphere round (about: centred on the bounds' middle) what is SHOWN of Part `i`, or of every visible Part
    // with i < 0: hidden triangles (Isolate, hide by mask or lasso) and hidden Parts leave it out. radius < 0 = nothing shown.
    // This is what Frame fits to the view. `skip`: Parts left out of the every-Part fit, as for visibleBounds.
    void shownSphere(int i, glm::vec3& centre, float& radius, const std::vector<int>& skip = {}) const;
    // The note for a stroke on the active Part when it sits inside a visible Part with 20x or more its triangles (after
    // a bake, say), where the stroke pokes through the dense surface as a coarse bump; "" when there is no such Part.
    // From bounds and counts only; `otherId`: the dense Part's id (the caller shows the note once per pair).
    std::string buriedPartNote(uint32_t* otherId = nullptr) const;

    // Replaces the whole scene with one Part holding `m` and clears the edit history (`built`: as addPart).
    void setMesh(Mesh m, std::string name = "Sculpt", BVH* built = nullptr);
    // Replaces the mesh as an undoable topology change. A result without the old mesh's subdivision levels (a
    // remesh, decimate, ...) leaves a `notice` saying the levels were removed; undo brings them back.
    // `keepTree`: the caller vouches that `bvh` is the tree of the mesh being replaced and that this mesh is the one in
    // `mesh` (not edited since: Forge Spheres drags put the old mesh back under the dragged one's tree). The step then
    // keeps that tree and undo / redo swap trees instead of building one (seconds at 10M triangles).
    void replaceMeshUndoable(Mesh m, std::string label, bool keepTree = false);
    // The same, given a tree already fitted to `m` (a drag that refitted it as it went): no rebuild, so letting go of a
    // drag on a big mesh doesn't stall a frame.
    void replaceMeshUndoable(Mesh m, std::string label, BVH tree);
    void replaceMeshUndoable(Mesh m, std::string label, bool keepTree, BVH* tree); // (both above)

    // A note for the status line from the last operation, e.g. that subdivision levels were removed.
    // CommandRegistry::execute adds it to the command's message; other callers take it with takeNotice().
    // addNotice works from a const Document (exports read it: an array cut by its triangle limit, core/PartArray.h)
    // and doesn't repeat a note already there.
    mutable std::string notice;
    std::string takeNotice() { return std::exchange(notice, {}); }
    void addNotice(const std::string& note) const {
        if (notice.find(note) == std::string::npos) notice += (notice.empty() ? "" : "; ") + note;
    }

private:
    uint64_t cleanRevision_ = 0, cleanSplatsVersion_ = 0;
    uint32_t nextPartId_ = 2;
    uint32_t nextFolderId_ = 1;
    uint32_t newPartId(Part& p); // gives `p` the next id (and its data that key when it has none)
};

} // namespace sf
