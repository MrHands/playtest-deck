# Manual Qualification Checklist

CI runs synthetic/offscreen tests only. The following checks require a real desktop session,
hardware, user interaction or separate authorization. A checked row was observed; `[~]` marks an
accepted known issue (`KI-#`) recorded in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) and is not a pass.
Never mark a row passed from headless or fake-device output. Historical execution records live in
Git history. Wayland portal checks on the Bazzite host resolved G2 against enabling production
capture; remaining Linux rows are known issues or the checks listed in the Linux release checks
plan.

## Capture evidence (Windows, Qt 6.8.x)

- [x] Observe the OS sharing indicator while WGC is active and count ten changing frames. Observed
      2026-12-29 on Windows 10 19045: bright yellow WGC capture border around the generated target
      during `--smoke-wgc`; ten changing frames, hidden probe and PNG/JSON round trip passed. No
      consent dialog or taskbar sharing control; this used the generated target, not the interactive
      probe controls.
- [x] Cancel a capture request and verify no image is saved. Cancelled the real product
      `Choose capture source` dialog on 2026-12-29; session stayed at zero observations and no
      screenshot file was written.
- [~] Revoke sharing externally and verify explicit source loss without widening. Close/minimize
  negative checks reject without widening; a second 2026-12-29 check confirmed Windows 10 19045
  still exposes no taskbar sharing-revocation control, so external revocation is unavailable on this
  host. Accepted known issue KI-7.
- [x] Exercise an exclusive-fullscreen game target (not a generated Qt fullscreen window). Observed
      2026-12-29 on Windows: Unity game FISH FEAR ME launched with
      `-screen-fullscreen 1 -window-mode exclusive -screen-width 1920 -screen-height 1080` (full
      monitor, WS_POPUP); product saved-boundary WGC capture saved a 3840x2160 PNG with the game
      visible and the probe/dialog excluded.
- [~] Unplug a display during capture and reselect after reconnect. Single-display host; not
  observed. Accepted known issue KI-1.
- [~] Check mixed-DPI and scale changes and restart/re-prompt behavior. DPR 1.5, repeated process
  starts and saved-boundary reuse after restart/offline reopen passed; WGC has no consent prompt.
  Mixed-display and runtime scale-change checks were not observed on this host. Accepted known issue
  KI-1.
- [x] Keep the failed Qt display comparison recorded as non-qualified, never as a fallback.
      `--verify-qt-display` and `--verify-qt-display --per-shot` exited 1 on target-corner
      validation on 2026-12-29.

## Wayland / Bazzite / Fedora qualification (gate G2)

- [x] Record the Qt 6.8 portal's display-only selection, absent restore-token API and unknown native
      frame age. Observed 2026-12-29 on the Bazzite 45 KDE Plasma Wayland host from the Fedora 41
      container with Qt 6.8.3: portal display-only selection (`types=1`, `multiple=false`,
      `persist_mode=0`), `setScreen()` does not identify the display, `sourceTimeUs`/`sourceAgeUs`
      were `-1`, and every per-shot/restart/process start prompted again with no restore token.
      Selecting eDP-1/Screen 1 worked; selecting `Share virtual screen` failed with
      `Failed to open pipewire remote file descriptor`.
- [x] Decide and record a tested portal/PipeWire mode for source identity, source-pixel boundaries,
      freshness, permission release and restoration before enabling production Wayland capture. G2
      decision 2026-12-29: no tested Qt 6.8 portal mode qualifies; production Wayland capture
      remains disabled and the restricted display-only prototype/fakes remain. Evidence is in
      `docs/capture-matrix.md`.
- [x] Observe persistent ten changing frames, known source-pixel corner/crop checks, per-shot
      re-prompts, release/restart and scaling on the available Wayland desktop. Persistent ten
      1920x1080 frames and three per-shot prompts passed corner/crop checks at 100%; a confirmed
      125% capture (logical 1536x864 DPR 2, portal 1920x1080) passed too. Release/restart prompted
      again and passed. This used a temporary `CaptureStream`/`FrameBuffer` harness, not the probe
      UI or hidden-probe path.
- [x] Observe portal cancellation and external stop-sharing. Cancelling the portal dialog produced
      no frame and no `CaptureStream::failed` signal within 30 s; stopping KDE sharing after one
      frame produced no `CaptureStream::failed` signal within timeout. Both are unqualified.
- [~] Verify runtime scale changes, mixed displays, display unplug/source loss and clean-account
  PipeWire, portal, tray and IPC dependencies on Bazzite. Single-display host; clean Bazzite account
  and runtime geometry/scale changes were not observed. Accepted known issues KI-3, KI-5 and KI-6.

## Audio and transcription

- [~] Validate a selectable real microphone, bounded level updates, max-duration stop, pause/resume,
  device loss and partial WAV retention on each available platform. Observed 2026-12-29 on Windows
  with Arctis 7X+ and Logi C270 devices: selectable device recording, bounded level updates (all
  within 0-1, C270 non-zero), mono 16 kHz 16-bit PCM WAV, 2 s max-duration stop, pause/resume
  excluded paused time, and explicit unavailable-device rejection. With elevated access, disabling
  the selected audio endpoint or USB composite device while recording did not detach the active
  endpoint/stream (Qt kept the endpoint listed and the wait completed a full 60 s WAV); disabling
  the USB device while idle did drop it from Qt's input list. Added
  `QMediaDevices::audioInputsChanged` monitoring to finalize with a device-loss error, but true
  physical-unplug partial WAV retention and disconnect recovery were not observed. Accepted known
  issue KI-2.
- [x] Validate an already-available local model offline through the retained worker; confirm no
      automatic model download and explicit timeout/cancel/retry behavior. The small Whisper model
      was explicitly downloaded to a disposable cache under G4 authorization and transcribed a
      speech WAV offline through the worker and `WorkerAdapter` with explicit segments; empty cache
      failed offline without downloading; timeout, cancel, retry and retained failed-take audio were
      observed.

## CLI, launchers and shortcuts

- [x] Invoke CLI/launchers from another working directory and from paths with spaces/non-ASCII.
      Observed with Windows CLI, packaged CLI and generated wrappers; fixed `worker.py` UTF-8 stdin
      handling for non-ASCII audio paths.
- [x] Verify repeated transport retries keep the request id while distinct presses stay serialized.
      Repeated `press-a` returned stale without changing recording; distinct `press-b` stopped and
      committed the entry.
- [x] Verify capture commands do not steal focus while Show and Report Bug deliberately can.
      Foreground checks: screenshot left the target focused; show and bug moved focus to Playtest
      Deck and the Report bug dialog.
- [x] Test denied/unavailable global shortcut bindings and confirm the CLI remains usable. An
      externally held hotkey produced the already-registered/denied error and an unsupported
      sequence produced the modifier/key error; CLI status still succeeded.
- [x] Run the physical MiraBox sequence with a configured project and record device results.
      Observed 2026-12-29 on the real MBox-N4E device (`VID_5548&PID_1008`, StreamDock "Device is
      Connected"): a dedicated native "Playtest Deck" StreamDock profile mapped the top row to the
      staged package's no-console launcher — green Start (`start demo`), pink Talk (`dictate`), blue
      Shot (`capture`), orange End (`end-test`) and Report. Physical presses of Start → Talk → Shot
      → Shot → Talk → Shot → End produced exactly two committed entries: entry 001 with two 962x586
      screenshots and a real microphone dictation transcript ("Hello, I am talking now, I'm pressing
      the blue shot button, I'm reading a little bit, I'm pressing the blue shot button again, I'm
      reading a little bit, I'm stopping..."), and standalone entry 002 with one screenshot. Session
      completed with 0 failures and 0 pending jobs; REPORT.md had four links, all resolving; no
      cancelled media remained. The prior Pronz active profile was restored after the test; the
      Playtest Deck profile remains installed.

## Startup, packaging and acceptance (gates G3, G4)

- [~] Stage and test the Windows portable/per-user package and the Linux AppDir/AppImage candidate
  on clean accounts; record G3 before treating a package as supported. On 2026-12-29 a clean
  disposable local account (no existing Playtest Deck data) ran the staged package from a
  space/non-ASCII path: tray launch without console, second launch activating the owner, CLI/ IPC,
  Diagnostics worker-script resolution and dependency check, real microphone dictation with
  packaged-worker transcription, launcher generation and safe shutdown passed. WGC capture in that
  alternate-credential logon session failed explicitly with E_OUTOFMEMORY
  (`Windows Graphics Capture could not start...`) and the app stayed alive; WGC capture including an
  exclusive-fullscreen game passed on the developer desktop. True interactive clean-account
  capture/acceptance is accepted known issue KI-9; the disposable account and shared test data were
  removed after the checks. On 2026-12-29 the user explicitly waived the Windows interactive
  clean-account sign-in requirement; the recorded developer- desktop and alternate-credential
  clean-account evidence is accepted for Windows (KI-9). The Linux AppDir/AppImage G3 check and
  AppImage production were not completed; accepted known issue KI-3.
- [x] With G4 authorization (granted; elevated Windows shell used), verify opt-in/disable startup,
      one mechanism per install, no microphone activation at sign-in, upgrade/relocation, safe
      shutdown and uninstall preserving data. The active legacy `Playtest Recorder` task was
      disabled. On the clean account, Diagnostics enabled startup (single HKCU Run value
      `PlaytestDeck` with `--tray`, no Startup-folder item), the stored command launched a hidden
      tray app with no project, worker or recording, and Diagnostics disabled startup removing the
      value; second launch, relocation, safe shutdown and uninstall data preservation were observed.
      The user waived the literal Windows interactive clean-account sign-in event on 2026-12-29
      (KI-9); live Linux systemd/XDG startup is accepted known issue KI-4.
- [x] Disable the legacy recorder before native opt-in startup and regenerate native bindings.
      Observed 2026-12-29: the elevated shell disabled the `Playtest Recorder` task (Ready to
      Disabled); native bindings were regenerated through Diagnostics for developer, relocated and
      clean-account package paths, and native startup was enabled/disabled with one mechanism on the
      clean account.
- [~] Run the original final acceptance playtest, restart offline and repeat device/capture/worker
  failures; remove legacy web/Node code only after semantic parity and these observations pass. The
  user waived the Windows clean-account interactive sign-in requirement on 2026-12-29. A
  developer-desktop dry run with the staged package passed the five ordered entries (two-image note,
  standalone image, annotated image with undo/redraw/save plus cancelled shot, two-segment
  interrupted/resumed note, bug with image/comment/dictation take), all report links resolved,
  images were 900x520 crop bounds, no cancelled 004 file remained, and offline restart reopened the
  completed session; the physical MiraBox sequence also passed. Microphone-disconnect recovery,
  external capture revocation, Linux final acceptance and legacy retirement were accepted known
  issues KI-2, KI-7, KI-5 and KI-10 on 2026-12-29; legacy code was not yet removed at that date.
- [x] Retire the legacy Node/web production path under the separately authorized KI-10 scope
      (2026-12-30). `worker.py`/`requirements.txt` moved to `worker/`, legacy fixtures moved to
      `native/testsupport/fixtures/sessions/` with schema-less/1/2/future-schema coverage, legacy
      `playtest`/`web`/Node/token/service files removed, and `README`, `AGENTS.md`, KI-10, migration
      status and evidence updated. Parity mapping and deletion-gate commands are in
      [node retirement parity](node-retirement-parity.md) and Milestone 4 below;
      `prettier.config.js` remains only for optional Markdown documentation formatting.

## Release readiness evidence

Synthetic build and test evidence only. Nothing in these tables qualifies desktop capture, physical
hardware, clean-account installation or publication. Accepted gaps above stay in force.

### Milestone 1 · Release and save paths (2026-12-30)

| Check                                   | Build / OS                                            | Command                                                                                                                      | Observed result                                                                                                                                                                                                                                                                                     | Remaining manual checks                                                                                                                                  |
| --------------------------------------- | ----------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pre-fix failing-save regression         | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022       | `session-tests finalizeSaveFailureKeepsRecoverableState bugDraftSaveFailureDoesNotClaimSuccess`                              | Both failed before the fix: end-session returned accepted with `Complete` in memory, duplicate save-failure notifications; bug save claimed success and added an observation while writes were failing.                                                                                             | None; regression retained.                                                                                                                               |
| Post-fix persistence and shutdown tests | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022       | `ctest --preset dev --output-on-failure` (11 tests)                                                                          | 11/11 passed, including failure injection, retry save/reload, media/text rollback, delayed-writer shutdown timeout and restart recovery.                                                                                                                                                            | Manual GUI walkthrough of Retry Save and quit timeout remains part of release-candidate acceptance.                                                      |
| Version and staging                     | dev preset, Windows 10 x64, Qt 6.8.3                  | `cmake --build --preset dev --target package-windows` then `installer-windows`; Windows Installer COM `ProductVersion` query | Native manifest and package manifest report 0.1.2; `PlaytestDeck-0.1.2-x64.msi` ProductVersion is 0.1.2 (higher than local 0.1.1 MSI). Pre-fix script without package metadata produced 0.0.0.                                                                                                      | Confirm highest actually distributed MSI inventory and run an upgrade from the prior distribution on a disposable account; no real install was run here. |
| Packaging script safety                 | dev preset, Windows 10 x64; Git Bash on the same host | `deploy-windows-scripts` CTest and `test-package-linux.sh` under Git Bash                                                    | Windows checks passed: clean package without package.json, spaces in paths, owned replacement, unowned destination with sentinel preserved, missing inputs, invalid/short versions, source-root refusal, missing manifest, explicit version. Linux script checks passed under Git Bash (20 checks). | Linux native configure/build and real `package-linux` output were not run on Linux; see `plans/linux-release-checks-plan.md`.                            |

### Milestone 2 · Project management (2026-12-30)

| Check                            | Build / OS                                      | Command                                    | Observed result                                                                                                                                                                                                                                                                                                                                                                                                        | Remaining manual checks                                                                                              |
| -------------------------------- | ----------------------------------------------- | ------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| Storage, controller and UI tests | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022 | `ctest --preset dev --output-on-failure`   | 12/12 passed. New coverage: empty → create → start → blocked delete → end → rename → restart → delete last → review history, duplicate/reserved/retired IDs, Unicode labels, two independent boundaries, unknown compatible settings preserved, failed config write rollback, retained prompt on transcription retry, stale CLI start, launcher manifest stale-key pruning, offscreen editor/empty-state dialog tests. | Physical hardware start while the project dialog is open and full GUI delete confirmation walkthrough remain manual. |
| Main-window and import behavior  | source inspection plus `project-ui`             | offscreen `project-tests`; `instance-core` | Empty state exposes Create your first project and Import existing configuration while Review stays enabled; Start and project editing stay disabled without a selection; missing config creates an empty project map; malformed config offers choose-file or backup-and-recover without overwriting the original; legacy import resolves paths and keeps legacy output read-only.                                      | Clean-account import from a real legacy config and existing Demo migration with retained recordings remain manual.   |

### Milestone 3 · Local transcription setup (2026-12-30)

| Check                                         | Build / OS                                           | Command                                                                                                                                                     | Observed result                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | Remaining manual checks                                                                                                                                                  |
| --------------------------------------------- | ---------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Runtime, model and setup tests                | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022      | `ctest --preset dev --output-on-failure` (`audio-core`, `project-ui`, `instance-core`)                                                                      | `audio-core` 12/12 and `project-ui` 6/6 passed. Covers decoy working-directory isolation, installed/custom/override/legacy runtime resolution, tiny-manifest install/verify/import/damaged/cancel/disk-space/existing-cache checks, model-absent → installing → model-present → verifying → ready, wrong compute type, probe failure stages, timeout, damaged file recovery, cancelled install, Diagnostics runtime states/expandable redacted details, and Settings panel Verify offline → Ready. Restore-installation coverage verifies damaged-cache detection with accurate size-mismatch diagnostics, Settings button text, Diagnostics restore action, verified reinstall and automatic offline re-verification. | Read-only install folder, switching models while jobs drain, and first real transcription after closing Settings without restart remain manual or source-inspected only. |
| Real package runtime and offline speech probe | staged Windows package 0.1.2, embedded Python 3.12.7 | `stage-worker-runtime.ps1`, `package-windows`, then packaged `python.exe worker.py --mode runtime` and `--mode probe` from an unrelated temporary directory | Runtime staged as `1-python3.12.7` with faster-whisper 1.2.1 and av 18.1.1; relocated runtime reported `ok: true`. Actual Whisper small manifest files downloaded to a temporary disposable cache verified against all SHA256 values; packaged offline probe with `transcription-check.wav`, known language `en` and expected phrase passed (`ok: true`, text "The quick brown fox jumps over the lazy dog.").                                                                                                                                                                                                                                                                                                         | Clean-account walkthrough without Python/Node, GUI consent/cancel/import flows, 1366×768 at 150% scaling, network-off restart and package install remain manual.         |

### Milestone 4 · Node retirement (2026-12-30)

| Check                                                 | Build / OS                                                       | Command                                                                                                                                                                                             | Observed result                                                                                                                                                                                                                                                                                                                                                                                                 | Remaining manual checks                                                                                |
| ----------------------------------------------------- | ---------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| Native-only build, parity fixtures and package checks | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022                  | `cmake --preset dev`; `cmake --build --preset dev --parallel 1`; `ctest --preset dev --output-on-failure`; `bash native/deploy/test-package-linux.sh` under Git Bash                                | 13/13 CTest tests passed, including `report-core` with fixtures at `native/testsupport/fixtures/sessions` (schema-less, schema 1, schema 2 saved/pending/failed, future-schema rejection and fixture snapshot immutability), `no-http-listener` source/package check and `deploy-windows-scripts`; Linux packaging script checks passed with no legacy web/token/HTTP files or native HTTP listener references. | Linux host checks remain planned in `plans/linux-release-checks-plan.md`.                              |
| Clean native-only tree and real package               | clean copy of tracked/nonignored files, Windows 10 x64, Qt 6.8.3 | same configure/build/ctest commands from a clean temporary tree without `package.json`, `node_modules`, ignored config or checkout history; `cmake --build --preset dev --target installer-windows` | Clean tree configured, built and passed 13/13 CTest tests. `package-windows`/`installer-windows` staged the moved `worker/` layout and built `PlaytestDeck-0.1.2-x64.msi` (133,702,136 bytes); staged package inspection found no legacy web, token, HTTP or service files and retained worker runtime, model manifest and fixture.                                                                             | Clean-account MSI install/upgrade/uninstall and release-candidate walkthrough remain user-host checks. |

### Milestone 5 · Artifact qualification (code and local checks, 2026-12-30)

| Check                             | Build / OS                                      | Command                                                                                                                                      | Observed result                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | Remaining manual checks                                                                                                                                                                                                                    |
| --------------------------------- | ----------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Repository build contract         | dev preset, Windows 10 x64, Qt 6.8.3, MSVC 2022 | `cmake --preset dev -DCMAKE_PREFIX_PATH=<Qt 6.8.3>`; `cmake --build --preset dev --parallel 1`; `ctest --preset dev --output-on-failure`     | Build succeeded and 12/12 CTest tests passed.                                                                                                                                                                                                                                                                                                                                                                                                                                               | Linux native build on a Linux host and Flatpak verification remain unrun.                                                                                                                                                                  |
| Windows artifact and CI additions | dev preset, Windows 10 x64                      | `cmake --build --preset dev --target installer-windows`; COM `ProductVersion` query; launcher invalid-command smoke; relocated package check | `PlaytestDeck-0.1.2-x64.msi` built (133,702,136 bytes) with ProductVersion 0.1.2; staged launcher returned exit 2 for an invalid command; relocated package runtime returned `ok: true` and bundled speech fixture was accessible. `.github/workflows/test.yml` now stages the runtime with the moved `worker/` layout, builds/inspects the MSI, checks relocated worker/fixture/launcher, stages Linux package contents, and uploads unsigned test artifacts; the Node CI job was removed. | Remote GitHub Actions execution, clean-account MSI install/upgrade/uninstall, release-candidate walkthrough in section 5 and physical MiraBox checks remain manual. Milestone 4 Node retirement is complete under KI-10 (see Milestone 4). |

### Linux release checks (2026-12-30)

Executed in the Fedora 41 dev container with GCC 14.3.1 and system Qt 6.8.3 (`Qt6Core 6.8.3`,
`qmake6 -query QT_VERSION` 6.8.3) on host kernel `7.3.6-ogc4.1.fc45.x86_64`; no graphical session
was available. Disposable home, XDG and model/cache directories were used, and no real session was
opened.

| Check                                  | Build / OS                                                                                      | Command                                                                                                                                                                                                                                                                                                        | Observed result                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | Remaining manual checks                                                                                                                |
| -------------------------------------- | ----------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| Linux build and synthetic tests        | dev preset, Fedora 41 container, GCC 14.3.1, Qt 6.8.3                                           | `cmake --preset dev -DCMAKE_PREFIX_PATH=/usr`; `cmake --build --preset dev --parallel 1`; `ctest --preset dev --output-on-failure`                                                                                                                                                                             | Configure and build passed. CTest passed 13/13 including `capture-core`, `session-core`, `instance-core`, `capture-boundary`, `audio-core`, `drawing-core`, `bug-core`, `cli-core`, `report-core`, `no-http-listener`, `project-ui`, `probe-synthetic` and `deploy-linux-scripts`.                                                                                                                                                                                                                                                                       | None for the synthetic contract.                                                                                                       |
| Packaging scripts and native-only tree | same host and toolchain                                                                         | `bash native/deploy/test-package-linux.sh`; source-tree inspection for legacy `web/`, `playtest/*.mjs`, `package.json`, tokens and HTTP listeners                                                                                                                                                              | All package-script checks passed (clean package without `package.json`, owned replacement, unowned destination refusal, missing inputs, invalid/short versions, source-root refusal, missing native manifest, explicit version, no legacy package files, no HTTP listener/token source). The native tree contains no active Node/web implementation or token setup; remaining `package.json`/token strings are only negative checks in test scripts and CMake.                                                                                           | None for the script checks.                                                                                                            |
| AppDir stage and offscreen IPC         | same host and toolchain                                                                         | `cmake --build --preset dev --target package-linux`; copied AppDir to a path with spaces and non-ASCII characters; `AppRun --tray` offscreen with disposable HOME/XDG dirs; staged `playtest-deck-cli status`; stop process tree                                                                               | AppDir version 0.2.0 matches `solution/native/playtest-deck-manifest.json` and `.playtest-deck-package`; staged files include product, CLI, `AppRun`, worker, requirements, model manifest, speech fixture, desktop entry, icon and marker, with no legacy files. The copied bundle stayed alive under `--tray`, the staged CLI returned an accepted `status` response over private IPC, and stopping left no project, worker or recording process. `linuxdeploy` was unavailable, so no AppImage was produced.                                          | Real tray/desktop startup, clean-account dependency validation and AppImage production remain unobserved (KI-3).                       |
| Flatpak build, install and contents    | same host; flatpak-builder 1.4.4, Flatpak 1.16.1, `org.kde.Platform`/`org.kde.Sdk` 6.8 (system) | `native/deploy/build-flatpak.sh <disposable-output-dir>`; `flatpak --user install --bundle` with disposable HOME/XDG/state; inspect installed `/app`                                                                                                                                                           | Built `PlaytestDeck-x86_64.flatpak` (84 MiB) against the Qt 6.8.3 KDE SDK. The bundle installed into disposable user/state directories. Installed contents include `playtest-deck`, `playtest-deck-cli`, `playtest-deck-worker`, `worker.py`, `requirements.txt`, model manifest, speech fixture, desktop entry/icon and the bundled Python venv.                                                                                                                                                                                                        | Clean-account install, portal/PipeWire, real tray and audio/multimedia device startup remain unobserved (KI-3/KI-6).                   |
| Flatpak runtime and offline probe      | same Flatpak bundle; bundled Python 3.12.12 in the sandbox                                      | `flatpak run --command=playtest-deck-worker io.github.MrHands.PlaytestDeck --mode runtime`; `--mode probe --unshare=network` with the bundled fixture, CPU/int8/4-thread/auto settings and a temporary model directory whose four files matched the manifest SHA-256 values; repeat with `--nofilesystem=home` | Runtime mode returned `{"ok": true, "fasterWhisper": "1.2.1", "av": "18.1.1", "python": "3.12.12"}`. The offline probe returned `{"ok": true, "text": "The quick brown fox jumps over the lazy dog.", "language": "en"}`. The negative `--nofilesystem=home` probe failed at the model stage, so home access was required to reach the temporary model. Model download inside the sandbox failed DNS resolution even with `--share=network`; the model was fetched on the host into the disposable directory and hash-verified before the offline probe. | Real desktop model/device setup, finish-argument permission decision, portal/PipeWire and audio startup remain unobserved (KI-3/KI-6). |
| Flatpak CLI IPC                        | same Flatpak bundle                                                                             | Launch `io.github.MrHands.PlaytestDeck --tray` with `QT_QPA_PLATFORM=offscreen` in disposable dirs; run `flatpak run --command=playtest-deck-cli ... status`; stop the app                                                                                                                                     | The app stayed alive and the Flatpak command wrapper returned an accepted `status` response (`projects: []`, `pending: 0`, no active session) over private IPC.                                                                                                                                                                                                                                                                                                                                                                                          | Real tray process, session startup and desktop integration remain unobserved (KI-3/KI-4).                                              |
| Live Linux startup and sign-in         | not observed                                                                                    | —                                                                                                                                                                                                                                                                                                              | No disposable graphical session or clean Linux account was available. Diagnostics startup enable/disable, one-mechanism-at-sign-in and the no-project/worker/recording/microphone observation were not performed.                                                                                                                                                                                                                                                                                                                                        | Required before closing KI-4; see `plans/linux-release-checks-plan.md`.                                                                |
| Wayland capture and Fedora KDE         | not observed                                                                                    | —                                                                                                                                                                                                                                                                                                              | Production Wayland capture remains disabled under G2 and no fallback was exercised. No Fedora KDE desktop was available; KI-6 and KI-11 remain unchanged, and Linux final acceptance (KI-5) cannot be claimed without a supported production capture mode.                                                                                                                                                                                                                                                                                               | Required on a disposable Wayland desktop and a Fedora KDE host before changing KI-5/KI-6/KI-11.                                        |

## Project and capture-area controls (2027-01-01)

Synthetic and source-inspection evidence only. No interactive desktop session was observed for this
change; the manual rows below are unqualified until tested on a real desktop.

- **Original-denial fixture:** `SessionTest::projectConflictAllowsSettingsAfterOrphanedRestart`
  creates a completed `ssrd/2026-12-27-001` session with a leftover pending Git job `job-0001`, a
  newer empty completed session `ssrd/2026-12-28-001`, and another project with its own pending job,
  then reloads the temporary store. Both observation counters are zero. Before this change the
  project-dependency scan vetoed every save; after the change rename, boundary replace and clear
  succeed, the old session file bytes remain unchanged, the orphaned Git record is shown as
  `orphaned` in `projectActivity()`, and deletion stays blocked and names the Git job/session.
- **Guards:** edit metadata and boundary settings use `SessionController::projectConflict` with
  separate actions; a live session snapshots prompt and Git folder, so edits apply to the next
  session. Boundary writes carry a generation and commit transactionally through
  `ProjectStore::updateBoundary`/`clearBoundary`; stale generations are rejected. Capture commands
  are rejected with a 409 message while a capture-area selection is active, while toggling a note
  stop remains accepted. Project deletion still rejects active sessions, drafts, recovery, the open
  image editor and any pending job record, including an orphaned one.
- **Synthetic coverage:** `session-core` covers the orphaned-record fixture, live Git callback,
  transcription/draft protection, stale-generation rejection and capture-command blocking;
  `capture-boundary` covers configuration preselect, preview/commit, cancel, commit failure,
  missing source, timeout, stale callbacks, serialization and first-shot boundary commits;
  `project-ui` covers direct edit, manager preselection with duplicate labels, no-op saves, the area
  summary/tooltip, clear, disabled capture capability and Retry after a failed boundary write.
  `ctest --preset dev --output-on-failure` passed 13/13 on 2027-01-01.

- [ ] On Windows at 1366 × 768 with 150% scaling, select a Firefox game window with **Set capture
      area…** before starting, start a note, take one shot, use **Change capture area…**, take
      another shot and stop. Confirm both images belong to one transcript and keep their respective
      crops.
- [ ] Outside a session, use **Edit project…** once and **Manage projects…** once; confirm the
      editor opens for the selected project, the manager highlights it, Cancel changes nothing and
      Save updates the displayed label without changing IDs or the saved capture area.
- [ ] During transcription, edit the project and clear the area. Confirm **Notes processing** stays
      accurate, the next screenshot asks for an area, and a fresh session uses the new prompt and
      Git folder.
- [ ] Cancel the capture-area preview with Escape, Cancel and a lost/rejected source; confirm the
      previous area remains, no screenshot/report entry is written and sharing stops. Confirm
      capture commands from MiraBox/CLI show clear feedback during selection and that Stop
      recording still works.
- [ ] Repeat area setup and one capture through a physical MiraBox. Confirm the saved summary
      remains visible while camera sharing is off.
