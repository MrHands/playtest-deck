# Windows Execution Handoff: Qt Migration Continuation Plan

This handoff is for a Windows 10/11 x64 agent with an MSVC 2022 x64 developer terminal, Windows 10
SDK including C++/WinRT, Qt 6.8.3 MSVC 2022 x64 with Multimedia, and clean disposable account
access. It covers the remaining Windows-side work in
[plans/qt-migration-continuation-plan.md](../plans/qt-migration-continuation-plan.md). The canonical
product and acceptance specification is
[plans/PLAYTEST-DECK-QT-MIGRATION.md](../plans/PLAYTEST-DECK-QT-MIGRATION.md); `plans/` is the
canonical plans location recorded in [AGENTS.md](../AGENTS.md).

Read [AGENTS.md](../AGENTS.md), [migration status](migration-status.md),
[capture matrix](capture-matrix.md), [qualification checklist](qualification-checklist.md) and
[README.md](../README.md) before changing anything. Do not repeat or relabel already-recorded rows.
Do not claim pending rows from synthetic, offscreen or generated-target tests.

## Current Status And Gates

Already recorded on 2026-12-29 by the previous Windows handoff (see migration status/capture
matrix): Qt 6.8.3 configure/build/CTest, WGC generated-target matrix, yellow capture-border
observation, source-picker cancel saving no image, framed-window WGC content-size fix, real
microphone selection/levels/format/max-duration/pause-resume, offline Whisper
worker/segmentation/timeout/cancel/ retry/retained audio,
CLI/launcher/non-ASCII/request-id/focus/shortcut checks, package staging and developer-desktop
tray/second-launch/IPC/capture/worker/relocation/safe-shutdown/uninstall checks.

Remaining Windows work is listed below. Wayland G2 was resolved against production capture on
2026-12-29 using the Bazzite KDE Plasma host; production Wayland capture stays disabled and is not
Windows work. Clean-account Linux packaging/startup and Linux final acceptance remain for a Linux
desktop agent.

- **G4 authorization:** The user granted installation, login/startup-setting and explicit
  model-acquisition authorization for disposable test accounts and the developer desktop where
  needed. Prefer disposable accounts and reversible changes. Do not publish, sign releases or alter
  real recordings.
- **Legacy retirement gate:** Keep `web/` and the Node HTTP/control/launcher implementation runnable
  until semantic parity, regression coverage and the final acceptance playtest pass. The user chose
  to keep this gate. Do not remove legacy code early.
- **Original plan:** `plans/PLAYTEST-DECK-QT-MIGRATION.md` is now present in the repository. Use it
  for the final acceptance playtest; do not rely on the continuation summary alone.

## Baseline And Evidence Discipline

1. Start from the current clean checkout; check `git status`, `git log --oneline -10` and the
   branch. Never stage unrelated edits, `.env`, generated shortcuts, recordings or `solution/`.
2. Run `npm install` before verification; leave unrelated `package-lock.json` changes out of
   commits.
3. Configure, build and test with the Qt 6.8.3 kit without `DECK_ALLOW_NEWER_QT`:

   ```powershell
   cmake --preset dev -DCMAKE_PREFIX_PATH=<Qt 6.8.3 MSVC 2022 x64 kit>
   cmake --build --preset dev
   ctest --preset dev --output-on-failure
   npm test
   npm run lint
   git diff --check
   ```

   The dev preset builds into ignored `solution/`. Executables are
   `solution\native\playtest-deck.exe`, `playtest-deck-cli.exe`, `playtest-deck-launcher.exe` and
   `playtest-deck-probe.exe`. Keep the Qt kit `bin` directory on `PATH` unless the runtime is
   deployed beside the executables.

4. Use disposable output directories outside `playtests/`; never open or point tests at real
   sessions. Save logs under `%TEMP%\kilo\qt68-evidence\` and never write a user-specific profile
   path into tracked files.
5. Commit once per completed section only after its applicable checks pass, staging only the files
   that section changed. Use the repository's concise commit style.

## Section 1: Remaining Windows Manual Capture Rows

The generated-target checks, OS WGC border observation, source-picker cancel and framed-window
content-size fix are recorded. Do not repeat them unless needed to reproduce a regression. Complete
only the pending user-assisted rows in `docs/capture-matrix.md` on the Windows desktop:

1. **External sharing revocation:** while a WGC capture is active, revoke sharing externally if the
   OS exposes a control; verify explicit source loss without widening or substituting another
   source. Windows 10 build 19045 exposed no taskbar revocation control; record that limitation
   honestly if still true rather than inventing a pass.
2. **Exclusive-fullscreen game:** exercise a real exclusive-fullscreen game target, not a generated
   Qt fullscreen window. Record the observed behavior and any failure text.
3. **Unplug/reconnect display:** unplug a display during capture, reconnect, and reselect
   explicitly. Verify no widened capture or stale substitute.
4. **Mixed-DPI and runtime scale changes:** check mixed monitors and a runtime scale change. DPR 1.5
   on the existing single display is already recorded; do not relabel it as mixed-display evidence.
5. **Explicit restart/re-prompt:** verify the explicit restart/re-prompt behavior; repeated process
   starts and per-shot restarts already passed. WGC has no consent prompt on this host; record what
   was actually observed.
6. Keep `--verify-qt-display` non-qualified and never use it as a WGC fallback.

Record only observed results in `docs/capture-matrix.md`, `docs/qualification-checklist.md` and
`docs/migration-status.md`; leave unavailable rows explicitly pending.

## Section 2: Device-Loss Audio, MiraBox And Physical Inputs

- **Microphone device loss/partial WAV retention:** on available hardware, unplug or disable the
  selected microphone during recording and verify explicit loss handling and retained partial WAV
  through `AudioRecorder`. Selection/levels/format/max-duration/pause-resume are already recorded;
  device loss remains pending. Use temporary config/data and record the observed result.
- **Physical MiraBox sequence:** with a real MiraBox/StreamDock device and configured project, run
  start-game, dictate, capture twice, dictate again, capture, end-test. Expect two committed
  entries: one voice note with two images and one separate screenshot, no cancelled shot or missing
  link. Native wrappers and `buttons.tsv` were exercised without physical hardware; do not infer
  device support from those protocol tests. If hardware is unavailable, keep the row pending.

Record observed results in `docs/qualification-checklist.md` and `docs/migration-status.md`.

## Section 3: Clean-Account Package, Elevated Startup And Retirement Gate

### Clean-account Windows package (G3 Windows portion)

The package was staged and exercised on the developer desktop. Repeat on a clean disposable Windows
account with no existing Playtest Deck data:

```powershell
cmake --build --preset dev --target package-windows
```

Use `solution\package\windows\` (or a copy in a path with spaces/non-ASCII characters). Verify tray
launch (`--tray`), second launch activating the live owner, CLI/IPC, tray, WGC capture, Qt
multimedia plugins and packaged `share\playtest-deck\worker.py` resolution. Record the observed
clean-account result and resolve the Windows portion of G3 in `docs/migration-status.md` and
`README.md`. The Linux AppDir/AppImage G3 result remains pending for a Linux desktop agent.

### Elevated legacy-task disable and G4 startup

The previous handoff was a standard-user session and `Disable-ScheduledTask` returned Access Denied
(0x80070005). The user has said an elevated Windows shell can be used. Before enabling native opt-in
startup, disable the legacy `Playtest Recorder` scheduled task so exactly one startup mechanism
exists:

```powershell
# Elevated PowerShell; inspect first and preserve unrelated tasks.
Get-ScheduledTask -TaskName 'Playtest Recorder' | Format-List TaskName,State,TaskPath,Actions
Disable-ScheduledTask -TaskName 'Playtest Recorder'
Get-ScheduledTask -TaskName 'Playtest Recorder' | Select-Object TaskName,State
```

If the task name differs, inspect the existing task from migration status before changing anything.
Also check for any legacy current-user Run value or other recorder startup entry. Record the exact
commands/results. On a clean or authorized account, then verify through Diagnostics and the
registry:

- Enable native startup once; confirm exactly one mechanism exists
  (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run` value `PlaytestDeck`) and no microphone
  activates at sign-in.
- Disable native startup and confirm the value is removed.
- Verify second launch, upgrade/relocation, safe shutdown and uninstall preserving user data (some
  developer-desktop checks are already recorded; clean-account sign-in/no-microphone observation
  remains required).
- Regenerate native bindings after changing startup.

Record observed results in `docs/qualification-checklist.md` and `docs/migration-status.md`.

### Legacy retirement only after the gate passes

Do not start until semantic parity, regression coverage and the final acceptance playtest pass:

1. Move required compatibility fixtures into native test ownership and update paths. Currently
   `native/tests/CMakeLists.txt` points `report-tests` at `playtest/fixtures/sessions`; move those
   schema fixtures to the chosen native test location and update all references.
2. Remove `web/` and the legacy Node HTTP/control/launcher implementation, token setup and obsolete
   service definitions from the release (`playtest/server.mjs`, `action.mjs`, `mirabox.mjs`,
   `session.mjs`, `media.mjs`, `report.mjs`, `setup.mjs`, `config.mjs`, `transcriber.mjs`,
   `notify.mjs`, `notify.ps1`, `screenshot.ps1`, `playtest-recorder.service`, legacy Node tests and
   legacy launcher/setup commands as appropriate).
3. Retain `playtest/worker.py`, `playtest/requirements.txt`, schema fixtures and historical source
   in version control. Update `README.md`, package notices and release instructions; remove or
   retarget obsolete Node commands so verification remains coherent. Do not publish, sign releases
   or remove recordings automatically.
4. Rerun the plan Verification commands and native CTest after removal, then commit separately.

## Section 4: Final Acceptance And Handoff

1. Use `plans/PLAYTEST-DECK-QT-MIGRATION.md` for the final acceptance playtest on a clean disposable
   account with the staged package and configured project. The continuation plan requires five
   committed entries in press order: a two-image note, a standalone image, an annotated image, an
   interrupted/resumed note and a separate bug, with no cancelled shot, leaked pixels/audio or
   missing links. Restart offline, reopen the portable report, repeat device/capture/worker failures
   and record recovery.
2. Update `docs/migration-status.md` with the actual phase, files, observed commands/results,
   unresolved gates and next task. Update `README.md` for the final target/source map and verified
   release instructions. Preserve historical probe measurements as historical, not current platform
   qualification.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Update `docs/qualification-checklist.md` only for observed rows.
4. Retire `plans/qt-migration-continuation-plan.md` only after all sections and authorized handoff
   are complete. If Linux-only rows remain pending, keep the plan trimmed to only remaining work per
   the `plan-doer` skill rather than deleting it. Keep `plans/PLAYTEST-DECK-QT-MIGRATION.md`.

## Reporting Back

Report commits made (short hash and subject), changes per plan section, every deviation or
still-pending row, and exact verification results. Do not report pending physical, hardware,
clean-account or Linux/Wayland rows as passed from synthetic or offscreen evidence.
