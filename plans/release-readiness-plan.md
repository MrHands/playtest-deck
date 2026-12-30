# Playtest Deck release readiness

Kilo Code handoff · 30 December 2026 · destination `plans/release-readiness-plan.md`

[Source reviewed at 5aee548](https://github.com/MrHands/playtest-deck/tree/5aee548a4f9826a246c474e4cabbd50cecd58db9).
Reconcile newer commits before starting. References below are relative to that snapshot. This is a
review and implementation plan. No source changes have been applied.

## Release decision

Hold the general release until a fresh Windows user can create a project, capture a session, enable
local transcription without terminal commands, and reopen a saved report after restarting offline.
Prioritize a Windows release candidate. Keep Linux builds available for testing with explicit
limitations. The repository records production Wayland capture as disabled under G2. Do not silently
substitute full-screen capture or advertise equivalent Wayland support.

**Highest priority:** correct false success signals and decouple MSI versioning before removing
anything. Then deliver CRUD and transcription setup as independently testable changes. Retire the
Node application only after proving the native package works without a checkout.

## Evidence and scope

Reviewed the native application, storage, session controller, worker adapter, diagnostics, launcher
generation, Python worker, packaging, CI, repository guidance and known issues. The supplied Windows
screenshot shows the worker script present and its Python executable missing. It establishes nothing
about the presence of the model weights.

Ran `node --test playtest/tests/*.test.mjs` on the downloaded revision. All 12 passed with zero
skips. CMake was unavailable in the review environment, so native findings are from source
inspection. No local Windows install, model download, physical MiraBox or Wayland test was
performed. Reproduce the findings below with temporary profiles and synthetic media before changing
behaviour.

| Priority | Source evidence                                                                                             | User or release impact                                                                                                                                                                   |
| -------- | ----------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| P0       | native/core/sessioncontroller.cpp:200–211, 243–253, maybeFinalize                                           | save() returns false on failure, but the caller still announces completion and leaves Complete in memory.                                                                                |
| P0       | native/deploy/build-windows-msi.ps1:70–91 and native/deploy/CMakeLists.txt:25–47                            | The normal target supplies no version. The script reads package.json (0.1.1) or falls back to 0.0.0. Root CMakeLists.txt declares 0.1.0.                                                 |
| P0       | native/audio/workeradapter.cpp:49–69, native/storage/projectstore.cpp:17–40 and native/app/main.cpp:128–146 | The working directory can select the worker script, interpreter and first-run config before packaged defaults. Launch location can change which code and settings run.                   |
| P0       | native/ui/diagnosticsdialog.cpp:244–274 and playtest/worker.py                                              | The offline check imports two modules. It never loads the selected model, validates compute settings or decodes audio. The visible setup recipe leaves the model download commented out. |
| P1       | native/app/main.cpp:62–66, 158–171 and native/ui/mainwindow.cpp:327–330, 533–575                            | First launch seeds Demo, an empty store recreates it, and the selector is populated once. Deleting the last project would not survive restart.                                           |
| P1       | native/deploy/package-windows.ps1:8–25 and package-linux.sh:7–19                                            | Both staging scripts recursively clear a supplied destination before verifying all inputs. A wrong destination or incomplete build can destroy prior output.                             |
| P1       | native/app/main.cpp:616–629 and native/storage/sessionstore.cpp:537–550                                     | Quit ignores the write-drain result. A timeout is indistinguishable from success at this call site. Actual data loss was not reproduced.                                                 |
| P1       | .github/workflows/test.yml, README.md:1–15, 150–169                                                         | CI runs native offscreen tests but never stages the deliverables. The README leads new users to the old application.                                                                     |
| P2       | native/ui/diagnosticsdialog.cpp around line 200 and KNOWN-ISSUES.md KI-1                                    | Diagnostics describes exclusive-game checks as pending while the recorded Windows evidence includes a pass on one host. Build qualification text can go stale inside the app.            |

## Working rules for Kilo Code

Read AGENTS.md, KNOWN-ISSUES.md, docs/migration-status.md, docs/capture-matrix.md and
docs/qualification-checklist.md. Follow repository C++ conventions, target boundaries and Qt 6.8.x
constraint. Use a disposable config, session root and model cache. Never recover actual user
sessions in tests. Keep paths in logs redacted. Do not change login settings, run the real installer
on the developer account, publish or commit as part of this plan.

Keep a short evidence table in the qualification checklist for each milestone with build, OS,
command, observed result and remaining manual checks. Preserve accepted gaps. KI-10 is a separate
retirement decision. The request here is to plan removal. When assigned to implement removal, record
that scope and its parity evidence before updating the conflicting keep-legacy instructions in
AGENTS.md.

### 1 · Make the release and save paths trustworthy

**1A. Version and staging**

- Inventory the highest MSI version actually distributed. Set one native product version in root
  CMake at least as high as the current package metadata and increment for an upgrade over any
  distributed build. Feed PROJECT_VERSION to the Qt application, package manifest, artifact names
  and MSI target explicitly. Direct script invocations should require a version or read the
  generated native manifest. Remove the fallback and Node lookup. Preserve installer upgrade
  identity.
- Add target dependencies for the GUI, CLI and Windows launcher so a clean package target builds its
  prerequisites. Check executables, worker assets and deployment tools before touching existing
  output. Stage in a new directory under the build tree. Refuse unowned destinations, source roots
  and redirected paths outside staging. Swap successful output into place, retaining the previous
  build on failure.
- Test missing inputs, an unrelated directory with a sentinel file, spaces in paths, invalid
  versions and a clean package without package.json. Inspect the built MSI version and perform an
  upgrade from the prior distribution on a disposable account.

**1B. Persistence**

- In maybeFinalize, persist a candidate completed state and only then publish success. On failure
  retain a recoverable finalizing state, clear any uncommitted completion timestamp and expose Retry
  Save. Avoid an automatic retry loop. Check the report-export path separately. If only session.json
  is durable, say “Session saved” until the report has been successfully written.
- Audit callers of save() that return success after ignoring failure. Prioritize end-session, bug
  drafts and media edits. Reuse SessionStore::setAtomicWriter to inject failures. Assert no saved
  notification or duplicate entry, then restore writes, retry and reload.
- Handle pending writes before irreversible application shutdown. Stop accepting actions, surface
  failed writes and handle a false waitForWrites result. Test delayed writers and recoverable
  restart using a short injected timeout. Keep the GUI responsive.

**Exit:** failure injection shows one accurate failure followed by one success on retry. Both
staging scripts preserve unrelated files. Native version survives removal of package metadata.

### 2 · Project management from the main window

**User flow.** Put **Manage projects…** beside the project selector. When empty, show **Create your
first project** and **Import existing configuration…**. Keep Review available. Disable Start and
project-specific settings until a selection exists. Keep existing Demo projects intact. Never guess
whether a user has real recordings under that name.

1. Add a project editor to native/ui with display name, generated editable ID on creation, optional
   Git folder picker, optional transcription vocabulary prompt and the existing
   edit-every-screenshot preference. Show the fixed session location and capture boundary summary.
   Allow clearing the boundary explicitly. A missing repository produces a warning and leaves
   non-Git use available.
2. Keep storage rules in ProjectStore. Implement create, lookup/list, update and remove using a
   candidate store, validation, QSaveFile commit and only then replacement of live state. Emit one
   refresh through the owning controller. Preserve recording, whisper, legacy output, unrelated
   boundaries and unknown compatible settings. Test config write failure with a valid prior file.
3. Keep IDs immutable after creation. Reuse validId with its 1–63 character slug format. Reject
   duplicates, reserved Windows device names and IDs already owned by retained history or retired
   launchers. Offer a generated suffix. Labels can contain Unicode. When labels coincide show IDs in
   the list. Never rename session directories on label changes.
4. Replace both Demo creation paths in native/app/main.cpp. Distinguish missing config, valid empty
   projects and malformed data. On invalid config offer recovery or choosing another file without
   overwriting the original. Make legacy import explicit, resolve relative paths from the selected
   file and retain read-only legacy history.
5. On successful mutation repopulate the combo with signals blocked, select by ID, persist last
   selection and refresh tray, controller status, settings and launcher availability.
   SessionController::projectPrompt currently reads the live project. Snapshot the prompt and label
   for new sessions so retries after edits remain reproducible. Define a backward-compatible
   fallback for old sessions with no stored prompt.
6. **Delete project** removes configuration only. Show the project name, location and
   retained-session count. State “Your recordings and reports will stay on disk.” Never recursively
   delete media. Keep history discoverable via ReviewWindow::readAll paths even after removing the
   last project. Remove its captureBoundaries entry and editEveryScreenshot/<id> preference after
   commit. Reserve retired IDs so existing hardware keys cannot start an unrelated game.
7. Reject edits or removal affecting an active project, unresolved draft or outstanding job at the
   controller boundary, including hardware starts while a dialog is open. Explain the specific
   dependency. Refresh generated MiraBox mappings on request, using a manifest to retire only
   app-owned stale shortcuts. Existing start-<id> bindings survive label edits.

**Tests:** empty → create → start → blocked delete → end → rename → restart → delete last → restart
empty → review old session. Add duplicate and reserved IDs, Unicode, two independent capture
regions, failed save rollback, retained prompt on retry, stale CLI start, and existing Demo
migration. Cover storage in session-tests and the actual dialog with offscreen Qt Test.

### 3 · Install local speech from the app

**Recommended shipping design:** stage a private, versioned CPU worker runtime with the Windows
package. Build it on CI from pinned dependencies and test it after relocation. A packaged standalone
worker executable or a redistributable private interpreter with its dependencies is acceptable.
Choose one after a packaging spike. Do not copy a developer virtual environment or install packages
into system Python. Retain the existing JSON-lines protocol and faster-whisper. Keep Flatpak's
bundled interpreter. Treat unpackaged builds as an explicit developer mode.

**Why this order matters:** a Download Model button alone would still leave the screenshot's missing
interpreter unresolved. Split runtime readiness, model availability and working inference into
separately diagnosable states.

| State                          | Primary action                                 | Expected outcome                                                                                      |
| ------------------------------ | ---------------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| Worker missing or incompatible | Repair installation / choose compatible worker | Identify missing component and show a real recovery path. No model download yet.                      |
| Runtime ready, model absent    | Install local transcription                    | Show model, estimated download and storage size, location and explicit consent.                       |
| Installing                     | Cancel                                         | Show real progress if available, otherwise stage and bytes received. Keep the previous working model. |
| Model present                  | Verify offline                                 | Load the configured model and process a bundled short speech fixture.                                 |
| Ready                          | Test dictation / change model                  | Show verified model, device and language. Switching requires a successful probe.                      |
| Failed                         | Retry / import local model / copy details      | Preserve audio and expose the failing stage with a concise remedy.                                    |

- Add a small **Local transcription** panel in Settings and a contextual first-use prompt on
  Dictate. Allow Skip. Screenshots, typed bugs and review must work without setup. Offer recording
  for later transcription with explicit wording. Never silently lose a recording or claim
  transcription is running when unavailable.
- Centralize runtime resolution across ProjectStore, WorkerAdapter, app/main.cpp and
  DiagnosticsDialog. Prefer an explicitly trusted override or an installed app-relative runtime.
  Remove automatic current-directory script, Python and config discovery from production.
  Distinguish an old auto-saved missing worker-venv path from a custom choice. Offer migration
  instead of silently replacing custom interpreters. Test launching from an unrelated folder with
  decoy files.
- Keep small, CPU, int8 as the default. Use a versioned manifest of supported model revisions,
  files, sizes and checksums. Download only after consent to a per-user local staging directory.
  Check disk space, verify files and activate atomically. Support local folder import for offline
  users. Keep incomplete files separate. Never delete unrelated shared caches. Recognize compatible
  existing cached models before asking for another download.
- Extend worker.py with explicit machine-readable install/probe modes. Ordinary inference must
  retain HF_HUB_OFFLINE and local_files_only. Pass an absolute verified model location. Use one
  asynchronous setup controller with cancellation, timeout, bounded logs and distinct exit reasons.
  Keep protocol stdout clean. Never send recordings to the downloader. Avoid shell command
  construction.
- Replace the import-only diagnostic with the same worker invocation, device, model, compute type
  and language as production. Test a known spoken phrase with tolerant matching and a known
  language, not silence alone. Verify the first real transcription after closing Settings without
  restarting. Worker options are currently set once in main.cpp:450–461. Drain active jobs and
  restart the persistent worker when changing models.
- Move long paths, raw commands and package details into expandable diagnostics. Use a scrollable
  layout and copyable redacted details. Replace hard-coded qualification prose with runtime states
  and a link to the support matrix. Test 1366×768 at 150% scaling. The primary recovery action must
  stay reachable.

**Tests:** no Python on PATH, no cache, dependencies installed but model absent, damaged file,
insufficient disk, cancelled install, failed network, read-only install folder, existing cache,
Unicode profile, wrong compute type, switching models with jobs pending, and restart without
network. Use a tiny synthetic manifest and fake worker for everyday CI. Run real packaged inference
on a release candidate with the actual model. Verify no downloads at login, startup or ordinary
recording.

### 4 · Retire Node in a separate, reversible change

Do not delete the playtest directory wholesale. The native executable, tests, IDE and all
distribution paths consume files inside it.

| Move or remove                                                                                              | Required edits                                                                                                                                                                                                                                       |
| ----------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| playtest/worker.py and requirements.txt → worker/                                                           | Update package-windows.ps1, package-linux.sh, setup-worker.sh, Flatpak manifest, .vscode tasks and developer setup. Preserve the installed share/playtest-deck contract unless replaced by a bundled executable. Check MSI required-file assertions. |
| playtest/fixtures/sessions → native/testsupport/fixtures/sessions                                           | Update native/tests/CMakeLists.txt:175, report tests, fixture references and documentation. Keep schema-less, 1, 2 and future-schema cases.                                                                                                          |
| Current-directory worker lookup                                                                             | Replace corresponding expectations in native/tests/audiotest.cpp around line 187. Keep native/testsupport/fakeworker.py.                                                                                                                             |
| playtest/*.mjs, legacy tests and fake worker, notify.ps1, screenshot.ps1, old service, token setup and web/ | Remove after parity evidence. Preserve native deployment scripts and launchers. Replace the old preview image with a native screenshot or remove the reference.                                                                                      |
| package.json, package-lock.json, prettier.config.js, Node CI job                                            | Remove after version migration. Audit .devcontainer, .vscode, .gitignore and lint tasks. Retain an independent tool only if still used and documented.                                                                                               |
| README, AGENTS.md, KI-10, migration status and qualification checklist                                      | Make the native app the sole installation path. Keep historical evidence clearly dated. Document stopping legacy automation, importing config, retaining media and regenerating MiraBox buttons.                                                     |

**Parity record:** map each of the 12 old tests to a named native test or an explicit retired
behaviour. Preserve ordered notes, multiple images, independent capture failures, audio retry,
interrupted jobs, persistent worker reuse, historical report links, fixture immutability and
future-schema protection. Replace the browser-auth test with private local IPC tests and a package
check for no HTTP listener. Do not restore legacy automatic rewriting of historical sessions to
achieve parity.

**Deletion gate:** stage and test a native-only tree first. Build on a clean runner with no project
npm setup. Run the acceptance sequence below and record exceptions. Search active scripts and docs
for old paths, Node invocations, tokens, legacy ports and service names. Inspect actual package
contents. Update KI-10 only once its evidence is recorded. Keep the removal independently revertible
through Git.

### 5 · Qualify the artifacts users will receive

Extend .github/workflows/test.yml beyond the existing Windows and Linux offscreen jobs. Add clean
staging, version checks, packaged worker launch from an unrelated directory, fixture access and
launcher checks. Produce unsigned test artifacts for verification. Keep publication separate.

Run the repository build contract with Qt 6.8.3 and the correct compiler environment.

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH="<Qt kit prefix>"
cmake --build --preset dev --parallel 1
ctest --preset dev --output-on-failure
```

On Windows build target installer-windows and inspect the staged portable bundle and MSI. On Linux
build package-linux and verify Flatpak separately. A successful offscreen run does not qualify
desktop capture.

**Release-candidate walkthrough**

1. On a clean Windows account without Node, Python or a checkout, install the MSI. Leave startup
   disabled. Create two projects. Choose distinct boundaries and rename the first.
2. With no model installed, take a standalone shot and file a typed bug with freehand markup.
   Inspect the saved evidence. Verify the dialog itself was excluded.
3. Install speech through Settings. Cancel once, retry and disconnect networking after installation.
   Restart and dictate a note with two screenshots. Stop, take another shot while transcription is
   pending, then dictate a bug comment. Verify image ownership, report links and audio after
   restart.
4. Generate MiraBox buttons. Start via hardware, verify ordinary captures preserve focus and Bug
   opens the dialog. Exercise a stale start key after project deletion. Log physical hardware checks
   separately from CLI simulation.
5. Inject a failed final save, recover and verify a single completion. Delete the last project,
   restart and open its retained report. Upgrade from the previous MSI and verify existing sessions,
   models and preferences. Uninstall without deleting personal data.
6. Record results against KI-9. Keep KI-1, KI-2 and KI-7 explicit where unverified. Keep KI-3
   through KI-6, KI-8 and KI-11 tied to their documented platform restrictions. Revisit Flatpak home
   access and network scope before promoting that build. Do not enable the rejected Qt display
   fallback.

**Immediate Kilo assignment:** implement milestone 1 only first. Demonstrate the failing-save
regression and the MSI version dependency before fixing them. Report the exact native tests, build
results and unverified checks. Then proceed through milestones 2–5 under the assigned implementation
scope.
