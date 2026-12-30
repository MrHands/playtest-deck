# Node production retirement parity

Status: implemented 2026-12-30 under explicit user authorization to continue the release-readiness
plan and retire the legacy Node/web production path (KI-10). This record is written before legacy
files are moved or removed. The native Qt application is the only supported installation path;
historical migration evidence remains dated in [migration-status.md](migration-status.md),
[capture-matrix.md](capture-matrix.md), [qualification-checklist.md](qualification-checklist.md) and
[KNOWN-ISSUES.md](../KNOWN-ISSUES.md).

## Scope

- Move `playtest/worker.py` and `playtest/requirements.txt` to `worker/` without changing the
  installed `share/playtest-deck/worker.py` and `share/playtest-deck/requirements.txt` contract.
  Update `native/deploy/package-windows.ps1`, `native/deploy/package-linux.sh`,
  `native/deploy/stage-worker-runtime.ps1`, `native/deploy/setup-worker.sh`, the Flatpak manifest,
  `.vscode/tasks.json`, developer mode paths in `native/core/speechruntime.cpp` and developer setup
  docs.
- Move `playtest/fixtures/sessions/` to `native/testsupport/fixtures/sessions/` and update
  `native/tests/CMakeLists.txt` and report tests. Retain schema-less, schema 1, schema 2 and
  future-schema protection cases.
- Remove legacy `playtest/*.mjs`, legacy tests and fake worker, `playtest/notify.ps1`,
  `playtest/screenshot.ps1`, `playtest/playtest-recorder.service`, token setup, `web/`,
  `preview.png`, `package.json` and `package-lock.json` only after this parity record and the native
  checks below. Retain `prettier.config.js` for optional Markdown documentation formatting without a
  Node/npm build or test toolchain. Keep the native deploy scripts, launchers and
  `native/testsupport/fakeworker.py`.
- Remove the Node CI job and Node/Prettier setup from `.devcontainer` and `.vscode`, and update
  `README.md`, `AGENTS.md`, `KNOWN-ISSUES.md` KI-10, migration status and qualification checklist.
- No automatic rewriting of historical sessions is restored. Legacy imported output remains
  read-only; review uses `SessionReader`/`ReportExporter` and never writes source fixtures.

## Legacy test parity (12 tests)

| Legacy test                                                                                              | Native coverage or retired behaviour                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           |
| -------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `recorder.test.mjs`: real HTTP lifecycle captures classified notes, preserves order and finalizes report | `sessiontest.cpp`: `startEndRejectionsAndSessionNumbering`, `reverseCaptureCompletionsPreserveOwnershipAndOrder`, `attachmentWindowExcludesStoppingQueuedAndTranscribing`, `finalizationWaitsForCaptureAndTranscriptionSettlement`, `recordingFailureAndRetryKeepEvidence`, `failedCaptureWithSuccessfulSpeechKeepsBoth`; `reporttest.cpp`: `schema3ExportExcludesDraftsAndRebuildsAfterFailure`, `legacyReportsMatchSpecificationAndKeepSourceFiles`; private IPC: `instancetest.cpp`: `requestsAreBoundedValidatedAndIdempotent`. HTTP transport is retired; private local IPC preserves ordered notes, attachments, classification and report finalization. |
| `recorder.test.mjs`: failed screenshots and speech are recorded; audio stays available and retry works   | `sessiontest.cpp`: `recordingFailureAndRetryKeepEvidence`, `failedCaptureWithSuccessfulSpeechKeepsBoth`, `retainedPromptUsedOnRetryAfterProjectEdit`; `audiotest.cpp`: `transcriptionQueueSerializesOrdersAndRetries`; `bugtest.cpp`: `dictationBindsFieldPreservesTypingAndRetries`, `draftRecoveryRestoresTextStrokesAndPendingTakes`. Failed screenshot/transcription states, retained audio and retry are native behavior.                                                                                                                                                                                                                                 |
| `recorder.test.mjs`: queued transcription is recovered after service restart                             | `sessiontest.cpp`: `recoveryRepairsPendingWorkAndLeavesLegacyUntouched`, `recoveryPreservesPreviousStateOnWriteFailure`, `finalizationWaitsForCaptureAndTranscriptionSettlement`, `shutdownWaitsForDelayedWritesAndRecovers`; `audiotest.cpp`: `transcriptionQueueSerializesOrdersAndRetries`, `workerAdapterRoundTripsOfflineMalformedAndCrashRecovery`. Recovery repairs pending work and leaves legacy files untouched.                                                                                                                                                                                                                                     |
| `recorder.test.mjs`: persistent worker protocol and real FFmpeg WAV capture with synthetic audio         | `audiotest.cpp`: `workerAdapterRoundTripsOfflineMalformedAndCrashRecovery`, `wavHeaderIsWellFormedAndBounded`, `workerScriptPathResolvesWorkingBundledAndFallbackLocations`, `speechSetupControllerStatesAndProbe`. Persistent JSON-lines worker reuse is retained; external FFmpeg CLI capture is retired in favor of Qt Multimedia bounded WAV recording with native WAV header validation.                                                                                                                                                                                                                                                                  |
| `recorder.test.mjs`: dashboard serves no token and rejects unrelated website requests                    | Retired HTTP dashboard/token authentication. Replaced by private local IPC tests `instancetest.cpp`: `secondLaunchActivatesOwnerWithoutReplacingIt`, `requestsAreBoundedValidatedAndIdempotent`, plus the CTest `no-http-listener` package/source check and staged package checks asserting no `web/`, token, legacy HTML or HTTP listener code.                                                                                                                                                                                                                                                                                                               |
| `sessions.test.mjs`: schema2 saved session with multiple screenshots recovers intact                     | `reporttest.cpp`: `legacyFixturesReadOnlyAndRejectUnknownOrUnsafe`, `legacyReportsMatchSpecificationAndKeepSourceFiles`; fixture `native/testsupport/fixtures/sessions/schema2/saved/`. Multiple screenshot records and report links remain readable.                                                                                                                                                                                                                                                                                                                                                                                                          |
| `sessions.test.mjs`: pending screenshots resolve to saved or failed on recovery                          | `reporttest.cpp`: `legacyFixturesReadOnlyAndRejectUnknownOrUnsafe` (schema2 pending fixture coverage added in native fixtures/tests), `sessiontest.cpp`: `recoveryRepairsPendingWorkAndLeavesLegacyUntouched`. Pending entries resolve to saved or explicit failed state without rewriting legacy fixtures.                                                                                                                                                                                                                                                                                                                                                    |
| `sessions.test.mjs`: failed schema2 session keeps failures after recovery                                | `reporttest.cpp`: `legacyFixturesReadOnlyAndRejectUnknownOrUnsafe` with `schema2/failed` fixture, `legacyReportsMatchSpecificationAndKeepSourceFiles`; `sessiontest.cpp`: `recoveryRepairsPendingWorkAndLeavesLegacyUntouched`. Explicit screenshot/transcription failure status is preserved.                                                                                                                                                                                                                                                                                                                                                                 |
| `sessions.test.mjs`: legacy schema1 single screenshot recovers with relative link                        | `reporttest.cpp`: `legacyFixturesReadOnlyAndRejectUnknownOrUnsafe`, `legacyReportsMatchSpecificationAndKeepSourceFiles`; fixture `native/testsupport/fixtures/sessions/schema1/legacy/`. Relative legacy link remains read-only.                                                                                                                                                                                                                                                                                                                                                                                                                               |
| `sessions.test.mjs`: schema-less legacy session recovers like schema 1                                   | Added native fixture/test under `native/testsupport/fixtures/sessions/schemaless/legacy/` and `reporttest.cpp` schema-less case; recovery treats it as schema 1 read-only and preserves source bytes.                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `sessions.test.mjs`: future schema sessions are never recovered or rewritten                             | `reporttest.cpp`: `legacyFixturesReadOnlyAndRejectUnknownOrUnsafe` future schema 4 rejection with unchanged bytes; `sessiontest.cpp`: `recoveryRepairsPendingWorkAndLeavesLegacyUntouched` future schema 99 rejection with unchanged bytes and no report.                                                                                                                                                                                                                                                                                                                                                                                                      |
| `sessions.test.mjs`: fixtures remain unchanged after recovery runs                                       | `reporttest.cpp`: fixture immutability snapshot/byte comparisons across schema-less/schema1/schema2/future cases; `sessiontest.cpp`: `recoveryRepairsPendingWorkAndLeavesLegacyUntouched` leaves legacy session bytes unchanged.                                                                                                                                                                                                                                                                                                                                                                                                                               |

## Preserved behaviors

Ordered notes, multiple screenshots, independent capture failures, audio retry, interrupted jobs,
persistent worker reuse, historical report links, fixture immutability and future-schema protection
are retained in native tests as mapped above. Private local IPC replaces the browser-auth/dashboard
test; no HTTP listener, token or legacy web asset is part of the native package.

## Deletion gate evidence

Recorded in [qualification-checklist.md](qualification-checklist.md) (Milestone 4 · Node retirement)
and [migration-status.md](migration-status.md) (Node retirement execution 2026-12-30):

- `cmake --preset dev`, `cmake --build --preset dev --parallel 1` and
  `ctest --preset dev --output-on-failure` passed 13/13 on the native-only tree, including
  `report-core` fixture parity, `no-http-listener` and deployment script checks.
- A clean copy of tracked/nonignored files without `package.json`, `node_modules`, ignored config or
  checkout history configured, built and passed 13/13 CTest tests with no project npm setup.
- `test-package-linux.sh` passed under Git Bash; `test-package-windows.ps1` passed in CTest;
  `installer-windows` staged the `worker/` layout and built `PlaytestDeck-0.1.2-x64.msi`.
- Active script/source search found no `web/`, legacy `playtest/*.mjs`, Node invocation, token
  setup, legacy ports or service files in the native-only tree; staged package inspection found no
  legacy web/token/HTTP files and native source contains no HTTP listener/token authentication
  references.
- `prettier.config.js` remains only for optional Markdown docs formatting; no Node build or test
  dependency remains. Removal is tracked as deletions and moves in Git.
