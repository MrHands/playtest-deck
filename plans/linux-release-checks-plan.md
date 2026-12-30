# LINUX RELEASE CHECKS PLAN

## Scope

This plan implements the Linux-host qualification checks deferred by
[RELEASE READINESS PLAN](release-readiness-plan.md) and the accepted Linux gaps in
[KNOWN-ISSUES](../KNOWN-ISSUES.md) (KI-3, KI-4, KI-5, KI-6 and KI-11). The design and evidence
sources are [CAPTURE MATRIX](../docs/capture-matrix.md),
[QUALIFICATION CHECKLIST](../docs/qualification-checklist.md),
[MIGRATION STATUS](../docs/migration-status.md) and the packaging/startup code under `native/`. It
records measured Linux build, package, Flatpak, startup and procedural observations and updates only
the Linux evidence rows. It does not enable production Wayland capture under G2, add a Qt display
fallback, change Flatpak permissions, publish artifacts or change Windows behavior.

**Progress:** The Linux AppDir staging script and its shell checks ran only under Git Bash on
Windows, and the CI `native-linux` job stages and inspects the AppDir without a recorded remote run.
A real Linux-host build, AppImage, Flatpak execution on a clean Linux account, live startup/sign-in
and Linux final acceptance have not been observed.

### 1. Prepare a disposable Linux host

1. Use a Linux host or the `.devcontainer` Fedora 41 image with Qt 6.8.3 and the matching GCC/Clang
   compiler. Install only what the host already permits for verification; do not install system
   components, change login settings or open real sessions. Record OS, kernel, desktop session,
   compiler and `Qt6Core_VERSION`/`qmake -query QT_VERSION` in the
   [CAPTURE MATRIX](../docs/capture-matrix.md) host table if it is a new host.
2. Create disposable `HOME`, `XDG_CONFIG_HOME`, `XDG_DATA_HOME`, `XDG_CACHE_HOME`, `XDG_RUNTIME_DIR`
   and model/cache directories outside the repository and outside any real Playtest Deck data. Never
   point `PLAYTEST_MODEL_CACHE`, `--config` or session roots at live sessions.
3. Confirm the current G2 decision from [CAPTURE MATRIX](../docs/capture-matrix.md): production
   Wayland capture stays disabled and the Qt display path stays non-qualified. No Linux check may
   substitute another display or enable the rejected fallback to make a row pass.

### 2. Build and run the native Linux contract

1. Configure and build from a clean `solution/` or temporary build directory with the repository
   contract: `cmake --preset dev -DCMAKE_PREFIX_PATH="<Qt 6.8.3 prefix>"`,
   `cmake --build --preset dev --parallel 1`.
2. Run `ctest --preset dev --output-on-failure` offscreen. It must pass all registered native tests,
   including `deploy-linux-scripts`, `audio-core`, `session-core`, `report-core`, `project-ui`,
   `instance-core`, `cli-core`, `capture-core` and `capture-boundary`.
3. Run the Linux packaging script check directly under the real Linux shell:
   `bash native/deploy/test-package-linux.sh`. Confirm it covers missing inputs, unrelated owned
   destination refusal, spaces in paths, invalid versions, source-root refusal, missing native
   version manifest and the clean package without `package.json`/Node metadata.
4. Check the native-only source tree contains no legacy `web/`, `playtest/*.mjs`, token setup, `npm`
   invocation or `package.json` in active scripts, and record any remaining historical documentation
   references only as dated history.

### 3. Stage and inspect the Linux AppDir

1. Build `cmake --build --preset dev --target package-linux` after building the GUI and CLI
   prerequisites. Inspect `solution/package/linux/PlaytestDeck.AppDir` for: `usr/bin/playtest-deck`,
   `usr/bin/playtest-deck-cli`, `AppRun`, `usr/share/playtest-deck/worker.py`,
   `usr/share/playtest-deck/requirements.txt`, `usr/share/playtest-deck/model-manifest.json`,
   `usr/share/playtest-deck/fixtures/speech/transcription-check.wav`,
   `usr/share/applications/playtest-deck.desktop`,
   `usr/share/icons/hicolor/scalable/apps/playtest-deck.svg` and the owned marker
   `.playtest-deck-package`.
2. Confirm the staged `usr/share/playtest-deck/manifest.json` version equals
   `solution/native/playtest-deck-manifest.json` and the package marker version, and that the AppDir
   contains no legacy `web/`, token, service or Node files.
3. Copy the AppDir to a temporary path containing spaces and non-ASCII characters. Run
   `AppRun --tray` with an offscreen platform and the disposable environment from section 1, then
   verify the staged CLI returns an accepted `status` response over private local IPC and shutdown
   leaves no project, worker or recording process. Do not install the AppDir on the developer
   account or modify login settings.
4. Check whether `linuxdeploy` is available on the host. If present, produce an AppImage into the
   disposable build directory and repeat the offscreen launch/status smoke; if absent, record that
   no AppImage was produced and keep KI-3 open. Do not install `linuxdeploy` without user approval.

### 4. Build and inspect the Flatpak

1. Run `native/deploy/build-flatpak.sh <disposable-output-dir>` with the `org.kde.Platform//6.8`
   runtime/SDK and record the builder, runtime and SDK versions. Inspect the bundle for the product,
   CLI, `playtest-deck-worker`, `worker.py`, `requirements.txt`, `model-manifest.json`, the speech
   fixture and the bundled Python wheels/venv.
2. With disposable Flatpak user/state directories (or a clean test account), install the bundle
   without changing the developer account's normal Flatpak state. Verify `playtest-deck-cli status`
   through the Flatpak command wrapper, tray/multimedia dependency startup and the bundled worker
   interpreter. Run
   `flatpak run --command=playtest-deck-worker io.github.MrHands.PlaytestDeck --mode runtime` from
   an unrelated working directory and record the exact output.
3. Run the bundled worker offline probe against a temporary verified model directory and the bundled
   `transcription-check.wav`, using the same device, compute type, language and expected phrase as
   the packaged probe, with networking unavailable after installation. Record whether Flatpak's
   `--filesystem=home` and `--share=network` were needed to reach the temporary model and fixture;
   do not change the finish arguments in this plan.
4. Record portal/PipeWire, tray, IPC and multimedia results separately. Production Wayland capture
   remains disabled under G2; a Flatpak smoke does not qualify Wayland capture or Linux final
   acceptance.

### 5. Check live Linux startup and accepted desktop gaps

1. On a disposable Linux graphical session or clean account, use Diagnostics to enable startup and
   verify exactly one mechanism: the graphical-session systemd user unit preferred, otherwise the
   XDG autostart file. Confirm no machine-wide daemon or startup unit appears and that disabling
   removes the chosen mechanism.
2. If the host permits a sign-out/sign-in cycle, observe one hidden tray process with no project,
   active worker, recording or microphone activation, then disable startup. If sign-in cannot be
   observed, record KI-4 as still open rather than passing it.
3. Record the installed desktop session and compositor. For Wayland, confirm production capture is
   disabled and no fallback occurs; for X11, record only actually observed legacy behavior. Fedora
   KDE remains KI-11 unless observed on a Fedora KDE desktop. KI-5 Linux final acceptance cannot be
   claimed while no supported production Linux capture mode exists.

### 6. Record evidence and update qualification

1. Append the observed Linux commands, build/Qt versions, host/session, results and residual gaps to
   the **Release readiness evidence** tables in
   [QUALIFICATION CHECKLIST](../docs/qualification-checklist.md) and dated observations in
   [MIGRATION STATUS](../docs/migration-status.md). Update
   [CAPTURE MATRIX](../docs/capture-matrix.md) only for rows actually observed.
2. Update KI-3, KI-4, KI-5, KI-6 and KI-11 in [KNOWN-ISSUES](../KNOWN-ISSUES.md) only where the
   recorded evidence closes or narrows the specific gap. Keep every unobserved clean-account,
   portal/PipeWire, tray, startup or Wayland limitation explicit and do not turn a synthetic or
   developer-host run into an acceptance pass.
3. Report the remaining user-only checks in the updated
   [RELEASE READINESS PLAN](release-readiness-plan.md): clean-account package dependency check,
   interactive sign-in/startup, Flatpak permission decision, AppImage/linuxdeploy decision and Linux
   final acceptance under a future supported capture mode.

## Decision gates

- **Flatpak permissions:** `native/deploy/flatpak/io.github.MrHands.PlaytestDeck.yml` currently has
  `--filesystem=home` and `--share=network`. The release plan requires revisiting home access and
  network scope before promoting Flatpak. This plan records observed behavior and leaves the finish
  arguments unchanged pending a user decision; section 4 step 3 checks only the current behavior.
- **AppImage packaging:** producing an AppImage requires `linuxdeploy` on the Linux host. Installing
  system/helper components or promoting AppImage as a deliverable needs user approval; section 3
  step 4 records absence and keeps KI-3 open until then.
- **Linux desktop hosts:** Bazzite 45 and Fedora KDE hosts may be unavailable; sections 3–5 record
  what the provided host actually observes and leave KI-3/KI-4/KI-5/KI-6/KI-11 open for missing
  hosts or sign-in events.

## Verification

Run on the Linux host with Qt 6.8.3 and the disposable environment from section 1:

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH="<Qt 6.8.3 prefix>"
cmake --build --preset dev --parallel 1
ctest --preset dev --output-on-failure
bash native/deploy/test-package-linux.sh
cmake --build --preset dev --target package-linux
native/deploy/build-flatpak.sh <disposable-output-dir>
```

Do not add tests, run browser automation, recover real sessions, change login settings, install
system components or modify Flatpak permissions as part of these checks.

| Manual scenario                                          | Expected result                                                                                                                        |
| -------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| Launch copied AppDir from a space/Unicode path offscreen | Tray/process stays alive, CLI `status` is accepted over private IPC, shutdown leaves no project/worker/recording process.              |
| Inspect AppDir and Flatpak contents                      | Manifest versions match; worker, model manifest, fixture, desktop entry/icon and runtime assets exist; no legacy web/Node/token files. |
| Run Flatpak `--mode runtime` and offline probe           | Bundled interpreter imports faster-whisper/av; offline probe with a temporary verified model and bundled fixture returns `ok: true`.   |
| Enable then disable Linux startup through Diagnostics    | Exactly one systemd user unit or XDG autostart mechanism appears, then is removed; no machine-wide daemon is created.                  |
| Sign out and in with startup enabled, where host permits | One hidden tray process starts with no project, worker, recording or microphone activation; record KI-4 only if observed.              |
| Check Wayland capture with production settings           | Production Wayland capture remains disabled under G2; no full-screen or Qt display fallback occurs; KI-6/KI-5 stay open as applicable. |
