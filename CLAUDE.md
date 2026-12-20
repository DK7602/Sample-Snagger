# Sample Snagger: notes for Claude

- JUCE 8 + CMake, one codebase for the standalone app and the plug-in: `Source/core` (no UI), `Source/ui`,
  `Source/Actions.*` (background jobs). A headless test runner (`SnaggerTests`, `Tests/TestMain.cpp`) also renders the
  screenshots in `docs/screenshots` (look at them after a UI change). GitHub Actions builds Windows / macOS / Linux with
  installers; `[release]` in a commit message on main publishes a release named after the version in CMakeLists.txt.
- Build and test (Linux needs the packages listed in `.github/workflows/build.yml`):
  `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --target SnaggerTests && xvfb-run -a ./build/SnaggerTests_artefacts/Release/SnaggerTests`
- The README is the manual: update it (and the release notes in build.yml) with every change the owner will see.
- The owner is a musician, not a programmer: explain things in plain language, no jargon.
- Never commit anything read from the owner's computer.
- **The Grabber Audio Cloud** (working away from home, five apps, one sync code): the plan is `docs/CLOUD-PLAN.md` in
  https://github.com/DK7602/Song-Savant; the server and the shared `grabber_cloud` module live in
  https://github.com/DK7602/Grabber-Audio-Cloud (`ThirdParty/grabber_cloud` is a copy: change it there first).
  Sample Snagger's part is tracked in `docs/CLOUD-PROGRESS.md`: carry on from the first unticked item, committing and
  pushing after each piece. The sync code works like a password: never log it or put it in a file name.
