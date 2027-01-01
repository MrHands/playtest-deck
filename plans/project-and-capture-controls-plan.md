# Playtest Deck — Edit the current project and set the capture area

Kilo Code handoff · 1 January 2027 · Place in `plans/project-and-capture-controls-plan.md`

Reviewed [main at da849e4](https://github.com/MrHands/playtest-deck/tree/da849e4177c732fe4cb28fac777cf2836aa8f81f), version 0.2.1. Reconcile changes since this revision. Follow AGENTS.md, including the capture evidence and known limitations. Use disposable profiles and synthetic sessions. Never load, rewrite or remove the user's recordings to reproduce this issue.

## What should change

The currently selected game is the starting point for both actions. A player should be able to set up a screenshot before a playtest, correct the framing halfway through a recording and edit a project without finding it twice.

| Main window location | Control | Result |
| --- | --- | --- |
| Beside the project selector | **Edit project…** | Open the existing editor directly for the displayed project ID. |
| After Edit | **Manage projects…** | Open the library with that project already selected. Retain create, import and delete here. |
| Beside Draw & save in the vacant third row | **Set capture area…** or **Change capture area…** | Open the capture picker directly. Never require clearing the previous area first. |
| Beside the capture button | **Firefox · 1920 × 2100 px · Full window** and **Clear area** | Show the saved target and allow resetting only that project's choice. Use “Choose an area before your first screenshot” when unset. |

Use the same large button style as the existing deck. Keep the eight original actions where they are. Show the area even when sharing is off. A saved choice does not mean a live connection. Truncate long source names with accessible full text. Show source-pixel bounds and scaling in the tooltip. Use a readable high-contrast message with an icon for errors. The pale red text in the supplied screenshots is hard to read.

**Example walkthrough:** Select SSRD once. Press Change capture area, choose the Firefox window, drag around the game and confirm. The new dimensions appear immediately. Press Edit project, change the vocabulary and save. No session or test screenshot was needed. Next time the player starts SSRD, the first screenshot uses the chosen area.

## Why the current UI disagrees

The supplied screenshots show a completed session, zero pending and zero total, yet saving a boundary reset returns “Cannot change project while an outstanding job is pending.”

- `native/ui/mainwindow.cpp:994–996` displays the latest and global counters. `SessionController::describeSession` and `statusJson` in `native/core/sessioncontroller.cpp:3678–3701,3801–3813` count busy **observations**.
- `SessionController::projectDependency` at lines 319–362 scans **all sessions for that project**. A pending or running job record can veto every change, including clearing a boundary. The message omits job kind and session ID.
- `SessionState::isBusy` checks observations and drafts. `native/storage/sessionstore.cpp:220,356–385` runs interrupted-job recovery for incomplete sessions. A completed session with a leftover pending record can survive restart. A genuine session-level Git operation can also be absent from the observation count.
- `native/ui/projecteditordialog.cpp:312–315` submits the reset through the general project update. `native/app/main.cpp:377–389` cancels source selection without an active session. The boundary callback at lines 359–375 mutates the live store before checking that persistence succeeded.

These paths establish a mismatch. The screenshots do not identify the actual blocking record. Verify the cases below before declaring a specific cause. Do not assume the previous cross-session ID fix reconciled historical records.

## 1. Reproduce the lock and separate the rules

Start with failing tests in `native/tests/sessiontest.cpp`. Create two sessions for the same project. In the older completed session leave a pending Git job with no live owner. Complete a newer empty session. Reload the temporary store, check both counters and attempt the exact clear-and-save operation. Repeat with a real delayed Git callback, a running transcription, an unresolved bug draft and another project's job.

Introduce a controller query that explains conflicts by action and project ID. Return structured data including the owning session, job kind and reason when applicable. Use the same query when rendering controls and accepting commands. Recheck on Save because a MiraBox or CLI action may have arrived while a dialog was open.

| Action | Policy |
| --- | --- |
| Open editor or inspect settings | Always available for an existing selected project. |
| Change label, vocabulary, Git folder or screenshot editing preference | Allow while idle and during unrelated background work. During a live session apply project metadata to the next session. Apply the editing preference to future capture requests. |
| Set, replace or clear an area | Allow while idle, recording, transcribing or collecting Git details. Serialize with source selection and frame acquisition for this project. A frozen image already in the drawing editor keeps its original pixels. |
| Switch project during a session | Keep the selector locked to the session owner. Editing that owner remains available. |
| Delete project | Retain active-session, draft, recovery, editor and real pending-work protections. Preserve recordings, history and retired IDs. |

Use existing prompt snapshots. Audit the live project lookups in `sessioncontroller.cpp` around lines 834, 923 and 1203. Snapshot the Git folder for the live session before allowing edits to it. Keep prior reports and queued work tied to their original context. If a field cannot be safely changed yet, disable that field alone and say when it becomes available.

Distinguish live or resumable work from historical bookkeeping. Check the owning session, relevant observation or draft, queued requests, outstanding callbacks and recovery state. A completed flag alone is insufficient. A provably orphaned record must not block settings after restart. Classify it without rewriting historical sessions. Keep uncertain cases visible in Diagnostics and preserve destructive-operation guards. Never clear all job records, cancel pending transcription or relax deletion globally.

Keep the CLI's existing observation counters compatible. Label the deck count “Notes processing” or equivalent and give any genuine conflict its own explanation, e.g. “Finishing screenshot 003 for SSRD. Try again when it’s saved.” Include the session ID and job kind in expandable diagnostics. Avoid exposing private paths.

**Exit:** The synthetic zero-count case permits reset, rename and save after restart. Real work completes against its original owner. No historical session file changes. Deletion remains protected.

## 2. Open the correct project in one click

- In `MainWindow`, bind Edit to the active session’s project ID when present, otherwise the selector's item data. Never take the project from the latest report or selected history row.
- Reuse `ProjectEditorDialog` with that ID. Share the opening and refresh logic with `ProjectManagerDialog`. Pass an initial ID into the manager and preserve the selected row on reload. Handle duplicate display names and renames by ID.
- Reuse the project-dialog guard for both entry points. Restore it on cancellation, validation failure and close. Avoid resetting the selection when a save triggers `projectsChanged`.
- Move the clear-boundary checkbox out of project Save. Keep an optional read-only summary directing users to the deck. Preserve “Edit every screenshot after capture.” No-op saves should close without triggering an unrelated dependency check. Keep unsaved input visible after failed writes.
- With no project, retain Create and Import. Disable Edit and area actions. Ensure toolbar wrapping and tab order work at narrow widths.

**Exit:** One click opens SSRD's populated editor from the deck during and outside a session. Manage highlights SSRD initially. Cancel changes nothing and Save updates the displayed label without changing IDs.

## 3. Give capture setup its own path

Reuse `CaptureSourcePicker`, `CaptureSelector`, `CaptureBoundary` and the existing backend. Add a configuration-only request to `CaptureService` or extract its selection flow. Keep this independent of observation creation. Do not simulate Start, Screenshot and End.

1. Bind the request to a project ID and generation. If the saved source is available, offer it preselected with an easy way to switch. A missing or resized source must be replaceable directly. Allow a new rectangle or full window.
2. In `native/app/main.cpp`, distinguish authorized configuration requests from normal session capture. Preserve the active-session requirement for real observations. Take a temporary in-memory preview, hide obstructing deck windows when appropriate, and use the existing source-pixel mapping.
3. Preview before replacing. Escape, Cancel, rejected permission, timeout or lost geometry keeps the previous selection intact. Release temporary sharing and discard preview pixels on every exit. Keep existing session sharing separate. Never save a preview, add a job to session history, open the annotation editor or start the microphone.
4. Save the candidate boundary through a transactional ProjectStore operation patterned on `updateProject`. Route first-shot selection, explicit replacement and clearing through that same persistence path. Publish the new in-memory state and refresh the summary only after successful commit. On failure retain the previous area and offer Retry. Prevent a late callback from restoring a superseded area.
5. Apply new bounds to the next accepted shot, bookmark, drawing or bug capture. Preserve the boundary on already accepted requests. If the source changes, release or invalidate the old stream before obtaining a new frame. Never widen to the desktop when resolution fails.
6. Clear area resets only the selected project's boundary. Explain that the next capture will ask again. Leave existing shots and audio alone. During selection, serialize conflicting capture commands from every entry point with clear feedback. Keep Stop recording responsive. Cancel a pending setup safely on project change, session end or Quit.

Where production capture is disabled, show the existing capability explanation. Keep project editing and clearing saved settings usable. Preserve the G2 Wayland decision.

**Exit:** Set, replace and clear all work before the first session and between shots during a recording. Cancelling leaves the previous area intact. No preview produces a report entry, file, recording or leaked sharing indicator.

## 4. Verification and handoff

- **Storage and controller:** exercise old pending records, delayed real callbacks, queued recovery, saved drafts, cross-project isolation, failure injection, safe deletion and restart. Compare historical file contents before and after.
- **Qt UI:** test direct edit, manager preselection, duplicate labels, no project, save failure, focus return and visible conflict text. Check the layout at 1366 × 768 with 150% scaling.
- **Capture:** fake two sources with distinct corner pixels. Check exact crops, cancelled replacement, stale callback, saving failure, source disappearance, clearing and reselection. Confirm no writes outside the chosen bounds.
- **Hands-on Windows:** select a Firefox game window at 150% scaling before starting. Start a note, take one shot, change the area, take another shot and stop. Both images must belong to one transcript with their respective crops. During transcription, edit the project and clear the area. Start a fresh session and verify the new prompt, repository and selection request. Repeat a capture through MiraBox if available.
- **Regression:** cover Report bug automatic capture, Draw & save, ordinary first-shot selection and CLI controls. Verify per-project preferences survive switching projects and relaunching.

Run from the configured Qt 6.8.x environment.

~~~sh
cmake --preset dev
cmake --build --preset dev --parallel 1
ctest --preset dev --output-on-failure
~~~

Follow repository formatting rules. Update README with the direct workflow and replace the old project-editor clearing instructions. Record observed desktop results separately from synthetic tests in the qualification checklist. Report which fixture reproduced the original denial, how each action is guarded and any checks still requiring hardware.
