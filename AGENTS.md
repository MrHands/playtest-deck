# Playtest Deck developer instructions

[Build and test](#build-and-test) · [Local speech](#local-speech) · [Packaging](#packaging) ·
[CLI and MiraBox](#cli-and-mirabox) · [Desktop verification](#desktop-verification)

Keep [README.md](README.md) focused on installation and playtesting. Update it when a user-facing
workflow changes. Maintain build commands, target boundaries and test procedures here.

## Working rules

- Preserve existing edits, recordings and reports. Use disposable profiles, session roots and model
  caches for tests. Never open or recover real sessions from a test or probe.
- Redact profile paths in files, documentation, diagnostics and test output. Use placeholders such
  as `%USERPROFILE%`, `%LOCALAPPDATA%` and `%TEMP%`.
- Obtain authorization before installing system components, changing login settings, publishing or
  committing. Keep login startup opt-in.
- The product is a tray-resident Qt application in the logged-in graphical session. Keep one writer
  per user. Do not start capture or activate the microphone at login.
- The Qt migration concluded on 2026-12-29. The legacy Node/web recorder was retired on 2026-12-30
  (KI-10). Keep the native app as the sole implementation. Preserve historical evidence and
  read-only compatibility with earlier recordings.

## Versioning

Playtest Deck uses semantic versioning (`MAJOR.MINOR.PATCH`) in `CMakeLists.txt`; packaging derives
from that project version.

- A bug fix increments the patch version (0.0.x).
- A new feature increments the minor version (0.x.0) and resets the patch version to 0.
- A change that both fixes bugs and adds features increments the minor version.
- A breaking change increments the major version (x.0.0); realistically, this should never happen.
- Always ask the user before incrementing the minor or major version. Patch increments are always
  fine.

## Plans and evidence

Keep new plans in `plans/<topic>-plan.md`. Update relative links when moving them. Completed
migration plans and retired release-readiness sections remain in Git history.

| Question                                  | Reference                                                                                      |
| ----------------------------------------- | ---------------------------------------------------------------------------------------------- |
| What changed and which commands ran?      | [Migration status](docs/migration-status.md)                                                   |
| What capture behaviour has been observed? | [Capture matrix](docs/capture-matrix.md)                                                       |
| What still needs hands-on testing?        | [Qualification checklist](docs/qualification-checklist.md) and [known issues](KNOWN-ISSUES.md) |
| How was legacy behaviour covered?         | [Node retirement parity](docs/node-retirement-parity.md)                                       |
| What remains for Linux?                   | [Linux release checks](plans/linux-release-checks-plan.md)                                     |

Read the capture matrix, migration status and known issues before extending capture. Keep production
Wayland capture disabled under G2. Record failures as well as successes. Never treat an accepted
limitation, an offscreen test or a pending clean-account check as a desktop pass.

## Build and test

Install a matching C++20 compiler, CMake 3.24+, Ninja, and Qt 6.8.x with Core, Gui, Widgets,
Multimedia, Concurrent, Network and Test. On Windows use an x64 MSVC 2022 developer terminal with a
Windows 10 SDK including C++/WinRT. Set `CMAKE_PREFIX_PATH` to the Qt 6.8.x kit; keep local paths
out of tracked presets. The default configure rejects newer Qt kits; `-DDECK_ALLOW_NEWER_QT=ON` is
for explicitly unqualified development checks only and never qualifies capture support.

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH="<absolute-path-to-Qt-kit>"
cmake --build --preset dev --parallel 1
ctest --preset dev --output-on-failure
```

Build output is under ignored `solution/`; the product is `solution/native/playtest-deck`
(`playtest-deck.exe` on Windows) and the CLI is `solution/native/playtest-deck-cli`. Building
`playtest-deck` also runs the `development-assets` target, which stages `worker.py`,
`model-manifest.json` and `fixtures/speech/transcription-check.wav` into the build-tree
`share/playtest-deck` layout. Keep the selected Qt kit's `bin` directory on `PATH` for test
executables and CTest unless the runtime is deployed separately. On Windows, building
`playtest-deck` and `playtest-deck-probe` runs Qt's `windeployqt` beside the executable. CTest
covers native storage/session/audio/UI/IPC/CLI/report behavior, contract fixtures under
`native/testsupport/fixtures/`, and the deployment script checks, including the `no-http-listener`
package/source check. Never recover real sessions in tests.

Keep generated files in `solution/` out of Git and never hand-edit them. Run the full suite
including `deploy-windows-scripts`, `deploy-linux-scripts` and `no-http-listener` where applicable.
Use `-DBUILD_TESTING=OFF` for a build without Qt Test. Shipping targets must not link the probe or
test support. Node and npm are unnecessary for builds and tests.

### Bazzite and the development container

On hosts without a Qt 6.8.x kit, `.devcontainer/` builds Fedora 41 with Qt 6.8.3, CMake, Ninja,
clang-format/clang-tidy 19 and FFmpeg. With rootless Podman on Bazzite:

```sh
podman build -t localhost/playtest-deck-dev:qt68 .devcontainer
podman run --rm --userns=keep-id --security-opt label=disable -v "$PWD":/workspace -w /workspace \
  localhost/playtest-deck-dev:qt68 bash -lc \
  'cmake --preset dev && cmake --build --preset dev --parallel 1 && ctest --preset dev --output-on-failure'
```

For an interactive Wayland run, add
`-e XDG_RUNTIME_DIR -e WAYLAND_DISPLAY -e DBUS_SESSION_BUS_ADDRESS -e QT_QPA_PLATFORM=wayland`,
`-v "$XDG_RUNTIME_DIR:$XDG_RUNTIME_DIR"` and `--device /dev/dri`. The container supplies build,
synthetic and host-portal evidence, not clean-account or native-host qualification. VS Code's Dev
Containers extension can open `.devcontainer/`.

## Target ownership

- `native/core/` (`deck-core`) owns the frame buffer, frozen-frame data, session/command/observation
  value types, `SpeechRuntimeResolver`, `SessionController`, `TranscriptionQueue`, strokes and
  widget-independent rendering with Core/Gui/Concurrent only; `native/storage/` adds `ProjectStore`,
  `SessionStore`, `GitMetadataProvider`, `SessionReader` and `ReportExporter` to that target.
- `native/ipc/` (`deck-ipc`) owns private local activation and the versioned bounded command
  protocol plus `ShortcutManager`; `native/audio/` (`deck-audio`) owns `AudioRecorder`,
  `WorkerAdapter`, `SpeechModelManager` and `SpeechSetupController`; `native/capture/`
  (`deck-capture`) owns `CaptureBackend`, `CaptureBoundary`, `CaptureService` and `CaptureStream`.
- `worker/` owns the Python JSON-lines `worker.py`, pinned `requirements.txt` and the ignored
  developer `.venv`; packaged Windows builds carry a private versioned runtime staged by
  `native/deploy/stage-worker-runtime.ps1`, and Flatpak bundles the worker wheels.
- `native/platform/windows/` (`deck-platform-windows`) owns Windows Graphics Capture and builds only
  on Windows; `native/testsupport/` (`deck-test-support`) owns the deterministic test pattern,
  `FakeCaptureBackend`, `fakeworker.py` and the session/speech fixtures under `fixtures/`.
- `native/ui/` (`deck-ui`) owns `MainWindow`, `BugDialog`, `DrawingCanvas`, `ImageEditorDialog`,
  `CaptureSelector`, `CaptureSourcePicker`, `ReviewWindow`, `DiagnosticsDialog`,
  `ProjectEditorDialog`, `ProjectManagerDialog`, `SpeechSettingsWidget` and `TrayController`;
  `native/cli/` (`deck-cli`) owns `CommandLine`, `CommandRouter`, `LauncherGenerator`,
  `playtest-deck-cli` and the Windows no-console launcher entry point in `native/launcher/`.
- `native/app/` owns the product entry point `playtest-deck`, `StartupManager` (`deck-startup`);
  `native/deploy/` owns staging targets/scripts; `native/probe/` owns the optional development probe
  (`-DDECK_BUILD_DEV_PROBE=OFF` excludes it and test support from shipping targets); `native/tests/`
  owns the Qt Test executables and CTest registrations.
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

Run `clang-format --dry-run --Werror` on changed native source and header files and
`clang-tidy -p solution <native-source.cpp>` in the matching compiler environment. The build exports
`solution/compile_commands.json`. Distinguish dependency warnings from project violations. The root
Prettier configuration is optional for Markdown only. To check docs with an external Prettier 3
installation, run `prettier --check "**/*.md"`.

## Data and session contracts

- The Windows default config is `%APPDATA%\PlaytestDeck\PlaytestDeck\config.json`. Start with an
  empty project map. Preserve malformed files before recovery. Resolve imported paths relative to
  the selected config. Keep `legacyOutputDir` read-only and separate from native session output.
- Project IDs are immutable 1–63 character slugs matching `^[a-z0-9][a-z0-9-]{0,62}$`. Reject
  reserved Windows names and retired or history-owned IDs. Allow Unicode labels. Removing a project
  must retain its sessions. Remove only its configuration, boundary and preference.
- Attach screenshots and bookmarks to the active recording in press order. After Stop they become
  independent entries, even during transcription. Recording alone must never trigger capture.
  Default clip limit is ten minutes. Capture bug evidence before showing the dialog.
- Scope asynchronous jobs to the owning project and session. Preserve older stored job IDs, segment
  references and media paths during recovery. Test consecutive sessions, reversed completion order
  and recovered note and bug transcriptions with colliding local IDs.
- Keep schema-less and schema 1/2 sessions read-only. Schema 3 supports text and media revisions.
  Preserve `sessions/<project>/<date-number>/session.json`, audio and images. Export `REPORT.md` and
  `observations.jsonl` with working relative links. Test failed saves and retry. Never commit local
  configuration, model caches or captured media.

## Local speech

Development builds resolve the worker runtime, model manifest and speech fixture from the
executable's build tree, not the launch directory, so they work when started from Explorer, Visual
Studio, VS Code or an unrelated working directory. Discovery reuses `<build>/worker-runtime`
(`solution/worker-runtime` in the dev preset) directly without copying the hundreds of megabytes of
runtime files, then falls back to the repository's `worker/.venv` with the staged or source worker
script. If neither exists, run the explicit, idempotent bootstrap target (it may download
dependencies; ordinary builds never download):

```sh
cmake --build solution --target setup-development-runtime
# or with the dev preset
cmake --build --preset dev --target setup-development-runtime
```

The target stages the development assets and runs `native/deploy/stage-worker-runtime.ps1` on
Windows or `native/deploy/setup-worker.sh` on Unix, skipping work when a complete runtime or venv
already exists. Diagnostics reports the resolved runtime, discovery method, missing components and
the exact recovery command. Trusted explicit overrides remain `PLAYTEST_WORKER_PYTHON` and
`PLAYTEST_WORKER`; explicit `PLAYTEST_DEVELOPER_MODE=1` retains the working-directory developer
fallback, and a configured custom interpreter is also supported. Production must never discover
scripts, interpreters or config from the launch directory.

Keep the worker protocol on stdout and diagnostics on stderr. Separate runtime availability, model
integrity and successful inference. Download only with consent. Stage separately, verify manifest
sizes and SHA-256 values before activation, and preserve the previous model on failure. Test
cancellation, offline import, corrupt files and restore. Use `PLAYTEST_MODEL_MANIFEST`,
`PLAYTEST_MODEL_CACHE` and `PLAYTEST_SPEECH_FIXTURE` only with controlled test data.

A runtime smoke test checks dependencies. For offline verification, load the actual model and decode
`transcription-check.wav` using the production worker settings. Record the model, device, compute
type and language. This test does not exercise a physical microphone.

## Packaging

### Windows

`native/deploy/` owns packaging. The Windows package requires a private, versioned worker runtime
staged from pinned dependencies. Do not copy a developer virtual environment.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\stage-worker-runtime.ps1 `
  -Destination solution\worker-runtime -SourceDir .
cmake --build --preset dev --target installer-windows
# Alternative direct invocation from a configured checkout
powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\build-windows-msi.ps1
```

`package-windows` resolves `windeployqt` from `PATH` or from the Qt kit recorded in the CMake cache;
otherwise pass `-Windeployqt <path>` or add the Qt 6.8.x `bin` directory to `PATH`. Packaging checks
inputs and refuses unowned destinations before staging in a new build-tree directory and swapping
the finished output into place. The MSI is written to `solution\PlaytestDeck-<version>-x64.msi` (or
under `build\` when that is the build tree) and installs per-user to
`%LOCALAPPDATA%\Programs\Playtest Deck` with a Start Menu shortcut. It includes
`install-mirabox.ps1`, `worker.py`, requirements, the private worker runtime, model manifest, speech
fixture and deployed Qt runtime; uninstall removes installed files and preserves user data. The
build script bootstraps WiX into ignored `solution\tools\wix5` when missing.

Use the native CMake version and generated manifest. Verify the MSI ProductVersion against the
manifest. Test the staged package from an unrelated directory with spaces in the path. Preserve
existing outputs on failed staging. Check [.github/workflows/test.yml](.github/workflows/test.yml)
for the current release artifact checks.

### Linux

Stage the AppDir with `cmake --build --preset dev --target package-linux`. Check the packaged
manifest, worker, model manifest and speech fixture. Run installation commands only on an authorized
test account.

Build the Flatpak bundle with `cmake --build --preset dev --target package-flatpak` (written under
`solution/package/flatpak/` as `PlaytestDeck-<version>-x86_64.flatpak` and verified against the
CMake project version), or directly in the ignored `build/` directory. The bundle installs the
generated product manifest and AppStream metainfo, so `flatpak info` reports the project version.

```sh
cmake --build --preset dev --target package-flatpak
native/deploy/build-flatpak.sh
flatpak install --user build/PlaytestDeck-<version>-x86_64.flatpak
flatpak run io.github.MrHands.PlaytestDeck
flatpak run --command=playtest-deck-cli io.github.MrHands.PlaytestDeck status
flatpak run --command=playtest-deck-worker io.github.MrHands.PlaytestDeck --mode runtime
```

The Flatpak uses `org.kde.Platform//6.8` and bundles the worker Python wheels and `worker/` layout;
model download requires explicit user action. Linux AppDir/AppImage, Flatpak clean-account, startup
and final acceptance checks are planned in
[the Linux release checks plan](plans/linux-release-checks-plan.md); accepted gaps are tracked in
[KNOWN-ISSUES.md](KNOWN-ISSUES.md) until observed evidence updates them.

## CLI and MiraBox

The native CLI sends commands through the private current-user local endpoint; a second
`playtest-deck` launch activates the live owner and exits without another writer. Use `--tray` for
graphical-session tray launch; this flag does not install login startup. Enable or disable login
startup from Diagnostics. Use one mechanism per installation. On Windows use the current-user Run
key. On Linux prefer a graphical-session systemd user unit, with XDG autostart as an alternative.

```sh
playtest-deck-cli status
playtest-deck-cli start demo
playtest-deck-cli dictate          # Record note (toggle)
playtest-deck-cli positive         # alias: love
playtest-deck-cli screenshot       # alias: capture
playtest-deck-cli draw
playtest-deck-cli bookmark
playtest-deck-cli bug
playtest-deck-cli end              # alias: end-test
playtest-deck-cli retry-save
playtest-deck-cli report
playtest-deck-cli retry demo 2026-12-28-001 001
playtest-deck-cli dictate --draft draft-001 --field comments --position 4
```

These examples are independent. Substitute an existing project ID for `demo` and use actual session,
observation and draft IDs from disposable data. Keep aliases `start-<project>`, `capture`, `love`
and `end-test`. Report unavailable, denied and conflicting shortcuts visibly. The CLI must keep
working when global shortcuts are denied.

From a checkout, the profile installer is `native/deploy/install-mirabox.ps1`. Its options include
`-Project`, `-Config`, `-Launcher`, `-StreamDockRoot`, `-NoActivate` and `-NoRestart`. The default
flow backs up the active configuration to `StreamDockConfig.before-playtest-deck.ini` beside the
StreamDock configuration. See [MiraBox setup](README.md#use-a-mirabox) for user instructions.

**Generate MiraBox launchers** writes wrappers, icons and `buttons.tsv` under
`<native data directory>/mirabox`. Keep executable and argument fields separate. Regenerate absolute
paths after relocation. Prune only stale entries owned by the launcher manifest. Test Start → Talk →
Shot → Shot → Talk → Shot → End. Expect one note with two images and one separate screenshot. Record
physical hardware checks separately from CLI simulations.

## Desktop verification

Reject invalid bounds, unknown geometry and lost sources without widening capture. Crop in source
pixels before any write. Bound the frame buffer, indicate sharing and release authorization
explicitly. Keep microphone activation, continuous video files and session rewrites out of the
probe.

Run the probe with `--pattern` in a second process to display a deterministic changing target.
Select a window/display, specify a rectangle in **source pixels**, start sharing and capture with
the probe hidden. Save writes only the cropped frozen PNG and a metrics JSON sidecar to a disposable
location. Stop sharing releases the source; per-shot mode tears down after every capture. No video
is written. `--smoke-test` runs ten synthetic captures offscreen; `--smoke-wgc` exercises the real
Windows target; `--verify-wgc`, `--verify-qt` and display variants are interactive Windows desktop
checks. They do not prove physical consent, full-screen games or hardware behaviour. See
[capture evidence](docs/capture-matrix.md), [known issues](KNOWN-ISSUES.md) and
[migration status](docs/migration-status.md) for precise limitations and manual procedures.

## Finishing work

When implementation work is finished, run the `principle-self-evaluation` skill and record its
factual report on the skills used; do not modify skill files without approval.
