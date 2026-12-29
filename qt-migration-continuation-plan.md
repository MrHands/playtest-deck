# QT MIGRATION CONTINUATION PLAN

## Scope

This plan owns the remaining continuation work for
[PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md), which remains the
product and behaviour specification, including its bug/microphone contract and final acceptance
playtest. Continuation sections 2-9 are implemented and committed (`d9ff771`) beside the runnable
legacy Node/web application; the 2026-12-29 Windows handoff execution recorded its observed results
in `docs/migration-status.md`, `docs/capture-matrix.md` and `docs/qualification-checklist.md`. Read
[DEVELOPER INSTRUCTIONS](AGENTS.md), the docs above and `README.md` before continuing. Keep the
Node/web application runnable and the legacy recorder untouched until the final acceptance playtest
and parity/retirement gate pass. Keep Widgets out of core logic, all data local, microphone
activation explicit, and every capture bounded to its authorized source before any file is written.
Do not install system components, change login settings, publish or claim pending platform support
without the required authorization and observed evidence. Preserve unrelated edits and recordings
throughout.

**Progress:** Continuation sections 2-9 and the 2026-12-29 Windows handoff observations are
recorded: baseline build/lint/tests passed; Windows generated-target WGC/display re-runs, OS
capture-border observation, source-picker cancel, framed-window WGC sizing fix, real microphone
(selection/levels/format/max-duration/pause-resume), offline local model/worker
timeout/cancel/retry/retained audio, CLI/launcher/non-ASCII/request-id/focus/shortcut checks,
Windows package staging on a developer desktop, second launch, relocation, safe shutdown and
uninstall data preservation passed. Remaining work is physical/manual capture rows, device-loss WAV
retention and MiraBox, clean-account G3/G4 startup (legacy recorder task disable blocked by Access
Denied), Linux/Wayland G2/G3 and the final acceptance playtest (clean account unavailable; original
migration plan file missing). Legacy retirement stays gated on that acceptance.

### 1. Finish Manual Capture Qualification And Resolve Wayland Gate G2

1. On the Windows desktop, complete the pending user-assisted rows in `docs/capture-matrix.md`:
   revoke sharing externally with explicit source loss without widening, exercise an
   exclusive-fullscreen game target, unplug a display during capture and reselect after reconnect,
   check mixed-DPI and runtime scale changes, and verify explicit restart/re-prompt behaviour. Keep
   the failed `--verify-qt-display` comparison recorded as non-qualified and never use it as a WGC
   fallback. The OS WGC border observation, ten-frame smoke, source-picker cancel with no saved
   image, close/minimize negative checks and framed-window content-size fix are already recorded; do
   not relabel those rows.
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

### 2. Validate Remaining Real Audio, MiraBox And Physical Inputs

1. Validate microphone device loss and partial WAV retention through `AudioRecorder` on each
   available platform (physical unplug or authorized device disable); record unavailable checks as
   pending. The selectable real microphone, bounded level updates, mono 16 kHz PCM WAV conversion,
   max-duration stop, pause/resume and unavailable-device rejection are already recorded with
   Windows devices Arctis 7X+ and Logi C270.
2. Run the physical MiraBox sequence (start-game, dictate, capture twice, dictate again, capture,
   end-test) with a configured project and record device results; mark unavailable hardware pending.
   Offline local model/worker segmentation and timeout/cancel/retry/failed-take retention,
   CLI/launchers/request-id/focus/non-ASCII paths and denied/unavailable shortcut checks are already
   recorded; native wrappers and `buttons.tsv` were exercised without physical MiraBox hardware.

**Section check:** Remaining real-audio and physical-device observations are recorded or explicitly
pending in `docs/qualification-checklist.md` and `docs/migration-status.md`; no device support is
inferred from protocol-only tests.

### 3. Clean-Account Packaging, Opt-In Startup And Legacy Retirement

1. Stage and test the Windows portable/per-user package and the Linux AppDir/AppImage candidate from
   `native/deploy/` on clean accounts; verify Qt multimedia/platform plugins, portal/PipeWire, tray
   and IPC dependencies and resolve G3 in `docs/migration-status.md` and `README.md` before treating
   a package as supported. Windows package staging, developer-desktop
   tray/second-launch/IPC/capture/ audio/worker checks, relocation, safe shutdown and uninstall data
   preservation are recorded; the clean-account Windows check and Linux AppDir/AppImage check remain
   pending.
2. With G4 authorization, on clean or authorized accounts: disable the legacy `Playtest Recorder`
   scheduled task before enabling native opt-in startup (currently blocked by Access Denied on the
   developer desktop), verify opt-in/disable startup with one mechanism per install (Windows
   current-user Run key; Linux graphical-session systemd user unit preferred with XDG autostart
   alternative), no microphone activation at sign-in, second launch, upgrade/relocation, safe
   shutdown and uninstall preserving user data, and regenerate native bindings. Second launch,
   relocation, safe shutdown and uninstall data preservation are observed on the developer desktop;
   startup toggles, one-mechanism sign-in and no-microphone sign-in remain pending. Linux
   systemd/XDG startup checks remain pending on Linux.
3. After semantic parity, regression coverage and the final acceptance playtest pass, remove `web/`,
   the Node HTTP/control/launcher implementation, token setup and obsolete service definitions from
   the release. First move required compatibility fixtures into native test ownership and update
   their paths; retain the Python worker, schema fixtures and historical source in version control.
   Update `README.md`, package notices and release instructions; do not publish, sign releases or
   remove recordings automatically.

**Section check:** G3 and G4 are recorded with tested clean-account evidence; legacy removal occurs
only after the parity/retirement gate passes; exactly one startup mechanism exists per install.

### 4. Final Acceptance And Handoff

1. Obtain the missing original
   [PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md) and run its final
   acceptance playtest on a clean disposable account with the staged package and configured project:
   five committed entries in press order (two-image note, standalone image, annotated image,
   interrupted/resumed note, separate bug) with no cancelled shot, leaked pixels/audio or missing
   links; restart offline, reopen the portable report, repeat device/capture/worker failures and
   record recovery.
2. Update `docs/migration-status.md` with the actual phase, files, commands/results, unresolved
   gates and next task; update `README.md` for the final target/source map and verified release
   instructions. Current status and README record the 2026-12-29 developer-desktop observations and
   remaining gates; finalize them after the acceptance run.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Retire this continuation plan only after its work and authorized handoff are complete;
   keep the original migration reference.

**Section check:** The final acceptance playtest and offline recovery are observed and recorded for
each available host; pending platform checks stay explicit; the continuation plan is retired only
after this handoff.

## Decision gates

- **Physical capture qualification blocker (section 1):** The remaining user-assisted Windows checks
  (external revocation, exclusive-fullscreen game, display unplug/reconnect, mixed-DPI/scale changes
  and explicit restart/re-prompt) and an available Bazzite/Fedora KDE Wayland desktop are required.
  The recorded Qt 6.8.3 Windows generated-target and developer-desktop evidence covers only the
  observed rows; do not treat it as those pending checks or infer support from CI.
- **G2, before Wayland production capability (section 1, step 2):** Which tested portal/backend mode
  satisfies source identity, source-pixel boundaries, freshness, permission release and restoration
  requirements? The Qt 6.8 prototype proves none of the missing native-age/window/restore controls.
  Record the decision and evidence in `docs/capture-matrix.md` before enabling it; keep synthetic
  core tests and the restricted prototype/fakes until then.
- **G3, before shipping a package (section 3, step 1):** Clean-account Windows validation and the
  Linux AppDir/AppImage experiment on Bazzite's graphical session must pass, including
  multimedia/portal/tray/IPC/worker dependencies, or another package format is required. Record the
  tested result and selected single startup method in migration status/README before treating a
  package as supported.
- **G4, before consequential installation changes (section 3, step 2):** The user granted
  installation, login-setting and explicit model-acquisition authorization through
  `docs/windows-handoff.md`; the small model was downloaded into a disposable cache and no login
  setting or system component was changed. On the developer desktop the legacy `Playtest Recorder`
  task could not be disabled (Access Denied), blocking one-mechanism native startup verification; a
  clean/authorized account able to disable it is required. Commits and publication remain separately
  controlled.
- **Real hardware and final acceptance blockers (sections 2 and 4):** Microphone device-loss
  retention, MiraBox hardware, clean-account/offline acceptance and the missing
  `PLAYTEST-DECK-QT-MIGRATION.md` plan reference must be available and observed; otherwise record
  them as pending. Legacy retirement remains blocked until parity, regression coverage and the final
  acceptance playtest pass.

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

| Manual scenario                                                      | Expected result                                                                                                                                                                     |
| -------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Windows Qt 6.8.x remaining capture rows                              | Observed external-revocation/source-loss/exclusive-game/unplug/mixed-DPI/scale/restart results recorded; Qt display comparison stays non-qualified                                  |
| Bazzite/Fedora KDE Wayland capture matrix and G2 decision            | Portal evidence recorded; supported mode decided before any production Wayland capability                                                                                           |
| Device loss/partial WAV and physical MiraBox sequence                | Retained partial WAV observed on available hardware; physical press sequence recorded or pending; no device support inferred from protocol tests                                    |
| Clean-account Windows/Linux package and G4 startup checks            | One startup mechanism per install, no microphone at sign-in, relocation/shutdown/uninstall preserving data; G3/G4 recorded on clean accounts                                        |
| Original final acceptance playtest, restart offline, repeat failures | Missing original plan obtained; five committed entries in press order; no cancelled shot, leaked pixels/audio or missing links; recovery documented; legacy retired only afterwards |
