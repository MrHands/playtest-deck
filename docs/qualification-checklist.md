# Manual Qualification Checklist

CI runs synthetic/offscreen tests only. The following checks require a real desktop session,
hardware, user interaction or separate authorization and remain pending until observed and recorded
in `docs/capture-matrix.md` or `docs/migration-status.md`. Never mark them passed from headless or
fake-device output. The Windows-side execution procedure is in
[docs/windows-handoff.md](windows-handoff.md); Linux/Wayland rows still require a Linux desktop.

## Capture evidence (Windows, Qt 6.8.x)

- [x] Observe the OS sharing indicator while WGC is active and count ten changing frames. Observed
      2026-12-29 on Windows 10 19045: bright yellow WGC capture border around the generated target
      during `--smoke-wgc`; ten changing frames, hidden probe and PNG/JSON round trip passed. No
      consent dialog or taskbar sharing control; this used the generated target, not the interactive
      probe controls.
- [x] Cancel a capture request and verify no image is saved. Cancelled the real product
      `Choose capture source` dialog on 2026-12-29; session stayed at zero observations and no
      screenshot file was written.
- [ ] Revoke sharing externally and verify explicit source loss without widening. Close/minimize
      negative checks reject without widening, but no external OS revocation control was observed on
      Windows 10 19045; remains pending.
- [ ] Exercise an exclusive-fullscreen game target (not a generated Qt fullscreen window).
- [ ] Unplug a display during capture and reselect after reconnect. Single-display host; pending.
- [ ] Check mixed-DPI and scale changes and restart/re-prompt behavior. DPR 1.5 and repeated process
      starts passed; mixed-display, scale-change and explicit re-prompt checks pending; WGC has no
      consent prompt on this host.
- [x] Keep the failed Qt display comparison recorded as non-qualified, never as a fallback.
      `--verify-qt-display` and `--verify-qt-display --per-shot` exited 1 on target-corner
      validation on 2026-12-29.

## Wayland / Bazzite / Fedora qualification (gate G2)

- [ ] Record the Qt 6.8 portal's display-only selection, absent restore-token API and unknown native
      frame age.
- [ ] Decide and record a tested portal/PipeWire mode for source identity, source-pixel boundaries,
      freshness, permission release and restoration before enabling production Wayland capture.
- [ ] Verify PipeWire, portal, tray and IPC dependencies on a clean Bazzite account.

## Audio and transcription

- [ ] Validate a selectable real microphone, bounded level updates, max-duration stop, pause/resume,
      device loss and partial WAV retention on each available platform.
- [ ] Validate an already-available local model offline through the retained worker; confirm no
      automatic model download and explicit timeout/cancel/retry behavior.

## CLI, launchers and shortcuts

- [ ] Invoke CLI/launchers from another working directory and from paths with spaces/non-ASCII.
- [ ] Verify repeated transport retries keep the request id while distinct presses stay serialized.
- [ ] Verify capture commands do not steal focus while Show and Report Bug deliberately can.
- [ ] Test denied/unavailable global shortcut bindings and confirm the CLI remains usable.
- [ ] Run the physical MiraBox sequence with a configured project and record device results.

## Startup, packaging and acceptance (gates G3, G4)

- [ ] Stage and test the Windows portable/per-user package and the Linux AppDir/AppImage candidate
      on clean accounts; record G3 before treating a package as supported.
- [ ] With separate authorization (G4), verify opt-in/disable startup, one mechanism per install, no
      microphone activation at sign-in, upgrade/relocation, safe shutdown and uninstall preserving
      data.
- [ ] Disable the legacy recorder before native opt-in startup and regenerate native bindings.
- [ ] Run the original final acceptance playtest, restart offline and repeat device/capture/worker
      failures; remove legacy web/Node code only after semantic parity and these observations pass.
