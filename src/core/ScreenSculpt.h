// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke worked out on the picture (test only, SF_SCREEN_FIRST=1). While the pen is down the dabs move the depths of
// what the view shows, so a dab costs the brush's pixels and not the mesh; when the pen lifts, the same dabs are laid
// once on the mesh's points, there with the brush's own formula (PlaneKernel) and in the mesh's own space.
//
// In the picture everything moves along its own line of sight and so stays on its pixel. Depths are kept in pixels: for a perspective
// view z = -F ln(d / d0), F the focal length in pixels, d the distance along the view's axis. One unit of z is then as
// long as one pixel is wide at any distance, and the brush is round in (x, y, z).
#pragma once

#include "core/Mesh.h"
#include "core/SculptKernel.h"
#include "core/Precision.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <span>
#include <vector>

namespace sf {

class ScreenSculpt {
public:
    static constexpr float kBackground = -1.0e9f; // a pixel that shows no surface

    struct View {
        glm::mat4 view{1.0f}, proj{1.0f}; // from the mesh's own space
        int width = 0, height = 0;        // pixels
    };
    struct Rule;
    struct Dab {
        float x = 0.0f, y = 0.0f; // pixels, y up
        float radius = 1.0f;      // pixels
        float full = 0.0f;        // the brush's Size, before the pen's pressure on it, where that is more: how far it looks for the surface beside the model
        float strength = 0.5f;    // Intensity times pressure, 0..1
        float focal = 0.0f;       // Falloff
        float share = 1.0f;       // of a whole dab, where dabs lie closer than the brush's usual spacing
        BrushType brush = BrushType::Standard;
        std::shared_ptr<const Rule> rule; // a brush made of data (a recipe): in place of the brush's formula, held until the stroke is gone. Null: ruleOf(brush)
        bool invert = false;
        std::optional<glm::vec3> touch; // where it touches the model, where that is known already (tests)
    };
    struct Scratch { // kept between strokes, so its memory is
        std::vector<uint32_t> reached; // the points in reach of the stroke
        bool apart = false;            // (tests: every dab by itself, however close)
        // What a mask or a brush option lets each point of the mesh move, 0..1, by its number; empty: all of it. Taken by every dab, so a point goes through
        // the dabs where it really is. The dabs' planes count a held point in full; one below 0 (hidden) isn't there at all: as with the brush on the mesh.
        std::span<const float> weights;
    };
    struct Rect {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
        void add(const Rect& o);
    };

    // From the view's depth buffer (width x height, bottom row first, 1 = nothing). False: nothing to paint on.
    bool begin(const View& v, std::span<const float> depth);
    // The next stroke, on the picture as `before` has left it (which it may be laying on the mesh meanwhile).
    void beginOn(const ScreenSculpt& before);
    // After begin(): one of `each` points of the mesh (rounded down to a power of two), all over it, goes along with this stroke's dabs and those of the strokes
    // begun on this picture. Each dab has its plane from them as the pen draws, and lay() takes those very dabs: the same ones however late it comes.
    // `brush`: more of them in all the view shows (or, where those are too many, round this place), if it needs them for its plane. `weight`: of a point, by its
    // number, what Scratch::weights has for it at lay(); asked on all threads, for these points and the ones beside them only; empty: 1. `edges`: for a rule
    // that asks for them. `shown`: where a point is drawn and its normal, if not where it lies. On a Micro level the points are the base's, each where it is shown.
    using Weight = std::function<float(uint32_t)>;
    // Those of them all over the mesh, read before the press, a part at a time while nothing else is done (on a heavy mesh they take longer than a press may).
    // They hold for the mesh as it stood (Mesh::changeStamp, and a Micro level's heights by their own number): if it has changed, ground() reads them all again; what is missing it reads itself.
    struct Taken {
        std::vector<uint32_t> who;
        std::vector<glm::vec3> pos, nrm;
        size_t each = 0, points = 0;
        uint64_t stamp = 0;  // of which mesh
        uint64_t heights = 0; // and of which heights on it (MicroMesh::revision; 0: no Micro level)
        bool parted = false; // some of them are of no triangle
        void start(const Mesh& mesh, size_t each);
        bool take(const Mesh& mesh, size_t rows); // that many more, if they hold. True: that was all
        bool holds(const Mesh& mesh, size_t each) const;
    };
    // All of that in one, for a stroke that keeps it: again() takes the same, so what one of them learns the other can't be without.
    // It lives until the stroke is laid, on another thread: it OWNS what it holds. A function here captures by value or by shared_ptr, never what the press had on
    // its stack or what the mesh may move meanwhile; a list goes in as a shared_ptr.
    struct Press {
        size_t each = 1;
        std::optional<Dab> brush;
        Weight weight;
        bool edges = false;
        std::function<void(uint32_t, glm::vec3&, glm::vec3&)> shown;
    };
    void ground(const Mesh& mesh, const Press& press, Taken* taken = nullptr) { ground(mesh, press.each, press.brush ? &*press.brush : nullptr, press.weight, press.edges, press.shown, taken); }
    void ground(const Mesh& mesh, size_t each, const Dab* brush = nullptr, const Weight& weight = {}, bool edges = false,
                const std::function<void(uint32_t, glm::vec3&, glm::vec3&)>& shown = {}, Taken* taken = nullptr); // `taken`: used up
    bool grounded(const Dab& d) const; // enough of them under this brush for its plane, or all there are there
    size_t groundPoints() const { return ground_ ? ground_->pos.size() : 0; }
    // What ground() took, in ms since it began: the points all over, the denser ones, those of no triangle, the end.
    const float* groundMs() const { return groundMs_; }
    int strokesOn() const { return strokesOn_; } // on one drawn picture, with this one (beginOn)
    // What the dabs of this stroke took so far, in ms: finding the pen's place, the plane from the points, moving the points, the picture. The whole ones; those
    // only shown.
    const double* dabParts(bool shown) const { return dabParts_[shown]; }
    size_t groundBytes() const;
    size_t scarce() const { return scarce_; } // dabs of this stroke with too few of those points for a plane though the mesh has more there: lay() then takes
                                              // the planes of the whole stroke from the mesh
    bool shows(float x, float y) const; // the surface, at this pixel
    // Lays one dab: where the pen is, or, off the surface but the brush still over it, at the nearest place it shows. False: nothing there.
    bool dab(const Dab& d);
    // The pen has come here. Dab::share: the way since the last call, 1 = the brush's usual spacing (at the press: whatever). Dabs are laid where that way
    // makes a whole one, at one place however fast the pen is or how often it reports; what it has gone since shows on the picture, from takeChanged() on, as
    // that share of the next dab, and counts for nothing else. False: no surface under the brush.
    bool pen(const Dab& d);
    void lift(); // the pen is up: the share it had begun goes, as the brush on the mesh lays none there
    // How far each pixel has moved toward the eye since begin(), all the strokes since then together, in pixels of depth.
    std::span<const float> moved() const { return shown_.empty() ? moved_ : shown_; }
    // Clay only (else empty): how much of each pixel's depth below Clay's plane this stroke's dabs have left, 1 = untouched. What lies
    // hidden under the pixel is drawn to the plane by the same share.
    std::span<const float> kept() const { return kept_; }
    Rect takeChanged(); // the pixels moved since the last call
    float pixelsPerDepth() const { return f_; }
    bool orthographic() const { return ortho_; }
    float height() const { return float(v_.height); } // pixels
    size_t pixels() const { return z_.size(); }
    size_t dabs() const { return dabs_; }
    size_t beyond() const { return beyond_; } // lay(): points it left alone because their way was no number; must be 0
    const std::string& layLog() const { return layLog_; } // what lay() spent its time on

    // A dab in the mesh's space. A point x takes them in order: x += share * kernel.offsetWith(x, falloff there). All there is to know about a stroke.
    static constexpr uint32_t kNoPoint = ~0u;
    // What a dab moves: a point of the mesh on its way through the stroke, or the place a pixel of the picture shows.
    struct Point {
        glm::vec3 x{0.0f}, from{0.0f};       // where it is now; before the stroke
        glm::vec3 normal{0.0f, 0.0f, 1.0f};  // the surface's there. For a Rule with `normals` it goes along with the dabs (a pixel's: before the stroke); else before the stroke
        float weight = 1.0f;                 // of every dab's move (Scratch::weights)
        uint32_t index = kNoPoint;           // the mesh's point; kNoPoint: a pixel's
        mutable float note = 0.0f;           // for a Rule that `remembers`: its own, from dab to dab through the stroke, 0 at first
    };
    struct OnMesh {
        PlaneKernel kernel;
        float share = 1.0f;
        const Rule* rule = nullptr; // a brush PlaneKernel has no formula for
        glm::vec3 up{0.0f, 1.0f, 0.0f}; // the screen's (DabParams::alphaUp): how a tip that isn't round lies
        float reach() const;
        glm::vec4 own{0.0f};              // for the rule: what it found out about this dab in onPlane()
        // Where its centre came from (logs and tests): a pixel of the first picture carried through the dabs since, the mean of the points round the line of sight,
        // or nothing but the picture.
        enum class From : uint8_t { Picture, Pixel, Mean } from = From::Picture;
        glm::vec3 ray{0.0f, 0.0f, -1.0f}; // the pen's line of sight there (kernel.viewDir is the camera's, as on the mesh)
        bool offset(const Point& p, glm::vec3& by) const; // its move of p, its share and p's weight taken. False: outside the dab, or p is held
        // p goes through it, its normal too if wanted. `leans`: how p's weight grows from point to point: a mask's edge leaves a slope.
        bool take(Point& p, bool normals, const glm::vec3& leans = glm::vec3(0.0f)) const;
    };
    // A brush with a formula of its own: one of these in a file of its own, named in ruleOf(), or brought by the dab (a recipe, an alpha: each dab its own). The
    // picture and the mesh both take it from here. Its dabs are never taken together. The plane is the round falloff's within the radius, whatever `reach`.
    struct Rule {
        float reach = 1.0f;   // how far it goes, of the radius
        bool normals = false; // it reads Point::normal: kept up from dab to dab (three times the work), else not
        bool remembers = false; // it keeps Point::note
        bool weighs = false;  // it takes Point::weight itself (one that goes up to a height: a held share of each step would still get there)
        virtual ~Rule() = default;
        // As OnMesh::offset, for a point within reach; the kernel has the plane, the stroke's direction, strength and sign.
        virtual glm::vec3 offset(const OnMesh& d, const Point& p) const = 0;
        bool edges = false; // onPlane() wants Sample::edges
        // Before a dab is laid: its plane is known now. `points`: a sample of the mesh's, where they are and their normals as the dabs before left them. Writes d.own (0 on a picture without ground()). The mesh itself may be changing meanwhile: there is nothing else to read.
        struct Sample {
            std::span<const uint32_t> points;
            std::span<const glm::vec3> places, normals;
            std::span<const float> weights; // Scratch::weights of each; empty: all 1
            std::span<const float> edges;   // each point's shortest edge when the sample was taken; empty unless `edges`
            size_t dense, one, other;
            size_t stands(size_t i) const { return i < dense ? one : other; } // for how many points of the mesh this one is there
        };
        virtual void onPlane(OnMesh&, const Sample&) const {}
    };
    static const Rule* ruleOf(BrushType brush); // null: PlaneKernel's formula, or none (takes())
    static bool takes(BrushType brush);         // brushes with a formula here
    // The stroke's dabs, close ones taken together. With the mesh and the points in reach (lay's), as the brush on the mesh has them: a sample of the points,
    // hidden ones too, goes along with the dabs and gives each its plane and the place the pen touches. Without: as the picture shows them (up to 7 % off in height).
    std::vector<OnMesh> onMesh(const Mesh* mesh, Scratch* scratch) const;
    // The points the stroke moves and by how much; `mesh` is as it was at begin(), with the strokes before this one on it.
    // On a Micro level these are the base's points, each taken where it is shown; the heights ride along.
    void lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves);
    // Finished strokes that are not on the mesh yet, one after the other, for a shader that moves the mesh's points as lay() will
    // (ScreenSculptWait.cpp). Empty: nothing to show before the mesh has it.
    struct Waiting {
        std::vector<glm::vec4> data;
        glm::vec3 lo{0.0f}, hi{0.0f}; // what the dabs reach, in the mesh's space
        float most = 0.0f;            // no point goes farther
    };
    // A dab as the five numbers the shaders take (render/DabShader.h). False: a brush whose formula they don't have.
    static bool packed(const OnMesh& dab, std::array<glm::vec4, 5>& out);
    static Waiting waiting(std::span<const ScreenSculpt* const> strokes);
    static void waitedMove(const Waiting& w, glm::vec3& at, glm::vec3& normal); // the shader's rule on the CPU
    void clear();

    // A stroke begun on others' picture finds its places where that picture has them: nearly where the mesh will, and at an outline they have moved up to a tenth
    // of the brush beside it. Once those strokes are on the mesh it is done again, all of it, as from a new picture (ScreenSculptAgain.cpp).
    using Cast = std::function<bool(const glm::vec3& from, const glm::vec3& way, glm::vec3& at)>; // the first of the mesh along a line of sight. Asked on all threads
    bool crosses() const; // on the view, something the strokes before it moved lies where its dabs look or reach, seen or not: else they hold as they are
    // This stroke anew, into `to`: `mesh` has the ones before it by now, `press` is what ground() would have got had it waited. False: it finds nothing there.
    bool again(ScreenSculpt& to, const Mesh& mesh, const Press& press, const Cast& cast) const;
    static std::vector<float> castDepth(const View& v, const Rect& box, const Cast& cast); // the view's depth buffer within `box`, elsewhere nothing
    struct Apart {
        float most = 0.0f; // in depth, in pixels
        size_t over = 0, oneOnly = 0, pixels = 0; // pixels more than one apart; that show the surface in one only; that show it at all
    };
    Apart apart(const ScreenSculpt& o) const; // two pictures of one view, as they are now

private:
    // What hangs together with the place under the pen: a dab over an overlap moves the sheet the pen is on, not both.
    struct Sheet {
        int n = 0;
        float from = 0.0f, inv = 0.0f;
        std::vector<glm::vec2> cells; // depth, share (0..1)
        float share(float dx, float dy, float z) const;
    };
    struct Laid {
        BrushType brush = BrushType::Standard;
        std::shared_ptr<const Rule> held;
        float x = 0, y = 0, r = 1, at = 0, invR = 1, focal = 0;
        float push = 0;                              // Standard
        float sign = 1, base = 0, sx = 0, sy = 0, pull = 0, deepest = 0; // Clay: the plane it fills up to, how much of the gap, and of how deep a one
        std::shared_ptr<const Sheet> sheet;
        float share = 1, ox = 0, oy = 0; // of a whole dab; from the sheet's middle to this one's
        OnMesh mesh; // the same dab on the mesh, its plane as the picture shows it
        float add(float dx, float dy, float z) const;
        float plane(float dx, float dy) const { return base + sx * dx + sy * dy; }
    };
    glm::vec3 inMesh(float x, float y, float z) const; // a place of the picture at a depth
    glm::vec3 toPicture(const glm::vec3& p) const; // pixels and depth
    bool settle(float& x, float& y, float r, const std::vector<float>* on = nullptr) const; // to the nearest place within r pixels that shows the surface (`on`: in that picture). False: none
    // Points of the mesh that go along with the dabs.
    struct Ground {
        std::vector<glm::vec3> pos, nrm, first, leans; // first: before the stroke (empty: nobody asked yet); leans: how fast the weights grow there
        std::vector<uint32_t> who;                     // their numbers
        std::vector<float> weights, notes, edges;
        size_t dense = 0, each = 1, thin = 1; // the first `dense` of them are one of `each`, all in a ball round the brush; the others one of `thin`
        glm::vec3 denseAt{0.0f};
        float denseRadius = 0.0f, denseBeside = 0.0f; // the ball; or, not 0: all in the view and this many pixels beside it
        // Those within `radius` of a place, in their order, and some around them: the same list for the dabs that follow (points outside it stand still
        // meanwhile). Not `keep`: a dab only shown, which leaves the list alone.
        const std::vector<uint32_t>& near(const glm::vec3& at, float radius, bool keep);
        std::vector<uint32_t> list, once;
        glm::vec3 listAt{0.0f};
        float listRadius = 0.0f; // 0: none yet
        // The picture as it was when they were taken: each pixel an exact place on the mesh. And every whole dab laid since, all strokes.
        std::vector<float> seen;
        std::vector<OnMesh> past;
        std::vector<std::shared_ptr<const Rule>> held; // (theirs, where a dab brought its own)
        std::vector<size_t> strokes;                   // where in `past` each stroke after the first begins
        bool masked = false;                           // some points are held back: which pixels are isn't known
        void know(const Mesh& mesh, const Weight& weight, bool edges); // of the points in `who`
        Rule::Sample sample() const { return {who, pos, nrm, weights, edges, dense, each, thin}; }
    };
    // `touched`: that place, where it is known.
    static size_t planeOn(Ground& g, OnMesh& d, bool keep = true, const glm::vec3* touched = nullptr); // the dab's plane and the place the pen touches, from how many points. 0: d stays as it is
    static glm::vec3 meanPlace(Ground& g, const OnMesh& d, bool keep); // the place the pen touches, from the points round its line of sight
    // A place on that line, its distance filtered from dab to dab as the brush on the mesh has it (PickSmoother): else each dab's depth follows the pore it hits.
    glm::vec3 steady(PickSmoother& s, const glm::vec3& at, float radius) const;
    // Where the pen at x, y touches the surface as the dabs have left it: the place of the first picture that they carry there. False: not found.
    // `start`: a place of the first picture to look from where it shows nothing at x, y.
    bool touches(float x, float y, float r, glm::vec3& at, const glm::vec2* start = nullptr) const;
    // Where a dab at x, y goes: there, or, beside the model, where the brush on the mesh finds its outline (pickNearCursor), as the dabs have left it. x, y: the
    // place on the picture then. `known`: `at` is where it touches. False: nothing within r.
    bool place(float& x, float& y, float r, glm::vec3& at, bool& known) const;
    bool allThere(const glm::vec3& center, float reach, float pixels) const; // every point of the mesh within reach goes along
    static void moveGround(Ground& g, const OnMesh& d);
    std::shared_ptr<Ground> ground_; // goes on from stroke to stroke; one that is finished doesn't look at it again
    float groundMs_[4] = {};
    double dabParts_[2][4] = {};
    std::optional<glm::vec3> told_; // Dab::touch
    int strokesOn_ = 1;
    bool planned_ = false;           // the dabs have their planes from it: for good, unless
    size_t scarce_ = 0;
    bool planned() const { return planned_ && scarce_ == 0; }
    std::shared_ptr<const Sheet> sheetUnder(float x, float y, float r, float at, bool clay) const;

    View v_;
    glm::mat4 back_{1.0f}; // from the view to the mesh
    bool ortho_ = false;
    float f_ = 1.0f, d0_ = 1.0f;
    std::vector<float> z0_, z_, moved_;
    std::vector<float> kept_, notes_; // notes_: Point::note of each pixel
    std::vector<float> before_, shown_; // on another stroke's picture: moved before this one, and in all
    size_t dabs_ = 0, beyond_ = 0;
    std::vector<Laid> laid_; // the stroke's dabs as the picture took them
    std::vector<Dab> asked_; // the whole ones as they were asked for, those that found nothing too
    std::vector<glm::vec4> others_; // what the dabs of the strokes before on this picture reach, in the mesh's space
    Rect around(const Dab& d) const;
    PickSmoother steady_;    // fed once by each whole dab
    void unshow(); // the share of the next dab off the picture again
    struct Running {
        bool down = false, showing = false;
        bool waits = false; // `next` is to be shown
        Dab last, next;     // where the pen was; the share of a dab it has begun
        double way = 0.0;  // since the last whole dab
        Rect box;          // of the share shown, and what was there before it:
        std::vector<float> z, moved, shown, kept, notes;
    } run_;
    std::string layLog_;
    Rect changed_;
};

} // namespace sf
