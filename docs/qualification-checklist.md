# Manual Qualification Checklist

CI runs synthetic/offscreen tests only. The following checks require a real desktop session,
hardware, user interaction or separate authorization. A checked row was observed; `[~]` marks an
accepted known issue (`KI-#`) recorded in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) and is not a pass.
Never mark a row passed from headless or fake-device output. Historical execution records live in
Git history. Wayland portal checks on the Bazzite host resolved G2 against enabling production
capture; remaining Linux rows are known issues, not pending work.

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
  external capture revocation, Linux final acceptance and legacy retirement are accepted known
  issues KI-2, KI-7, KI-5 and KI-10; legacy code was not removed.
