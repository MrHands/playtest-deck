# Developer Instructions

## Migration Scope

- The Qt migration product sections are implemented and the migration plans were retired on
  2026-12-29 under explicit execution requests and recorded Qt 6.8.3 Windows build/automated desktop
  capture evidence. Read `docs/migration-status.md`, `docs/capture-matrix.md` and `KNOWN-ISSUES.md`
  before extending capture work; accepted known issues, clean-account qualification and final
  acceptance gaps must never be claimed as passed. Wayland production capture remains disabled by
  the recorded G2 decision.
- Build beside the existing Node/web application in `native/`. Keep legacy commands runnable; legacy
  retirement is deferred (KI-10) and needs a separately authorized plan.
- Never open or recover real sessions from a probe or test. Use temporary output directories.
- Never record user-specific home or profile paths in files, docs or test output; use environment
  variables such as `%USERPROFILE%`, `%LOCALAPPDATA%` or `%TEMP%` instead.
- Preserve pre-existing changes and recordings. Do not install system components, change login
  settings, publish or commit without authorization.
- The intended application is a tray-resident process in the logged-in graphical session, not a
  machine-wide daemon. Startup installation stays gated by the recorded authorization; retirement is
  deferred (KI-10).

## Plans

- `plans/` is the canonical location for new project plans. The Qt migration plan and its
  continuation plan were completed and retired; their history is in Git. Durable status, capture
  evidence, qualification rows and accepted gaps live in `docs/migration-status.md`,
  `docs/capture-matrix.md`, `docs/qualification-checklist.md` and `KNOWN-ISSUES.md`. Keep new
  `<topic>-plan.md` files in `plans/` and update relative links when a plan moves.

## Native Layout

- `native/core/` (`deck-core`) owns the frame buffer, frozen-frame data, session/command/observation
  value types, `SessionController`, `TranscriptionQueue`, strokes and widget-independent rendering
  with Core/Gui/Concurrent only; `native/storage/` adds `ProjectStore`, `SessionStore`,
  `GitMetadataProvider`, `SessionReader` and `ReportExporter` to that target.
- `native/ipc/` (`deck-ipc`) owns private local activation and the versioned bounded command
  protocol plus `ShortcutManager`; `native/audio/` (`deck-audio`) owns `AudioRecorder` and
  `WorkerAdapter`; `native/capture/` (`deck-capture`) owns `CaptureBackend`, `CaptureBoundary`,
  `CaptureService` and `CaptureStream`.
- `native/platform/windows/` (`deck-platform-windows`) owns Windows Graphics Capture and builds only
  on Windows; `native/testsupport/` (`deck-test-support`) owns the deterministic test pattern,
  `FakeCaptureBackend` and `fakeworker.py`.
- `native/ui/` (`deck-ui`) owns `MainWindow`, `BugDialog`, `DrawingCanvas`, `ImageEditorDialog`,
  `CaptureSelector`, `CaptureSourcePicker`, `ReviewWindow`, `DiagnosticsDialog` and
  `TrayController`; `native/cli/` (`deck-cli`) owns `CommandLine`, `CommandRouter`,
  `LauncherGenerator`, `playtest-deck-cli` and the Windows no-console launcher entry point in
  `native/launcher/`.
- `native/app/` owns the product entry point `playtest-deck`, `StartupManager` (`deck-startup`);
  `native/deploy/` owns staging targets/scripts; `native/probe/` owns the optional Phase 1
  development probe (`-DDECK_BUILD_DEV_PROBE=OFF` excludes it and test support from shipping
  targets); `native/tests/` owns the Qt Test executables and CTest registrations.
- `native/CMakeLists.txt` only orchestrates ordered `add_subdirectory()` calls; keep explicit
  per-target sources, include paths and dependencies, without source globbing or Widgets in core
  logic.

## C++ Style

- Use C++20, Qt 6.8.x, `.hpp` headers, Allman braces and tabs for indentation.
- Every control-flow statement requires braces, including one-line bodies.
- Align pointers and references with the type (`QScreen* screen`). For long calls, put arguments on
  separate lines and the closing `);` on its own line, including lambda-based `connect()` calls.
- Format native code with clang-format 19 or newer using the root `.clang-format` (InsertBraces).
- Sort system includes before local includes, with a blank line between groups. Use `m_` for
  members, `s_` for statics and `c_` for constexpr identifiers; `.clang-tidy` checks naming.
- Keep Widgets out of capture-independent logic. Never block the UI with media writes or model work.

## Verification

```sh
npm test
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Configure with the `dev` preset; it writes all generated build files and executables into the
ignored `solution/` folder (for example `solution/native/playtest-deck-probe` and
`solution/compile_commands.json`). Never commit or hand-edit that folder.

On hosts without a Qt 6.8.x kit, use the `.devcontainer/` image (Fedora 41, Qt 6.8.3) with
`podman run --rm --userns=keep-id --security-opt label=disable`; it provides build and synthetic
checks only, not desktop qualification evidence.

Use the matching compiler environment and provide Qt through `CMAKE_PREFIX_PATH`. The explicit
`DECK_ALLOW_NEWER_QT` development override does not qualify Qt 6.8 support. CTest is offscreen and
uses synthetic data; desktop verification is separate. Record observed commands and failures in the
migration status file. Never claim Windows or Wayland support from headless tests.

Capture must reject invalid bounds, unknown geometry and lost sources without widening the area.
Crop in source pixels before writing any file. Keep the stream bounded, show sharing state, and
release authorization explicitly. No continuous video files, microphone activation or session
rewrites belong in the Phase 1 probe.

When implementation work is finished, run the `principle-self-evaluation` skill and record its
factual report on the skills used; do not modify skill files without approval.
