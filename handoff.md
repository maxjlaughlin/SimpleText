# Handoff

## Current State
Milestones 1 to 7 (of 7) are on branch `claude/bold-maxwell-wqza2x`: tabs, recent files, command line `file:line:col`, drag and drop, UTF-8/UTF-16/Windows-1252, line ending and encoding conversion, syntax coloring, language detection, folding, light/dark themes (View menu), find and replace, line and editing tools, multiple cursors, command palette, session restore, outside-change detection, settings window, word wrap, whitespace and zoom, find in files, JSON and XML tools, icon, license notices, packaging.

## Recently Completed
- 2026-12-30: milestone 1; user confirmed it on Windows (sharp after DPI fix).
- 2026-12-30: milestone 2 built; checked on Linux (tests plus GUI run).

## Next Up / In Progress
- Windows drag and drop: the no-entry report came from a stale milestone 1 exe, because milestone 2 failed to compile on Windows (`windows.h` min/max macros, fixed with `NOMINMAX`). Rebuilt, and the user confirmed that dragging a file onto the new build opens it. Drops are accepted on the text area only, not the tab strip or status bar. Mac untested.
- Milestone 3 checked on Windows: C and HTML coloring, fold markers, both themes, choosing a language. Not checked: clicking a fold marker, the other languages, switching the Windows theme while running, Mac, Linux.
- Milestone 4 checked on Windows: sort, remove duplicates, regex replace, invalid pattern, replace across tabs, toggle comment, go to line, add next occurrence, uppercase, command palette. Not checked: keyboard shortcuts, Ctrl+click and Alt+drag, Find Next/Previous, single Replace, auto-indent, brace matching, word completion, move/duplicate/delete line, tabs/spaces, Mac, Linux.
- Milestone 5 checked on Windows: quit and relaunch with an unsaved tab, restore after the process was killed, outside-change prompt and Reload, Settings window opens, zoom, show whitespace. Not checked: changing a setting through the window, Keep My Version, deleted-file notice, save-over warning, two copies at once, Windows logoff, word wrap, Mac, Linux.
- Milestone 6 checked on Windows: JSON format and error message, XML format and validate, find in files over a small folder. Not checked: opening a result, Cancel, Browse, filters and options in the panel, minify, XML errors, searching a large folder, Mac, Linux.
- Milestone 7 checked on Windows: icon on the exe and title bar, version 0.7.0, `cpack` zip is 3.3 MB; startup about 0.4 s and 9 MB private memory with an empty tab. Not checked: the CI workflow changes, draft release job, Mac icon and bundle.
- Before a first release: verify CI and the Mac build, pick a license for the project (there is none), merge to `main`, set the version, then tag. The user decides when to publish.
- Mac/Windows CI never verified: first run sat queued with no runner (cause unknown). The repo API needs a sign-in and `gh` is not installed on the Windows PC.
- Offered, not yet accepted: Consolas as the Windows editor font.
- Gap: on Windows, each double-clicked file starts a new window (no single instance yet).
- Later, per the plan: a Windows installer, and code signing if wanted (paid).

## Key Decisions & Gotchas
- `wx.rc` embeds no manifest unless `wxUSE_RC_MANIFEST` is 1; we add the `.manifest` file as a CMake source instead.
- wxWidgets comes from the 3.4.0 release tarball, pinned by SHA256 (it includes Scintilla/Lexilla).
- Binary and >512 MB files are refused. Non-UTF-8 text without NULs opens as Windows-1252 (chosen over plan's Latin-1), which round-trips every byte.
- Scintilla keeps fold properties on the lexer, so set them after choosing the lexer. Files over 10 MB are left uncolored.
- Edit menu shortcuts reach the whole window, so they check for a focused find field before touching the editor.
- Word completion is on demand (Ctrl+Space) so Enter never accepts a suggestion by surprise.
- Stored tabs live in the `session` folder beside `settings.ini`. Backups get new names on every write so an interrupted save keeps the previous session. Only the first running copy reads or writes it.
- Tab-key shortcuts use `wxEVT_CHAR_HOOK`: menu accelerators with Tab fail on GTK.
- Linux stripped binary was about 12.7 MB; measure the real download sizes from CI artifacts.
- JSON and XML formatting use our own code (`json_tools`, `xml_format`) instead of RapidJSON and pugixml: only whitespace changes, and there is nothing new to download. Expat from the wxWidgets tarball checks XML.
- Alternatives that exist: Notepad Next, Nextpad++.

## Relevant Files
- `PLAN.md`, `README.md`, `CLAUDE.md`
- `src/file_io.*`, `src/file_argument.*`, `src/language.*`, `src/line_tools.*`, `src/session.*`, `src/find_in_files.*`, `src/json_tools.*`, `src/xml_format.*` (no wx), `src/xml_check.*`, `src/search_panel.*`, `src/settings.*`, `src/find_bar.*`, `src/command_palette.*`, `src/highlight.*` (colors and lexers), `src/editor_tab.*`, `src/main_window.*`, `src/app.cpp`, `packaging/Info.plist.in`
- `tests/file_io_test.cpp`, `tests/language_test.cpp`, `tests/line_tools_test.cpp`, `tests/session_test.cpp`, `tests/tools_test.cpp`, `packaging/` (icons, version resource, license notices), `.github/workflows/build.yml`
