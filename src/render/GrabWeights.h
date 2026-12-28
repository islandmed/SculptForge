// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Move grab's weights on the graphics card (core/GrabField.h): filled once at the press, then the GHOST vertex shader draws the whole
// drag from them and one vector a copy (Renderer::setGrab). Per GPU vertex slot of the clusters the grab reaches its code (attribute 5), and
// the entries as a 2D texture of rows of 4096 (every tier has those; a buffer texture has a texel limit on phones).
#pragma once

#include "core/GrabField.h"
#include "core/UploadOrder.h"
#include "render/BufferUpload.h"
#include "render/Clusters.h"
#include "render/GL.h"

#include <cstdint>
#include <span>
#include <vector>

namespace sf {

class GrabWeights {
public:
    static constexpr GLuint kAttribute = 5;
    static constexpr int kUnit = 17; // the entries' texture unit

    // Sends `field` for a mesh laid out by `order`. False: this GPU can't hold it.
    bool set(const GrabField& field, const UploadOrder& order);
    // The same over several frames (tens of megabytes on a big grab): begin, then more() with the same two until it says Done; a call takes about
    // `ms`. The weights are on from Done.
    enum class Sent { More, Done, Refused };
    // rest: also puts 0 where an older table left codes (an elastic drag reads the codes of every cluster it reaches).
    bool begin(const GrabField& field, const UploadOrder& order, bool rest = false);
    Sent more(const GrabField& field, const UploadOrder& order, double ms);
    // A field that is a formula: nothing to send, only which clusters (their bounds) it reaches.
    void setFormula(const GrabField& field, const UploadOrder& order, std::span<const ClusterBounds> bounds);
    bool formula() const { return formula_; }
    // An elastic drag, which reaches more clusters as it goes on. `shares`: it goes by a table of what each point takes of it (Sculptor::elasticField),
    // sent before with begin(.., true) and more(); else there is nothing to send.
    void setElastic(const UploadOrder& order, bool shares);
    void reachElastic(std::span<const ClusterBounds> bounds, std::span<const glm::vec3> centers, float cut);
    bool elastic() const { return elastic_; }
    void drop() { on_ = false; }
    void release();
    // Whether it was made for this layout, and the clusters it moves or turns.
    bool fits(const UploadOrder& order) const { return on_ && slots_ == order.size() && touched_.size() == order.clusters().size(); }
    bool reaches(uint32_t cluster) const { return cluster < touched_.size() && touched_[cluster]; }
    // Between the two, the bound vertex array reads the codes and the texture is on its unit.
    void bind() const;
    void unbind() const;

private:
    GLuint codes_ = 0, words_ = 0;
    size_t slots_ = 0, capacity_ = 0;
    bool on_ = false, formula_ = false, elastic_ = false;
    std::vector<uint8_t> touched_; // per cluster
    static constexpr size_t kBlock = 4096;
    std::vector<uint8_t> coded_; // per kBlock slots of codes_: may hold something else than 0
    std::vector<uint8_t> willBe_; // ... once the table on its way is up
    bool rest_ = false;
    struct Run {
        size_t begin, end;
    };
    std::vector<Run> runs_; // slots whose codes go up
    size_t run_ = 0, slot_ = 0, row_ = 0; // (more: how far it is)
    std::vector<uint32_t> staging_;
    BufferUpload upload_;
};

} // namespace sf
