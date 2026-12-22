// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Saved camera angles and the lens in mm (render/CameraViews.h): the project file round trip, old and damaged
// files, and the focal length <-> field of view maths.
#include "TestHarness.h"

#include "render/CameraViews.h"

#include <cmath>

using namespace sf;

TEST(lens_mm_and_fov_round_trip) {
    for (float mm : {15.0f, 24.0f, 35.0f, 50.0f, 85.0f, 135.0f, 300.0f})
        CHECK(std::abs(fovToFocal(focalToFov(mm)) - mm) < 1e-3f * mm);
    // 50 mm on a 24 mm tall frame is 27 degrees; 24 mm is 53; longer lenses see less.
    CHECK(std::abs(glm::degrees(focalToFov(50.0f)) - 26.99f) < 0.05f);
    CHECK(std::abs(glm::degrees(focalToFov(24.0f)) - 53.13f) < 0.05f);
    CHECK(focalToFov(135.0f) < focalToFov(85.0f));
    CHECK(clampFocal(5.0f) == kMinFocalMm);
    CHECK(clampFocal(900.0f) == kMaxFocalMm);
    // Every slider value is a field of view the camera accepts (Camera range 0.05 - 3 radians).
    CHECK(focalToFov(kMinFocalMm) < 3.0f && focalToFov(kMaxFocalMm) > 0.05f);
}

TEST(saved_views_round_trip) {
    std::vector<NamedCamera> views;
    Camera a;
    a.target = glm::vec3(1.0f, -2.0f, 3.0f);
    a.distance = 7.5f;
    a.yaw = 0.4f;
    a.pitch = -0.3f;
    a.roll = 0.2f;
    a.fovY = focalToFov(85.0f);
    a.ortho = true;
    a.shift = glm::vec2(0.25f, -0.5f);
    views.push_back({"Hero", a});
    Camera b;
    views.push_back({"Profile", b});

    // Through the text of a saved project, not just the in-memory tree.
    Json parsed;
    std::string error;
    CHECK(Json::parse(savedViewsToJson(views).dump(), parsed, error));
    const std::vector<NamedCamera> back = savedViewsFromJson(parsed, Camera());
    CHECK(back.size() == 2);
    CHECK(back[0].name == "Hero" && back[1].name == "Profile");
    const Camera& c = back[0].camera;
    CHECK(std::abs(c.target.x - 1.0f) < 1e-5f && std::abs(c.target.y + 2.0f) < 1e-5f && std::abs(c.target.z - 3.0f) < 1e-5f);
    CHECK(std::abs(c.distance - 7.5f) < 1e-5f && std::abs(c.yaw - 0.4f) < 1e-5f && std::abs(c.pitch + 0.3f) < 1e-5f);
    CHECK(std::abs(c.roll - 0.2f) < 1e-5f && std::abs(c.fovY - a.fovY) < 1e-5f && c.ortho);
    CHECK(std::abs(c.shift.x - 0.25f) < 1e-5f && std::abs(c.shift.y + 0.5f) < 1e-5f);
    CHECK(!back[1].camera.ortho);
}

TEST(saved_views_old_and_damaged_files_open) {
    // No "views" at all (a project from before saved views), or not an array: no views, no error.
    CHECK(savedViewsFromJson(Json(), Camera()).empty());
    CHECK(savedViewsFromJson(Json::object(), Camera()).empty());

    // An entry from the first saved-view version: no roll, ortho or lens shift. It opens upright, in perspective.
    Json old;
    std::string error;
    CHECK(Json::parse(R"([{"name":"Old","target":[0,1,0],"distance":3,"yaw":1,"pitch":0.5,"fov_y":0.6}])", old, error));
    Camera base;
    base.roll = 0.7f;
    base.ortho = true; // (the open camera's own must not leak into a view that never said)
    base.shift = glm::vec2(0.3f);
    const auto v = savedViewsFromJson(old, base);
    CHECK(v.size() == 1);
    CHECK(v[0].camera.roll == 0.0f && !v[0].camera.ortho && v[0].camera.shift == glm::vec2(0.0f));
    CHECK(std::abs(v[0].camera.yaw - 1.0f) < 1e-6f && std::abs(v[0].camera.fovY - 0.6f) < 1e-6f);

    // A newer file's extra keys and entries that are not views are skipped without a fuss.
    Json mixed;
    CHECK(Json::parse(R"([7, {"name":""}, {"name":"A","future_key":[1,2],"distance":-5,"fov_y":99,"shift_x":9},
                          {"nope":1}, {"name":"B"}])", mixed, error));
    const auto m = savedViewsFromJson(mixed, Camera());
    CHECK(m.size() == 2 && m[0].name == "A" && m[1].name == "B");
    // and numbers out of range are brought in: a view that shows nothing can't be saved by a damaged file
    CHECK(m[0].camera.distance > 0.0f && m[0].camera.fovY <= 3.0f && m[0].camera.shift.x == 1.0f);
}

TEST(saved_views_written_keys_are_the_old_ones) {
    // A project saved now opens in an older version: the entry carries only keys that version reads.
    Camera c;
    const Json j = savedViewsToJson({{"V", c}});
    CHECK(j.size() == 1 && j[0].isObject());
    for (const char* key : {"name", "target", "distance", "yaw", "pitch", "roll", "fov_y", "ortho", "shift_x", "shift_y"})
        CHECK(!j[0][key].isNull());
}

TEST(three_quarter_view_and_silhouette_camera) {
    Camera c;
    c.ortho = true;
    c.roll = 0.5f;
    c.distance = 9.0f;
    lookThreeQuarter(c);
    CHECK(!c.ortho && c.roll == 0.0f && c.yaw > 0.0f && c.pitch < 0.0f && c.distance == 9.0f);

    // The silhouette keeps the direction and the lens and ignores the main view's zoom and pan.
    AABB box;
    box.expand(glm::vec3(-1.0f, 0.0f, -1.0f));
    box.expand(glm::vec3(1.0f, 4.0f, 1.0f));
    Camera main = c;
    main.shift = glm::vec2(0.4f);
    main.distance = 0.5f;
    main.target = glm::vec3(50.0f);
    const Camera s = silhouetteCamera(main, box, 1.0f);
    CHECK(s.yaw == main.yaw && s.pitch == main.pitch && s.fovY == main.fovY);
    CHECK(s.shift == glm::vec2(0.0f));
    Camera zoomed = main;
    zoomed.distance = 30.0f;
    zoomed.target = glm::vec3(-8.0f);
    CHECK(silhouetteCamera(zoomed, box, 1.0f).distance == s.distance);
    // Nothing is ever cut off and the outline fills the window: every corner of the scene lands inside the picture and
    // the farthest one near its edge, in any direction, lens, projection and window shape.
    AABB tall;
    tall.expand(glm::vec3(-0.2f, -5.0f, -0.6f));
    tall.expand(glm::vec3(0.9f, 5.0f, 0.3f));
    for (const AABB& b : {box, tall})
        for (const float aspect : {0.4f, 1.0f, 2.5f})
            for (const float yaw : {0.0f, 0.6f, 2.3f, -1.2f})
                for (const float pitch : {0.0f, -0.7f, 1.5f})
                    for (const float mm : {15.0f, 50.0f, 300.0f})
                        for (const bool ortho : {false, true}) {
                            Camera from;
                            from.yaw = yaw, from.pitch = pitch, from.fovY = focalToFov(mm), from.ortho = ortho;
                            const Camera fit = silhouetteCamera(from, b, aspect);
                            const glm::mat4 vp = fit.projection() * fit.view();
                            float reach = 0.0f;
                            for (int i = 0; i < 8; ++i) {
                                const glm::vec4 p = vp * glm::vec4(i & 1 ? b.max.x : b.min.x, i & 2 ? b.max.y : b.min.y,
                                                                   i & 4 ? b.max.z : b.min.z, 1.0f);
                                CHECK(p.w > 0.0f);
                                reach = std::max({reach, std::abs(p.x / p.w), std::abs(p.y / p.w)});
                                CHECK(std::abs(p.z) <= p.w); // (nor by the near or far plane)
                            }
                            CHECK(reach < 0.95f);
                            CHECK(reach > 0.9f);
                        }
    // an empty scene leaves the camera as it was
    CHECK(silhouetteCamera(main, AABB(), 1.0f).target == main.target);
}
