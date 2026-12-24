// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/TextureProjection.h"

#include "core/Document.h"
#include "core/LayerStack.h"
#include "core/Mesh.h"
#include "core/Texture.h"
#include "core/Undo.h"

#include <algorithm>
#include <cmath>

namespace sf {

const char* projectionKindId(ProjectionKind k) {
    switch (k) {
    case ProjectionKind::Triplanar: return "triplanar";
    case ProjectionKind::Planar: return "planar";
    case ProjectionKind::Spherical: return "spherical";
    case ProjectionKind::Cylindrical: return "cylindrical";
    }
    return "triplanar";
}

bool parseProjectionKind(const std::string& text, ProjectionKind& out) {
    for (int k = 0; k < 4; ++k)
        if (text == projectionKindId(ProjectionKind(k))) {
            out = ProjectionKind(k);
            return true;
        }
    return false;
}

namespace {

// The three planes' object-space axes (right-handed frames: U x V = the plane's normal, so the images read the right
// way round from outside on every side): X plane U = -sx z, V = y; Y plane U = sy x, V = -z; Z plane U = sz x, V = y.
struct PlaneFrame {
    glm::vec3 u, v, n;
};
void planeFrames(const glm::vec3& sign, PlaneFrame f[3]) {
    f[0] = {glm::vec3(0, 0, -sign.x), glm::vec3(0, 1, 0), glm::vec3(sign.x, 0, 0)};
    f[1] = {glm::vec3(sign.y, 0, 0), glm::vec3(0, 0, -1), glm::vec3(0, sign.y, 0)};
    f[2] = {glm::vec3(sign.z, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, sign.z)};
}

// sRGB texels to linear before filtering, as the GPU filters an sRGB texture.
glm::vec3 sampleLinear(const MaterialSetPlanes& planes, const std::vector<uint8_t>& plane, float u, float v) {
    if (plane.empty() || planes.width <= 0) return glm::vec3(0.0f);
    const float fx = wrapTile(u) * float(planes.width) - 0.5f, fy = wrapTile(v) * float(planes.height) - 0.5f;
    const float flx = std::floor(fx), fly = std::floor(fy);
    const int x0 = int(flx), y0 = int(fly);
    const float tx = fx - flx, ty = fy - fly;
    const auto lin = [&](int x, int y) { return srgbToLinear(glm::vec3(planes.texel(plane, x, y))); };
    return (lin(x0, y0) * (1 - tx) + lin(x0 + 1, y0) * tx) * (1 - ty) + (lin(x0, y0 + 1) * (1 - tx) + lin(x0 + 1, y0 + 1) * tx) * ty;
}

} // namespace

TriplanarCoords triplanarCoords(const TriplanarParams& params, const glm::vec3& p, const glm::vec3& n) {
    TriplanarCoords c;
    c.sign = glm::vec3(n.x < 0.0f ? -1.0f : 1.0f, n.y < 0.0f ? -1.0f : 1.0f, n.z < 0.0f ? -1.0f : 1.0f);
    PlaneFrame f[3];
    planeFrames(c.sign, f);
    const float scale = 1.0f / std::max(params.tileScale, 1e-6f);
    const float a = glm::radians(params.rotation), cs = std::cos(a), sn = std::sin(a);
    for (int i = 0; i < 3; ++i) {
        const glm::vec2 q(glm::dot(p, f[i].u) * scale, glm::dot(p, f[i].v) * scale);
        c.uv[i] = glm::vec2(cs * q.x - sn * q.y, sn * q.x + cs * q.y);
    }
    const float k = std::clamp(params.blendSharpness, 1.0f, 16.0f);
    glm::vec3 w(std::pow(std::abs(n.x), k), std::pow(std::abs(n.y), k), std::pow(std::abs(n.z), k));
    const float sum = w.x + w.y + w.z;
    c.weight = sum > 1e-12f ? w / sum : glm::vec3(0, 1, 0);
    return c;
}

glm::mat4 projectionLocalMatrix(const PartFrame& f) {
    const float inv = 1.0f / std::max(f.scale, 1e-9f);
    const glm::mat3 at = glm::transpose(f.axes) * inv;
    glm::mat4 m(at);
    m[3] = glm::vec4(-(at * f.origin), 1.0f);
    return m;
}

ProjectedMaterial sampleTriplanar(const MaterialSetPlanes& planes, const TriplanarParams& params, const glm::vec3& pIn,
                                  const glm::vec3& nIn, const PartFrame* frame) {
    ProjectedMaterial m;
    glm::vec3 p = pIn, n = nIn;
    if (frame && !frame->identity()) {
        p = glm::transpose(frame->axes) * (pIn - frame->origin) / std::max(frame->scale, 1e-9f);
        n = glm::normalize(glm::transpose(frame->axes) * nIn);
    }
    const TriplanarCoords c = triplanarCoords(params, p, n);
    PlaneFrame f[3];
    planeFrames(c.sign, f);
    const float a = glm::radians(params.rotation), cs = std::cos(a), sn = std::sin(a);
    glm::vec3 color(0.0f), emissive(0.0f), normal(0.0f);
    glm::vec4 orm(0.0f);
    for (int i = 0; i < 3; ++i) {
        const float w = c.weight[i];
        if (w <= 0.0f) continue;
        const glm::vec2& uv = c.uv[i];
        color += sampleLinear(planes, planes.color, uv.x, uv.y) * w;
        orm += planes.sample(planes.orm, uv.x, uv.y) * w;
        if (planes.hasEmissive()) emissive += sampleLinear(planes, planes.emissive, uv.x, uv.y) * w;
        // The plane's tangent-space normal: its slope back from the rotated image axes into the plane's axes, then
        // whiteout blending onto the surface normal (the slope added to the normal's components along the plane, the
        // height weighted by how much the surface faces the plane).
        const glm::vec3 t = glm::vec3(planes.sample(planes.normal, uv.x, uv.y)) * 2.0f - 1.0f;
        const glm::vec2 slope(cs * t.x + sn * t.y, -sn * t.x + cs * t.y);
        const glm::vec3 tn(slope.x + glm::dot(n, f[i].u), slope.y + glm::dot(n, f[i].v), std::abs(t.z) * glm::dot(n, f[i].n));
        normal += (tn.x * f[i].u + tn.y * f[i].v + tn.z * f[i].n) * w;
    }
    m.color = color;
    m.ao = orm.x;
    m.roughness = orm.y;
    m.metallic = orm.z;
    m.opacity = orm.w;
    m.emissive = emissive;
    const float len = glm::length(normal);
    m.normal = len > 1e-6f ? normal / len : n;
    if (frame && !frame->identity()) m.normal = glm::normalize(frame->axes * m.normal);
    return m;
}

glm::vec3 toTangentSpace(const glm::vec3& n, const glm::vec3& tangent, const glm::vec3& bitangent, const glm::vec3& normal) {
    const glm::vec3 t(glm::dot(n, tangent), glm::dot(n, bitangent), glm::dot(n, normal));
    const float len = glm::length(t);
    return len > 1e-6f ? t / len : glm::vec3(0, 0, 1);
}

bool bakeMaterialSet(Document& doc, int part, std::string& message) {
    if (part >= 0 && part != doc.activePart) {
        message = "Select the Part first: Bake to texture works on the active Part";
        return false;
    }
    Mesh& m = doc.mesh;
    Part& p = doc.activePartInfo();
    if (p.materialSet().empty()) {
        message = p.name + " wears no material set";
        return false;
    }
    if (!hasTexture(m)) {
        message = "The Part has no texture: Tool > Texture Image > New Texture (UVs first)";
        return false;
    }
    const MaterialSet* set = findMaterialSet(p.materialSet().id);
    if (!set) {
        message = "The material set '" + p.materialSet().id + "' is not in the library";
        return false;
    }
    std::string err;
    const std::shared_ptr<const MaterialSetPlanes> planes = materialSetPlanes(set->id, err);
    if (!planes) {
        message = err;
        return false;
    }
    UndoRecord r = captureTexture(m, "Bake material set");
    PaintTexture& t = *m.texture;
    auto f = std::make_shared<FillLayer>();
    f->material = set->base;
    // What the set gives: colour, roughness, metallic, AO, opacity, the normal (the height's slope folded into it, as the
    // view shows it: the Height channel stays untouched so the normal isn't counted twice), emissive when the set has one.
    f->material.channels = channelBit(Channel::BaseColor) | channelBit(Channel::Roughness) | channelBit(Channel::Metallic) |
                           channelBit(Channel::Normal) | channelBit(Channel::AO) | channelBit(Channel::Opacity) |
                           (planes->hasEmissive() ? channelBit(Channel::Emissive) : 0u);
    MaskEffect fill;
    fill.kind = MaskEffectKind::Fill;
    fill.value = 1.0f;
    f->effects.push_back(fill);
    auto proj = std::make_shared<FillProjection>();
    proj->kind = uint8_t(ProjectionKind::Triplanar);
    proj->setId = set->id;
    proj->tileScale = p.materialSet().tileScale;
    proj->rotation = p.materialSet().rotation;
    proj->blendSharpness = p.materialSet().blendSharpness;
    proj->frame = m.frame; // (the Part's frame at bake time: a later move leaves the baked texture as it was)
    f->projection = proj;
    for (int c = 1; c < kChannelCount; ++c)
        if (f->material.channels & (1u << c)) setChannelEnabled(t, Channel(c), true);
    const int i = addTextureLayer(t, uniqueTextureLayerName(t, set->name), -2);
    t.layers[size_t(i)].fill = std::move(f);
    t.layers[size_t(i)].mask.assign(t.texelCount() * 4, 0);
    for (size_t k = 0; k < t.layers[size_t(i)].mask.size(); k += 4)
        t.layers[size_t(i)].mask[k] = t.layers[size_t(i)].mask[k + 1] = t.layers[size_t(i)].mask[k + 2] = 255;
    std::string note;
    if (!ensureFillMeshMaps(doc, err)) note = err.empty() ? " (baking Mesh Maps: the layer fills in when they are ready)" : " (Mesh Maps: " + err + ")";
    PaintTexture& tt = *m.texture;
    evaluateFillLayer(m, tt, i);
    compositeTextureAll(tt);
    finishTextureUndo(r, m);
    // The same step takes the set off the Part: the texture shows what it showed.
    r.part = std::make_shared<PartStep>();
    r.part->id = p.id;
    r.part->isMaterialSet = true;
    r.part->materialSet = p.materialSet();
    p.setMaterialSet(PartMaterialSet());
    doc.undo.push(std::move(r));
    doc.modified = true;
    message = "Baked " + set->name + " into " + p.name + "'s texture as a Fill layer" + note;
    return true;
}

// ---------------------------------------------------------------------------
// Parts
// ---------------------------------------------------------------------------

namespace {
bool pushMaterialStep(Document& doc, int part, const PartMaterialSet& next, const std::string& label) {
    Part& p = doc.parts[size_t(part)];
    if (p.materialSet() == next) return false;
    UndoRecord r;
    r.label = label;
    r.part = std::make_shared<PartStep>();
    r.part->id = p.id;
    r.part->isMaterialSet = true;
    r.part->materialSet = p.materialSet();
    p.setMaterialSet(next);
    doc.partUndo(part).push(std::move(r));
    doc.modified = true;
    return true;
}
} // namespace

bool applyMaterialSet(Document& doc, int part, const std::string& id, const TriplanarParams* params, std::string& message) {
    if (part < 0) part = doc.activePart;
    if (part >= doc.partCount()) {
        message = "No such Part";
        return false;
    }
    Part& p = doc.parts[size_t(part)];
    if (id.empty()) {
        if (p.materialSet().empty()) {
            message = p.name + " wears no material set";
            return true;
        }
        pushMaterialStep(doc, part, PartMaterialSet(), "Remove material set");
        message = "Took the material set off " + p.name;
        return true;
    }
    const MaterialSet* set = findMaterialSet(id);
    if (!set) {
        message = "Unknown material set '" + id + "'";
        return false;
    }
    PartMaterialSet next;
    next.id = set->id;
    const TriplanarParams& t = params ? *params : set->params;
    next.tileScale = std::clamp(t.tileScale, 0.001f, 1000.0f);
    next.rotation = std::clamp(t.rotation, -360.0f, 360.0f);
    next.blendSharpness = std::clamp(t.blendSharpness, 1.0f, 16.0f);
    pushMaterialStep(doc, part, next, "Material set " + set->name);
    message = set->name + " on " + p.name + " (tile " + std::to_string(next.tileScale).substr(0, 5) + ")";
    return true;
}

bool setMaterialSetParams(Document& doc, int part, const TriplanarParams& params, std::string& message) {
    if (part < 0) part = doc.activePart;
    if (part >= doc.partCount()) {
        message = "No such Part";
        return false;
    }
    Part& p = doc.parts[size_t(part)];
    if (p.materialSet().empty()) {
        message = p.name + " wears no material set";
        return false;
    }
    PartMaterialSet next = p.materialSet();
    next.tileScale = std::clamp(params.tileScale, 0.001f, 1000.0f);
    next.rotation = std::clamp(params.rotation, -360.0f, 360.0f);
    next.blendSharpness = std::clamp(params.blendSharpness, 1.0f, 16.0f);
    pushMaterialStep(doc, part, next, "Material set settings");
    message = "Material set on " + p.name + ": tile " + std::to_string(next.tileScale).substr(0, 5) + ", rotation " +
              std::to_string(int(std::lround(next.rotation))) + ", blend " + std::to_string(next.blendSharpness).substr(0, 4);
    return true;
}

} // namespace sf
