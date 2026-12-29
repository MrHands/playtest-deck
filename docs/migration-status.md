# Qt Migration Status

## Phase 1: Capture Probe

Status: Phase 1 implementation and structural cleanup delivered; Qt 6.8.3 build and offscreen
synthetic checks pass in the Fedora 41 dev container. Desktop qualification remains open for
Windows, Bazzite and Fedora. Stop here. No later phase is in scope; G1 is unresolved.

## Baseline

- Repository version: 0.1.0, HEAD `140b41b` (linting), initial source `bc8fbd6`.
- No version tag exists. The only pre-existing tracked edit is `.gitignore`; preserve it.
- No repository or parent `AGENTS.md` was found.
- `npm test` in the working tree: 5 passed, 0 failed, 0 skipped.
- Clean isolated clone at the same HEAD: `npm test`: 5 passed, including synthetic FFmpeg WAV
  capture.
- Host: Windows 10 build 19045. MSVC 2022 and Qt 6.11.0 are installed. Qt 6.8.x and a Bazzite
  desktop have not been found.

## Delivered Files

- `CMakeLists.txt`, `CMakePresets.json`, `native/CMakeLists.txt`: C++20, Qt 6.8.x gate, dev build
  and offscreen CTest presets. Root CMake discovers only Core/Gui; each native project discovers its
  additional Qt modules. `native/CMakeLists.txt` only orders `add_subdirectory()` calls. Build
  output stays under ignored `solution/`.
- `native/core/` (`deck-core`, Core/Gui only): `framebuffer.*`, `frozenframe.hpp` - deterministic
  changing-source bounds, source-pixel crop and freshness checks, and the immutable frozen-frame
  aggregate.
- `native/testsupport/` (`deck-test-support`, Core/Gui only): `pattern.*` - deterministic changing
  target; builds with tests off while the probe exposes synthetic mode.
- `native/platform/windows/` (`deck-platform-windows`, Windows only): `windowscapture.*`,
  `windowscaptureworker.*` - WGC window/display backend, two-frame pool, dedicated COM/GPU worker,
  one queued delivery, QPC presentation-age rejection and explicit release.
- `native/capture/` (`deck-capture`): `capturestream.*` - one latest-frame buffer, bounded Qt
  Multimedia conversion and generation-gated completions; privately links `deck-test-support` until
  Phase 3 removes synthetic mode.
- `native/probe/` (`playtest-deck-probe`): `main.cpp`, `probe.*`, `patternwindow.*`,
  `probesource.hpp`, `desktopverification.*` - source selection, persistent/per-shot modes, pixel
  bounds, hidden captures, frozen preview, asynchronous atomic PNG/metrics saves and disposable
  desktop verification modes. Executable output stays at `solution/native/`.
- `native/tests/` (`capture-tests`): `capturetest.*` - exact crop/PNG round trip, invalid/unknown
  bounds, stale frames, resize/loss invalidation, timestamp regressions, fractional-DPR source
  pixels and ten changing synthetic frames. The synthetic probe also round-trips its actual PNG/JSON
  writer in a temporary directory without enumerating desktop sources. CTest registers
  `capture-core` and `probe-synthetic` from the executable targets, with the 20 s timeout.
- `playtest/fixtures/sessions/`, `playtest/tests/sessions.test.mjs`: sanitized saved/multi-image,
  pending, failed and legacy sessions; real legacy PNG generated only in temporary test copies.
  Tests exercise legacy recovery/reporting and verify fixture bytes remain unchanged.
- `.clang-format`, `.clang-tidy`, `AGENTS.md`: requested C++ style, Phase 1 boundaries and naming
  checks for the current native project directories without generated or third-party code.
- `README.md`, `docs/capture-matrix.md`, this file: build/run instructions and observed evidence.
  `package.json` adds only a targeted formatting command; legacy commands are unchanged.

## Observed Verification During Implementation

- Clean clone command:
  `git clone --local --no-hardlinks . <OS-temp>/kilo/playtest-deck-phase1-baseline`. The clone and
  tests never opened real sessions.
- After compatibility fixtures were added, `npm test`: 10 passed, 0 failed, 0 skipped.
- In the MSVC x64 developer environment:
  `cmake --preset dev -DCMAKE_PREFIX_PATH=C:/SDK/Qt/6.11.0/msvc2022_64 -DDECK_ALLOW_NEWER_QT=ON`:
  passed with an explicit unqualified-version warning. `cmake --build --preset dev`: passed.
- With that Qt kit's `bin` on PATH, `ctest --preset dev --output-on-failure`: 2/2 CTest targets
  passed (six Qt Test functions plus initialization/cleanup; ten synthetic probe captures and an
  exact on-disk PNG/JSON round trip). CTest explicitly uses `QT_QPA_PLATFORM=offscreen`.
- Fresh configure without the development override, using `-B tmp/native-version-check` and the
  installed Qt 6.11 prefix: rejected with `Qt 6.8.x required`, as intended.
- Interactive Windows commands, never offscreen: `--verify-wgc`, `--verify-wgc --per-shot`,
  `--verify-wgc-display`, `--verify-wgc-display --per-shot`, `--verify-wgc --covered` and
  `--verify-wgc --fullscreen-target`: each passed ten different frames, target-corner checks and a
  source-pixel crop comparison. Sources were generated Qt targets, not games or user sessions.
- `--smoke-wgc`: the actual probe hid for ten changing captures, then saved/reloaded the final
  cropped PNG and metrics in an auto-cleaned temporary directory. Result: `hiddenProbe=true`,
  `synthetic=false`, `fileWritesVerified=true`. First command 529 ms; subsequent commands 253-271 ms
  including the deliberate 250 ms settle interval; source age 3.2-16.5 ms. Source size 960x540 at
  DPR 1.5.
- `--smoke-wgc --close-target`, `--smoke-wgc --resize-target` and `--smoke-wgc --minimize-target`:
  expected exit 1 and visible rejection, with no final image saved. Reselection is required; no
  alternative source or full-screen image is substituted.
- With `QT_MEDIA_BACKEND=ffmpeg`, `--verify-qt` and `--verify-qt --per-shot`: passed ten window
  frames/corners/crops. `--verify-qt-display` with and without `--per-shot`: failed target-corner
  validation. Do not rely on that display path until investigated. Qt source age remains unknown.
- `npm run lint`: passed (repository Prettier check). clang-format 19.1.5 `--dry-run --Werror` over
  all ten native source/header files: passed. clang-tidy 19.1.5 against all six native translation
  units: no project naming violations; dependency warnings suppressed.
- Qt 6.8 online class documentation returned HTTP 403. The Qt 6.8 source tree and installed local Qt
  documentation were inspected instead; see capture-matrix references.
- Intermediate implementation failures were resolved: generation before the WGC file existed; WinRT
  namespace/header compile errors; initial naming/format violations; and a WGC frame whose predicted
  presentation time was 5.3 ms in the future. The backend now holds at most one such frame until its
  QPC instant, rather than reporting a negative age as fresh evidence.
- The Windows backend subagent ended with a provider account-limit error. Its incomplete source was
  completed and built locally; no provider substitution or system installation was used.
- Initial `npm exec` formatting flags were not forwarded by the local npm wrapper. The added
  `npm run lint:code:file:fix -- <paths>` script performed the targeted formatting instead.

## Observed Verification During Continuation Cleanup

Planning started at clean commit `736ce5e`; cleanup execution started at clean commit `bef9a1a`.
Complete command outputs were saved in the OS temp directory under
`C:/Users/Quinten/AppData/Local/Temp/kilo/qt-migration-exec-*`.

- Check-only baseline: `npm run lint` passed and clang-format 19.1.5 `--dry-run --Werror` over the
  ten native `.cpp`/`.hpp` files passed with empty output.
- Section 1 (commit `32d68f9`) extracted `PatternWindow`, `Probe`, `ProbeSource`,
  `nativeFrameAgeUs()`, `verifyDesktop()`, `WindowsCaptureWorker`, `CaptureTest` and
  `deck::FrozenFrame` into per-header/implementation files while keeping the flat build working.
  With Qt 6.11.0 and the unqualified override, configure, build and CTest passed 2/2. A 1372x1196
  baseline/after probe capture with a generated target open differed in 0 pixels inside
  `(60,60)-(1300,1100)`, preserving controls, labels, geometry, preview and log.
- Section 2 split the native build into explicit projects and target ownership.
  `cmake --preset dev -DDECK_ALLOW_NEWER_QT=ON`, `cmake --build --preset dev` and
  `ctest --preset dev --output-on-failure` passed 2/2 from a fresh build directory. Executable
  locations remained `tmp/native-build/native/playtest-deck-probe.exe` and
  `tmp/native-build/native/capture-tests.exe`.
- A separate fresh `BUILD_TESTING=OFF` configure/build passed with 14 compilation-database
  translation units, no Qt Test references and no `capture-tests` target. Fresh configure against Qt
  6.11.0 without `DECK_ALLOW_NEWER_QT` failed with `Qt 6.8.x required`, as intended. The dev compile
  database has 16 translation units (10 owned native sources and 6 generated AUTOMOC files) with no
  duplicate or obsolete paths; WGC sources are compiled only in the Windows-owned target.
- All native files pass clang-format 19.1.5 `--dry-run --Werror`. clang-tidy 19.1.5 against all 10
  owned translation units reported no project naming violations (dependency warnings suppressed).
  `npm run lint` passed.
- Interactive probe checks after the cleanup (Qt 6.11.0 development kit, generated targets only,
  temporary output): offscreen `--smoke-test` passed; `--smoke-wgc` passed with `hiddenProbe=true`,
  `synthetic=false`, `fileWritesVerified=true`; `--verify-wgc` with and without `--per-shot`,
  `--verify-wgc-display` with and without `--per-shot`, `--covered` and `--fullscreen-target` passed
  ten frames, corners and crops; `--verify-qt` with and without `--per-shot` passed window checks;
  `--verify-qt-display` with and without `--per-shot` failed target-corner validation as before and
  remains non-qualified; `--smoke-wgc --close-target`, `--resize-target` and `--minimize-target`
  exited 1 with explicit loss/size errors and no final image.
- Windows probe builds now run `Qt6::windeployqt` as a post-build step (`--debug` for Debug
  configurations, `--release` otherwise, with the `qoffscreen` platform plugin). This was verified
  in the Ninja dev tree and the local Visual Studio `solution/` tree: Debug and Release deployment
  completed beside the executable and `--smoke-test` passed with Qt removed from `PATH`.
- These are unqualified Qt 6.11 development observations, not Qt 6.8 qualification. G1 remains open;
  continuation plan section 1 and later product phases remain blocked or unimplemented.

## Observed Verification In The Qt 6.8 Dev Container

The Fedora 41 image in `.devcontainer/` provides Qt 6.8.3 for the Bazzite host, which has Qt 6.11.2
runtime only and no Qt Multimedia development package.

- Image contents: `qt6-qtbase-devel` 6.8.3-2.fc41, `qt6-qtmultimedia-devel` 6.8.3-1.fc41,
  `qt6-qtwayland` 6.8.3-1.fc41, GCC 14.3.1, CMake 3.30.8, Ninja, clang-format and clang-tidy 19.1.7,
  Node.js 22.21.1, npm, `ffmpeg-free` 7.1.2, `pipewire-libs`, Mesa drivers and DejaVu fonts.
- `podman build -t localhost/playtest-deck-dev:qt68 .devcontainer`: passed.
- In the container
  (`podman run --rm --userns=keep-id --security-opt label=disable -v "$PWD":/workspace -w /workspace localhost/playtest-deck-dev:qt68 ...`):
  `npm install`: up to date; `npm run lint`: passed; `npm test`: 10 passed, 0 failed, 0 skipped.
- `cmake --preset dev`: configured against Qt 6.8.3 without `DECK_ALLOW_NEWER_QT`;
  `cmake --build --preset dev`: built 23 steps; `ctest --preset dev --output-on-failure`: 2/2 passed
  (`capture-core` 0.12 s, `probe-synthetic` 3.51 s).
- `QT_QPA_PLATFORM=offscreen solution/native/playtest-deck-probe --smoke-test`: exit 0;
  `hiddenProbe=true`, `synthetic=true`, `fileWritesVerified=true`; ten frames with
  `commandToFrameMs` 291-303 ms and `sourceAgeUs=-1`.
- clang-format 19.1.7 `--dry-run --Werror` over all native `.cpp`/`.hpp` files: passed. clang-tidy
  19.1.7 with the generated compile database over the 8 Linux translation units: no project naming
  violations (1,412 dependency warnings suppressed); Windows-only sources are not built on Linux.
- A Wayland platform launch check from the container (`QT_QPA_PLATFORM=wayland`, host
  `XDG_RUNTIME_DIR`, Wayland socket and D-Bus mounted; generated `--pattern` window) was killed by a
  3 s timeout with no Qt platform errors. No portal capture, authorization or revocation was
  exercised.

These are Qt 6.8.3 build and synthetic/offscreen results only. They do not qualify desktop capture,
portal consent or revocation, real source loss/geometry, exclusive-fullscreen games, mixed DPI,
physical microphones or Windows WGC. G1 remains unresolved until `docs/capture-matrix.md` records
that evidence.

## Decisions And Boundaries

- Keep the Node/web recorder untouched and usable. Do not open or recover real recordings.
- Do not install system components, change login settings or publish.
- Default builds require Qt 6.8.x; a clearly labelled newer-Qt override permits local API/build
  checks only.
- No physical capture support will be claimed from offscreen tests or source inspection.
- Structural cleanup was committed in scoped commits; product phases remain blocked until G1 has Qt
  6.8.x build/capture evidence recorded here and in `docs/capture-matrix.md`.

## Evidence-Supported Strategy And Outstanding Decisions

- Prefer a persistent native WGC stream on this Windows host: warm changing-window delivery 32-96 ms
  versus 233-329 ms per-shot startup. WGC also exposes a QPC presentation timestamp, which the Qt
  comparison does not. These are development measurements, not cross-platform SLAs.
- Supported experimental Windows mode is a stable selected window or display on this tested desktop.
  Covered and Qt-fullscreen target checks pass; minimized and resized windows are deliberately
  rejected. Real exclusive-fullscreen games, protected content, consent/revocation, unplugged
  displays, mixed DPI and OS sharing-indicator inspection remain manual checks.
- Qt 6.8 Wayland exposes display selection through the portal, not preselected windows or restore
  tokens. Keep that prototype restricted to one explicitly selected display. A direct portal adapter
  would be needed for stricter source identity, window selection and restoration; do not implement
  it or advance phases without the remaining platform evidence.
- Qt 6.8.3 is now available only through the Fedora 41 dev container for synthetic and platform
  launch checks. Bazzite KDE Wayland desktop capture, portal consent/revocation and ten-frame checks
  remain pending; Windows has no Qt 6.8.x kit yet, and Fedora desktop coverage remains pending. None
  of these are qualified by headless runs.

## Next Concrete Task

Run the documented capture-matrix procedure on available desktops using Qt 6.8.x: Bazzite KDE
Wayland from the dev container (portal dialogs, source selection, permission release, ten changing
frames, known rectangle, source loss and DPI checks), and Windows on the handoff machine after
installing a Qt 6.8.x MSVC 2022 kit with Multimedia. Complete the manual consent/revocation,
exclusive-fullscreen game, unplugged-display, mixed-DPI and restart checks, record the results in
`docs/capture-matrix.md`, and resolve G1 before starting Phase 2. Do not use the Qt 6.11 development
override as qualification.
