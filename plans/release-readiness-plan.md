# Playtest Deck release readiness — remaining work

Progress updated · 30 December 2026

Milestones 1, 2, 3 and 4 and the code/CI/local-check part of milestone 5 are implemented. Milestone
4 retired the legacy Node/web production path under explicit user authorization; scope, parity
mapping and deletion-gate evidence are in `docs/node-retirement-parity.md`, and KI-10 is resolved.
Commands and observations are in `docs/qualification-checklist.md` under **Release readiness
evidence**. Changes remain uncommitted in the working tree as required by this plan's working rules.

Linux host checks moved to [the Linux release checks plan](linux-release-checks-plan.md); this plan
retains the Windows/host release-candidate handoff. The Linux build, AppDir and Flatpak runtime
checks are recorded; the AppImage decision, clean-account dependency check, live tray/audio/portal
and startup/sign-in checks remain in that plan. The release decision and accepted gaps stay in
force: hold the general release until manual qualification and KI-9 acceptance finish; keep the
Windows release candidate first; keep Linux testing builds with explicit limitations; production
Wayland capture stays disabled under G2. Use disposable config/session/model directories, never
recover user sessions, redact paths in logs, and do not change login settings, run the real
installer on the developer account, publish or commit as part of this plan.

## Host and manual qualification remaining

1. Run the updated GitHub Actions workflow remotely and confirm clean-runner staging, version
   checks, packaged worker launch, fixture access, launcher checks and unsigned artifact upload.
2. Run the Windows MSI release-candidate walkthrough on a clean account without Node, Python or a
   checkout, leaving startup disabled:
   - Install the MSI; create two projects with distinct boundaries and rename the first.
   - Without a model, take a standalone shot and file a typed bug with freehand markup; inspect
     saved evidence and verify the dialog was excluded.
   - Install speech through Settings; cancel once, retry and disconnect networking after install;
     restart and dictate a note with two screenshots; stop, capture while transcription is pending,
     dictate a bug comment; verify image ownership, report links and audio after restart.
   - Generate MiraBox buttons; start via hardware and verify ordinary captures preserve focus and
     Bug opens the dialog; exercise stale start keys after project deletion; log physical hardware
     checks separately from CLI simulation.
   - Inject a failed final save, recover and verify a single completion; delete the last project and
     restart to open its retained report; upgrade from the previous MSI and verify existing
     sessions, models and preferences; uninstall without deleting personal data.
   - Record results against KI-9; keep KI-1, KI-2 and KI-7 explicit where unverified and keep KI-3
     through KI-6, KI-8 and KI-11 tied to their documented platform restrictions.
3. Release-specific unverified checks: verify the highest actually distributed MSI inventory;
   upgrade from the prior distribution on a disposable account; real GUI Retry Save and quit
   timeout; physical hardware start while the project dialog is open; read-only install folder;
   switching models with pending jobs; first real transcription after closing Settings without
   restart; 1366×768 at 150% scaling; clean-account legacy import/migration and no network activity
   at login/startup/ordinary recording.
4. Complete the remaining Linux checks and evidence in
   [the Linux release checks plan](linux-release-checks-plan.md): AppImage/linuxdeploy decision,
   clean-account package dependency check, live tray/audio/portal/PipeWire, startup/sign-in and
   accepted Linux gaps.

## Decision gates

- **Flatpak permissions and AppImage packaging:** owned by
  [the Linux release checks plan](linux-release-checks-plan.md); finish-args and linuxdeploy
  installation are not changed without user approval.
- **Release-candidate qualification:** clean-account MSI install/upgrade/uninstall, real hardware,
  remote CI and Linux desktop checks require user/host access and remain unverified until recorded
  in the qualification checklist.
