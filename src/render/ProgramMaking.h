// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A shader program handed to the driver and taken later. handProgram asks nothing back, so a driver that works on several at once (or behind our back)
// does; takeProgram waits for it. With GL_KHR_parallel_shader_compile programDone says whether that wait is over; without it, it always says yes.
#pragma once

#include "render/GL.h"

#include <string>

namespace sf {

struct ProgramMaking {
    GLuint program = 0, shaders[3] = {}; // vertex, fragment, geometry
    std::string error;                   // it couldn't even be handed over
};
// `prefix` goes before the fragment source; `gs`: an optional geometry shader.
ProgramMaking handProgram(const char* vs, const char* fs, const char* prefix = nullptr, const char* gs = nullptr);
bool programDone(const ProgramMaking& m);
GLuint takeProgram(ProgramMaking& m, std::string& error); // 0: it doesn't build, and `error` says why. `m` is empty after
void dropProgram(ProgramMaking& m);

} // namespace sf
