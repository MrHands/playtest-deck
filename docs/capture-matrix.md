# Capture Evidence Matrix

## Qualification Rules

Phase 1 is an experiment, not a platform support announcement. Source inspection, synthetic tests,
compilation and physical desktop checks are different evidence. Do not advance to capture-dependent
product work until the supported mode meets the exit criteria. No continuous video is written.

## Hosts

| Host                                    | OS / compositor                                                                                | Toolchain                                           | Scaling                                                               | Evidence                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             |
| --------------------------------------- | ---------------------------------------------------------------------------------------------- | --------------------------------------------------- | --------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Local Windows                           | Windows 10, build 19045 / DWM                                                                  | MSVC 19.38, Qt 6.8.3 (6.11.0 historical)            | DPR 1.5; single 3840x2160 display, 960x540 target                     | Qt 6.8.3 configure/build, CTest, ten-frame WGC window/display checks, hidden probe, covered/fullscreen, per-shot and source-loss checks passed on generated targets; framed-target WGC capture passed after initial DWM content-size adoption; exclusive-fullscreen game captured (3840x2160); yellow WGC border observed, source-picker cancel saved nothing, Qt display comparison remains non-qualified; clean disposable account package/startup checks passed except WGC failed explicitly in the alternate-credential logon session; external revocation unavailable (KI-7), interactive clean-account WGC/acceptance waived (KI-9), unplugged-display and mixed-DPI/scale checks accepted known issues (KI-1) |
| Bazzite (dev container)                 | Bazzite 45 host / KDE Plasma Wayland; Fedora 41 container                                      | GCC 14.3.1, Qt 6.8.3                                | 100%: 1920x1080 DPR 1; 125%: 1536x864 logical DPR 2, portal 1920x1080 | Qt 6.8.3 build, CTest 2/2, offscreen synthetic smoke; 2026-12-29 host portal checks: persistent ten changing 1920x1080 frames and three per-shot prompts passed corner/crop checks; confirmed 125% retry passed; cancel and external stop-sharing produced no error within 30 s; source timestamps/age `-1`; no restore token; G2 decided: no qualifying Qt 6.8 portal mode, production Wayland stays disabled; clean-account/tray/worker/startup checks accepted known issues (KI-3, KI-4, KI-5, KI-6)                                                                                                                                                                                                              |
| Fedora 41 container (2026-12-30 checks) | Fedora Linux 41 container; host kernel 7.3.6-ogc4.1.fc45.x86_64; no graphical session observed | GCC 14.3.1, Qt 6.8.3 (Qt6Core 6.8.3, system prefix) | Not observed                                                          | Native configure/build and 13/13 offscreen CTest; Linux packaging script checks; AppDir staged, inspected and smoke-launched offscreen with staged CLI IPC; Flatpak 1.16.1 bundle built/installed in disposable user dirs with bundled runtime and manifest-verified offline probe passing. No desktop capture, portal/PipeWire, real tray, audio device, startup or sign-in observation; no capture row advanced.                                                                                                                                                                                                                                                                                                   |
| Fedora KDE                              | Unavailable / KDE Plasma Wayland intended                                                      | Qt 6.8.x intended                                   | Not observed                                                          | Secondary coverage unavailable; accepted known issue KI-11                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           |

## Candidate Backends

| Candidate                       | Source selection and permissions                                                                      | Stream / restoration                                                                        | Current scope                                                                                                                                                                                                   |
| ------------------------------- | ----------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Native Windows Graphics Capture | Probe explicitly selects an HWND or HMONITOR; system border is not disabled; policy remains in effect | One capture session, bounded frame pool; Stop releases source; no saved authorization       | Preferred experimental path on this tested Windows desktop; stable selected window/display only                                                                                                                 |
| Qt Multimedia on Windows        | `QScreenCapture` display or `QWindowCapture` enumerated window                                        | Persistent `QMediaCaptureSession`; per-shot mode tears it down                              | Window comparison passed; display comparison failed target-corner validation; source age unknown                                                                                                                |
| Qt Multimedia on Wayland        | Portal chooses the display; Qt's `setScreen()` cannot choose or identify it                           | Qt 6.8 portal uses `persist_mode=0`; repeated starts may prompt again; no restore-token API | Prototype only; G2 decision 2026-12-29: no tested Qt 6.8 portal mode satisfies source identity, freshness, explicit cancel/revocation errors and restoration; keep production Wayland disabled and retain fakes |

Qt 6.8's portal path requests `types=1`, `multiple=false`: displays only. Do not expose a false
preselected-window promise on Wayland. A direct ScreenCast portal adapter is needed if selected
windows, restore tokens or capture-native timestamps are required. No full-desktop fallback is
implemented when a source, permission or rectangle fails.

## Timing And Freshness

- The probe holds one latest image, one optional in-flight Qt conversion, and the last frozen crop.
- Windows readback uses a bounded WGC frame pool; source resize requires reselection.
- A hidden capture waits for a new frame after a 250 ms compositor settling interval. That interval
  is not proof of exclusion; inspect changing-target evidence separately.
- `commandToFrameMs` includes hiding, settling and any cold authorization/startup time.
- `deliveryAgeMs` is age since image delivery to the application, not capture age.
- Native WGC `SystemRelativeTime` can be compared with QPC; `sourceAgeUs` records that comparison.
- WGC readback and GPU waits run on a dedicated worker. A future presentation timestamp up to 50 ms
  ahead is held in one bounded slot until its instant; it is never reported with a negative age.
  Frames older than 250 ms, further-future timestamps and non-increasing timestamps fail.
- Qt frame timestamps are not generally absolute source timestamps. DXGI native presentation time is
  discarded; PipeWire's Qt 6.8 path emits frames without assigning source timestamps. Qt path
  metrics report unknown source age as `-1`, never as zero-latency capture.
- Invalid frames, geometry changes, non-increasing known timestamps and capture timeout fail
  visibly. Strict source-age rejection on the Qt portal path remains unqualified. A static image is
  not, on its own, evidence that a source is stale.

## Checks

| Scenario                            | Windows native WGC                                                                                                                                                                                                                                                                                                                        | Windows Qt path                                                                        | Bazzite portal                                                                                                                                                                 | Fedora portal        |
| ----------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------- |
| Ten changing frames, probe excluded | Passed window/display with Qt 6.8.3; actual hidden-probe window check passed; yellow WGC capture border observed around the generated target during `--smoke-wgc`                                                                                                                                                                         | Window passed without deck with Qt 6.8.3; display still fails target-corner validation | Passed ten changing 1920x1080 persistent frames and three per-shot frames on a fullscreen pattern target; hidden-probe exclusion not exercised on Wayland                      | Not observed (KI-11) |
| Known source-pixel rectangle        | Passed synthetic PNG pixel checks and native window/display crop checks with Qt 6.8.3                                                                                                                                                                                                                                                     | Window passed; display corner failure blocks qualification                             | Passed corner and known 256x16 crop checks at 100% and confirmed 125% scaling; product manual-bound selection not exercised                                                    | Unavailable (KI-11)  |
| Persistent versus per-shot latency  | Measured for window and display with Qt 6.8.3, see below                                                                                                                                                                                                                                                                                  | Measured for window with Qt 6.8.3                                                      | Persistent first frame 4878 ms including consent, warm frame intervals 18-50 ms; per-shot 3 prompts, command-to-frame 2449-3771 ms including human approval                    | Not observed (KI-11) |
| Consent / cancel / re-prompt        | WGC exposes no consent dialog or re-prompt on this host; yellow capture border observed; source-picker Cancel saved no image or observation; restart and offline reopen reused saved bounds without a prompt; clean alternate-credential logon session failed explicitly (`Windows Graphics Capture could not start...`) without crashing | Not exercised (KI-8)                                                                   | Portal consent appeared for every start; cancel produced no frame and no `CaptureStream::failed` signal within 30 s; per-shot, release/restart and process restart re-prompted | Not observed (KI-11) |
| Revoke permission / stop sharing    | Ten repeated per-shot releases/restarts passed with Qt 6.8.3; close/minimize source rejected without widening; Windows 10 19045 exposes no taskbar revocation control; external revocation unavailable (KI-7)                                                                                                                             | Per-shot teardown/restart passed; external revocation unavailable (KI-7)               | External stop-sharing from KDE after one frame produced no `CaptureStream::failed` signal within timeout; stop/restart re-prompted; no explicit source-loss error              | Not observed (KI-11) |
| Source closes / geometry changes    | Generated target destruction and resize rejected, no final image saved with Qt 6.8.3; framed window WGC initial outer-size/content-size mismatch adopted once and pool rebuilt (product capture 962x586), later changes still rejected; clean alternate-session WGC failure now caught as explicit error                                  | Not exercised (KI-8)                                                                   | Single-display host: display unplug and runtime geometry change are KI-6; scale change between starts tested at 100% and 125%                                                  | Not observed (KI-11) |
| Covered / minimized / fullscreen    | Covered and Qt-fullscreen generated target passed with Qt 6.8.3; minimized source rejected; exclusive-fullscreen Unity game (forced window-mode exclusive, full monitor) captured 3840x2160 PNG through product WGC with dialog/probe excluded                                                                                            | Not exercised (KI-8)                                                                   | Fullscreen pattern target used; covered/minimized/source-loss rows not tested                                                                                                  | Not observed (KI-11) |
| Restart / authorization restoration | No restoration implemented; repeated probe process starts, per-shot restarts, app restart and offline reopen with saved bounds passed; mixed-scale restart is KI-1                                                                                                                                                                        | Not exercised (KI-8)                                                                   | Qt 6.8 has no persistence token; every per-shot/restart/process start prompted again; indicator release was not observed                                                       | Unavailable (KI-11)  |
| Fractional or mixed DPI             | DPR 1.5 passed with Qt 6.8.3; mixed-monitor and scale-change checks accepted known issue KI-1                                                                                                                                                                                                                                             | Window DPR 1.5 passed; other checks not qualified (KI-8)                               | 100% DPR 1 and 125% logical 1536x864 DPR 2 with 1920x1080 portal frames passed confirmed corner/crop checks; runtime scale change and mixed displays are KI-6                  | Not observed (KI-11) |

## Observed Windows Timing

These are individual development runs on the host above, not performance guarantees. Each row
accepted ten different generated-target frames. Warm figures exclude the initial cold frame. The
direct verification harness does not include the UI's deliberate 250 ms hiding interval.

| Backend / source | Persistent cold first frame | Persistent warm range (median) | Per-shot range (median, all ten) | Native presentation age |
| ---------------- | --------------------------- | ------------------------------ | -------------------------------- | ----------------------- |
| WGC window       | 413 ms                      | 32-96 ms (64 ms)               | 233-329 ms (246.5 ms)            | Persistent 3.7-18.3 ms  |
| WGC display      | 297 ms                      | 45-88 ms (51 ms)               | 253-326 ms (279.5 ms)            | Persistent 20.0-45.4 ms |
| Qt window        | 460 ms                      | 5-68 ms (55 ms)                | 194-508 ms (211 ms)              | Unknown; reported as -1 |
| Qt display       | Failed target-corner check  | Not qualified                  | Failed target-corner check       | Unknown                 |

The actual hidden-probe WGC run also passed ten captures and a saved PNG/JSON round trip. It
measured 529 ms for the first command and 253-271 ms thereafter, including the 250 ms settling
interval; native presentation age was 3.2-16.5 ms. Only the final already-cropped image and metrics
were written, into an auto-cleaned temporary directory. No real sessions were opened.

### Qt 6.8.3 Windows re-run (2026-12-29)

A Qt 6.8.3 MSVC 2022 kit (Core, Gui, Widgets, Multimedia, Test) was installed locally at
`C:/SDK/Qt/6.8.3/msvc2022_64`. Configure and build used the `dev` preset without
`DECK_ALLOW_NEWER_QT`; CTest passed 2/2 with the kit `bin` on `PATH`. Interactive commands ran on
the same Windows desktop with generated targets and temporary output only. Complete outputs were
saved under `%USERPROFILE%/AppData/Local/Temp/kilo/qt68-evidence/`.

| Command                                                              | Qt    | Result                                                                                                                              |
| -------------------------------------------------------------------- | ----- | ----------------------------------------------------------------------------------------------------------------------------------- |
| `--verify-wgc`                                                       | 6.8.3 | Exit 0; ten changing window frames, corners and crops verified; cold 431 ms, warm 47-96 ms (median 48 ms), native age 2.1-17.6 ms   |
| `--verify-wgc --per-shot`                                            | 6.8.3 | Exit 0; ten frames; 257-289 ms (median 273 ms); native age 4.0-19.4 ms                                                              |
| `--verify-wgc-display`                                               | 6.8.3 | Exit 0; ten 3840x2160 display frames and known target rectangle; cold 298 ms, warm 18-88 ms (median 65 ms), native age 14.8-41.9 ms |
| `--verify-wgc-display --per-shot`                                    | 6.8.3 | Exit 0; ten frames; 268-316 ms (median 300 ms); native age 17.7-37.5 ms                                                             |
| `--verify-wgc --covered`                                             | 6.8.3 | Exit 0; ten changing covered-target frames; 48-253 ms (median 49 ms)                                                                |
| `--verify-wgc --fullscreen-target`                                   | 6.8.3 | Exit 0; ten fullscreen generated-target frames; 21-269 ms (median 61 ms)                                                            |
| `--smoke-wgc`                                                        | 6.8.3 | Exit 0; hidden probe, ten changing frames, saved PNG/JSON round trip; 252-524 ms (median 272 ms), native age 3.2-13.9 ms            |
| `--verify-qt` and `--verify-qt --per-shot`                           | 6.8.3 | Exit 0; ten window frames; persistent 14-407 ms (median 63 ms), per-shot 190-387 ms (median 203 ms); source age unknown (`-1`)      |
| `--verify-qt-display` and `--verify-qt-display --per-shot`           | 6.8.3 | Exit 1; target-corner validation still fails; path remains non-qualified and is not a WGC fallback                                  |
| `--smoke-wgc --close-target`, `--resize-target`, `--minimize-target` | 6.8.3 | Exit 1 with explicit loss/size errors and no final image saved                                                                      |

These are automated generated-target observations. The Windows handoff re-ran them on 2026-12-29
with the same Qt 6.8.3 kit, and added the real product capture checks below. External revocation is
unavailable on Windows 10 19045 (no OS control, recorded as a limitation); unplugged-display and
mixed-DPI/scale-change checks are accepted known issues on Windows (KI-1). Bazzite portal capture
was observed separately in the G2 section below; Fedora KDE remains accepted known issue KI-11. No
physical support beyond the tested Windows WGC generated-window/display and exclusive-game modes is
claimed.

### Windows handoff observations (2026-12-29)

The Windows handoff repeated the generated-target matrix on Windows 10 build 19045 (DWM, single
3840x2160 display at DPR 1.5) with Qt 6.8.3 and MSVC 19.38. Logs are under
`%TEMP%\kilo\qt68-evidence\`.

- `--verify-wgc`, `--verify-wgc --per-shot`, `--verify-wgc-display`,
  `--verify-wgc-display --per-shot`, `--verify-wgc --covered`, `--verify-wgc --fullscreen-target`
  and `--smoke-wgc` all exited 0 with ten changing frames, corner/crop checks and `hiddenProbe=true`
  for the smoke run.
- `--verify-qt-display` and `--verify-qt-display --per-shot` still exited 1 on target-corner
  validation; the Qt display path remains non-qualified and is not used as a WGC fallback.
- Desktop screenshots sampled while `--smoke-wgc` was active showed a bright yellow WGC capture
  border around the generated target window. No consent dialog or taskbar revocation control was
  observed on Windows 10 build 19045. The probe window was hidden and absent from capture.
- Through the real product capture path, cancelling the source picker for a screenshot request saved
  no screenshot file and created no committed observation; the request returned accepted as an async
  command acceptance only.
- A windowed `--pattern` target exposed an initial WGC size mismatch: `GraphicsCaptureItem.Size()`
  reported the outer window bounds (982x596) while the first frame content and DWM bounds were
  962x586. `WindowsCaptureWorker` now adopts that initial window content size once and rebuilds the
  frame pool; released/source-loss checks and all later geometry changes still fail visibly. A
  product capture of the framed pattern target then saved a valid 962x586 PNG. The automated
  `--verify-wgc` harness continues to use its frameless target.
- Still unobserved physical/user-assisted rows: external sharing revocation is unavailable on
  Windows 10 19045 (KI-7), and unplugging/reconnecting a display plus mixed-DPI and runtime
  scale-change checks are accepted known issues on this single-display host (KI-1). Repeated probe
  process starts, per-shot restarts, product restarts and offline reopen already passed without a
  WGC prompt. No claim is made for known issues.

### Windows handoff continuation (2026-12-29)

Following the Linux G2 handoff, the elevated Windows shell disabled the legacy `Playtest Recorder`
task and created a disposable clean local account for package/startup checks.

- Exclusive-fullscreen game: `FISH FEAR ME.exe` launched with
  `-screen-fullscreen 1 -window-mode exclusive -screen-width 1920 -screen-height 1080` created a
  full-monitor WS_POPUP window. The product's saved-boundary WGC capture saved a 3840x2160 PNG
  showing the game menu with no probe or dialog pixels.
- Clean alternate-credential logon session: Qt's eager `QScreenCapture`/`QWindowCapture` members and
  WGC `GraphicsCaptureItem` activation failed with `E_OUTOFMEMORY` (`std::bad_alloc`). The product
  exposed and fixed this by constructing Qt screen/window capture objects lazily, removing the
  `GraphicsCaptureSession::IsSupported()` pre-check, and catching `std::exception`/`bad_alloc` plus
  a fallback in the WGC worker. In the clean alternate session a capture request now failed
  explicitly with `Windows Graphics Capture could not start. Reselect a visible source.` while the
  app stayed alive; the same package captured on the developer interactive desktop. The product
  executable was also made a Windows GUI subsystem binary so tray launch creates no console window.
- On the clean account, packaged tray launch, second-launch activation, CLI/IPC, Diagnostics
  worker-script resolution/dependencies, audio/multimedia device listing, real microphone dictation
  with packaged-worker transcription, launcher generation and safe shutdown passed. WGC capture
  could not be qualified in an alternate-credential logon session; true interactive clean-account
  sign-in capture/acceptance is accepted known issue KI-9 (waived by the user).
- Native startup through Diagnostics on the clean account wrote the single HKCU Run value
  `PlaytestDeck` (`--tray`), with no Startup-folder item; launching the stored command produced a
  hidden tray process with no project, worker or recording; disabling removed the value. The literal
  interactive logon/sign-in event was not observed because it would end the agent session.
- Device-loss check: elevated software disable of the selected audio endpoint or USB composite
  device while recording did not detach the active stream from Qt's input list (the recording
  completed a full 60 s WAV); disabling the USB device while idle removed it from Qt's list. A
  `QMediaDevices::audioInputsChanged` handler was added to `AudioRecorder`, but actual physical
  unplug/partial-WAV retention and disconnect recovery are accepted known issues KI-2.
- Final acceptance dry run on the developer desktop with the staged package and the then-restored
  acceptance script produced five ordered entries (001 two-image note, 002 standalone image, 003
  annotated image, 005 two-segment interrupted/resumed note, 006 bug with image/comment/dictation
  take) and no cancelled 004 files; all 13 report links resolved, all PNGs were 900x520 cropped
  bounds, and offline restart reopened the session from Review. Interactive clean-account acceptance
  is accepted known issue KI-9.

## Gate G2 Decision And Wayland Observations (2026-12-29)

**Decision:** No tested Qt 6.8 ScreenCast portal/PipeWire mode qualifies for production Wayland
capture. Keep production Wayland capture disabled and retain the restricted display-only prototype
and fakes. A direct ScreenCast portal/PipeWire adapter or a future Qt API must provide explicit
source identity, source-pixel bounds under scaling, capture-native timestamps/freshness, explicit
cancellation/source-loss errors, and permission release/restoration; the Qt 6.8.3 path tested here
provides none of those controls.

Observed on the Bazzite 45 host KDE Plasma Wayland session from the Fedora 41 container with Qt
6.8.3, the FFmpeg media backend, and a temporary verification harness using the product
`CaptureStream`/`FrameBuffer` path (not the probe UI or hidden-probe path):

- The Qt portal path requests `types=1`, `multiple=false`, `persist_mode=0`. `setScreen()` does not
  identify or choose the display; the user selects it in the portal dialog. Selecting eDP-1/Screen 1
  worked. Selecting `Share virtual screen` returned a 1920x1080 portal stream but `QScreenCapture`
  failed with `Failed to open pipewire remote file descriptor` after the PipeWire open timeout.
- Persistent mode: ten changing 1920x1080 frames passed corner and known 256x16 crop checks at 100%
  scaling. `commandToFrameMs` was 4878 ms for the first frame including portal consent, then
  4911-5213 ms for the remaining frames (18-50 ms frame intervals). Per-shot mode: three shots
  prompted three times and passed corner/crop checks; `commandToFrameMs` was 2449-3771 ms including
  human approval. Release/restart prompted twice and passed (first 8030 ms, restart 1456 ms). Every
  new process also prompted again.
- Scaling: at 100% the screen was 1920x1080 at DPR 1. At 125% the logical screen was 1536x864 at DPR
  2 while portal frames remained 1920x1080; a confirmed eDP-1 selection passed corner/crop checks.
  An earlier 125% attempt with an unconfirmed selection had a corner mismatch. Runtime scale change
  during an active stream and mixed-display checks are accepted known issue KI-6.
- Cancel: cancelling the portal dialog produced no frame and no `CaptureStream::failed` signal
  within a 30 s timeout; the start remained pending. External stop-sharing from the KDE indicator
  after one frame produced no `CaptureStream::failed` signal within the timeout. Neither path gave
  an explicit cancellation or source-loss error.
- Freshness: `sourceTimeUs` and `sourceAgeUs` were `-1`; the Qt 6.8 PipeWire path provided no source
  timestamps, so strict source-age rejection remains unqualified.
- Source loss/geometry: display unplug and runtime geometry change were unavailable on this
  single-display host; accepted known issue KI-6.
- Container caveat: rootless container uid mapping made libdbus EXTERNAL authentication fail while
  GDBus worked; a temporary test-only `LD_PRELOAD` getuid shim was used for Qt D-Bus inside this
  container. The native host application does not need that workaround. Stderr also carried an
  inherited X11 authorization warning; capture used Wayland/PipeWire.

These results resolve G2 as a negative decision: no production Wayland capture mode is enabled, and
Wayland support is not claimed. The Windows Qt display path remains non-qualified and is not a WGC
fallback.

## Product Capture Boundary Implementation

The continuation implementation added `CaptureBoundary`, `CaptureService`, `CaptureSelector`, saved
per-project boundaries and `FakeCaptureBackend` behind controller acceptance-time ownership.
Synthetic tests verify source-pixel cropping, negative monitor origins, letterboxing, fractional DPI
mapping, fixed-rectangle geometry rejection, full-window geometry following, unavailable-source
rejection without fallback, cancel/late-callback isolation and immediate per-shot release. These are
not general desktop observations; the qualification rows above stay unqualified where noted. A
2026-12-29 Windows handoff run additionally observed product WGC captures of the framed `--pattern`
target (962x586, after the initial content-size adoption fix) and an exclusive-fullscreen Unity game
(3840x2160), a cancelled source-picker request saving no image or observation, and the five-entry
acceptance dry run with 900x520 fixed crop bounds on the developer desktop. Clean-account
interactive capture/acceptance is accepted known issue KI-9 because WGC failed explicitly in the
alternate-credential logon session.

Evidence supports persistent native WGC for the tested Windows mode. Do not select the Qt display
path as a fallback for a WGC failure. Investigate its target-corner mismatch before relying on it.
On Wayland, G2 is resolved against enabling production capture until a portal/PipeWire mode with
explicit identity, freshness, cancellation/revocation and restoration controls is tested. The tested
Windows exclusive-fullscreen source was a real Unity game window; protected graphics/content,
display unplug and mixed-DPI/runtime scale remain untested (KI-1). Human permission/indicator checks
remain unqualified on Windows beyond the observed capture border and unavailable external-revocation
control (KI-7).

## Reproducible Desktop Procedure

Build as described in the README. Use an output folder outside `playtests/` and never point the
probe at legacy sessions.

1. Launch `playtest-deck-probe --pattern` in a separate process. It displays four coloured corners,
   binary frame counter, text counter and moving bar.
2. Launch the probe normally. Select that target's WGC window on Windows, or explicitly authorize
   the intended display in the Wayland portal. Set source-pixel X/Y/width/height. Do not interpret
   logical screen coordinates as pixels.
3. Start sharing. Record the observed permission dialog, border or compositor indicator, source
   dimensions, scaling, OS, compositor and Qt version. The probe log shows sharing state.
4. Capture and save ten individual crops, inspecting each changing counter and ensuring the probe
   does not appear. Then run Ten hidden captures for timing. Only that batch's final frozen cropped
   PNG is saved; JSON contains metrics for its accepted frames. The source stream is never encoded
   to disk. Repeat with persistent mode unchecked.
5. Test covered, minimized, fullscreen and closed sources independently. Revoke permission, stop and
   restart sharing, restart the application, change scaling, and cancel the portal picker. Capture
   any failure messages. Never substitute a different display to make a failure pass.
6. Stop sharing explicitly and verify the OS indicator ends. Record actual results in this table.

Windows-only automated desktop checks `--verify-wgc` and `--verify-qt` open their own frameless
changing target without opening the deck. They check ten different frames, all four corner colours,
and every pixel of a known crop against its source frame. Add `--per-shot` to restart authorization
between frames. These commands exercise an actual interactive desktop and must not be added to
headless CTest. They are narrower than a game, physical permission or user-operated hidden-probe
test. The corresponding `--verify-wgc-display` and `--verify-qt-display` flags capture the target's
monitor, validate its known source-pixel location, and write no desktop files.

`--verify-wgc --covered` covers the generated target with another generated window;
`--verify-wgc --fullscreen-target` uses a Qt fullscreen target. `--smoke-wgc` exercises the actual
hide/capture/preview/save path, using only generated pixels and temporary output. Adding
`--close-target`, `--resize-target` or `--minimize-target` to that smoke command is an intentional
negative test: expected exit code 1, an explicit source-loss/size error, and no final image saved.

### Windows Qt 6.8.x handoff

Install a Qt 6.8.x MSVC 2022 x64 kit with Multimedia on the Windows handoff machine; the existing Qt
6.11 kit is unqualified. Use an MSVC 2022 developer terminal and configure without
`DECK_ALLOW_NEWER_QT`:

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=C:/Qt/6.8.x/msvc2022_64
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Run the Windows automated checks from `solution\native\playtest-deck-probe.exe` and record the Qt
6.8.x version and results in the tables above. Remaining manual observations (unplugged-display and
mixed-DPI/runtime scale) are accepted known issues KI-1; external revocation is unavailable on
Windows 10 19045 (KI-7, do not invent a pass). Synthetic CTest and generated-target commands do not
satisfy those rows. Keep `--verify-qt-display` non-qualified if target-corner validation still
fails.

## Source Evidence

The Qt 6.8 source tree inspected was commit `6d884928ff3224c560e9edea601c581b2ea9f131`:

- [Portal implementation](https://github.com/qt/qtmultimedia/blob/6d884928ff3224c560e9edea601c581b2ea9f131/src/multimedia/pipewire/qpipewire_screencapturehelper.cpp):
  ScreenCast CreateSession, SelectSources, Start, OpenPipeWireRemote; no persistent authorization
  requested.
- [Screen capture limitations](https://github.com/qt/qtmultimedia/blob/6d884928ff3224c560e9edea601c581b2ea9f131/src/multimedia/recording/qscreencapture-limitations.qdocinc):
  experimental Wayland, FFmpeg backend, portal and PipeWire requirements.
- [Windows DXGI screen path](https://github.com/qt/qtmultimedia/blob/6d884928ff3224c560e9edea601c581b2ea9f131/src/plugins/multimedia/ffmpeg/qffmpegscreencapture_dxgi.cpp).
- [Windows WGC window path](https://github.com/qt/qtmultimedia/blob/6d884928ff3224c560e9edea601c581b2ea9f131/src/plugins/multimedia/ffmpeg/qffmpegwindowcapture_uwp.cpp)
  and GDI fallback in `qgdiwindowcapture.cpp`.
- [Qt frame grabber timing](https://github.com/qt/qtmultimedia/blob/6d884928ff3224c560e9edea601c581b2ea9f131/src/plugins/multimedia/ffmpeg/qffmpegsurfacecapturegrabber.cpp):
  elapsed grabber time, not native presentation time.
- Installed Qt 6.11.0 headers and local `qscreencapture.html` / `qwindowcapture.html` were also
  inspected. Newer installed documentation is not evidence that Qt 6.8 binaries were tested.
