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

#include "core/MirrorPairs.h"
#include "core/Mesh.h"
#include "core/SculptKernel.h"
#include "core/Stroke.h"
#include "core/Precision.h"
#include "core/Symmetry.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdlib>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <span>
#include <unordered_map>
#include <vector>

namespace sf {

class LayAhead;

class MeshNow;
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
    // One dab of a Spray (window points: y down, `scale` of them a pixel): a whole one, beside the path, smaller and weaker by chance.
    static Dab sprayed(Dab d, const SprayDab& s, float scale);
    // Each point of a mesh and the one at its mirror image (core/MirrorPairs.h), without a tolerance of the caller's.
    using Twins = MirrorTwins;
    static std::shared_ptr<const Twins> twins(const Mesh& mesh, const SymCopy& copy) { return mirrorTwins(mesh, copy); }
    // The same from a copy of the mesh taken aside (another thread may then make it): `used`, not 0 for a point of a triangle; `stamp` as Twins::stamp.
    static std::shared_ptr<const Twins> twins(std::span<const glm::vec3> positions, std::span<const uint8_t> used, const SymCopy& copy, uint64_t stamp) {
        return mirrorTwins(positions, used, copy, stamp);
    }
    struct Scratch { // kept between strokes, so its memory is
        std::vector<uint32_t> reached; // the points in reach of the stroke
        bool apart = false;            // (tests: every dab by itself, however close)
        // What a mask or a brush option lets each point of the mesh move, 0..1, by its number; empty: all of it. Taken by every dab, so a point goes through
        // the dabs where it really is. The dabs' planes count a held point in full; one below 0 (hidden) isn't there at all: as with the brush on the mesh.
        std::span<const float> weights;
        // With a mirror image: the same for what the image does to a point, where that isn't as for the dabs themselves (a face covered from one side only);
        // empty: as `weights`. The images' planes know these.
        std::span<const float> imageWeights;
        const Twins* twins = nullptr; // with a mirror image: the mesh's. A stroke that needs them (needsTwins()) has to wait for them.
        std::function<bool()> stopped; // nobody wants the stroke any more: lay() ends soon after, with nothing (any thread asks, often)
    };
    struct Rect {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
        void add(const Rect& o);
    };

    // From the view's depth buffer (width x height, bottom row first, 1 = nothing). False: nothing to paint on.
    // `takes`: beside it, how much of a dab the surface at each pixel takes, 255 all, 0 masked; empty: all of it everywhere. For strokes that roam() only.
    bool begin(const View& v, std::span<const float> depth, std::span<const uint8_t> takes = {});
    bool beganOn(const View& v) const { return v.width == v_.width && v.height == v_.height && v.view == v_.view && v.proj == v_.proj; }
    bool sameStart(const ScreenSculpt& o) const { return beganOn(o.v_) && ortho_ == o.ortho_ && f_ == o.f_ && d0_ == o.d0_ && z0_ == o.z0_ && z_ == o.z_ && moved_ == o.moved_; } // (tests)
    // The next stroke, on the picture as `before` has left it (which it may be laying on the mesh meanwhile).
    void beginOn(const ScreenSculpt& before);
    // The same on a new drawing that has all those strokes in it, after begin() and roam(): their points, their dabs and their number go along.
    // False, and it goes by the drawing alone: that one has no points, or a stroke begun on it and taken back has moved them.
    // Another view too: the points are the model's. `brush`: of the press; too few points under it, and it is false (not where the stroke before had too few already).
    bool goesOnFrom(const ScreenSculpt& before, const Dab* brush = nullptr);
    // The stroke goes by the brush's own formula in the picture too, as on the mesh: its points leave their pixels. The card draws them, from takeNews();
    // here only a thin grid goes along, for the pen's place and the surface's lean, so moved() stays 0. After begin() or beginOn(), before the first dab;
    // a stroke begun on one that roams has to roam as well.
    void roam();
    // ... and the stroke has a mirror image: each dab moves a point by what it does there and by the image, in `copy`, of what it does at the point's image, both
    // from the same place. Before ground(); points taken without this image (or its twins) are given up: ground() again. False (and no image): `copy` isn't its own inverse, as a mirror is.
    bool mirror(const SymCopy& copy);
    static bool mirrors(const SymCopy& copy); // one mirror plane: what mirror() takes
    const SymCopy* image() const { return twice_ ? &copy_ : nullptr; } // this one's own
    // After begin(): one of `each` points of the mesh (rounded down to a power of two), all over it, goes along with this stroke's dabs and those of the strokes
    // begun on this picture. Each dab has its plane from them as the pen draws, and lay() takes those very dabs: the same ones however late it comes.
    // `brush`: more of them in all the view shows (or, where those are too many, round this place), if it needs them for its plane. `weight`: of a point, by its
    // number, what Scratch::weights has for it at lay(); asked on all threads, for these points and the ones beside them only; empty: 1. `edges`: for a rule
    // that asks for them. `shown`: where a point is drawn and its normal, if not where it lies. On a Micro level the points are the base's, each where it is shown.
    // With an image each side has a plane of its own, from its own points, as many on both sides (`imageWeight` as Scratch::imageWeights). `twins`, the mesh's:
    // two of them go along together, so where the model is its own mirror image the two planes are one, to the bit. Not there yet: don't wait for them here. The
    // picture goes by what planes there are, and lay() makes the stroke's anew, with the twins (needsTwins()).
    using Weight = std::function<float(uint32_t)>;
    // Those of them all over the mesh, read before the press, a part at a time while nothing else is done (on a heavy mesh they take longer than a press may).
    // They hold for the mesh as it stood (Mesh::changeStamp, and a Micro level's heights by their own number): if it has changed, ground() reads them all again; what is missing it reads itself.
    struct Taken {
        std::vector<uint32_t> who;
        std::vector<glm::vec3> pos, nrm;
        // Over a mask or hidden faces: what each of them may move (PictureWeights::of) and how fast that grows there. At the press it took 26 ms on 28M. Whoever
        // hands this to ground() has that very weight in its Press, or none.
        std::vector<float> weights;
        std::vector<glm::vec3> leans;
        size_t each = 0, points = 0;
        uint64_t stamp = 0;  // of which mesh
        uint64_t faces = 0;  // ... and of which hidden faces
        bool held = false;   // it has a mask or hidden faces
        uint64_t heights = 0; // and of which heights on it (MicroMesh::revision; 0: no Micro level)
        bool parted = false; // some of them are of no triangle
        // Room for what the first dab writes down of all of them (Ground::was, wasNrm, first): written to once here, so that the press doesn't wait for the
        // system to hand it over page by page (36 bytes a point). Only room: nothing in it is ever read.
        std::vector<glm::vec3> room[3];
        bool makeRoom(size_t more); // for that many more. True: that was all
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
        std::shared_ptr<const Twins> twins;
        Weight imageWeight;
        // What holds a point back that is dear to ask (a covered face of another shell, ScreenSculptCover.h): below 0, it isn't there. Asked when a dab first comes
        // near the point, once. The mesh must stand still: a stroke begun on this picture doesn't ask any more, keeps the answers and is doubted().
        Weight atReach;
        Weight imageAtReach; // ... the same for the mirror image, asked where that comes near: as imageWeight is to weight, by its own eye. Needs an image.
    };
    // `of` (below 0: not there) asked once a point, whoever asks: the planes' points and the pen's ray share the answers. A point's own asker one at a time.
    static Weight askedOnce(Weight of, size_t points);
    // The order a plane's sums go in, to the bit, for points of the set of one in 2^level of a mesh of n: by point number; where the rows of 2^level are few, row by row
    // and within one its own point before its halves'. (`room`, `other`: anything, for the next time too.)
    static void inOrder(std::vector<uint32_t>& points, uint32_t level, size_t n, std::vector<uint64_t>& room, std::vector<uint64_t>& other);
    void ground(const Mesh& mesh, const Press& press, Taken* taken = nullptr) {
        pairs_ = press.twins;
        ground(mesh, press.each, press.brush ? &*press.brush : nullptr, press.weight, press.edges, press.shown, taken, press.twins.get(), press.imageWeight);
        pairs_.reset();
        if (press.atReach || press.imageAtReach) askAtReach(press.atReach, press.imageAtReach, mesh.vertexCount());
    }
    void ground(const Mesh& mesh, size_t each, const Dab* brush = nullptr, const Weight& weight = {}, bool edges = false,
                const std::function<void(uint32_t, glm::vec3&, glm::vec3&)>& shown = {}, Taken* taken = nullptr, // `taken`: used up
                const Twins* twins = nullptr, const Weight& imageWeight = {});
    // Which of its points another shell covers, asked anew for this picture's view: after goesOnFrom() a turned one, whose strokes before may be going onto the mesh.
    // So neither the mesh nor its tree is asked: what lies in front, the new drawing says (THAT something is nearer) and the points, where the waiting dabs have them, in cells a few points wide (WHOSE it is).
    // `shells`: each mesh point's; `lift`: so much nearer the eye is another surface; `held`: a point's weight without any cover; `image`: the mirrored side's eye.
    struct Covering {
        size_t looked = 0; // points looked at for all of it: its price
        size_t covered = 0, back = 0, unknown = 0; // back: covered in the old view and not here; unknown: far outside the view, or no point near what the drawing shows in front: not covered
    };
    Covering coverAnew(std::span<const uint32_t> shells, float lift, const Weight& held, const View* image = nullptr);
    std::vector<std::pair<uint32_t, bool>> whatIsCovered(bool image = false) const; // of the points: number, covered or not, from the image's eye (tests)
    size_t pointsUnder(const Dab& d, const ScreenSculpt& of) const; // how many points of that stroke's lie under this brush on this picture (all are looked at: for the log)
    static constexpr size_t kLeast = 1500, kLeastTurned = 64; // points for a dab's plane: fewer, and it is up to 2 px off; on another view: fewer, and the drawing alone does better
    // For a stroke that goes on where this one is: on a view the points were taken along to, as few do for every stroke as did for the first one there.
    size_t least() const { return ground_ && ground_->turned ? kLeastTurned : kLeast; }
    bool grounded(const Dab& d, size_t least = kLeast) const; // so many of them under this brush for its plane (and its image's), or all there are there
    size_t groundPoints() const { return ground_ ? ground_->pos.size() : 0; }
    // What ground() took, in ms since it began: the points all over, the denser ones, those of no triangle, the end.
    const float* groundMs() const { return groundMs_; }
    // The denser ones by piece, each on its own: whether the thin ones are enough, counting them, the walk, the list, those outside it, the room, filled.
    const float* denserMs() const { return denserMs_; }
    int strokesOn() const { return strokesOn_; } // on one drawn picture, with this one (beginOn)
    // What the dabs of this stroke took so far, in ms: finding the pen's place, the plane from the points, moving the points, the picture. The whole ones; those
    // only shown.
    const double* dabParts(bool shown) const { return dabParts_[shown]; }
    size_t groundBytes() const;
    static inline size_t kEnough = 16000; // of a plane, under the brush (tests: another)
    // Crease twice as many: with 16,000, seven strokes each a sixth of a pixel aside turned a hair more triangles over than today's seven do (raised, a
    // quarter of the model's radius); with 32,000, and with all of them, they don't.
    static size_t enoughFor(BrushType brush) { return brush == BrushType::Crease ? 2 * kEnough : kEnough; }
    size_t scarce() const { return scarce_; } // dabs of this stroke with too few of those points for a plane though the mesh has more there: lay() then takes
                                              // the planes of the whole stroke from the mesh
    bool needsTwins() const { return twice_ && planned_ && !planned(); } // lay() makes the planes, both sides', and wants Scratch::twins for it
    // lay() takes the dabs where they stand: what lies outside every one of them now, none of them reaches. False: it finds their places on the mesh, up to kOff aside.
    bool stand() const { return planned(); }
    bool shows(float x, float y) const; // the surface, at this pixel, as the dabs have left it: raised past the outline, or gone where it was carved in
    // (shows() and unseen() are asked on the main thread only: const as they are, they lay and fill a grid, and nothing guards it.)
    // It was there at this pixel when the picture was drawn, and the dabs have moved it away: what lay behind it, which nobody has seen, may be there now or not. Only the mesh knows.
    bool unseen(float x, float y) const;
    // Lays one dab: where the pen is, or, off the surface but the brush still over it, at the nearest place it shows. False: nothing there.
    bool dab(const Dab& d);
    // A stamp (Drag Stamp, Slide Stamp): shown, in place of the one before, and nothing of it kept till place(), which lays it as one dab. lift() takes it off.
    void hold(const Dab& d);
    bool place(); // false: none held, or no surface under it
    // The pen has come here. Dab::share: the way since the last call, 1 = the brush's usual spacing (at the press: whatever). Dabs are laid where that way
    // makes a whole one, at one place however fast the pen is or how often it reports; what it has gone since shows on the picture, from takeChanged() on, as
    // that share of the next dab, and counts for nothing else. False: no surface under the brush.
    bool pen(const Dab& d);
    void lift(); // the pen is up: the share it had begun goes, as the brush on the mesh lays none there
    // How far each pixel has moved toward the eye since begin(), all the strokes since then together, in pixels of depth.
    std::span<const float> moved() const { return shown_.empty() ? moved_ : shown_; }
    std::span<const float> depths() const { return z_; } // the picture as it is now, kBackground where it shows nothing (after roam(): as it began)
    // Clay only, and not after roam() (else empty): how much of each pixel's depth below Clay's plane this stroke's dabs have left, 1 = untouched. What lies
    // hidden under the pixel is drawn to the plane by the same share.
    std::span<const float> kept() const { return kept_; }
    void holdShown(bool held) { run_.held = held; } // while the caller has dabs waiting, the dab only begun is not shown
    Rect takeChanged(); // the pixels moved since the last call (after roam(): those that left or came)
    float pixelsPerDepth() const { return f_; }
    bool orthographic() const { return ortho_; }
    float height() const { return float(v_.height); } // pixels
    size_t pixels() const { return z_.size(); }
    size_t dabs() const { return dabs_; }
    size_t keptDeep() const { return keptDeep_; } // lay(): points a Clay dab found far below its plane, so they kept that place (Point::from; tests)
    bool inPairs() const { return inPairs_; } // lay(): of two twins one was reckoned for both, and no dab had two planes (ScreenSculptPairs.h; tests)
    size_t beyond() const { return beyond_; } // lay(): points it left alone because their way was no number; must be 0
    const std::string& layLog() const { return layLog_; } // what lay() spent its time on

    // A dab in the mesh's space. A point x takes them in order: x += share * kernel.offsetWith(x, falloff there). All there is to know about a stroke.
    static constexpr uint32_t kNoPoint = ~0u;
    // What a dab moves: a point of the mesh on its way through the stroke, or the place a pixel of the picture shows.
    struct Point {
        glm::vec3 x{0.0f};                   // where it is now
        // Clay's memory, as today's brush has it: the place where a dab of this stroke first found the point far below its plane (PlaneKernel::byStart),
        // kept from then on; until then none (not a number: byStart() of it is 0). OnMesh::remember() sets it, and nothing else.
        // For a brush with a Rule it is the place as the stroke began, set by the same function at the first dab that asks.
        glm::vec3 from{std::numeric_limits<float>::quiet_NaN()};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};  // the surface's there. For a Rule with `normals` it goes along with the dabs (a pixel's: before the stroke); else before the stroke
        float weight = 1.0f;                 // of every dab's move (Scratch::weights)
        uint32_t index = kNoPoint;           // the mesh's point; kNoPoint: a pixel's
        mutable float note = 0.0f;           // for a Rule that `remembers`: its own, from dab to dab through the stroke, 0 at first
        bool parted = false;                 // on its way a dab with two planes (OnMesh::twoPlanes) reached it or its image: its twin's way is another (ScreenSculptPairs.h)
    };
    struct OnMesh {
        PlaneKernel kernel;
        float share = 1.0f;
        const Rule* rule = nullptr; // a brush PlaneKernel has no formula for
        glm::vec3 up{0.0f, 1.0f, 0.0f}; // the screen's (DabParams::alphaUp): how a tip that isn't round lies
        // With an image, where the ground there is another than here: the image's own plane, seen from the pen's side (mirrored); `alone`: no ground there, no image.
        bool uneven = false, alone = false;
        glm::vec3 otherNormal{0.0f}, otherCenter{0.0f};
        OnMesh other() const { // the dab with that plane
            OnMesh d = *this;
            d.kernel.areaNormal = otherNormal, d.kernel.areaCenter = otherCenter, d.farBehind = otherFarBehind;
            return d;
        }
        // The image does something else than the dab: it has no ground, or a plane that is another by more than what the numbers round.
        bool twoPlanes() const {
            if (alone || !uneven) return alone;
            constexpr float kSame = 1.0e-4f; // (of a normal, and of the radius)
            const glm::vec3 n = otherNormal - kernel.areaNormal, c = otherCenter - kernel.areaCenter;
            const float r = kSame * kernel.r;
            return !(glm::dot(n, n) <= kSame * kSame && glm::dot(c, c) <= r * r && std::abs(otherFarBehind - farBehind) <= r);
        }
        float reach() const;
        glm::vec4 own{0.0f};              // for the rule: what it found out about this dab in onPlane()
        // Where its centre came from (logs and tests): a pixel of the first picture carried through the dabs since, the mean of the points round the line of sight,
        // or nothing but the picture.
        enum class From : uint8_t { Picture, Pixel, Mean, Asked } from = From::Picture;
        glm::vec3 ray{0.0f, 0.0f, -1.0f}; // the pen's line of sight there (kernel.viewDir is the camera's, as on the mesh)
        float full = 0.0f; // the brush's Size there, in the model's units: how far the pen's place may jump between dabs (PickSmoother), whatever this dab's size
        glm::vec3 side{1.0f, 0.0f, 0.0f}; // (tests: how far the normals under it hold together, how far behind the far side lies in radii, how far the plane took the facing side's)
        // The dab's mirror image: what it does to a point is what the dab does to that point's image in `copy`, turned back. (One mirror: its own inverse.)
        struct Image {
            const SymCopy* copy = nullptr;
            float weight = 1.0f;    // Point::weight, for the image
            glm::vec3 leans{0.0f};  // as in take()
        };
        // Both sides' moves as one sum from the same place, so a point and its image get the same bits and one on the plane stays on it.
        bool offset(const Point& p, const Image* image, glm::vec3& by) const;
        bool offset(const Point& p, glm::vec3& by) const; // its move of p, its share and p's weight taken. False: outside the dab, or p is held
        // Before a dab moves a point: Point::from, set if the dab (or its image's) finds it far below its plane and it keeps no place yet. take() and carry()
        // do it; whoever keeps points between dabs keeps `from` with them.
        void remember(Point& p, const Image* image = nullptr) const;
        static inline bool tryKeep = true; // (measuring only) Clay's memory. Today's brush has none on a Micro level
        // p goes through it, its normal too if wanted. `leans`: how p's weight grows from point to point: a mask's edge leaves a slope.
        bool take(Point& p, bool normals, const glm::vec3& leans = glm::vec3(0.0f), const Image* image = nullptr) const;
        // The same with its normal, the quick way where the brush has one; `kexp` = 2^(2 focal).
        bool carry(Point& p, float kexp, const glm::vec3& leans = glm::vec3(0.0f), const Image* image = nullptr) const;
        // On a sheet, how far behind the near wall the far one lies, by as much as the plane took the facing side's: Clay, which pulls to a plane, would
        // bring both walls onto one; it takes a far point's height from that much further forward. 0 on a thick body.
        float farBehind = 0.0f;
        float sheet = 0.0f; // (tests: how much of a sheet the two sides make, whatever 'held' says)
        float otherFarBehind = 0.0f; // (the image's, on its own plane)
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
    // After roam(): every stroke since begin(), this one last, and each one's dabs in order. A point of the picture (start(), place()) takes them one after the
    // other (OnMesh::offset), Point::from being where it lay as that stroke began, its note 0 there.
    struct Stroke {
        std::vector<OnMesh> dabs;
        std::vector<std::shared_ptr<const Rule>> held; // the dabs' own rules, kept for as long as this is
        bool twice = false;
        SymCopy copy;
    };
    std::vector<Stroke> strokes() const;
    // (tests) How many points this stroke has at hand are not, to the bit, what the dabs of strokes() make of them from the start: place or direction.
    size_t gridOff() const;
    bool handedGrid() const; // (tests) this stroke's grid is the one the stroke before left
    // What a frame has to draw: the dabs since the last call, in order. With `twice` each moves a point by offset(p, image, ...): its own move and its image's,
    // both from where the point lay before this dab.
    struct News {
        std::vector<OnMesh> dabs;
        std::vector<std::shared_ptr<const Rule>> held; // the dabs' own rules, kept for as long as this is
        bool twice = false;
        SymCopy copy;
        std::vector<OnMesh> showing; // none or one: the share of the next dab the pen has gone so far (pen()). In place of the last call's, over all the dabs, and never kept
        Rect over[2];                // ... and its pixels, as `points`
        Rect points[2];     // the start picture's pixels whose points they can move: by the dabs, and by their images; the two may overlap
        float aside = 0.0f; // the farthest any point has gone across the picture since the start, pixels, with the share shown now
    };
    News takeNews();
    std::span<const float> start() const { return z0_; }                       // the depths they began on, kBackground where nothing is
    glm::vec3 place(float x, float y, float z) const { return inMesh(x, y, z); } // a place of the picture on the model
    // The stroke's dabs, close ones taken together. With the mesh and the points in reach (lay's), as the brush on the mesh has them: a sample of the points,
    // hidden ones too, goes along with the dabs and gives each its plane and the place the pen touches. Without: as the picture shows them (up to 7 % off in height).
    std::vector<OnMesh> onMesh(const Mesh* mesh, Scratch* scratch) const;
    std::vector<OnMesh> settled(size_t from) const; // while stand(): its whole dabs from number `from` on (pen(): not the one begun)
    // The points the stroke moves and by how much; `mesh` is as it was at begin(), with the strokes before this one on it.
    // On a Micro level these are the base's points, each taken where it is shown; the heights ride along, and nothing can be taken ahead.
    // `ahead`: what has taken this stroke's first dabs already, with the same weights (ScreenSculptAhead.h); the rest go the same way. The same, to the bit.
    void lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves, LayAhead* ahead = nullptr);
    // Finished strokes that are not on the mesh yet, one after the other, for a shader that moves the mesh's points as lay() will
    // (ScreenSculptWait.cpp). Empty: nothing to show before the mesh has it.
    struct Waiting {
        std::vector<glm::vec4> data;
        glm::vec3 lo{0.0f}, hi{0.0f}; // what the dabs reach, in the mesh's space
        float most = 0.0f;            // no point goes farther
        size_t left = 0;              // strokes that are not in it: the shader doesn't have their brush's formula
    };
    // A dab as the five numbers the shaders take (render/DabShader.h). False: a brush whose formula they don't have. With `copy` the dab's mirror
    // image, which is a dab too, on the other side (the formula knows no left and right); kImage in the last one's y says so: it goes from where its
    // dab went from, not on top of it.
    static constexpr float kImage = 8.0f, kNextStroke = 16.0f; // on the power there: 1, 2 or 4
    static bool packed(const OnMesh& dab, std::array<glm::vec4, 5>& out, const SymCopy* copy = nullptr);
    static Waiting waiting(std::span<const ScreenSculpt* const> strokes);
    static void waitedMove(const Waiting& w, glm::vec3& at, glm::vec3& normal); // the shader's rule on the CPU
    void clear();
    // Room for a picture of so many pixels, before there is one: a part of it each call, true once all of it is there. Not while this one is a picture.
    bool reserve(size_t pixels);

    // The pen's place from the mesh itself, as the brush on the mesh gets it: asked when a dab's turn comes, with the dabs before it told (app/PicturePick.h). Without
    // one, or with an image of its own, the picture and its points say where: pixels off beside an outline.
    struct Picked {
        glm::vec3 at{0.0f};
        float radius = 0.0f; // in the mesh's space, the pen's pressure in it
    };
    // (tests) What the last gather() took through the dabs, and how many of those it found in reach.
    struct Gathered {
        size_t asked = 0, reached = 0;
        size_t walks = 0, lists = 0; // since the stroke began: walks through the model's boxes, and lists made from them
        size_t sets = 0;             // ... and times a set's own points were gone through instead, or beside a walk of the rim alone
    };
    Gathered gathered() const { return gathered_; }
    static inline bool walkAnew = false; // tests: a walk of its own for every list
    static inline bool bySets = true;    // tests: false, every point by the walk
    static bool inSet(uint32_t v, uint32_t step, size_t n);      // (tests) whether point v of n is in the set of that step
    static bool walkBrings(uint32_t v, uint32_t step, size_t n); // ... and whether a walk for that set brings it
    static void setNames(uint32_t step, size_t n, uint64_t row, const std::function<void(uint32_t)>& one); // ... and what going through the set brings, from that row on
    static inline std::vector<std::vector<uint32_t>>* heard = nullptr; // tests: of every gather() the list, those of it looked at, and those under the brush
    class Picker {
    public:
        virtual ~Picker() = default;
        virtual bool holds() const = 0; // what it borrowed is as it was: asked before each pick, and it is let go of for good if not
        virtual bool pick(const Dab& asked, bool shown, Picked& out) = 0; // `shown`: only shown until the next, nothing may be kept of it. False: no dab
        virtual void laid(const OnMesh& dab) = 0;                         // a whole dab, once, in order
        virtual void mirrored(const SymCopy& copy) = 0; // the dabs laid have this image (mirror()); told before each
        // The points a dab's plane is made of, for a brush too small for those that go along: every point that may lie in this ball as the dabs so far leave the
        // mesh (more may come along, none may be missing) and that `keep` takes, each once, in no order; how far one that lies there now may have started from outside; and a point as those dabs leave it.
        // `known`: who asks has those that started nearer than this already, so they may be left out (0: none).
        virtual void within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, float known = 0.0f) = 0;
        virtual float moved(const glm::vec3& centre, float radius, size_t since = 0) const = 0; // (only by the dabs told from number `since` on)
        virtual size_t dabsLaid() const = 0;                                                       // (how many dabs laid() has had)
        struct Stands {
            glm::vec3 x{0.0f}, normal{0.0f}, lean{0.0f}; // lean: how fast the weights grow there
            float weight = 1.0f;                         // below 0: not there. Asked once a point and stroke
            float otherWeight = 1.0f;                    // the same two for a mirrored stroke's image (Press::imageWeight, imageAtReach)
            glm::vec3 otherLean{0.0f};
        };
        virtual Stands point(uint32_t v) = 0; // (this and place(): on several threads at once, each for points of its own, once ask() has had them)
        virtual glm::vec3 place(uint32_t v) = 0; // its x alone
        // These are next, each once: made ready on all threads, their normals only where they are within `radius` of `centre` now.
        virtual void ask(std::span<const uint32_t> points, const glm::vec3& centre, float radius) = 0;
        virtual void normals(std::span<const uint32_t> points, glm::vec3* out) = 0; // of these, as point() has them, and nothing else of them
        virtual bool weighs() const = 0; // some point's weight may be another than 1
    };
    bool picks() const { return picker_ != nullptr; }
    // The mesh while strokes before this one go onto it (ScreenSculptNow.h), for the places at an edge of a stroke begun on another's picture. After beginOn().
    void withMesh(std::shared_ptr<MeshNow> now) { now_ = std::move(now); }
    size_t atEdges() const { return atEdges_; } // how many dabs, shown ones too, asked it
    double atEdgeMs() const { return atEdgeMs_; }     // ... what looking took in all, and at most for one
    double atEdgeMost() const { return atEdgeMost_; }
    // The cells an edge is looked up in, made as they are first needed: how often, ms at most, how many of the points that go along (`along`) and of coarse surfaces are in them; and of which kind (their
    // spacing in pixels) too few were there to stand kFine pixels apart (0: of none).
    struct EdgeCells {
        size_t times = 0, along = 0, looked = 0, sparse = 0;
        double most = 0.0;
        float shortOf = 0.0f;
        int64_t wides = 0; // what every point looked at said of how far its surface's lie apart, added up (tests: the same whether a waiting stroke is on the mesh yet or not)
    };
    const EdgeCells& edgeCells() const { return edgeCells_; }
    static inline bool kEveryDab = false; // tests: at an edge a point goes through every waiting dab, also those that can't touch it
    void pickWith(std::shared_ptr<Picker> picker) { if (!(picker_ = std::move(picker))) later_ = nullptr; asking_ = {}; } // after begin(); null: what it borrows is another's from here on

    // A stroke begun on others' picture finds its places where that picture has them: nearly where the mesh will, and at an outline they have moved up to a tenth
    // of the brush beside it. Once those strokes are on the mesh it is done again, all of it, as from a new picture (ScreenSculptAgain.cpp).
    using Cast = std::function<bool(const glm::vec3& from, const glm::vec3& way, glm::vec3& at)>; // the first of the mesh along a line of sight. Asked on all threads
    // The stroke stands on less than the mesh knows (a press that couldn't ask it, a dab with too few points for its plane): whatever crosses() says, it is done again before it is laid.
    void doubt() { doubted_ = true; }
    // After beginOn(), before the first dab: on by the drawing alone, and done again at the lay.
    void withoutPoints() { ground_.reset(), doubt(); }
    // So is every stroke begun on others' picture, near them or not: with no mesh to ask, its planes are made of normals carried along with the dabs, which drift.
    bool doubted() const { return doubted_ || strokesOn_ > 1; }
    // What the picker borrowed changed under this stroke, and it let go: the dabs after that have the picture's places. (doubted() too, but that has other reasons.)
    bool letGo() const { return letGo_; }
private:
    struct Ground;
public:
    // The points of a standing picture whose first stroke asked the mesh for its own: taken once by the thread that lays, for the presses to come. One owner at a
    // time: made, sent through the strokes in order, then given whole to a stroke that begins.
    class Points {
    public:
        explicit operator bool() const { return ground_ != nullptr; }
        int strokes() const { return strokes_; } // how many of the picture's strokes they have been through
    private:
        friend class ScreenSculpt;
        std::shared_ptr<Ground> ground_;
        int strokes_ = 0;
    };
    // The mesh with the strokes before this one on it. Looks at nothing that a stroke begun on this one changes. Empty: with an image (its twins aren't here).
    Points pointsNow(const Mesh& mesh, const Press& press) const;
    // On through this stroke's dabs; `number`: its place on the picture (one done again counts from 1 itself). False: not the next one.
    bool through(Points& points, int number) const;
    // After beginOn(), before the first dab: these instead of the few it has. False, and nothing changed: not up to this stroke, or too few for `brush`.
    bool goOnWith(Points& points, const Dab& brush);
    bool thinned() const { return ground_ && ground_->few; } // too few points for the brush of the press: a stroke begun on it is doubted
    bool asks() const { return asking_.mesh != nullptr; } // the points of its planes are asked as the pen comes near them
    bool crosses(size_t from = 0) const; // on the view, something the strokes before it moved lies where its dabs (asked for from number `from` on) look or reach, seen or not: else they hold as they are
    // This stroke anew, into `to`: `mesh` has the ones before it by now, `press` is what ground() would have got had it waited. It roams and has an image if this
    // one does. Nothing: it finds no surface there; Wrong: `to` lacks something this one has. After either, keep this one.
    enum class Again : uint8_t { Done, Nothing, Wrong };
    Again again(ScreenSculpt& to, const Mesh& mesh, const Press& press, const Cast& cast, std::shared_ptr<Picker> picker = nullptr, const std::function<bool()>& stopped = {}) const;
    // The same a few dabs at a time, on another thread while the pen still draws this one: how `to` begins, taken from this stroke now; then each asked() to `to`.dab().
    // As again() to the bit while `to` stands (stand()); if it no longer does, again() has the word.
    struct Anew {
        View view;
        bool roams = false, grounded = false, takes = false, twice = false;
        SymCopy copy;
        Again begin(ScreenSculpt& to, const std::vector<Dab>& first, const Mesh& mesh, const Press& press, const Cast& cast, std::shared_ptr<Picker> picker) const;
    };
    Anew anew() const { return {v_, roams_, ground_ != nullptr || doubted_, bool(takes_), twice_, copy_}; }
    // A stroke done again asks the mesh for its places and planes, and has no picture drawn for it until something does need one: a dab with too few points for its
    // plane, or none that the mesh says where it is. drew(): that came (or the press itself needed it). draw(): now, for whoever wants to look at it; before the mesh moves.
    bool drew() const { return drew_; }
    static inline bool kDrawAtOnce = false; // tests: the whole picture before the first dab
    void draw();
    size_t askedFor() const { return asked_.size(); } // whole dabs so far, those that found nothing too
    std::vector<Dab> askedFrom(size_t from) const { return {asked_.begin() + std::ptrdiff_t(std::min(from, asked_.size())), asked_.end()}; }
    static std::vector<float> castDepth(const View& v, const Rect& box, const Cast& cast); // the view's depth buffer within `box`, elsewhere nothing
    struct Apart {
        float most = 0.0f; // in depth, in pixels
        size_t over = 0, oneOnly = 0, pixels = 0; // pixels more than one apart; that show the surface in one only; that show it at all
    };
    Apart apart(const ScreenSculpt& o) const; // two pictures of one view, as they are now; of one that again() has made, the part it looked at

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
    struct Asked { // Press::atReach and its answers, the stroke's, by the point's number
        Weight of, ofImage; // empty: not asked, or not any more
        // 0: not yet, 1: there, 2: not. calloc's: pages are made as they are met, so the press pays nothing for a long list. One ask() at a time.
        using Answers = std::unique_ptr<uint8_t[], void (*)(void*)>;
        Answers by{nullptr, &std::free}, byImage{nullptr, &std::free};
    };
    void askAtReach(const Weight& of, const Weight& ofImage, size_t points);
    struct Ground {
        std::vector<glm::vec3> pos, nrm, first, leans; // first: before the stroke (empty: nobody asked yet); leans: how fast the weights grow there
        std::vector<uint32_t> who;                     // their numbers
        std::vector<glm::vec3> was, wasNrm;            // pos and nrm as the stroke's start found them; empty: no dab has moved any yet
        std::vector<float> weights, notes, edges;
        size_t of = 0;                        // the mesh's points
        size_t dense = 0, each = 1, thin = 1; // the first `dense` of them are one of `each`, all in a ball round the brush; the others one of `thin`
        glm::vec3 denseAt{0.0f};
        float denseRadius = 0.0f, denseBeside = 0.0f; // the ball; or, not 0: all in the view and this many pixels beside it
        bool sampled = false; // taken at the lay, a few thousand a dab, not the pen's own: there planeOn() keeps the thin-sheet side rule for every brush but Clay
        // With an image: the dense ones are also those whose image lies there. `sides`: a plane for each side; `twin`: each point's on the other side, itself where it
        // has none (empty: nobody has looked), always both dense or both not; `others`: the image's weights, where they are others.
        bool sides = false, twice = false;
        SymCopy copy;
        std::vector<uint32_t> twin;
        std::vector<float> others;
        std::vector<glm::vec3> otherLeans;
        bool kept(size_t i, uint32_t step) const; // one of those a plane is made of at that step: by its number, a pair of twins by the lower one's
        bool gone(size_t i) const { return !weights.empty() && weights[i] < 0.0f; }
        bool goneThere(size_t i) const { return others.empty() ? gone(i) : others[i] < 0.0f; }
        // Those within `radius` of a place, in their order, and some around them: the same list for the dabs that follow (points outside it stand still
        // meanwhile). With an image those near the place's image too, and never a point without its twin. Not `keep`: a dab only shown, which leaves the list alone.
        const std::vector<uint32_t>& near(const glm::vec3& at, float radius, bool keep);
        // Those of `in` (indices here) within `radius` of the place are asked about if they haven't been, and are gone if they aren't there; those whose image lies
        // there the same for the image. (A point is moved by a side only where that side comes near it.)
        void ask(std::span<const uint32_t> in, const glm::vec3& at, float radius);
        std::shared_ptr<Asked> asked; // null: nothing to ask
        std::vector<uint32_t> list, once;
        glm::vec3 listAt{0.0f};
        float listRadius = 0.0f; // 0: none yet
        // The picture as it was when they were taken: each pixel an exact place on the mesh. And every whole dab laid since, all strokes.
        std::vector<float> seen;
        struct ByPixel { // some of the points by where they were on the picture when somebody first looked for an edge (ScreenSculptNow.cpp)
            size_t points = 0, past = 0; // of how many, and after so many dabs
            float shifted = 0.0f; // Ground's then
            int wide = 0, high = 0;
            std::vector<uint32_t> from, who;
            // The same of the coarse surfaces (MeshNow::sparse), which the points say too little of: in the same cells, and where the dabs had left them then.
            std::vector<uint32_t> sparseFrom, sparse; // (numbers of the mesh)
            std::vector<glm::vec3> sparseAt;
        };
        std::unique_ptr<ByPixel> byPixel;
        struct Corners { // the mesh's own points asked for at an edge, where the dabs so far leave them
            struct Corner {
                Point p;
                size_t done = 0; // dabs in `past` it has been through, or that are on the mesh
                bool turned = false;
            };
            int strokes = 0; // that many were on the mesh when they were asked
            std::unordered_map<uint32_t, Corner> of;
            std::unordered_map<uint32_t, Corner> beside; // the same for those asked only how far they are from their neighbour: held or not as they are themselves
        };
        std::unique_ptr<Corners> corners;
        float shifted = 0.0f; // no point has gone farther through all dabs since they were taken: each dab's longest move, added up
        std::vector<OnMesh> past;
        size_t drawn = 0; // so many of them are in `seen` already (goesOnFrom)
        std::vector<std::shared_ptr<const Rule>> held; // (theirs, where a dab brought its own)
        std::vector<std::shared_ptr<const SymCopy>> images; // beside `past`: where each one's image goes; null: it has none
        std::vector<size_t> strokes;                   // where in `past` each stroke after the first begins
        bool turned = false;                           // taken along to another view than the press's (goesOnFrom)
        bool few = false;                              // too few for the brush of the press, whose stroke asked the mesh for more
        bool masked = false;                           // some points are held back: which pixels are isn't known
        void know(const Mesh& mesh, const Weight& weight, bool edges, const Weight& imageWeight = {}); // of the points in `who`
        Rule::Sample sample() const { return {who, pos, nrm, weights, edges, dense, each, thin}; }
    };
    // The dab's plane and the place the pen touches (`touched`: that place, where it is known), from how many points (`there`: the image's plane). 0: d stays as it is.
    static size_t planeOn(Ground& g, OnMesh& d, bool keep = true, const glm::vec3* touched = nullptr, size_t* there = nullptr, uint32_t step = 0);
    // How many planeOn() with the same would have, the fewer of the two sides': no normal is asked and no plane made.
    static size_t countOn(Ground& g, const OnMesh& d, bool keep, const glm::vec3& center, uint32_t step);
    static glm::vec3 meanPlace(Ground& g, const OnMesh& d, bool keep); // the place the pen touches, from the points round its line of sight
    // A place on that line, its distance filtered from dab to dab as the brush on the mesh has it (PickSmoother): else each dab's depth follows the pore it hits.
    glm::vec3 steady(PickSmoother& s, const glm::vec3& at, float radius) const;
    // Where the pen at x, y touches the surface as the dabs have left it: the place of the first picture that they carry there. False: not found.
    // `start`: a place of the first picture to look from where it shows nothing at x, y.
    bool touches(float x, float y, float r, glm::vec3& at, const glm::vec2* start = nullptr) const;
    // Where a dab at x, y goes: there, or, beside the model, where the brush on the mesh finds its outline (pickNearCursor), as the dabs have left it. x, y: the
    // place on the picture then. `known`: `at` is where it touches. False: nothing within r.
    bool place(float& x, float& y, float r, glm::vec3& at, bool& known) const;
    // The same of the mesh itself, where touches() can't tell: `found` (its place; null: none) has another surface beside it. No: not asked, it stands.
    enum class Edge : uint8_t { No, Met, Nothing };
    struct AtEdge;
    Edge atEdge(float& x, float& y, float r, glm::vec3& at, const glm::vec3* found) const;
    Edge askEdge(float& x, float& y, float r, glm::vec3& at, bool found) const; // ... and what it took
    std::shared_ptr<MeshNow> now_;
    mutable size_t atEdges_ = 0;
    mutable bool byMesh_ = false; // the last place() has asked it: the pixel there may show something else
    mutable EdgeCells edgeCells_;
    mutable double atEdgeMs_ = 0.0, atEdgeMost_ = 0.0; // every look for an edge, those that didn't ask too
    bool covered(const glm::vec3& center, float reach, float pixels) const; // all within reach lies where the denser points are; then all by its image does too
    bool allThere(const glm::vec3& center, float reach, float pixels) const; // every point of the mesh within reach goes along
    static constexpr size_t kFew = 50; // points under a brush: too few for a plane
    static void moveGround(Ground& g, const OnMesh& d);
    std::shared_ptr<Ground> ground_; // goes on from stroke to stroke; one that is finished doesn't look at it again
    float groundMs_[4] = {}, denserMs_[7] = {};
    double dabParts_[2][4] = {};
    std::optional<glm::vec3> told_; // Dab::touch, or the picker's
    float toldRadius_ = 0.0f;       // the picker's; 0: from the picture
    std::shared_ptr<Picker> picker_;
    bool askPicker(const Dab& asked, bool shown); // false: no dab there
    int strokesOn_ = 1;
    void after(const ScreenSculpt& before);
    bool planned_ = false;           // the dabs have their planes from it: for good, unless
    size_t scarce_ = 0;
    // A small brush with a picker: its points are asked of the mesh as the pen comes near, one of each row of 2^level, instead of a million at the press.
    struct Asking {
        const Mesh* mesh = nullptr; // null: not that way
        const Mesh* could = nullptr; // ... but it could be, once a dab finds too few of those that go along
        bool edges = false;
        std::vector<uint32_t> around; // the rows' own that may lie in the ball `radius` round `at`, as of the first `dabs` dabs
        glm::vec3 at{0.0f};
        float radius = 0.0f;
        uint32_t step = 0; // of `around`
        size_t dabs = 0;
        // What the last walk through the boxes found, of a set finer than was asked for: every coarser one lies in it, so a dab that looks for its set, the same one shown
        // again and the whole one after it make their lists from here. Good for that ball only, until a dab is laid.
        struct Walked {
            std::vector<uint32_t> points; // (in no order; of twins the lower one, for both)
            glm::vec3 at{0.0f};
            float radius = 0.0f; // 0: none
            float reach = 0.0f;  // of the dab it was made for
            uint32_t step = 0;
            size_t dabs = 0;
        } walked;
        std::shared_ptr<const Twins> twins; // with an image: `around` is also those near the place's image, and no point without its twin
        std::vector<uint32_t> twin;         // where in `around` that is; itself: none
        Ground near;        // of the dab in hand
        std::vector<uint64_t> sorting, sortedTo; // (room for gather())
        std::vector<uint32_t> taken;
        std::vector<uint8_t> here;
    } asking_;
    std::shared_ptr<const Twins> pairs_; // (while ground() runs: for asking_)
    // asking_.near for a dab there: that set. False, and nothing asked yet: it lists more than `most`. `finer`: by how many steps the set may still grow for this dab.
    bool gather(const glm::vec3& center, float reach, uint32_t step, size_t most, uint32_t finer);
    Gathered gathered_;
    // How many of the mesh's points a plane is made of: one of 2^(step / 4) or so (Step, in the .cpp), so that at least kEnough of them lie under the brush and few
    // more, or all there are; the sets lie in one another, and a dab begins with the last one's. (A big brush has hundreds of thousands under it, and each one's normal is worth half a microsecond.)
    static constexpr uint32_t kNoStep = ~0u;
    uint32_t planeStep_ = kNoStep; // none yet: the first dab finds it
    float planeShare_ = 1.0f;      // of the points listed for the last whole dab, those under it
    struct Under {
        size_t on = 0, there = 0; // points under the brush, and under its image
        bool all = false;         // the mesh has no more there
        bool asked = false;
        uint32_t step = 0;
    };
    // The dab's plane at the place it touches (`pixels`: its radius in the picture). Too few under it: the next denser set, asked of the mesh where they don't go
    // along and somebody can be asked. `shown`: only shown, nothing is kept of it.
    Under planeUnder(OnMesh& d, const glm::vec3& at, float pixels, bool shown);
    Rule::Sample sampleUnder(const OnMesh& d, const glm::vec3& at, const Under& u, bool shown); // what that plane was made of, for the rule
    Ground thinned_; // (of the dab in hand)
    // The ground's points under a dab get the normals their triangles have now, as the brush on the mesh makes them anew after each dab: carried along with the
    // dabs they drift, and each plane made from them leads the next. Only a stroke begun on the mesh itself can ask (the picker knows no other stroke's dabs).
    void upright(const OnMesh& d, const glm::vec3& at, bool keep, uint32_t step);
    bool doubted_ = false, letGo_ = false;
    bool unpaired_ = false;          // with an image, and the points had no twins
    bool planned() const { return planned_ && scarce_ == 0 && !unpaired_; }
    std::shared_ptr<const Sheet> sheetUnder(float x, float y, float r, float at, bool clay) const;

    View v_;
    glm::mat4 back_{1.0f}; // from the view to the mesh
    bool ortho_ = false;
    float f_ = 1.0f, d0_ = 1.0f;
    std::vector<float> z0_, z_, moved_;
    std::vector<float> kept_, notes_; // notes_: Point::note of each pixel
    std::vector<float> before_, shown_; // on another stroke's picture: moved before this one, and in all
    size_t dabs_ = 0, beyond_ = 0, keptDeep_ = 0;
    bool inPairs_ = false;
    std::vector<Laid> laid_; // the stroke's dabs as the picture took them
    std::vector<Dab> asked_; // the whole ones as they were asked for, those that found nothing too
    std::vector<glm::vec4> others_; // what the dabs of the strokes before on this picture reach, in the mesh's space
    Rect around(const Dab& d) const;
    Rect cast_; // again(): all of the view it asked the mesh about, or would
    Cast later_; // ... not yet: how to (Anew::begin)
    bool drew_ = false;
    std::vector<float> surfaceIn(const Rect& box) const; // the depths shown there, row by row
    PickSmoother steady_;    // fed once by each whole dab
    void unshow(); // the share of the next dab off the picture again
    struct Running {
        bool down = false, showing = false;
        bool waits = false; // `next` is to be shown
        bool held = false;  // ... but not yet: dabs before it are still to come (holdShown)
        bool stamp = false; // `next` is a stamp (hold())
        Dab last, next;     // where the pen was; the share of a dab it has begun
        double way = 0.0;  // since the last whole dab
        Rect box;          // of the share shown, and what was there before it:
        std::vector<float> z, moved, shown, kept, notes;
    } run_;
    std::string layLog_;
    Rect changed_;

    // A stroke by the brush's own formula: a thin grid of the picture's points that goes along with the dabs.
    struct Grid;
    glm::vec3 seenAt(const glm::vec3& p) const; // toPicture(), after roam(); x far outside when behind the eye
    int stepOfGrid() const;
    void layGrid(float r) const;                    // for a brush of r pixels, at the first dab
    // The grid goes on to the stroke after: it has every point as this one's dabs left it, and that one would replay them all to get there. Taken at beginOn(),
    // kept beside (spare_) and taken into use at the first dab, if it is the grid that dab would lay: points as far apart (all a brush's size sets), same mirror. The stroke it came from lays
    // one again if it is ever asked, its own dabs in it (carried_ of them, its brush carriedR_).
    mutable std::shared_ptr<Grid> spare_;
    mutable size_t carried_ = 0;
    mutable float carriedR_ = 0.0f;
    Rect blocksOf(float x0, float y0, float x1, float y1) const;
    void know(const Rect& blocks) const;
    static float gridRadius(const Grid& g);
    Rect ballBox(const glm::vec3& middle, float r) const; // the blocks whose points a ball on the model can reach
    bool roamingDab(const Dab& asked, Laid* only = nullptr); // only: worked out and not laid
    glm::vec3 touched(const glm::vec3& center, float r, const glm::vec3& viewDir); // where the pen touches: the surface around its line of sight, as onMesh() has it
    // The mean surface in a ball, weighed as the mesh's points are: the grid's points stand for the surface they had at the start. False: none there.
    bool planeIn(const glm::vec3& center, float r, float focal, const glm::vec3& viewDir, glm::vec3& normal, glm::vec3& middle);
    void moveGrid(const OnMesh& d);
    float asideWith(const OnMesh& d) const; // the farthest a point is from its pixel with this dab over all the others, which stay as they are
    void surfaceAt(int cx, int cy, int step, int count, std::vector<float>& out) const;
    float nearestShown(float& x, float& y, float r) const;
    bool roams_ = false, twice_ = false;
    SymCopy copy_;
    std::shared_ptr<const SymCopy> imageOf_; // the same, for Ground::images
    glm::mat4 vp_{1.0f};
    mutable std::shared_ptr<Grid> grid_;
    std::vector<Stroke> earlier_; // the strokes before this one on the same picture
    size_t handed_ = 0; // takeNews(): the dabs it has given
    Rect reached_[2];   // ... and the pixels of those it hasn't
    float depthNow(float x, float y) const; // of the picture at a pixel as the dabs have left it, kBackground: nothing
    float takesAt(int x, int y) const { return takes_ ? float((*takes_)[size_t(y) * size_t(v_.width) + size_t(x)]) / 255.0f : 1.0f; }
    std::shared_ptr<const std::vector<uint8_t>> takes_; // begin()'s
    std::vector<float> around_;   // the picture where the last dab looked at it
    float aside_ = 0.0f;          // the farthest a point has gone across the picture, pixels
public:
    static inline bool countFirst = true;                 // tests: false makes a plane of the first, coarsest set too
    static inline size_t countedOut = 0;                  // tests: sets left after they were counted
    static inline float trySteps = 40.0f;                 // (measuring only: grid points along the brush's radius, at least)
    static inline bool handOn = true;                     // (tests: off, every stroke lays its grid from the first drawing)
};

} // namespace sf
