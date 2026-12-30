# Handoff

## Current State
Milestones 1 and 2 (of 7) are on branch `claude/bold-maxwell-wqza2x`: tabs, recent files, command line `file:line:col`, drag and drop, UTF-8/UTF-16/Windows-1252, line ending and encoding conversion.

## Recently Completed
- 2026-12-30: milestone 1; user confirmed it on Windows (sharp after DPI fix).
- 2026-12-30: milestone 2 built; checked on Linux (tests plus GUI run).

## Next Up / In Progress
- Windows drag and drop: the no-entry report came from a stale milestone 1 exe, because milestone 2 failed to compile on Windows (`windows.h` min/max macros, fixed with `NOMINMAX`). Rebuilt, and the user confirmed that dragging a file onto the new build opens it. Drops are accepted on the text area only, not the tab strip or status bar. Mac untested.
- Mac/Windows CI never verified: first run sat queued with no runner (cause unknown).
- Offered, not yet accepted: Consolas as the Windows editor font.
- Gap: on Windows, each double-clicked file starts a new window (no single instance yet).
- Milestone 3 (syntax coloring, language detection, folding, themes) when the user asks.

## Key Decisions & Gotchas
- `wx.rc` embeds no manifest unless `wxUSE_RC_MANIFEST` is 1; we add the `.manifest` file as a CMake source instead.
- wxWidgets comes from the 3.4.0 release tarball, pinned by SHA256 (it includes Scintilla/Lexilla).
- Binary and >512 MB files are refused. Non-UTF-8 text without NULs opens as Windows-1252 (chosen over plan's Latin-1), which round-trips every byte.
- Tab-key shortcuts use `wxEVT_CHAR_HOOK`: menu accelerators with Tab fail on GTK.
- Linux stripped binary was about 12.7 MB; measure the real download sizes from CI artifacts.
- JSON formatting must keep key order and number text: RapidJSON parse-numbers-as-strings mode. Expat checks XML because pugixml is lenient.
- Alternatives that exist: Notepad Next, Nextpad++.

## Relevant Files
- `PLAN.md`, `README.md`, `CLAUDE.md`
- `src/file_io.*`, `src/file_argument.*` (no wx), `src/editor_tab.*`, `src/main_window.*`, `src/app.cpp`, `packaging/Info.plist.in`
- `tests/file_io_test.cpp`, `.github/workflows/build.yml`
