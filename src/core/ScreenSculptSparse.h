// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The points of a mesh's coarse surfaces, by how far they lie apart. Of a heavy mesh one point in some thirty goes along with a stroke on the picture: enough for its fine
// body, but of coarse eyes or teeth beside it hardly one comes. Where the pen looks round an edge for what surfaces are there (ScreenSculptNow.cpp) these say so.
#pragma once

#include "core/Mesh.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace sf {

struct SparsePoints {
    static constexpr size_t kEach = size_t(1) << 16, kAll = 3 * kEach; // points: of one kind, of all
    struct Kind { // the points whose surface has its own that far apart
        int wide = 0;                // apart()
        size_t found = 0;            // in the whole mesh
        uint32_t from = 0, to = 0;   // those kept, in `who`: any first part of them is scattered over all of the kind
    };
    std::vector<uint32_t> who; // numbers only: where they are is asked when it matters
    std::vector<Kind> kinds;   // the finest first
    uint64_t stamp = 0;        // of the triangles (Mesh::triangleStamp). Strokes since have moved points, but hardly from one kind to another
    size_t points = 0;
    double ms = 0.0;           // it took, from asking to having it

    bool fits(const Mesh& mesh) const { return stamp != 0 && stamp == mesh.triangleStamp && !mesh.trianglesDirty() && points == mesh.vertexCount(); }
    // How far the points of its surface lie apart round a point, as a power of two: by the first of its edges, as the mesh has it. kNone: it has no edge.
    static constexpr int kNone = -1000;
    static int apart(const Mesh& mesh, uint32_t v);
    template <class At> static int apart(const Mesh& mesh, uint32_t v, const At& at) { // `at`: where a point is, for whoever may not read it off the mesh
        for (const uint32_t u : mesh.neighbors(v)) return kind(glm::distance(at(u), at(v)));
        return kNone;
    }
    static int kind(float apart);
    // `most` shared out among those who want `wants`: whoever wants little gets it all, the others the same.
    static std::vector<size_t> shared(const std::vector<size_t>& wants, size_t most);
};

// Finds them a part at a time, each time the thread that owns the mesh has a moment for it. Every point is looked at once for a mesh's triangles; strokes in between don't
// matter. For the same mesh the same ones, whatever the parts and the threads.
class SparseSearch {
public:
    SparseSearch();
    ~SparseSearch();
    // Searching for, or having, the mesh's as it is.
    bool of(const Mesh& mesh) const;
    void begin(const Mesh& mesh); // for these triangles, from the start; whatever was searched or found before is dropped
    // On for about so many ms and not longer, as far as the parts before tell. True: that was all (not if its triangles are others by now: nothing is read then).
    bool step(const Mesh& mesh, double ms);
    const std::shared_ptr<const SparsePoints>& made() const { return made_; } // null: not yet
    struct Figures {
        size_t steps = 0;
        double ms = 0.0, most = 0.0; // in all, and of one step
    };
    const Figures& figures() const { return figures_; }

private:
    struct Work;
    void look(const Mesh& mesh);
    void halve();
    void finish();
    std::unique_ptr<Work> work_; // (only while it searches)
    const Mesh* mesh_ = nullptr;
    uint64_t stamp_ = 0;
    size_t points_ = 0;
    std::shared_ptr<const SparsePoints> made_;
    Figures figures_;
};

} // namespace sf
