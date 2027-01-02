// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CardSteps.h"
#include "core/EnvironmentMath.h"
#include "core/LitSphere.h"
#include "core/Mesh.h"
#include "core/PartGlass.h"
#include "core/Reference.h"
#include "core/Splats.h"
#include "core/Symmetry.h"
#include "core/UploadOrder.h"
#include "render/AfterLift.h"
#include "render/LiveShade.h"
#include "render/BufferUpload.h"
#include "render/CardKept.h"
#include "render/GrabWeights.h"
#include "render/Camera.h"
#include "render/Clusters.h"
#include "render/GL.h"
#include "core/ScreenSculpt.h"
#include "render/Ghost.h"
#include "render/Occlusion.h"
#include "render/ProgramMaking.h"
#include "render/ScreenStroke.h"
#include "render/StillRender.h"

#include <chrono>
#include <atomic>
#include <map>
#include <set>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <future>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sf {

class MicroRenderer;

// An added view light (RenderSettings::lights).
struct ViewLight {
    enum class Role : uint8_t { Key = 0, Fill = 1, Rim = 2 };
    Role role = Role::Key;
    float yaw = 0.0f, pitch = 0.0f; // degrees, as RenderSettings::lightYaw / lightPitch (view space)
    glm::vec3 color{1.0f};         // linear RGB
    float intensity = 1.0f;        // 0..3
    bool shadows = false;          // the view's cast shadows come from this light (one light at most; a Key starts so)
};
constexpr int kMaxViewLights = 4;
constexpr float kXrayMinOpacity = 0.03f; // X-Ray at 100% See-through still leaves a faint ghost (never an invisible Part)
// What a light of that role starts as: the key from the upper left front, a cool fill from the right, a rim from
// behind and above. The names are what the interface shows.
ViewLight viewLightPreset(ViewLight::Role role);
const char* viewLightRoleName(ViewLight::Role role);    // "Key", "Fill", "Rim"
bool parseViewLightRole(const std::string& text, ViewLight::Role& out); // either name, any case
// The direction towards the light in view space (yaw / pitch as lightRotation turns it from straight ahead).
glm::vec3 viewLightDirection(float yawDegrees, float pitchDegrees);
// Balance of the added lights: the factor every light's colour is scaled by so that together they add one light's worth
// of exposure (their luminance-weighted intensities sum to at most the strongest light's own intensity, or 1 if that is
// less). 1 with no light or one light: a single light is exactly what its slider says; four at their presets share it
// instead of washing the model out.
float viewLightsBalance(const std::vector<ViewLight>& lights);
// The share of the light a cast shadow takes away: the light's own share `base` times RenderSettings::shadowStrength,
// at most 1 (black).
float shadowDarknessFor(float base, float strength);

struct RenderSettings {
    bool wireframe = false;
    glm::vec3 baseColor{0.62f, 0.58f, 0.53f}; // Studio's colour: a warm clay grey, like the default Soft Clay
    bool showVertexPaint = true;   // vertex colours replace baseColor when the mesh has them
    // The active colour tints the Lit Sphere material on meshes with no vertex paint (Color palette, as the classic
    // main colour does): materialTint multiplies the material there, white leaves it as it is (materialTintFor).
    bool colorTintsMaterial = true;
    glm::vec3 materialTint{1.0f};
    bool showTexture = true;     // with showVertex paint: a Part's painted texture (core/Texture.h) multiplies in
    bool showMask = true;        // masked areas render darker
    float maskDarkness = 0.7f;   // how dark: 0 = no tint .. 1 = darkest (Preferences > Interface > Mask darkness)
    bool maskColorCustom = false; // masked areas blend towards maskColor (linear) instead of darkening (Mask colour)
    glm::vec3 maskColor{0.20f, 0.22f, 0.30f};
    bool showFaceGroups = false; // colour each face group (see face groupColor)
    int litsphere = defaultLitSphere(); // built-in Lit Sphere material (core/Lit Sphere.h), Soft Clay; -1 = studio clay lighting
    bool showMesh = true;
    bool showMicro = true;      // a micro level is drawn (off: the base surface under it; strokes on it wait, App::beginStroke)
    bool showSplats = true;
    float splatOpacity = 1.0f; // global fade for using a capture as reference
    bool splatViewColor = true; // splats' view-dependent colour (SH degree >= 1); else their plain colour
    bool splatShPerVertex = false; // tests only: that colour per quad corner, not by the once-a-splat pre-pass
    bool dimInactive = true;   // Parts other than the active one render slightly darker
    bool motionProxy = false;  // the view is moving (Fast Navigation): draw big meshes' lighter proxy (render/Clusters.h)
    double stillSeconds = 0.0; // how long the view has been still (0 while it moves): coarse levels give way to full detail
    double idleSeconds = 0.0;  // ... and nobody touched the pen, mouse or keys (hovering counts as touching)
    bool stroking = false;     // a stroke runs (its dabs still landing): coarse levels stay
    // Offline frames (the timelapse, --render): always the full mesh, never its coarse levels. In the view a frame
    // too slow for the still budget stays coarse while edited clusters draw in full until their levels follow, so
    // a timelapse seeking through the history flipped between the two from frame to frame (Discord, 0.11.10).
    bool fullDetail = false;
    // Unlit (#168): every surface shows its base colour (vertex paint, texture, face groups) with no lighting, Lit Sphere
    // or PBR shading, for judging painted colour as stored. The mask tint, wireframe and the dimming stay.
    bool unlit = false;
    bool flatShading = false;  // the scene's shading (Material palette): faceted; Parts can override (core/Document.h)
    // Backface culling (#68, Tool > Viewport Look): back faces are never drawn, on any mesh (closed or not, from any
    // view). Off: they are skipped only where they can't show (a closed mesh seen from outside, Renderer::cull).
    bool backfaceCulling = false;
    // Floor grid (#115, View > Floor grid): a faint grid on the floor under the model (y = floorHeight, Y up; the
    // app keeps it at the lowest point of the visible Parts), its X and Z axes through the origin, fading with
    // distance. Drawn under every Part. Off by default.
    bool floorGrid = false;
    float floorHeight = 0.0f;
    // The view's background: the charcoal radial gradient (default) or one flat display (sRGB) colour (#21).
    bool gradientBackground = true;
    glm::vec3 backgroundColor{0.168f, 0.168f, 0.168f};
    // The gradient's colours (display sRGB): behind the model and at the edges. The interface look sets them
    // (Preferences > Interface > Look); these are the Classic look's charcoal.
    glm::vec3 gradientCentre{0.215f, 0.215f, 0.222f};
    glm::vec3 gradientEdge{0.106f, 0.106f, 0.114f};
    // Micro-displacement levels (render/MicroRenderer.h): the most triangles a frame draws for them (their level
    // of detail drops to fit; a hardware profile may set it), and the micro edge length to aim for on screen.
    size_t renderTriangleBudget = 0; // 0 = the view budget (render/Clusters.h viewTriangleBudget)
    float microTargetPx = 2.0f;
    // Viewport shading: Lit Sphere (the lit sphere or studio lights above) or PBR, which shades the material channels
    // (core/TextureChannels.h) with image-based lighting from an environment (core/EnvironmentMath.h): GGX
    // specular through a prefiltered environment and a BRDF table, diffuse from its SH9, exposure and a tone map.
    // Meshes without a PBR texture use pbrRoughness / pbrMetallic with their colour.
    enum class Shading : uint8_t { LitSphere, Pbr };
    Shading shading = Shading::LitSphere;
    int environment = 0;              // index into environments()
    float environmentRotation = 0.0f; // degrees about the up axis
    bool environmentFixedToView = false; // false: fixed in the world while the camera orbits; true: it turns with the view
    float exposure = 0.0f;            // stops
    ToneMap toneMap = ToneMap::Aces;
    bool environmentBackground = false; // show the environment behind the model (blurred by backgroundBlur)
    float backgroundBlur = 0.4f;        // 0 = sharp .. 1 = the roughest level
    float pbrRoughness = 0.45f, pbrMetallic = 0.0f;
    float pbrCavity = 0.5f; // how much the sculpt's creases darken under PBR (0 = physically plain)
    // View shadows and ambient occlusion (render/Occlusion.h): traced in the drawn view's depth, in the PBR view and,
    // with occlusionInLitSphere, the Lit Sphere and studio shading too. The app turns them on by the hardware tier
    // (App::applyViewEffects) and off while the view moves or a stroke runs where they would cost the frame.
    bool ambientOcclusion = false;
    float aoStrength = 0.8f; // 0..1
    float aoSoftness = 0.4f;  // 0..1: the blur's width
    bool shadows = false;     // the key light's cast shadows (PBR: the environment's brightest direction)
    float shadowSoftness = 0.35f;
    // Shadow strength (a member's request): a multiplier on how dark the cast shadows get. 1 = the darkness Shadows & AO
    // shipped with (the light's own share, Occlusion.h shadowDarkness), 2 = black shadows, 0 = none (shadowDarknessFor).
    float shadowStrength = 1.0f;
    bool occlusionInLitSphere = false;
    // Added lights (Material > Light > Lights): up to kMaxViewLights directional lights on top of the material's
    // own light (Lit Sphere / studio) or the environment (PBR), each a role it started as (Key, Fill, Rim), a
    // direction in view space (yaw / pitch as the light above: they turn with the camera), a linear colour and an
    // intensity. None by default: the view draws exactly as it did. The one with `shadows` on (a Key starts with
    // it) is the light the cast shadows come from (Shadows & AO). Saved in the project.
    std::vector<ViewLight> lights;
    // Lit Sphere and studio lighting (#80): the light turned from where the material has it, in degrees about the
    // view's up axis (yaw, + to the right) and its side axis (pitch, + up), its intensity (a multiplier) and an
    // ambient term that lifts the shadows (a share of the colour). The defaults leave the material as it is.
    float lightYaw = 0.0f, lightPitch = 0.0f;
    float lightIntensity = 1.0f, lightAmbient = 0.0f;
    // X-Ray (#80, #91): the other visible Parts are drawn see-through (only their nearest surface, at
    // xrayOpacity), so the active Part shows through them; with no other Part shown, the active one is see-through
    // (its nearest back and front faces). The "See-through" strength is 1 - xrayOpacity (the default 70% = today's look);
    // display only: no material, mesh or export reads it.
    bool xray = false;
    float xrayOpacity = 0.3f;
    // Glass Parts (core/PartGlass.h) show the opaque scene behind them bent by their index (screen-space refraction: one copy
    // of the colour target per frame while a glass Part is visible, mipmapped when one is frosted). Off: the scene behind is
    // seen straight, as slice 1 drew it (the Preferences > Performance switch for the floor tier).
    bool glassRefraction = true;
    // The 3D view's resolution as a share of the window's (#80): lower draws fewer pixels on slow GPUs and scales
    // the picture up (Renderer::drawView). 1 = full resolution.
    float resolutionScale = 1.0f;
    bool pbr() const { return shading == Shading::Pbr; }
};

// RenderSettings::lightYaw / lightPitch as a rotation of view-space directions (the shader's uLightRot).
glm::mat3 lightRotation(float yawDegrees, float pitchDegrees);

// A baked tangent-space normal map to preview on a mesh (core/Bake.h): RGB8 rows bottom-up, with the
// MikkTSpace tangent + sign of every triangle corner it was baked against. `serial` changes with the data.
struct NormalMapView {
    uint64_t serial = 0;
    int width = 0, height = 0;
    const std::vector<uint8_t>* rgb = nullptr;
    const std::vector<glm::vec4>* tangents = nullptr;
    bool flipGreen = false; // DirectX convention (green down)
};

// What the UV Editor shows on the model (app/PanelUvEditor.cpp): a colour per triangle (stretch, texel density,
// islands, the selection) and / or a checker on the UVs. `serial` changes whenever the colours or the checker do.
struct MeshOverlay {
    uint64_t serial = 0;
    std::vector<uint32_t> colors; // per triangle, 0xBBGGRR (sRGB); empty = the usual colours
    bool checker = false;         // a UDIM-tinted checker on the UVs instead of the base colour
    float checkerScale = 8.0f;    // checker squares per UV unit
};

// One mesh of the scene for Renderer::syncScene: a Part, keyed by its stable id. Linked Parts (#94) share one
// mesh: they come with the same id (their PartData key) and their own `model` matrices, and are drawn from one
// GPU slot, uploaded once.
struct SceneMesh {
    uint32_t id = 0;
    Mesh* mesh = nullptr;
    bool active = false; // gets mask darkening, face group colours and wireframe; never dimmed
    bool visible = true; // hidden meshes keep their GPU slot but aren't drawn (or uploaded)
    const NormalMapView* normalMap = nullptr; // shade with this normal map (needs the mesh's UVs)
    bool wireframe = false; // keep the wireframe's edges on the GPU (built on first need; draw() falls back to
                            // outlining the triangles, quad diagonals included, until they are)
    bool flat = false;      // flat shading: each triangle shows its own face normal (faceted)
    // The Lit Sphere it is shaded with: kLitSphereScene = the view's (RenderSettings::litsphere), else its own (a Part's
    // material, Document::partLitSphere): -1 Studio or a Lit Sphere index.
    int litsphere = kLitSphereScene;
    bool pbr = false;       // the view shades PBR: upload the texture's material channels and their tangents
    bool hideMicro = false; // draw the base surface, not the micro level on it (RenderSettings::showMicro)
    const MeshOverlay* overlay = nullptr; // the UV Editor's view of the active mesh (must outlive the frame)
    glm::mat4 model{1.0f}; // where the mesh is in the scene (Part::transform)
    PartGlass glass;       // the Part's glass look: drawn after the opaque Parts, farthest first (Part::glass)
    float ghost = 0.0f;    // > 0: drawn see-through at this opacity over the opaque Parts, its nearest surface only (a
                           // Boolean cutter over the preview's result, app/BooleanPreview.cpp)
};

// Part of the target the 3D view is drawn into (framebuffer pixels, origin bottom-left); the rest is
// cleared to `surround`. w == 0: the whole target.
struct RenderViewport {
    int x = 0, y = 0, w = 0, h = 0;
    glm::vec3 surround{0.118f, 0.118f, 0.125f};
    // Several views in one frame (App's Split view): multi = a scaled draw goes into the frame-size target and only this
    // rect is copied to the window, so the panes share one target (no reallocation between them); keep = the target
    // outside this rect is left as it is (the pane before drew there; the first pane clears it); secondary = no
    // screen-stroke pass (the pending dabs' preview belongs to the view the stroke is in).
    bool multi = false, keep = false, secondary = false;
};

// Display colour of a face group id (linear RGB): a stable hash spread over
// pleasant hues. The mesh shader uses the same formula.
glm::vec3 facegroupColor(uint32_t id);

// Draws every visible Part, each from its own GPU buffers (a slot keyed by
// Part id), in clusters (core/UploadOrder.h) culled on the CPU every frame
// (render/Clusters.h) and drawn with one multi-draw. Mesh drawing honours the optional Mesh attributes: colours
// (vertex paint), mask (darkening), face groups (group colours) and hidden
// triangles (not drawn). Mark changed vertices dirty for colour/mask edits and
// set Mesh::facesDirty after changing `hidden` or `face groups`. Only what a
// mesh marks dirty is uploaded, so inactive Parts upload once.
class Renderer {
public:
    bool init(std::string& error);
    // Face group colours, the texture preview and baked normal maps need per-triangle data in the shaders (a geometry
    // shader, gl_PrimitiveID); the OpenGL ES 3.0 tier (iPad, gl::es30Tier) draws without them, and the UI says so.
    static bool perTriangleViews() { return !gl::es30Tier(); }
    void shutdown();
    // The warm UI test server (app/UiServe.h): shaders linked once and kept for the next Renderer in the same GL
    // context (and the driver check init makes); false frees them.
    static void keepPrograms(bool keep);
    // The variant meshProgram builds for `features` (the bits it can't use dropped) and that variant's #define lines: every key
    // is listed in tests/data/mesh_variants.txt, which tools/dev/check_gles_shaders.py links stage by stage.
    static constexpr int kVariants = 2048; // the keys lie below
    static int meshProgramKey(int features) {
        if (!(features & kMicro) && (features & (kTextured | kNormalMap))) features |= kTextured | kPrim;
        // (micro levels: no per-vertex paint, per-triangle data or predictive preview)
        if (features & kMicro) features &= kMicro | kFlat | kPbr | kWide | kGlass | kFacts | kLive | kGhostWide | ((features & kFocus) ? kFocus : kTiles);
        if (!(features & kMicro) || !(features & kLive)) features &= ~kGhostWide; // (only the waiting clusters read the heights beside a chunk)
        if (features & kFacts) features &= (features & kTextured) ? ~kGlass : ~(kGlass | kPbr); // (no light in it: PBR only where textures say how rough)
        return features & (kVariants - 1);
    }
    static std::string meshProgramDefines(int features) {
        features = meshProgramKey(features);
        std::string d;
        if (features & kMicro)
            d += (features & kFocus) ? "#define MICRO\n#define FOCUS\n" : (features & kTiles) ? "#define MICRO\n#define TILES\n" : "#define MICRO\n";
        // (a micro level's kWide, kFocus, kTiles and kLive reuse the ghost, paint, per-triangle and normal map bits: never GHOST, PAINT, PRIM or NORMALMAP there;
        // PAINT under FOCUS made the fragment shader read a vPaint the micro vertex shader never writes, which Apple won't link)
        if ((features & kMicro) && (features & kWide)) d += "#define WIDE\n";
        if ((features & kMicro) && (features & kLive)) d += "#define LIVE\n";
        if (features & kGhostWide) d += "#define GHOST_WIDE\n";
        if ((features & kPaint) && !(features & kMicro)) d += "#define PAINT\n";
        if ((features & kPrim) && !(features & kMicro)) d += "#define PRIM\n";
        if (features & kTextured) d += "#define TEXTURED\n";
        if ((features & kNormalMap) && !(features & kMicro)) d += "#define NORMALMAP\n";
        if (features & kFlat) d += "#define FLAT\n";
        if ((features & kGhost) && !(features & kMicro)) d += "#define GHOST\n";
        if (features & kPbr) d += "#define PBR\n";
        if (features & kGlass) d += "#define GLASS\n";
        if (features & kFacts) d += "#define FACTS\n";
        return d;
    }
    // The next simpler mesh shader variant (the same feature bits meshProgram takes) for a driver that rejects one:
    // drops the fanciest bit left, in the order ghost, PBR, normal map, texture, per-triangle data, flat. Returns
    // `features` unchanged when nothing more can go (then the mesh isn't drawn, and the log says why).
    static int simplerMeshFeatures(int features) {
        if ((features & kMicro) && (features & kLive)) return features & ~(kLive | kGhostWide); // (the shading that waits shows late, the look stays)
        for (int bit : {kGlass, kGhost, kPbr, kNormalMap, kTextured, kPrim, kFlat})
            if ((features & bit) && !(bit == kGhost && (features & kMicro))) return features & ~bit; // (a micro level's kWide stays)
        return features;
    }
    // Makes `scene` what draw() shows, in order: uploads whatever each visible
    // mesh marked dirty and clears its dirty state (a new slot uploads
    // everything), and frees the slots of ids no longer listed.
    void syncScene(const std::vector<SceneMesh>& scene);
    // True when Part `id` didn't fit in GPU memory at its last full upload (it isn't drawn until it does).
    bool outOfMemory(uint32_t id) const;
    // Full mesh uploads so far (a whole layout and every vertex): UI tests check that an undo sends only what it changed.
    uint64_t fullUploads() const { return fullUploads_; }
    // Re-uploads the splats when `version` (or `viewColor`) differs from the last upload. `viewColor` false: their SH
    // bands 1-3 stay on the CPU (no GPU memory) and they draw in their plain colour.
    void syncSplats(const SplatCloud& splats, uint64_t version, bool viewColor);
    // The splats' view colour comes from the once-a-splat pre-pass (false: none needed, or per quad corner).
    bool splatColorPrepass() const { return splatColorWidth_ > 0; }
    using Viewport = RenderViewport;
    void draw(const Camera& camera, int fbWidth, int fbHeight, const RenderSettings& settings, const Viewport& viewport = {});
    // draw() for the app's window (whose framebuffer has no multisampling): through an offscreen target with
    // `samples` samples, resolved to the screen, or straight to the screen for 1. When the GPU can't make the
    // target (e.g. out of memory) it uses fewer samples. Returns the samples used.
    int drawView(const Camera& camera, int fbWidth, int fbHeight, const RenderSettings& settings, const Viewport& viewport,
                 int samples);
    // Reference images (core/Reference.h) for the next draws: Behind ones over the background, In the scene ones
    // after the Parts (depth tested, so the model hides them, never writing depth). The window's view shows every
    // shown one; renderToImage (renders, exports, the timelapse) only those with inRenders, thumbnails none.
    void setReferences(const std::vector<ReferenceImage>& refs); // (their GPU memory: referenceGpuBytes)
    // Offscreen render (4x MSAA) into top-down RGBA8 pixels.
    bool renderToImage(const Camera& camera, int width, int height, const RenderSettings& settings,
                       std::vector<uint8_t>& rgba, std::string& error);

    // Still Render (render/StillRender.h): one accumulation frame, the scene as renderToImage draws it (4x MSAA where the GPU has it),
    // darkened by the shadows of frame.lights from shadow maps, into top-down RGBA8 pixels. The camera carries the frame's
    // jitter (Camera::shift) and lens position. False with `error` when the GPU can't make the targets.
    bool stillFrame(const Camera& camera, int width, int height, const RenderSettings& settings, const StillFrame& frame,
                    std::vector<uint8_t>& rgba, std::string& error);
    // Frees the Still Render targets (the shadow maps are the big ones: K x size x size x 4 bytes) once a still is done.
    void stillRelease();

    // Persistent offscreen target (4x MSAA) for recording: draw between these calls.
    bool beginCapture(int width, int height, std::string& error);
    void endCapture(std::vector<uint8_t>& rgba); // top-down RGBA rows
    // Between draw() and the interface drawn over it: the view's shadows and AO into the capture (never on the UI).
    void captureViewDrawn();

    // PBR view: an environment's lighting is being built (the view shows the previous one meanwhile). `wake` is
    // called from the worker thread when it is ready (the app redraws then).
    bool environmentPending() const;
    // Why environment `index` could not be loaded, "" when it can or has not been tried.
    std::string environmentError(int index) const { return index == envErrorIndex_ ? envError_ : std::string(); }
    // The direction in the environment that the centre of the view looks at (UI tests: the lock keeps it moving with the orbit).
    glm::vec3 environmentLookDirection() const { return envLookDirection_; }
    // The PBR planes Part `id` has on the GPU (pbrViewPlanes bits: 1 ORM, 2 normal, 4 emissive), for tests.
    uint32_t pbrPlanes(uint32_t id) const;
    void setEnvironmentWake(std::function<void()> wake) { envWake_ = std::move(wake); }

    // GL texture of the painted texture of Part `id` as last synced (0 if none), for UI previews (rows bottom-up).
    GLuint paintTexture(uint32_t id) const;
    // Part `id` has a painted texture (or UV checker) this GPU cannot show on the model (too many triangles for its
    // limits): painting still goes into the texture, the model draws without it. The panel says so.
    bool textureNotShown(uint32_t id) const;
    // Glass: a see-through Part was drawn last frame, and whether it got the thickness tint (false: the graphics chip
    // couldn't make the back-face depth target, or SF_GLASS_NO_THICKNESS is set: the glass is clear, not deeper where thick).
    bool glassDrawn() const { return glassDrawnLast_; }
    int glassItemsDrawn() const { return glassItemsLast_; } // (draws of glass last frame: an array's copies count each)
    bool glassThickness() const { return backDepthReady_; }
    // ... and whether it bent the scene behind it (false: the setting is off, SF_GLASS_NO_REFRACTION is set, or the copy
    // of the colour target failed on this driver: the scene behind is then seen straight).
    bool glassRefraction() const { return glassRefractionLast_; }
    // The GPU rejected drawing the texture (a GL error at its first textured draw, logged): the Part draws plain, with a status.
    bool textureRejected(uint32_t id) const;
    int microGhostWay(uint32_t id) const; // (tests: MicroRenderer::ghostWay of Part `id`, -1 without a level)
    bool microWide(uint32_t id) const; // (tests: Part `id` is a micro level whose per-slot tables are 2D textures)
    uint32_t emptyBufferSamplers() const { return emptyBufferSamplers_; } // (tests: gl_limits)
    // How Part `id`'s UVs reach the shader, for tests: 0 a texture buffer, N rows of N texels in a 2D texture.
    int textureUvWidth(uint32_t id) const;

    // --- Strokes on heavy meshes (app/AsyncStroke.cpp) ---
    // The predictive stroke preview (render/Ghost.h) drawn on Part `id`; an empty stroke turns it off.
    void setGhost(uint32_t id, const GhostStroke& ghost);
    // The weights of the Move drag to come on Part `id` (core/GrabField.h), once at the press: a ghost with `weights` draws from them.
    // False: this GPU can't hold them, or the Part isn't drawn as it is now yet.
    bool setGrab(uint32_t id, const GrabField& field);
    // The same for a drag of steps (core/CardSteps.h): at the press, then whenever it has gone on. `shares` (at the press, kept until the drag ends): what
    // each point takes of it (cardShares), sent by setGrabMore just before; null: all of it. False: the card can't, the mesh takes it as it goes.
    // NewStart: its first steps are on the mesh and the card has their points, the list goes on without them.
    // A list longer than the card holds is drawn as far as it fits. False: this Part can't (its layout changed, a card without room for the weights).
    // Behind: another drag begins while the last one, done but not on the card's points yet, is still drawn. False: not these two (weights, numbers per point
    // or a map of their own; more steps than the card holds); nothing has changed then, and the next one waits for the points.
    enum class CardRunAt { Press, GoesOn, NewStart, Behind };
    bool setCardRun(uint32_t id, const CardRun& run, std::span<const SymCopy> copies, CardRunAt at, const GrabField* shares = nullptr);
    // setGrab over several frames (first: a new one): a call takes about `ms`; until Done nothing is drawn by it. steps: a table of shares for setCardRun.
    GrabWeights::Sent setGrabMore(uint32_t id, const GrabField& field, bool first, double ms, bool steps = false);
    // Research (render/ScreenStroke.h, SF_SCREEN_STROKE=1): the same pending dabs applied to the drawn view instead
    // of the geometry (Lit Sphere views through drawView only); an empty stroke turns it off.
    void setScreenStroke(const GhostStroke& stroke) { screenStroke_ = stroke; }
    // A stroke on the picture (core/ScreenSculpt.h, SF_SCREEN_FIRST=1): setPictureWanted draws the view in a target it can be
    // read from; holdPicture keeps the last frame (false: not of this view, or not possible) and reads its depths, w x h of
    // them (with other Parts in the view: the active one's alone, also where they cover it); from then on drawView shows that picture, moved as
    // setPictureMoved says, instead of the scene, until dropPicture. The other Parts stay in front where they are nearer.
    // `facts`: what each pixel is comes along, for the card (drawFacts), and into `takes`, where the Part has a mask, how much of a dab each
    // takes: 255 all, 0 masked, laid out as `depth`; empty: all of it everywhere.
    void setPictureWanted(bool on) { pictureWanted_ = on; }
    // The shown model takes such strokes: their programs are made while the view rests (RendererAhead.cpp). pictureProgramsReady: all of them are, for
    // the Part as it was last drawn; a press before that would wait for them.
    // `soon`: the next one may be: their programs go to the driver with the first frame of the app, whatever is shown.
    void setPictureAhead(bool on, bool soon) { pictureAhead_ = on, aheadSoon_ = soon; }
    // The brush in hand is drawn on the card, on this Part (0: none is): its kept places (render/CardKept.h) are made while the view rests, and given back once
    // it is put away, or once memory gets short (App::cardRoomShort). A drag that has them keeps them to its end.
    // `beside`: and room for the places of a drag that begins before the mesh has the last one.
    void setCardAhead(uint32_t id, bool beside = false) { cardAhead_ = id, cardBesideWanted_ = id != 0 && beside; }
    size_t cardRoomBytes(uint32_t id) const; // ... so much for this Part
    bool cardWantsFrame() const { return cardWanted_; }
    bool drawsDrag() const { return ghost_.weights && !ghost_.dabs.empty(); } // the next frame shows a drag over the points the card has
    // Where the ray through a point of the view meets Part `id` as the card shows it with a drag of steps on, other Parts and hidden faces left out as a ray
    // against its mesh does: the same place, though the mesh has the drag only later. `at`: -1 to 1 each way, up is +1. Waits for the card, about a frame.
    CardPick::Said dragPlace(uint32_t id, const Camera& camera, glm::vec2 at, glm::vec2 pixels, bool fronts, glm::vec3& place);
    bool cardKeeps() const { return cardKept_.on() && grab_.steps(); }
    size_t cardKeptBytes() const { return cardKept_.bytes(); }
    size_t cardBesideBytes() const { return cardKept_.besideBytes(); }
    // The next drag begins on the picture (setCardRun(Behind) without a step just now): the places as the last one left them are kept beside. cardGoBack: that
    // drag was dropped, the card has the last one's places again. False: nothing was kept.
    bool cardKeepBeside(uint32_t id);
    bool cardGoBack(uint32_t id);
    bool pictureProgramsReady() const { return aheadPicture_; }
    // While a stroke is on its way to the mesh or the card the frames go on: with `on`, a view drawn in full is not drawn again until something in it
    // changes; its resolved picture is shown (viewStands). The first frame that differs in anything draws it.
    void setViewMayStand(bool on) { viewMayStand_ = on; }
    size_t viewStood() const { return viewStood_; }           // frames that showed it, since the start
    size_t viewDrawnWaiting() const { return viewDrawnWaiting_; } // ... and those that had to draw it, coarse ones too
    size_t viewStoodWrong() const { return viewStoodWrong_; } // SF_VIEW_STANDS=check: of those, the ones a drawn view was not the same as, to the bit
    bool holdPicture(const Camera& camera, std::vector<float>& depth, int& w, int& h, glm::mat4& view, glm::mat4& proj, bool facts = false,
                     std::vector<uint8_t>* takes = nullptr, uint64_t scene = 0);
    // The same work done while the view rests, a step each call: true: nothing more to do for now. holdPicture with `facts`, the same `scene` (0: not known) and
    // the same `depth` then finds it done, if what the last frame showed is still the same; else it does it all itself, as ever.
    bool pictureAhead(const Camera& camera, uint64_t scene, double now, std::vector<float>& depth);
    bool pictureWasAhead() const { return wasAhead_; }
    size_t pictureAheadAsked() const { return aheadAsked_; } // frames pictureAhead() wanted, since the start (tests: they end)
    size_t pictureAheadTaken() const { return aheadTaken_; }
    // The number of the picture whose depths are in `depth` since a rest, and how large it is: 0 while there is none. pictureAheadGiven(): the one the last holdPicture took, 0: read anew.
    size_t pictureAheadReady(int& w, int& h) const { return w = pictureRect_.z, h = pictureRect_.w, ahead_ == Ahead::Ready ? aheadTaken_ : 0; }
    size_t pictureAheadGiven() const { return wasAhead_ ? aheadGiven_ : 0; }
    glm::ivec2 pictureFrames() { return {picture_.surface().frames(), picture_.surface().wholeFrames()}; } // drawn from the last picture; with nothing kept
    // The frame as drawn can be one: beside other Parts not with X-Ray, a see-through cutter or an active Part of glass.
    bool pictureTakesParts(bool xray) const;
    void setPictureMoved(const float* moved, int x0, int y0, int x1, int y1, float pixelsPerDepth, bool ortho) {
        picture_.setMoved(moved, x0, y0, x1, y1, pixelsPerDepth, ortho);
    }
    // ... or moved on the card by the dabs themselves (render/PictureSurface.h): right after holdPicture; false: this card can't, setPictureMoved it is.
    // `view`, `proj`: those the stroke's ScreenSculpt has (App::partCamera's, a pair: never one of them with another's).
    bool pictureByDabs(const glm::mat4& view, const glm::mat4& proj);
    // Its work on the card before the press, on the picture taken at rest, a piece each call; true: nothing left, or none to be had. `side`: pixels a frame's dabs may reach across.
    bool pictureByDabsAhead(const glm::mat4& view, const glm::mat4& proj, int side);
    int pictureBegunPieces() { return picture_.surface().begunPieces(); }
    void pictureNextStroke() { picture_.surface().stroke(); }
    void addPictureDabs(const ScreenSculpt::News& news);
    void keepPaneForPicture(const Viewport& pane, const Viewport& small);
    // (While it stood the scene was not drawn: its depth is from before the strokes, and no next picture may be made from it.)
    void dropPicture() {
        if (pictureHeld_) pictureFrom_ = glm::ivec3(0);
        pictureHeld_ = false;
    }
    bool pictureFailed() const { return picture_.failed(); } // this graphics driver can't: for good
    bool pictureDabsFailed() const { return picture_.dabsFailed(); } // ... or can hold one, but not move it by the dabs
    // The strokes Part `id` does not have yet: every view but the picture's own draws it with its points moved by them.
    // onMesh: how many of them are on the mesh already, and on their way to the card (spreadStrokeUpload).
    void setWaiting(uint32_t id, const ScreenSculpt::Waiting& w, size_t onMesh = 0);
    void setWaitingOnMesh(size_t n) { waitingOnMesh_ = n; }
    size_t drawnTwice() const { return drawnTwice_; } // tests: pictures drawn with a stroke both in the points and over them
    bool pictureStands() const { return pictureHeld_; }
    bool showsWaiting(uint32_t id) const { return waitsFor(id); } // the last frame drew Part `id` with them (not while a slow view moves)
    size_t pictureBytes() const { return picture_.bytes(); } // what pictures hold on the card, one standing or not
    // ... taken before there is one, a piece each call (a few ms at most): true once the next holdPicture finds all it wants. `pixels`: the picture's own size.
    bool pictureAtHand(glm::ivec2& pixels) {
        pixels = {pictureRect_.z, pictureRect_.w};
        return pictureHeld_ || pictureFrom_.z == 0 || picture_.atHand(pictureFrom_.x, pictureFrom_.y, pixels, drawList_.size() > 1);
    }
    void forgetPicture() { if (!pictureHeld_) picture_.forget(), ahead_ = Ahead::None; } // ... given back; the next one takes it anew
    // The held picture needs pictureByDabs: setPictureMoved can't shade its material, or knows nothing of the Parts in front (the view's depth is the active one's by now).
    bool pictureOnlyByDabs() const { return (!pictureLook_.plain() && !pictureSettings_.unlit) || (drawList_.size() > 1 && picture_.hasFacts()); }
    bool readPicture(std::vector<uint8_t>& rgba, int& w, int& h) const; // as the last drawView showed it, top row first (tests)
    // The last drawView applied the screen stroke.
    bool screenStrokeDrawn() const { return screenStrokeDrawn_; }
    // View shadows and AO (render/Occlusion.h): the last view frame had them; false once the driver can't.
    bool occlusionDrawn() const { return occlusionDrawn_; }
    bool occlusionSupported() const { return !occlusion_.failed(); }
    // `s` asks for them in its shading (and the driver hasn't refused them).
    bool occlusionWanted(const RenderSettings& s) const {
        return (s.ambientOcclusion || s.shadows) && (s.pbr() || s.occlusionInLitSphere) && !s.unlit && s.showMesh &&
               !occlusion_.failed();
    }
    // A sculpt stroke's vertex upload made in two halves: prepareStrokeUpload packs what the mesh marked dirty
    // (positions and normals only) and the culling bounds of the clusters that moved, on any thread and without
    // GL, while the GL thread keeps drawing from what it has; commitStrokeUpload sends it on the GL thread.
    // prepare clears the mesh's dirty state; it returns false, and leaves the mesh as it was, when the change
    // needs the regular syncScene instead (a new layout, attributes, dynamic topology, a vertex off the grid).
    // Only one prepare at a time, and no syncScene of that mesh until its commit.
    struct StrokeUpload {
        uint32_t id = 0;
        void* slot = nullptr; // bindStrokeUpload
        bool ready = false;
        std::vector<PackedVertex> data;
        struct Range {
            uint32_t begin, end; // GPU slots
            size_t offset;       // into data
        };
        std::vector<Range> ranges;
        std::vector<uint32_t> movedClusters;
        std::vector<ClusterBounds> bounds; // of movedClusters
        std::vector<uint8_t> blockChanged, blockMoved; // scratch, per block
        double packMs = 0.0, boundsMs = 0.0;           // where prepare's time went
        bool regrid = false;                           // every vertex, packed on a new grid
        PositionGrid grid;
        bool exact = false;                            // refineStrokeBoundsInto: exact bounds to set
        std::vector<uint32_t> exactClusters;
        std::vector<ClusterBounds> exactBounds;
        std::vector<uint32_t> coarseClusters, coarseCells; // coarseBaseInto: the clusters whose cells of level 0 are new, and those cells
        size_t bytes() const { return packed * sizeof(PackedVertex); }
        size_t packed = 0; // vertices packed (in data, or the staging buffer)
        // Persistent upload (SF_PERSISTENT_UPLOAD=1, a research prototype): bindStrokeUpload lends a persistently
        // mapped staging buffer; prepare packs straight into it when the batch fits (`staged`), and commit has
        // the GPU copy the ranges into the vertex buffer (no glBufferSubData of the packed data on the GL thread).
        PackedVertex* stagingPtr = nullptr;
        size_t stagingCap = 0; // vertices
        int stagingIndex = -1;
        bool staged = false;
        PackedVertex* dst() { return staged ? stagingPtr : data.data(); }
        // Set: asked piece by piece while it is packed; true: it is given up (prepareStrokeUpload says false, and the slot is as before).
        std::function<bool()> stopped;
        // With `stopped` only: what the slot said of the card before, for takeBackUpload.
        struct Before {
            bool kept = false; // the lists below are this upload's
            std::vector<uint32_t> pieces, starts; // first slot, end slot of each piece packed; where it starts in `sent`
            std::vector<uint16_t> sent;           // MeshSlot::sentCurvature
            std::vector<uint64_t> hash;           // blockHash, blockBox: all of them
            std::vector<AABB> box;
        } before;
    };
    // `curvature` (optional, by vertex): the cavity term of every vertex the mesh marked dirty, already worked
    // out (Sculptor::strokeCurvature).
    bool prepareStrokeUpload(uint32_t id, Mesh& mesh, StrokeUpload& out, const float* curvature = nullptr);
    // GL thread, before handing `up` to another thread: finds Part id's slot (slots come and go on the GL
    // thread, e.g. thumbnails; the other thread uses this one, which stays put in the list).
    void bindStrokeUpload(uint32_t id, StrokeUpload& up);
    void setPersistentUpload(bool on) { persistentUpload_ = on; } // Fast Upload (Preferences > Performance, experimental)
    void commitStrokeUpload(StrokeUpload& up);
    // An upload that never goes to the card, packed with `stopped` set: the slot says again what the card has. The mesh is back where it was before (the coarse
    // levels' first cells are taken from it). The thread that packed it.
    void takeBackUpload(uint32_t id, const Mesh& mesh, StrokeUpload& up);
    // The same over several frames, while a picture of the stroke stands (render/AfterLift.h): shares of the packed points go into buffers of their own;
    // what is drawn doesn't change until one frame copies all of them, on the card, and sets the bounds. false: not this one (no room, a card that
    // got slow, Fast Upload), commitStrokeUpload then. Takes `up`'s lists and leaves it the empty ones of the stroke before.
    bool spreadStrokeUpload(StrokeUpload& up, uint64_t freeVideoMB);
    bool spreading() const { return spread_.pace.busy(); }
    // Big shares from now on. giveWay: the next stroke waits to be laid; levels still being made are given up (they go along with the next ones).
    void spreadHurry(bool giveWay) {
        spread_.pace.hurry();
        if (giveWay) spread_.stop = true;
    }
    // Once a frame, before the scene is synced. calm: no pen down, no view turning.
    // drawing: the scene is drawn in these frames too (no picture stands), beside smaller shares.
    void spreadStep(bool calm, bool drawing, bool pressed); // pressed: a stroke began since the last frame
    bool levelsBeingMade() const { return spread_.levels.valid() && spread_.levels.wait_for(std::chrono::seconds(0)) != std::future_status::ready; }
    void spreadFinish(const char* why); // all of it now; why: for the log
    std::function<void()> spreadOver; // called in the moment the card has the stroke, or nothing is on its way any more: before anything is drawn
    const char* spreadLog() const { return spread_.said.c_str(); } // the last landing in words (SF_STROKE_LOG, tests)
    long long viewTargetsMade() const { return viewTargetsMade_; } // (tests: a turn makes none once both are there)
    int spreadCount(int what) const { return what == 0 ? spread_.landings : what == 1 ? spread_.inOneGo : what == 2 ? spread_.fullSyncs : what == 3 ? spread_.early : int(spread_.lasted); } // tests
    // Tests: GPU slots of the Part whose position isn't the mesh's (half a stroke, an old one); -1 while it is drawn another way.
    long long pointsOff(uint32_t id, const Mesh& mesh);
    long long boundsOff(uint32_t id, const Mesh& mesh); // ... and clusters whose culling bounds aren't the exact ones
    size_t boundsMadeOnMain() const { return boundsMadeOnMain_; } // strokes whose exact bounds refineStrokeBounds worked out
    // The stroke uploads gave the clusters they moved quick culling bounds (around their vertices' boxes, which
    // packing finds anyway, without the normal cone, so they are never culled as facing away); at the stroke's
    // end this works out the exact ones (GL thread, the mesh no longer changing).
    void refineStrokeBounds(uint32_t id, const Mesh& mesh);
    // A draft stroke on Part `id` (0: none): the clusters its uploads moved draw with per-pixel face normals
    // (theirs are stale) until refineStrokeBounds.
    void setDraftNormals(uint32_t id);
    // GPU slots of the Part (a vertex in several clusters has several) whose cavity bits differ from the vertex's first
    // slot (tests; -1 while the Part is drawn another way).
    long long cavityCopyMismatches(uint32_t id, const Mesh& mesh);
    // refineStrokeBounds on the solver thread at a stroke's end, after prepareStrokeUpload: the exact bounds go
    // into `up` and commitStrokeUpload sets them.
    void refineStrokeBoundsInto(uint32_t id, const Mesh& mesh, StrokeUpload& up);
    // After it, on the same thread, for a stroke that goes up in shares: level 0 of the coarse levels from the mesh. The levels above and their way
    // to the card follow beside whatever comes next (spreadStrokeUpload), and are swapped in with the points. Where that doesn't come about the clusters
    // count as edited, as ever, and a quiet sync makes their levels.
    void coarseBaseInto(uint32_t id, const Mesh& mesh, StrokeUpload& up);
    // The pen is down: sync makes no coarse levels (they stay owed), a press would wait for them.
    void setCoarseHold(bool on) { coarseHold_ = on; }
    size_t coarseMadeOnMain() const { return coarseMadeOnMain_; } // tests: updates of the levels on this thread
    size_t coarseMadeBeside() const { return coarseMadeBeside_; } // ... and beside it, swapped in with their stroke
    size_t coarseNewGrid() const { return coarseNewGrid_; }       // ... those of a stroke that brought a new grid
    size_t coarseGivenUp() const { return coarseGivenUp_; }       // strokes swapped in without theirs
    // Tests: cells whose point isn't what the mesh gives now (but for rounding), or whose point on the card isn't the one held here; -1 no levels, or
    // some still owed.
    long long coarseOff(uint32_t id, const Mesh& mesh);

    // Bytes of GPU buffers and textures the mesh slots hold.
    size_t gpuBytes() const;
    // Micro grid points whose shading still waits for a frame's budget (MicroRenderer::pendingShading, all slots).
    size_t microPendingShading() const;
    size_t microLiveClusters() const;             // tests: clusters drawn live while their shading waits (MicroRenderer::deferShading)
    LiveWait microLiveWait() const;               // tests and SF_FRAME_LOG: how long they waited (the longest of the micro levels)
    std::vector<uint32_t> readMicroShading() const; // tests: the first micro level's shading as the GPU holds it
    size_t microPagesShaded() const; // (tests: Focus Detail tiles with their full grid and its shading in)
    size_t microFocusShadingOff(const Mesh& mesh); // (tests: a streamed level's, 0 = all of it as made afresh)
    size_t microSideCount(bool shaded, int side) const; // (tests: MicroRenderer's SF_MICRO_COUNT_SIDES counts; side 0 x >= 0, 1 x < 0)
    size_t microPendingCoarse() const; // (MicroRenderer::pendingCoarse, all slots)
    size_t microWidenDeferrals() const; // (MicroRenderer::widenDeferrals, all slots)
    size_t microPendingPages() const;  // (MicroRenderer::pendingPages, all slots)
    // Adaptive Detail tiles' delta pages alive on the GPU, all slots (MicroTilePages::pages), and their GPU bytes.
    size_t microTilePages() const;
    size_t microTilePageBytes() const;
    bool textureMipsWantFrame() const; // a big painted texture's mipmaps wait for the stroke to end: one more frame rebuilds them
    bool microTilePagesWantFrame() const; // (MicroTilePages::wantsFrame: one more frame pages what came into view)
    bool microShadingWantsFrame() const;  // a shown micro level's shading still drains over frames (MicroRenderer::pendingShading)
    // Focus Detail's GPU sync time by part since the last call (MicroFocus::Part; adds into out[MicroFocus::kParts]).
    void takeFocusSplit(double* out);
    // Triangles the last draw() sent to the GPU (after culling), for the benchmark.
    size_t lastDrawnTriangles() const { return lastDrawn_; }
    bool floorGridDrawn() const { return floorGridDrawn_; } // the last draw() drew the floor grid (tests)
    // Coarse levels (tests): the clusters the last frame drew at a coarse level, and the edited clusters whose levels
    // are still to be updated (drawn in full until then).
    size_t coarseDrawnClusters() const { return lastCoarseClusters_; }
    // The triangles a frame may draw before a mesh goes to its coarse levels (render/Clusters.h viewTriangleBudget).
    size_t triangleBudget(const RenderSettings& settings) const;
    size_t coarsePendingClusters() const;
    // Dynamic topology patches (tests): the triangles of mesh slot `id`'s uploaded patches whose indices on the GPU
    // (read back) aren't the mesh's triangles now.
    size_t patchErrors(uint32_t id, const Mesh& mesh);
    // GL errors the mesh uploads and draws found since the program started (UI tests expect none).
    static size_t glErrorCount();
    // The Face group brush's partial group updates of mesh slot `id` (tests), and how many entries of its group buffer
    // (read back) differ from what a full upload of `mesh` now would hold: wrong chunk offsets show as wrong colours only.
    uint64_t groupUpdates(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.groupUpdates;
        return 0;
    }
    size_t groupErrors(uint32_t id, const Mesh& mesh);
    // Bits per id of mesh slot `id`'s group buffer (tests): 16 when every id fits, else 32; 0 without groups.
    int groupBits(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.hasGroups ? (s.groupsSmall ? 16 : 32) : 0;
        return 0;
    }
    // Full uploads of mesh slot `id` (tests): a stroke that remeshes must not send the whole Part every frame.
    uint64_t fullUploads(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.fullUploads;
        return 0;
    }
    // Uploads of the per-triangle data of mesh slot `id` (tests): a Face group stroke after the first sends none (updateGroups).
    uint64_t faceUploads(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.faceUploads;
        return 0;
    }
    // Syncs of mesh slot `id` that sent vertices (tests): a Gizmo drag of a whole Part sends none until its release.
    uint64_t vertexSyncs(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.vertexSyncs;
        return 0;
    }
    // Vertex slots sync() has packed for mesh slot `id` (tests): a mask alone packs none.
    uint64_t packedSlots(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.packedSlots;
        return 0;
    }
    size_t patchCount(uint32_t id) const {
        for (const MeshSlot& s : slots_)
            if (s.id == id) return s.patches.size();
        return 0;
    }
    // The stroke-only programs (predictive preview, draft normals) compiled so far: drawSlot warms them before a stroke.
    int strokePrograms() const {
        int n = 0;
        for (int f = 0; f < kVariants; ++f) n += programs_[f].id && (f & (kGhost | kFlat)) ? 1 : 0;
        return n;
    }
    // (tests) Programs for clusters whose shading waits that have drawn: made ready before a big undo wants one (drawMicro).
    int liveProgramsReady() const {
        int n = 0;
        for (int f = 0; f < kVariants; ++f) n += (f & kMicro) && (f & kLive) && programs_[f].warm ? 1 : 0;
        return n;
    }
    bool strokeProgramsWantFrame() const { return aheadWanted_; } // some a stroke or a big undo needs are still to be made, once the view rests (RendererAhead.cpp)
    int strokeProgramsLate() const { return aheadLate_; }         // (tests) those a stroke had to make itself: 0
    // At rest (still 150 ms, no stroke) an over-budget mesh draws in full detail when one full frame fits the still-frame
    // budget (100 ms, from the measured GPU time per triangle); else it stays coarse (coarsePreviewOnly: the info line
    // says so). coarseStillWanted: the last frame drew coarse and full detail follows once the view has been still long
    // enough (the app draws until then).
    bool coarsePreviewOnly() const { return previewOnly_; }
    bool coarseStillWanted() const { return stillWanted_; }
    bool viewCoarse() const { return viewCoarse_; } // the view as last shown had a mesh at a coarse level (no thumbnail or shot counts)
    // The frame governor's GPU timer: the whole frame's GPU time, the CPU's before the 3D view drew (render/Clusters.h:
    // nextGpuMsPerTriangle)
    bool drewWaiting() { return std::exchange(waitDrawn_, false); } // since the last call: points of strokes that wait for the mesh (goes to noteGpuFrame)
    // `full`: every mesh was drawn in full (drewFull), not at its coarse levels or motion proxies.
    void noteGpuFrame(double gpuMs, uint64_t drawnTriangles, double cpuBeforeDrawMs = 0.0, bool waiting = false, bool full = false, bool wasTry = false);
    bool drewFull() const { return lastCoarseClusters_ == 0 && !proxyUsed_; }
    // The last frame was the one full frame a resting preview tries (Clusters.h: StillRate): its GPU time is wanted now.
    // Told once: a frame without the 3D view after it is no try.
    bool takeFullTry() { return std::exchange(fullTry_, false); }
    // Told once: the view's meshes were drawn since the last call. Not so in a frame that shows the picture a stroke is painted on: it says
    // nothing of what the model costs (lastDrawnTriangles() is still the frame's before it).
    bool takeViewDrawn() { return std::exchange(viewDrawn_, false); }
    void setTriangleRate(double millionsPerSecond) { triangleRateM_ = millionsPerSecond; } // (calibration; 0 = unknown)
    void setStroking(bool on) { stroking_ = on; } // a stroke runs: sync leaves the edited clusters' levels until it ends
    // The last syncScene left motion proxies to build (a few milliseconds of them a frame; the rest draw in full).
    bool proxiesPending() const { return proxyPending_; }
    // Build stale motion proxies on still frames too (after a stroke, so the next orbit starts with them), at a
    // smaller budget; only for meshes whose proxies were drawn before. The app turns it on when nothing sculpts.
    void setProxyPrebuild(bool on) { proxyPrebuild_ = on; }

    // Texture of lit sphere `index` (sRGB RGBA8, rows bottom-up) for UI previews; 0 if none (or a custom one not
    // uploaded yet: the next syncScene or draw does).
    GLuint litsphereTexture(int index) const;

    // --- Thumbnails (Library / pickers) ---
    // Renders `mesh` alone (not the synced scene, which is left as it was) into a `size` x `size`
    // top-down RGBA8 image with a transparent background. Keeps the caller's framebuffer and viewport.
    bool renderMeshThumbnail(Mesh& mesh, const Camera& camera, int size, const RenderSettings& settings,
                             std::vector<uint8_t>& rgba, std::string& error);
    // Part thumbnails (#43): Part `id` alone as last synced, from the GPU buffers it already has (nothing
    // uploaded, so it stays cheap on 30M+ meshes: those draw their motion proxy where built), framed from the
    // angle `yaw`, `pitch` (degrees) into a `size` x `size` top-down RGBA8 image with a transparent background.
    // False when the Part has no drawn slot (hidden, not synced yet, out of GPU memory). Keeps the caller's
    // framebuffer and viewport.
    bool renderPartThumbnail(uint32_t id, float yaw, float pitch, int size, const RenderSettings& settings,
                                std::vector<uint8_t>& rgba, std::string& error);

    // The Silhouette view: every visible Part as last synced (its GPU buffers; nothing uploaded) from `camera`
    // into a `width` x `height` top-down RGBA8 image with a transparent background, so alpha is the coverage.
    // False when nothing is drawn. Keeps the caller's framebuffer and viewport.
    // Changes whenever what renderSilhouette would draw changes shape: the drawn Parts (and copies), their places and
    // any vertex upload. Cheap: a hash of the draw list and the upload counters.
    uint64_t shapeRevision() const;
    bool renderSilhouette(const Camera& camera, int width, int height, const RenderSettings& settings,
                          std::vector<uint8_t>& rgba, std::string& error);

private:
    void drawFloorGrid(const Camera& camera, const glm::mat4& view, const glm::mat4& proj,
                       const RenderSettings& settings);
    // `perVertexSh`: evaluate the view colour per quad corner (tests: compares with the pre-pass's, once a splat).
    void drawSplats(const glm::mat4& view, const glm::mat4& proj, int fbWidth, int fbHeight, float opacity, bool viewColor,
                    bool perVertexSh);

    GLuint wireProgram_ = 0, wireLineProgram_ = 0, bgProgram_ = 0, splatProgram_ = 0;
    // Splats: per-splat data in a texture buffer, drawn as instanced quads in back-to-front order.
    GLuint splatVao_ = 0, splatData_ = 0, splatTexture_ = 0, splatOrder_ = 0;
    GLsizei splatCount_ = 0;
    GLuint splatShData_ = 0, splatShTexture_ = 0; // bands 1-3 of the SH (none at degree 0)
    int splatShDegree_ = 0, splatShTexels_ = 0;
    bool splatShWanted_ = true;
    glm::mat3 splatShFrame_{1.0f};
    // The view colour pre-pass: one RGBA32F texel a splat (rows of splatColorWidth_; 0: none, evaluated per corner),
    // for the eye it was evaluated from.
    GLuint splatColorProgram_ = 0, splatColorFbo_ = 0, splatColorTexture_ = 0;
    int splatColorWidth_ = 0;
    bool splatColorFresh_ = false;
    glm::vec3 splatColorEye_{0.0f};
    uint64_t splatVersion_ = ~uint64_t(0);
    std::vector<glm::vec3> splatCenters_;
    std::vector<uint32_t> splatSorted_;
    glm::mat4 lastSortView_{0.0f};
    GLuint captureFbo_[2] = {}, captureRb_[3] = {};
    // drawView's multisampled target; viewFailed_ = the sample count that couldn't be made at this size.
    bool viewTarget(int width, int height, int samples);
    void viewTargetDrop();
    void viewTargetSwap(); // the target in use <-> the one kept
    // viewResolveFbo_ is a single-sample RGBA8 copy: a multisample resolve must match formats exactly, and the
    // window's own framebuffer can be another format (10-bit or sRGB on some Windows drivers), so the resolve
    // goes there first and a plain blit (which may convert) takes it to the window. If even that blit errors,
    // directView_ makes later frames draw straight to the window without antialiasing.
    GLuint viewFbo_ = 0, viewResolveFbo_ = 0, viewRb_[3] = {};
    int viewW_ = 0, viewH_ = 0, viewSamples_ = 0, viewFailed_ = 0;
    // The one used before it stays: a view that starts to turn wants fewer samples (App::viewSamples) and gets the others back at rest. Deleting a target
    // the card still draws into waits for it: 28 to 39 ms of the first turned frame of a 28M model with a stroke waiting.
    struct ViewKept {
        GLuint fbo = 0, resolve = 0, rb[3] = {};
        int w = 0, h = 0, samples = 0;
    } viewKept_;
    long long viewTargetsMade_ = 0;
    bool directView_ = false;
    struct Staging { // the persistent upload's buffers (StrokeUpload::stagingPtr), used in turn
        GLuint buffer = 0;
        void* ptr = nullptr;
        size_t cap = 0; // vertices
        GLsync fence = nullptr;
    } persist_[2];
    int stagingNext_ = 0;
    struct Spread { // spreadStrokeUpload
        AfterLift pace;
        StrokeUpload up;
        struct Share {
            GLuint buffer = 0;
            size_t first = 0, count = 0; // vertices of up.data
        };
        std::vector<Share> shares;
        size_t made = 0; // vertices of up.data in shares
        int big = 0, refused = 0, refuseAt = -2, landings = 0, inOneGo = 0, fullSyncs = 0, early = 0; // (the last four: since the start)
        bool refuseGo = false;
        double began = 0.0, longest = 0.0, lasted = 0.0, holdMs = 0.0;
        uint64_t layout = 0; // the slot's layoutSerial the pace's memory of slow shares belongs to
        uint32_t of = 0;     // ... and its Part
        std::string said;
        // The levels above the first, made and packed on a thread of their own from up.coarseCells; then in shares into `cells`.
        std::future<bool> levels;
        std::atomic<bool> stop{false};
        std::vector<PackedVertex> packed;
        GLuint cells = 0;
        size_t cellsSent = 0;
        bool levelsDone = false;
        bool drawing = false; // spreadStep
        SpreadFrame frame; // handedOver: in this frame, its first share goes in the next
    } spread_;
    bool coarseHold_ = false;
    size_t boundsMadeOnMain_ = 0;
    size_t coarseMadeOnMain_ = 0, coarseMadeBeside_ = 0, coarseNewGrid_ = 0, coarseGivenUp_ = 0;
    size_t waitingOnMesh_ = 0, drawnTwice_ = 0;
    bool persistentUpload_ = false; // setPersistentUpload
    bool persistentUpload() const;  // the preference, SF_PERSISTENT_UPLOAD=0 / 1 overrides; needs GL_ARB_buffer_storage
    int captureW_ = 0, captureH_ = 0;
    GLuint emptyVao_ = 0;
    // The textured program's two UV samplers (a buffer and a 2D texture) always have a complete texture of their own type
    // bound, the unused one a single texel: a driver that checks every sampler (Mali) never meets an empty unit in the geometry shader.
    GLuint dummyUvBufferData_ = 0, dummyUvBufferTexture_ = 0, dummyUv2D_ = 0;
    // The same for the face group sampler (an unsigned one: the mesh program declares it in every variant): a Part without
    // per-triangle ids (a mesh past a small GPU's buffer limit, or none set) binds this, never an empty unit (Mali-G72, 0.13.14:
    // a 69632-triangle sphere drew with GL error 0x0501 "glTexBuffer ... beyond the allocated buffer" against a 65536-texel limit).
    GLuint dummyUintBufferData_ = 0, dummyUintBufferTexture_ = 0;
    uint32_t emptyBufferSamplers_ = 0; // tests only (gl_limits): draws that met a buffer sampler unit with no texture on it
    bool thumbnailPass_ = false; // draw(): transparent background, no gradient (renderMeshThumbnail)
    std::vector<ReferenceImage> references_; // setReferences
    struct ReferenceTexture {
        std::shared_ptr<const Image> image; // (kept: the pointer stays the key while the texture lives)
        GLuint tex = 0;
    };
    std::vector<ReferenceTexture> referenceTextures_;
    GLuint referenceProgram_ = 0;
    bool viewReferences_ = true; // false inside renderToImage: only the references marked for renders
    void drawReferences(bool behind, const glm::mat4& view, const glm::mat4& proj, bool ortho, float aspect);
    // The GPU copy of one mesh (one Part), in the cluster layout of `order`.
    struct MeshSlot {
        uint32_t id = 0;
        uint64_t fullUploads = 0; // (tests)
        uint64_t packedSlots = 0; // (tests) vertex slots packed for sending by sync()
        uint64_t strokesIn = 0;   // uploads of strokes, which no sync sees (shapeRevision)
        uint64_t vertexSyncs = 0; // (tests) syncs that found vertices to send (the mesh marked dirty)
        bool remeshing = false;   // a stroke that changes this mesh's topology runs (dynamic topology)
        GLuint vao = 0, lineVao = 0;
        GLuint vertexBuffer = 0; // PackedVertex per GPU slot (render/Clusters.h)
        GLuint indexBuffer = 0;  // 16-bit, relative to each cluster's first vertex; kClusterTriangles * 3 per cluster
        GLuint lineBuffer = 0;   // wireframe edges, 16-bit like the triangles, each edge once
        GLuint colorBuffer = 0, maskBuffer = 0; // RGBA8 (gamma encoded), R8
        GLuint groupData = 0, groupTexture = 0; // face group id per drawn triangle (texture buffer, R16UI or R32UI)
        GLuint primData = 0, primTexture = 0;   // per GPU block: the first drawn triangle of its cluster (R32UI)
        GLuint uvData = 0, uvTexture = 0; // per drawn triangle corner UVs (texture buffer), meshes with a texture
        // Past the GPU's texture buffer limit (Mali: 65536 texels, a 22k-triangle mesh): the same UVs as rows of uvWidth
        // RG32F texels in a 2D texture (uvWidth 0: the buffer). uvsWanted: what the last upload was asked for, so a mesh
        // that could not get UVs at all (uvsLost) is not re-uploaded every frame.
        GLuint uvTexture2D = 0;
        int uvWidth = 0;
        bool uvsWanted = false, uvsLost = false;
        // The first textured draw checks for a GL error (drawSlot): the driver rejected it, and the Part draws without the texture.
        mutable bool texturedChecked = false, texturedFailed = false;
        GLuint paintTexture = 0;          // the painted texture (sRGB, mipmapped)
        uint64_t textureSerial = 0, textureRevision = 0;
        int textureW = 0, textureH = 0;
        bool mipsStale = false; // a big texture's mipmaps were left during a stroke (syncTexture rebuilds them after it)
        // Baked normal map preview (NormalMapView): the map, and the tangents per drawn corner (texture buffer).
        GLuint normalTexture = 0, tangentData = 0, tangentTexture = 0;
        uint64_t normalSerial = 0;
        // PBR view (RenderSettings::Shading::Pbr): the texture's material channels packed (pbrViewTexels) as
        // ORM, normal and emissive textures; `pbrPlanes` says which are uploaded (pbrViewPlanes bits). A material
        // normal uses tangents computed here (MikkTSpace) unless a baked normal map preview brings its own.
        GLuint ormTexture = 0, matNormalTexture = 0, emissiveTexture = 0;
        uint32_t pbrPlanes = 0;
        uint64_t pbrSerial = 0;
        std::vector<glm::vec4> matTangents; // per mesh corner
        uint64_t matTangentKey = 0;         // UV fingerprint + counts they were computed for
        bool tangentsFromMaterial = false;  // tangentTexture holds matTangents (not the baked preview's)
        bool hasTangents = false, tangentsStale = true, normalFlipGreen = false;
        bool hasColors = false, hasMask = false, hasGroups = false, hasUvs = false;
        bool textureIgnoresColors = false; // PaintTexture::ignoreVertexColor: the vertex colours stay out of a textured draw
        const MeshOverlay* overlay = nullptr; // this frame's (SceneMesh::overlay)
        uint64_t overlaySerial = 0;           // the one uploaded
        bool overlayColors = false;           // the per-triangle data holds overlay colours, not face groups
        bool groupsSmall = false;             // groupData holds 16-bit ids (R16UI)
        uint64_t groupUpdates = 0;            // (tests) updateGroups calls that sent groups
        uint64_t faceUploads = 0;             // (tests) uploadFaces calls
        std::vector<uint32_t> groupChunk;     // per chunk of UploadOrder::kChunkTriangles mesh triangles: its first drawn index (updateGroups)
        bool fresh = true; // nothing uploaded yet
        bool regrid = false; // a stroke's vertex left the position grid (prepareStrokeUpload): the next sync re-sends everything
        bool outOfMemory = false; // the last full upload ran out of GPU memory: not drawn
        UploadOrder order; // the cluster layout
        PositionGrid grid; // the positions' quantisation
        std::vector<ClusterBounds> bounds; // per cluster, for culling
        AABB box;                          // all clusters
        double volume = 0.0;               // sum of the clusters' volumes (> 0: wound outwards)
        bool closed = false;               // closedOriented: back-facing clusters may be culled (without hidden triangles)
        bool anyHidden = false;
        std::vector<GLsizei> drawCount;    // per cluster: indices drawn (hidden triangles left out)
        std::vector<uint32_t> primBase;    // per cluster: its first drawn triangle
        std::vector<uint32_t> lineFirst, lineCount; // per cluster: its edges in lineBuffer (in indices)
        bool linesValid = false;
        // Motion proxy (clusterProxy): per cluster up to a quarter of its triangles, at (firstTriangle / 4) * 3.
        GLuint proxyVao = 0, proxyBuffer = 0;
        std::vector<uint32_t> proxyCount;    // indices; 0: none (the cluster draws in full)
        std::vector<uint8_t> proxyStale;     // to rebuild before use
        std::vector<ClusterBounds> proxyBounds; // the proxy's normal cone
        bool proxyAllocated = false;
        // Coarse levels (buildCoarseLevels at the first sync over the budget, again after a new layout). Clusters an
        // edit moved draw in full (coarseDirty) until the first sync without new edits updates their levels.
        GLuint coarseVao = 0, coarseVertices = 0, coarseIndices = 0, coarseColors = 0, coarseMask = 0; // (colours RGBA8, mask R8)
        GLuint coarseGroupBuf = 0;           // per cell: its face group id (R32UI, attribute 4)
        bool coarseGroupsOn = false;         // the cells' groups are built and uploaded: a coarse level can show group colours
        bool coarseGroupsStale = true;       // to build whole again (a new layout, new levels, or a full upload of the groups)
        std::unique_ptr<CoarseLevels> coarse;
        std::vector<uint8_t> coarseDirty;
        std::vector<uint32_t> coarsePending; // the dirty clusters, to update
        bool coarseTried = false, coarseEdited = false; // (coarseEdited: this sync marked some)
        // A big mesh's levels are built on another thread (buildCoarse), from copies: the job, and the layout and the
        // edits it started from (a new layout or an edit since: its levels are dropped and built again).
        std::future<std::unique_ptr<CoarseLevels>> coarseJob;
        uint64_t layoutSerial = 0, editSerial = 0, coarseJobLayout = 0, coarseJobEdits = 0;
        std::vector<uint32_t> drawnOrder; // the mesh triangle of each drawn triangle (meshes with UVs only)
        size_t drawnTriangles = 0;
        size_t vertexCapacity = 0;
        std::vector<uint16_t> sentCurvature; // per vertex, the cavity bits it last went up with (kKeepCurvature)
        std::vector<uint64_t> blockHash; // per UploadOrder block: hashes of its packed positions, and the rest
        std::vector<AABB> blockBox;      // per UploadOrder block: its vertices' box as last packed
        // Clusters whose culling bounds a stroke upload set from blockBox (a sphere round the box, no normal cone,
        // the old volume): refineStrokeBounds makes them exact.
        std::vector<uint32_t> looseClusters;
        std::vector<uint8_t> looseMark; // per cluster: in looseClusters
        size_t bytes[8] = {}; // GPU sizes: vertices, indices, lines, colours, mask, groups, prims, uvs + tangents

        // Dynamic topology (Mesh::changedTriangles, core/Dyntopo.h): the clusters whose triangles changed since
        // the layout was built, and blocks of triangles added past its end, are drawn from patches instead (the
        // layout skips them): each holds a cluster's current triangles with copies of their vertices, in a fixed
        // part of the patch buffers. A full upload starts over without patches.
        struct Patch {
            uint32_t key = 0;  // layout cluster, or kTailPatch + block of triangles past layoutTriangles
            uint32_t part = 0; // its part of the patch buffers
            uint32_t indices = 0, lines = 0; // drawn
            std::vector<uint32_t> verts;     // the mesh vertex of each local index
            std::vector<uint16_t> local;     // triangles (local indices), while stale
            std::vector<uint32_t> groups;    // their face groups, while stale
            std::vector<glm::vec2> uvs;      // their corners' UVs (3 each), while stale
            ClusterBounds bounds;
            bool stale = true;    // triangles changed: rebuild and upload everything
            bool uploaded = false;
        };
        std::vector<Patch> patches;
        std::vector<uint32_t> clusterPatch, tailPatch; // patch per layout cluster / per block past the layout (kNone)
        std::vector<uint32_t> chunkCluster;           // per layout chunk of triangles: its cluster
        uint32_t layoutTriangles = 0;
        GLuint patchVao = 0, patchLineVao = 0, patchVertices = 0, patchIndices = 0, patchLines = 0, patchColors = 0,
               patchMask = 0, patchGroupData = 0, patchGroupTexture = 0, patchUvData = 0, patchUvTexture = 0;
        size_t patchParts = 0; // parts the patch buffers have room for
        bool patchUvAlloc = false; // the patches' UV buffer exists (a Part with UVs, within the driver's texture buffer limit)
        std::vector<glm::vec2> patchUvShadow; // the patches' UVs as the GPU holds them (3 per triangle, per part): sent in runs
        std::vector<uint32_t> patchUvParts;   // parts whose UVs changed in this sync
        bool patchColorsOn = false, patchMaskOn = false, patchLinesOn = false;
        PositionGrid patchGrid; // the grid the patches' vertices were packed with
        size_t patchBytes = 0;
        // A mesh with a micro level (core/Micro.h) draws through this instead of the buffers above.
        std::shared_ptr<MicroRenderer> micro;
        size_t microDrawn = 0;
        // aheadOfStroke: the frames drawn so far (the open's first frame isn't made slower), and whether the stroke uploads' path has been taken once.
        mutable int strokeFrames = 0;
        mutable bool strokeUploaded = false;
    };
    MeshSlot& slot(uint32_t id); // created on first use
    static void freeSlot(MeshSlot& s);
    void sync(MeshSlot& s, Mesh& mesh, const NormalMapView* normalMap = nullptr, bool wireframe = false, bool pbr = false,
              bool hideMicro = false);
    void uploadVertices(MeshSlot& s, const Mesh& mesh, bool full);
    // `computed`: the bounds are already current (only the totals are left).
    void updateBounds(MeshSlot& s, const Mesh& mesh, bool all, bool computed = false);
    void buildLines(MeshSlot& s, const Mesh& mesh);
    void buildProxies(MeshSlot& s, const Mesh& mesh);
    bool proxyUsed_ = false; // the last draw() drew motion proxies: sync keeps them current
    glm::vec3 prevEye_{0.0f}, prevForward_{0.0f, 0.0f, -1.0f};
    bool cameraMoved_ = false; // this frame's camera differs from the last frame's (a micro level's shading catch-up waits)
    bool proxyPending_ = false; // (proxiesPending)
    bool proxyPrebuild_ = false; // (setProxyPrebuild)
    double proxyMsPerCluster_ = 0.0; // measured, so a frame's batches fit its budget on slow cores too
    // Coarse levels (docs/design/micro-coarse-lod.md; SF_COARSE_LOD=0 turns them off): plain meshes over the triangle
    // budget draw every visible cluster at one coarse level (render/Clusters.h: CoarseLevels), the finest that fits the
    // budget; full detail when it all fits.
    const bool coarseLod_ = !(std::getenv("SF_COARSE_LOD") && std::string(std::getenv("SF_COARSE_LOD")) == "0");
    void markCoarseDirty(MeshSlot& s, uint32_t c);
    void updateCoarse(MeshSlot& s, const Mesh& mesh);
    MeshSlot* slotOf(uint32_t id);
    bool spreadShare(size_t vertices);
    bool spreadSwap();
    void spreadSteps(bool calm, const char* asked); // asked: spreadFinish and its reason
    void spreadEnd(const char* how);
    void cardNote(const char* when);
    void spreadLevels();     // looks whether they are made
    void spreadLevelsDrop(); // stops them and waits
    bool spreadCells(size_t vertices);
    void applyStrokeBounds(MeshSlot& s, StrokeUpload& up);
    size_t lodBudget_ = 0; // the last still draw's triangle budget: sync builds the coarse levels of meshes over it
    void buildCoarse(MeshSlot& s, const Mesh& mesh);
    void installCoarse(MeshSlot& s, std::unique_ptr<CoarseLevels> levels, double buildMs);
    void uploadCoarsePoints(MeshSlot& s);
    void uploadCoarseAttributes(MeshSlot& s); // the cells' colours and mask (with the coarse VAO bound)
    void syncCoarseGroups(MeshSlot& s, const Mesh& mesh); // the cells' face groups, built or edited and sent
    // The ghost (setGhost), drawn on the slot ghostId_.
    GhostStroke ghost_;
    uint32_t ghostId_ = 0;
    GrabWeights grab_; // (setGrab, for the Part grabId_)
    glm::vec4 grabHow_{0.0f}; // a formula's copies, radius, exponent, strength (GrabField::formula), and each copy's centre
    std::vector<glm::vec4> grabAt_;
    uint32_t grabId_ = 0;
    struct MeshProgram;
    void setGhostUniforms(const MeshProgram& p);
    GhostStroke screenStroke_;
    ScreenStroke screenPass_;
    ScreenPicture picture_;
    // What a frame showed, as far as a picture made from it depends on it.
    struct FrameShown;
    FrameShown frameShown(uint64_t scene) const;
    enum class Ahead : uint8_t { None, No, Taken, Asked, Ready }; // No: not of this frame
    Ahead ahead_ = Ahead::None;
    std::shared_ptr<const FrameShown> aheadOf_, seen_; // seen_: the last frame's, the same since seenAt_
    double seenAt_ = 0.0;
    std::array<double, 3> aheadMs_{};
    size_t aheadTaken_ = 0, aheadAsked_ = 0, aheadGiven_ = 0;
    // One rest: the same model from the same place. Something that is sent to the card in every frame would never let a picture be, and frames be asked for without end.
    struct Rest {
        uint64_t scene = 0;
        glm::mat4 view{1.0f}, proj{1.0f};
        double since = 0.0; // when frames began to be asked for
        bool asking = false, given = false;
        int taken = 0;
        bool operator==(const Rest& o) const { return scene == o.scene && view == o.view && proj == o.proj; } // (where it is, not what came of it)
    } rest_;
    bool stepAhead(const Camera& camera, uint64_t scene, double now, std::vector<float>& depth);
    bool finishAhead(const Camera& camera); // from Taken to Asked
    bool takeAhead(const Camera& camera, uint64_t scene, std::vector<float>& depth);
    bool steady_ = false; // the last frame was as the one before
    struct ViewDrawn; // everything the last full view was drawn from
    std::shared_ptr<const ViewDrawn> viewAsDrawn_;
    bool captureShown(const RenderSettings& settings) const { return settings.showSplats && splatCount_ > 0; } // (such a view never stands)
    bool viewMayStand_ = false, viewOccluded_ = false; // viewOccluded_: occlusionDrawn_ of the kept one
    size_t viewStood_ = 0, viewStoodWrong_ = 0, viewDrawnWaiting_ = 0;
    uint64_t waitingSets_ = 0; // calls of setWaiting(): one that takes the strokes away sends nothing
    uint64_t sentUnseen_ = 0; // of gl::bufferUploads(): a landing's shares, drawn by nothing before the swap
    ViewDrawn viewNow(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings) const;
    uint64_t slotsNow() const;
    bool viewStands(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings) const;
    void keepViewDrawn(const Camera& camera, const glm::ivec4& window, const Viewport& viewport, int samples, float scale, const RenderSettings& settings);
    std::vector<uint8_t> resolvedView() const;
    bool wasAhead_ = false, viewSpoiled_ = false; // viewSpoiled_: the view's target was drawn into since the last frame
    bool pictureWanted_ = false, pictureHeld_ = false;
    ScreenSculpt::Waiting waiting_;
    uint32_t waitId_ = 0;
    GLuint waitBuffer_ = 0, waitTexture_ = 0;
    GLuint cardBuffer_ = 0, cardTexture_ = 0; // (setCardRun: the numbers)
    CardKept cardKept_;                       // (... each point after the drag's whole steps)
    CardPick cardPick_;                       // (... where a press meets what it shows)
    uint32_t cardAhead_ = 0;
    bool cardBesideWanted_ = false;
    bool cardWanted_ = false;
    bool cardBehind(uint32_t id, const CardRun& next, size_t room); // setCardRun(Behind): what is drawn so far is kept as it is
    void sendCardNumbers(const std::vector<glm::vec4>& data);
    const GrabField* cardShares_ = nullptr;   // (... the points' weights, if they have some)
    size_t cardLanded_ = 0;                   // (CardRun::before, as last told)
    size_t cardSeen_ = 0;                     // steps whose clusters are marked for good
    float cardMost_ = 0.0f;                   // how far a point may have gone
    float cardMostBefore_ = 0.0f;             // (... in the drags before the last)
    std::vector<CardDrag> cardBefore_;        // done, drawn before the last one (without kept places: those have them)
    CardDrag cardLast_;                       // the last one, as last told
    bool cardWhole_ = false;                  // (... all of it fitted)
    bool waitsFor(uint32_t id) const { return !waitHidden_ && !waiting_.data.empty() && id == waitId_; }
    void bindWaiting(uint32_t id, GLint on);
    ClusterBounds drawnBounds(const MeshSlot& s, uint32_t cluster, const ClusterBounds& b) const;
    glm::mat4 pictureView_{1.0f}, pictureProj_{1.0f}; // the held one's
    glm::ivec3 pictureFrom_{0}; // the last whole view drawn into viewFbo_: width, height, samples (0: none)
    PictureSurface::Look pictureLook_; // the material it was drawn with
    PictureSurface::Look pictureLook(const RenderSettings& settings) const;
    static bool sameLook(const RenderSettings& a, const RenderSettings& b); // nothing the picture shows as it was at the press differs
    RenderSettings pictureSettings_; // the last whole view's
    bool factsPass_ = false;
    // What a stroke needs, made before it (RendererAhead.cpp).
    struct AheadStep {
        enum class What : uint8_t { Mesh, Picture } what = What::Mesh;
        int features = 0; // Mesh: the program's; Picture: which part of ScreenPicture::ahead
        int target = 0;   // Mesh: samples a pixel, or the facts' target
        bool picture = false; // a stroke on the picture waits for it at its press
    };
    struct AheadTarget { GLuint fbo = 0, textures[3] = {}, buffers[2] = {}; };
    std::vector<AheadStep> strokeNeeds(const MeshSlot& s, int features, int samples) const; // THE list, without what is made already
    static int aheadKey(const AheadStep& a);
    int drawnSamples() const { return std::max(viewSamples_, 1); } // (not asked of the driver, each frame: that waits for its thread)
    bool aheadMay(const RenderSettings& settings) const;
    bool aheadOpens(const MeshSlot& s, const RenderSettings& settings) const; // the frame that first shows a heavy model: somebody waits for it anyway
    void aheadHand(const RenderSettings& settings);
    void handMesh(int features);
    bool meshHanded(int features) const;
    std::map<int, ProgramMaking> handed_; // by meshProgramKey: with the driver, not asked for yet
    std::set<int> aheadHanded_;           // the looks aheadHand has seen to
    std::chrono::steady_clock::time_point strokeAt_{}; // when a stroke was last down
    void aheadTook(const AheadStep& a, double ms);
    void aheadUsed(int features);
    void aheadOfStroke(const MeshSlot& s, int features, const RenderSettings& settings, const std::function<void(const MeshProgram*)>& use);
    void aheadOfPicture(const RenderSettings& settings);
    void aheadOfCard(const RenderSettings& settings);
    void aheadOfMask(bool opens, const RenderSettings& settings, const PictureSurface::Look& look);
    static bool makeAheadTarget(AheadTarget& t, int target);
    static void dropAheadTarget(AheadTarget& t);
    std::set<int> aheadDone_;
    bool pictureAhead_ = false, aheadSoon_ = false, aheadWaits_ = false, aheadShown_ = false, aheadWanted_ = false, aheadPicture_ = false;
    double aheadSpent_ = 0.0, aheadCarried_ = 0.0; // ms this frame, and the part of it before draw()
    int aheadLate_ = 0;
    bool drawFacts();
    bool drawBehind(const Camera& camera); // for holdPicture where other Parts are shown: the view without the active one
    Viewport pictureViewport_; // the held view's, as draw() had it
    bool activeMasked() const;
    // ... the window it was drawn for (width, height, a split pane, unlit) and its resolution scale; what of the target
    // goes where in the window, and the colour around it (alpha 0: the target holds that too).
    glm::ivec4 pictureWindow_{0}, pictureSource_{0}, pictureTo_{0};
    float pictureScale_ = 1.0f;
    glm::vec4 pictureSurround_{0.0f};
    GLuint paneFbo_ = 0, paneTex_ = 0; // the other pane of a scaled split view, at its size in the window (paneAt_)
    glm::ivec4 paneAt_{0};
    bool activeDepth(std::vector<float>& depth); // for holdPicture where other Parts are shown: the active one's depths, drawn by itself
    glm::ivec4 pictureRect_{0}; // the view's place in it (frameViewport_ is the last draw's of any kind: a thumbnail's too)
    // View shadows and AO (render/Occlusion.h): the pass, and what draw() worked out for it this frame.
    OcclusionPass occlusion_;
    struct StillGl;
    StillGl* still_ = nullptr; // Still Render's targets and programs (RendererStill.cpp), made on the first frame
    OcclusionParams frameOcclusion_;
    bool frameOcclusionWanted_ = false;
    bool occlusionDrawn_ = false;
    // The pass over the frame draw() just drew into `drawFbo` (resolved into `resolveFbo`), when it is wanted.
    void applyOcclusion(GLuint drawFbo, GLuint resolveFbo, int width, int height);
    void prepareOcclusion(const RenderSettings& settings, bool pbr, const glm::mat4& view);
    bool screenStrokeDrawn_ = false;
    void syncNormalMap(MeshSlot& s, const Mesh& mesh, const NormalMapView* normalMap);
    // `indicesDone`: the index buffer and drawCount are already written (a full upload writes them while
    // building the layout).
    void uploadFaces(MeshSlot& s, const Mesh& mesh, bool wantUvs, bool indicesDone = false);
    // The Face group brush's strokes: re-sends the groups of the triangles Mesh::groupChanged lists, a chunk at a time (a few
    // hundred bytes), where uploadFaces would rebuild the whole per-triangle state. False when it can't (hidden triangles,
    // patches, quads, a new id past 16 bits, no group buffer yet): the caller then does the full upload.
    bool updateGroups(MeshSlot& s, const Mesh& mesh);
    void uploadIndices(MeshSlot& s, const Mesh& mesh);
    // Dynamic topology patches: notePatches marks what Mesh::changedTriangles touched, preparePatches rebuilds
    // the stale ones on the CPU (each false when a full upload is due instead: too many, or a patch too big),
    // uploadPatches sends them and every patch vertex the mesh marked dirty, drawPatches draws them.
    bool notePatches(MeshSlot& s, const Mesh& mesh);
    bool preparePatches(MeshSlot& s, const Mesh& mesh, bool wireframe);
    void uploadPatches(MeshSlot& s, const Mesh& mesh, bool wireframe);
    static void resetPatches(MeshSlot& s);
    std::vector<uint32_t> patchLocal_, patchStamp_; // preparePatches: mesh vertex -> local index (this stamp)
    uint32_t patchStampValue_ = 0;
    std::vector<std::pair<uint32_t, uint32_t>> dirtyRuns_; // scratch for sync: UploadOrder::dirtyRuns
    std::vector<uint8_t> staging_;                         // scratch for sync: gathered vertex data
    std::vector<uint8_t> blockChanged_, blockMoved_;      // scratch for uploadVertices, per block
    std::vector<std::pair<uint32_t, uint32_t>> movedRuns_; // the dirty runs whose positions moved
    void syncTexture(MeshSlot& s, Mesh& mesh, bool pbr);
    void uploadTangents(MeshSlot& s, const std::vector<glm::vec4>& all);
    // Image-based lighting (core/EnvironmentMath.h): the prefiltered environment (RGB16F, a mip per roughness
    // level), the BRDF table (RG16F) and the SH9, built when the environment first shows or changes.
    bool ensureEnvironment(int index);
    void setPbrUniforms(const MeshProgram& p, const RenderSettings& settings, bool textured, const MeshSlot& s);
    void setLightUniforms(const MeshProgram& p, const RenderSettings& settings) const;
    float drawAlpha_ = 1.0f;     // the opacity the next meshes draw with (X-Ray's see-through Parts)
    bool scaleFailed_ = false;   // the scaled view couldn't reach the window: full resolution from then on
    bool keepBackfaces_ = false;
    GLenum xrayCull_ = 0;        // X-Ray's lone Part: the faces this pass culls (GL_FRONT, then GL_BACK) // X-Ray's lone see-through Part: draw its back faces too (cull)
    GLuint envTexture_ = 0, brdfTexture_ = 0, envBgProgram_ = 0;
    GLuint floorProgram_ = 0;   // drawFloorGrid's, linked when the grid first shows
    bool floorGridDrawn_ = false;
    struct EnvJob;
    std::shared_ptr<EnvJob> envJob_;
    std::function<void()> envWake_;
    int envIndex_ = -1, envFailedIndex_ = -1;
    std::string envError_; // why environment envErrorIndex_ could not be loaded (the view shows Studio instead)
    int envErrorIndex_ = -1;
    uint32_t envRevision_ = 0; // environmentsRevision() when envIndex_ was chosen
    SH9 envSh_;
    glm::mat3 frameViewToEnv_{1.0f};
    glm::vec3 envLookDirection_{0.0f, 0.0f, -1.0f}; // the main view's (frameViewToEnv_ is the last pass drawn)
    // The clusters of `s` to draw this frame: in full (drawClusters_), and with `proxy` as their motion proxy
    // where it is built (proxyClusters_).
    void cull(const MeshSlot& s, const CullView& view, bool proxy = false);
    // The coarse-level cull: every visible cluster in full (drawClusters_) if that fits `budget`, else at one level
    // (coarseClusters_, coarseLevel_), the finest that fits; never a level a visible cluster lacks (render/Clusters.h
    // coarsePickLevel): then in full, or with `proxy` as cull's motion proxy.
    void cullCoarse(const MeshSlot& s, const CullView& view, size_t budget, bool proxy);
    std::vector<uint32_t> coarseClusters_;
    size_t lastCoarseClusters_ = 0;
    bool previewOnly_ = false, stillWanted_ = false, stroking_ = false;
    uint64_t fullUploads_ = 0;
    // The same while strokes wait for the mesh and its points go through their dabs first: many times as much, so a turning view gets a budget of
    // its own (waitingBudget). Not known yet: taken as slow, a coarse frame or two instead of a long one.
    double waitMsPerTriangle_ = 0.0;
    bool waitDrawn_ = false; // the last frame drew such points
    int waitSlow_ = 0;           // frames in a row over 100 ms that did
    bool waitHidden_ = false;    // this frame leaves the strokes out
    size_t waitingBudget(size_t budget) const;
    StillRate stillRate_; // the measured GPU time per triangle
    bool fullTry_ = false;
    bool viewPass_ = false; // draw() draws the view itself
    bool viewCoarse_ = false;
    bool aside_ = false;    // ... something else (Aside)
    // Around a draw() that isn't the view's (a thumbnail, the silhouette): what the view's last frame drew stays told.
    struct Aside {
        Renderer& r;
        const size_t drawn = r.lastDrawn_, coarse = r.lastCoarseClusters_;
        const bool preview = r.previewOnly_, still = r.stillWanted_, proxy = r.proxyUsed_, before = r.aside_;
        explicit Aside(Renderer& renderer) : r(renderer) { r.aside_ = true; }
        Aside(const Aside&) = delete;
        Aside& operator=(const Aside&) = delete;
        ~Aside() {
            r.lastDrawn_ = drawn, r.lastCoarseClusters_ = coarse;
            r.previewOnly_ = preview, r.stillWanted_ = still, r.proxyUsed_ = proxy, r.aside_ = before;
        }
    };
    double previewMs_ = 0.0, previewLimitMs_ = 100.0; // what stayed on its preview in the last frame: its estimate in full
    uint64_t previewTriangles_ = 0;
    StillRate waitRate_;  // ... and with waiting strokes drawn: what the view at rest goes by
    bool previewWaits_ = false;
    double triangleRateM_ = 0.0;    // calibrated, million triangles a second (0 = unknown)
    std::vector<uint8_t> coarseLevel_;
    // `litsphere`: the mesh's own (SceneMesh::litsphere), kLitSphereScene = settings.litsphere.
    void drawSlot(const MeshSlot& s, bool active, bool flat, int litsphere, const RenderSettings& settings);
    // The Lit Sphere a draw item is shaded with (its own or the view's), and the active Part's (the screen stroke's).
    static int litsphereOf(int item, const RenderSettings& settings) { return item == kLitSphereScene ? settings.litsphere : item; }
    int activeLitSphere_ = kLitSphereScene; // the active mesh's SceneMesh::litsphere, as of the last syncScene
    enum class DrawPart { Triangles, Lines, Proxy };
    void drawPatches(const MeshSlot& s, GLenum mode, DrawPart part, GLint primBaseLocation);
    void drawClusters(const MeshSlot& s, const std::vector<uint32_t>& clusters, GLenum mode, DrawPart part, GLint primBaseLocation);
    std::vector<uint32_t> proxyClusters_;
    std::vector<GLsizei> drawCounts_;
    std::vector<const void*> drawOffsets_;
    std::vector<GLint> drawBases_;
    std::vector<uint32_t> drawClusters_;
    std::vector<uint32_t> extraClusters_[4]; // drawSlot: clusters a ghost dab reaches (1), a draft moved (2), both
    uint32_t draftId_ = 0;                   // setDraftNormals
    bool cullBackfaces_ = false; // the last cull(): back faces can't show (so the GPU may skip them too)
    bool forceBackfaces_ = false; // this frame: RenderSettings::backfaceCulling (#68), back faces never drawn
    std::vector<uint32_t> cullScratch_;
    size_t lastDrawn_ = 0;
    bool viewDrawn_ = false; // (takeViewDrawn)
    // The frame draw() is drawing: matrices, the view's rectangle (x, y, w, h) and its culling.
    glm::mat4 frameView_{1.0f}, frameProj_{1.0f};
    glm::vec4 frameViewport_{0.0f};
    CullView frameCull_;
    glm::mat3 frameNormalFix_{1.0f}; // see normalFixFor; identity but inside drawItem
    static glm::mat3 normalFixFor(const glm::mat3& m);
    // Mesh shader variants by feature bits (kPaint, kPrim, kTextured, kNormalMap, kFlat, kPbr), compiled on first use.
    struct MeshProgram {
        GLuint id = 0;
        bool warm = false;   // (kLive) it has drawn: the driver is done with it
        bool failed = false; // the driver rejected this variant (logged once): draws use a simpler one
        GLint normalFix = -1;
        GLint uvWidth = -1;
        GLint view = -1, proj = -1, gridOrigin = -1, gridStep = -1, viewport = -1, projScale = -1, baseColor = -1, paint = -1,
              showMask = -1, maskDarkness = -1, maskColor = -1, groups = -1, litsphere = -1, litsphereCavity = -1, dim = -1, primBase = -1, coarseGroups = -1,
              hasPaint = -1, unlit = -1, normalFlipY = -1, twoSided = -1, checker = -1, checkerScale = -1, tintShift = -1, lightRot = -1,
              lightLevels = -1, alpha = -1, microWire = -1, occAlpha = -1, occLight = -1, lightCount = -1, lightDirs = -1,
              lightCols = -1;
        GLint hasOrm = -1, hasEmissive = -1, hasMatNormal = -1, envLevels = -1, exposure = -1, toneMap = -1, material = -1,
              pbrCavity = -1, viewToEnv = -1, sh = -1, glass = -1, glassTint = -1, projZ = -1, refract = -1, invProj = -1;
        // The units the environment and BRDF table are bound to (meshProgram: a micro level's own buffers hold 8-15), and the
        // glass pass's back-face depth and scene colour (13 and 14; a micro level's program has them on 6 and 7).
        GLenum envUnit = 0x84CA, brdfUnit = 0x84CB; // GL_TEXTURE10, GL_TEXTURE11
        GLenum backDepthUnit = 0x84CD, sceneUnit = 0x84CE, sceneDepthUnit = 0x84CF; // GL_TEXTURE13, 14, 15 (a micro level's: 6, 7, 5)
        GLint ghostGroups = -1, ghostRange = -1, ghostEdge = -1, ghostA = -1, ghostB = -1, ghostC = -1, ghostD = -1, ghostBound = -1, ghostKind = -1, ghostFocal = -1, ghostWeights = -1, grabHow = -1;
        GLint waiting = -1;
    };
    static constexpr int kPaint = 1, kPrim = 2, kTextured = 4, kNormalMap = 8, kFlat = 16, kMicro = 32, kGhost = 64,
                         kPbr = 128, kGlass = 256, // kGlass: the see-through Parts' shading (their own pass)
                         kFacts = 512; // what each pixel is instead of its light (drawFacts)
    static constexpr int kFocus = kPaint; // with kMicro: a streamed level (render/MicroFocus.h; micro programs never paint)
    static constexpr int kWide = kGhost;  // with kMicro: the per-slot tables are 2D textures (past the GPU's buffer-texture limit: TexelStore.h)
    static constexpr int kTiles = kPrim;  // with kMicro: Adaptive Detail tile pages (render/MicroTilePages.h; only while a Part has some)
    // With kMicro: the clusters whose shading waits (MicroRenderer::deferShading). Its own program: on an M1 Pro that part, asked for by nothing, made every
    // pixel of every micro level cost 1.7 times as much.
    static constexpr int kLive = kNormalMap;
    // With kLive: the heights beside a chunk's edge come from a 2D texture (MicroRenderer::ghostsWide: by the card, so one card builds one of the two forms).
    static constexpr int kGhostWide = 1024;
    static int liveBits(); // kLive, and kGhostWide on a card that needs it
    MeshProgram programs_[kVariants];
    void drawMicro(const MeshSlot& s, bool active, bool flat, int litsphere, const RenderSettings& settings);
    std::string programError_;
    const MeshProgram* meshProgram(int features);
    bool vertexIdHasBase_ = true; // gl_VertexID includes the base vertex (checked at init; else per-cluster draws)
    bool checkVertexIdBase();
    // (A list: a slot stays put while others come and go, so prepareStrokeUpload can work on one from another thread.)
    std::list<MeshSlot> slots_;
    struct DrawItem {
        uint32_t id;
        bool active;
        bool flat;
        int litsphere = kLitSphereScene; // SceneMesh::litsphere
        bool moved = false;      // drawn with `model` (a linked copy, #94)
        glm::mat4 model{1.0f};
        PartGlass glass;
        float ghost = 0.0f;      // SceneMesh::ghost
        bool glassDraw = false;  // drawn this frame in the glass pass (set by draw(); drawItem skips it in the opaque ones)
    };
    // Glass (core/PartGlass.h): drawn after the opaque Parts and X-Ray, each Part farthest first as its back faces and
    // then its front faces, blended with a Fresnel opacity. glassPass_: 0 = not in a glass pass, 1 = the blended
    // faces, 2 = the back faces' depth into backDepthTex_ (the front faces read it for the thickness tint), 3 = the opaque
    // Parts' depth into sceneDepthTex_ (drawItem then draws the opaque Parts, not the glass ones).
    void drawGlassParts(std::vector<DrawItem*>& items, int targetWidth, int targetHeight, const RenderSettings& settings);
    void setGlassUniforms(const MeshProgram& p, const MeshSlot& s) const;
    bool ensureBackDepth(int width, int height);
    void freeBackDepth();
    // Screen-space refraction: the opaque scene (what the frame holds before the glass pass) copied into a texture the glass
    // shaders sample where the refracted view ray lands; its mip chain is the frosted blur. One copy per frame, only while a
    // glass Part is visible; freed with the back-depth target when the last one goes.
    bool copySceneColor(GLuint readFbo, int width, int height, bool mips);
    void freeSceneColor();
    GLuint sceneColorTex_ = 0, sceneColorFbo_ = 0;
    // ... and the opaque scene's depth beside it: its own depth-only target, drawn by a depth pass of the opaque Parts just
    // before the glass pass (not a blit: a multisample depth blit is silently a no-op on some drivers, Mesa on Apple
    // silicon 11-29), so a refracted ray that lands on something in front of the glass is not shown through it; without
    // the target (a driver that can't make it) the colour alone refracts.
    bool ensureSceneDepth(int width, int height);
    void freeSceneDepth();
    GLuint sceneDepthTex_ = 0, sceneDepthFbo_ = 0, sceneDepthRb_ = 0;
    int sceneDepthW_ = 0, sceneDepthH_ = 0, sceneDepthFailedW_ = 0, sceneDepthFailedH_ = 0;
    int sceneColorW_ = 0, sceneColorH_ = 0, sceneColorFailedW_ = 0, sceneColorFailedH_ = 0;
    GLuint sceneColorFailedFbo_ = 0;   // (the failure is remembered per target: the window may refuse what the view target gives)
    bool sceneColorReady_ = false;     // this frame's copy is there (the glass pass samples it)
    bool sceneDepthReady_ = false;     // ... with the depth
    bool glassRefractionLast_ = false; // ... was, at the last glass pass
    int glassPass_ = 0;
    PartGlass glassCur_;
    float glassScale_ = 1.0f; // the drawn Part's model scale (view-space lengths)
    GLuint backDepthTex_ = 0, backDepthFbo_ = 0, backDepthRb_ = 0;
    int backDepthW_ = 0, backDepthH_ = 0, backDepthFailedW_ = 0, backDepthFailedH_ = 0;
    bool backDepthReady_ = false;
    bool glassDrawnLast_ = false;
    int glassItemsLast_ = 0;
    // drawSlot for `item`: with its model matrix in the frame's view and culling (restored after).
    void drawItem(const MeshSlot& s, const DrawItem& item, const RenderSettings& settings);
    std::vector<DrawItem> drawList_;      // visible meshes, in scene order
    BufferUpload upload_;                 // updateGroups' partial updates, as GPU copies where BufferSubData is unsafe (render/BufferUpload.h)
    std::vector<uint32_t> visibleGroups_; // scratch for uploadFaces
    std::vector<glm::vec2> visibleUvs_;   // scratch for uploadFaces
    std::vector<GLuint> litsphereTextures_; // one per lit sphere (core/Lit Sphere.h): the built-ins, then custom ones
    // The built-ins' pixels are drawn on a thread after start-up (~60 of them: too many to wait for) and uploaded on first
    // use; one asked for before the thread got to it is drawn there and then.
    struct LitSphereBake;
    std::shared_ptr<LitSphereBake> litsphereBake_;
    std::future<void> litsphereBakeJob_; // joins the thread when the Renderer goes
    mutable std::vector<char> litsphereFilled_; // built-ins whose texture holds its pixels
    void fillLitSphere(int index) const;
    std::vector<uint64_t> litsphereHashes_; // the custom lit sphere pixels each texture holds
    uint64_t litsphereRevision_ = 0;
    void syncLitSpheres(); // uploads custom lit spheres added or changed since the last call (syncScene and draw call it)
    static void uploadLitSphere(GLuint texture, int size, const std::vector<uint8_t>& pixels);
};

} // namespace sf
