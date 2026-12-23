# Contributing to SculptForge

Thanks for your interest! SculptForge is GPL-3.0-or-later; by contributing you
agree your work is licensed under the same terms.

## Start here

Small, self-contained tasks are labelled
[good first issue](https://github.com/islandmed/SculptForge/issues?q=is%3Aopen+label%3A%22good+first+issue%22).
Each says what you see now, what it should do, where to look and how to test it. Your first pull request in five steps:

1. **Pick** an issue and comment that you're working on it, so two people don't do the same one.
2. **Fork** the repository, clone your fork and make a branch.
3. **Build and run it** ([docs/building.md](docs/building.md)), make your change, and try it in the app.
4. **Test** it: run the tests near your change ([docs/building.md](docs/building.md) shows how), plus a test of
   your own where it makes sense. CI runs the rest.
5. **Commit with `git commit -s`**, push and open the pull request. Say what you changed and how you tried it,
   attach a screenshot for anything visible, and agree to the CLA (below) in a comment.

Stuck? Ask on the issue or on [Discord](https://discord.gg/gWrYkEmQhH).

**AI tools are welcome.** Use whatever helps you, as long as you have built and tried the change yourself, understand
it, can answer questions about it, and have the right to submit it. The [CLA](docs/CLA.md) and the DCO sign-off
below apply just the same.

## Contributor Licence Agreement

Before an outside pull request can be merged, its author agrees to the
[SculptForge Contributor Licence Agreement](docs/CLA.md) once, by commenting this on the pull request:

> I have read the SculptForge Contributor Licence Agreement v1.0 and I agree to it.

You keep the copyright in your work. Contributors who have agreed are listed in
[CONTRIBUTORS-CLA.md](CONTRIBUTORS-CLA.md). The DCO sign-off below is still required on every commit.

## Ground rules

- **Clean-room only.** Do not contribute code, shaders, brushes, alphas, icons or
  other assets copied or decompiled from any proprietary product. Re-implementing well-known published techniques is fine.
- Keep `src/core` free of UI and GPU dependencies so it stays testable and
  scriptable.
- New editor operations should be registered as commands in
  `src/core/Commands.cpp` so they are available to the UI, scripting and the
  AI assistant alike.
- Add or update tests in `tests/` for core behaviour changes.

## Developer Certificate of Origin

SculptForge uses the [Developer Certificate of Origin 1.1](https://developercertificate.org) (DCO), in addition to the
[Contributor Licence Agreement](docs/CLA.md) above. You keep the copyright to your work.

Sign off every commit with `git commit -s`, which adds a line like this to the commit message:

```
Signed-off-by: Your Name <you@example.com>
```

By signing off you certify, as the DCO says, that the contribution is your own original work, or that you have
the right to submit it under the project's license (for example, code under a compatible open-source license,
with its notice kept). You also certify that it is not copied or derived from proprietary software, its SDKs,
decompiled or disassembled code, its documentation or its assets.
Describing how a feature behaves from the outside, and implementing published techniques, is fine.

Forgot the sign-off? `git commit --amend -s` fixes the last commit, and `git rebase --signoff main` the whole
branch.

## Workflow

1. Build and run tests (see README).
2. Keep changes focused; one feature or fix per pull request.
3. Each source file starts with the SPDX license header.
4. CI must pass on Linux, macOS and Windows.
5. If users will notice the change, add a short note as `changes/<your-branch>.md` (see changes/README.md); the
   CHANGELOG is written from these at release time, so don't edit CHANGELOG.md or version numbers.

## How pull requests are reviewed

- A maintainer approves the CI run for each push from a contributor outside the team (forks run with a read-only
  token and no secrets), reads the whole diff, and merges with credit to you in the release notes.
- Changes to the areas below also get a security review from a code owner (`.github/CODEOWNERS`): CI and release
  scripts, the build and its dependencies (`CMakeLists.txt`, `cmake/`, `third_party/`, `packaging/`), readers of
  files people open or download (`src/io/`, projects, packs, images), and anything that talks to the network or
  other programs (AI and MCP, app links, plugins, scripting, self-update), and store billing and member sign-in.
  Expect more questions there, and keep those changes small; a new dependency needs a good reason, a pinned version and its license notice.
- Every commit needs its sign-off (the DCO check above runs on each pull request).

## Code style

C++20, 4-space indentation, `camelCase` functions, `PascalCase` types,
trailing underscore for private members. A `.clang-format` is provided.

## Building, testing and packaging

See [docs/building.md](docs/building.md). On Linux, `packaging/linux/install-build-deps.sh` installs the
build dependencies. `ctest` runs the unit tests; `cpack` in the build folder makes the platform's packages.
`ctest -j 4` runs them four at a time: the `sculptforge_tests` suite is registered as eight shards
(`sculptforge_tests_0of8` ...), each with its own temporary folder. Run the binary itself for a quick check:
`./build/sculptforge_tests qremesh` runs the tests whose names contain "qremesh", `--shard 1/4` one shard, and
each test prints how long it took.
Releases are built by `.github/workflows/release.yml` when a `v*` tag is pushed; [docs/releasing.md](docs/releasing.md) has the process.

### UI tests

UI changes need a UI test. `tests/ui/*.sfui` scripts drive the real app the way a person does: they click
buttons by their labels, type into fields, draw brush strokes, press shortcuts, and then check the result
(on-screen text, the status bar, mesh values). They also save screenshots, so you can look at what the
test saw.

```sh
./build/sculptforge --ui-test tests/ui/sculpt_basics.sfui --ui-out /tmp/shots   # one script
ctest --test-dir build -L ui                                                  # all of them
```

The step reference is at the top of `src/app/UiTest.cpp`. Tests run headless on simulated time, so most
take under a second. They use a throwaway settings folder and never touch your own. A failing step stops
the script and saves `FAIL-line-N.png`, and clicking a missing item lists similarly named items. Clicks
scroll panels as needed, and clicking an item a person couldn't reach (off screen) fails.

Under ctest (Linux, macOS) the scripts run warm: the `ui_warm` fixture starts a few `sculptforge --ui-serve`
servers that make their window and OpenGL context once and then run one script after another, each in a fresh
app with fresh settings (`tools/test/warm_ui.py`; `src/app/UiServe.h` lists what is reset between scripts). Output
and exit codes are those of a cold run; a server that crashes reruns its script cold. `SF_UI_COLD=1 ctest ...` runs
every script in its own process, as does a `# cold` line in a script that changes something the reset can't put
back. `tools/test/warm_ui.py suite --build build --repeat 3 --shuffle` runs the suite outside ctest and
`warm_ui.py compare` lists verdicts and screenshots that differ between two such runs. CI runs the UI
tests on Linux under Xvfb and on Windows with Mesa's software OpenGL, and uploads the screenshots as an
artifact. CI compiles through ccache (see the comment at the top of `.github/workflows/ci.yml`). Releases: see
[docs/releasing.md](docs/releasing.md).

### Windows, from Linux

`tools/wintest.sh` cross-compiles SculptForge for Windows with llvm-mingw (downloaded once into
`~/.cache/sculptforge`) and runs every test, UI tests included, under Wine. It catches Windows API, path and
file-sharing problems before a push; extra arguments go to `ctest` (`tools/wintest.sh -R ui_mask_lasso`). On an
ARM machine it builds for Windows on ARM, which Wine runs natively.

## Demo videos

The website's videos are real recordings made by the app itself:

```sh
./build/sculptforge --demo sculpt --record website/media/sculpt.mp4 --size 1920x1080 --demo-output creature.glb
./build/sculptforge --demo game-ready --record website/media/game-ready.mp4 --size 1920x1080 --demo-asset creature.glb
```

Demos live in `src/app/Demo.cpp`; they drive the real UI (buttons are found by their labels).

## Community

Questions, tips and work in progress: join the [SculptForge Discord](https://discord.gg/gWrYkEmQhH). Bugs and feature requests still go
to [GitHub issues](https://github.com/islandmed/SculptForge/issues), so they can be tracked and fixed.

Everyone taking part is expected to follow the [Code of Conduct](CODE_OF_CONDUCT.md). Report security issues
privately, as described in [SECURITY.md](SECURITY.md).
