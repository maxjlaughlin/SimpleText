# Handoff

## Current State
Milestone 1 (of 7) is written on branch `claude/bold-maxwell-wqza2x`: one window, one editor, open/save UTF-8, save prompt, line numbers, status bar, CI for Mac and Windows.

## Recently Completed
- 2026-12-30: plan written; user added command palette, find in files, JSON/XML tools to v1.
- 2026-12-30: user said to build milestone 1. Built and run on Linux (tests pass; open, edit, save, close prompt checked).

## Next Up / In Progress
- User built on Windows (copy/paste work) but text was blurry. DPI manifest fix pushed; awaiting their rebuild. Mac still untested.
- Mac and Windows CI NOT yet verified: run 52809565802 sat queued 20+ min with no runner (cause unknown). Check it; user to try it on a Mac.
- Milestone 2 (tabs, recent files, command line `file:line`, encodings) when the user asks.

## Key Decisions & Gotchas
- `wx.rc` embeds no manifest unless `wxUSE_RC_MANIFEST` is 1; we add the `.manifest` file as a CMake source instead.
- wxWidgets comes from the 3.4.0 release tarball, pinned by SHA256 (it includes Scintilla/Lexilla).
- Until milestone 2, non-UTF-8, UTF-16, binary and >512 MB files are refused rather than altered.
- Finder "Open With" / double-click on Mac is not wired up yet (milestone 2).
- Linux stripped binary was about 12.7 MB; measure the real download sizes from CI artifacts.
- JSON formatting must keep key order and number text: RapidJSON parse-numbers-as-strings mode. Expat checks XML because pugixml is lenient.
- Alternatives that exist: Notepad Next, Nextpad++.

## Relevant Files
- `PLAN.md`, `README.md`, `CLAUDE.md`
- `src/file_io.*` (no wx), `src/main_window.*`, `src/app.cpp`
- `tests/file_io_test.cpp`, `.github/workflows/build.yml`
