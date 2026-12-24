// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
class TiledChannel;

// Grayscale stamp that shapes a brush's falloff ("alpha"). An empty
// alpha is the plain round smoothstep falloff, so brushes behave exactly as
// without one. Built-ins: Round (empty), Square, Noise and twelve patterns made
// in code (Pores, Cracks, Scales, Rivets, Stitches, Fabric Weave, Bark, Rock
// Strata, Wrinkles, Skin Folds, Hair Strands, Dot Grid; #43; Cobblestone, Leather
// Grain, Hex Plates, Knit, Bolt, Chips for the brush packs; the wood set; the Creature Skin set, core/CreatureSkin.h,
// made at 2048 px when a brush first needs one), and the catalogue's families (core/AlphaCatalog.h, 1024 px, also made
// when first needed); anything else comes from an image's luminance (transparent pixels count as black).
struct BrushAlpha {
    std::string name = "Round";
    int width = 0, height = 0;
    std::vector<float> values; // 0..1, row-major, row 0 at the top
    // An image alpha's file and whether it was inverted (brush_set_alpha path=...), so a brush's settings can
    // bring it back (core/BrushSettings.h). Empty for the built-ins.
    std::string path;
    bool inverted = false;
    // Tile (#76, core/AlphaOptions.h): the alpha repeated tileX x tileY times inside the stamp (1 x 1: once).
    int tileX = 1, tileY = 1;
    // A Creature Skin or catalogue pick whose full alpha is still being made (BrushAlpha::setDeferCreature): this is its tile until
    // finishCreature swaps it. A tile asked for as one (builtinPreview, the previews) is never pending.
    bool pending = false;
    bool tiled() const { return tileX > 1 || tileY > 1; }
    // An image over kAlphaFullFrom px a side keeps its full resolution here at the file's own bit depth (core/BigImage.h; 16K at
    // 16 bits is 512 MB, never a float copy): sample() and so every dab read it, while `values` (and width / height) stay the
    // downscaled copy that the previews and the GPU use. Copies share it. Its texels are x fullScale + fullBias (a float map
    // outside 0..1 is stretched to its own range), then inverted when `inverted`.
    // `mips`: its 2 x 2 box-filtered levels while they are over kAlphaFullFrom px (8K: one, 4K; 32K: three), so a dab whose vertices lie
    // several texels apart reads a level that has that detail averaged out, never the aliasing (moire) of a texel per vertex.
    std::shared_ptr<const TiledChannel> full;
    std::vector<std::shared_ptr<const TiledChannel>> mips;
    float fullScale = 1.0f, fullBias = 0.0f;
    static constexpr int kAlphaFullFrom = 2048;

    bool empty() const { return values.empty(); }
    // u, v in brush-local -1..1 (v points up); 0 outside the stamp.
    // `footprint`: the spacing of the points being sampled, in the same units (1 = half the stamp); a big image is read at the
    // level that spacing can show (0 = unknown: the downscaled copy `values`, as for any image up to kAlphaFullFrom).
    float sample(float u, float v, float footprint = 0.0f) const;
    // What a dab uses: sample() x alphaFalloff (Falloff, -1..1; #60). Empty = brushFalloff with `focal`.
    float stamp(float u, float v, float focal, float footprint = 0.0f) const;
    // The footprint of `count` points spread over a disc `reach` stamp radii wide (a dab's region: its vertices).
    static float footprintOf(size_t count, float reach);

    static BrushAlpha round();
    static BrushAlpha square();
    // A flat strip: full along its length (its top and bottom edges meet the next copy with no dip), soft at the sides. Roll's band.
    static BrushAlpha band();
    static BrushAlpha noise(uint32_t seed = 1);
    // Round, Square, Noise, the classic patterns and the Creature Skin tiles, generated on first use. The catalogue is
    // not in it (it would be made all at once): libraryNames() lists every built-in.
    static const std::vector<BrushAlpha>& builtins();
    // Every built-in's name: builtins()'s, then the catalogue's.
    static const std::vector<std::string>& libraryNames();
    // The families a browser groups them by, in order, and a built-in's family ("" for unknown names).
    static const std::vector<std::string>& libraryFamilies();
    static std::string familyOf(const std::string& name);
    // What the lists show and search, made once, in libraryNames()' order.
    struct Info {
        std::string name, lowerName, help, family, lowerFamily, words; // words: searchWords()
    };
    static const std::vector<Info>& library();
    // Other words the alpha filters find a built-in by, lower case ("" for most).
    static std::string searchWords(const std::string& name) { return name == "Impact Hole" ? "bullet hole" : ""; }
    // Made only when needed (Creature Skin and the catalogue): builtin() may give its tile first (pending).
    static bool isLarge(const std::string& name);
    // A built-in by name, ignoring case, spaces, '_' and '-' ("none" = Round); false for unknown names. A Creature
    // Skin alpha comes at full size (made on the first call, then kept); builtins() holds only their tiles.
    static bool builtin(const std::string& name, BrushAlpha& out);
    // The pickers' copy (a Creature Skin alpha's 128 px tile; the others as made): for previews, never for strokes.
    static bool builtinPreview(const std::string& name, BrushAlpha& out);
    // A built-in's own spelling ("fabric_weave" -> "Fabric Weave"), empty for unknown names; makes nothing.
    static std::string builtinName(const std::string& name);
    // Starts making a Creature Skin alpha's full size in the background (once; a no-op for other names), so the pick
    // that follows finds it made: the pickers call it while the pointer rests on its tile.
    static void prefetch(const std::string& name);
    // The app's mode (off for scripts and tests): builtin() gives a Creature Skin alpha that isn't made yet as its tile
    // at once and makes the full one in the background; finishCreature swaps it in: when made (wait = false, each frame)
    // or now (wait = true, at a stroke's start, so no stroke uses a tile). True when `a` changed.
    static void setDeferCreature(bool defer);
    // The kept full-size Creature Skin alpha `a` is a copy of (untiled), to share instead of copying 16 MB (a stroke's
    // snapshot); null for anything else.
    static std::shared_ptr<const BrushAlpha> shared(const BrushAlpha& a);
    static bool finishCreature(BrushAlpha& a, bool wait);
    // True once after a full-size make failed (out of memory): the brush keeps its tile; the app says so.
    static bool takeMakeFailure();
    static void failNextMakeForTest(int afterMs); // -1: none
    // The set a built-in belongs to in the lists: "Creature Skin", or empty for the classic ones.
    static std::string builtinGroup(const std::string& name);
    // A built-in pattern made at `size` x `size` (the Stencil's, which spans the view: 128 shows its pixels there).
    static bool builtinAt(const std::string& name, int size, BrushAlpha& out);
    // One line on what a built-in is for (empty for unknown names), and all their names for messages.
    static std::string builtinHelp(const std::string& name);
    static std::string builtinNames();
    // Luminance x alpha, downscaled to at most 512 px; `invert` swaps black and white.
    static BrushAlpha fromImage(const Image& image, std::string name, bool invert = false);
    // An image file as an alpha (path and inverted set), box-filtered to at most `maxSide` px: PNG (16-bit kept at
    // full precision), OpenEXR (half or float; values outside 0..1 are stretched to the image's own range), and JPG,
    // BMP, TGA, PSD, GIF. False with `error` when the file can't be read. Over 2048 px a side (up to 32K) the image is also kept
    // at full resolution for sampling (`full`; first channel, so save it as greyscale), `maxSide` then only sizes `values`;
    // one that does not fit the free memory is refused with the size it needs.
    static bool fromBigFile(const std::string& path, std::string name, bool invert, BrushAlpha& out, std::string& error, int maxSide);
    static bool fromFile(const std::string& path, std::string name, bool invert, BrushAlpha& out, std::string& error,
                         int maxSide = 2048);
};

// Registers brush_set_alpha (and future brush-option commands) with the registry.
void registerBrushCommands(CommandRegistry& registry);

} // namespace sf
