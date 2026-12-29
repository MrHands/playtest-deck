# QT MIGRATION CONTINUATION PLAN

## Scope

This plan owns the remaining continuation work for
[PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md), which remains the
product and behaviour specification, including its bug/microphone contract and final acceptance
playtest. Continuation sections 2-9 are implemented and committed (`d9ff771`) beside the runnable
legacy Node/web application; `docs/migration-status.md` and `docs/capture-matrix.md` record the
observed evidence, and `docs/qualification-checklist.md` lists the remaining manual checks.

Read [DEVELOPER INSTRUCTIONS](AGENTS.md), [QT MIGRATION STATUS](docs/migration-status.md),
[CAPTURE EVIDENCE MATRIX](docs/capture-matrix.md) and `README.md` before continuing. Keep the
Node/web application runnable and the legacy recorder untouched until the final acceptance playtest
and parity/retirement gate pass. Keep Widgets out of core logic, all data local, microphone
activation explicit, and every capture bounded to its authorized source before any file is written.
Do not install system components, change login settings, publish or claim pending platform support
without the required authorization and observed evidence. Preserve unrelated edits and recordings
throughout.

**Progress:** Sections 2-9 are implemented with synthetic/offscreen tests and staging/CI code. Qt
6.8.3 Windows automated generated-target capture checks, 10/10 CTest targets and 12/12 legacy Node
tests pass. Gate check 2026-12-29 in the Fedora 41 container: no Windows desktop, clean account or
physical hardware was available, so no remaining manual step could run; G2/G3 remain open, G4
installation/startup/model-acquisition authorization was granted by the user, and the Windows
execution handoff is [docs/windows-handoff.md](docs/windows-handoff.md). Manual Windows capture
rows, Bazzite/Fedora Wayland portal checks (G2), real microphone/model and MiraBox checks,
clean-account packaging (G3), installation checks (G4) and legacy retirement remain pending; legacy
retirement stays gated on the final acceptance playtest.

### 1. Finish Manual Capture Qualification And Resolve Wayland Gate G2

1. On the Windows Qt 6.8.3 desktop, perform the pending user-assisted rows in
   `docs/capture-matrix.md`: observe the OS sharing indicator while WGC is active with ten changing
   frames, cancel a capture request with no saved image, revoke sharing externally (explicit source
   loss without widening), exercise an exclusive-fullscreen game target, unplug a display during
   capture and reselect after reconnect, check mixed-DPI and scale changes, and verify
   restart/re-prompt behaviour. Keep the failed `--verify-qt-display` comparison recorded as
   non-qualified and never use it as a WGC fallback.
2. On an available Bazzite/Fedora KDE Wayland desktop with Qt 6.8.x, execute the capture-matrix
   procedure and record portal consent/cancellation, display selection, permission release or
   revocation, source loss, scaling and restart observations. Resolve G2 in `docs/capture-matrix.md`
   by deciding a tested portal/PipeWire mode covering source identity, source-pixel boundaries,
   freshness, permission release and restoration before enabling broader production Wayland capture.
   Keep the restricted display-only prototype and fakes until then.
3. Record only observed results in `docs/capture-matrix.md`, `docs/qualification-checklist.md` and
   `docs/migration-status.md`; leave unavailable hosts and hardware explicitly pending. No platform
   support is claimed from synthetic or headless tests.

**Section check:** Every available-desktop manual row has an observed result; unavailable rows
remain explicitly pending; G2 is resolved with recorded evidence before any Wayland production
capability is enabled.

### 2. Validate Real Audio, Transcription And Physical Inputs

1. Validate a selectable real microphone through `AudioRecorder`: bounded level updates, negotiated
   format conversion to mono 16 kHz PCM WAV, max-duration stop, pause/resume, device loss and
   partial WAV retention on each available platform. Record unavailable checks as pending.
2. Validate an already-available local Whisper model offline through `WorkerAdapter` and the
   retained `playtest/worker.py`; confirm explicit segmentation, no automatic model download,
   timeout/cancellation/retry/offline-model failures and retained failed-take audio.
3. Exercise `playtest-deck-cli`, generated `LauncherGenerator` wrappers and `ShortcutManager` from
   another working directory and paths with spaces/non-ASCII; verify repeated transport retries keep
   the request id while distinct presses stay ordered, capture commands do not steal focus while
   Show and Bug deliberately can, and denied/unavailable global shortcuts leave the CLI usable.
4. Run the physical MiraBox sequence (start-game, dictate, capture twice, dictate again, capture,
   end-test) with a configured project and record device results; mark unavailable hardware pending.

**Section check:** Real audio/model and CLI/MiraBox observations are recorded or explicitly pending
in `docs/qualification-checklist.md` and `docs/migration-status.md`; no device support is inferred
from protocol-only tests.

### 3. Clean-Account Packaging, Opt-In Startup And Legacy Retirement

1. Stage and test the Windows portable/per-user package and the Linux AppDir/AppImage candidate from
   `native/deploy/` on clean accounts; verify Qt multimedia/platform plugins, portal/PipeWire, tray
   and IPC dependencies and resolve G3 in `docs/migration-status.md` and `README.md` before treating
   a package as supported.
2. With separate G4 authorization, verify on clean accounts: opt-in/disable startup with one
   mechanism per install (Windows current-user Run key, Linux graphical-session systemd user unit
   preferred with XDG autostart alternative), no microphone activation at sign-in, second launch,
   upgrade/relocation, safe shutdown and uninstall preserving user data. Do not mutate the
   developer's real desktop without this authorization.
3. After semantic parity, regression coverage and the final acceptance playtest pass, remove `web/`,
   the Node HTTP/control/launcher implementation, token setup and obsolete service definitions from
   the release. First move required compatibility fixtures into native test ownership and update
   their paths; retain the Python worker, schema fixtures and historical source in version control.
   Update `README.md`, package notices and release instructions; do not publish, sign releases or
   remove recordings automatically.

**Section check:** G3 and G4 are recorded with tested clean-account evidence; legacy removal occurs
only after the parity/retirement gate passes; exactly one startup mechanism exists per install.

### 4. Final Acceptance And Handoff

1. Run the original final acceptance playtest from
   [PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md), restart offline
   and reopen a portable report: five committed entries in press order (two-image note, standalone
   image, annotated image, interrupted/resumed note, separate bug) with no cancelled shot, leaked
   pixels/audio or missing links; then repeat device/capture/worker failures and record recovery.
2. Update `docs/migration-status.md` with the actual phase, files, commands/results, unresolved
   gates and next task; update `README.md` for the final target/source map and verified release
   instructions. Preserve historical probe measurements as historical, not current product
   qualification.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Retire this continuation plan only after its work and authorized handoff are complete;
   keep the original migration reference.

**Section check:** The final acceptance playtest and offline recovery are observed and recorded for
each available host; pending platform checks stay explicit; the continuation plan is retired only
after this handoff.

## Decision gates

- **Physical capture qualification blocker (section 1):** User-assisted Windows desktop checks
  (sharing indicator, consent/cancellation, revocation, exclusive-fullscreen game, unplugged
  display, mixed-DPI/restart) and an available Bazzite/Fedora KDE Wayland desktop are required. The
  recorded Qt 6.8.3 Windows generated-target evidence qualifies implementation only; do not treat it
  as those manual rows or infer support from CI.
- **G2, before Wayland production capability (section 1, step 2):** Which tested portal/backend mode
  satisfies source identity, source-pixel boundaries, freshness, permission release and restoration
  requirements? The Qt 6.8 prototype proves none of the missing native-age/window/restore controls.
  Record the decision and evidence in `docs/capture-matrix.md` before enabling it; keep synthetic
  core tests and the restricted prototype/fakes until then.
- **G3, before shipping a Linux bundle (section 3, step 1):** Does the AppImage experiment pass on
  Bazzite's graphical session and a clean account, including multimedia/portal/tray/IPC/worker
  dependencies, or is another package format required? Record the tested result and selected single
  startup method in migration status/README before treating a package as supported.
- **G4, before consequential installation changes (section 3, step 2):** Has the user separately
  authorized actual installation, login-setting changes, model acquisition, signing or publication?
  Prepare code and disposable tests without mutating the developer's desktop; commits and
  publication remain separately controlled.
- **Real hardware and final acceptance blockers (sections 2 and 4):** Available physical
  microphones/models, MiraBox hardware and clean-account/offline acceptance runs must be observed by
  the user; otherwise record them as pending. Legacy retirement remains blocked until parity,
  regression coverage and the final acceptance playtest pass.

## Verification

Rerun the standard checks after any change and compare with the recorded verification in
`docs/migration-status.md`; do not treat offscreen/CI output as physical evidence:

```sh
npm run lint
npm test
cmake --preset dev -DCMAKE_PREFIX_PATH=<Qt 6.8.x kit>
cmake --build --preset dev
ctest --preset dev --output-on-failure
git diff --check
```

Format native files with clang-format 19+ using the root `.clang-format` (`--dry-run --Werror` is
check-only). Verify a fresh `BUILD_TESTING=OFF` configure/build still works without Qt Test before
packaging.

Manual scenarios remaining (details in `docs/qualification-checklist.md`):

| Manual scenario                                                      | Expected result                                                                                                                                                  |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Windows Qt 6.8.x manual capture rows                                 | Observed indicator/consent/revocation/source-loss/exclusive-game/unplugged-display/mixed-DPI/restart results recorded; Qt display comparison stays non-qualified |
| Bazzite/Fedora KDE Wayland capture matrix and G2 decision            | Portal evidence recorded; supported mode decided before any production Wayland capability                                                                        |
| Real microphone and offline local model                              | One bounded stream, explicit stop/device loss/partial WAV, ordered segments and retained failed audio; no automatic download or screenshots                      |
| CLI/launchers/shortcuts and physical MiraBox sequence                | Validated private IPC, idempotent retries with distinct presses preserved, correct focus/field routing, denied shortcuts usable, device results recorded         |
| Clean-account Windows/Linux package and G4 startup checks            | One startup mechanism per install, no microphone at sign-in, relocation/shutdown/uninstall preserving data; G3/G4 recorded                                       |
| Original final acceptance playtest, restart offline, repeat failures | Five committed entries in press order; no cancelled shot, leaked pixels/audio or missing links; recovery documented; legacy retired only afterwards              |
