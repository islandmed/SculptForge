// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// "My generator command" (ai/Generator3D.h): a command that exits non-zero but wrote a mesh that loads is imported with a
// note; one that wrote nothing usable is an error that says how it ended and the last line it wrote to stderr. Fake
// generator scripts (sh, or .cmd on Windows) stand in for the user's model.
#include "TestHarness.h"

#include "ai/Generator3D.h"
#include "core/Primitives.h"
#include "io/GltfIO.h"

#include <fstream>

using namespace sf;
using namespace sf::ai;

namespace {

namespace fs = std::filesystem;

struct Rig {
    fs::path dir;
    std::string good; // a valid .glb the fake scripts copy to {output}
    Rig() {
        // (a space and "(x86)" in the folder, as in "Program Files (x86)": the script path and {output} both carry them)
        dir = fs::temp_directory_path() / ("sf gen (x86) " + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(dir);
        good = (dir / "good.glb").string();
        std::string err;
        saveGlb(good, makeIcosphere(1, 1.0f), "good", err);
    }
    ~Rig() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    // The command template for a script body ($2 / %~2 is {output}).
    std::string command(const std::string& name, const std::string& body) const {
#if defined(_WIN32)
        const fs::path p = dir / (name + ".cmd");
        std::ofstream(p) << "@echo off\r\n" << body << "\r\n";
        return "call \"" + p.string() + "\" {input} {output}";
#else
        const fs::path p = dir / (name + ".sh");
        std::ofstream(p) << body << "\n";
        return "sh '" + p.string() + "' {input} {output}";
#endif
    }
    std::string out(const std::string& name) const { return (dir / (name + ".glb")).string(); }
};

#if defined(_WIN32)
std::string copyGood(const Rig& r) { return "copy /y \"" + r.good + "\" %2 >nul"; }
const char* kExit1 = "exit /b 1";
const char* kNoise = "echo first line 1>&2\r\necho out of memory on the GPU 1>&2";
#else
std::string copyGood(const Rig& r) { return "cp '" + r.good + "' \"$2\""; }
const char* kExit1 = "exit 1";
const char* kNoise = "echo first line >&2; echo 'out of memory on the GPU' >&2";
#endif

} // namespace

TEST(generator_exit_text_decodes_the_wait_status) {
#if defined(_WIN32)
    CHECK(generatorExitText(3) == "exited with code 3");
#else
    CHECK(generatorExitText(0) == "exited with code 0");
    CHECK(generatorExitText(256) == "exited with code 1"); // (the raw value std::system hands back)
    CHECK(generatorExitText(9).find("stopped by signal 9") != std::string::npos);
    CHECK(generatorExitText(137 << 8).find("signal 9") != std::string::npos);
#endif
}

#ifndef SF_IOS // (these run a shell script: the iPad runs no other programs)
TEST(generator_exit_zero_with_a_mesh_is_a_plain_success) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("ok", copyGood(rig)), "in.png", rig.out("ok"));
    CHECK(r.ok && r.note.empty() && r.error.empty());
}

TEST(generator_nonzero_exit_with_a_mesh_that_loads_is_imported_with_a_note) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("late", copyGood(rig) + "\n" + kExit1), "in.png", rig.out("late"));
    CHECK(r.ok && r.outputPath == rig.out("late"));
    CHECK(r.note == "Your generator exited with code 1 but wrote a mesh; it was imported.");
}

TEST(generator_nonzero_exit_without_a_mesh_is_an_error_with_the_stderr_line) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("fail", std::string(kNoise) + "\n" + kExit1), "in.png", rig.out("fail"));
    CHECK(!r.ok);
    CHECK(r.error.find("exited with code 1") != std::string::npos);
    CHECK(r.error.find("out of memory on the GPU") != std::string::npos);
    CHECK(r.error.find("first line") == std::string::npos); // (the last line says why; a traceback's first does not)
}

TEST(generator_nonzero_exit_with_a_file_that_does_not_load_keeps_the_error) {
    Rig rig;
#if defined(_WIN32)
    const std::string junk = "echo not a mesh> %2\r\nexit /b 2";
#else
    const std::string junk = "echo 'not a mesh' > \"$2\"; exit 2";
#endif
    const GeneratorResult r = runGenerator(rig.command("junk", junk), "in.png", rig.out("junk"));
    CHECK(!r.ok && r.error.find("exited with code 2") != std::string::npos);
}

#if !defined(_WIN32)
TEST(generator_killed_by_a_signal_says_so) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("killed", "kill -9 $$"), "in.png", rig.out("killed"));
    CHECK(!r.ok && r.error.find("signal 9") != std::string::npos);
}

TEST(generator_killed_after_writing_a_mesh_still_imports_it) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("killedlate", copyGood(rig) + "\nkill -9 $$"), "in.png", rig.out("killedlate"));
    CHECK(r.ok && r.note.find("signal 9") != std::string::npos && r.note.find("but wrote a mesh") != std::string::npos);
}
#endif

TEST(generator_zero_exit_without_output_still_errors) {
    Rig rig;
    const GeneratorResult r = runGenerator(rig.command("none", kNoise), "in.png", rig.out("none"));
    CHECK(!r.ok && r.error.find("did not write") != std::string::npos);
}
#endif // SF_IOS
