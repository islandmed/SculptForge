# Building from source

Back to the [README](../README.md).

Requirements: Git, CMake 3.24+, a C++20 compiler (GCC 11+, Clang 14+, Xcode 15+ or Visual Studio 2022) and
Python 3 for the tools and some tests. The first configure downloads Dear ImGui, GLM, (if it isn't installed
already) SDL3 and a few other libraries, so it needs a network connection and takes a while. AI features use
libcurl on Linux and macOS, and the built-in WinHTTP on Windows.

```sh
git clone https://github.com/islandmed/SculptForge.git   # or your fork
cd SculptForge

# Linux only: install compilers and X11/Wayland/GL/curl headers (Debian/Ubuntu or Fedora/RHEL; on other
# distributions install the same packages yourself, the script lists them)
sudo ./packaging/linux/install-build-deps.sh

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4   # give a number: without one, make starts everything at once
ctest --test-dir build -C Release --output-on-failure -j 4
./build/sculptforge            # Windows: build\Release\sculptforge.exe · macOS: open build/SculptForge.app
```

The full test run takes a long time (about an hour on a small machine): it includes UI tests that drive the real
app off screen. While you work, run only what you touched:

```sh
ctest --test-dir build -C Release -R save --output-on-failure        # tests with "save" in the name
ctest --test-dir build -C Release -LE "nightly|bench" -j 4           # everything but the nightly and benchmark tests
```

A few UI tests depend on the graphics card or on timing. If one fails that your change can't have touched, say so
in the pull request.

`cpack` in the build folder makes the platform's packages (`.deb`/`.rpm`/`.tar.gz`, `.dmg`, or installer and
`.zip`).
