// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// qremesh and project_all: the scriptable side of Geometry > QRemesh and Part > Project (core/QRemesh.h,
// core/Projection.h). The app runs QRemesh on a worker thread and applies the result with applyQRemesh.
#include "core/Commands.h"
#include "core/KeepMasked.h"
#include "core/MemoryGuard.h"
#include "core/MeshCheck.h"
#include "core/Projection.h"
#include "core/QRemesh.h"
#include "core/RemeshCarry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

using T = ParamSpec::Type;

int symmetryAxisArg(const std::string& s) {
    if (s == "x" || s == "X") return 0;
    if (s == "y" || s == "Y") return 1;
    if (s == "z" || s == "Z") return 2;
    return -1;
}

} // namespace

std::string qualitySummary(const QuadQuality& q) {
    if (q.quads == 0) return {};
    char s[256];
    std::snprintf(s, sizeof s, ". Quality: %zu poles (%zu x3, %zu x5, %zu other), corners %.1f deg off square", q.poles,
                  q.valence[3], q.valence[5], q.poles - q.valence[3] - q.valence[5], double(q.angleDeviation));
    std::string out = s;
    if (q.measured) {
        std::snprintf(s, sizeof s, ", distance to the sculpt %.3f%% mean / %.2f%% max of its size", double(q.meanDistance),
                      double(q.hausdorff));
        out += s;
    }
    return out;
}

std::string applyQRemesh(Document& doc, Mesh result, bool keepOriginal, const QRemeshStats& st) {
    const size_t before = doc.mesh.triangleCount();
    if (keepOriginal) {
        // (copies: addPart inserts into doc.parts, and a reference into it dangles after the vector grows: ASan, 12-12)
        const std::string originalName = doc.activePartInfo().name + " Original";
        const auto transform = doc.activePartInfo().transform;
        const int at = doc.activePart + 1;
        doc.addPart(doc.mesh, originalName, false, at);
        doc.parts[size_t(at)].visible = false;
        doc.parts[size_t(at)].data->qremeshGuides = doc.qremeshGuides; // to remesh it again with them
        doc.parts[size_t(at)].transform = transform;
    }
    doc.replaceMeshUndoable(std::move(result), "Quad Remesh");
    const size_t faces = st.quads + st.triangles;
    std::string sym;
    if (st.symmetryAxis >= 0) {
        const char axis = char('X' + st.symmetryAxis);
        char s[160];
        if (!st.symmetryUsed)
            std::snprintf(s, sizeof s, "; Symmetry off: the model isn't mirror-symmetric across %c", axis);
        else if (std::abs(st.symmetryCenter) > 1e-6f)
            std::snprintf(s, sizeof s, "; mirrored across %c = %.3g (the model's middle)", axis, double(st.symmetryCenter));
        else
            std::snprintf(s, sizeof s, "; mirrored across %c", axis);
        sym = s;
    }
    if (st.targetNotClean && st.targetAsked > 0)
        sym += "; Target Quads " + std::to_string(st.targetAsked) + ": no cleaner layout found up to a Target of " + std::to_string(st.targetUsed) +
               ", this is the last try (a shape this complex needs a higher target)";
    else if (st.targetUsed > st.targetAsked && st.targetAsked > 0)
        sym += "; Target Quads " + std::to_string(st.targetAsked) + " raised to " + std::to_string(st.targetUsed) +
               " (this shape needs about that many quads for a clean layout)";
    if (st.legacyForHoles) sym += "; Quad Remesh 2 left holes in this closed model, so the Legacy method's closed result is used";
    else if (st.newHolesClosed) sym += "; closed " + std::to_string(st.newHolesClosed) + " open edges of holes the remesh made (the model's own openings are kept)";
    else if (st.holesClosed) sym += "; closed " + std::to_string(st.holesClosed) + " open edges the remesh left in this closed model";
    if (st.fusedPieces) sym += "; fused " + std::to_string(st.fusedPieces) + " overlapping pieces into one surface first";
    if (st.guides) sym += "; followed " + std::to_string(st.guides) + (st.guides == 1 ? " guide" : " guides");
    if (st.guidesSkipped)
        sym += "; " + std::to_string(st.guidesSkipped) + (st.guidesSkipped == 1 ? " guide is" : " guides are") +
               " off the surface and were ignored (draw them again after moving the Part)";
    if (st.method == QRemeshMethod::Legacy) sym += "; legacy method";
    else if (st.layeredPieces && !st.fallbackPieces)
        sym += st.layeredPieces == 1 ? "; built as a coarse layout refined into grids" : "; " + std::to_string(st.layeredPieces) + " pieces built as coarse layouts refined into grids";
    else if (st.fallbackPieces)
        sym += "; " + std::to_string(st.fallbackPieces) + (st.fallbackPieces == 1 ? " piece" : " pieces") + " used the legacy method";
    if (st.layeredFlawed) sym += "; a deep pit may be bridged or a few quads folded in a spot or two (Find Problems shows folds)";
    sym += qualitySummary(st.quality);
    char buf[768];
    std::snprintf(buf, sizeof buf, "Quad Remesh: %zu quads%s from %zu triangles (%.0f%% quads%s) in %.1f s%s%s", st.quads,
                  st.triangles ? (" + " + std::to_string(st.triangles) + " triangles").c_str() : "", before,
                  faces ? 100.0 * double(st.quads) / double(faces) : 0.0,
                  st.nonManifoldEdges ? (", " + std::to_string(st.nonManifoldEdges) + " non-manifold edges").c_str() : "",
                  st.seconds, sym.c_str(), keepOriginal ? "; the original is kept as a hidden Part" : "");
    return buf;
}

std::string dropDuplicateTrianglesFirst(Mesh& mesh) {
    // Two triangles on the same three points make every edge of them non-manifold: the proxy, the cross field and above all the
    // grid map then fight a net of false singularities (12-12: 294 duplicates in a 19k-triangle sphere took 24 s instead of
    // 0.4 s, and the owner's 600k-triangle Part took 310 s). The quads rebuild the surface anyway, so a copy goes first.
    Mesh once;
    size_t dropped = 0;
    if (!fixMesh(mesh, MeshIssue::Duplicate, once, dropped) || dropped == 0 || once.triangleCount() == 0) return {};
    mesh = std::move(once);
    return "; dropped " + std::to_string(dropped) + (dropped == 1 ? " duplicate triangle" : " duplicate triangles") + " first";
}

std::string weldSeamsFirst(Mesh& mesh) {
    size_t sewn = 0;
    const size_t merged = closeSeamsFirst(mesh, &sewn);
    std::string said;
    if (merged) said += "joined " + std::to_string(merged) + (merged == 1 ? " doubled point" : " doubled points") + " along a seam";
    if (sewn) said += std::string(said.empty() ? "" : ", ") + "sewed " + std::to_string(sewn) + (sewn == 1 ? " crack" : " cracks");
    return said.empty() ? std::string() : "; " + said + " first";
}

bool planQRemeshCommand(const Document& doc, const Args& a, QRemeshCommandPlan& plan, std::string& error) {
    if (doc.mesh.triangleCount() == 0) {
        error = "Quad Remesh: the Part is empty";
        return false;
    }
    if (argBool(a, "keep_masked", false)) plan.keep = keepMaskedTriangles(doc.mesh);
    plan.keeping = std::find(plan.keep.begin(), plan.keep.end(), 1) != plan.keep.end();
    if (plan.keeping && std::find(plan.keep.begin(), plan.keep.end(), 0) == plan.keep.end()) {
        error = "Quad Remesh: everything is masked, so nothing would change";
        return false;
    }
    QRemeshOptions& o = plan.options;
    const std::string method = argString(a, "method");
    if (method == "legacy" || method == "Legacy") o.method = QRemeshMethod::Legacy;
    else if (!method.empty() && method != "v2" && method != "V2") {
        error = "Quad Remesh: method must be v2 or legacy";
        return false;
    }
    o.measureQuality = argBool(a, "quality", true);
    o.targetQuads = int(std::clamp(argNumber(a, "target", 5000), double(kQRemeshMinTarget), 2'000'000.0));
    o.adaptive = float(std::clamp(argNumber(a, "adaptive", 0.5), 0.0, 1.0));
    o.keepGroups = argBool(a, "keep_groups", false);
    o.detectEdges = argBool(a, "detect_edges", true);
    o.useVertexPaint = argBool(a, "use_vertexpaint", false);
    o.fuseOverlapping = argBool(a, "fuse_overlapping", false);
    o.symmetryAxis = symmetryAxisArg(argString(a, "symmetry"));
    if (a.contains("symmetry_center")) {
        o.symmetryAuto = false;
        o.symmetryCenter = float(argNumber(a, "symmetry_center", 0.0));
    }
    o.smoothIterations = int(std::clamp(argNumber(a, "smooth", 6), 0.0, 30.0));
    o.seed = uint32_t(std::max(0.0, argNumber(a, "seed", 1)));
    if (argBool(a, "guides", true)) o.guides = remeshGuides(doc.qremeshGuides);
    o.guideStrength = float(std::clamp(argNumber(a, "curves_strength", 50.0), 0.0, 100.0) / 100.0);
    plan.fillHoles = argBool(a, "fill_holes", false);
    plan.keepOriginal = argBool(a, "keep_original", false);
    plan.keepTexture = argBool(a, "keep_texture", true);
    if (const size_t need = commandMemoryNeed(doc.mesh, "qremesh", a); classifyMemory(need) == MemoryTier::TooBig) {
        error = quadRemeshTooBigMessage(need, memoryLimits());
        return false;
    }
    plan.source = doc.mesh; // a copy: the run may take minutes on a worker while the Part stays editable
    return true;
}

bool runQRemeshCommand(QRemeshCommandPlan& plan, QRemeshCommandResult& done, std::string& error, const QRemeshProgress& progress) {
    // Nothing escapes: a failure inside (a bad_alloc, a check, a logic error) is the command's error and the Part stays as it was.
    try {
        Mesh& source = plan.source;
        // Fill Holes First: remeshing and the notes read the closed copy; the Part itself is replaced by the result.
        std::string holesNote;
        // (Cancel between the steps: on a 10M sculpt each takes a while)
        const auto prepared = [&](float f) {
            if (!progress || progress(kQuadRemeshPrepare * f)) return true;
            error = "Quad Remesh cancelled";
            return false;
        };
        if (!prepared(0.0f)) return false;
        if (!plan.keeping) {
            holesNote = dropDuplicateTrianglesFirst(source); // (before the holes: a duplicate's edges are no hole's rim)
            if (!prepared(0.3f)) return false;
            holesNote += weldSeamsFirst(source);
            if (!prepared(0.6f)) return false;
            if (plan.fillHoles) {
                HoleFixOptions ho;
                ho.newGroup = false;
                ho.refine = false; // (the quads resample the cap; a faired patch's curvature steps can pit the mirror seam)
                ho.dropStray = true;
                HoleFixStats hs;
                Mesh closed;
                if (fixHoles(source, closed, hs, ho)) {
                    holesNote += "; Fill Holes First: " + holeFixSummary(hs);
                    if (closed.triangleCount()) source = std::move(closed);
                } else if (hs.found) {
                    holesNote += "; Fill Holes First: " + holeFixSummary(hs);
                }
            } else if (hasOpenBoundary(source)) {
                holesNote += "; the Part has open holes: fill_holes=true closes them first for a closed result";
            }
        }
        std::string keepNote;
        const float share = quadRemeshShare(source, plan.keepTexture);
        const QRemeshProgress remeshing = progress ? QRemeshProgress([&](float f) { return progress(kQuadRemeshPrepare + (share - kQuadRemeshPrepare) * f); }) : QRemeshProgress();
        if (plan.keeping) { // remesh the unmasked part on its own, then put the masked part back beside it
            if (!qremesh(unmaskedPart(source, plan.keep), plan.options, done.out, error, remeshing, &done.stats)) return false;
            Mesh stitched;
            if (!stitchKeptTriangles(source, plan.keep, done.out, stitched, error, &keepNote)) {
                error = "Quad Remesh (Keep masked): " + error;
                return false;
            }
            done.out = std::move(stitched);
        } else if (!qremesh(source, plan.options, done.out, error, remeshing, &done.stats)) {
            if (qremeshLeftHoles(error)) error += ": the Part is unchanged (Fill Holes First or a different Target Quads may help)";
            return false;
        }
        bool stopped = false;
        const std::string carried = carryAfterQuadRemesh(source, done.out, plan.keepTexture, [&](float f) { return !(stopped = stopped || (progress && !progress(f))); });
        if (stopped) {
            error = "Quad Remesh cancelled";
            return false;
        }
        done.notes = holesNote + carried +
                     (keepNote.empty() ? "" : "; Keep masked: " + keepNote);
        return true;
    } catch (const std::exception& e) {
        error = std::string("Quad Remesh failed: ") + e.what() + " (the Part is unchanged)";
    } catch (...) {
        error = "Quad Remesh failed (the Part is unchanged)";
    }
    return false;
}

CommandResult finishQRemeshCommand(Document& doc, const QRemeshCommandPlan& plan, QRemeshCommandResult&& done) {
    return {true, applyQRemesh(doc, std::move(done.out), plan.keepOriginal, done.stats) + done.notes};
}

void registerRetopoCommands(CommandRegistry& reg) {
    reg.add({"qremesh",
             "Quad Remesh: automatic quad retopology of the active Part. Builds clean, "
             "all-quad topology with edge loops that follow the form, close to the target polygon count. Sculpt "
             "layers are baked; mask and vertex paint carry over. Undoable. Use project_all afterwards (from a kept "
             "original) to bring fine detail back onto a divided copy.",
             {{"target", T::Number, "Target polygon (quad) count, 16-2000000. Default 5000. Below 100 a head-like blockout may get a higher count (the status line says so).", false},
              {"method", T::String, "'v2' (default): Quad Remesh 2, a curvature-aligned integer-grid layout with poles only "
                                    "where the form needs them, guides as exact edge loops and a quality report. "
                                    "'legacy': the 0.9 method.", false},
              {"quality", T::Bool, "Measure the result (poles, valences, corner angles, distance to the sculpt) and "
                                   "report it. Default true.", false},
              {"adaptive", T::Number, "Size Variation 0-1: 0 = even quads, 1 = small quads in curved areas, big "
                                      "ones on flat areas. Default 0.5.", false},
              {"keep_groups", T::Bool, "Follow Face Groups: edge loops follow the face group borders and the groups are kept.", false},
              {"detect_edges", T::Bool, "Keep Hard Edges: hard edges get an edge loop (v2: faces meeting at more than about "
                                        "60 degrees along a line a few quads long; legacy: over 50 degrees). Default true.", false},
              {"use_vertexpaint", T::Bool, "Use the vertex paint as a density guide: red areas get up to 4x the quads, blue "
                                         "areas down to a quarter.", false},
              {"symmetry", T::String, "Mirror the topology across x, y or z. The mirror plane is found from the model (the "
                                      "world's centre plane, or the model's own middle when it sits off-centre); a model "
                                      "that isn't mirror-symmetric is remeshed without symmetry. Default: none.", false},
              {"symmetry_center", T::Number, "Use this mirror plane instead (its coordinate along the symmetry axis, e.g. 0 "
                                             "for the world's centre).", false},
              {"keep_original", T::Bool, "Keep the original as a hidden Part below (for project_all). Default false.", false},
              {"smooth", T::Number, "Relaxation passes on the surface (0-30). Default 6.", false},
              {"seed", T::Number, "Legacy method: random start of the direction field (results are repeatable per seed). "
                                  "Quad Remesh 2 has no random start.", false},
              {"keep_texture", T::Bool, "Keep a painted texture: Auto UV the result and project the texture onto it. "
                                        "Default true.", false},
              {"guides", T::Bool, "Follow the Part's Quad Remesh Guides (curves drawn with qremesh_guide): an edge loop "
                                  "runs along each. Default true.", false},
              {"curves_strength", T::Number, "Guide Strength 0-100: how far around each guide the edge flow follows "
                                             "it (0 = just the loop on the curve, 100 = about six quads to each side). "
                                             "Default 50.", false},
              {"fuse_overlapping", T::Bool, "Fuse Overlapping Pieces: pieces that cross or sit inside one another (a "
                                            "kitbash) first become one closed surface, so the quads have no faces "
                                            "inside. Default false.", false},
              {"keep_masked", T::Bool, "Keep masked: masked areas keep their triangles exactly as a fixed piece; the "
                                       "rest is remeshed and joined to them watertight. Default false.", false},
              {"fill_holes", T::Bool, "Fill Holes First: cap the Part's open holes (cracks sewn, doubled points merged, "
                                       "caps that follow the surface) before remeshing, so the quads come out clean and "
                                       "watertight. The status says what it could not close. Ignored with keep_masked. "
                                       "Default false.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 QRemeshCommandPlan plan;
                 std::string err;
                 if (!planQRemeshCommand(doc, a, plan, err)) return {false, err};
                 QRemeshCommandResult done;
                 if (!runQRemeshCommand(plan, done, err)) return {false, err};
                 return finishQRemeshCommand(doc, plan, std::move(done));
             }});

    reg.add({"project_all",
             "Project Detail (Part palette): move the active Part's vertices onto the surface of the other visible "
             "Parts and take their vertex paint, e.g. after Quad Remesh and a few subdivisions, to get the sculpted detail "
             "back. Respects the mask (masked vertices stay). One undo step.",
             {{"distance", T::Number, "Dist: how far each vertex searches along its normal, as a fraction of the "
                                      "Part's bounding-box diagonal (0.001-1). Default 0.02.", false},
              {"mean", T::Bool, "Mean: with surface on both sides, settle halfway between them. Default false.", false},
              {"blur", T::Number, "Blur: smoothing passes over the projected offsets (0-20). Default 0.", false},
              {"geometry", T::Bool, "Project the shape. Default true.", false},
              {"vertexpaint", T::Bool, "Project the vertex paint (when a source has any). Default true.", false},
              {"source", T::String, "Project only from the Part with this name (default: all visible ones).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 ProjectOptions o;
                 o.distance = float(std::clamp(argNumber(a, "distance", 0.02), 0.001, 1.0));
                 o.mean = argBool(a, "mean", false);
                 o.blur = int(std::clamp(argNumber(a, "blur", 0), 0.0, 20.0));
                 o.geometry = argBool(a, "geometry", true);
                 o.vertexpaint = argBool(a, "vertexpaint", true);
                 int source = -1;
                 if (a.contains("source")) {
                     source = doc.findPart(argString(a, "source"));
                     if (source < 0) return {false, "No Part called '" + argString(a, "source") + "'"};
                     if (source == doc.activePart) return {false, "Project Detail can't project a Part onto itself"};
                 }
                 std::string msg;
                 const bool ok = projectAll(doc, o, msg, source);
                 return {ok, msg};
             }});
}

} // namespace sf
