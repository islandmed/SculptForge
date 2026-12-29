// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Append > Insert on the model: the live preview. With a piece chosen, a ghost of it follows the pointer over the model,
// on the surface and turned to the surface normal like the real drop; a press fixes the drop point and the drag sizes and
// turns the ghost the way the release will (App::onMouseUp). Draw only: the same placement code as insert_primitive /
// insert_mesh (core/Parts.h, placeInsertPieces) puts a copy of a small proxy where the piece will land, and its front faces go
// to the overlay's draw list. The Part, its undo history and the GPU mesh are never touched, so Esc leaves the scene as it was.
// Off (Insert not chosen, or the preference off): one early return, no pick, no allocation.
#include "app/App.h"
#include "app/Theme.h"

#include "core/Commands.h"
#include "core/Parts.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>

namespace sf {

namespace {

bool ctrlDown(SDL_Keymod mod) { return (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; } // as App.cpp

// Most triangles the ghost draws (all symmetry copies together): 3 vertices each keep the draw list inside 16-bit indices.
constexpr size_t kGhostMaxTriangles = 10000;
// A proxy over this many triangles is clustered down to a few thousand (a Part's copy or a file can have millions).
constexpr size_t kProxyMaxTriangles = 4000;

// `mesh` (inside the unit box around the origin) welded on a grid of `res` cells per side: every vertex of a cell
// becomes the cell's average, triangles whose corners fall in fewer than 3 cells are dropped. O(vertices), once per chosen piece.
Mesh clusteredProxy(const Mesh& mesh, int res) {
    Mesh out;
    const AABB box = mesh.bounds();
    const glm::vec3 lo = box.min;
    const glm::vec3 extent = glm::max(box.extent(), glm::vec3(1e-9f));
    const float cell = std::max({extent.x, extent.y, extent.z}) / float(res);
    std::unordered_map<uint64_t, uint32_t> cells;
    std::vector<uint32_t> remap(mesh.positions.size());
    std::vector<glm::vec3> sum;
    std::vector<uint32_t> count;
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        const glm::ivec3 c = glm::ivec3((mesh.positions[i] - lo) / cell);
        const uint64_t key = (uint64_t(uint32_t(c.x)) << 42) ^ (uint64_t(uint32_t(c.y)) << 21) ^ uint64_t(uint32_t(c.z));
        auto [it, added] = cells.try_emplace(key, uint32_t(sum.size()));
        if (added) {
            sum.emplace_back(0.0f);
            count.push_back(0);
        }
        remap[i] = it->second;
        sum[it->second] += mesh.positions[i];
        ++count[it->second];
    }
    out.positions.resize(sum.size());
    for (size_t i = 0; i < sum.size(); ++i) out.positions[i] = sum[i] / float(count[i]);
    for (const glm::uvec3& t : mesh.triangles) {
        const glm::uvec3 n(remap[t.x], remap[t.y], remap[t.z]);
        if (n.x != n.y && n.y != n.z && n.x != n.z) out.triangles.push_back(n);
    }
    out.facegroups.assign(out.triangles.size(), 0u);
    out.sanitizeAttributes();
    return out;
}

} // namespace

float App::insertWorldPerPx() const {
    const Camera cam = partCamera();
    const float dist = glm::length(cam.position() - insertAt_);
    return 2.0f * dist * std::tan(cam.fovY * 0.5f) / std::max(canvasRect().h, 1.0f);
}

void App::drawInsertPreview() {
    insertPreviewTriangles_ = 0;
    if (insertType_.empty()) {
        if (!insertProxy_.key.empty()) {
            insertProxy_ = {}; // (a copied Part may change before the next Insert: build it again then)
            insertPreviewMs_ = insertPreviewMaxMs_ = 0.0;
        }
        return;
    }
    if (insertType_ == "cutter" || !uiPrefs_.insertPreview || previewLod_ >= 0) return;
    const auto started = std::chrono::steady_clock::now();
    drawInsertGhost();
    insertPreviewMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    insertPreviewMaxMs_ = std::max(insertPreviewMaxMs_, insertPreviewMs_);
}

void App::drawInsertGhost() {
    if (!doc_.activePartInfo().visible) return;

    // Where the piece would land: the press point while dragging, else the surface under the pointer.
    float px = 12.0f * uiScale_;
    bool dragging = drag_ == Drag::Insert;
    glm::vec3 at = insertAt_, normal = insertNormal_;
    if (!dragging) {
        if (drag_ != Drag::None || (ImGui::GetIO().WantCaptureMouse && !recipePartDragged_) || !canvasRect().contains(mouseX_, mouseY_)) return;
        const SDL_Keymod mods = inputMods();
        if (ctrlDown(mods) && !(mods & SDL_KMOD_SHIFT)) return; // (Ctrl masks: a press there is not an insert)
        doc_.syncBvh();
        RayHit hit;
        if (!insertPick(mouseX_, mouseY_, hit, false)) return;
        at = hit.position;
        normal = hit.normal;
        insertAt_ = at; // (insertWorldPerPx measures from the drop point)
    } else {
        px = std::max(insertPx_, px);
    }

    const bool recipe = insertType_ == "mesh" && insertMeshKey_ == "recipe";
    // The piece at size 1, kept until another is chosen.
    const std::string key = insertType_ + "|" + insertMeshKey_ + "|" + insertMeshValue_ + "|" +
                            (insertMeshKey_ == "set" ? std::to_string(insertSet_.index) : std::string());
    if (!recipe && insertProxy_.key != key) {
        insertProxy_ = {key, Mesh(), false};
        Mesh piece;
        std::string error, label;
        if (insertType_ == "mesh") {
            Args source{{insertMeshKey_, insertMeshValue_}};
            if (insertMeshKey_ == "set") source["index"] = double(insertSet_.index);
            Mesh whole;
            insertProxy_.valid = loadInsertSource(doc_, source, whole, label, error) && normalizedInsertPiece(whole, 1.0f, piece);
        } else {
            insertProxy_.valid = makeInsertPrimitive(insertType_, 1.0f, piece, error);
        }
        if (insertProxy_.valid) {
            if (piece.triangleCount() > kProxyMaxTriangles)
                for (int res = 48; res >= 8; res -= 8) {
                    insertProxy_.mesh = clusteredProxy(piece, res);
                    if (insertProxy_.mesh.triangleCount() <= kProxyMaxTriangles) break;
                }
            else insertProxy_.mesh = std::move(piece);
            insertProxy_.valid = insertProxy_.mesh.triangleCount() > 0;
        }
    }
    float sink = 0.0f;
    if (recipe) {
        Mesh piece;
        px = std::max(px, 45.0f * uiScale_); // (a click gives it that size)
        if (!recipePartGhost(at, normal, 2.0f * px * insertWorldPerPx(), piece, sink)) return;
        insertProxy_ = {key, std::move(piece), true};
    }
    if (!insertProxy_.valid) return;

    // The same arguments the release builds.
    const float size = 2.0f * px * insertWorldPerPx();
    Args args{{"x", double(at.x)}, {"y", double(at.y)}, {"z", double(at.z)}, {"nx", double(normal.x)},
              {"ny", double(normal.y)}, {"nz", double(normal.z)}, {"size", double(size)},
              {"twist", dragging && insertPx_ > 4.0f ? double(glm::degrees(std::atan2(mouseY_ - insertY_, mouseX_ - insertX_))) : 0.0}};
    args = withSymmetryArgs(std::move(args));
    if (recipe) { // (stands on its own origin, sunk until its rim closes, as parts_place does it)
        const glm::vec3 foot = at + normal * sink;
        args["x"] = double(foot.x), args["y"] = double(foot.y), args["z"] = double(foot.z);
    } else styleInsertArgs(args);
    const float styled = float(argNumber(args, "size", size));
    Mesh scaled = insertProxy_.mesh;
    for (glm::vec3& p : scaled.positions) p *= styled;
    std::vector<Mesh> pieces;
    bool radial = false;
    std::string error;
    if (!placeInsertPieces(doc_, std::move(scaled), args, pieces, radial, error, false)) return;

    // Front faces, shaded by how square they face the eye; what would sit inside the model (below the surface plane at the
    // drop point) is fainter. No depth test against the scene: the ghost is a hint of the shape, not a render.
    const CanvasRect cr = canvasRect();
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); // under the panels, over the model
    dl->PushClipRect(ImVec2(cr.x, cr.y), ImVec2(cr.x + cr.w, cr.y + cr.h), true);
    const Camera cam = partCamera();
    const glm::vec3 eye = cam.position();
    const glm::mat4 viewProj = cam.projection() * cam.view(); // (once: partProject builds both matrices for every point)
    auto project = [&](const glm::vec3& p, ImVec2& out) {
        const glm::vec4 c = viewProj * glm::vec4(p, 1.0f);
        if (c.w <= 1e-6f) return false;
        out = ImVec2(cr.x + (c.x / c.w * 0.5f + 0.5f) * cr.w, cr.y + (0.5f - c.y / c.w * 0.5f) * cr.h);
        return true;
    };
    const ImU32 base = theme::u32(theme::accent);
    const int r = int(base & 0xFF), g = int((base >> 8) & 0xFF), b = int((base >> 16) & 0xFF);
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    std::vector<ImVec2> screen;
    std::vector<char> ok;
    size_t drawn = 0;
    for (const Mesh& m : pieces) {
        screen.resize(m.positions.size());
        ok.assign(m.positions.size(), 0);
        for (size_t i = 0; i < m.positions.size(); ++i) ok[i] = project(m.positions[i], screen[i]) ? 1 : 0;
        const size_t budget = std::min(m.triangles.size(), kGhostMaxTriangles - std::min(drawn, kGhostMaxTriangles));
        dl->PrimReserve(int(budget * 3), int(budget * 3));
        size_t used = 0;
        for (const glm::uvec3& t : m.triangles) {
            if (used >= budget) break;
            if (!ok[t.x] || !ok[t.y] || !ok[t.z]) continue;
            const glm::vec3 &a = m.positions[t.x], &bp = m.positions[t.y], &c = m.positions[t.z];
            glm::vec3 n = glm::cross(bp - a, c - a);
            const float len = glm::length(n);
            if (len < 1e-20f) continue;
            n /= len;
            const glm::vec3 centre = (a + bp + c) * (1.0f / 3.0f);
            const glm::vec3 toEye = glm::normalize(eye - centre);
            const float facing = glm::dot(n, toEye);
            if (facing <= 0.0f) continue; // (a back face)
            const bool below = glm::dot(centre - at, normal) < 0.0f;
            const float shade = 0.45f + 0.55f * facing;
            const ImU32 col = IM_COL32(int(r * shade), int(g * shade), int(b * shade), below ? 55 : 150);
            const ImDrawIdx first = ImDrawIdx(dl->_VtxCurrentIdx);
            for (const uint32_t v : {t.x, t.y, t.z}) {
                dl->PrimWriteVtx(screen[v], white, col);
            }
            dl->PrimWriteIdx(first);
            dl->PrimWriteIdx(ImDrawIdx(first + 1));
            dl->PrimWriteIdx(ImDrawIdx(first + 2));
            ++used;
        }
        dl->PrimUnreserve(int((budget - used) * 3), int((budget - used) * 3));
        drawn += used;
    }
    dl->PopClipRect();
    insertPreviewTriangles_ = drawn;

    // The drop point: a ring, as the drag draws (hovering has no ring of its own).
    if (!dragging) {
        ImVec2 sp;
        if (partProject(at, sp))
            ImGui::GetForegroundDrawList()->AddCircle(sp, std::max(px, 12.0f * uiScale_), theme::u32(theme::accent), 48, 1.5f * uiScale_);
    }
}

} // namespace sf
