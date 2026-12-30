# Playtest Deck

Record a thought while playing, capture the exact frame that illustrates it, and leave the session
with a Markdown report. Playtest Deck is a native C++20 / Qt 6.8.x tray and CLI application for the
logged-in Windows or Linux desktop session.

The legacy Node/web recorder was removed on 2026-12-30 under explicit authorization. The native Qt
application is the sole installation path. Historical migration evidence remains dated in
[migration status](docs/migration-status.md), [capture matrix](docs/capture-matrix.md),
[qualification checklist](docs/qualification-checklist.md), [KNOWN-ISSUES.md](KNOWN-ISSUES.md) and
[Node retirement parity](docs/node-retirement-parity.md).

## First run

On Windows install the MSI or launch the portable package. It creates
`%APPDATA%\PlaytestDeck\PlaytestDeck\config.json` on first launch with an empty `projects` map.
Missing configuration is never seeded with a guessed Demo project. Malformed configuration offers
choosing another file or recovering while preserving the original as a backup; the original is not
overwritten.

Use **Manage projects…** beside the project selector, or **Create your first project** and **Import
existing configuration…** in the empty state. Project labels may contain Unicode; IDs are immutable
lowercase 1–63 character slugs with reserved Windows names and retired/history-owned IDs rejected. A
missing Git folder warns but still allows non-Git use. You can edit the transcription vocabulary
prompt, choose whether every screenshot opens in the editor, inspect or clear the saved capture
boundary, and see the fixed session location. Deleting a project removes configuration, its boundary
and its preference only; **Your recordings and reports will stay on disk.** Retained sessions remain
available in **Review sessions** and its IDs stay reserved.

Screenshots, typed bugs and review work without Python or model setup. Local transcription is
installed in **Settings → Local transcription**:

- The packaged Windows build carries a private, versioned CPU worker runtime. The panel reports
  worker readiness, model availability and verification as separate states; no model download starts
  until you accept the model name, download/storage estimate, location and consent.
- Downloads use the versioned `model-manifest.json` with file sizes and SHA-256 checksums, stage in
  a separate directory, verify files and activate atomically while keeping any previous working
  model. Incomplete, damaged or cancelled installs stay recoverable.
- Existing compatible model caches and local model folders can be imported offline. **Verify
  offline** checks the model files and runs the production worker invocation against the bundled
  speech fixture with the configured device, compute type and language. If installed files are
  damaged or incomplete, **Restore installation** in Settings or Diagnostics replaces them after a
  verified download and then verifies the restored model offline. Temporary test-only overrides are
  `PLAYTEST_MODEL_MANIFEST`, `PLAYTEST_MODEL_CACHE` and `PLAYTEST_SPEECH_FIXTURE`.
- Unpackaged developer builds require an explicit developer mode: `PLAYTEST_DEVELOPER_MODE=1` with
  `worker/.venv` and `worker/worker.py`, or `PLAYTEST_WORKER_PYTHON` and `PLAYTEST_WORKER` pointing
  at compatible trusted files. Current-directory script, Python and config discovery is not used in
  production. `native/deploy/setup-worker.sh` creates the developer venv under `worker/.venv`.

The first Dictate action offers a contextual setup prompt with **Open local transcription
settings**, **Record for later transcription** and **Skip**. Recordings are kept with an explicit
unavailable message if transcription is not set up; screenshots, typed bugs and review never depend
on it. Settings also includes a **Microphone** selector (system default or a specific input device)
and shows the recording limit; choose a physical microphone if a virtual audio device produces no
usable audio. Diagnostics shows runtime states, offers **Verify offline**, keeps long paths and raw
commands in expandable redacted details, and exposes **Generate MiraBox launchers**.

## Moving from the legacy recorder

The legacy Node/web server, dashboard, token setup, PowerShell scripts, service definition and tests
were removed. To retire an existing checkout safely:

1. Stop and disable any legacy automation (`Playtest Recorder` logon task, legacy user service or
   manual `npm start`) and close the browser dashboard. Do not run legacy and native versions
   against the same live sessions.
2. Start the native app and use **Import existing configuration…** with the old
   `playtest/config.json`. Relative paths resolve from the selected file. The old output folder is
   retained read-only as `legacyOutputDir`; native sessions use a separate `sessions` folder.
3. Keep existing recordings and reports on disk. **Review sessions** reads schema-less, schema 1 and
   schema 2 legacy sessions read-only and never rewrites them; schema 3 sessions support edits and
   media revisions. Back up important reports before moving folders.
4. Reinstall or move to the native package, then open **Diagnostics → Generate MiraBox launchers**.
   Assign the generated `buttons.tsv` programs to **Run program** keys manually. App-owned stale
   shortcuts from the new launcher manifest are retired; existing `start-<id>` bindings survive
   label edits, and retired project IDs cannot start an unrelated game.
5. Remove the old checkout or its ignored `playtest/config.json` only after confirming imported
   projects and retained reports work in the native app. The native app never deletes recordings or
   reports when removing a project.

## MiraBox setup

1. Install and launch StreamDock, connect the MiraBox, and configure projects in Playtest Deck.
2. Run the included installer script (`install-mirabox.ps1` in the MSI/portable package or
   `native/deploy/install-mirabox.ps1` from a source checkout):

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\install-mirabox.ps1
   ```

   It creates or updates the `Playtest Deck` StreamDock profile for the connected device using the
   installed `playtest-deck-launcher.exe`. By default it selects the first configured project,
   activates the profile for the device and restarts StreamDock if running. Options include
   `-Project <id>`, `-Config <path>`, `-Launcher <path>`, `-StreamDockRoot <path>`, `-NoActivate`
   and `-NoRestart`. The prior active profile is backed up in
   `StreamDockConfig.before-playtest-deck.ini` beside the StreamDock config.

3. Open **Diagnostics → Generate MiraBox launchers** (or call `playtest-deck-cli` / CLI wrappers)
   after changing projects or moving the installation. The generated `mirabox/buttons.tsv` lists
   absolute, relocatable executable and argument fields for Linux wrappers and Windows launchers;
   assign **Run program** keys manually and keep the display window option off to preserve focus.
4. Keep the tray application running. Press start-game, dictate, capture twice, dictate again, then
   capture and end-test. Expect two entries, one voice note with two images and one separate
   screenshot. Recording never triggers a screenshot; tap the active recording key again to stop.
   Capture and bookmark attach to the open clip in press order; once stopped, including while
   transcription is pending, each press creates its own entry. Clips stop automatically at the
   configured maximum, initially ten minutes.

| Top row                     | Second row                     |
| --------------------------- | ------------------------------ |
| Start (start the project)   | Bug (report bug dialog)        |
| Talk (spoken observation)   | Love (spoken positive finding) |
| Shot (screenshot)           | Mark (tagged screenshot)       |
| End (finish and queue work) |                                |
| Report (open Markdown)      |                                |

## Reports and privacy

**Review sessions** shows saved reports and session media. Open
`sessions/<project>/<date-number>/REPORT.md` in a Markdown viewer for inline images; keep the folder
together with audio, screenshots, `session.json` and `observations.jsonl`. Keep local config,
private paths and captures out of Git. Native diagnostics and logs redact long paths; copyable
technical details are redacted.

## Development

Install a matching C++20 compiler, CMake 3.24+, Ninja, and Qt 6.8.x with Core, Gui, Widgets,
Multimedia, Concurrent, Network and Test. On Windows use an x64 MSVC 2022 developer terminal with a
Windows 10 SDK including C++/WinRT. Set `CMAKE_PREFIX_PATH` to the Qt 6.8.x kit; keep local paths
out of tracked presets. The default configure rejects newer Qt kits; `-DDECK_ALLOW_NEWER_QT=ON` is
for explicitly unqualified development checks only and never qualifies capture support.

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/msvc2022_64
cmake --build --preset dev --parallel 1
ctest --preset dev --output-on-failure
```

Build output is under ignored `solution/`; the product is `solution/native/playtest-deck`
(`playtest-deck.exe` on Windows) and the CLI is `solution/native/playtest-deck-cli`. Keep the
selected Qt kit's `bin` directory on `PATH` for test executables and CTest unless the runtime is
deployed separately. On Windows, building `playtest-deck` and `playtest-deck-probe` runs Qt's
`windeployqt` beside the executable. CTest covers native storage/session/audio/UI/IPC/CLI/report
behavior, contract fixtures under `native/testsupport/fixtures/`, and the deployment script checks,
including the `no-http-listener` package/source check. Never recover real sessions in tests.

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

Native targets are split explicitly: `deck-core` (`native/core/` value types, `SessionController`,
`TranscriptionQueue`, `SpeechRuntimeResolver`, strokes and rendering; plus `native/storage/`
`ProjectStore`, `SessionStore`, `GitMetadataProvider`, `SessionReader`, `ReportExporter`),
`deck-ipc` (`native/ipc/`, private local command protocol and `ShortcutManager`),
`deck-platform-windows` (`native/platform/windows/`, Windows only), `deck-capture`
(`native/capture/`), `deck-audio` (`native/audio/`, `AudioRecorder`, `WorkerAdapter`,
`SpeechModelManager` and `SpeechSetupController`), `deck-test-support` (`native/testsupport/`,
deterministic test pattern, `FakeCaptureBackend`, `fakeworker.py`), `deck-ui` (`native/ui/`),
`deck-cli` (`native/cli/`), `deck-startup` and `playtest-deck` (`native/app/`), `playtest-deck-cli`,
`playtest-deck-launcher` (`native/launcher/`), `playtest-deck-probe` (`native/probe/`, optional with
`-DDECK_BUILD_DEV_PROBE=OFF`) and the Qt Test executables under `native/tests/`. Shipping targets do
not link probe/test-support; `-DBUILD_TESTING=OFF` configures and builds without Qt Test.

`native/deploy/` owns packaging. The Windows package requires a private, versioned worker runtime
staged from pinned dependencies (do not copy a developer virtual environment):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\stage-worker-runtime.ps1 `
  -Destination solution\worker-runtime -SourceDir .
cmake --build --preset dev --target installer-windows
# or directly from a configured checkout:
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

A Flatpak bundle can be built into ignored `build/`:

```sh
native/deploy/build-flatpak.sh
flatpak install --user build/PlaytestDeck-x86_64.flatpak
flatpak run io.github.MrHands.PlaytestDeck
flatpak run --command=playtest-deck-cli io.github.MrHands.PlaytestDeck status
flatpak run --command=playtest-deck-worker io.github.MrHands.PlaytestDeck --mode runtime
```

The Flatpak uses `org.kde.Platform//6.8` and bundles the worker Python wheels and `worker/` layout;
model download remains an explicit in-app/CLI action. Linux AppDir/AppImage, Flatpak clean-account,
startup and final acceptance checks are planned in
[the Linux release checks plan](plans/linux-release-checks-plan.md); accepted gaps are tracked in
[KNOWN-ISSUES.md](KNOWN-ISSUES.md) until observed evidence updates them.

The native CLI sends commands through the private current-user local endpoint; a second
`playtest-deck` launch activates the live owner and exits without another writer. Use `--tray` for
graphical-session tray launch; this flag does not install login startup. Startup is opt-in/disable
from Diagnostics, with one mechanism per install (Windows current-user Run key, Linux
graphical-session systemd user unit preferred with XDG autostart alternative) and no machine-wide
daemon or recording at sign-in.

```sh
playtest-deck-cli status
playtest-deck-cli start demo
playtest-deck-cli dictate          # Record note (toggle)
playtest-deck-cli positive         # alias: love
playtest-deck-cli screenshot       # alias: capture
playtest-deck-cli draw | bookmark | bug
playtest-deck-cli end              # alias: end-test
playtest-deck-cli retry-save
playtest-deck-cli report
playtest-deck-cli retry demo 2026-12-28-001 001
playtest-deck-cli dictate --draft draft-001 --field comments --position 4
```

Aliases `start-<project>`, `capture`, `love` and `end-test` are preserved. `report` exports
`REPORT.md` and `observations.jsonl` through the native private local-command path without a
browser, Node or HTTP token. The native **Review sessions** window reads legacy schema-less/1/2
sessions read-only, edits schema 3 text/media revisions, retries failed transcriptions and opens
session folders. `Diagnostics` includes **Generate MiraBox launchers**, which writes Linux wrappers,
icons and `buttons.tsv` with relocatable absolute paths and separate executable/argument fields for
every configured project under `<native data directory>/mirabox`, pruning only app-owned stale
shortcuts recorded in its manifest. The native app resolves the packaged
`../share/playtest-deck/worker.py` and installed `worker-runtime` layout; trusted overrides are
`PLAYTEST_WORKER_PYTHON`/`PLAYTEST_WORKER` or a configured custom interpreter, and unpackaged
developer builds need `PLAYTEST_DEVELOPER_MODE=1`. `ShortcutManager` reports
unavailable/denied/conflicting bindings visibly and the CLI remains usable when Wayland denies
global shortcuts.

Run the probe with `--pattern` in a second process to display a deterministic changing target.
Select a window/display, specify a rectangle in **source pixels**, start sharing and capture with
the probe hidden. Save writes only the cropped frozen PNG and a metrics JSON sidecar to a disposable
location. Stop sharing releases the source; per-shot mode tears down after every capture. No video
is written. `--smoke-test` runs ten synthetic captures offscreen; `--smoke-wgc` exercises the real
Windows target; `--verify-wgc`, `--verify-qt` and display variants are interactive Windows desktop
checks. They do not prove physical consent, full-screen games or hardware behaviour. See
[capture evidence](docs/capture-matrix.md), [known issues](KNOWN-ISSUES.md) and
[migration status](docs/migration-status.md) for precise limitations and manual procedures.

Native style is configured in `.clang-format` and `.clang-tidy`: Allman braces, tabs, `.hpp`,
type-aligned pointers, system-before-local sorted includes, multiline call endings and `m_`/`s_`/
`c_` names. Use clang-format 19+ with `--dry-run --Werror` on native `.cpp`/`.hpp` files; run
`clang-tidy -p solution <native-source.cpp>` in the matching compiler environment. The build exports
`compile_commands.json`; dependency naming warnings are not project violations. Prettier is not a
build dependency; its root config is kept only for optional Markdown docs formatting (for example
`npx --yes prettier@3.10.3 --check "**/*.md"`).

The native product is a tray-resident `QApplication` in the user's logged-in desktop session, with
one opt-in startup mechanism per installation. It is not a machine-wide daemon, does not capture or
activate a microphone before an explicit user action, and preserves legacy media read-only. Check
[KNOWN-ISSUES.md](KNOWN-ISSUES.md) and the qualification evidence before making a support claim.
