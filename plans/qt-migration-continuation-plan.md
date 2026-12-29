# QT MIGRATION CONTINUATION PLAN

## Scope

This plan owns the remaining continuation work for
[PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md), which remains the
product and behaviour specification, including its bug/microphone contract and final acceptance
playtest. Continuation sections 2-9 are implemented and committed (`d9ff771`) beside the runnable
legacy Node/web application; the 2026-12-29 Windows handoff execution recorded its observed results
in `docs/migration-status.md`, `docs/capture-matrix.md` and `docs/qualification-checklist.md`. Read
[DEVELOPER INSTRUCTIONS](AGENTS.md), the docs above and `README.md` before continuing. Keep the
legacy Node/web application and commands runnable; the legacy `Playtest Recorder` logon task was
disabled as the handoff requires, while legacy code stays until the final acceptance playtest and
parity/retirement gate pass. Keep Widgets out of core logic, all data local, microphone activation
explicit, and every capture bounded to its authorized source before any file is written. Do not
install system components, change login settings, publish or claim pending platform support without
the required authorization and observed evidence. Preserve unrelated edits and recordings
throughout.

**Progress:** Continuation sections 2-9, the 2026-12-29 Windows handoff and the Linux G2 checks are
recorded. Elevated Windows access disabled the legacy `Playtest Recorder` task; a disposable clean
local account ran package tray/second-launch/IPC/audio/multimedia/packaged-worker checks, real
microphone dictation with packaged-worker transcription, launcher generation, safe shutdown and
native startup enable/disable with one Run-key mechanism, then was removed. The developer desktop
captured a real exclusive-fullscreen Unity game (3840x2160) and passed the five-entry acceptance dry
run with annotated image, cancelled draw, two-segment resumed note, bug comment/dictation, 13
resolving report links, 900x520 crop bounds and offline session reopen. The physical MiraBox
sequence on a real MBox-N4E device passed on 2026-12-29 using a dedicated Playtest Deck StreamDock
profile: Start → Talk → Shot → Shot → Talk → Shot → End produced two committed entries (a dictated
note with two 962x586 screenshots and a standalone screenshot), 0 failures/pending and four
resolving report links; the prior Pronz active profile was restored. Clean-account startup checks
and WGC error handling found and fixed eager Qt screen-capture initialization, console subsystem
startup and `std::bad_alloc` capture abort handling; a `QMediaDevices` device-loss monitor was
added. The user explicitly waived the Windows interactive clean-account sign-in requirement on
2026-12-29; no clean login-screen interaction was performed. Remaining work is the Windows display
unplug/reconnect and mixed-DPI/runtime scale rows, physical microphone-unplug partial WAV retention
and microphone-disconnect recovery, the Linux clean-account G3/startup/final acceptance, and the
legacy retirement gate; external revocation is unavailable on Windows 10 19045 and is recorded as a
limitation. Legacy retirement stays gated.

### 1. Finish Remaining Windows Manual Capture Qualification

1. On the Windows desktop, complete the remaining user-assisted rows in `docs/capture-matrix.md`:
   unplug a display during capture and reselect after reconnect, and check mixed-DPI and runtime
   scale changes. Keep the failed `--verify-qt-display` comparison recorded as non-qualified and
   never use it as a WGC fallback. The OS WGC border observation, ten-frame smoke, source-picker
   cancel with no saved image, exclusive-fullscreen game capture, close/minimize negative checks,
   framed-window content-size fix, restart/offline-reopen reuse and explicit clean alternate-session
   WGC failure are already recorded; Windows 10 19045 exposes no external revocation control, so
   that limitation is recorded rather than invented as a pass. Do not relabel those rows.
2. Record only observed results in `docs/capture-matrix.md`, `docs/qualification-checklist.md` and
   `docs/migration-status.md`; leave unavailable hosts and hardware explicitly pending. No platform
   support is claimed from synthetic or headless tests.

**Section check:** Every available Windows manual row has an observed result or recorded OS
limitation; unavailable rows remain explicitly pending; the Qt display comparison stays
non-qualified; Wayland G2 remains resolved against production capture with the prototype/fakes
retained.

### 2. Validate Remaining Physical Audio Inputs

1. Validate physical microphone-unplug device loss and partial WAV retention through `AudioRecorder`
   on each available platform (physical unplug or authorized removal that detaches the active
   stream); record unavailable checks as pending. The selectable real microphone, bounded level
   updates, mono 16 kHz PCM WAV conversion, max-duration stop, pause/resume and unavailable-device
   rejection are already recorded with Windows devices Arctis 7X+ and Logi C270; elevated software
   endpoint/USB disable while recording did not detach the active stream from Qt's list and a
   `QMediaDevices::audioInputsChanged` monitor was added, but physical unplug remains pending.
   Offline local model/worker segmentation and timeout/cancel/retry/failed-take retention,
   CLI/launchers/request-id/focus/non-ASCII paths, denied/unavailable shortcuts, clean-account
   packaged-worker dictation and the physical MiraBox sequence (two committed entries: dictated note
   with two images and a standalone screenshot) are already recorded.

**Section check:** Remaining real-audio and physical-device observations are recorded or explicitly
pending in `docs/qualification-checklist.md` and `docs/migration-status.md`; no device support is
inferred from protocol-only tests.

### 3. Clean-Account Packaging, Opt-In Startup And Legacy Retirement

1. Stage and test the Windows portable/per-user package and the Linux AppDir/AppImage candidate from
   `native/deploy/` on clean accounts; verify Qt multimedia/platform plugins, portal/PipeWire, tray
   and IPC dependencies and resolve G3 in `docs/migration-status.md` and `README.md` before treating
   a package as supported. Windows package staging, developer-desktop capture including an
   exclusive-fullscreen game, relocation/shutdown/uninstall preservation, and alternate-credential
   clean-account tray/second-launch/IPC/multimedia/packaged-worker/real-dictation/launcher checks
   are recorded; WGC capture failed explicitly with E_OUTOFMEMORY in that alternate-credential logon
   session. The user explicitly waived the Windows interactive clean-account sign-in requirement on
   2026-12-29, so the recorded Windows evidence is accepted; the Linux AppDir/AppImage check remains
   pending.
2. With G4 authorization, on clean or authorized accounts: disable the legacy `Playtest Recorder`
   scheduled task before enabling native opt-in startup (done via elevated shell; task is Disabled),
   verify opt-in/disable startup with one mechanism per install (Windows current-user Run key; Linux
   graphical-session systemd user unit preferred with XDG autostart alternative), no microphone
   activation at sign-in, second launch, upgrade/relocation, safe shutdown and uninstall preserving
   user data, and regenerate native bindings. On the clean account Diagnostics wrote one HKCU Run
   `PlaytestDeck` value with `--tray`, the stored command launched a hidden tray process with no
   project/worker/recording, and Diagnostics removed it; second launch, relocation, safe shutdown
   and uninstall data preservation are recorded, and native bindings were regenerated. The user
   waived the Windows interactive sign-in event on 2026-12-29; Linux systemd/XDG startup checks
   remain pending.
3. After semantic parity, regression coverage and the final acceptance playtest pass, remove `web/`,
   the Node HTTP/control/launcher implementation, token setup and obsolete service definitions from
   the release. First move required compatibility fixtures into native test ownership and update
   their paths; retain the Python worker, schema fixtures and historical source in version control.
   Update `README.md`, package notices and release instructions; do not publish, sign releases or
   remove recordings automatically.

**Section check:** G3 and G4 are recorded with tested clean-account evidence; legacy removal occurs
only after the parity/retirement gate passes; exactly one startup mechanism exists per install.

### 4. Final Acceptance And Handoff

1. Run the final acceptance playtest in
   [PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md) on a clean
   disposable account with the staged package and configured project: five committed entries in
   press order (two-image note, standalone image, annotated image, interrupted/resumed note,
   separate bug) with no cancelled shot, leaked pixels/audio or missing links; restart offline,
   reopen the portable report, repeat device/capture/worker failures and record recovery. A
   developer-desktop dry run already passed the five-entry flow, links, crop bounds and offline
   reopen with a changing pattern target, and the physical MiraBox sequence passed; the user waived
   the Windows interactive clean-account sign-in requirement on 2026-12-29. Remaining recovery
   checks are microphone-disconnect recovery and external capture revocation (unavailable on Windows
   10 19045), plus Linux final acceptance.
2. Update `docs/migration-status.md` with the actual phase, files, commands/results, unresolved
   gates and next task; update `README.md` for the final target/source map and verified release
   instructions. Current status and README record the 2026-12-29 observations and remaining gates;
   finalize them after the clean-account acceptance run.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Retire this continuation plan only after its work and authorized handoff are complete;
   keep the original migration reference.

**Section check:** The final acceptance playtest and offline recovery are observed and recorded for
each available host; pending platform checks stay explicit; the continuation plan is retired only
after this handoff.

## Decision gates

- **Physical capture qualification blocker (section 1):** The remaining user-assisted Windows checks
  (display unplug/reconnect and mixed-DPI/runtime scale changes) require a Windows desktop with
  physical display access. The recorded Qt 6.8.3 Windows generated-target, product framed-target,
  exclusive-fullscreen game and restart/offline-reopen evidence covers only the observed rows; do
  not treat it as those pending checks or infer support from CI. Windows 10 19045 exposes no
  external revocation control, so that limitation is recorded. Wayland G2 was resolved on 2026-12-29
  against enabling production capture; see `docs/capture-matrix.md`.
- **G3, before shipping a package (section 3, step 1):** Clean-account Windows validation and the
  Linux AppDir/AppImage experiment on Bazzite's graphical session must pass, including
  multimedia/portal/tray/IPC/worker dependencies, or another package format is required. The
  alternate-credential clean-account run verified tray/second launch/IPC/multimedia/packaged worker/
  startup/launchers; WGC failed explicitly with E_OUTOFMEMORY in that non-interactive logon session,
  so a true interactive clean-account sign-in capture/acceptance and Linux clean-account package
  checks remain required. Record the tested result and selected single startup method in migration
  status/README before treating a package as supported.
- **G4, before consequential installation changes (section 3, step 2):** The user granted
  installation, login-setting and explicit model-acquisition authorization through
  `docs/windows-handoff.md`. Elevated Windows access disabled the legacy `Playtest Recorder` task;
  clean-account Diagnostics enable/disable wrote and removed exactly one HKCU Run value and the
  stored command launched a hidden tray app without recording or worker activity. The user waived
  the Windows interactive clean-account sign-in observation on 2026-12-29; Linux startup checks
  remain pending. Commits and publication remain separately controlled.
- **Real hardware and final acceptance blockers (sections 2 and 4):** Physical microphone-unplug
  partial WAV retention and microphone-disconnect recovery must be available and observed; external
  capture revocation is unavailable on Windows 10 19045 and is recorded as a limitation. The
  original `PLAYTEST-DECK-QT-MIGRATION.md` plan is restored, the developer-desktop dry run and
  physical MiraBox sequence passed, and Windows clean-account sign-in is waived by the user; legacy
  retirement remains blocked until the Windows/Linux acceptance, parity and regression gates pass.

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

| Manual scenario                                                      | Expected result                                                                                                                                      |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| Windows Qt 6.8.x remaining capture rows                              | Observed display-unplug/mixed-DPI/runtime-scale results recorded; external revocation limitation recorded; Qt display comparison stays non-qualified |
| Physical microphone-unplug and disconnect recovery                   | Retained partial WAV observed on available hardware; microphone-loss recovery recorded or pending; no device support inferred from protocol tests    |
| Clean-account Linux package, G4 startup and final acceptance         | Linux G3/G4 and final acceptance recorded on Bazzite; Windows clean-account sign-in waived by user 2026-12-29, Windows evidence accepted             |
| Original final acceptance playtest, restart offline, repeat failures | Five committed entries in press order; no cancelled shot, leaked pixels/audio or missing links; recovery documented; legacy retired only afterwards  |
