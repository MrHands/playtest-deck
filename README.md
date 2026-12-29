# Playtest Deck

Record a thought while playing, capture the exact frame that illustrates it, and leave the session
with a Markdown report. Use the local web deck, a MiraBox, or both. The recorder runs in your
logged-in desktop session on Linux or Windows. No Deck Redirect, Docker or Node packages required.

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

## MiraBox setup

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

| Top row                                           | Second row                     |
| ------------------------------------------------- | ------------------------------ |
| start-game (one start key per configured project) | bug (spoken bug)               |
| dictate (spoken observation)                      | love (spoken positive finding) |
| capture (screenshot)                              | bookmark (tagged screenshot)   |
| end-test (finish and queue remaining work)        | report (open Markdown locally) |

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

### Native capture probe (migration Phase 1)

The legacy recorder above remains the usable application. The new `native/` code is an isolated
C++20 / Qt 6.8.x Widgets capture experiment, not a replacement deck. It does not read configuration
or sessions, activate a microphone, install startup entries or run a control server.

Install a matching C++20 compiler, CMake 3.24+, Ninja, and Qt 6.8.x with Core, Gui, Widgets,
Multimedia, Concurrent and Test. On Windows run in an x64 MSVC 2022 developer terminal with a
Windows 10 SDK including C++/WinRT. Set `CMAKE_PREFIX_PATH` to your Qt kit; keep local paths out of
tracked presets. On Wayland use Qt's FFmpeg multimedia backend with PipeWire and the KDE ScreenCast
desktop portal available in the same graphical session.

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
`-v "$XDG_RUNTIME_DIR:$XDG_RUNTIME_DIR"` and `--device /dev/dri`. The container supplies build and
synthetic evidence, not desktop capture qualification; portal permissions and manual checks still
run in the real graphical session. VS Code's Dev Containers extension can open `.devcontainer/`; on
rootless Podman its root container user maps to the host user and `runArgs` disable SELinux label
separation. The container installs Kilo Code, passes the host `kilo-code.new.*` settings and mounts
the host `~/.config/kilo` directory and `~/.local/share/kilo/auth.json`.

The native code is split into explicit projects: `deck-core` (`native/core/`), `deck-test-support`
(`native/testsupport/`), `deck-platform-windows` (`native/platform/windows/`, Windows only),
`deck-capture` (`native/capture/`), `playtest-deck-probe` (`native/probe/`) and `capture-tests`
(`native/tests/`). `native/CMakeLists.txt` only orders `add_subdirectory()` calls; each project
lists its own headers, sources, include paths and dependencies. `deck-capture` privately links
`deck-test-support` for synthetic mode until a later phase removes that prototype path. Use
`-DBUILD_TESTING=OFF` to configure and build the probe without Qt Test.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Build output is under ignored `solution/`. With Ninja, run `solution/native/playtest-deck-probe`
(append `.exe` on Windows). The test executable is `solution/native/capture-tests`. On Windows,
building `playtest-deck-probe` runs Qt's `windeployqt` automatically beside the executable
(`--debug` for Debug configurations, `--release` otherwise, including the offscreen platform
plugin), so the probe runs without adding Qt to `PATH`. Keep the selected Qt kit's `bin` directory
on `PATH` for `capture-tests` or CTest unless its runtime is deployed separately. Set
`QT_MEDIA_BACKEND=ffmpeg` for the multimedia comparison path. The default CMake configure rejects Qt
6.9+; `-DDECK_ALLOW_NEWER_QT=ON` allows explicitly unqualified development checks only.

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
source-pixel location without saving the desktop. See [capture evidence](docs/capture-matrix.md) for
precise limitations, pending platform checks and the manual procedure, and
[migration status](docs/migration-status.md) for observed verification results.

Native style is configured in `.clang-format` and `.clang-tidy`: Allman braces, tabs, `.hpp`,
type-aligned pointers, system-before-local sorted includes, multiline call endings, and
`m_`/`s_`/`c_` names. Use clang-format 19+ with `--dry-run --Werror` on native `.cpp`/`.hpp` files;
run `clang-tidy -p solution <native-source.cpp>` in the matching compiler environment. The build
exports `compile_commands.json`. Dependency naming warnings are not project violations.

The eventual background application will be a tray-resident `QApplication` in the user's logged-in
desktop session, with one opt-in startup mechanism per installation. It will not be a machine-wide
daemon and will not capture before sign-in. Startup and tray behaviour are later migration phases.
