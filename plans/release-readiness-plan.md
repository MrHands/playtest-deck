# Playtest Deck release readiness — remaining work

Progress updated · 30 December 2026

Milestones 1, 2, 3 and the code/CI/local-check part of milestone 5 are implemented. Detailed
commands, observations and remaining manual checks are recorded in `docs/qualification-checklist.md`
under **Release readiness evidence**. Changes are left uncommitted in the working tree as required
by this plan's working rules.

The original release decision and accepted gaps remain in force: hold the general release until
manual qualification and KI-9 acceptance finish; keep the Windows release candidate first; keep
Linux testing builds with explicit limitations; production Wayland capture stays disabled under G2.
Read `AGENTS.md`, `KNOWN-ISSUES.md`, `docs/migration-status.md`, `docs/capture-matrix.md` and
`docs/qualification-checklist.md`. Use disposable config/session/model directories, never recover
user sessions, redact paths in logs, and do not change login settings, run the real installer on the
developer account, publish or commit as part of this plan.

## 4 · Retire Node in a separate, reversible change (blocked)

Do not delete the `playtest` directory wholesale. The native executable, tests, IDE and distribution
paths still consume files inside it. Implement only after a separately authorized KI-10 removal
scope; record that scope and parity evidence before editing the conflicting keep-legacy instructions
in `AGENTS.md`.

- Move `playtest/worker.py` and `requirements.txt` to `worker/` and update `package-windows.ps1`,
  `package-linux.sh`, `setup-worker.sh`, the Flatpak manifest, `.vscode` tasks, developer setup and
  MSI required-file assertions. Preserve the installed `share/playtest-deck` contract unless
  replaced by a bundled executable.
- Move `playtest/fixtures/sessions` to `native/testsupport/fixtures/sessions` and update
  `native/tests/CMakeLists.txt`, report tests, fixture references and documentation; keep
  schema-less, 1, 2 and future-schema cases.
- Remove the legacy current-directory worker lookup expectations around `native/tests/audiotest.cpp`
  (already updated for the centralized runtime resolver) and keep
  `native/testsupport/fakeworker.py`.
- Remove `playtest/*.mjs`, legacy tests/fake worker, `notify.ps1`, `screenshot.ps1`, old service,
  token setup and `web/` only after parity evidence. Preserve native deployment scripts and
  launchers; replace or remove the old preview image reference.
- Remove `package.json`, `package-lock.json`, `prettier.config.js` and the Node CI job after version
  migration. Audit `.devcontainer`, `.vscode`, `.gitignore` and lint tasks; retain any independent
  tool only if still used and documented.
- Make the native app the sole installation path in README, `AGENTS.md`, KI-10, migration status and
  qualification checklist while keeping historical evidence dated. Document stopping legacy
  automation, importing config, retaining media and regenerating MiraBox buttons.
- Parity record: map each of the 12 old tests to a named native test or explicit retired behaviour;
  preserve ordered notes, multiple images, independent capture failures, audio retry, interrupted
  jobs, persistent worker reuse, historical report links, fixture immutability and future-schema
  protection. Replace the browser-auth test with private local IPC tests and a no-HTTP-listener
  package check. Do not restore legacy automatic rewriting of historical sessions.
- Deletion gate: stage and test a native-only tree on a clean runner without project npm setup; run
  the acceptance sequence and record exceptions; search active scripts/docs for old paths, Node
  invocations, tokens, legacy ports and service names; inspect package contents; update KI-10 only
  once evidence is recorded; keep removal independently revertible through Git.

## 5 · Qualify the artifacts users will receive (manual and remote work remains)

CI workflow `.github/workflows/test.yml` now stages the private Windows worker runtime, builds and
inspects the MSI, checks relocated worker/fixture/launcher, stages Linux package contents and
uploads unsigned test artifacts. Local checks for milestone 5 are recorded in the qualification
checklist. Still to do on real hosts/accounts:

1. Run the updated GitHub Actions workflow remotely and confirm clean-runner staging, version
   checks, packaged worker launch, fixture access, launcher checks and artifact upload.
2. On Linux with Qt 6.8.3 run the repository build contract, build `package-linux`, inspect the
   AppDir and verify Flatpak separately. Revisit Flatpak home access and network scope before
   promoting that build. Do not enable the rejected Qt display fallback.
3. Run the Windows MSI release-candidate walkthrough on a clean account without Node, Python or a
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
4. Release-specific unverified checks from milestones 1–3: verify highest actually distributed MSI
   inventory; upgrade from the prior distribution on a disposable account; real GUI Retry Save and
   quit timeout; physical hardware start while the project dialog is open; read-only install folder;
   HTTP failure, switching models with pending jobs, first real transcription after closing Settings
   without restart; 1366×768 at 150% scaling; clean-account legacy import/migration and no network
   activity at login/startup/ordinary recording.

## Decision gates

- **KI-10 / milestone 4:** Node retirement needs separately authorized scope and parity evidence
  before removing legacy files or changing keep-legacy instructions; this plan only plans removal.
- **Release-candidate qualification:** clean-account MSI install/upgrade/uninstall, real hardware,
  Linux desktop and Flatpak checks require user/host access and remain unverified until recorded in
  the qualification checklist.
