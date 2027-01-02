// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A drag of steps on the graphics card (core/CardSteps.h), each step worked out once: where every point the drag reaches stands after the drag's whole
// steps, and its normal there, 16 bytes a point. The vertex shader begins from that and adds only the step the pen is in, so a frame costs the same however
// long the drag is. It outlives a lay under way: the places are the drag's, not the mesh's. No compute shader: points are drawn into the texture once, as
// they stand on the mesh, and the steps are fragment passes over the rows of the clusters reached, by way of a strip that is copied back.
#pragma once

#include "core/UploadOrder.h"
#include "render/GL.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace sf {

struct CardKeptPoints { // where they stand on the mesh
    GLuint vao;
    glm::vec3 gridOrigin;
    float gridStep;
};

class CardKept {
public:
    static constexpr int kUnit = 20;     // the places' texture unit
    static constexpr int kWide = 4096;   // points a row
    static constexpr int kStrip = 256;   // rows worked out at once

    // Everything a drag needs, made while the view rests, one piece a call (the shaders to the driver, the room, the first draw with each): a press takes only
    // what stands. True: there is more to do. A card without the room is asked once for a mesh of that size.
    bool rest(size_t slots, const CardKeptPoints& points);
    bool ready(size_t slots) const { return stage_ == Stage::Ready && slots_ == slots; }
    bool refused(size_t slots) const { return failed_ || (refused_ != 0 && refused_ == slots); }
    void refuse(size_t slots) { release(), refused_ = slots; }
    void askAgain() { refused_ = besideRefused_ = 0; } // (the brush was put away: the next time it is in hand the card may have the room)
    static size_t bytesFor(size_t slots) { return (slots / size_t(kWide) + 1 + size_t(kStrip)) * size_t(kWide) * 16; }
    // ... and with a second drag's places beside them: the strip is there once.
    static size_t bothBytes(size_t one) { return one ? one + one - size_t(kStrip) * size_t(kWide) * 16 : 0; }
    size_t bytes() const { return places_ ? (size_t(high_) + kStrip) * size_t(kWide) * 16 : 0; } // (without the room beside)
    // Room for the places once more, for a drag that begins before the mesh has the one before it: `keepBeside`, straight after `behind`, copies them as the
    // one before left them, `goBack` has them and its steps' count again (the later drag was dropped). Made while the view rests too, given back alone. True: there is more to do.
    bool restBeside(bool wanted);
    bool beside() const { return beside_ != 0; }
    bool besideRefused() const { return besideRefused_ != 0 && besideRefused_ == slots_; }
    size_t besideBytes() const { return beside_ ? size_t(high_) * size_t(kWide) * 16 : 0; }
    bool keepBeside(const UploadOrder& order);
    bool goBack();
    void release();

    // A drag begins, on a mesh of so many clusters.
    void begin(size_t clusters) { kept_.assign(clusters, 0), besideKept_.clear(), to_ = lastTo_ = 0, on_ = true; }
    void behind() { lastTo_ = std::exchange(to_, 0); } // the next drag, from where all steps of this one left the points
    void end() { on_ = false, besideKept_.clear(); }
    bool on() const { return on_; }
    size_t to() const { return to_; } // the last drag's steps that are in the places, counted from its first

    using Points = CardKeptPoints;
    // Takes in the clusters the drag now reaches (from the mesh: no step up to here has moved them), then the steps of the numbers on cardUnit, `steps` of them.
    bool take(const UploadOrder& order, const std::function<bool(uint32_t)>& reaches, const Points& points, int cardUnit, size_t steps);
    void bind() const; // (its unit)

private:
    enum class Stage { None, Handed, Room, Ready };
    bool room(size_t slots);
    void hand();     // the shaders, to the driver: nothing is asked back
    bool programs(); // ... and asked for
    void firstDraw(const Points& points);
    void dropBeside();
    Stage stage_ = Stage::None;
    GLuint places_ = 0, strip_ = 0, placesFbo_ = 0, stripFbo_ = 0, vao_ = 0, first_ = 0, step_ = 0;
    int high_ = 0;
    size_t slots_ = 0, to_ = 0, lastTo_ = 0, refused_ = 0; // (lastTo_: the steps of the drag before the last `behind`)
    bool on_ = false, failed_ = false, linked_ = false;
    std::vector<uint8_t> kept_; // per cluster
    GLuint beside_ = 0, besideFbo_ = 0;
    size_t besideRefused_ = 0, besideTo_ = 0;
    std::vector<uint8_t> besideKept_; // (empty: nothing is kept there)
};

// Where the ray through a pixel meets the model as a drag of steps has it on the card: for a press that comes before the mesh has the drag. The model is drawn
// once more into ONE pixel whose middle is the ray, each point with its place on the model as the colour, so neither the depths' steps, nor the view's scale or
// its samples come into it: the same place as a ray against the mesh once the drag is laid.
class CardPick {
public:
    enum class Said { Failed, Nothing, Place };
    bool rest(const CardKeptPoints& points, int cardUnit); // made while the view rests, in two calls, the second with a first draw. True: there is more to do
    bool wanted() const { return !ready_ && !failed_; }
    bool ready() const { return ready_; }
    void release();
    // The view's projection, narrowed to the pixel round `at` (-1 to 1 each way, up is +1) of a view so many pixels wide and high.
    static glm::mat4 narrowed(const glm::mat4& proj, glm::vec2 at, glm::vec2 pixels);
    // `proj` narrowed; cardUnit: the numbers' texture unit, the kept places on theirs; `fronts`: back faces are seen through; `draw`: the triangles of points.vao,
    // asked for twice: those of the clusters the drag reaches, and the others (false), which stand as on the mesh: nothing is kept for them.
    Said at(const CardKeptPoints& points, const glm::mat4& view, const glm::mat4& proj, int cardUnit, bool fronts, const std::function<void(bool reached)>& draw, glm::vec3& place);

private:
    void firstDraw(const CardKeptPoints& points, int cardUnit);
    GLuint program_ = 0, fbo_ = 0, color_ = 0, depth_ = 0;
    bool ready_ = false, failed_ = false;
};

} // namespace sf
