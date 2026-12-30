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

**Progress:** On 2026-12-30 the Fedora 41 dev container with GCC 14.3.1 and system Qt 6.8.3
configured and built the native tree, passed 13/13 offscreen CTest, passed the Linux packaging
script checks, staged and inspected AppDir version 0.2.0, and passed an offscreen `AppRun --tray`
plus staged CLI `status`/shutdown smoke from a path with spaces and non-ASCII characters. The
Flatpak bundle built with flatpak-builder 1.4.4 and Flatpak 1.16.1 against
`org.kde.Platform`/`org.kde.Sdk` 6.8, installed into disposable user/state directories, and its
bundled runtime and manifest-verified offline probe passed. `linuxdeploy` was unavailable, so no
AppImage was produced. No clean Linux account, real graphical session, tray, audio device,
portal/PipeWire, startup/sign-in or Linux final acceptance was observed. Evidence is recorded in the
qualification checklist, migration status, capture matrix and KI-3; the work below remains.

### 1. Produce and smoke-test an AppImage

1. Decide with the user whether to install `linuxdeploy` (or provide an equivalent tool) on the
   Linux host. Installing system/helper components or promoting AppImage as a deliverable still
   requires explicit approval.
2. With approval, build `cmake --build --preset dev --target package-linux` into a disposable output
   directory, produce the AppImage, and repeat the space/Unicode-path offscreen `AppRun --tray`, CLI
   `status` and shutdown smoke on the AppImage contents. Inspect the AppImage for the product, CLI,
   `playtest-deck-worker`/worker assets, model manifest, speech fixture, desktop entry, icon and
   version metadata.
3. If approval is withheld or `linuxdeploy` is still unavailable, record that no AppImage exists and
   keep KI-3 open.

### 2. Complete live Linux desktop checks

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
4. On the same disposable desktop or clean account, run the installed Flatpak/AppDir against a real
   tray and multimedia stack. Observe tray startup, audio/multimedia device availability, private
   IPC and, where applicable, portal/PipeWire behavior separately. Record whether
   `--filesystem=home` and `--share=network` are needed for the observed paths; do not change finish
   arguments or enable production Wayland capture.

### 3. Record remaining evidence and update qualification

1. Append the remaining observed Linux commands, host/session, results and residual gaps to the
   **Release readiness evidence** tables in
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
  `--filesystem=home` and `--share=network`. Section 2 step 4 observes the current behavior only and
  leaves the finish arguments unchanged pending a user decision.
- **AppImage packaging:** producing an AppImage requires `linuxdeploy` on the Linux host. Installing
  system/helper components or promoting AppImage as a deliverable needs user approval; section 1
  records absence and keeps KI-3 open until then.
- **Linux desktop hosts:** Bazzite 45 and Fedora KDE hosts may be unavailable; sections 2–3 record
  what the provided host actually observes and leave KI-3/KI-4/KI-5/KI-6/KI-11 open for missing
  hosts or sign-in events.
- **Clean Linux account:** the G3 dependency checks, live startup/sign-in and Linux final acceptance
  require a disposable clean account or graphical session that is not available to the container
  agent.

## Verification

Remaining commands, run on the Linux host with Qt 6.8.3 and disposable home/XDG/model directories:

```sh
cmake --build --preset dev --target package-linux
# With approval only:
linuxdeploy --appdir solution/package/linux/PlaytestDeck.AppDir --output appimage
native/deploy/build-flatpak.sh <disposable-output-dir>
```

Live checks use the installed Flatpak or AppDir in a disposable graphical session or clean account.
Do not add tests, run browser automation, recover real sessions, change login settings, install
system components or modify Flatpak permissions as part of these checks.

| Manual scenario                                                | Expected result                                                                                                                                     |
| -------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Launch a produced AppImage from a space/Unicode path offscreen | Tray/process stays alive, CLI `status` is accepted over private IPC, shutdown leaves no project/worker/recording process; version metadata matches. |
| Launch the installed Flatpak on a real desktop                 | Real tray and audio/multimedia startup work, private IPC is accepted, and portal/PipeWire results are recorded separately without changing G2.      |
| Enable then disable Linux startup through Diagnostics          | Exactly one systemd user unit or XDG autostart mechanism appears, then is removed; no machine-wide daemon is created.                               |
| Sign out and in with startup enabled, where host permits       | One hidden tray process starts with no project, worker, recording or microphone activation; record KI-4 only if observed.                           |
| Check Wayland capture with production settings                 | Production Wayland capture remains disabled under G2; no full-screen or Qt display fallback occurs; KI-6/KI-5 stay open as applicable.              |
