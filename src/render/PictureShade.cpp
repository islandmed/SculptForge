// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/PictureShade.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <string>

namespace sf {

bool setPictureShade(GLuint prog, const PictureMaterial& m, const PictureShadeUnits& units) {
    const bool pbr = m.kind == PictureMaterial::Kind::Pbr, lit = m.kind == PictureMaterial::Kind::LitSphere;
    if (!m.drawable()) return false;
    const auto at = [&](const char* name) { return gl::GetUniformLocation(prog, name); };
    const auto list = [&](const char* name) { // (an array's place: by its first element; some drivers want the bare name)
        const GLint first = at((std::string(name) + "[0]").c_str());
        return first >= 0 ? first : at(name);
    };
    const int lights = std::clamp(m.lights, 0, int(m.lightDirs.size()));
    gl::Uniform1i(at("uShadeKind"), int(m.kind));
    gl::Uniform1i(at("uLitSphereTex"), units.litsphere);
    gl::Uniform1i(at("uEnvTex"), units.environment);
    gl::Uniform1i(at("uBrdfLut"), units.brdf);
    gl::UniformMatrix3fv(at("uLightRot"), 1, GL_FALSE, glm::value_ptr(m.lightRot));
    gl::Uniform2f(at("uLightLevels"), m.lightLevels.x, m.lightLevels.y);
    gl::Uniform3fv(at("uShadeColour"), 1, glm::value_ptr(m.colour));
    gl::Uniform1i(at("uLightCount"), lights);
    if (lights > 0) {
        gl::Uniform3fv(list("uLightDir"), lights, glm::value_ptr(m.lightDirs[0]));
        gl::Uniform3fv(list("uLightCol"), lights, glm::value_ptr(m.lightColours[0]));
    }
    const auto bind = [](int unit, GLuint id) {
        gl::ActiveTexture(GL_TEXTURE0 + GLenum(unit));
        gl::BindTexture(GL_TEXTURE_2D, id);
    };
    if (pbr) {
        gl::Uniform2f(at("uMaterial"), m.rough, m.metal);
        gl::Uniform1f(at("uPbrCavity"), m.cavity);
        gl::Uniform1f(at("uEnvLevels"), m.environmentLevels);
        gl::Uniform1f(at("uExposure"), m.exposure);
        gl::Uniform1i(at("uToneMap"), m.toneMap);
        gl::Uniform3fv(list("uSH"), 9, glm::value_ptr(m.sh[0]));
        gl::UniformMatrix3fv(at("uViewToEnv"), 1, GL_FALSE, glm::value_ptr(m.viewToEnvironment));
        bind(units.environment, m.environment);
        bind(units.brdf, m.brdf);
    }
    if (lit) bind(units.litsphere, m.litsphere);
    gl::ActiveTexture(GL_TEXTURE0);
    return true;
}

} // namespace sf
