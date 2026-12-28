// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/ProgramMaking.h"

#include <cstring>

namespace sf {

namespace {

bool canAsk() { // (one driver a process)
    static const bool can = [] {
        if (!gl::GetStringi) return false;
        GLint n = 0;
        gl::GetIntegerv(0x821D /* GL_NUM_EXTENSIONS */, &n);
        for (GLint i = 0; i < n; ++i) {
            const char* e = reinterpret_cast<const char*>(gl::GetStringi(0x1F03 /* GL_EXTENSIONS */, GLuint(i)));
            if (e && (!std::strcmp(e, "GL_KHR_parallel_shader_compile") || !std::strcmp(e, "GL_ARB_parallel_shader_compile"))) return true;
        }
        return false;
    }();
    return can;
}

} // namespace

ProgramMaking handProgram(const char* vs, const char* fs, const char* prefix, const char* gs) {
    ProgramMaking m;
    const char* texts[3] = {vs, fs, gs};
    const GLenum types[3] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER, GL_GEOMETRY_SHADER};
    for (int k = 0; k < 3; ++k) {
        if (!texts[k]) continue;
        const GLuint s = m.shaders[k] = gl::CreateShader(types[k]);
        if (!s) { // (0 with no GL error to read: this thread has no current context, or the driver is out of objects)
            dropProgram(m);
            m.error = "Shader compile error: no current OpenGL context (the graphics driver gave no shader object)";
            return m;
        }
        const char* both[2] = {prefix, texts[k]};
        if (k == 1 && prefix) gl::ShaderSource(s, 2, both, nullptr);
        else gl::ShaderSource(s, 1, &texts[k], nullptr);
        gl::CompileShader(s);
    }
    m.program = gl::CreateProgram();
    for (const GLuint s : m.shaders)
        if (s) gl::AttachShader(m.program, s);
    gl::LinkProgram(m.program);
    return m;
}

bool programDone(const ProgramMaking& m) {
    if (!m.program || !canAsk()) return true;
    GLint done = 1;
    gl::GetProgramiv(m.program, 0x91B1 /* GL_COMPLETION_STATUS_KHR */, &done);
    return done != 0;
}

GLuint takeProgram(ProgramMaking& m, std::string& error) {
    if (!m.program) {
        error = m.error;
        return 0;
    }
    GLint ok = 0;
    gl::GetProgramiv(m.program, GL_LINK_STATUS, &ok);
    if (ok) {
        const GLuint p = m.program;
        m.program = 0;
        dropProgram(m);
        return p;
    }
    char log[2048] = {};
    for (const GLuint s : m.shaders) { // (a shader that doesn't compile doesn't link either: its own words say more)
        GLint compiled = 1;
        if (s) gl::GetShaderiv(s, GL_COMPILE_STATUS, &compiled);
        if (compiled) continue;
        gl::GetShaderInfoLog(s, sizeof log - 1, nullptr, log);
        error = std::string("Shader compile error: ") + (*log ? log : "(empty driver log)");
        dropProgram(m);
        return 0;
    }
    gl::GetProgramInfoLog(m.program, sizeof log - 1, nullptr, log);
    error = std::string("Shader link error: ") + (*log ? log : "(empty driver log)");
    dropProgram(m);
    return 0;
}

void dropProgram(ProgramMaking& m) {
    for (GLuint& s : m.shaders)
        if (s) gl::DeleteShader(s), s = 0;
    if (m.program) gl::DeleteProgram(m.program), m.program = 0;
}

} // namespace sf
