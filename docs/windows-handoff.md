# Windows Execution Handoff: Qt Migration Continuation Plan

This handoff is for an agent working on a Windows 10/11 x64 desktop with an MSVC 2022 x64 developer
terminal, Windows 10 SDK including C++/WinRT, Qt 6.8.3 MSVC 2022 x64 with Multimedia, and a
disposable Windows account for clean-account checks. It executes the Windows-side remaining work in
[qt-migration-continuation-plan.md](../qt-migration-continuation-plan.md). The Linux Fedora 41 Qt
6.8.3 dev container cannot observe Windows capture, real Windows audio/MiraBox hardware, Windows
packaging or clean-account startup behaviour.

Read [AGENTS.md](../AGENTS.md), [migration status](migration-status.md),
[capture matrix](capture-matrix.md), [qualification checklist](qualification-checklist.md) and
[README.md](../README.md) before changing anything. The plan remains authoritative. Do not claim a
row passed from synthetic, offscreen or generated-target tests.

## Authorization And Gates

- **G4:** The user granted full authorization for actual installation, login/startup setting changes
  and explicit model acquisition on disposable test accounts and the developer desktop where needed.
  Prefer disposable test accounts and reversible changes. Do not publish, sign releases or alter
  real recordings as part of this work.
- **Legacy retirement:** The user chose to keep the retirement gate. Do not remove `web/` or the
  Node HTTP/control/launcher implementation until semantic parity, regression coverage and the
  original final acceptance playtest pass. Legacy commands must remain runnable until then.
- **G2 and Linux-only rows:** Wayland portal/PipeWire capture, Bazzite/Fedora KDE desktop checks,
  the Linux AppDir/AppImage G3 check and Linux startup mechanisms cannot be qualified from Windows.
  Leave those rows explicitly pending for a Linux desktop agent; never enable broader production
  Wayland capture or claim Linux support from this handoff.
- **Missing original plan reference:** The continuation plan links to
  `PLAYTEST-DECK-QT-MIGRATION.md`, but that file is not present in this checkout or its reachable
  history. Ask the user for the original migration plan before running the final acceptance playtest
  if its detailed script is needed. The continuation plan's own section 4 summary lists the required
  acceptance outcome.

## Baseline And Evidence Discipline

1. Work from a clean checkout and check `git status`, `git log --oneline -10` and the current
   branch. Never stage unrelated edits, `.env`, generated shortcuts, recordings or `solution/`.
2. Run `npm install` before verification. If it changes `package-lock.json`, leave that change out
   of commits.
3. Read the plan, its linked docs and the code it names before editing. Check the Progress line and
   the existing implementation so already-observed rows are not relabelled.
4. Configure and build without `DECK_ALLOW_NEWER_QT`:

   ```powershell
   cmake --preset dev -DCMAKE_PREFIX_PATH=<Qt 6.8.x kit>
   cmake --build --preset dev
   ctest --preset dev --output-on-failure
   npm test
   npm run lint
   git diff --check
   ```

   The dev preset builds into ignored `solution/`. The product is
   `solution\native\playtest-deck.exe`, the CLI is `solution\native\playtest-deck-cli.exe`, the
   no-console launcher is `solution\native\playtest-deck-launcher.exe`, and the probe is
   `solution\native\playtest-deck-probe.exe`. Keep the Qt kit `bin` directory on `PATH` for test
   executables unless the runtime is deployed beside them.

5. Use disposable output directories outside `playtests/`; never open, recover or point tests at
   real sessions. Save command logs under `%TEMP%\kilo\qt68-evidence\` and never write a
   user-specific profile path into tracked files.
6. Commit once per completed plan section, only after its applicable checks pass. Stage only the
   files that section changed, by path. Use the repository's concise commit style.

## Section 1: Windows Manual Capture Qualification

First rerun the generated-target checks to confirm the Qt 6.8.3 build has not regressed. These are
interactive Windows desktop commands, not headless CTest checks:

```powershell
solution\native\playtest-deck-probe.exe --verify-wgc
solution\native\playtest-deck-probe.exe --verify-wgc --per-shot
solution\native\playtest-deck-probe.exe --verify-wgc-display
solution\native\playtest-deck-probe.exe --verify-wgc-display --per-shot
solution\native\playtest-deck-probe.exe --verify-wgc --covered
solution\native\playtest-deck-probe.exe --verify-wgc --fullscreen-target
solution\native\playtest-deck-probe.exe --smoke-wgc
```

Negative source-loss checks are expected to exit 1 with an explicit loss/size error and no final
image saved:

```powershell
solution\native\playtest-deck-probe.exe --smoke-wgc --close-target
solution\native\playtest-deck-probe.exe --smoke-wgc --resize-target
solution\native\playtest-deck-probe.exe --smoke-wgc --minimize-target
```

Then perform the user-assisted manual rows from
[the reproducible desktop procedure](capture-matrix.md#reproducible-desktop-procedure) and record
only observed results:

1. Launch `playtest-deck-probe.exe --pattern` in a separate process and select that target's WGC
   window or display. Use source-pixel coordinates and a temporary output folder.
2. Observe the OS sharing indicator while WGC is active with ten changing frames. Verify the
   changing counter/bar is fresh and the probe is not in the capture.
3. Cancel a capture request and verify no image is saved.
4. Revoke sharing externally and verify explicit source loss without widening or substituting
   another source.
5. Exercise a real exclusive-fullscreen game target, not a generated Qt fullscreen window.
6. Unplug a display during capture, then reconnect and reselect explicitly. Verify no widened
   capture or stale substitute.
7. Check mixed-DPI and scale changes, and restart/re-prompt behaviour. Record the observed OS,
   compositor, Qt version, dimensions, scaling and any failure text.
8. Keep `--verify-qt-display` recorded as non-qualified if target-corner validation still fails.
   Never use the Qt display path as a WGC fallback.

Update the Windows rows in `docs/capture-matrix.md`, check off observed rows in
`docs/qualification-checklist.md`, and add observed commands/results to `docs/migration-status.md`.
Leave unavailable rows explicitly pending. Do not touch G2 except to keep its Wayland decision
pending.

## Section 2: Real Audio, Transcription, CLI, Launchers And MiraBox

Use a temporary native config and data directory (for example with `--config <temp>\config.json` and
an `outputDir` under `%TEMP%`). Do not import or modify real legacy recordings.

### Real microphone and WAV validation

- Configure a selectable real microphone and validate through `AudioRecorder`: bounded level
  updates, negotiated format conversion to mono 16 kHz PCM WAV, max-duration automatic stop,
  pause/resume, device loss and partial WAV retention.
- Inspect the saved WAV in the disposable session, confirm the format and retained partial file on
  device loss, and record each available-platform result. Mark unavailable devices pending.

### Offline local model and worker validation

- Prepare a disposable Python environment explicitly; model download is opt-in:

  ```powershell
  py -3.12 -m venv <temp>\venv
  <temp>\venv\Scripts\python.exe -m pip install -r playtest\requirements.txt
  <temp>\venv\Scripts\python.exe playtest\worker.py --download --model small
  ```

- Set `PLAYTEST_WORKER` to the retained `playtest\worker.py` or use the packaged
  `share\playtest-deck\worker.py` layout. Confirm `WorkerAdapter` and the retained worker provide
  explicit segmentation, do not download a model automatically, and handle timeout, cancellation,
  retry and offline-model failure. Confirm a failed take retains its audio.
- Test offline operation after the explicit download. For negative offline-model checks use a
  disposable model location or disposable account; do not damage the developer's model cache.

### CLI, generated launchers and shortcuts

- Exercise `playtest-deck-cli` and generated `LauncherGenerator` wrappers from another working
  directory and from paths with spaces/non-ASCII characters. Verify `status`, `start <project>`,
  `dictate`, `screenshot`, `positive`, `bug`, `end`, `report` and `retry` as applicable.
- Verify repeated transport retries keep the same `--request-id` and return the cached/stale
  response without a second execution, while distinct presses execute in order.
- Verify capture commands do not steal focus while Show and Report Bug deliberately can.
- Exercise denied or unavailable global shortcut bindings and confirm the CLI remains usable. Use
  the Windows no-console `playtest-deck-launcher.exe` and the Windows MiraBox launcher path.

### Physical MiraBox sequence

With a configured project and real MiraBox hardware, run start-game, dictate, capture twice, dictate
again, capture, end-test. Expect two committed entries: one voice note with two images and one
separate screenshot, with no cancelled shot or missing link. Check `playtest-deck-cli status` and
the generated report. If hardware is unavailable, record it pending rather than inferring device
support from protocol tests.

Record observed results in `docs/qualification-checklist.md` and `docs/migration-status.md`.

## Section 3: Windows Packaging, Opt-In Startup And Retirement Gate

### Stage and test the Windows package (G3 Windows portion)

```powershell
cmake --build --preset dev --target package-windows
```

The staged package is `solution\package\windows\` with `bin\playtest-deck.exe`,
`bin\playtest-deck-cli.exe`, `bin\playtest-deck-launcher.exe`, deployed Qt runtime/plugins and
`share\playtest-deck\worker.py` plus `requirements.txt`. Verify `windeployqt` deployed the needed Qt
multimedia/platform plugins beside the executables and that the worker resolves from the packaged
layout.

Test the staged package from a clean disposable Windows account, ideally from a path containing
spaces and non-ASCII characters: tray launch (`--tray`), second launch activates the live owner,
CLI/IPC, tray, capture plugin availability, audio/multimedia plugins and worker resolution. Record
observed results and resolve the Windows portion of G3 in `docs/migration-status.md` and
`README.md`. The Linux AppDir/AppImage G3 result remains pending for a Linux desktop agent.

### Opt-in startup with G4 authorization

On a disposable account (or the authorized developer desktop only when necessary), verify through
Diagnostics and the registry:

- Enable startup once; confirm exactly one mechanism exists
  (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run` value `PlaytestDeck`) and no microphone
  activates at sign-in.
- Disable startup and confirm the value is removed.
- Verify second launch activates the existing owner, upgrade/relocation behaviour, safe shutdown and
  uninstall preserve user data.
- Disable the legacy recorder before enabling native opt-in startup and regenerate native bindings.
  Record observed results in the checklist and migration status. Linux systemd/XDG startup checks
  remain pending on Linux.

### Legacy retirement only after the gate passes

Do not start this step until semantic parity, regression coverage and the final acceptance playtest
have passed. Then follow plan section 3 step 3:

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
4. Rerun the plan Verification commands and native CTest after removal. Commit the retirement change
   separately.

## Section 4: Final Acceptance And Handoff

1. On a clean disposable account with the staged package and configured project, run the original
   final acceptance playtest. The continuation plan requires five committed entries in press order:
   a two-image note, a standalone image, an annotated image, an interrupted/resumed note and a
   separate bug, with no cancelled shot, leaked pixels/audio or missing links. Restart offline and
   reopen the portable report; repeat device/capture/worker failures and record recovery.
2. Update `docs/migration-status.md` with the actual phase, files, observed commands/results,
   unresolved gates and next task. Update `README.md` for the final target/source map and verified
   release instructions. Preserve historical probe measurements as historical, not current platform
   qualification.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Update `docs/qualification-checklist.md` only for observed rows.
4. Retire the continuation plan only after all sections and authorized handoff are complete. If
   Linux/Wayland rows remain pending, keep the plan and cut it down to only the remaining work per
   the `plan-doer` skill rather than deleting it. Keep the original migration reference.

## Reporting Back

Report the commits made (short hash and subject), what changed per plan section, every deviation or
still-pending row, and the exact verification results. Do not report a pending physical, hardware,
clean-account or Linux/Wayland row as passed from synthetic or offscreen evidence.
