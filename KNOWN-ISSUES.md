# Known Issues

Known issues are accepted gaps in Playtest Deck's qualification or supported behaviour. They are not
passes and must never be claimed as verified support. Each issue has a stable `KI-#` identifier so
code, checklists and reports can refer to it.

On 2026-12-29 the user accepted the remaining Qt migration blockers as known issues, asked for this
record, and retired the migration plans. The supporting observations remain in
[docs/migration-status.md](docs/migration-status.md),
[docs/capture-matrix.md](docs/capture-matrix.md) and
[docs/qualification-checklist.md](docs/qualification-checklist.md). The original migration plan and
its continuation plan were removed after their work was completed or accepted here; their full text
stays in Git history.

Status values:

- **Open** - the gap is accepted and the affected row is unqualified.
- **Deferred** - the work is intentionally postponed to a separately authorized change.
- **Non-qualified** - a verification path failed and must not be used as a fallback.
- **Resolved** - evidence recorded for the scoped retirement or gap; kept for history.

## KI-1: Windows display changes, mixed DPI and runtime scale are unverified

- **Area:** Windows Windows Graphics Capture. **Status:** Open.
- **Observed evidence:** The tested Windows 10 build 19045 host has one 3840x2160 display at DPR
  1.5. Generated-target window/display checks, framed-window capture, source-loss rejection and
  exclusive-fullscreen game capture passed. A display unplug/reconnect during capture and mixed-DPI
  or runtime scale changes were never observed.
- **Impact:** Multi-display and runtime-scaling capture is unsupported and unqualified. Capture must
  keep rejecting unknown geometry instead of widening or substituting another source.
- **Verify on suitable hardware:** unplug and reconnect a display during capture, reselect
  explicitly, and change scale at runtime with mixed displays. Then update the checklist rows for
  KI-1 in `docs/qualification-checklist.md` and the capture matrix.

## KI-2: Physical microphone unplug, partial WAV retention and disconnect recovery are unverified

- **Area:** Audio input and transcription. **Status:** Open.
- **Observed evidence:** Selectable Windows microphones (Arctis 7X+, Logi C270) recorded mono 16 kHz
  16-bit PCM WAV with bounded levels, max-duration stop, pause/resume and unavailable-device
  rejection. Elevated software disable of the selected endpoint or USB composite device while
  recording did not detach the active stream from Qt's input list. `AudioRecorder` finalizes with a
  device-loss error and watches `QMediaDevices::audioInputsChanged`, but a true physical unplug,
  partial WAV retention and microphone-disconnect recovery in a session were not observed.
- **Impact:** Unplugging the active microphone is unqualified. Do not claim partial-take retention
  or recovery from physical device loss.
- **Verify on suitable hardware:** unplug the selected microphone during a recording, confirm the
  retained partial WAV and explicit loss error, then repeat a session after reconnect and record the
  recovery path.

## KI-3: Linux package G3 is unverified

- **Area:** Linux packaging and deployment. **Status:** Open.
- **Observed evidence:** On 2026-12-30 the Fedora 41 dev container (GCC 14.3.1, system Qt 6.8.3)
  configured and built the native tree and passed 13/13 offscreen CTest, including
  `deploy-linux-scripts`, `no-http-listener` and the audio/session/report/CLI contracts; the Linux
  package-script checks passed. `cmake --build --preset dev --target package-linux` staged AppDir
  version 0.2.0 with the product, CLI, `AppRun`, worker, requirements, model manifest, speech
  fixture, desktop entry, icon and owned marker, and no legacy web/token/Node files. A copy in a
  disposable path with spaces and non-ASCII characters ran `AppRun --tray` offscreen from isolated
  home/XDG directories; the staged CLI returned an accepted `status` response, and stopping left no
  project, worker or recording process. This used the dev-container Qt installation, not bundled Qt;
  `linuxdeploy` was unavailable, so no AppImage was produced. `native/deploy/build-flatpak.sh` built
  an 84 MiB `org.kde.Platform//6.8` bundle with flatpak-builder 1.4.4 and the Qt 6.8.3 SDK. It
  installed into disposable user/state directories and contained the product, CLI, worker wrapper,
  `worker.py`, `requirements.txt`, model manifest, speech fixture and bundled Python venv. The
  bundled runtime returned
  `{"ok": true, "fasterWhisper": "1.2.1", "av": "18.1.1", "python": "3.12.12"}`; a Flatpak `--tray`
  launch answered an accepted `playtest-deck-cli status`; and an offline probe with the bundled
  fixture and a temporary manifest-verified small model returned `ok: true` under
  `--unshare=network`. Repeating the probe with `--nofilesystem=home` failed at the model stage, so
  home access was required for the temporary model. Model download inside the sandbox failed DNS
  resolution even with `--share=network`; the model was fetched on the host into the disposable
  directory and hash-verified before the offline probe. No clean Linux account, real tray,
  audio/multimedia device or portal/PipeWire dependency was observed.
- **Impact:** Linux packaging is not claimed supported. The staged AppDir may depend on host Qt and
  desktop libraries; AppImage packaging, clean-account dependency validation, real tray/audio
  startup and portal/PipeWire behavior remain unverified.
- **Verify on a clean Linux account:** install the Flatpak bundle or produce the AppImage with
  `linuxdeploy`, launch on a clean Bazzite/Fedora account, and verify multimedia, portal/PipeWire,
  tray and IPC dependencies before treating a package as supported.

## KI-4: Linux opt-in startup (G4) is unverified

- **Area:** Linux startup integration. **Status:** Open.
- **Observed evidence:** `StartupManager` writes one mechanism per install (graphical-session
  systemd user unit preferred, XDG autostart alternative) and has unit coverage with disposable test
  roots for enable, disable, one-mechanism status and removal. A real graphical-session
  enable/disable, the sign-in event, one-mechanism-at-sign-in verification and the
  no-microphone-at-sign-in observation were not performed on Linux.
- **Impact:** Linux startup is implemented and unit-tested but unqualified in a live session.
- **Verify on a clean Linux account:** enable startup through Diagnostics, sign out and in, confirm
  exactly one mechanism and a hidden tray process with no project, worker or recording, then disable
  startup and confirm removal.

## KI-5: Linux final acceptance is unverified

- **Area:** Final acceptance playtest. **Status:** Open.
- **Observed evidence:** The Windows developer-desktop dry run with the staged package passed five
  ordered entries, resolving report links, 900x520 crop bounds and offline session reopen, and the
  physical MiraBox sequence passed with two committed entries. On Linux, G2 resolved against
  enabling production Wayland capture, so a five-entry Linux acceptance cannot run with real
  capture. Linux acceptance, offline restart and failure-recovery checks were not observed.
- **Impact:** No Linux acceptance pass is claimed. Linux use is limited to build, synthetic checks,
  legacy capture and the restricted display-only portal prototype until a qualifying capture path
  exists.
- **Verify:** after a supported Linux capture mode is implemented and authorized, run the original
  acceptance playtest on a clean Linux account with the staged package and record the results.

## KI-6: Wayland portal qualification limits

- **Area:** Wayland ScreenCast portal and PipeWire. **Status:** Open.
- **Observed evidence:** On Bazzite 45 KDE Plasma Wayland from the Fedora 41 Qt 6.8.3 container,
  persistent and per-shot display capture passed corner/crop checks at 100% and a confirmed 125%
  scale. Portal cancellation and external stop-sharing produced no frame and no explicit
  `CaptureStream::failed` signal within a 30 s timeout; `sourceTimeUs`/`sourceAgeUs` were `-1`;
  every per-shot, restart and process start prompted again with no restore token. Runtime scale
  changes during an active stream, mixed displays and display unplug/source loss were not observed
  on the single-display host.
- **Impact:** No Qt 6.8 portal mode satisfies source identity, source-pixel bounds under scaling,
  capture-native freshness, explicit cancellation/revocation errors and permission restoration.
  Production Wayland capture stays disabled; the restricted display-only prototype and fakes remain.
- **Verify:** a direct portal/PipeWire adapter or future Qt API must provide those controls and pass
  the Wayland checklist rows before production capture is enabled.

## KI-7: Windows external sharing revocation is unavailable

- **Area:** Windows Windows Graphics Capture permission lifecycle. **Status:** Open.
- **Observed evidence:** Windows 10 build 19045 exposed no taskbar or system control to revoke an
  active capture externally. Repeated per-shot release/restart, close and minimize checks reject
  visibly without widening, but OS-initiated revocation was not observed.
- **Impact:** External revocation is untested on this host. The yellow WGC capture border is the
  only sharing indicator observed.
- **Verify on a Windows version that exposes revocation:** revoke sharing during capture and confirm
  an explicit source-loss error with no widened or substituted image.

## KI-8: The Qt display capture comparison is non-qualified

- **Area:** Qt Multimedia display capture. **Status:** Non-qualified.
- **Observed evidence:** `--verify-qt-display` and `--verify-qt-display --per-shot` exited 1 on
  target-corner validation with Qt 6.8.3 on Windows. Window capture passed. The display path has no
  known native frame timestamp and reports source age `-1`.
- **Impact:** The Qt display path is unqualified and must never be used as a Windows Graphics
  Capture fallback. Only the tested native WGC window/display paths are supported on Windows.
- **Verify:** investigate the target-corner mismatch and source freshness before relying on this
  path; do not relabel existing WGC evidence.

## KI-9: Windows clean-account interactive capture and acceptance are unverified

- **Area:** Windows clean-account qualification. **Status:** Open, waived by user decision.
- **Observed evidence:** A disposable clean local account ran the packaged tray launch, second
  launch, CLI/IPC, Diagnostics worker resolution, multimedia device listing, real microphone
  dictation with packaged-worker transcription, launcher generation, safe shutdown and native
  startup enable/disable with one HKCU Run value. Windows Graphics Capture failed explicitly with
  `E_OUTOFMEMORY` in that alternate-credential logon session, while the developer interactive
  desktop captured the framed target and an exclusive-fullscreen game. The user explicitly waived
  the interactive clean-account sign-in requirement on 2026-12-29.
- **Impact:** Interactive clean-account capture and the five-entry acceptance were not observed in a
  clean logon session; the waiver is an accepted coverage gap, not a pass.
- **Verify:** if required later, repeat capture and acceptance in a true interactive clean-account
  session.

## KI-10: Legacy Node/web retirement

- **Area:** Legacy application retirement. **Status:** Resolved on 2026-12-30 under explicit user
  authorization.
- **Observed evidence:** The native Qt application is the sole implementation and installation path.
  `worker/worker.py` and `worker/requirements.txt` replace the moved worker files while preserving
  the installed `share/playtest-deck` contract; session fixtures moved to
  `native/testsupport/fixtures/sessions/` with schema-less, schema 1, schema 2 and future-schema
  coverage. Legacy `playtest/*.mjs`, web assets, token/dashboard, service, Node package metadata and
  the Node CI job were removed after the parity mapping and deletion-gate checks recorded in
  [docs/node-retirement-parity.md](docs/node-retirement-parity.md) and the qualification checklist;
  `prettier.config.js` remains only for optional Markdown documentation formatting.
  `ctest --preset dev --output-on-failure` including `no-http-listener` and deployment script checks
  passed on the native-only tree; the staged package contains no legacy web/token/HTTP assets.
- **Impact:** No legacy Node/web implementation remains. Historical migration evidence stays dated
  in the docs; legacy imported media remains read-only and is never rewritten.
- **Verify:** No separate legacy retirement remains. Keep the parity record and native-only checks
  as regression evidence for future package changes.

## KI-11: Fedora KDE desktop coverage is unavailable

- **Area:** Secondary Linux desktop. **Status:** Open.
- **Observed evidence:** No Fedora KDE desktop host was available. Wayland portal checks ran on the
  Bazzite 45 host from the Fedora 41 container, which does not qualify Fedora KDE as a desktop.
- **Impact:** Fedora KDE capture, packaging, startup and acceptance are unverified and unclaimed.
- **Verify:** repeat the Wayland checklist and package checks on a Fedora KDE desktop before
  claiming secondary Linux coverage.
