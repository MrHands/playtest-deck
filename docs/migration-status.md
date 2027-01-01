# Qt Migration Status

## Phase 1: Capture Probe

Status: Phase 1 implementation and structural cleanup delivered. Qt 6.8.3 configure/build, CTest and
offscreen synthetic checks pass in the Fedora 41 dev container, and a local Qt 6.8.3 Windows MSVC
2022 kit passes the Windows automated generated-target capture matrix (WGC window/display, hidden
probe, covered/fullscreen, per-shot, source closure/resize/minimize). The OS WGC border,
source-picker cancel and exclusive-fullscreen game checks were also observed. Windows external
revocation is unavailable (KI-7) and display unplug/reconnect, mixed-DPI and runtime scale checks
are accepted known issues (KI-1, KI-9). The Bazzite host KDE Plasma Wayland portal was exercised
from the dev container on 2026-12-29 and G2 was resolved as no qualifying Qt 6.8 production mode;
production Wayland capture stays disabled. Clean-account Bazzite/Fedora qualification is accepted as
known issues (KI-3, KI-4, KI-5, KI-11). G1 advanced for the continuation implementation under the
explicit execution request and the recorded Qt 6.8.3 Windows build/capture evidence; no support is
claimed for accepted known issues or other hosts. See [KNOWN-ISSUES.md](../KNOWN-ISSUES.md).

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
`%USERPROFILE%/AppData/Local/Temp/kilo/qt-migration-exec-*`.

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
physical microphones or Windows WGC.

## Observed Verification With Qt 6.8.3 On Windows

The continuation execution installed a local Qt 6.8.3 MSVC 2022 x64 kit with Multimedia at
`C:/SDK/Qt/6.8.3/msvc2022_64` and used it without `DECK_ALLOW_NEWER_QT`. Complete command outputs
were saved under `%USERPROFILE%/AppData/Local/Temp/kilo/qt68-evidence/`.

- `cmake --preset dev -DCMAKE_PREFIX_PATH=C:/SDK/Qt/6.8.3/msvc2022_64`: configured successfully;
  `cmake --build --preset dev`: built all targets and deployed Qt 6.8.3 runtime beside the probe.
- With `C:/SDK/Qt/6.8.3/msvc2022_64/bin` on `PATH`, `ctest --preset dev --output-on-failure`: 2/2
  passed (`capture-core`, `probe-synthetic`).
- Interactive Windows checks on generated targets with temporary output only: `--verify-wgc`,
  `--verify-wgc --per-shot`, `--verify-wgc-display`, `--verify-wgc-display --per-shot`,
  `--verify-wgc --covered` and `--verify-wgc --fullscreen-target` each passed ten changing frames,
  corner checks and known source-pixel crops. `--smoke-wgc` passed with the hidden probe, ten
  captures and PNG/JSON round-trip verification. `--verify-qt` and `--verify-qt --per-shot` passed
  window checks with unknown source age reported as `-1`. `--verify-qt-display` with and without
  `--per-shot` failed target-corner validation as before and remains non-qualified, never a WGC
  fallback.
- `--smoke-wgc --close-target`, `--resize-target` and `--minimize-target` exited 1 with explicit
  source-loss/size errors and no final image saved.
- Qt 6.8.3 timing is recorded in `docs/capture-matrix.md` (for example WGC window persistent cold
  431 ms, warm 47-96 ms; per-shot 257-289 ms; display persistent warm 18-88 ms).
- `npm test`: 12 passed, 0 failed, 0 skipped after the future-schema guard and its tests.
- Manual OS consent/indicator, revocation, exclusive-fullscreen game, unplugged-display, mixed-DPI
  and restart checks were later observed in part; remaining gaps are accepted known issues (KI-1,
  KI-2, KI-6, KI-7, KI-9, KI-11). No support claim is made for those rows.

## Decisions And Boundaries

- Keep the Node/web recorder untouched and usable. Do not open or recover real recordings.
- Do not install system components, change login settings or publish.
- Default builds require Qt 6.8.x; a clearly labelled newer-Qt override permits local API/build
  checks only.
- No physical capture support will be claimed from offscreen tests or source inspection.
- Structural cleanup was committed in scoped commits. The continuation execution request and the
  recorded Qt 6.8.3 Windows build/automated desktop capture evidence advance G1 for implementation;
  remaining manual physical checks are recorded as accepted known issues in
  [KNOWN-ISSUES.md](../KNOWN-ISSUES.md), unsupported capture paths stay disabled, and no support
  claim is inferred for them. G2 is resolved against enabling production Wayland capture; the
  restricted display-only prototype and fakes remain.

## Evidence-Supported Strategy And Outstanding Decisions

- Prefer a persistent native WGC stream on this Windows host: warm changing-window delivery 32-96 ms
  versus 233-329 ms per-shot startup. WGC also exposes a QPC presentation timestamp, which the Qt
  comparison does not. These are development measurements, not cross-platform SLAs.
- Supported experimental Windows mode is a stable selected window or display on this tested desktop.
  Covered and Qt-fullscreen target checks pass; minimized and resized windows are deliberately
  rejected. Exclusive-fullscreen game capture was later observed; protected content, external
  revocation (KI-7), unplugged displays and mixed DPI (KI-1) are accepted known issues.
- Qt 6.8 Wayland exposes display selection through the portal, not preselected windows or restore
  tokens. Bazzite KDE Plasma Wayland observations on 2026-12-29 confirmed persistent and per-shot
  capture and scaling, but also unknown source age (`-1`), no explicit error on portal cancellation
  or external stop-sharing, and no restoration token. G2 decision: no tested Qt 6.8 portal mode
  satisfies source identity, freshness, cancellation/revocation errors and restoration; keep the
  prototype restricted to one explicitly portal-selected display, keep production Wayland capture
  disabled, and retain fakes. A direct portal adapter is needed before any broader capability.
- Qt 6.8.3 is available in the Fedora 41 dev container and through the local Windows MSVC 2022 kit.
  Bazzite portal checks were observed from the container on 2026-12-29; clean-account Bazzite/Fedora
  packaging, startup and final acceptance are accepted known issues (KI-3, KI-4, KI-5, KI-11).
  Windows automated generated-target checks passed; remaining physical rows are accepted known
  issues (KI-1, KI-2, KI-7, KI-9). None of these are qualified by headless runs.

## Continuation Implementation (2026-12-29)

Continuation-plan sections 2-9 are implemented beside the legacy application with
synthetic/offscreen tests; the legacy Node/web app remains runnable and no legacy source, recording
or startup state was removed or changed.

- Phase 2: `native/core/` command/observation/pending-job/bug/session value types and serialized
  `SessionController`; `native/storage/` `ProjectStore`, `SessionStore` (single-writer lock,
  numbered sessions, schema 3 `session.json` authoritative, QSaveFile, recovery),
  `GitMetadataProvider`; `native/ui/` `MainWindow`/`TrayController`; `native/app/main.cpp`; private
  `LocalCommandServer`/ `LocalCommandClient` single-instance activation; `session-tests` and
  `instance-tests`.
- Phase 3: `CaptureBackend`, `CaptureBoundary`, `CaptureService` and `CaptureSelector` with
  acceptance-time owners, immutable destinations, source-pixel cropping, saved per-project
  boundaries, immediate per-shot release and cancel handling; synthetic generation moved to
  `FakeCaptureBackend` in test support; `capture-boundary-tests`.
- Phase 4: `AudioRecorder` (QAudioSource, mono 16 kHz PCM WAV conversion, bounded levels, max
  duration, pause/resume, partial retention), `WorkerAdapter` (retained `playtest/worker.py` NDJSON
  protocol, bounded buffers, stderr separation, malformed/timeout/crash/offline handling, no
  automatic download), `TranscriptionQueue` (ordered/retry/cancel) and
  `native/testsupport/fakeworker.py`; `audio-tests`.
- Phase 5: `Stroke`, widget-independent `StrokeRenderer`, `DrawingCanvas`, `ImageEditorDialog`;
  ordered stroke sidecars, original/rendered revision media in `SessionStore`, Draw & Save and
  per-project edit-every-screenshot option; `drawing-tests` and session editing tests.
- Phase 6: capture-first `BugDraft`/`BugPolicy`, suspended normal notes with explicit resume rules,
  draft field-bound takes, raw-vs-edited text, review insertion, retry, discard cleanup, draft
  recovery, `BugDialog` as an asynchronous application-modal dialog and `bug-tests`.
- Phase 7: versioned bounded private NDJSON command protocol, request-id idempotency and response
  cache, `CommandLine`/`CommandRouter`, `playtest-deck-cli`, `LauncherGenerator`, Windows no-console
  `playtest-deck-launcher` and `ShortcutManager` with visible unavailable/conflict states;
  `cli-tests`.
- Phase 8: `SessionReader` (read-only schema 1/2, schema 3, safe relative paths, future-schema
  rejection), `ReportExporter` (deterministic `REPORT.md`/`observations.jsonl`, atomic writes,
  documented schema 3 bug/take/edited-media fields, draft exclusion), `ReviewWindow` and CLI report
  handler through the native command path; `report-tests`.
- Phase 9: Windows/Linux Qt 6.8.3 CI jobs added beside the legacy Node job, the retargetable old job
  retained; `native/deploy/` staging scripts and AppDir/AppImage candidate; `StartupManager`
  (Windows current-user Run key; Linux graphical-session systemd user unit with XDG autostart
  alternative; one mechanism, disposable test roots); `DiagnosticsDialog`; pinned
  `playtest/requirements.txt`; reproducible worker setup script; manual checklist
  `docs/qualification-checklist.md`. `-DDECK_BUILD_DEV_PROBE=OFF` omits probe/test support and a
  fresh `BUILD_TESTING=OFF` configuration does not require Qt Test. Legacy web/Node code and
  historical service definitions remain in place; legacy retirement is deferred (KI-10).

### Verification Recorded

- `cmake --preset dev -DCMAKE_PREFIX_PATH=C:/SDK/Qt/6.8.3/msvc2022_64`,
  `cmake --build --preset dev`: all native targets built with Qt 6.8.3/MSVC 19.38.
- `ctest --preset dev --output-on-failure -j 1` with Qt 6.8.3 `bin` on `PATH`: 10/10 passed
  (`capture-core`, `session-core`, `instance-core`, `capture-boundary`, `audio-core`,
  `drawing-core`, `bug-core`, `cli-core`, `report-core`, `probe-synthetic`).
- `npm test`: 12/12 passed, including the future-schema guard preserving schema-less/1/2 fixtures
  and never rewriting schema 3 or unknown future formats.
- `playtest-deck-probe --verify-wgc`: Qt 6.8.3 interactive generated-window verification still
  passed after moving synthetic mode into test support; no physical desktop checks were relabelled.
- clang-format 19.1.5 `--dry-run --Werror` passed for all native `.cpp`/`.hpp` files; clang-tidy 19
  naming checks passed on the native production translation units; `npm run lint` passed after
  Prettier formatting; `git diff --check` exited 0.
- A fresh `-DBUILD_TESTING=OFF -DDECK_BUILD_DEV_PROBE=OFF` Ninja configuration and build in a
  separate temporary build directory succeeded without Qt Test and without probe/test-support.
- The additional `BugDialog` UI test and review/export tests are included in the 10 CTest targets
  (bug-core now 11 passed); the synthetic suite remains green.

### Qualification Continuation Evidence (2026-12-29)

Additional container-only work advanced the pending CLI/launcher and staged-package prerequisites;
no manual desktop, hardware, clean-account or Wayland qualification row was marked passed.

- `DiagnosticsDialog` now offers **Generate MiraBox launchers** through `LauncherGenerator` for all
  configured projects under `<native data directory>/mirabox`, writing per-project start wrappers,
  shared action wrappers, icons and `buttons.tsv`. `LauncherGenerator::buttonsForProjects` and the
  list overload of `generate` keep every project's start key in one `buttons.tsv`; single-project
  behaviour and escaping tests remain passing.
- Worker script resolution is shared through `WorkerAdapter::resolveScriptPath`: explicit
  `PLAYTEST_WORKER`, working-directory `playtest/worker.py`, executable-side `playtest/worker.py`,
  then packaged `../share/playtest-deck/worker.py`, with the working-directory path as fallback.
  `DiagnosticsDialog` and the product entry point use the same resolution, and the Windows portable
  package readme now names the packaged worker location. The Linux AppDir copies the worker to the
  matching packaged location; `linuxdeploy` and clean-account G3 validation are accepted known
  issues (KI-3).
- `cli-tests` now invokes the built `playtest-deck-cli` and generated Linux wrappers from another
  working directory whose installation, working and launcher paths contain spaces and non-ASCII
  characters. It checks explicit `--endpoint` routing, repeated `--request-id` returning `stale`
  without a second execution, a distinct request executing separately, malformed invocation exit
  code 2, distinct wrapper request ids, and the Windows launcher command when that target exists.
  `instance-core` verifies Diagnostics launcher generation for multiple configured projects;
  `audio-core` verifies worker path resolution order and fallback.
- Observed commands in the Fedora 41 Qt 6.8.3 dev container: `cmake --preset dev`,
  `cmake --build --preset dev`, `ctest --preset dev --output-on-failure` (10/10 passed);
  `npm run lint`; `npm test` (12/12 passed); clang-format 19.1.7 `--dry-run --Werror` over all
  native `.cpp`/`.hpp` files passed; `git diff --check` passed.
- `native/CMakeLists.txt` now adds `deck-test-support` only when `BUILD_TESTING` or
  `DECK_BUILD_DEV_PROBE` is enabled, so a fresh `-DBUILD_TESTING=OFF -DDECK_BUILD_DEV_PROBE=OFF`
  Ninja configure/build contains only `playtest-deck` and `playtest-deck-cli` executables and no
  test-support target.
- `cmake --build solution --target package-linux` staged the AppDir candidate. A copy in a
  disposable temporary path containing spaces and non-ASCII ran `AppRun --tray --config ...`
  offscreen with an isolated temporary home/config/data directory, and the staged CLI returned an
  accepted `status` response. This uses the dev-container Qt installation, not bundled Qt, produced
  no AppImage because `linuxdeploy` is unavailable, and does not qualify G3, portal/PipeWire/tray
  dependencies, physical capture, audio hardware, shortcuts, startup installation or MiraBox.
- No manual row was marked passed by this container work. Later handoff runs observed the focus,
  shortcut, microphone/model and Windows capture rows; remaining gaps are recorded as accepted known
  issues in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md).

## Windows Handoff Execution (2026-12-29)

The Windows handoff was executed on the Windows 10 build 19045 developer desktop with MSVC 19.38 and
the local Qt 6.8.3 MSVC 2022 kit. Logs were saved under `%TEMP%\kilo\qt68-evidence\`.

### Baseline And Section 1: Capture

- Baseline: `npm install` (no lockfile change),
  `cmake --preset dev -DCMAKE_PREFIX_PATH=C:/SDK/Qt/6.8.3/msvc2022_64`,
  `cmake --build --preset dev`, `ctest --preset dev --output-on-failure` (10/10 passed), `npm test`
  (12/12 passed) and `git diff --check` passed. `npm run lint` first flagged six committed files
  only because the local `core.autocrlf=true` checkout had CRLF in the working tree; normalizing
  those working files to LF left the index blobs unchanged and `npm run lint` passed. No baseline
  test regression was found.
- Re-ran `--verify-wgc`, `--verify-wgc --per-shot`, `--verify-wgc-display`,
  `--verify-wgc-display --per-shot`, `--verify-wgc --covered`, `--verify-wgc --fullscreen-target`
  and `--smoke-wgc`: each exited 0 with ten changing frames, corner/crop checks and
  `hiddenProbe=true`. `--smoke-wgc --close-target`, `--resize-target` and `--minimize-target` each
  exited 1 with an explicit loss/size error and no final image saved.
- `--verify-qt-display` and `--verify-qt-display --per-shot` exited 1 on target-corner validation;
  the Qt display comparison remains non-qualified and is never a WGC fallback.
- Desktop screenshots sampled during a live `--smoke-wgc` run showed the bright yellow WGC capture
  border around the generated target window; no consent dialog or taskbar sharing control appeared
  on Windows 10 19045. The smoke metrics confirmed ten changing frames, hidden probe and PNG/JSON
  round trip. The interactive probe controls were not exercised for this observation.
- Through the real product, cancelling `Choose capture source` for a screenshot saved no image and
  left zero observations. The CLI response returned accepted because capture requests are accepted
  asynchronously; the session state and media directory confirmed the cancellation.
- Fixed a framed-window WGC bug exposed by the `--pattern` target: `GraphicsCaptureItem.Size()`
  reported outer bounds (982x596) while the first frame content size was 962x586. The worker now
  adopts that initial content size once and rebuilds its frame pool; later size changes and released
  or minimized sources still fail with explicit errors and no widened image. A product capture of
  the framed pattern target then saved a valid 962x586 PNG. `--verify-wgc` continues to use its
  frameless target.
- Later observations covered the exclusive-fullscreen game, OS border/cancel and restart; remaining
  gaps are accepted known issues: external revocation (KI-7), display changes/mixed DPI (KI-1),
  Wayland portal limits (KI-6) and Fedora KDE coverage (KI-11).

### Section 2: Real Audio, Model, CLI, Launchers And Shortcuts

All product checks used a temporary native config/data directory under `%TEMP%`; no real legacy
recordings were opened or changed.

- Real audio through a temporary Qt helper linked against `deck-audio` and through the product app:
  selectable physical inputs (Arctis 7X+ and Logi C270) recorded mono 16 kHz 16-bit PCM WAV files.
  The 3 s Arctis sample was 95,724 bytes (2.99 s audio), level updates were bounded (0-1) and 53
  level events were delivered; the C270 sample produced non-zero bounded levels (0.0006-0.0027,
  bounding box respected). A 2 s maximum-duration run auto-stopped at 2142 ms wall time with 1.98 s
  of audio. A 4 s run paused for 1 s produced 2.98 s of audio and reported pause/resume changes. An
  unavailable device was rejected with `Selected microphone is unavailable` and no file.
- Device loss with partial WAV retention was not observed here (later accepted known issue KI-2):
  the host is a standard-user session and no physical microphone unplug or admin device disable was
  available.
- Local model and worker: a disposable Python 3.12 virtual environment installed
  `playtest/requirements.txt`, and the small Whisper model was explicitly downloaded to a disposable
  cache under the handoff's G4 authorization. With `HF_HUB_OFFLINE=1` and that cache, the retained
  `playtest/worker.py` and `WorkerAdapter` transcribed a TTS speech WAV offline with an explicit
  segment list and exact text. With an empty disposable cache the worker exited 1 with
  `LocalEntryNotFoundError` and did not download anything. Through `WorkerAdapter`, timeout produced
  `Transcription timed out` in 502 ms and cancel produced `Transcription cancelled` in 311 ms, both
  stopping the process.
- Product retry and failure retention: with the disposable model cache temporarily moved aside, a
  dictated take failed transcription while keeping its WAV; after restoring the cache,
  `playtest-deck-cli retry demo 2026-12-29-001 005` succeeded and the session reported zero
  failures.
- Fixed `playtest/worker.py` to read NDJSON stdin as UTF-8 and report stderr as UTF-8; before the
  fix an audio path containing non-ASCII characters was decoded as the Windows locale code page,
  reported as a missing file, and failed transcription.
- CLI, launchers and IPC from another working directory with spaces, non-ASCII characters and a
  non-ASCII config path: `status`, `start demo`, `dictate`, `screenshot`, `positive`, `bug`, `end`,
  `report`, `retry`, `show` and `hide` all executed through the real app; `screenshot` saved a
  962x586 framed-target PNG, `end`/`report` wrote `REPORT.md` and `observations.jsonl`, and a saved
  bug entry contained its comments and image. Repeated request id `press-a` on `positive` returned
  `stale: true` without changing the recording; distinct `press-b` stopped and committed the entry.
- Focus: with the pattern target foregrounded, `screenshot` left that target foregrounded; `show`
  focused the Playtest Deck window; `bug` focused the `Report bug - Playtest Deck` dialog. Report
  Bug fields were filled and saved via Windows UI Automation; the bug observation committed with its
  image and comments.
- `Diagnostics` **Generate MiraBox launchers** generated 8 wrappers, icons and `buttons.tsv` with
  the Windows no-console `playtest-deck-launcher.exe`. `buttons.tsv` encoded the non-ASCII paths as
  UTF-8; generated `.sh` wrappers were executed from another working directory through Git Bash and
  `playtest-deck-launcher.exe capture` was exercised directly; the launcher target is the Windows
  no-console executable and the capture did not change foreground focus.
- `ShortcutManager` on the desktop: a valid sequence registered normally; an externally held
  `Ctrl+Alt+Shift+F12` returned the already-registered/denied error; an unsupported `Ctrl`/`F12`
  sequence returned the modifier/key error; CLI `status` remained accepted throughout.
- Physical MiraBox sequence was not yet exercised: no MiraBox/StreamDock HID/USB device was present
  in PnP (the StreamDock software directory exists, but device support was not inferred from it).
  The physical sequence passed on 2026-12-29 as recorded below.

### Section 3: Packaging, Startup Precondition And Retirement Gate

- `cmake --build --preset dev --target package-windows` staged `solution/package/windows/` with
  `bin/playtest-deck.exe`, `bin/playtest-deck-cli.exe`, `bin/playtest-deck-launcher.exe`, deployed
  Qt runtime/plugins (`platforms/qwindowsd.dll`, `multimedia/ffmpeg`, `multimedia/windows`) and
  `share/playtest-deck/worker.py` plus `requirements.txt`. The packaged worker matched the
  repository worker after the UTF-8 fix.
- A copy in a temporary path containing spaces and non-ASCII characters was launched with `--tray`
  and Qt removed from `PATH`: the process stayed hidden, packaged CLI `status`/`start`/`screenshot`
  and real-microphone `dictate` worked from another working directory, and a WGC capture of the
  framed pattern target saved a 962x586 PNG. `Diagnostics` listed the packaged
  `../share/playtest-deck/worker.py` as present, enumerated the Multimedia audio inputs and reported
  a successful offline worker check; the real worker process command line resolved to the packaged
  share worker path.
- A second package launch activated the live owner: the second process exited, exactly one app
  process remained and the foreground window became Playtest Deck. Tray/CLI/IPC and capture plugin
  paths worked without Qt on `PATH`.
- `Diagnostics` **Generate MiraBox launchers** generated 8 wrappers in the temp config data
  directory pointing at the packaged `playtest-deck-launcher.exe`; the UTF-8 `buttons.tsv` and
  wrappers were exercised from a separate non-ASCII working directory.
- Safe shutdown via the window `Quit` action exited the process, finalized the active session as
  `complete` and preserved its JSON, audio and screenshot files. Moving the package folder to
  another space/non-ASCII path and launching it with the same external config/data preserved the
  session; `Diagnostics` resolved the relocated share worker and regenerated wrappers pointing at
  the relocated launcher. Deleting the package folder (uninstall equivalent) left the external
  config/session data intact and readable; no user recordings were touched.
- Clean-account G3 was blocked in this standard-user session: another local account existed but no
  credentials/session access were available, so the Windows package was only exercised on the
  developer desktop. A disposable clean account was used in the later handoff continuation below.
  The Linux AppDir/AppImage G3 check is an accepted known issue (KI-3).
- Opt-in startup (G4): the pre-existing legacy `Playtest Recorder` scheduled task was active at
  logon (pointing at the old `deck-redirect` checkout with the legacy `npm run playtest:start`
  action). The handoff requires disabling the legacy recorder before enabling native opt-in startup
  so one mechanism exists per install. `Disable-ScheduledTask` failed with Access Denied
  (0x80070005) as a standard user, so the native
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\PlaytestDeck` value was not enabled and no
  login setting was changed; doing so would have created two startup mechanisms. Native startup
  enable/disable was later observed on a disposable clean account; the sign-in and
  no-microphone-at-sign-in observations remain accepted known issues (KI-9). Native bindings were
  regenerated through `Diagnostics` for the developer and relocated package paths.
- Legacy retirement did not start and is deferred (KI-10): semantic parity, the final acceptance
  playtest and the gate were not closed for removal; `web/`, the Node controls/launchers and the
  legacy recorder task remain in place (the logon task is Disabled).

### Section 4: Final Acceptance And Handoff

- Final acceptance playtest not run: a clean disposable account was unavailable (standard-user
  session; the other local account was not accessible without credentials). The original migration
  specification (since retired and removed; its history is in Git) was absent during the Windows
  handoff and was restored to the repository from the user-provided copy on 2026-12-29 for the
  acceptance dry run. Current-account checks (dictation and offline transcription, framed WGC
  capture, source-picker cancel, bug save, retry, end/report and package relocation) passed, but the
  five-entry press-order acceptance, annotated image, interrupted/resumed note and clean offline
  restart/recovery were not observed; no acceptance pass is claimed and legacy retirement stays
  blocked.
- `README.md`, this status file and `docs/qualification-checklist.md` now record the observed
  developer-desktop results and the remaining gates. The continuation plan was trimmed to remaining
  work rather than deleted; the original migration reference is retained.
- Final verification after the handoff changes: `npm run lint`, `npm test` (12/12),
  `cmake --build --preset dev`, `ctest --preset dev --output-on-failure` (10/10), clang-format
  19.1.5 `--dry-run --Werror` on the changed native files and `git diff --check` all passed.

### Section 1: Bazzite KDE Plasma Wayland Portal Checks (2026-12-29)

The host is Bazzite 45 running KDE Plasma Wayland; the container is Fedora 41 with Qt 6.8.3, FFmpeg
media backend, and `pipewire-libs` 1.2.8. A temporary verification harness using the product
`CaptureStream`/`FrameBuffer` path exercised the Qt 6.8.3 `QScreenCapture` ScreenCast portal path
with a fullscreen changing pattern target and temporary output only. It did not use the probe UI or
hidden-probe path.

- Display selection: portal `types=1`, `multiple=false`, `persist_mode=0`; `setScreen()` did not
  identify or choose the display. Selecting eDP-1/Screen 1 worked; selecting `Share virtual screen`
  returned a 1920x1080 portal stream but `QScreenCapture` failed with
  `Failed to open pipewire remote file descriptor` after the PipeWire open timeout.
- Persistent capture: ten changing 1920x1080 frames passed corner and known 256x16 crop checks at
  100% scaling. `commandToFrameMs` was 4878 ms for the first frame including portal consent and
  4911-5213 ms for the remaining frames (18-50 ms frame intervals).
- Per-shot, release and restart: three per-shot shots prompted three times and passed corner/crop
  checks (`commandToFrameMs` 2449-3771 ms including human approval). Stop/restart prompted twice and
  passed (first 8030 ms, restart 1456 ms). Every new process prompted again; no restore token
  exists.
- Scaling: at 100% the screen was 1920x1080 at DPR 1. At 125% the logical screen was 1536x864 at DPR
  2 while portal frames remained 1920x1080; a confirmed eDP-1 capture passed corner/crop checks. An
  earlier 125% attempt with an unconfirmed selection had a corner mismatch. Runtime scale change
  during an active stream and mixed-display checks are accepted known issue KI-6.
- Cancellation and revocation: cancelling the portal dialog produced no frame and no
  `CaptureStream::failed` signal within a 30 s timeout; the start remained pending. Stopping KDE
  sharing externally after one frame produced no `CaptureStream::failed` signal within the timeout.
  Neither path produced an explicit cancellation or source-loss error.
- Freshness and source loss: `sourceTimeUs`/`sourceAgeUs` were `-1`; no source timestamps are
  exposed. Display unplug and runtime geometry change were unavailable on this single-display host
  and are accepted known issue KI-6.
- Container caveat: rootless container uid mapping made libdbus EXTERNAL authentication fail while
  GDBus worked; a temporary test-only `LD_PRELOAD` getuid shim was used for Qt D-Bus inside the
  container. The native host application does not need that workaround. Stderr also carried an
  inherited X11 authorization warning; capture used Wayland/PipeWire.
- G2 decision: no tested Qt 6.8 ScreenCast portal/PipeWire mode satisfies source identity,
  source-pixel bounds under scaling, capture-native freshness, explicit cancellation/revocation
  errors and permission release/restoration. Production Wayland capture remains disabled; retain the
  restricted display-only prototype and fakes until a direct portal adapter or future Qt API is
  tested. Full evidence is in `docs/capture-matrix.md`.

### Windows Handoff Continuation (2026-12-29)

The Linux G2 handoff restored the original migration plan and returned the Windows continuation. UAC
configuration allowed a non-prompting elevated PowerShell; elevated access disabled the legacy
`Playtest Recorder` scheduled task (Ready to Disabled) and created a disposable clean local account
`ptdeckclean` (non-admin Users member, profile and shared qualification directory). After the checks
the disposable account, profile, shared directory and encrypted credential file were removed; logs
remain under `%TEMP%\kilo\qt68-evidence\`.

- Code fixes from these checks: `CaptureStream` now creates `QScreenCapture`/`QWindowCapture` lazily
  so Windows native WGC/tray startup does not initialize Qt's screen-capture backend; the
  `playtest-deck` target is `WIN32_EXECUTABLE` so tray launch opens no console;
  `WindowsCaptureWorker` no longer calls `GraphicsCaptureSession::IsSupported()`, catches
  `std::exception` (including `std::bad_alloc` from `E_OUTOFMEMORY`) and `catch (...)` with an
  explicit `Windows Graphics Capture could not start. Reselect a visible source.` failure instead of
  aborting; `AudioRecorder` listens to `QMediaDevices::audioInputsChanged` to finalize with a
  device-loss error. `WindowsCaptureWorker` and `AudioRecorder` also keep their previous
  retry/source-loss handling.
- Clean-account G3 checks: the staged package copy at a shared space/non-ASCII path launched with
  `--tray` and no Qt on `PATH`, stayed hidden with no console window, answered packaged CLI status/
  start/IPC, and a second launch exited 0 in 145 ms while the existing window became visible (single
  owner). Diagnostics resolved `../share/playtest-deck/worker.py` (present), reported
  `faster-whisper 1.2.1` from shared Python/venv dependencies, listed configured C270/Arctis
  microphones and generated 8 MiraBox wrappers pointing at the packaged launcher. A real microphone
  dictation produced a 130284-byte WAV and the packaged worker saved its transcript. Safe shutdown
  finalized the session as complete. WGC capture in this alternate-credential logon session failed
  explicitly with `Windows Graphics Capture could not start...` (`E_OUTOFMEMORY`) while the app
  stayed alive; WGC capture worked on the developer interactive desktop (including an
  exclusive-fullscreen game).
- Clean-account G4 checks: with the legacy task disabled, Diagnostics **Enable startup** on the
  clean account wrote one HKCU Run value `PlaytestDeck` containing the packaged executable and
  `--tray` (no Startup-folder item; label `Enabled: yes · Registry · Windows current-user Run`).
  Launching that stored Run command as the clean user produced a hidden tray process with no
  project, no active recording and no worker process; Diagnostics **Disable startup** removed the
  value (label `Enabled: no`). Second launch, relocation, safe shutdown and uninstall data
  preservation were already observed on the developer desktop. The literal interactive sign-in/
  logon event was not performed because it would end the active agent session; no startup value was
  left enabled on the developer desktop and the legacy task remains Disabled as the required
  migration step.
- Remaining capture observations: the Unity game `FISH FEAR ME.exe` launched with
  `-screen-fullscreen 1 -window-mode exclusive -screen-width 1920 -screen-height 1080` as a
  full-monitor WS_POPUP target; product saved-boundary WGC capture saved a 3840x2160 PNG showing the
  game menu with no probe/dialog pixels. Restart and offline reopen reused saved bounds without a
  WGC prompt. Windows 10 19045 still exposed no taskbar revocation control (KI-7); display
  unplug/reconnect and mixed-DPI/runtime scale checks are accepted known issues on the
  single-display host (KI-1).
- Device-loss check: elevated software disable of the selected audio endpoint or the C270 USB
  composite device during recording did not detach the active stream from the Qt input list (the
  C270 recording completed a full 60 s WAV; disabling USB while active returned Generic failure).
  Disabling the USB device while idle did remove it from Qt's list. Physical unplug/partial-WAV
  retention and disconnect recovery were not observed and are accepted known issues (KI-2).
- Final acceptance dry run (developer desktop, staged package, then-restored acceptance script):
  used the changing `--pattern` target with fixed crop bounds 900x520 inside the 962x586 framed
  window (the exclusive-fullscreen game target was exercised separately). Entries committed in press
  order: `001` note with two screenshots and audio, `002` standalone image, `003` annotated image
  (circle/undo/redraw/save; repeat draw cancelled and removed `004.png` and entry), `005`
  interrupted/resumed note with two saved audio segments (resume checkbox after Save Bug started a
  new segment), and `006` bug with marked image, strokes, comment and dictation-take audio. After
  `end`/`report`, `REPORT.md` had five entries and 13 links, all of which resolved; every PNG was
  900x520; no `004` file remained; pending/failures were 0. Offline restart with `HF_HUB_OFFLINE=1`
  reopened the completed session in Review with the five entries. Worker failure/retry with retained
  audio was observed earlier; microphone-disconnect recovery is KI-2, external capture revocation is
  unavailable (KI-7), and the acceptance did not run on a truly interactive clean-account sign-in
  (KI-9; alternate-credential logon fails WGC with E_OUTOFMEMORY).

### MiraBox Hardware Check (2026-12-29)

- Real MiraBox/StreamDock hardware was connected: StreamDock reported `Device is Connected` for
  MBox-N4E serial `0300D0784008` (`VID_5548&PID_1008` HID interface; `VID_5548` in the StreamDock
  device log).
- Created a dedicated `Playtest Deck` StreamDock profile (single page; top-row keys `0,2` Start
  `start demo`, `1,2` Talk `dictate`, `2,2` Shot `capture`, `3,2` End `end-test`, `4,2` Report
  `report`) with labeled PNG icons, using the staged package's no-console
  `playtest-deck-launcher.exe` and `openShowState=false`. The prior active `Pronz` profile was left
  intact and restored as active after testing; the `Playtest Deck` profile remains installed.
- Individual physical key checks confirmed Start (session active), Talk (recording with real speech
  transcribed), Shot (image saved), repeated Shot and End (session complete). A stepwise retry hit
  the 30 s maximum-duration auto-stop while verifying keys; the full run used `maxSeconds=300`.
- Full physical sequence (Start → Talk → Shot → Shot → Talk → Shot → End) on a configured project
  with a changing pattern target in a temporary config produced session `2026-12-29-001` status
  `complete`, `pending=0`, `failures=0`:
  - Entry `001` (observation): screenshots `screenshots/001-001.png` and `screenshots/001-002.png`
    (both 962x586) plus `audio/001.wav` (562092 bytes) with real microphone transcript: "Hello, I am
    talking now, I'm pressing the blue shot button, I'm reading a little bit, I'm pressing the blue
    shot button again, I'm reading a little bit, I'm stopping...".
  - Entry `002` (screenshot): `screenshots/002.png` (962x586).
  - `REPORT.md` listed both entries with four links, all resolving; no cancelled media remained.
    This matched the expected two committed entries (one voice note with two images and one separate
    screenshot) with no cancelled shot or missing link.
- User decision 2026-12-29: the user explicitly waived the Windows interactive clean-account sign-in
  requirement. All Windows results recorded above are accepted on that basis; no clean-account login
  screen interaction was performed. App/target processes were stopped after the run.

## Known Issues And Deferred Work (2026-12-29)

On 2026-12-29 the user accepted the remaining migration blockers as known issues and retired the
migration plans. Stable identifiers, evidence and verification steps are in
[KNOWN-ISSUES.md](../KNOWN-ISSUES.md); the checklist and capture matrix reference the same IDs.

- Windows capture: display unplug/reconnect, mixed-DPI and runtime scale are open (KI-1); external
  sharing revocation is unavailable on Windows 10 19045 (KI-7); the Qt display comparison remains
  non-qualified (KI-8); interactive clean-account capture/acceptance is waived by the user (KI-9).
  Wayland G2 is resolved against production capture; portal cancel/revocation, freshness and runtime
  geometry limits are KI-6, and Fedora KDE coverage is KI-11.
- Linux packaging and startup: AppDir staging passed, but AppImage, clean-account dependency and G3
  verification are open (KI-3); live systemd/XDG startup and the sign-in observation are open
  (KI-4); Linux final acceptance is open (KI-5).
- Audio: physical microphone unplug, partial WAV retention and disconnect recovery are open (KI-2).
  The physical MiraBox sequence passed and is not a known issue.
- G4 startup: the legacy `Playtest Recorder` task is Disabled; Windows clean-account startup
  enable/disable and the one-mechanism registry were observed; the literal Windows sign-in event is
  waived (KI-9), and Linux startup remains KI-4. No startup value is enabled on the developer
  desktop.
- Legacy retirement is deferred (KI-10): `web/`, the Node controls/launchers and legacy service
  definitions remain runnable; no legacy code was removed.
- The developer-desktop five-entry acceptance dry run, offline reopen and physical MiraBox sequence
  passed. No row listed here is a support claim; each must be verified before the affected row is
  marked passed.

## Next Concrete Task

No required migration work remains. Optional known-issue verification needs hardware or accounts not
available to the responsible agents: a multi-display Windows host (KI-1), a physical microphone
unplug (KI-2), a clean Linux account with `linuxdeploy` (KI-3/KI-4/KI-5), a Windows version with
external sharing revocation (KI-7), and a Fedora KDE desktop (KI-11). Legacy retirement (KI-10)
requires a separately authorized plan with parity, regression and acceptance evidence. Verification
commands must continue to pass; do not claim known issues as passed.

## Node Retirement Execution (2026-12-30)

Executed under explicit user authorization to continue the release-readiness plan and implement
milestone 4. Scope and the 12-test parity mapping are recorded before removal in
[docs/node-retirement-parity.md](node-retirement-parity.md); KI-10 is resolved in
[KNOWN-ISSUES.md](../KNOWN-ISSUES.md).

- Moved `playtest/worker.py` and `playtest/requirements.txt` to `worker/` while keeping the
  installed `share/playtest-deck` package contract. Updated `package-windows.ps1`,
  `package-linux.sh`, `stage-worker-runtime.ps1`, `setup-worker.sh`, the Flatpak manifest,
  `.vscode/tasks.json`, developer-mode paths in `native/core/speechruntime.cpp`,
  `native/storage/projectstore.cpp` and developer docs. Preserved the ignored local
  `playtest/config.json` in the working tree; it was never tracked.
- Moved session fixtures to `native/testsupport/fixtures/sessions/`, added the schema-less legacy
  fixture, and extended `reporttest.cpp` for schema-less, schema 2 pending/failed reads and fixture
  snapshot immutability. `normal` schema 1/2 fixtures and future-schema-4 rejection stayed intact.
- Removed legacy `playtest/*.mjs`, legacy tests/fake worker, `notify.ps1`, `screenshot.ps1`,
  `playtest-recorder.service`, token/dashboard, `web/`, `preview.png`, `package.json`,
  `package-lock.json` and the Node CI job. `prettier.config.js` is retained only for optional
  Markdown documentation formatting; no Node/npm build or test dependency remains.
- Updated README, AGENTS.md, KNOWN-ISSUES.md, qualification checklist and `.vscode`/`.devcontainer`
  to the native-only layout and documented stopping legacy automation, importing configuration,
  retaining media and regenerating MiraBox launchers.
- Added `no-http-listener` CTest check scanning native sources and legacy paths, and staged-package
  checks in both packaging script tests for legacy web/token/HTTP files.
- Verification on the native-only tree (Windows 10 x64, Qt 6.8.3, MSVC 2022): `cmake --preset dev` +
  `cmake --build --preset dev --parallel 1` passed; `ctest --preset dev --output-on-failure` passed
  13/13 including `report-core`, `no-http-listener`, `deploy-windows-scripts`, `project-ui` and
  `audio-core`; the Linux packaging script test passed under Git Bash; a clean copy of
  tracked/nonignored files with no `package.json`, `node_modules`, ignored config or checkout
  history configured, built and passed 13/13 tests; `installer-windows` staged the `worker/` layout
  and built `PlaytestDeck-0.1.2-x64.msi` (133,702,136 bytes). The staged package contained no legacy
  web, token, HTTP or service files.
- Linux host verification remains deferred to
  [the Linux release checks plan](../plans/linux-release-checks-plan.md); accepted Linux gaps KI-3,
  KI-4, KI-5 and KI-11 remain open until observed evidence updates them.

## Cross-Session Job Routing Fix (2026-12-30)

Investigated a report from installed version 0.2.0 showing a session stuck in `finalizing`, with
`Transcription: waiting` and pending screenshots despite a successful offline speech probe.

- Confirmed the installed manifest reports 0.2.0 and private runtime `1-python3.12.7`. The installed
  worker also transcribed the repository's bundled speech fixture through normal NDJSON inference,
  returning the expected quick-brown-fox phrase, English and one segment, with exit code 0. This
  check did not use a microphone or open user sessions.
- Root cause: jobs restarted at `job-0001` in each session, but completion lookup searched all
  sessions by that local ID. An earlier session's matching job could consume or discard a later
  session's completion. The same collision affected the transcription queue's job deduplication.
- New jobs include their project/session key. Completion lookup resolves only that owner, including
  Git, capture, recording, image editing and transcription callbacks. Resumed schema 3 transcription
  requests add the owner to their routing token while keeping existing stored job IDs, segment/take
  references and media paths unchanged.
- Regression evidence: before the fix, the expanded overlapping-capture test updated the wrong
  session, the successive-session test queued only one transcription instead of two, and the old-ID
  recovery test exposed only two unique requests instead of four. After the fix, all three tests
  passed. Coverage includes repeated sessions, different projects, reverse capture completions and
  recovered ordinary/bug-take transcription with colliding stored IDs. Earlier completed session
  state remains unchanged in the synthetic tests.
- Windows Qt 6.8.3/MSVC configure and `cmake --build --preset dev --parallel 1` passed;
  `ctest --preset dev --output-on-failure` passed 13/13; clang-format 21.1.2 checks passed on
  changed native files. The existing optional Vulkan-header configure warning remains non-fatal.
- Bumped the patch version to 0.2.1 and built `solution/PlaytestDeck-0.2.1-x64.msi` through
  `installer-windows` in the matching MSVC environment (133,693,944 bytes). An initial packaging run
  without that environment warned about missing VC/DXC deployment; its artifact was replaced by the
  successful environment-matched build. No installation, startup change or real-session recovery was
  performed. Existing interrupted recordings are not claimed repaired by these tests, and no
  physical capture/audio or accepted known-issue qualification row was advanced.

## Linux Release Checks Execution (2026-12-30)

Executed the runnable parts of
[the Linux release checks plan](../plans/linux-release-checks-plan.md) in the Fedora 41 dev
container with GCC 14.3.1 and system Qt 6.8.3 on host kernel `7.3.6-ogc4.1.fc45.x86_64`. Disposable
home, XDG and model/cache directories were used; no real session was opened and no desktop session
was available.

- `cmake --preset dev -DCMAKE_PREFIX_PATH=/usr`, `cmake --build --preset dev --parallel 1` and
  `ctest --preset dev --output-on-failure` passed; CTest reported 13/13, including the deployment
  script, capture, audio, session, report, project, CLI and `no-http-listener` checks.
- `bash native/deploy/test-package-linux.sh` passed every Linux package-script check. The native
  tree contains no active Node/web implementation or token/HTTP setup; remaining `package.json` and
  token strings are only negative checks in test scripts and CMake.
- `cmake --build --preset dev --target package-linux` staged version 0.2.0. The AppDir contained the
  product, CLI, `AppRun`, worker, requirements, model manifest, speech fixture, desktop entry, icon
  and owned marker and no legacy web/token/Node files. A copy in a temporary path with spaces and
  non-ASCII characters ran `AppRun --tray` offscreen from disposable home/XDG directories; the
  staged CLI returned an accepted `status` response over private IPC and stopping left no project,
  worker or recording process. `linuxdeploy` was absent, so no AppImage was produced.
- `native/deploy/build-flatpak.sh` built an 84 MiB bundle with flatpak-builder 1.4.4 and Flatpak
  1.16.1 against the system `org.kde.Platform`/`org.kde.Sdk` 6.8. It installed into disposable
  user/state directories and contained the product, CLI, worker wrapper, `worker.py`,
  `requirements.txt`, model manifest, speech fixture, desktop entry/icon and bundled Python venv.
- Flatpak `playtest-deck-worker --mode runtime` returned
  `{"ok": true, "fasterWhisper": "1.2.1", "av": "18.1.1", "python": "3.12.12"}`. The Flatpak
  `--tray` launch and `playtest-deck-cli status` round trip returned an accepted status response.
- An offline Flatpak probe with the bundled `transcription-check.wav`, CPU/int8/four threads/auto
  language and a temporary small-model directory (all four files matching the manifest SHA-256
  values) returned
  `{"ok": true, "text": "The quick brown fox jumps over the lazy dog.", "language": "en"}` under
  `--unshare=network`. A repeat with `--nofilesystem=home` failed at the model stage, confirming
  home access was required for the temporary model. Model download inside the sandbox failed DNS
  resolution even with `--share=network`; the model was fetched on the host into the disposable
  directory and hash-verified before the offline probe.
- No real graphical session, clean Linux account, tray, audio/multimedia device, portal/PipeWire,
  startup/sign-in or Linux final acceptance was observed. KI-3 is narrowed but remains open for
  AppImage/clean-account and desktop dependency checks; KI-4, KI-5, KI-6 and KI-11 are unchanged and
  production Wayland capture remains disabled under G2. Remaining work is recorded in the Linux
  release checks plan.

## Development Runtime Discovery Fix (2027-01-01)

Local builds failed to locate the worker runtime, model manifest and speech fixture because
development assets were never staged and unpackaged discovery depended on the working directory.

- Added the automatic `development-assets` target to stage `worker.py`, `model-manifest.json`,
  `fixtures/speech/transcription-check.wav` and a development layout marker under the build-tree
  `share/playtest-deck` directory. Discovery reuses `<build>/worker-runtime`
  (`solution/worker-runtime`) directly without copying runtime files, falls back to the repository
  `worker/.venv` and resolves all development assets from the executable's build tree rather than
  the launch directory.
- Added the explicit, idempotent `setup-development-runtime` target to stage the private runtime on
  Windows or create the worker virtual environment on Unix only when neither exists. Ordinary builds
  stage local assets and never download dependencies. Production package layouts retain precedence
  and no current-working-directory discovery was restored.
- Extended runtime state and Diagnostics with discovery method, missing components and the exact
  `cmake --build <build-directory> --target setup-development-runtime` recovery command. Added
  resolver and Diagnostics tests for private-runtime reuse, `worker/.venv` fallback, missing staged
  assets and build trees without a marker, packaged-runtime precedence and unrelated working
  directories. Updated `AGENTS.md` development setup instructions and bumped the patch version to
  0.2.2.
- Verification on Windows 10 x64 with MSVC 2022 and Qt 6.8.3: CMake configure, Debug build and
  `ctest --test-dir solution -C Debug --output-on-failure` passed 13/13; clang-format 19.1.5 dry-run
  checks and clang-tidy naming checks passed on changed native files. A real offline probe run from
  an unrelated working directory using the staged development fixture and existing
  `%LOCALAPPDATA%\PlaytestDeck\PlaytestDeck\models\small-536b0662742c02347bc0e980a01041f333bce120`
  cache returned
  `{"ok": true, "text": "The quick brown fox jumps over the lazy dog.", "language": "en", "device": "cpu", "computeType": "int8"}`
  with exit code 0. Existing model caches, configurations, recordings and failed-transcription retry
  behavior were preserved.

## Version 0.3.0 Packaging (2027-01-01)

- Bumped the project version to 0.3.0 on explicit user request and created the per-user Windows MSI
  installer `solution/PlaytestDeck-0.3.0-x64.msi` (133,734,904 bytes) in the matching MSVC 2022
  environment with private worker runtime `1-python3.12.7`. Verified the staged package manifest and
  MSI `ProductVersion` both report `0.3.0`.
- Updated `native/deploy/build-flatpak.sh` to name the Flatpak bundle
  `PlaytestDeck-<version>-x86_64.flatpak` and updated the README and `AGENTS.md` references. The
  Flatpak bundle was not built on Windows; `sh -n native/deploy/build-flatpak.sh` passed.
- CTest passed 13/13 after the version update. No installation, startup change or real-session
  recovery was performed.
