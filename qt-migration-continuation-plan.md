# QT MIGRATION CONTINUATION PLAN

## Scope

Implement the outstanding Phase 1 qualification, then carry out Phases 2-9 from
[PLAYTEST DECK QT MIGRATION PLAN FOR KILO CODE](PLAYTEST-DECK-QT-MIGRATION.md). That document
remains the product and behaviour specification, including its bug/microphone contract and final
acceptance playtest. This plan owns execution order; it does not replace those requirements or
change the original reference document.

One dependency is brought forward explicitly: Phase 2 recovery needs the schema 3 state/writer
foundation and the legacy future-schema guard before the first native session is persisted. Phase 8
still owns legacy review and portable export parity; Phase 9 still owns retirement. This avoids an
extra throwaway storage format and keeps `session.json` authoritative throughout.

Read [DEVELOPER INSTRUCTIONS](AGENTS.md), [QT MIGRATION STATUS](docs/migration-status.md),
[CAPTURE EVIDENCE MATRIX](docs/capture-matrix.md) and `README.md` before implementation. Preserve
unrelated edits and recordings throughout. Respect the decision gates below, especially the current
Phase 1 stop in `AGENTS.md`.

The previously planned cleanup (one class per header/implementation pair and explicit per-project
CMake ownership) is complete and committed; it left probe controls, labels, geometry, command flags,
capture timing, bounded buffers, worker affinity, generation checks and failure modes unchanged. Its
visual reference is `native/probe/main.cpp`. For the product UI, preserve the large colourful
buttons, labels/icons and observation feed referenced by `web/index.html`, `web/deck.css` and
`web/keys.js`; only the documented Report Bug workflow intentionally changes the old Bug action.
Keep the Node/web app runnable until the Phase 9 parity/retirement gate passes. Keep Widgets out of
core logic, all data local, microphone activation explicit, and every capture bounded to its
authorized source before any file is written. Do not silently fall back to a different source.

**Progress:** Structural cleanup is complete and committed (`32d68f9`, `9628669`) after planning
started at clean commit `736ce5e`; each native project now owns its explicit CMake sources and the
probe paths are under `native/probe/`. Phase 1's probe, native tests and sanitized legacy fixtures
exist. Windows development evidence uses Qt 6.11, not qualified Qt 6.8; Qt 6.8.x build/capture
evidence, Linux, consent/revocation and game checks remain outstanding, so G1 is unresolved. No
tray/session product or later phase is implemented. A 2026-12-29 gate re-check on the Bazzite KDE
host found Qt 6.11.2 runtime only and no `qt6-qtmultimedia-devel` package. The new Fedora 41
`.devcontainer/` provides Qt 6.8.3; its configure/build, CTest and offscreen synthetic smoke pass
(recorded in `docs/migration-status.md`). On 2026-12-29 continuation execution also installed a
local Qt 6.8.3 MSVC 2022 kit with Multimedia and passed the Windows automated generated-target
matrix (CTest, WGC window/display, hidden probe, covered/fullscreen, per-shot,
close/resize/minimize); manual consent/revocation/indicator, exclusive-game, unplugged-display,
mixed-DPI and restart checks and all Bazzite/Fedora desktop portal checks remain pending. G1 was
advanced for this authorized execution with those pending rows recorded; no platform support is
claimed for them. Sections 2-9 were then implemented with synthetic tests and staging/CI code while
physical checks, G2/G3/G4 and legacy retirement remain explicitly pending; the legacy Node/web
application stays runnable.

### 1. Finish Phase 1 Qualification Before Product Expansion

1. Execute the current capture-matrix procedure on available desktops using Qt 6.8.x. Preserve
   earlier Qt 6.11 measurements as historical development evidence, not proof of 6.8 support.
   Capture ten changing target frames without the probe, compare a known source-pixel rectangle, and
   measure cold/per-shot versus persistent timing and native frame age.
2. Record consent, cancellation, release/revocation, source closure, resize/minimization,
   covered/fullscreen behaviour, display changes, scaling and restart/re-prompt observations in
   `docs/capture-matrix.md`. Keep unavailable Windows/Linux hardware checks explicitly pending.
   Generated Qt fullscreen coverage must not be relabelled exclusive-fullscreen game coverage.
3. Keep the failed Qt display comparison non-qualified and never use it as an automatic WGC
   fallback. Investigate it only as a retained comparison path. On Wayland, record the Qt 6.8
   prototype's display-only portal selection, absent restore-token API and unknown native frame age;
   resolve gate G2 before relying on broader production capabilities.
4. Resolve G1 and update `docs/migration-status.md` plus the current phase in `AGENTS.md` only when
   a later execution request and the recorded evidence permit advancing. This planning document
   alone must not remove the Phase 1 stop or claim new platform support.

**Phase exit:** Original Phase 1 exit evidence exists for each available desktop, or an explicitly
accepted narrower mode is documented. Unavailable platforms remain pending; unsupported paths stay
disabled. No later implementation bypasses G1 by using the newer-Qt development override.

### 2. Phase 2: Tray Shell, Ordered Session Core And Recovery

1. Add `native/core/sessioncontroller.hpp` and `native/core/sessioncontroller.cpp` for the single
   serialized `SessionController`; put command/session/observation/job value types in
   `native/core/command.hpp`, `native/core/sessionstate.hpp`, `native/core/observation.hpp` and
   `native/core/pendingjob.hpp`. Port the semantics of `Recorder.serial()`, `add()`, `start()`,
   `requireActive()`, `save()`, `end()` and `shutdown()` in `playtest/session.mjs`, not its HTTP
   layer. Reserve stable IDs, sequence numbers, UTC timestamps, classification and immutable
   completion destinations at command acceptance. Jobs finishing in reverse order or after a new
   session starts must never change ownership or press order. Exclude stopping/queued/transcribing
   notes from the screenshot attachment window. Reject a second Start and out-of-session
   recording/capture.
2. Add `ProjectStore` in `native/storage/projectstore.hpp` and `native/storage/projectstore.cpp`;
   copy legacy configuration and resolve repository/output paths against the original config
   directory as `readSettings()` does in `playtest/config.mjs`. Preserve `validId()` validation and
   existing limits/prompts. Use QSettings only for local UI preferences. Default native writable
   data to QStandardPaths outside installation, separate from legacy output roots; imported history
   will be read-only, not a shared live writer destination.
3. Add `SessionStore` in `native/storage/sessionstore.hpp` and `native/storage/sessionstore.cpp`,
   plus `GitMetadataProvider` in `native/storage/gitmetadataprovider.hpp` and
   `native/storage/gitmetadataprovider.cpp`. Implement numbered session directories, single-writer
   locking, asynchronous Git snapshots, serialized atomic state commits and restart recovery with
   temporary-directory tests. Missing Git is an explicit unavailable result. Inject clocks and
   service completions; core logic must not depend on Widgets or concrete device/process
   implementations.
4. Define the original Phase 8 schema 3 storage foundation before the first native session write:
   native-owned `session.json` is authoritative from the start, with stable IDs/order, explicit
   pending jobs and extensible draft/take/media records. Features not implemented yet remain absent
   or empty according to the reader contract, not fabricated observations. Use QSaveFile and commit
   media before references. This pulls forward only the schema/writer safety prerequisite for Phase
   2 recovery; legacy reading, full review and portable report/export parity remain in section 8. Do
   not invent a disposable interim format or write native-only features as schema 2. Before enabling
   these writes, add the future-schema guard to `Recorder.initialize()` in `playtest/session.mjs`,
   with cases in `playtest/tests/sessions.test.mjs`: preserve legitimate schema-less legacy fixtures
   and schemas 1/2, but never recover/rewrite schema 3 or unknown future formats. The Phase 9 safety
   requirement cannot wait until after native files already exist.
5. Add `MainWindow` in `native/ui/mainwindow.hpp` and `native/ui/mainwindow.cpp`, `TrayController`
   in `native/ui/traycontroller.hpp` and `native/ui/traycontroller.cpp`, and the product entry point
   `native/app/main.cpp`. Wire project selection, Start/End, Show/Hide, settings, status/elapsed
   time, pending jobs and ordered feed to the controller. Provide basic read-only native session
   history outside an active session; full review arrives in section 8. Keep unimplemented media
   actions disabled. Closing hides; explicit Quit drains/checkpoints and exits. With no tray, show a
   usable window. Creating/hiding/showing the shell never starts a microphone or changes a job.
6. Add `LocalCommandServer` in `native/ipc/localcommandserver.hpp` and
   `native/ipc/localcommandserver.cpp`, and `LocalCommandClient` in
   `native/ipc/localcommandclient.hpp` and `native/ipc/localcommandclient.cpp`. Initially implement
   private current-user single-instance activation only, reserving versioned command handling for
   section 7. A second launch activates the owner then exits without another writer. `--tray` is a
   graphical-session launch flag, not installation of login startup or a machine-wide service.
7. Add focused Qt Test classes under `native/tests/` for start/end rejection, reverse completions,
   finalization, locking, forced termination/recovery, instance activation and tray fallback. Each
   test class follows the same header/implementation rule as production classes.

**Phase exit:** Close/reopen/second launch, explicit Quit, end/pending settlement and forced-restart
recovery pass; one writer exists and sign-in/launch has no microphone activation. Update phase
instructions and status before the next phase; startup installation remains deferred to section 9.

### 3. Phase 3: Project-Specific Capture Boundaries

1. Add `CaptureBackend` in `native/capture/capturebackend.hpp` and
   `native/capture/capturebackend.cpp`, plus `CaptureBoundary` in
   `native/capture/captureboundary.hpp` and `native/capture/captureboundary.cpp`. Adapt the
   qualified stream behind controller requests, not widget callbacks. Request the frame immediately
   at acceptance; do not copy the probe's deliberate settling delay or automatic window-raising
   behaviour into product actions. Persist source hints, source pixel size, scale and rectangle per
   project through `ProjectStore`; native window handles are not stable identities across restart.
   Revalidate on source/display/project changes and require reselection when identity or geometry is
   uncertain.
2. Support selected displays/windows, saved rectangles and interactive selection only where the
   qualified backend permits them. Integrate Wayland capabilities only after G2. Full-window mode
   may follow that explicitly selected window's movement/resize; a fixed source-relative rectangle
   never grows automatically. Replace the prototype's unconditional resize rejection only with a
   tested source-generation/geometry transition that validates bounds before accepting new frames.
3. Add `CaptureSelector` in `native/ui/captureselector.hpp` and `native/ui/captureselector.cpp`:
   freeze first, then show dimmed preview, handles, pixel dimensions, confirm and Escape. Convert
   logical preview coordinates into source pixels once. Restrict a rectangle to one source. Test
   negative monitor origins, letterboxing, fractional/mixed DPI, out-of-bounds inputs, unplugged
   displays, restart and cancelled selections.
4. Wire Screenshot and Bookmark to the acceptance-time owner. Reserve media IDs immediately, crop
   before any temporary/final write, write asynchronously/atomically, retain per-image failures and
   bookmark classification, and preserve press order. A shot after Stop is separate even while
   transcription is pending. Cancel removes only that image/draft, never an owning note; cancelled
   standalone drafts do not enter the feed/report and IDs are not reused for different jobs.
5. Move synthetic generation out of production `CaptureStream` into `FakeCaptureBackend` in
   `native/testsupport/fakecapturebackend.hpp` and `native/testsupport/fakecapturebackend.cpp`. Keep
   the probe's synthetic flags via test-support injection, preserve its verification modes, and
   remove the `deck-capture` dependency on `deck-test-support`. Keep production capture bounded,
   sharing state visible, stale/lost sources rejected and authorization explicitly released.

**Phase exit:** Each project restores only a validated boundary; pixel fixtures and saved PNGs
contain nothing outside it. Switching projects, cancelling, unplugging and late callbacks cannot
produce an unintended full-screen file. Available desktop evidence is updated separately from CI.

### 4. Phase 4: Audio, Local Transcription And Segmented Notes

1. Add `AudioRecorder` in `native/audio/audiorecorder.hpp` and `native/audio/audiorecorder.cpp`
   around QAudioSource. Provide selectable input, bounded level updates, negotiated format
   conversion to the worker's mono 16 kHz PCM WAV format, safe headers, configured `maxSeconds` and
   retained usable partial files. Handle missing/disconnected devices and interruption explicitly.
   Media writes/resampling must not block the UI; launch is silent.
2. Add `WorkerAdapter` in `native/audio/workeradapter.hpp` and `native/audio/workeradapter.cpp`
   using QProcess and retained `playtest/worker.py`. Preserve its NDJSON `id`, `audio`, optional
   `prompt`, and `text`/`language`/timed `segments` or `error` contract; preserve CLI
   model/device/compute/thread/language options. Buffer bounded partial lines, separate stderr,
   correlate replies, and handle malformed data, timeout, cancellation, process death, retry and
   offline-model failure. Never auto-download; the existing worker's explicit `--download` path
   belongs to approved setup in section 9.
3. Add `TranscriptionQueue` in `native/core/transcriptionqueue.hpp` and
   `native/core/transcriptionqueue.cpp` for ordered jobs, per-project prompts, retries and recovery.
   Port `Recorder.toggle()`, `stopRecording()`, `enqueue()` and `retry()` semantics: another voice
   press stops the existing take without reclassifying it, failed speech retains audio, and later
   completions cannot target the current project/field by accident. Keep machine transcripts
   separate from later user edits.
4. Implement one microphone owner and ordered WAV segments under a logical note ID before adding the
   bug UI. Expose pause/resume state and explicit stop/device-loss/end invalidation. Persist
   segment/job ownership in native session state; never merge bug-owned audio into normal notes. Add
   `native/testsupport/fakeworker.py` as a protocol fixture that needs no downloaded model; keep the
   existing Node protocol fixture/tests unchanged until parity/retirement.
5. Add tests for audio-only actions producing zero screenshots, two shots on one recording, a
   separate shot immediately after Stop, failed capture with successful speech, offline failure,
   retry, interrupted WAV recovery and out-of-order segment replies. Validate a real microphone and
   already-available local model on each available platform, recording unavailable checks.

**Phase exit:** Original Phase 4 cases pass with one microphone stream, durable ordered recovery, no
automatic screenshots and no startup activation or implicit network/model acquisition.

### 5. Phase 5: Freehand Drawing Only

1. Add `DrawingCanvas` in `native/ui/drawingcanvas.hpp` and `native/ui/drawingcanvas.cpp`, plus
   widget-independent `StrokeRenderer` in `native/core/strokerenderer.hpp` and
   `native/core/strokerenderer.cpp`; keep stroke data in `native/core/stroke.hpp`. Draw with
   antialiasing over an immutable already-cropped image, invert the preview transform for
   original-pixel coordinates, clip input/rendering and preserve width through scaling. A click
   makes a dot. Do not add shapes, text tools, crop tools, blur, pixelation or a general image
   editor.
2. Implement pen colour/width, stroke undo/redo, undoable Clear and keyboard shortcuts. Use the same
   renderer for preview and full-resolution export. Test resizing, clipping, non-unit DPR, dots,
   stroke order, repeated undo/redo and clear/undo with deterministic pixel comparisons.
3. Add `ImageEditorDialog` in `native/ui/imageeditordialog.hpp` and
   `native/ui/imageeditordialog.cpp` for Draw & Save and the per-project edit-every-screenshot
   option. Ordinary screenshots remain fast. Preserve the controller's acceptance-time owner through
   the dialog; Save commits only that image, Cancel drops only the draft image.
4. Extend `SessionStore` session state for an untouched cropped original, ordered editable stroke
   sidecar and rendered marked PNG, using unique stems/revisions for multiple images. Plain
   screenshots need only one PNG until edited. Write new media before committing references;
   cancelled edits cannot damage the previous revision or publish a standalone observation.

**Phase exit:** A marked target stays aligned after resize, reopening and full-resolution export;
undo restores the original content and Cancel leaves the owning observation intact.

### 6. Phase 6: Capture-First Bug Workflow

1. Add `BugDraft` in `native/core/bugdraft.hpp` and `native/core/bugdraft.cpp` and extend
   `SessionController` to implement the original bug/microphone contract. At acceptance reserve
   draft/capture IDs, sequence, timestamp and Git context; request the frame before any window,
   notification or microphone interaction. Interactive bounds are chosen on a frozen frame. A
   missing authorization must explain that the original instant is unavailable.
2. Suspend an active normal note at that boundary, closing its current WAV segment while retaining
   the logical observation. Only one stream owns the microphone. Add `BugDialog` in
   `native/ui/bugdialog.hpp` and `native/ui/bugdialog.cpp` as an asynchronous application-modal
   QDialog, shown after capture succeeds or explicitly fails, even when the main window is hidden.
   Reuse DrawingCanvas, focus Comments, provide its microphone button, optional title, collapsed
   severity/system/steps/expected/actual Details, and Save Bug / Save Draft / Discard. Capture
   failure still permits comments, retry and saving without an image.
3. Bind every dictation take to draft ID, field ID and insertion position when it begins. Retain raw
   take text separately from edited field text, preserve typing, and offer review when an insertion
   is ambiguous. A second dialog Dictate stops that take, not the underlying note; late replies
   never follow current focus. Surface failed-take retry without duplicate insertion.
4. Save while dictating stops that take and persists pending work before closing. Reopening restores
   text, strokes and pending takes. Discard invalidates callbacks and removes only draft-owned
   temporary media after writers release it. Repeated Bug focuses the existing dialog. Block
   unrelated hardware capture while editing so the dialog cannot photograph itself.
5. Expose the proposed "Resume note after closing" state and recording cue from the original
   contract. Resume a fresh segment under the original note only with the same active session and
   continuing user intent; never after explicit stop, restart, device loss or End. End must resolve
   the draft before stopping audio/finalizing. Keep policy isolated from capture implementation.
6. Add deterministic event-order/state tests for capture-before-dialog, hidden tray, repeated Bug,
   typed/dictated comments, field switches/typing during jobs, no microphone, failed capture,
   pending Save, draft recovery/discard, suspended note and End during draft. Assert zero bug audio
   leaks into the original note and no drafts appear in finalized output.

**Phase exit:** All original Phase 6 cases pass, including immutable take ownership and recovery.

### 7. Phase 7: CLI, MiraBox And Global Shortcuts

1. Extend `LocalCommandServer`/`LocalCommandClient` with a versioned, bounded NDJSON protocol over
   QLocalServer/QLocalSocket, current-user access and a private endpoint. Define/test named size,
   queue and timeout limits; validate commands/project IDs, reject arbitrary executable/filesystem
   arguments, return request ID plus acceptance/actionable failure, and expose completion through
   status/feed. A stale endpoint must not interrupt a live owner. Transport retries with the same
   request ID must not re-toggle; distinct intentional presses remain distinct serialized commands.
2. Add `native/cli/main.cpp` and shared `CommandLine` in `native/cli/commandline.hpp` and
   `native/cli/commandline.cpp`. Implement show, start PROJECT, dictate, positive, screenshot, draw,
   bookmark, bug, end, status, report and retry PROJECT SESSION ENTRY, preserving aliases
   start-PROJECT, capture, love and end-test. Route everything through SessionController, including
   field-specific dialog dictation. Until section 8 supplies portable reports, report returns an
   explicit unavailable/not-ready result rather than launching a browser or fabricating a file.
3. Add `LauncherGenerator` in `native/cli/launchergenerator.hpp` and
   `native/cli/launchergenerator.cpp`, plus Windows no-console launcher entry point
   `native/launcher/main.cpp`. Share command parsing/client logic, not arbitrary shell evaluation.
   Generate executable Linux wrappers, icons and `buttons.tsv` with absolute relocatable
   installation paths and separate executable/argument fields; regenerate after relocation. Preserve
   the existing `playtest/mirabox.mjs` labels/icons as reference, replacing the Bug command
   semantics deliberately. Document manual Run Program key assignment; no browser, npm or HTTP token
   is required.
4. Add `ShortcutManager` in `native/ipc/shortcutmanager.hpp` and `native/ipc/shortcutmanager.cpp`,
   using supported per-platform APIs, conflict detection and visible unavailable/denied bindings.
   Keep the CLI usable when Wayland shortcuts are denied. Capture commands do not steal focus; Show
   and Bug deliberately can. All input routes share the same acceptance-time ordering and bug-dialog
   capture blocking.
5. Test commands from another directory, spaces/non-ASCII in installation paths, malformed/oversize
   requests, stale/foreign-user endpoints, repeated request IDs, rapid distinct presses and pending
   completions. Run the physical MiraBox sequence on available hosts, marking unavailable hardware
   pending; do not claim device support from protocol-only tests.

**Phase exit:** Original Phase 7 transport, launcher, focus, dictation and physical-device checks
are recorded; the report command becomes fully available at section 8's exit.

### 8. Phase 8: Read-Only Legacy Review And Portable Reports

1. Add `SessionReader` in `native/storage/sessionreader.hpp` and `native/storage/sessionreader.cpp`;
   recognize schema 1 single screenshots and schema 2 arrays without rewriting their folders, and
   reject unsupported future schemas safely. Reuse `playtest/fixtures/sessions/` and
   `shots()`/`renderReport()` semantics as specifications, not `Recorder.initialize()`'s mutating
   recovery loop. Legacy spoken bug notes remain distinct from new structured bugs. Validate
   relative attachment paths without reading outside a session.
2. Complete and validate the schema 3 `SessionStore` contract introduced in section 2 for stable
   IDs/sequences, ordered images, UTC times, Git context, drafts, takes, segments and editable
   media. Add native fixtures from each earlier increment so later readers preserve existing IDs,
   pending jobs, edits and supported absent/empty optional fields. `session.json` remains
   authoritative; media precedes atomic references and derived files never become alternate state
   authorities.
3. Re-verify the future-schema guard added in section 2 to `Recorder.initialize()` in
   `playtest/session.mjs`, including `playtest/tests/sessions.test.mjs`: legitimate schema-less
   legacy fixtures and schemas 1/2 retain their behaviour, but schema 3 and unknown future formats
   are never recovered/rewritten by the old recorder. Continue isolating native and legacy live
   output roots regardless of the guard; section 9 checks this again before retirement.
4. Add `ReportExporter` in `native/storage/reportexporter.hpp` and
   `native/storage/reportexporter.cpp` for deterministic derived `observations.jsonl` and
   `REPORT.md` from authoritative state, with QSaveFile commits and interrupted-export rebuilds.
   Preserve relative/escaped links and text, comments/applicable bug fields, rendered images,
   original audio segment links and visible failures. Exclude all private/discarded drafts. Never
   overwrite raw machine transcripts or source evidence when re-editing; exports reflect explicit
   user edits.
5. Add `ReviewWindow` in `native/ui/reviewwindow.hpp` and `native/ui/reviewwindow.cpp` with session
   history, thumbnails, playback, editable comments/transcripts, reopenable strokes, failed-job
   retry and Open Folder. Review remains reachable without an active session. Enable CLI report
   using the existing native local-command path, not HTTP/browser control.
6. Add read-only fixture/hash checks, semantic legacy-export comparisons, native schema 3 recovery
   cases, relocation/link validation, unsupported-version cases, disk-full/write-failure injection
   and forced-shutdown tests. Keep prior valid state/media on failed writes, and rebuild only
   derived output, never legacy source sessions or discarded drafts.

**Phase exit:** Portable reports survive moving a session folder; original legacy folder hashes stay
unchanged; crash/disk-full tests preserve source evidence and all links; no draft is published.

### 9. Phase 9: Packaging, Opt-In Startup And Legacy Retirement

1. Extend `.github/workflows/test.yml` with Windows/MSVC and Linux Qt 6.8.x configure/build/CTest
   jobs, keeping the legacy Node job until parity and equivalent native regressions pass. Make tests
   synthetic/offscreen with separate interactive permission/MiraBox checklists. Qualification jobs
   must not use `DECK_ALLOW_NEWER_QT`; missing physical coverage stays explicitly pending.
2. Implement `native/deploy/CMakeLists.txt` and per-platform deployment files under `native/deploy/`
   for a Windows portable/per-user package and a Bazzite-compatible Linux bundle, evaluating
   AppImage first. Verify Qt multimedia/platform plugins, portal/PipeWire, tray and IPC dependencies
   on clean accounts; resolve G3 before choosing a supported package. Keep probe/test-support code
   out of shipping targets; retain an explicit development probe option with its existing flags.
3. Add `StartupManager` in `native/app/startupmanager.hpp` and `native/app/startupmanager.cpp`.
   Provide visible opt-in/disable and one startup mechanism per install: current-user startup at
   Windows sign-in; graphical-session systemd user unit preferred on Bazzite, XDG autostart as the
   documented alternative. Never enable both, install a machine daemon or record before sign-in.
   Test through disposable startup locations first; changing the developer's actual login settings
   or installing components requires separate approval (G4).
4. Add `DiagnosticsDialog` in `native/ui/diagnosticsdialog.hpp` and
   `native/ui/diagnosticsdialog.cpp`, and reproducible retained-worker setup around
   `playtest/worker.py` and `playtest/requirements.txt`. Pin tested Python dependencies, expose
   offline/model/device/portal diagnostics, and keep model download a separate explicit setup
   action. The shipped product must not depend on Node, Docker, a browser or a TCP control port.
5. Test enable/disable startup, second launch, upgrade/relocation, safe shutdown and uninstall while
   preserving user data on clean accounts. Document disabling the old recorder and regenerating
   MiraBox bindings. Verify the section 2 schema guard and no simultaneous old/native writers.
   Running a test installer or changing real startup state is subject to G4, not implied by writing
   installer code.
6. After semantic parity, regression coverage and the final acceptance playtest pass, remove `web/`,
   the Node HTTP/control/launcher implementation, token setup and obsolete service definitions from
   the release. Move required compatibility fixtures into native test ownership and update fixture
   paths before removing their legacy owner. Retain the Python worker, schema fixtures and
   historical source in version control; development-only lint tooling is not a shipping runtime
   dependency. Update README, package notices and release instructions. Do not publish, sign
   releases or remove recordings automatically.

**Phase exit:** On a clean account: install, configure, opt into startup, run the original
acceptance playtest, restart offline and reopen a portable report. Record actual
Windows/Bazzite/Fedora and MiraBox coverage, unavailable checks and remaining unsupported capture
modes; do not infer them from CI.

### 10. Final Documentation And Handoff

1. After each verified section/phase, update `docs/migration-status.md` with the actual phase,
   files, commands/results, unresolved gates and next task; update `docs/capture-matrix.md` only
   with observed platform evidence. Change `AGENTS.md`'s allowed phase only as authorization and
   exit evidence permit, retaining all safety/style rules. Keep this plan's progress accurate when
   work is blocked; do not mark unavailable hardware checks passed.
2. Update `README.md` for the final target/source map, compiler/Qt environment, build/test commands,
   startup interpretation, CLI and migration steps. Remove stale moved-file references and obsolete
   release instructions only after their replacements are verified. Preserve historical probe
   measurements as historical, not current product qualification.
3. Rerun Verification and distinguish baseline findings, new regressions and expected negative
   tests. Leave code uncommitted unless commits are explicitly authorized. Keep the original
   migration reference; retire this continuation plan only after its work and authorized handoff are
   complete.

## Decision Gates

- **Section 1 host and interaction blocker:** The cleanup host has MSVC 2022 and Qt 6.11 only; no Qt
  6.8.x kit or Bazzite/Fedora desktop is available. Section 1 requires Qt 6.8.x build/capture
  evidence plus manual consent/cancel/revocation, restart/re-prompt, exclusive-fullscreen game,
  unplugged-display and mixed-DPI observations. Obtain the required kit/hosts and user-assisted
  observations; `DECK_ALLOW_NEWER_QT` evidence or synthetic/offscreen tests cannot substitute.
  Unavailable hosts remain pending, not passed.
- **G1, before section 2:** Is a later implementation request authorized to advance the current
  Phase 1 boundary, with Qt 6.8.x build/capture evidence and accepted supported modes recorded in
  `docs/migration-status.md` and `docs/capture-matrix.md`? The completed structural cleanup was
  verified with an explicitly unqualified development kit; that did not unblock product phases.
  Unavailable hosts may remain pending under the original plan, but no support claim is implied.
  Section 1 cannot supply the Qt 6.8.x evidence until the host/kit and manual checks above are
  available; sections 2-10 must not begin on the 6.11 development evidence.
- **G2, before Wayland production integration in section 3:** Which tested portal/backend mode
  satisfies source identity, source-pixel boundaries, freshness, permission release and restoration
  requirements? The Qt 6.8 prototype currently proves none of the missing native-age/window/restore
  controls. Keep the restricted prototype/fakes until evidence supports a narrower shipped mode or
  an approved direct portal/PipeWire adapter; record the decision in `docs/capture-matrix.md` before
  adding that adapter's concrete implementation steps. This gate does not block synthetic core
  tests.
- **G3, before shipping the Linux bundle in section 9:** Does the AppImage experiment pass on
  Bazzite's graphical session and a clean account, including multimedia/portal/tray/IPC/worker
  dependencies, or is another package format required? Record the tested result and selected single
  startup method in migration status/README before treating a package as supported. Continue
  unblocked packaging code/tests without inventing clean-host evidence.
- **G4, before consequential execution in section 9:** Has the user separately authorized actual
  installation, login-setting changes, model acquisition, signing or publication where required?
  Prepare code and sandbox tests without mutating the developer's desktop. Commits and publication
  remain separately controlled; an implementation-plan request grants neither.

## Verification

### Baseline And Non-Rewriting Checks

Planning captured a clean check-only baseline at `736ce5e`, before writing this plan:

| Check                                                                                    | Result               | Complete output outside repository                                             |
| ---------------------------------------------------------------------------------------- | -------------------- | ------------------------------------------------------------------------------ |
| `npm run lint`                                                                           | Passed               | `C:/Users/Quinten/AppData/Local/Temp/kilo/qt-migration-plan-lint-before.txt`   |
| clang-format 19.1.5 `--dry-run --Werror` over all ten current native `.cpp`/`.hpp` files | Passed; empty output | `C:/Users/Quinten/AppData/Local/Temp/kilo/qt-migration-plan-format-before.txt` |

Cleanup verification and the expanded native check inventory are recorded in
`docs/migration-status.md`. At implementation start, repeat those check-only commands and record
fresh complete outputs in the same OS-temp area under distinct names. Do not run a fixing formatter
as a baseline. After each section rerun the same checks against the then-current owned source paths
and compare complete outputs, distinguishing existing findings from new ones. Run clang-tidy 19+
with the generated compile database for each owned native translation unit, excluding
generated/third-party code. After paths move, expand the check inventory rather than silently
dropping files.

Use the matching compiler environment, `CMAKE_PREFIX_PATH` and Qt runtime PATH. Standard commands:

```sh
npm run lint
npm test
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
git diff --check
```

Also fresh-configure/build a separate `BUILD_TESTING=OFF` tree before packaging in section 9; it
must not require Qt Test. A fresh configure against newer Qt without the explicit override must
still fail. Before authorized legacy retirement, `npm test` remains required; afterwards retain the
equivalent native regression/fixture checks rather than calling a deleted legacy command.

For cleanup, preserve and rerun the original interactive commands from the same probe location:

```text
playtest-deck-probe --pattern
playtest-deck-probe --smoke-test
playtest-deck-probe --smoke-wgc
playtest-deck-probe --verify-wgc
playtest-deck-probe --verify-wgc --per-shot
playtest-deck-probe --verify-wgc-display
playtest-deck-probe --verify-wgc-display --per-shot
playtest-deck-probe --verify-wgc --covered
playtest-deck-probe --verify-wgc --fullscreen-target
playtest-deck-probe --verify-qt
playtest-deck-probe --verify-qt --per-shot
playtest-deck-probe --verify-qt-display
playtest-deck-probe --verify-qt-display --per-shot
playtest-deck-probe --smoke-wgc --close-target
playtest-deck-probe --smoke-wgc --resize-target
playtest-deck-probe --smoke-wgc --minimize-target
```

Only `--smoke-test` belongs in offscreen CTest. The three invalidated-target commands intentionally
return exit 1 without a final image. Qt window comparison commands retain their existing contract;
the currently failed Qt display comparison must remain recorded as non-qualified, not converted into
a passing fallback by this refactor. Use only generated sources and temporary output during
automated/device probes, never real sessions. New asynchronous tests control completion order and
inject clocks/devices/Git/worker/storage failures; do not add arbitrary sleeps or download models.

### Scenario Ownership And Integration Evidence

The implementer runs synthetic/temporary-data regressions within each owning section. Real desktop,
microphone, consent, login, package and MiraBox checks run only with available hardware and the
required approval; otherwise record them as pending in the user handoff. Do not require hardware to
pass an unrelated pure refactor test, or use headless output as physical evidence.

| Owning section | Scenario                                                                                                                           | Expected result / boundary                                                                                                                                                                                              |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1 / G1-G2      | Ten changing frames, known rectangle, permissions, source loss and restart on available desktops                                   | No deck/outside pixels; measured timing and release; supported modes and unavailable checks recorded before product integration                                                                                         |
| 2              | Close/reopen, second launch, no-tray fallback, duplicate Start, End and forced termination                                         | One writer, usable shell/history, recoverable ordered state, no automatic microphone; all jobs retain original IDs/destinations                                                                                         |
| 3              | Restore per-project bounds; move/resize/unplug source; cancel selection; complete captures out of order                            | Valid source-relative pixels only, no fallback widening, ownership/press order preserved and cancelled standalone images absent                                                                                         |
| 4              | Audio-only, two attached shots, Stop then immediate shot, capture/model/device failure and retry                                   | No automatic screenshots; post-Stop shot separate; original kind/audio retained; ordered segment/transcription recovery                                                                                                 |
| 5              | Draw a circle/dot, resize/reopen/export, undo/redo/Clear, Save and Cancel                                                          | Preview/full-resolution alignment, original pixels recoverable, prior revision and owning note unchanged on Cancel                                                                                                      |
| 6              | Hidden-tray Bug; typing and field changes during dictation; capture failure, pending Save, discard/recovery and End                | Frame request precedes UI/mic interaction; modal follows success/failure; field-bound text preserved, no leaked audio or published drafts, resume only with continuing intent                                           |
| 7              | Invoke CLI/launchers elsewhere with spaced paths; rapid presses/retries, denied shortcut and physical MiraBox                      | Validated private IPC, idempotent transport retries but distinct presses preserved, correct focus and field routing, no browser/Node/token requirement                                                                  |
| 8              | Open legacy fixtures and earlier native schema 3 sessions; move report folder; interrupt a state commit or fail disk writes/export | Legacy hashes unchanged, future schema rejected, native IDs/edits/jobs preserved, session.json alone authoritative, valid relative links, raw evidence intact and no discarded drafts                                   |
| 9 / G3-G4      | Clean-account package, opted-in login, disable startup, upgrade/relocation and uninstall                                           | Exactly one graphical-session process/startup method, no microphone at login, preserved data and no browser/Node/Docker/TCP control dependency                                                                          |
| 9-10           | Run the original final acceptance playtest, restart offline, then repeat device/capture/worker failures                            | Five committed entries in press order: two-image note, standalone image, annotated image, interrupted/resumed note, separate bug; no cancelled shot, leaked pixels/audio or missing links; observed recovery documented |
