# Playtest Deck • Qt migration plan for Kilo Code

**Target** Windows 10/11 and Bazzite KDE Plasma on Wayland, with Fedora KDE as a secondary Linux
environment.  
**Baseline** Playtest Deck 0.1.0, standalone Node recorder, browser deck and local Python worker.  
**Goal** Let a developer capture evidence and dictate feedback while playing, then leave with an
editable, portable session report.

## Instructions for the implementing agent

Read the repository's applicable AGENTS.md, README and this plan. Inspect the working tree for
changes since 0.1.0. Preserve user edits and existing recordings. Work in the standalone
playtest-deck repository. Do not modify Deck Redirect or any game.

Start with **Phase 1**. Build a working capture probe before designing the complete UI. Follow the
phases in order and deliver independently buildable increments. If the user assigns only one phase,
stop at its exit criteria. Otherwise continue through unblocked work. Use test doubles for
unavailable devices and record outstanding hardware checks explicitly. Never infer Wayland or
Windows support from a headless test.

Maintain docs/migration-status.md with phase, changed files, commands run, results, unresolved
decisions and the next concrete task. At each phase boundary update developer instructions and add
regression tests. Keep commits scoped to a phase if authorized. Publication, changing the
developer's login settings and installing system-wide components require separate direction.

## Product decisions

- Use C++20, Qt 6.8.x Widgets and CMake. Preserve the large, colourful deck buttons, project picker,
  recording indicator and chronological observation feed.
- Run a single background application per logged-in user. Start it at login when enabled. Summon the
  main window from the tray, the CLI or a second launch. Closing the window hides it. Explicit Quit
  drains or checkpoints work and exits.
- Remove the website, HTTP control server and Node runtime from the shipping product. Keep offline
  faster-whisper through the existing Python worker for this migration.
- Keep all media and transcripts local. The user controls project-specific capture boundaries. Never
  silently widen the capture area.
- **Freehand pen only.** Include undo, redo, clear and basic pen colour and width. Exclude shapes,
  text tools, cropping tools, blur, pixelation and a general-purpose image editor. Select the
  capture rectangle before taking the shot.
- Keep ordinary screenshots fast. Offer a separate Draw & Save action and a per-project option to
  open the editor on every screenshot. Always allow drawing in a bug report before saving.
- **Report Bug changes the old Bug key.** Automatically capture the game before displaying a modal
  dialog. Allow typing, dictation and freehand markup. Avoid requiring a long form.
- Preserve audio-only notes, multiple images per observation, bookmarks, positive findings, Git
  context, retry, crash recovery and Markdown/JSON exports.

### Background service interpretation

Use a tray-resident QApplication in the interactive desktop session. On Linux provide one supported
startup method per install, preferably a systemd user unit tied to the graphical session on Bazzite,
with XDG autostart as an alternative. On Windows use current-user startup at sign-in. Provide a
visible opt-in and a way to disable startup. Avoid concurrent startup mechanisms.

A machine-wide daemon would need a separate interactive companion for tray UI, capture and
permission prompts. There is no requirement to record before sign-in. Keep one process responsible
for the session, plus the speech worker and short-lived CLI clients. Document this choice in the
README.

## Behaviour contract

| Input                     | Expected result                                                                                                                                      |
| ------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| Start project             | Create one session, snapshot Git state and show the active project. Reject a second start.                                                           |
| Dictate or Positive       | Start a classified audio note without capturing an image. A second voice press stops the clip and preserves its original kind.                       |
| Screenshot or Bookmark    | Freeze the selected pixels. Attach to the actively recording note, otherwise create a separate entry. Preserve bookmark classification on the image. |
| Draw & Save               | Use the same ownership rule, then open a frozen preview. Save commits the image. Cancel drops that image only.                                       |
| Report Bug                | Reserve a bug draft and request a frame immediately. Display the frozen evidence and comments dialog after capture succeeds or fails.                |
| Dictate inside bug dialog | Record into the selected text field. A second press stops that take. Never toggle the underlying observation.                                        |
| End session               | Resolve any open draft first. Stop remaining audio, persist pending jobs and finalize when work settles.                                             |
| Show or hide              | Leave recording and transcription untouched.                                                                                                         |

Reject capture and recording outside a session with a clear Start Session prompt. Keep Review
available. Serialize commands from UI, tray, shortcuts and MiraBox through one application
controller. Determine ownership at command acceptance, before asynchronous capture, editing or
transcription. Stopping, queued and transcribing are outside the attachment window. Assign stable
IDs and sequence numbers immediately. Preserve press order even if files finish in reverse order.

### Bug dialog and microphone ownership

1. On Bug, reserve draft and capture IDs, timestamp and Git context. Request the frame before
   raising any window, playing a visual notification or interacting with the microphone. If
   interactive selection is configured, freeze the source first and select bounds on that frame. If
   permission is missing, explain why the original instant is unavailable.
2. If a normal voice note is active, suspend it at the bug boundary. Close its current WAV segment.
   Keep the logical observation open. Only one microphone stream may own audio at a time. Show a
   clear paused indicator.
3. Open an application-modal dialog even when the main window is hidden. Show a large frozen
   preview, freehand controls, a focused multiline Comments box with microphone button and an
   optional title. Collapse severity, system, steps, expected and actual behaviour under Details.
   Provide Save Bug, Save Draft and Discard. If capture fails, allow comments, retry and saving
   without an image.
4. Bind each take to draft ID, field ID and insertion position when recording begins. Never route a
   late transcript to whichever field currently has focus. Preserve typed edits. If the insertion
   point is ambiguous, offer the transcript for review. Keep raw dictation and final edited text
   separately.
5. Saving while dictating stops that take. Persist pending work and allow the dialog to close.
   Reopening a draft restores strokes, text and pending takes. Discard invalidates callbacks and
   removes only draft-owned temporary media after writers release them. A repeated Bug press focuses
   the existing dialog. Block unrelated hardware capture while editing so the dialog cannot
   photograph itself.
6. Resume a suspended note as a new WAV segment under its original ID only if the same session is
   active and the user still expects recording. Show “Resume note after closing” with a visible
   state and recording cue. Never resume after session end, restart, device loss or explicit stop.
   Merge segment transcripts in order and link the original audio segments. Bug audio belongs
   exclusively to the bug.

The suspension policy and optional fields are proposed defaults. Keep them isolated from the capture
backend so they can be revised after playtesting.

## Source map and migration strategy

| Existing code                                                             | Native destination                                                              |
| ------------------------------------------------------------------------- | ------------------------------------------------------------------------------- |
| playtest/session.mjs                                                      | SessionController, ordered commands, job tracking, recovery and session state   |
| playtest/config.mjs and config.example.json                               | ProjectStore plus legacy config importer and QSettings for local UI preferences |
| playtest/media.mjs and screenshot.ps1                                     | CaptureBackend, AudioRecorder and GitMetadataProvider                           |
| playtest/transcriber.mjs, worker.py and requirements.txt                  | QProcess worker adapter and retained Python environment                         |
| playtest/report.mjs                                                       | SessionStore and deterministic Markdown/JSONL exporters                         |
| web/keys.js, deck.js, deck.css and preview.png                            | Reference for native button labels, icons, state, layout and log                |
| playtest/server.mjs, action.mjs and mirabox.mjs                           | LocalCommandServer, playtest-deck-cli and launcher generator                    |
| playtest/notify.*, playtest-recorder.service and setup.mjs                | Tray cues, desktop startup integration and setup wizard                         |
| playtest/tests/recorder.test.mjs, fixtures and .github/workflows/test.yml | Behaviour fixtures, Qt Test, CTest and platform CI                              |

Build beside the legacy implementation in native/ with a root CMakeLists.txt. Suggested targets are
deck-core, playtest-deck, playtest-deck-cli and focused tests. Organize native code by core,
capture, audio, storage, ipc, ui and platform. Keep UI widgets out of session and report logic. Use
Qt Core, Gui, Widgets, Network, Multimedia and Test as needed. Keep blocking media, Git, model and
file work off the UI thread. Use one serialized writer for session state. Carry job IDs and
immutable destinations through every completion.

Keep the old app runnable until parity checks pass. Use separate temporary output directories. Never
let both versions recover or rewrite the same live sessions. Reuse the old tests as executable
specifications. Preserve legacy fixtures before retiring Node.

## Nine implementation phases

### 1. Prove native capture on both desktops

- Run npm test in a clean checkout and record results. The supplied baseline had five passing tests,
  including synthetic FFmpeg audio. Create sanitized sample sessions covering saved, pending, failed
  and legacy captures.
- Add a minimal Qt executable, CMake presets and a deterministic test pattern with coloured corners
  and a moving frame counter. Include select source, capture, preview and save controls. Exercise
  capture with the probe hidden.
- On Windows evaluate Windows Graphics Capture for selected windows and displays. On Bazzite
  evaluate the ScreenCast portal with PipeWire, including a Qt Multimedia prototype if it provides
  the required control. Test user consent, source selection, repeated frames, revocation, source
  closure, session restoration and re-prompt behaviour. Verify relevant APIs against the installed
  Qt version.
- Compare a persistent authorized stream against per-shot capture. Prefer a bounded latest-frame
  buffer for prompt shots. Hold only the needed frame in memory, indicate when sharing is active and
  release streams at session end. Never write continuous video. Measure frame age and
  command-to-frame latency, including cold start.
- Record OS, compositor, scaling, backend, permission prompts, observed limitations and fallback in
  docs/capture-matrix.md. Check if a window can be captured while covered, minimized or fullscreen.
  Reject stale or lost frames with visible feedback.

**Exit** Demonstrate ten consecutive captures of a changing target on each available desktop without
the deck appearing in the result. Prove a known subrectangle with pixel comparisons. Mark physical
checks pending on unavailable systems. If a backend cannot meet the contract, document a narrower
supported mode before relying on it.

### 2. Build the tray shell and session core

- Use QSystemTrayIcon and disable quit-on-last-window-closed. Add Show/Hide, Start/End, recording
  status, Settings and Quit. Provide a visible window when the tray is unavailable. A second launch
  activates the existing instance.
- Implement project selection, storage path, Git snapshot, start/end, numbered session directories,
  single-writer locking and recovery. Default to a user-writable data directory outside the
  installation. Import legacy configuration by copying it and resolving relative paths against its
  original directory.
- Build a resizable grid with large icon buttons, text labels, accessible names, keyboard focus and
  clear disabled states. Include elapsed recording time, pending jobs and a feed. Avoid stealing
  focus on ordinary capture. Wire available actions only.
- Introduce a private per-user local endpoint for instance activation. Use a graphical-session
  startup flag such as --tray. Test explicit Quit separately from window close.

**Exit** Close to tray, reopen, launch a second copy, end a session and recover after forced
termination. Confirm only one writer, no orphan tray process and no microphone activation at login.

### 3. Implement project-specific capture boundaries

- Support a selected display, selected window, saved rectangle and interactive selection where the
  backend permits. A window follows movement and resizing. A fixed rectangle is relative to its
  chosen source. Persist source hints, source pixel size, rectangle and scale. Revalidate after
  restart or display changes.
- Use a frozen preview with a dim overlay, draggable handles, dimensions, confirm and Escape.
  Convert logical coordinates to source pixels once. Test negative monitor origins, letterboxing,
  mixed DPI, fractional scaling and out-of-bounds selections. Limit a rectangle to one source for
  the first release.
- Crop before writing any file, including temporary files. When geometry or identity is uncertain,
  request reselection. Never substitute full-screen capture. Prefer preselected game windows when
  invoking the deck itself.
- Implement immediate screenshot and bookmark ownership. Queue writes atomically, retaining order
  and individual errors. Remove all temporary files belonging to cancelled selections.

**Exit** Each project restores its own valid boundary. Pixel fixtures show no content outside the
rectangle. Switching project, unplugging a monitor and cancelling selection never produce an
unintended full-screen file.

### 4. Port audio and local transcription

- Use QAudioSource with selectable input and a level indicator. Negotiate supported formats and
  convert to the worker's mono 16 kHz PCM WAV format. Finalize WAV headers safely. Enforce
  maxSeconds, handle missing devices and preserve partial recordings after interruption.
- Run worker.py persistently via QProcess. Preserve newline-delimited JSON on stdin/stdout with id,
  audio and optional prompt. Parse text, language, timed segments or error. Separate stderr, handle
  partial lines, timeouts, worker exit, cancellation, retry and offline model availability. Keep
  model download an explicit setup step.
- Port ordered queueing, per-project prompts, retries and restart recovery. Use a fake worker for
  CI. Implement segmented note suspension before adding the bug UI.

**Exit** Test zero automatic screenshots for audio, two shots on one recording, a separate shot
immediately after Stop, failed screenshot with successful speech, offline model failure, retry and
recovery. Validate one real microphone and local model on each available platform.

### 5. Add freehand drawing

- Implement a small QWidget canvas over an immutable cropped QImage. Use QPainter with antialiasing.
  Map pointer input through the inverse preview transform into original image coordinates. Scale pen
  width consistently and clip to the image. Support clicks as dots.
- Store ordered strokes with colour, width and points. Undo/redo by stroke, clear with undo, and
  support keyboard shortcuts. Use the same renderer for preview and full-resolution export. Reuse
  this widget in the bug dialog and review screen.
- Keep an untouched cropped original, an editable strokes sidecar and a rendered PNG for marked
  images. Plain screenshots need only one PNG until first edit. Use unique image stems for multiple
  captures. Keep drafts private until save and clean up cancelled edits without damaging a previous
  revision.

**Exit** A circle drawn around a target stays aligned after resizing, reopening and exporting. Undo
restores the original pixel content. Cancel creates no standalone entry and leaves any owning note
intact.

### 6. Build the capture-first bug workflow

Implement the bug contract above. Use an asynchronous modal QDialog so background jobs and IPC stay
responsive. Ensure capture completion or explicit failure precedes dialog visibility. Route
dictation by field and draft, offer retry for failed takes, preserve pending work and prevent double
submission. Provide a simple keyboard path from comments to Save Bug.

**Exit** Automated event-order tests prove the frame predates the dialog. Exercise hidden tray,
repeated Bug, typed-only comments, dictated comments, changing fields mid-job, missing mic, failed
capture, pending Save, draft recovery, discard, suspended notes and End during a draft. Verify no
bug audio leaks into the original note.

### 7. Connect MiraBox and global shortcuts

- Extend QLocalServer/QLocalSocket with a versioned, bounded, newline-delimited JSON protocol.
  Restrict access to the current user, validate allowed commands and project IDs and return a
  request ID, acceptance or actionable error. Avoid arbitrary program execution and filesystem
  arguments. Handle stale endpoints without interrupting another running instance.
- Provide playtest-deck-cli commands show, start PROJECT, dictate, positive, screenshot, draw,
  bookmark, bug, end, status, report and retry PROJECT SESSION ENTRY. Preserve aliases
  start-PROJECT, capture, love and end-test. Acknowledge capture when accepted and expose completion
  through status and the feed. Handle rapid presses without duplicate toggles.
- Generate OS-specific launchers, icons and buttons.tsv with absolute paths and separate executable
  and argument fields. Provide a Windows launcher that opens no console and executable Linux
  wrappers. Regenerate after relocation. Document manual Run Program key assignment. No browser, npm
  or HTTP token required.
- Add configurable shortcuts through supported platform APIs. Detect conflicts and expose
  unavailable bindings. Keep the CLI usable when Wayland global shortcuts are denied.

**Exit** Test commands from another working directory and paths with spaces. Verify no focus change
for capture, deliberate focus for Bug and field-specific Dictate. Run the physical MiraBox sequence
below on each available host.

### 8. Review sessions and export portable reports

- Provide session history, thumbnail previews, audio playback, editable comments and transcript
  corrections, reopenable strokes, failed-job retry and Open Folder. Preserve original machine
  transcripts separately from user edits.
- Read schema 1 single screenshots and schema 2 screenshot arrays without rewriting the source.
  Introduce schema 3 for bugs, draft state, takes and editable images. Include stable observation
  IDs, ordered screenshots, UTC timestamps, Git context and relative paths. Reject unsupported
  future schemas safely.
- Keep session.json authoritative. Use QSaveFile for individual commits. Write new media before
  referencing it and rebuild derived observations.jsonl and REPORT.md after interrupted exports.
  Keep drafts outside final reports. Never publish discarded drafts. Escape user text and keep
  report links relative.
- Keep structured bugs distinct from legacy spoken bug notes. Include comments, applicable fields,
  rendered images, original audio links and visible capture or transcription failures. Preserve
  source evidence when re-editing.

**Exit** Compare fixtures against legacy output semantically, verify every link after moving the
session folder and confirm unchanged file hashes in legacy folders. Simulate disk-full and forced
shutdown while saving.

### 9. Package and retire the web implementation

- Add CI for Windows/MSVC and Linux with Qt 6.8.x, CMake presets and CTest. Run UI-independent tests
  headlessly. Keep a separate physical-device checklist for interactive permissions and the MiraBox.
- Produce a Windows portable build or per-user installer with required Qt plugins and a
  Bazzite-compatible Linux bundle. Evaluate AppImage first. Verify multimedia, portal, tray and IPC
  dependencies on a clean user account. Provide reproducible worker setup, pinned tested Python
  dependencies, explicit model download and a diagnostics screen.
- Test enable/disable login startup, upgrades, safe shutdown and uninstall while preserving user
  data. Provide migration steps for disabling the old recorder and regenerating MiraBox bindings.
  Prevent the old service from touching schema 3 sessions.
- After parity and migration tests pass, remove web/, the Node HTTP server, npm launchers, obsolete
  environment token setup and redundant service definitions from the release. Retain the Python
  worker, compatibility fixtures and historical source in version control. Update README, package
  notices and GitHub release instructions. Do not publish automatically.

**Exit** From a clean account, install, configure, start from login, run the acceptance playtest,
restart and reopen the report. Confirm no dependency on a browser, Node, Docker or a listening TCP
port. Record actual platform coverage.

## Suggested build contract

Create these presets in Phase 1. They are implementation targets and do not exist in 0.1.0. Keep
local Qt paths in CMAKE_PREFIX_PATH or ignored user presets.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Use temporary data directories and deterministic clocks in automated tests. Inject fake capture,
microphone, Git and worker implementations. For asynchronous tests control completion order
explicitly. Avoid arbitrary sleeps.

## Final acceptance playtest

Use a disposable game project with an obvious changing counter and content visible just outside its
saved bounds.

1. Sign in, summon the deck from the tray and start a project. Hide the deck and focus the game.
2. Press Dictate. Speak, press Screenshot twice, then stop. Press Screenshot once more while
   transcription is pending.
3. Use Draw & Save, circle a detail, undo, redraw and save. Repeat and cancel.
4. Start another note. Press Bug while the counter is changing. Verify the captured frame shows the
   game and excludes the dialog. Draw around the counter, dictate a comment, edit it and save.
   Resume and finish the original note.
5. End, wait for pending jobs and reopen from the tray. Check the report for five committed entries
   in press order. Expect one note with two images, one standalone image, one annotated image, one
   interrupted-and-resumed note and one separate bug with its own image and comment. No cancelled
   shot, leaked pixels, duplicate audio or missing links.
6. Restart offline and reopen the session. Repeat with microphone disconnected, capture permission
   revoked and a worker failure. Record the observed recovery path for each.

## First Kilo Code assignment

Read this plan and inspect the standalone repository. Implement Phase 1 first. Deliver the native
build skeleton, a runnable source-selection and capture probe, deterministic crop tests, sanitized
compatibility fixtures and the platform evidence matrix. Report what you actually tested and which
capture strategy the evidence supports. Keep the existing app usable throughout the probe.
