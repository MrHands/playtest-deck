# Playtest Deck

Record a thought while playing, capture the exact frame that illustrates it, and leave the session
with a Markdown report. Use the local web deck, a MiraBox, or both. The recorder runs in your
logged-in desktop session on Linux or Windows. No Deck Redirect, Docker or Node packages required. A
native C++/Qt 6.8.x tray and CLI product is also built from `native/`; the legacy Node/web
application documented below remains runnable, with retirement deferred (KI-10).

![Playtest Deck during a sample session](preview.png)

## First run

Install Node.js 22.12+ and a desktop screenshot tool. On KDE use Spectacle (default). GNOME users
can select `gnome-screenshot`. On compatible Wayland desktops `grim` captures the entire screen.
Windows uses the bundled PowerShell active-window script. Run from the extracted project directory.

```sh
npm run setup
npm start
```

Open [Playtest Deck](http://127.0.0.1:8765). Choose a project and press **Start session**.
Screenshots work independently of the voice setup. Enable the three-second delay and switch back to
your game before capture, or the deck itself may be in the shot. Leave the session and recording
unchanged during the countdown. For precise timing use a hardware button with the game focused.

Stop the server with Ctrl+C before changing settings. Edit `playtest/config.json` to replace the
sample project. Each key under projects is a lowercase slug, e.g. `demo`. Give it a label,
optionally a local Git checkout path and a short Whisper vocabulary prompt. Paths resolve from the
config directory. Rerunning setup preserves the config and token.

## Voice notes

Install Python 3.11 or 3.12 and FFmpeg on PATH. The default Whisper small model runs on CPU.
Download weights once while online. The worker runs offline thereafter.

**Linux / Bazzite** — use a desktop environment where Node, Python, FFmpeg with PulseAudio input,
and the screenshot command are available together. PipeWire with PulseAudio compatibility works. The
default input is used unless you set recording.linuxDevice to a source from
`pactl list short sources`.

```sh
python3 -m venv playtest/.venv
playtest/.venv/bin/python -m pip install -r playtest/requirements.txt
playtest/.venv/bin/python playtest/worker.py --download --model small
```

**Windows PowerShell** — use an FFmpeg build with DirectShow.

```powershell
py -3.12 -m venv playtest\.venv
playtest\.venv\Scripts\python.exe -m pip install -r playtest\requirements.txt
playtest\.venv\Scripts\python.exe playtest\worker.py --download --model small
ffmpeg -list_devices true -f dshow -i dummy
```

Copy the exact microphone name into recording.windowsDevice. The last command may exit with an error
after listing devices. Restart with `npm start`.

## Native app first run

The MSI or portable package creates `%APPDATA%\PlaytestDeck\PlaytestDeck\config.json` on first
launch with an empty `projects` map. Missing configuration is never seeded with a guessed Demo
project and malformed configuration offers recovery or another file without overwriting the
original. Use **Manage projects…** beside the project selector (or **Create your first project** and
**Import existing configuration…** in the empty state) to create, edit, rename, delete or import
projects. Imports resolve relative paths from the selected file and keep legacy output read-only.
Deleting a project removes its configuration and capture boundary only; retained sessions, models
and reports stay on disk and remain available in **Review sessions**. Existing Demo projects stay
intact; the app never guesses whether retained recordings under that name are real.

Screenshots, typed bugs and review work without Python. Local transcription is installed inside
**Settings → Local transcription**: the packaged Windows build carries a private, versioned CPU
worker runtime; the panel reports worker or model states separately, shows the model download and
storage sizes and asks for explicit consent before downloading the versioned model manifest into the
per-user model cache. Offline users can import a local model folder, damaged files can be repaired,
and **Verify offline** loads the model and decodes the bundled speech fixture with the production
device, compute type, language and worker invocation. Unpackaged developer builds must opt in
explicitly with `PLAYTEST_DEVELOPER_MODE=1` and `playtest/.venv` plus `playtest/worker.py` (or set
`PLAYTEST_WORKER_PYTHON` and `PLAYTEST_WORKER`); current-directory discovery is not used in
production. `Diagnostics` shows runtime states, offers **Verify offline**, keeps long paths and raw
commands in expandable redacted details, and generates MiraBox launchers.

## MiraBox setup

### Native app (recommended)

1. Install and launch StreamDock, connect the MiraBox, and configure projects in Playtest Deck.
2. Run the official installer script. The MSI and portable package include it as
   `install-mirabox.ps1`; from a source checkout use `native/deploy/install-mirabox.ps1`:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\install-mirabox.ps1
   ```

   It creates or updates the `Playtest Deck` StreamDock profile for the connected device using the
   installed `playtest-deck-launcher.exe`. By default it selects the first configured project,
   activates the profile for the device and restarts StreamDock if it is running. Options include
   `-Project <id>`, `-Config <path>`, `-Launcher <path>`, `-StreamDockRoot <path>`, `-NoActivate`
   and `-NoRestart`. The prior active profile is backed up in
   `StreamDockConfig.before-playtest-deck.ini` beside the StreamDock config.

3. Keep the recorder running. Press start-game, dictate, capture twice, dictate again, then capture
   and end-test. Expect two entries, one voice note with two images and one separate screenshot.

| Top row                     | Second row                     |
| --------------------------- | ------------------------------ |
| Start (start the project)   | Bug (report bug dialog)        |
| Talk (spoken observation)   | Love (spoken positive finding) |
| Shot (screenshot)           | Mark (tagged screenshot)       |
| End (finish and queue work) |                                |
| Report (open Markdown)      |                                |

### Legacy Node recorder

1. Run `npm run mirabox` on the computer running the game after configuring projects. Repeat after
   moving the folder or changing Node installations.
2. Open the generated `mirabox/buttons.tsv` mapping. In your MiraBox software add a **Run program**
   key per desired action. Copy the App/File and Arguments columns separately. Assign the
   corresponding SVG if your editor supports it. These are local launchers, with manual key
   assignment and no proprietary profile import.
3. On Linux use the generated executable .sh file directly. On Windows choose
   `C:\Windows\System32\wscript.exe` and put the quoted .vbs path in Arguments. Keep the display
   window option off to preserve focus. If Windows Script Host is unavailable, choose the node.exe
   executable and use arguments like
   `"--env-file=C:\Games\playtest-deck\.env" "C:\Games\playtest-deck\playtest\action.mjs" capture`.
   Check for focus changes with this fallback.
4. Keep the recorder running. Press start-game, dictate, capture twice, dictate again, then capture
   and end-test. Expect two entries, one voice note with two images and one separate screenshot.
   Check the browser log or use `npm run action -- status`.

Recording never triggers a screenshot. Tap the active recording key again to stop. Any physical
voice key stops the current clip and preserves its original category. Capture and bookmark attach to
the open clip in press order. Once stopped, including while transcription is pending, each press
creates its own entry. Clips stop automatically at the configured maximum, initially ten minutes.

## Reports and privacy

View report shows the current or latest Markdown source. Open
`playtests/<project>/<date-number>/REPORT.md` in a Markdown viewer for inline images. Keep the
folder together with audio, screenshots, session.json and observations.jsonl. Schema 2 stores images
in each observation's screenshots array. Older single-image reports are still readable. Back up
existing reports before pointing outputDir at older sessions because the recorder regenerates
reports on startup.

Retry failed transcriptions in the latest session log or use
`npm run action -- retry game 2026-12-01-001 001`. Saved clips can be retried after fixing model
installation. Check playtest/action.log for launcher failures. Optional Linux autostart is provided
in playtest/playtest-recorder.service. Adjust the paths, copy to ~/.config/systemd/user/ and run
`systemctl --user enable --now playtest-recorder.service` instead of starting manually.

Keep the web interface on loopback. Local programs running on the computer can operate the deck.
Never proxy it publicly. Keep .env, private configuration, generated shortcuts and captures out of
Git. The default paths are ignored. Review any custom output paths before committing. GitHub hosts
the source. The capture server needs your desktop.

## Development

Run `npm test`. The FFmpeg integration test uses a synthetic tone and skips when FFmpeg is missing.
Other tests use temporary directories and simulated devices. GitHub Actions runs the suite on Linux.

### Native product (Qt 6.8.x migration)

The legacy web recorder above remains runnable during migration. The native C++20 / Qt 6.8.x product
in `native/` now provides the tray shell, serialized session controller and schema 3 store,
project-specific capture boundaries and selectors, audio/worker transcription queue, freehand
drawing, capture-first bug dialog with field-bound dictation, CLI and launch helpers, global
shortcut status, review window, portable reports, diagnostics and opt-in startup management.
Observed on the 2026-12-29 Windows developer desktop and a disposable clean account: real selectable
microphones, offline local model transcription, CLI/launcher/non-ASCII paths, source-picker
cancellation, framed-target and exclusive-fullscreen-game WGC capture, clean-account tray/IPC/audio/
packaged-worker checks, native startup enable/disable with one Run-key mechanism, a developer-
desktop five-entry acceptance dry run with offline session reopen, and the physical MiraBox sequence
(Start → Talk → Shot → Shot → Talk → Shot → End producing a two-image dictated note and a separate
screenshot) were exercised with temporary data. The user waived the Windows clean-account
interactive sign-in requirement on 2026-12-29. Physical microphone-unplug/partial WAV retention,
display unplug/mixed-DPI/scale, clean-account Linux packaging/startup and Linux final acceptance are
accepted known issues recorded in [KNOWN-ISSUES.md](KNOWN-ISSUES.md); they are not passes and are
also listed in [the qualification checklist](docs/qualification-checklist.md). Bazzite KDE Plasma
Wayland portal checks on 2026-12-29 resolved G2 against enabling production capture; unsupported
Wayland portal paths stay disabled and no unverified platform support is claimed.

Install a matching C++20 compiler, CMake 3.24+, Ninja, and Qt 6.8.x with Core, Gui, Widgets,
Multimedia, Concurrent, Network and Test. On Windows run in an x64 MSVC 2022 developer terminal with
a Windows 10 SDK including C++/WinRT. Set `CMAKE_PREFIX_PATH` to your Qt kit; keep local paths out
of tracked presets. The default configure rejects newer Qt kits; `-DDECK_ALLOW_NEWER_QT=ON` is for
explicitly unqualified development checks only and never qualifies capture support.

On hosts without a Qt 6.8.x kit, `.devcontainer/` builds Fedora 41 with Qt 6.8.3 (Core, Gui,
Widgets, Multimedia, Concurrent and Test), CMake, Ninja, clang-format/clang-tidy 19, Node.js and
FFmpeg. With rootless Podman on Bazzite:

```sh
podman build -t localhost/playtest-deck-dev:qt68 .devcontainer
podman run --rm --userns=keep-id --security-opt label=disable -v "$PWD":/workspace -w /workspace \
  localhost/playtest-deck-dev:qt68 bash -lc \
  'npm install && cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure'
```

For an interactive Wayland run, add
`-e XDG_RUNTIME_DIR -e WAYLAND_DISPLAY -e DBUS_SESSION_BUS_ADDRESS -e QT_QPA_PLATFORM=wayland`,
`-v "$XDG_RUNTIME_DIR:$XDG_RUNTIME_DIR"` and `--device /dev/dri`. The container supplies build,
synthetic and host-portal evidence, not clean-account or native-host qualification; portal
permissions and manual checks still run in the real graphical session. VS Code's Dev Containers
extension can open `.devcontainer/`; on rootless Podman its root container user maps to the host
user and `runArgs` disable SELinux label separation. The container installs Kilo Code, passes the
host `kilo-code.new.*` settings and mounts the host global Kilo configuration (`~/.config/kilo`
including its `skills` link, `~/.kilo`, `~/.opencode`) plus `~/.local/share/kilo` and
`~/.local/state/kilo`, so global skills and Kilo sessions persist and are shared with the host. The
workspace keeps its host path inside the container so session project paths match.

Native targets are split explicitly: `deck-core` (`native/core/` value types, `SessionController`,
`TranscriptionQueue`, strokes and widget-independent rendering; plus `native/storage/`
`ProjectStore`, `SessionStore`, `GitMetadataProvider`, `SessionReader`, `ReportExporter`),
`deck-ipc` (`native/ipc/`, private local command protocol and `ShortcutManager`),
`deck-platform-windows` (`native/platform/windows/`, Windows only), `deck-capture`
(`native/capture/`), `deck-audio` (`native/audio/`), `deck-test-support` (`native/testsupport/`,
deterministic test pattern, `FakeCaptureBackend`, `fakeworker.py`), `deck-ui` (`native/ui/`),
`deck-cli` (`native/cli/`), `deck-startup` and `playtest-deck` (`native/app/`), `playtest-deck-cli`,
`playtest-deck-launcher` (`native/launcher/`), `playtest-deck-probe` (`native/probe/`, optional with
`-DDECK_BUILD_DEV_PROBE=OFF`) and the Qt Test executables under `native/tests/`. Shipping targets do
not link probe/test-support; `-DBUILD_TESTING=OFF` configure and build without Qt Test.
`native/deploy/` stages Windows portable/per-user and Linux AppDir/AppImage candidates
(`package-windows`/`package-linux` targets). The Windows package was staged and exercised from
temporary space/non-ASCII paths on the developer desktop and a disposable clean account (tray,
second launch, IPC, capture, audio/multimedia, packaged worker, relocation, safe shutdown, uninstall
data preservation and one-mechanism native startup enable/disable); WGC capture failed explicitly in
the alternate-credential clean logon session. The user waived the Windows interactive clean-account
sign-in requirement on 2026-12-29, so the recorded Windows developer-desktop and clean-account
evidence is accepted for Windows; Linux G3/startup and the remaining Windows physical device rows
are accepted known issues recorded in [KNOWN-ISSUES.md](KNOWN-ISSUES.md).

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/msvc2022_64
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Build output is under ignored `solution/`; the product is `solution/native/playtest-deck`
(`playtest-deck.exe` on Windows) and the CLI is `solution/native/playtest-deck-cli`. Keep the
selected Qt kit's `bin` directory on `PATH` for test executables and CTest unless the runtime is
deployed separately. On Windows, building `playtest-deck` and `playtest-deck-probe` runs Qt's
`windeployqt` beside the executable (`--debug` for Debug, `--release` otherwise, including the
offscreen platform plugin). The default CMake configure rejects Qt 6.9+; `-DDECK_ALLOW_NEWER_QT=ON`
allows explicitly unqualified development checks only.

Build the per-user Windows MSI installer after building the native targets. The packaged build
requires a private, versioned worker runtime staged from pinned dependencies (do not copy a
developer virtual environment):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\stage-worker-runtime.ps1 `
  -Destination solution\worker-runtime -SourceDir .
cmake --build --preset dev --target installer-windows
# or directly from a configured checkout:
powershell -NoProfile -ExecutionPolicy Bypass -File native\deploy\build-windows-msi.ps1
```

`package-windows` resolves `windeployqt` from `PATH` or from the Qt kit recorded in the CMake cache
(`Qt6CoreTools_DIR`, `Qt6_DIR` or `CMAKE_PREFIX_PATH`); if neither is available, run
`package-windows.ps1` with `-Windeployqt <path>` or add the Qt 6.8.x `bin` directory to `PATH`.
Packaging checks inputs and refuses unowned destinations before staging in a new build-tree
directory and swapping the finished output into place. The MSI is written to
`solution\PlaytestDeck-<version>-x64.msi` (or under `build\` when that is the build tree), which is
gitignored. It installs per-user to `%LOCALAPPDATA%\Programs\Playtest Deck` with a Start Menu
shortcut and includes `install-mirabox.ps1`, `worker.py`, the private worker runtime, model
manifest, speech fixture and the deployed Qt runtime; uninstall removes installed files and
preserves user data. The build script bootstraps WiX 5.0.2 into ignored `solution\tools\wix5` via
`dotnet` when missing and regenerates `solution\msi\PlaytestDeck.wxs`.

A Flatpak bundle can be built into the ignored `build/` folder:

```sh
native/deploy/build-flatpak.sh
flatpak install --user build/PlaytestDeck-x86_64.flatpak
flatpak run io.github.MrHands.PlaytestDeck
flatpak run --command=playtest-deck-cli io.github.MrHands.PlaytestDeck status
flatpak run --command=playtest-deck-worker io.github.MrHands.PlaytestDeck --download --model small
```

The Flatpak uses the `org.kde.Platform//6.8` runtime and bundles the worker Python wheels; model
download remains an explicit action. The bundle was built and smoke-checked in the dev container;
clean-account and Linux desktop qualification remains accepted known issue KI-3.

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
playtest-deck-cli report
playtest-deck-cli retry demo 2026-12-28-001 001
playtest-deck-cli dictate --draft draft-001 --field comments --position 4
```

Aliases `start-<project>`, `capture`, `love` and `end-test` are preserved. `report` exports
`REPORT.md` and `observations.jsonl` through the native local-command path without a browser, Node
or HTTP token. The native `Review sessions` window reads legacy schema 1/2 sessions read-only, edits
schema 3 text/media revisions, retries failed transcriptions and opens session folders.
`Diagnostics` includes **Generate MiraBox launchers**, which uses `LauncherGenerator` to write Linux
wrappers, icons and `buttons.tsv` with absolute relocatable paths and separate executable/argument
fields for every configured project under `<native data directory>/mirabox`. Regenerate after moving
an installation and assign MiraBox **Run program** keys manually (the Bug button now invokes Report
Bug, not the old spoken bug note). The native app resolves the packaged
`../share/playtest-deck/worker.py` and installed `worker-runtime` layout; explicitly trusted
overrides are `PLAYTEST_WORKER_PYTHON`/`PLAYTEST_WORKER` or a configured custom interpreter, and
unpackaged developer builds need `PLAYTEST_DEVELOPER_MODE=1`. Current-directory script, Python and
config discovery is not used in production. The packaged layout is staged; Linux clean-account G3
verification is accepted known issue KI-3. `ShortcutManager` reports unavailable/denied/conflicting
bindings visibly and the CLI remains usable when Wayland denies global shortcuts.

Run the probe with `--pattern` in a second process to display a deterministic changing target.
Select a window/display, specify a rectangle in **source pixels**, start sharing and capture with
the probe hidden. Save writes only the cropped frozen PNG and a metrics JSON sidecar to your chosen
location. Use a disposable folder outside legacy `playtests/`. Stop sharing releases the source.
Per-shot mode tears down the stream after every capture. No video is written.

`--smoke-test` runs ten synthetic captures and verifies a PNG/JSON save in an auto-cleaned temporary
directory. It is safe offscreen and does not enumerate desktop sources. `--smoke-wgc` exercises the
actual hidden probe with a generated Windows target and the same temporary save verification. Add
`--close-target`, `--resize-target` or `--minimize-target` for negative checks (expected exit 1, no
final image saved). `--verify-wgc` and `--verify-qt` are **interactive Windows desktop checks**, not
headless tests; they open a generated target, verify ten changing frames, corners and a known pixel
crop, then print JSON and exit. Add `--per-shot` for the cold-start comparison. They do not prove
physical consent, full-screen games or hardware behaviour. `--verify-wgc-display` and
`--verify-qt-display` exercise the display containing the generated target, validating its known
source-pixel location without saving the desktop. See [capture evidence](docs/capture-matrix.md) and
[known issues](KNOWN-ISSUES.md) for precise limitations, unqualified rows and the manual procedure,
and [migration status](docs/migration-status.md) for observed verification results.

Native style is configured in `.clang-format` and `.clang-tidy`: Allman braces, tabs, `.hpp`,
type-aligned pointers, system-before-local sorted includes, multiline call endings, and
`m_`/`s_`/`c_` names. Use clang-format 19+ with `--dry-run --Werror` on native `.cpp`/`.hpp` files;
run `clang-tidy -p solution <native-source.cpp>` in the matching compiler environment. The build
exports `compile_commands.json`. Dependency naming warnings are not project violations.

The native product is a tray-resident `QApplication` in the user's logged-in desktop session, with
one opt-in startup mechanism per installation. It is not a machine-wide daemon, does not capture or
activate a microphone before an explicit user action, and keeps legacy Node/web code runnable while
retirement is deferred (KI-10). Preserve probe timing measurements in the capture matrix as
historical migration evidence, not as current platform qualification.
