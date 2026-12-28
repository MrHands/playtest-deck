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
