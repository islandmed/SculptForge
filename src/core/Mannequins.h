// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mannequins (requested by nana on Discord): ready-made posable figures. Each is a Forge Sphere armature (core/ForgeSpheres.h)
// with named joints, modelled here from general proportion rules (the heads-tall canon for the bodies), so it
// inserts as an ordinary Forge Sphere Part: pose it, Preview the skin, Make Mesh to sculpt it.
//
// A pose is the direction each named joint points from the sphere it grows from (world space, unit length): it
// keeps the figure's own link lengths, so a pose saved on one adult body fits the others. Applying a pose turns
// each listed joint's branch about its parent, parents first, so joints the pose doesn't name follow rigidly.
// Pose files are small JSON in the user library (Poses/); the starter poses are built in.
#pragma once

#include "core/Json.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace sf {

class CommandRegistry;

struct MannequinFigure {
    const char* id;          // "body-neutral" (mannequin_insert figure=)
    const char* name;        // "Adult Body (Neutral)"
    const char* family;      // which poses fit: "body", "hand", "head", "quadruped", "bird"
    const char* description; // one line for tooltips
};

const std::vector<MannequinFigure>& mannequinFigures();
// By id, name or family ("body" finds the neutral body), case-insensitive; null if none.
const MannequinFigure* findMannequinFigure(std::string_view idOrName);
// The figure's armature in its rest pose, every joint named: standing on y = 0, centred on x = z = 0, facing +z,
// its largest extent `size` long.
std::vector<ForgeSphere> mannequinRig(const MannequinFigure& figure, float size = 2.0f);
// The family of an armature from its joint names ("body" when it has a pelvis and knees, ...); "" for none.
std::string mannequinFamily(const std::vector<ForgeSphere>& spheres);

// The bounds of the spheres (their surfaces, not only the centres).
AABB forgesphereBounds(const std::vector<ForgeSphere>& spheres);
// Every sphere growing from `i`, and `i`, as flags.
std::vector<char> forgesphereBranch(const std::vector<ForgeSphere>& spheres, int i);

// The joint mirroring `i` across x = 0: by name (left_ <-> right_) on a named armature, else where its mirror
// sits (forgesphereMirror); -1 for none, `i` itself for a joint on the centre line.
int mannequinTwin(const std::vector<ForgeSphere>& spheres, int i);

// Turns sphere `i` and everything growing from it by `angle` radians about the line through `pivot` along `axis`
// (unit length). With sym.x its twin's branch turns the mirrored way about the mirrored pivot. False for an index
// out of range or a zero axis.
bool forgesphereRotateBranch(std::vector<ForgeSphere>& spheres, int i, const glm::vec3& pivot, const glm::vec3& axis,
                             float angle, Symmetry sym);
// Points joint `i` along `dir` from its parent (its link keeps its length), turning its branch about the parent
// by the smallest rotation; the twin mirrors it with sym.x. False for the root, a bad index or a zero direction.
bool forgesphereAim(std::vector<ForgeSphere>& spheres, int i, const glm::vec3& dir, Symmetry sym);

struct MannequinPose {
    std::string name;
    std::string family;                      // "body", ...: which figures it was made on ("" = any)
    std::map<std::string, glm::vec3> joints; // joint name -> unit direction from its parent
};
constexpr const char* kPoseFormat = "sculptforge-pose";
constexpr const char* kPoseExtension = ".sfpose";
constexpr size_t kPoseMaxBytes = 1u << 20, kPoseMaxJoints = 1024; // a pose file or text; its joints (names <= 64 bytes)

// The pose of an armature: every named joint but the root.
MannequinPose mannequinPoseOf(const std::vector<ForgeSphere>& spheres, const std::string& name);
// Applies `pose` (parents first); returns how many joints it set. Joints the pose doesn't name follow their parents.
int mannequinApplyPose(std::vector<ForgeSphere>& spheres, const MannequinPose& pose);
Json mannequinPoseToJson(const MannequinPose& pose);
// False with `error` for something that isn't a pose (wrong format, bad directions).
bool mannequinPoseFromJson(const Json& json, MannequinPose& pose, std::string& error);
bool saveMannequinPose(const std::string& path, const MannequinPose& pose, std::string& error);
bool loadMannequinPose(const std::string& path, MannequinPose& pose, std::string& error);

// The built-in poses for a family ("body": A-pose, T-pose, Standing, Sitting, Walking; "hand": Open, Fist, Point);
// made once per family and kept.
const std::vector<MannequinPose>& mannequinStarterPoses(const std::string& family);
// A starter pose by name (case-insensitive, spaces and dashes ignored: "tpose" finds T-pose) for `family`; null if none.
const MannequinPose* findStarterPose(const std::string& family, std::string_view name);

// The library's figure files: <dir>/<id>.sfproj, each one Forge Sphere Part showing its skin (the Library's
// thumbnail), written when missing. False with `error` on the first failure.
bool writeMannequinFiles(const std::string& dir, std::string& error);
std::string mannequinFilePath(const std::string& dir, const MannequinFigure& figure);
// The figure `path` is the library file of (in `dir`), or null.
const MannequinFigure* mannequinForPath(const std::string& dir, const std::string& path);

// mannequin_insert, mannequin_list, pose_set, pose_save.
void registerMannequinCommands(CommandRegistry& registry);

} // namespace sf
