// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Blender bridge: SculptForge and the SculptForge add-on for Blender
// (addons/blender) exchange meshes through a per-user folder, the way Bridge apps
// do . Meshes travel as Bridge files (io/BridgeIO.h: quads, UVs,
// vertex paint, mask, face groups); a small JSON manifest per direction lists the
// objects, their Blender names and transforms, and a revision number so each
// side sees what is new. No sockets: each side polls the other's manifest.
// docs/blender.md describes the folder and the manifest.
//
//   <root>/to_sculptforge/manifest.json + r<rev>_<k>.<ext>   written by Blender
//   <root>/to_blender/manifest.json     + r<rev>_<k>.<ext>   written by SculptForge
//   <root>/app.json    where SculptForge is installed (the add-on starts it)
//   <root>/alive.json  SculptForge's heartbeat, so the add-on knows it is running
#pragma once

#include "core/Splats.h"
#include "io/MeshObject.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// One object in a manifest.
struct BridgeObject {
    std::string name;            // the Blender object name (UTF-8, exact): the Part's bridgeName
    std::string file;            // Bridge file name inside the manifest's folder
    bool hasMatrix = false;      // the mesh is in object space and `matrix` places it in the scene
    glm::dmat4 matrix{1.0};      // Blender's matrix_world (Z-up, metres; glm column-major)
    std::string shapes;          // optional: blend shapes file (writeBridgeShapes) beside the Bridge
    // A linked copy (sent by SculptForge): the name of the object whose mesh it shares. `file` is that object's file;
    // `matrix` places this copy. A sender that writes `hasMatrix` for a mesh sends it in object space.
    std::string instanceOf;
    // Optional: Divide levels for the Multires modifier (io/BlenderMultires.h). `file` then holds the base mesh,
    // `levelsTop` the top level and `levelsPure` the same level without detail (Bridge files).
    int levels = 0;
    std::string levelsTop, levelsPure;
};

// A Gaussian splat capture in a manifest ("splats", beside "objects": older readers skip the key). The file is a
// standard 3DGS PLY (SH kept) holding the splats as they are in the object's own space, so nothing is rotated or
// baked on the way; `matrix` places the object, as for meshes.
struct BridgeSplats {
    std::string name;            // the Blender object name
    std::string file;            // PLY file name inside the manifest's folder
    bool hasMatrix = false;
    glm::dmat4 matrix{1.0};      // Blender's matrix_world (Z-up, metres)
};

// The add-on version this SculptForge comes with (addons/blender/sculptforge_bridge/blender_manifest.toml; build_addon.py
// --check keeps them equal). The app writes it into app.json; the add-on writes its own into addon.json and its
// manifests; each side says so in plain words when the other one is older (blenderAddonNotice, exchange.addon_notice).
inline constexpr const char* kBlenderAddonVersion = "1.3.1";

struct BridgeManifest {
    int64_t revision = 0;        // changes on every send (each side keeps the last one it loaded)
    std::string sender;          // "blender" or "sculptforge"
    std::string senderVersion;
    std::string addonVersion;    // the add-on's own version in what it sends (empty before add-on 1.3.1)
    std::vector<BridgeObject> objects;
    std::vector<BridgeSplats> splats;
};

// The exchange folder: $SCULPTFORGE_BLENDER_EXCHANGE, else <app data>/blender
// (~/.local/share/SculptForge/SculptForge/blender, %APPDATA%\SculptForge\SculptForge\blender,
// ~/Library/Application Support/SculptForge/SculptForge/blender). The add-on computes the same path.
// Inside a Flatpak the app's own data folder is private (~/.var/app/<id>/data), so the folder is the host's:
// $HOST_XDG_DATA_HOME, else ~/.local/share.
std::string blenderExchangeRoot();
// Inside a Flatpak: the launcher Flatpak exports for the app (<installation>/exports/bin/<id>), which the add-on
// can start from outside the sandbox. `flatpakInfo` is the text of /.flatpak-info; empty when it names no
// installation.
std::string flatpakHostLauncher(const std::string& flatpakInfo);
std::string blenderInbox(const std::string& root);  // <root>/to_sculptforge
std::string blenderOutbox(const std::string& root); // <root>/to_blender
std::string bridgeManifestPath(const std::string& folder); // <folder>/manifest.json

bool parseBridgeManifest(const std::string& text, BridgeManifest& out, std::string& error);
// Format version 1, or 2 when an object is placed by its matrix_world or shares another's mesh (instance_of): add-ons
// before 1.3.0 ignore both and would stack the objects at the origin, so version 2 makes them say "update the add-on"
// (1.3.0, the 0.16.16 beta.1 add-on, says so too: it reads only version 1).
std::string writeBridgeManifest(const BridgeManifest& manifest);
bool readBridgeManifest(const std::string& path, BridgeManifest& out, std::string& error);

// Blender is Z-up, SculptForge Y-up, both in metres: p_sf = (x, z, -y). These convert points and
// Blender object matrices (M_sf = A * M_blender * A^-1).
glm::dvec3 blenderToSculptForge(const glm::dvec3& p);
glm::dvec3 sculptForgeToBlender(const glm::dvec3& p);
glm::dmat4 blenderMatrixToSculptForge(const glm::dmat4& m);
glm::dmat4 sculptForgeMatrixToBlender(const glm::mat4& m); // and back: M_blender = A^-1 * M_sf * A
// A splat object's placement: SculptForge's SplatCloud::transform for splats in a Blender object's space with
// matrix_world `m` (the axes turn the object into the scene; the splats themselves stay as they are, so
// view-dependent colour keeps pointing the right way). Scale is made uniform (the cube root of |det|) and the
// rotation orthonormal: a splat cloud's placement cannot hold more. And back.
glm::mat4 splatPlacementFromBlender(const glm::dmat4& m);
glm::dmat4 splatMatrixToBlender(const glm::mat4& placement);

// Blend shapes (sculpt layers) for the add-on's shape keys, sent beside an object's Bridge (which then holds the base
// shape, every layer at zero). Little endian: "SFSHAPES", u32 version 1, u32 vertex count, u32 shape count, then per
// shape u32 name length, the name (UTF-8), f32 weight, u32 count N, u32[N] vertex indices, f32[3N] offsets in
// Blender's axes (Z up, metres, world space).
struct BridgeShape {
    std::string name;
    float weight = 0.0f;
    std::vector<uint32_t> index;
    std::vector<glm::vec3> offset; // Blender axes
};
bool writeBridgeShapes(const std::string& path, const Mesh& mesh, std::string& error);
bool readBridgeShapes(const std::string& path, uint32_t& vertexCount, std::vector<BridgeShape>& out, std::string& error);
// Sculpt layers on `mesh` from shape keys: the mesh's positions are the Basis (the base shape), each shape a layer
// of its offsets (Blender's axes; `linear` is the object's matrix as SculptForge uses it, applied to the offsets),
// named and weighted like the key. Replaces the mesh's layers.
void setLayersFromShapes(Mesh& mesh, const std::vector<BridgeShape>& shapes, const glm::dmat3& linear);

// Loads what Blender sent (<root>/to_sculptforge): every object's Bridge, moved by its matrix into place, named
// after its Blender object. `manifest` receives the manifest (for its revision). A Gaussian splat object goes to
// `splats` (the first one: a scene holds one capture) when it is given, with its placement and name; `splatsFound`
// says one arrived.
bool blenderReceive(const std::string& root, std::vector<MeshObject>& out, BridgeManifest* manifest,
                    std::string& message, SplatCloud* splats = nullptr, bool* splatsFound = nullptr);

// Writes the objects to <root>/to_blender with the next revision. A Part that was moved (MeshObjectRef::transform) goes
// in its own space with `matrix_world` (Blender's axes); the copies linked to it (MeshObjectRef::instanceOf) name its
// file and the object ("instance_of") and carry only their matrix, so Blender shares one mesh among them. Meshes
// without a transform are in world space, so the add-on puts each back into its object's own space. The files of
// earlier sends are removed. Names are kept exactly (duplicates
// get .001, .002... as Blender would name them); `sentNames` receives them.
// `splats` (when not empty) goes along as a PLY with its placement; the cloud's name is the Blender object's.
bool blenderSend(const std::vector<MeshObjectRef>& objects, const std::string& root, std::string& message,
                 std::vector<std::string>* sentNames = nullptr, int64_t* revision = nullptr,
                 const SplatCloud* splats = nullptr);

// Modification time of a file (0 when missing), for cheap polling.
long long bridgeFileTime(const std::string& path);
// The revision of the manifest in `folder`, or -1 when there is none.
int64_t bridgeRevision(const std::string& folder);

// Records where SculptForge is installed (<root>/app.json), so the add-on can start it. Writes only when the
// content changes.
// It also names the add-on version this SculptForge comes with (kBlenderAddonVersion), for the add-on's own notice.
void writeBridgeAppInfo(const std::string& root, const std::string& executable, const std::string& version);
// "" when the add-on is current or has never been used; else a plain sentence saying the Blender add-on (its
// <root>/addon.json, or a send from Blender without one: older than 1.3.1) is older than kBlenderAddonVersion and how
// to update it. Send and receive add it to their message; File > Blender shows it.
std::string blenderAddonNotice(const std::string& root);
// The heartbeat (<root>/alive.json: process id and time); the add-on treats SculptForge as running while it
// is fresh. `remove` deletes it (on exit).
void writeBridgeHeartbeat(const std::string& root, bool remove = false);

} // namespace sf
