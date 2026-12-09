// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Apply Displacement Map (Tool > Reshape, command displace_map): the active Part's vertices move along their normals by a
// height map sampled through the Part's UVs. A map may be 16K or 32K a side: it is read through a DisplaceSource, which
// keeps the file's own bit depth and reads texels on demand, so nothing here holds a float copy of it.
//   height = (texel - midlevel) x strength   (strength in scene units; midlevel 0.5, or 0 for a 0..1 map that only rises)
// A vertex whose corners lie on both sides of a UV seam gets the average of its corners' samples, so a seam never opens.
// UDIM sets: each triangle samples the tile its UV centre lies in (one map per tile, loaded one at a time). The mask
// holds (a vertex moves by (1 - mask) x height) and hidden faces stay.
#pragma once

#include "core/Commands.h"
#include "core/Mesh.h"

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sf {

// A height map's texels, read on demand. Row 0 is the top of the image (v = 1).
class DisplaceSource {
public:
    virtual ~DisplaceSource() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    // The texel as the file holds it: 0..1 for 8- and 16-bit maps, the stored value for float maps.
    virtual float texel(int x, int y) const = 0;
};

// Bilinear sample at (u, v), v = 0 at the bottom. Inside 0..1 the edge texels hold; outside, `wrap` repeats the map
// (a plain map under UVs past 0..1) and otherwise the edge holds (a UDIM tile).
float displaceSample(const DisplaceSource& map, float u, float v, bool wrap);

struct DisplaceSettings {
    std::string path;        // the map (png, jpg, exr, tif); with `udim`, the name of one tile (see displaceTilePath)
    float strength = 1.0f;   // scene units from midlevel to white (negative: inside out)
    float midlevel = 0.5f;   // the texel value that does not move the surface
    bool udim = false;       // path names a UDIM set: one map per tile the UVs lie in
};

struct DisplaceResult {
    std::vector<glm::vec3> positions; // every vertex, moved (hidden ones stay)
    size_t moved = 0;                 // vertices whose position changed
    int tilesUsed = 0;                // maps sampled
    int tilesMissing = 0;             // UDIM tiles the UVs lie in whose map could not be read (those triangles stay flat)
    uint64_t mapTexels = 0;           // texels of the maps over the UV area the mesh covers
    uint64_t trianglesNeeded = 0;     // triangles that show that much of the map (two per texel)
    bool coarse = false;              // the mesh has too few triangles for the map
    std::string warning;              // what to tell the person (empty: nothing)
};

// Gives the map of a UDIM tile (1001 for a plain map), or null with `error`. Called once per tile, tiles in order; the
// previous tile's map is released first.
using DisplaceLoader = std::function<std::shared_ptr<const DisplaceSource>(int tile, std::string& error)>;

// The positions `m` takes with the map applied (`m` is left alone). False with `error` when the mesh has no UVs or no
// map could be read.
bool displaceMapPositions(const Mesh& m, const DisplaceSettings& s, const DisplaceLoader& load, DisplaceResult& out,
                          std::string& error);

// The triangles of `m` that lie in each UDIM tile by their UV centre (sorted tile numbers). With `udim` off: {1001}.
std::vector<int> displaceTiles(const Mesh& m, bool udim);

// The file of a UDIM tile: "<UDIM>" in the path becomes the tile number, else the last 4-digit number 1001..1999 between
// separators (rock.1002.exr, rock_1002.png). Empty when the path has neither.
std::string displaceTilePath(const std::string& path, int tile);
bool displacePathHasTile(const std::string& path);

// How many Subdivide levels (each x4 triangles) bring a mesh of `triangles` up to `needed`, at most as many as stay
// under the triangle cap (0 when it already has enough or cannot grow).
int displaceSubdivideLevels(uint64_t triangles, uint64_t needed);

// The map file at its own depth in memory (core/BigImage.h TiledChannel; channel 0), or null with `error`: a map that
// does not fit the free memory is refused with the size it needs, before anything is allocated.
std::shared_ptr<const DisplaceSource> loadDisplaceSource(const std::string& path, std::string& error);

// displace_map.
void registerDisplaceCommands(CommandRegistry& registry);

} // namespace sf
