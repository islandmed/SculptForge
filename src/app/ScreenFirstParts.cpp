// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (ScreenFirst.cpp) with several Parts, and on one that was moved, turned or scaled. The stroke works in the active Part's own
// space, through the camera as it stands there (App::partCamera), so its formulas know nothing of the place. The other Parts are never touched: the pen
// finds the active Part under them, as it always did, and where they are nearer the picture keeps showing them.
#include "app/App.h"

#include <cmath>
#include <cstring>

namespace sf {

namespace {

// Turned, moved and scaled evenly, mirrored or not: what App::partCamera can see through. (Every way to place a Part keeps to it; a damaged file may not.)
bool evenlyPlaced(const glm::mat4& m) {
    constexpr float kTol = 1e-3f;
    const glm::mat3 r(m), g = glm::transpose(r) * r;
    const float scale = glm::dot(r[0], r[0]);
    if (!(scale > 1e-12f) || !std::isfinite(scale) || m[0][3] != 0.0f || m[1][3] != 0.0f || m[2][3] != 0.0f || m[3][3] != 1.0f) return false;
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k)
            if (!(std::abs(g[c][k] / scale - (c == k ? 1.0f : 0.0f)) <= kTol)) return false;
    return true;
}

} // namespace

const char* App::screenFirstPlaceRefusal() {
    if (&displayedMesh() != &doc_.mesh || !evenlyPlaced(doc_.activePartInfo().transform)) return "a Part that was moved";
    if (doc_.partCount() > 1 && !renderer_.pictureTakesParts(renderSettings_.xray)) return "this view or material";
    return nullptr;
}

bool App::screenFirstHold(ScreenSculpt::View& v, bool card, bool atRest) {
    if (!renderer_.holdPicture(camera_, screenDepth_, v.width, v.height, v.view, v.proj, card, nullptr, atRest ? screenFirstShown() : 0)) return false;
    const Camera here = partCamera(); // (the same rays and the same depths: only the unit of length is the Part's)
    v.view = here.view(), v.proj = here.projection();
    return true;
}

bool App::screenFirstSameView() const {
    return camera_.view() == screenFirstCamera_.view() && camera_.projection() == screenFirstCamera_.projection() && doc_.activePartInfo().id == screenFirstPart_ &&
           doc_.activePartInfo().transform == screenFirstPlace_;
}

float App::screenFirstPixelsPerDepth(const ScreenSculpt& pic) const { return screenFirstCamera_.projection()[1][1] * 0.5f * pic.height(); }

uint64_t App::screenFirstScene() const {
    uint64_t h = 1469598103934665603ull;
    const auto add = [&](const void* data, size_t bytes) {
        const auto* b = static_cast<const unsigned char*>(data);
        for (size_t i = 0; i < bytes; ++i) h = (h ^ b[i]) * 1099511628211ull;
    };
    for (int i = 0; i < doc_.partCount(); ++i) {
        const Part& p = doc_.parts[size_t(i)];
        const uint64_t is[] = {p.id, uint64_t(p.visible), uint64_t(uint32_t(p.litsphere)), uint64_t(p.glass.active()), uint64_t(p.array.active()), uint64_t(i == doc_.activePart),
                               i == doc_.activePart ? 0 : uint64_t(doc_.meshKey(i)), i == doc_.activePart ? 0 : p.data->mesh.vertexCount()};
        add(is, sizeof is);
        add(&p.transform, sizeof p.transform);
    }
    return h;
}

} // namespace sf
