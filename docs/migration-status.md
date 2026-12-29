# Qt Migration Status

## Phase 1: Capture Probe

Status: Phase 1 implementation delivered; desktop qualification remains open for Qt 6.8.x and
unavailable Linux hosts. Stop here. No later phase is in scope.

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
  and offscreen CTest presets. Build output stays under ignored `tmp/`.
- `native/capture/`: deterministic changing target, source-pixel crop and freshness checks, one
  latest-frame buffer, bounded Qt Multimedia conversion and generation-gated completions.
- `native/platform/windowscapture.*`: WGC window/display backend, two-frame pool, dedicated COM/GPU
  worker, one queued delivery, QPC presentation-age rejection and explicit release.
- `native/ui/main.cpp`: source selection, persistent/per-shot modes, pixel bounds, hidden captures,
  frozen preview, asynchronous atomic PNG/metrics saves and disposable desktop verification modes.
- `native/tests/capturetest.cpp`: exact crop/PNG round trip, invalid/unknown bounds, stale frames,
  resize/loss invalidation, timestamp regressions, fractional-DPR source pixels and ten changing
  synthetic frames. The synthetic probe also round-trips its actual PNG/JSON writer in a temporary
  directory without enumerating desktop sources.
- `playtest/fixtures/sessions/`, `playtest/tests/sessions.test.mjs`: sanitized saved/multi-image,
  pending, failed and legacy sessions; real legacy PNG generated only in temporary test copies.
  Tests exercise legacy recovery/reporting and verify fixture bytes remain unchanged.
- `.clang-format`, `.clang-tidy`, `AGENTS.md`: requested C++ style and Phase 1 boundaries.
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

## Decisions And Boundaries

- Keep the Node/web recorder untouched and usable. Do not open or recover real recordings.
- Do not install system components, change login settings or publish.
- Default builds require Qt 6.8.x; a clearly labelled newer-Qt override permits local API/build
  checks only.
- No physical capture support will be claimed from offscreen tests or source inspection.
- No commits are authorized by the assignment; leave changes available for review.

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
- No Qt 6.8 binary, Bazzite or Fedora desktop was available. Their builds, ten-capture runs,
  permission prompts, revocation/re-prompt behaviour and device checks remain pending, not passed.

## Next Concrete Task

Run the documented dev configure/build/CTest with Qt 6.8.x, then run the capture-matrix procedure on
Bazzite KDE Wayland. Complete the remaining Windows consent/revocation and game checks. Investigate
the Qt display target-corner failure only if that comparison path will be retained. Do not start
Phase 2 on the basis of the newer-Qt Windows development results alone.
