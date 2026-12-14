// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// #78: per-brush settings (core/BrushSettings.h). Each brush keeps its own size, intensity, falloff, stroke and alpha
// in the session; Save Brush Settings writes them for the next start; Reset Brush to Default gives the shipped values.
#include "TestHarness.h"
#include "GeomInvariants.h"

#include "core/BrushRecipe.h"
#include "core/BVH.h"
#include "core/BrushSettings.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace sf;

TEST(brush_settings_switch_keeps_each_brush) {
    BrushSettingsStore store;
    const std::string standard = brushSettingsKey("Standard"), clay = brushSettingsKey("Clay");
    BrushToolSettings live;
    live.radiusPx = 120.0f;
    live.strength = 0.8f;
    live.alphaName = "Pores";
    // Clay hasn't been used: it starts from the current values.
    BrushToolSettings c = store.switchBrush(standard, clay, live);
    CHECK(c == live);
    c.radiusPx = 20.0f;
    c.focal = -0.5f;
    c.stroke = StrokeType::Spray;
    c.alphaName = "Round";
    const BrushToolSettings s = store.switchBrush(clay, standard, c);
    CHECK(s == live);
    const BrushToolSettings back = store.switchBrush(standard, clay, s);
    CHECK(back == c);
    // Custom brushes are kept by name, apart from the built-ins.
    CHECK(brushSettingsKey("Standard", "Clay Slab") == "custom:Clay Slab");
    CHECK(brushSettingsKey("Standard", "Clay Slab") != standard);
}

// A project saved on Smooth (or a session begun there) loads Smooth's Size, Falloff, stroke and alpha as the live values:
// the next brush picked must not start with Smooth's cursor and tip.
TEST(brush_settings_smooth_spread_invariant) {
    const std::string smooth = brushSettingsKey("Smooth"), clay = brushSettingsKey("Clay"), standard = brushSettingsKey("Standard");
    BrushToolSettings live;
    live.radiusPx = 240.0f;
    live.focal = 0.7f;
    live.strength = 0.4f;
    live.stroke = StrokeType::Spray;
    live.alphaName = "Pores";
    { // reopened on Smooth: nothing else known
        BrushSettingsStore store;
        const BrushToolSettings c = store.switchBrush(smooth, clay, live);
        CHECK(c.radiusPx == BrushToolSettings().radiusPx);
        CHECK(c.focal == 0.0f);
        CHECK(c.stroke == StrokeType::Dots);
        CHECK(c.alphaName == "Round");
        CHECK(c.strength == 0.4f); // (Intensity is the live one: Smooth keeps its own)
        // and Smooth gets its own back
        BrushToolSettings tuned = c;
        tuned.radiusPx = 30.0f;
        CHECK(store.switchBrush(clay, smooth, tuned) == live);
    }
    { // a brush used before Smooth: a new brush after it takes that brush's values, not Smooth's
        BrushSettingsStore store;
        BrushToolSettings st;
        st.radiusPx = 50.0f;
        st.alphaName = "Round";
        store.switchBrush(smooth, standard, live);       // (session begins on Smooth)
        store.switchBrush(standard, smooth, st);         // Standard left with `st`
        const BrushToolSettings c = store.switchBrush(smooth, clay, live);
        CHECK(c == st);
    }
    { // a brush that has its own values keeps them
        BrushSettingsStore store;
        BrushToolSettings own;
        own.radiusPx = 77.0f;
        store.switchBrush(clay, smooth, own);
        CHECK(store.switchBrush(smooth, clay, live) == own);
    }
}

TEST(brush_settings_share_size_and_intensity) {
    BrushSettingsStore store;
    store.shareSizeIntensity = true;
    BrushToolSettings a;
    a.radiusPx = 30.0f;
    a.strength = 0.2f;
    a.alphaName = "Square";
    store.switchBrush("builtin:Standard", "builtin:Clay", a);
    BrushToolSettings b = a;
    b.alphaName = "Noise";
    b.radiusPx = 200.0f;
    b.strength = 0.9f;
    const BrushToolSettings back = store.switchBrush("builtin:Clay", "builtin:Standard", b);
    CHECK(back.radiusPx == 200.0f && back.strength == 0.9f); // size and intensity stay
    CHECK(back.alphaName == "Square");                       // the rest follows the brush
}

TEST(brush_settings_save_load_reset) {
    const std::string path = tempPath("sf_brush_settings_test.json");
    std::remove(path.c_str());
    BrushSettingsStore store;
    BrushToolSettings s;
    s.radiusPx = 42.0f;
    s.strength = 0.25f;
    s.focal = 0.5f;
    s.rgbIntensity = 0.3f;
    s.paintBlend = uint8_t(BlendMode::Multiply);
    s.stroke = StrokeType::LazyMouse;
    s.lazyRadius = 80.0f;
    s.alphaName = "brick";
    s.alphaPath = "/alphas/brick.png";
    s.alphaInvert = true;
    store.store("custom:Clay Slab", s);
    store.shareSizeIntensity = true;
    std::string err;
    CHECK(store.save(path, err));

    BrushSettingsStore loaded;
    CHECK(loaded.load(path, err));
    CHECK(loaded.shareSizeIntensity);
    BrushToolSettings got;
    CHECK(loaded.savedFor("custom:Clay Slab", got));
    CHECK(got == s);
    CHECK(!loaded.savedFor("builtin:Clay", got));
    // A saved brush not used this session starts with its saved values.
    loaded.shareSizeIntensity = false;
    CHECK(loaded.switchBrush("builtin:Standard", "custom:Clay Slab", BrushToolSettings{}) == s);

    const BrushToolSettings def = loaded.reset("custom:Clay Slab");
    CHECK(def == BrushToolSettings{});
    CHECK(!loaded.hasSaved("custom:Clay Slab"));
    // The VDM brush (by its real key: the brush is named "VDM") ships with Drag Stamp, turned by the drag (#136).
    const std::string vdmKey = brushSettingsKey(brushName(BrushType::Vdm));
    CHECK(BrushSettingsStore::shipped(vdmKey).stroke == StrokeType::DragRect);
    CHECK(BrushSettingsStore::shipped(vdmKey).alphaOptions.followStroke);
    {
        // ...also on first use after a brush with it off, and in files saved before the VDM had the option.
        BrushSettingsStore fresh;
        BrushToolSettings clay;
        CHECK(fresh.switchBrush("builtin:Clay", vdmKey, clay).alphaOptions.followStroke);
        Json old;
        std::string e;
        CHECK(Json::parse(R"({"brushes": {"builtin:VDM": {"stroke": "drag_dot"}}})", old, e));
        fresh.applyJson(old);
        BrushToolSettings got;
        CHECK(fresh.savedFor(vdmKey, got) && got.alphaOptions.followStroke && got.stroke == StrokeType::DragDot);
        // Turned off and saved, it stays off.
        got.alphaOptions.followStroke = false;
        fresh.store(vdmKey, got);
        BrushSettingsStore again;
        again.applyJson(fresh.toJson());
        CHECK(again.savedFor(vdmKey, got) && !got.alphaOptions.followStroke);
    }
    // After the reset the session doesn't bring back the old values either.
    BrushToolSettings live;
    live.radiusPx = 99.0f;
    CHECK(loaded.switchBrush("builtin:Standard", "custom:Clay Slab", live).radiusPx == 99.0f);

    // Missing file: nothing saved, no error. Damaged values are clamped.
    BrushSettingsStore none;
    CHECK(none.load(path + ".missing", err) && none.savedCount() == 0);
    Json j;
    CHECK(Json::parse(R"({"brushes":{"builtin:Clay":{"draw_size":5000,"z_intensity":-3,"stroke":"nope"}}})", j, err));
    BrushSettingsStore bad;
    bad.applyJson(j);
    CHECK(bad.savedFor("builtin:Clay", got));
    CHECK(got.radiusPx == 800.0f && got.strength == 0.0f && got.stroke == StrokeType::Dots);
    std::remove(path.c_str());
}

// #122: each brush's own Pen pressure > Size / Strength (Use global / On / Off), grab brushes with Size off.
TEST(brush_settings_pen_pressure_per_brush) {
    CHECK(penPressureOn(PenPressure::Global, true) && !penPressureOn(PenPressure::Global, false));
    CHECK(penPressureOn(PenPressure::On, false) && !penPressureOn(PenPressure::Off, true));
    for (const char* grab : {"Move", "KelvinGrab", "KelvinTwist", "KelvinScale", "Tendril", "KelvinSnake"}) {
        const BrushToolSettings s = BrushSettingsStore::shipped(brushSettingsKey(grab));
        CHECK(s.pressureSize == PenPressure::Off);
        CHECK(s.pressureStrength == PenPressure::Global);
    }
    CHECK(BrushSettingsStore::shipped("builtin:Clay").pressureSize == PenPressure::Global);
    CHECK(BrushSettingsStore::shipped("builtin:Nudge").pressureSize == PenPressure::Global);
    CHECK(BrushSettingsStore::shipped("custom:Clay Slab").pressureSize == PenPressure::Global);

    // A brush not used yet takes the current values, except its own pen pressure.
    BrushSettingsStore store;
    BrushToolSettings live;
    live.radiusPx = 77.0f;
    live.pressureStrength = PenPressure::Off;
    BrushToolSettings move = store.switchBrush("builtin:Clay", "builtin:Move", live);
    CHECK(move.radiusPx == 77.0f);
    CHECK(move.pressureSize == PenPressure::Off && move.pressureStrength == PenPressure::Global);
    move.pressureSize = PenPressure::On; // the artist's choice is kept for the brush
    const BrushToolSettings clay = store.switchBrush("builtin:Move", "builtin:Clay", move);
    CHECK(clay.pressureStrength == PenPressure::Off && clay.pressureSize == PenPressure::Global);
    CHECK(store.switchBrush("builtin:Clay", "builtin:Move", clay).pressureSize == PenPressure::On);

    // Saved and loaded; a file from before 0.11.1 (no pen pressure) loads as Use global, a grab brush with Size off.
    std::string err;
    Json j;
    CHECK(Json::parse(R"({"brushes":{"builtin:Clay":{"draw_size":50},"builtin:Move":{"draw_size":50},
                          "builtin:Standard":{"pen_pressure_size":"on","pen_pressure_strength":"off"}}})",
                      j, err));
    BrushSettingsStore old;
    old.applyJson(j);
    BrushToolSettings got;
    CHECK(old.savedFor("builtin:Clay", got) && got.pressureSize == PenPressure::Global &&
          got.pressureStrength == PenPressure::Global);
    CHECK(old.savedFor("builtin:Move", got) && got.pressureSize == PenPressure::Off);
    CHECK(old.savedFor("builtin:Standard", got) && got.pressureSize == PenPressure::On &&
          got.pressureStrength == PenPressure::Off);
    BrushToolSettings s;
    s.pressureSize = PenPressure::Global; // an explicit Use global on Move survives a save
    store.store("builtin:Move", s);
    BrushSettingsStore again;
    again.applyJson(store.toJson());
    CHECK(again.savedFor("builtin:Move", got) && got.pressureSize == PenPressure::Global);

    // A reset gives the brush's shipped pen pressure back.
    CHECK(again.reset("builtin:Move").pressureSize == PenPressure::Off);
}

// Accumulate is each brush's own: on by default, a brush not used yet has its own (not the last brush's off), saved files keep it,
// and a file from before it has none (on).
TEST(brush_settings_accumulate_per_brush) {
    BrushSettingsStore store;
    BrushToolSettings clay;
    CHECK(clay.accumulate && clay.toJson()["accumulate"].isNull()); // (on writes nothing: files stay as they were)
    clay.accumulate = false;
    CHECK(!clay.toJson()["accumulate"].asBool(true));
    const BrushToolSettings other = store.switchBrush("builtin:Clay", "builtin:Inflate", clay);
    CHECK(other.accumulate);                                  // (Inflate has not been used: its own, on)
    const BrushToolSettings back = store.switchBrush("builtin:Inflate", "builtin:Clay", other);
    CHECK(!back.accumulate);                                  // (Clay comes back as it was left)
    store.store("builtin:Clay", clay);
    BrushSettingsStore again;
    again.applyJson(store.toJson());
    BrushToolSettings got;
    CHECK(again.savedFor("builtin:Clay", got) && !got.accumulate);
    CHECK(again.reset("builtin:Clay").accumulate);
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"draw_size":50})", j, err));
    BrushToolSettings old;
    old.applyJson(j);
    CHECK(old.accumulate);
}

// #122: a custom brush carries its pen pressure in its .sfbrush; older files (and Use global) write nothing.
TEST(brush_recipe_pen_pressure) {
    BrushRecipe r;
    CHECK(r.toJson()["penPressureSize"].isNull() && r.toJson()["penPressureStrength"].isNull());
    r.pressureSize = PenPressure::Off;
    r.pressureStrength = PenPressure::On;
    const BrushRecipe back = BrushRecipe::fromJson(r.toJson());
    CHECK(back.pressureSize == PenPressure::Off && back.pressureStrength == PenPressure::On);
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"name":"Old","depth":0.3,"penPressureSize":"sideways"})", j, err));
    const BrushRecipe old = BrushRecipe::fromJson(j);
    CHECK(old.pressureSize == PenPressure::Global && old.pressureStrength == PenPressure::Global);
}

// Save Brush Settings must hand the next start exactly what was saved: every value bit for bit (a value the file rounds
// would make the brush feel different after a restart), and a dab with the reloaded settings must move the surface exactly
// as the dab with the originals did, on a curved mesh.
TEST(brush_settings_save_load_invariant_same_values_same_dab) {
    const std::string path = tempPath("sf_brush_settings_invariant.json");
    std::remove(path.c_str());
    BrushSettingsStore store;
    BrushToolSettings s; // awkward values: none of them is a short decimal
    s.radiusPx = 33.333333f;
    s.strength = 0.123456789f;
    s.focal = -0.37294711f;
    s.rgbIntensity = 0.7071068f;
    s.sprayScatter = 1.7320508f;
    s.lazyRadius = 41.2345678f;
    s.stroke = StrokeType::Spray;
    s.alphaOptions.angle = 17.123457f;
    store.store("custom:Round Trip", s);
    std::string err;
    CHECK(store.save(path, err) && err.empty());
    BrushSettingsStore loaded;
    CHECK(loaded.load(path, err));
    BrushToolSettings got;
    CHECK(loaded.savedFor("custom:Round Trip", got));
    CHECK(got == s); // exact float equality, every field
    CHECK(got.radiusPx == s.radiusPx && got.strength == s.strength && got.focal == s.focal);

    auto dabbed = [](const BrushToolSettings& b) {
        Document d;
        d.mesh = makeIcosphere(5);
        BVH bvh;
        bvh.build(d.mesh);
        Sculptor sculptor;
        sculptor.beginStroke(d.mesh, "dab");
        DabParams p;
        p.center = glm::vec3(0.0f, 0.0f, 1.0f);
        p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
        p.radius = b.radiusPx * 0.01f;
        p.strength = b.strength;
        p.focal = b.focal;
        sculptor.dab(d.mesh, bvh, BrushType::Clay, p, Symmetry{});
        return d.mesh.positions;
    };
    const auto original = dabbed(s), reloaded = dabbed(got);
    CHECK(original.size() == reloaded.size());
    bool same = original.size() == reloaded.size();
    bool moved = false;
    const Mesh rest = makeIcosphere(5);
    for (size_t v = 0; same && v < original.size(); ++v) {
        same = original[v] == reloaded[v];
        moved = moved || original[v] != rest.positions[v];
    }
    CHECK(same && moved); // identical, and the dab did something
    std::remove(path.c_str());
}

TEST(brush_settings_peek_shows_what_a_brush_has_now) {
    // The brush thumbnails (#208) read a brush's alpha and stroke without switching to it: this session's values, else
    // the saved ones, else nothing.
    BrushSettingsStore store;
    const std::string a = brushSettingsKey("", "Moss"), b = brushSettingsKey("", "Bark");
    BrushToolSettings out;
    CHECK(!store.peek(a, out));
    BrushToolSettings saved;
    saved.alphaName = "Scales";
    saved.stroke = StrokeType::DragRect;
    store.store(a, saved);
    CHECK(store.peek(a, out) && out == saved);
    BrushToolSettings live; // a switch away from Bark stores its live values for the session
    live.alphaName = "Pores";
    store.switchBrush(b, a, live);
    CHECK(store.peek(b, out) && out.alphaName == "Pores");
    BrushToolSettings edited = saved; // the session's values win over the saved ones
    edited.alphaName = "Rivets";
    store.switchBrush(a, b, edited);
    CHECK(store.peek(a, out) && out.alphaName == "Rivets");
    store.reset(a);
    CHECK(!store.peek(a, out));
}

// Geometric invariant (PathStroke::alphaAngle, #208): the angle turns the alpha on the surface and nothing else, on a
// dense curved mesh. Zero is the stroke as before; a square alpha is the same after a quarter turn (the stamp is 4-fold
// symmetric); an asymmetric one lands differently after a half turn but adds the same amount of clay, with no spikes,
// folds or non-finite points.
namespace {

std::vector<glm::vec3> strokeWith(const char* alpha, float angle, bool setAngle, double* volume) {
    Document d = geom::denseSphere();
    BrushAlpha::builtin(alpha, d.brushAlpha);
    PathStroke st;
    st.points = {glm::vec3(0.25f, 0.1f, 3.0f), glm::vec3(-0.25f, -0.1f, 3.0f)};
    st.view = glm::vec3(0.0f, 0.0f, -1.0f);
    st.radius = 0.3f;
    st.strength = 0.8f;
    st.curve = false;
    if (setAngle) st.alphaAngle = angle;
    std::string err;
    CHECK(strokePath(d, nullptr, BrushType::Standard, st, err) > 0);
    CHECK(geom::nonFinite(d.mesh) == 0);
    if (volume) *volume = meshVolume(d.mesh);
    return d.mesh.positions;
}

float differs(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    float most = 0.0f;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) most = std::max(most, glm::length(a[i] - b[i]));
    return most;
}

} // namespace

TEST(path_stroke_alpha_angle_invariant) {
    const auto plain = strokeWith("Square", 0.0f, false, nullptr);
    const auto zero = strokeWith("Square", 0.0f, true, nullptr);
    CHECK(differs(plain, zero) == 0.0f); // (angle 0 is the stroke as it was)
    const auto quarter = strokeWith("Square", 1.5707963f, true, nullptr);
    CHECK(differs(zero, quarter) < 0.004f); // 4-fold symmetric alpha: a quarter turn is the same mark
    double v0 = 0.0, v1 = 0.0;
    const auto a = strokeWith("Wrinkles", 0.0f, true, &v0);
    const auto b = strokeWith("Wrinkles", 3.1415927f, true, &v1);
    CHECK(differs(a, b) > 0.002f);                 // an asymmetric alpha lands differently...
    CHECK(std::abs(geom::volumeChange(v0, v1)) < 0.002); // ...adds the same clay...
    Document before = geom::denseSphere();
    Mesh turned = before.mesh;
    turned.positions = b;
    CHECK(geom::flippedFaces(before.mesh.positions, turned) == 0); // ...and tears nothing
}

TEST(brush_settings_paint_blend_is_per_brush) {
    BrushToolSettings s;
    s.paintBlend = kBrushBlendErase;
    BrushToolSettings back;
    back.applyJson(s.toJson());
    CHECK(back.paintBlend == kBrushBlendErase);
    // Normal is not written (files of other brushes stay as they were); an unknown id or a file from before reads as Normal.
    CHECK(!BrushToolSettings{}.toJson().has("paint_blend"));
    Json j = Json::object();
    j.set("paint_blend", "sparkle");
    BrushToolSettings odd;
    odd.paintBlend = 3;
    odd.applyJson(j);
    CHECK(odd.paintBlend == 0);
    // A brush set to Multiply keeps it; the next brush not used yet starts Normal (the mode never follows).
    BrushSettingsStore store;
    BrushToolSettings mult;
    mult.paintBlend = uint8_t(BlendMode::Multiply);
    const BrushToolSettings other = store.switchBrush("builtin:Paint", "builtin:Clay", mult);
    CHECK(other.paintBlend == 0);
    CHECK(store.switchBrush("builtin:Clay", "builtin:Paint", other).paintBlend == uint8_t(BlendMode::Multiply));
}

// Invariant: an alpha taken over from the brush before it is never the brush's own look (its thumbnail stays the clay ball): the mark is kept
// and read back, goes away when the brush gets a different alpha, and old files have none.
TEST(brush_settings_inherited_alpha_thumbnail_invariant) {
    BrushToolSettings s;
    CHECK(s.toJson()["alpha_inherited"].isNull() && !s.alphaIsInherited()); // (nothing taken over writes nothing)
    s.alphaName = "photo";
    s.alphaPath = "/a/photo.png";
    s.inheritedAlpha = s.alphaIdentity();
    CHECK(s.alphaIsInherited());
    BrushSettingsStore store;
    store.store("custom:Slab", s);
    BrushSettingsStore again;
    again.applyJson(store.toJson());
    BrushToolSettings got;
    CHECK(again.savedFor("custom:Slab", got) && got.alphaIsInherited());
    got.alphaName = "scales"; // an alpha of its own: shown
    got.alphaPath.clear();
    CHECK(!got.alphaIsInherited());
    got.alphaName = "photo";
    got.alphaPath = "/a/photo.png";
    got.alphaInvert = true; // (the same file inverted is another look)
    CHECK(!got.alphaIsInherited());
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"alpha":"photo","alpha_path":"/a/photo.png"})", j, err));
    BrushToolSettings old;
    old.applyJson(j);
    CHECK(!old.alphaIsInherited());
}

// Built-in brush values (Brush Lab): the file holds only what differs from the factory values.
namespace {

// A brush-settings.json as 0.16.14 wrote it: every value, changed or not.
const char* const kFullFile = R"({"format":"sculptforge-brush-settings","version":1,"share_size_intensity":false,"brushes":{
 "builtin:Clay":{"draw_size":60,"z_intensity":0.8,"focal_shift":0,"rgb_intensity":1,"stroke":"dots","spray_scatter":1,
  "lazy_radius":40,"alpha":"Round","alpha_follow_stroke":false,"pen_pressure_size":"global","pen_pressure_strength":"global"},
 "builtin:VDM":{"draw_size":90,"z_intensity":0.5,"focal_shift":-0.25,"rgb_intensity":1,"stroke":"drag_dot","spray_scatter":1,
  "lazy_radius":40,"alpha":"brick","alpha_path":"/a/brick.png","alpha_invert":true,"alpha_follow_stroke":false,
  "alpha_angle":30,"alpha_tile_x":2,"alpha_tile_y":1,"pen_pressure_size":"off","pen_pressure_strength":"on","accumulate":false,
  "auto_mask":{"backface":{"on":true,"strength":0.5,"curve":1}}},
 "custom:Clay Slab":{"draw_size":42,"z_intensity":0.25,"focal_shift":0.5,"rgb_intensity":0.3,"paint_blend":"multiply",
  "stroke":"lazy_mouse","spray_scatter":1,"lazy_radius":80,"alpha":"Round","alpha_follow_stroke":false,
  "pen_pressure_size":"global","pen_pressure_strength":"global"}}})";

BrushSettingsStore loadText(const std::string& text) {
    BrushSettingsStore store;
    Json j;
    std::string err;
    CHECK(Json::parse(text, j, err));
    store.applyJson(j);
    return store;
}

} // namespace

TEST(brush_settings_old_file_loads_the_same_after_a_resave) {
    const BrushSettingsStore old = loadText(kFullFile);
    // As the older loader read it: the shipped values with every stored one on top.
    Json j;
    std::string err;
    CHECK(Json::parse(kFullFile, j, err));
    const BrushSettingsStore again = loadText(old.toJson().dump(true));
    CHECK(old.savedCount() == 3 && again.savedCount() == 3);
    for (const auto& [key, value] : j["brushes"].members()) {
        BrushToolSettings expected = BrushSettingsStore::shipped(key), first, second;
        expected.applyJson(value);
        CHECK(old.savedFor(key, first) && first == expected);
        CHECK(again.savedFor(key, second) && second == expected);
    }
}

TEST(brush_settings_stores_only_what_differs_from_factory) {
    const BrushSettingsStore old = loadText(kFullFile);
    const Json clay = old.toJson()["brushes"]["builtin:Clay"];
    CHECK(clay.members().size() == 1 && clay.has("z_intensity"));
    // An edit keeps just the field it changed, not the other live values the brush happens to have.
    BrushSettingsStore store;
    BrushToolSettings before;
    before.radiusPx = 123.0f; // (inherited from the brush before: "nothing jumps")
    BrushToolSettings after = before;
    after.focal = 0.4f;
    CHECK(!store.keepChanges("builtin:Clay", before, before));
    CHECK(store.savedCount() == 0 && !store.modified("builtin:Clay"));
    CHECK(store.keepChanges("builtin:Clay", before, after));
    const Json entry = store.toJson()["brushes"]["builtin:Clay"];
    CHECK(entry.members().size() == 1 && entry.has("focal_shift"));
    CHECK(store.modified("builtin:Clay"));
    CHECK(!store.modified("builtin:Standard"));
    // Changed back to the factory value: no M, nothing written for it.
    CHECK(store.keepChanges("builtin:Clay", after, before));
    CHECK(!store.modified("builtin:Clay"));
    CHECK(store.toJson()["brushes"]["builtin:Clay"].members().empty());
    // An alpha file goes with its name, so it loads again.
    after = before;
    after.alphaName = "brick";
    after.alphaPath = "/a/brick.png";
    CHECK(store.keepChanges("builtin:Clay", before, after));
    BrushToolSettings got;
    CHECK(loadText(store.toJson().dump()).savedFor("builtin:Clay", got));
    CHECK(got.alphaName == "brick" && got.alphaPath == "/a/brick.png" && got.radiusPx == BrushToolSettings().radiusPx);
}

TEST(brush_settings_restore_one_brush_and_persist) {
    const std::string path = tempPath("sf_brush_values_test.json");
    std::remove(path.c_str());
    BrushSettingsStore store;
    BrushToolSettings factory, edited;
    edited.strength = 0.9f;
    store.keepChanges("builtin:Clay", factory, edited);
    store.keepChanges("builtin:Standard", factory, edited);
    store.keepSmoothIntensity(0.2f);
    CHECK(store.savedCount() == 2);
    CHECK(store.modified("builtin:Smooth"));
    std::string err;
    CHECK(store.save(path, err));
    BrushSettingsStore loaded;
    CHECK(loaded.load(path, err));
    float smooth = 0.0f;
    CHECK(loaded.savedSmoothIntensity(smooth) && std::abs(smooth - 0.2f) < 1e-6f);
    CHECK(loaded.modified("builtin:Clay") && loaded.modified("builtin:Standard") && loaded.modified("builtin:Smooth"));
    CHECK(loaded.reset("builtin:Clay") == factory);
    CHECK(!loaded.modified("builtin:Clay") && loaded.modified("builtin:Standard") && loaded.modified("builtin:Smooth"));
    loaded.reset("builtin:Smooth");
    CHECK(!loaded.savedSmoothIntensity(smooth) && !loaded.modified("builtin:Smooth"));
    CHECK(loaded.save(path, err));
    BrushSettingsStore after;
    CHECK(after.load(path, err));
    CHECK(!after.modified("builtin:Clay") && after.modified("builtin:Standard") && !after.modified("builtin:Smooth"));
    std::remove(path.c_str());
}

// An older version reads the new file (no new keys, the same format) and writes it back without losing a value.
TEST(brush_settings_older_version_keeps_the_new_file) {
    BrushSettingsStore store;
    BrushToolSettings factory, edited;
    edited.stroke = StrokeType::LazyMouse;
    store.keepChanges("builtin:Clay", factory, edited);
    store.keepSmoothIntensity(0.2f);
    const Json written = store.toJson();
    CHECK(written["version"].asNumber() == 1);
    CHECK(written["format"].asString() == "sculptforge-brush-settings");
    // 0.16.14's loader and writer: every entry read over the shipped values, then written whole.
    Json brushes = Json::object();
    for (const auto& [key, value] : written["brushes"].members()) {
        BrushToolSettings s = BrushSettingsStore::shipped(key);
        s.applyJson(value);
        brushes.set(key, s.toJson());
    }
    Json rewritten = written;
    rewritten.set("brushes", brushes);
    const BrushSettingsStore back = loadText(rewritten.dump());
    BrushToolSettings got;
    CHECK(back.savedFor("builtin:Clay", got) && got == edited);
    float smooth = 0.0f;
    CHECK(back.savedSmoothIntensity(smooth) && std::abs(smooth - 0.2f) < 1e-6f);
}

// The promise in geometry: a kept edit sculpts the same after a restart, and a restored brush sculpts exactly as the
// factory one, on a dense curved mesh (strokes, not only values).
TEST(brush_values_restart_and_restore_sculpt_invariant) {
    const std::string clay = brushSettingsKey("Clay"), path = tempPath("sf_brush_values_stroke_test.json");
    std::remove(path.c_str());
    auto stroked = [](const BrushToolSettings& s) {
        Document d;
        d.mesh = makeIcosphere(7); // 327,680 triangles
        BVH bvh;
        bvh.build(d.mesh);
        Sculptor sculptor;
        sculptor.beginStroke(d.mesh, "stroke");
        for (int i = 0; i < 8; ++i) { // overlapping dabs along an arc (so Accumulate counts)
            const float a = -0.3f + 0.08f * float(i);
            DabParams p;
            p.center = glm::vec3(std::sin(a), 0.0f, std::cos(a));
            p.viewDir = -p.center;
            p.radius = s.radiusPx * 0.004f;
            p.strength = s.strength;
            p.focal = s.focal;
            p.accumulate = s.accumulate;
            sculptor.dab(d.mesh, bvh, BrushType::Clay, p, Symmetry{});
        }
        return d.mesh.positions;
    };
    const BrushToolSettings factory = BrushSettingsStore::shipped(clay);
    BrushToolSettings edited = factory;
    edited.strength = 0.9f;
    edited.focal = 0.4f;
    edited.accumulate = false;
    BrushSettingsStore store;
    CHECK(store.keepChanges(clay, factory, edited));
    std::string err;
    CHECK(store.save(path, err));
    BrushSettingsStore restarted;
    CHECK(restarted.load(path, err));
    BrushToolSettings kept;
    CHECK(restarted.savedFor(clay, kept));
    const auto plain = stroked(factory), mine = stroked(edited);
    CHECK(mine != plain); // the edit changes the stroke, so the two checks below mean something
    CHECK(stroked(kept) == mine);
    CHECK(stroked(restarted.reset(clay)) == plain);
    std::remove(path.c_str());
}

// One auto-mask option changed in the settings section keeps that option, not the others switched on for the session.
TEST(brush_settings_keeps_only_the_auto_mask_option_changed) {
    const std::string clay = brushSettingsKey("Clay");
    BrushToolSettings before = BrushSettingsStore::shipped(clay);
    before.autoMask.channel[AutoMask::Cavity].on = true; // (for this session, from the Brush palette)
    BrushToolSettings after = before;
    after.autoMask.channel[AutoMask::Backface].on = true;
    BrushSettingsStore store;
    CHECK(store.keepChanges(clay, before, after));
    BrushToolSettings kept;
    CHECK(store.savedFor(clay, kept));
    CHECK(kept.autoMask.channel[AutoMask::Backface].on);
    CHECK(!kept.autoMask.channel[AutoMask::Cavity].on);
}

// The file leaves out a field at its everyday value. A brush that ever ships another value for such a field would lose a
// kept one on the way back: every brush's kept everyday values must come back as they were.
TEST(brush_settings_every_brush_keeps_everyday_values_over_its_factory_ones) {
    for (int i = 0; i < int(BrushType::Count); ++i) {
        const std::string key = brushSettingsKey(brushName(BrushType(i)));
        const BrushToolSettings everyday;
        BrushSettingsStore store;
        store.store(key, everyday);
        BrushSettingsStore loaded;
        loaded.applyJson(store.toJson());
        BrushToolSettings got;
        CHECK(loaded.savedFor(key, got));
        CHECK(got == everyday);
    }
}

// A file that cannot be read (a hand edit, a damaged file) is copied beside itself before anything is written over it,
// and no copy is ever overwritten.
TEST(brush_settings_unreadable_file_is_copied_before_the_first_write) {
    const std::string path = tempPath("sf_brush_settings_damaged_test.json");
    const std::string clay = brushSettingsKey("Clay"), damaged = "{\"brushes\": {\"builtin:Clay\": {\"focal_shift\": 0.5";
    auto read = [](const std::string& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    auto write = [](const std::string& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; };
    for (const char* tail : {"", ".bad", ".bad2"}) std::remove((path + tail).c_str());
    for (const std::string& bytes : {damaged, std::string("[1, 2]")}) {
        write(path, bytes);
        BrushSettingsStore store;
        std::string err;
        CHECK(!store.load(path, err) && !err.empty());
        BrushToolSettings before = BrushSettingsStore::shipped(clay), after = before;
        after.focal = 0.25f;
        CHECK(store.keepChanges(clay, before, after));
        CHECK(store.save(path, err));
        const std::string copy = store.takeKeptCopy();
        CHECK(read(copy) == bytes);
        CHECK(store.takeKeptCopy().empty());
        CHECK(store.save(path, err)); // (the file is readable now: no second copy)
        CHECK(store.takeKeptCopy().empty());
    }
    CHECK(read(path + ".bad") == damaged); // the first copy is still the first file
    CHECK(read(path + ".bad2") == "[1, 2]");

    // No copy to be had: nothing is written.
    write(path, damaged);
    for (int n = 3; n < 100; ++n) write(path + ".bad" + std::to_string(n), "taken");
    BrushSettingsStore store;
    std::string err;
    CHECK(!store.load(path, err));
    err.clear();
    CHECK(!store.save(path, err) && !err.empty());
    CHECK(read(path) == damaged);
    for (int n = 1; n < 100; ++n) std::remove((path + ".bad" + (n > 1 ? std::to_string(n) : std::string())).c_str());
    std::remove(path.c_str());
}

TEST(brush_settings_shared_size_and_intensity_are_not_kept_per_brush) {
    const std::string clay = brushSettingsKey("Clay");
    BrushSettingsStore store;
    store.shareSizeIntensity = true;
    BrushToolSettings before = BrushSettingsStore::shipped(clay), after = before;
    after.radiusPx = 123.0f;
    after.strength = 0.9f;
    CHECK(!store.keepChanges(clay, before, after));
    CHECK(!store.modified(clay));
    after.focal = 0.5f;
    CHECK(store.keepChanges(clay, before, after));
    BrushToolSettings kept;
    CHECK(store.savedFor(clay, kept));
    CHECK(kept.focal == 0.5f && kept.radiusPx == before.radiusPx && kept.strength == before.strength);
}
