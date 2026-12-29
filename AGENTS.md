# Developer Instructions

## Migration Scope

- The Qt migration currently stops at Phase 1. Read `docs/migration-status.md` and
  `docs/capture-matrix.md` before extending capture work.
- Build beside the existing Node/web application in `native/`. Keep legacy commands runnable.
- Never open or recover real sessions from a probe or test. Use temporary output directories.
- Preserve pre-existing changes and recordings. Do not install system components, change login
  settings, publish or commit without authorization.
- The intended application is a tray-resident process in the logged-in graphical session, not a
  machine-wide daemon. Phase 1 does not implement startup or the tray shell.

## C++ Style

- Use C++20, Qt 6.8.x, `.hpp` headers, Allman braces and tabs for indentation.
- Every control-flow statement requires braces, including one-line bodies.
- Align pointers and references with the type (`QScreen* screen`). For long calls, put arguments on
  separate lines and the closing `);` on its own line, including lambda-based `connect()` calls.
- Format native code with clang-format 19 or newer using the root `.clang-format` (InsertBraces).
- Sort system includes before local includes, with a blank line between groups. Use `m_` for
  members, `s_` for statics and `c_` for constexpr identifiers; `.clang-tidy` checks naming.
- Keep Widgets out of capture-independent logic. Never block the UI with media writes or model work.

## Verification

```sh
npm test
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Use the matching compiler environment and provide Qt through `CMAKE_PREFIX_PATH`. The explicit
`DECK_ALLOW_NEWER_QT` development override does not qualify Qt 6.8 support. CTest is offscreen and
uses synthetic data; desktop verification is separate. Record observed commands and failures in the
migration status file. Never claim Windows or Wayland support from headless tests.

Capture must reject invalid bounds, unknown geometry and lost sources without widening the area.
Crop in source pixels before writing any file. Keep the stream bounded, show sharing state, and
release authorization explicitly. No continuous video files, microphone activation or session
rewrites belong in the Phase 1 probe.
