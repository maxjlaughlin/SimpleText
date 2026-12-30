# SimpleText: design plan

A small, fast, native text and code editor for macOS and Windows, in the spirit of Notepad++.
Status: **milestones 1 to 7 built; no release yet.** Features below describe the goal for version 1.

## Goals

1. Lightweight: opens almost instantly, no bundled browser, no background services.
2. Intuitive: anyone who has used Notepad can use it without reading anything.
3. Buildable from a fresh `git clone` with a few commands.

## Language and libraries

| Piece | Choice | Why |
|---|---|---|
| Language | C++17 | Compiles to a small native program |
| Window, menus, dialogs | wxWidgets 3.4 | Native controls on both systems, dark mode on Windows |
| Editing component | wxStyledTextCtrl (Scintilla + Lexilla, included in wxWidgets) | Scintilla is the engine Notepad++ uses |
| JSON and XML | Own formatters; Expat (bundled with wxWidgets) checks XML | Only whitespace changes, and nothing extra to download |
| Build | CMake, which downloads a pinned wxWidgets | No manual library install |
| Automated builds | GitHub Actions | Ready-made Mac and Windows downloads |
| Settings | One plain-text file | Easy to read, copy and back up |

### Alternatives considered

| Option | Why not |
|---|---|
| Tauri (Rust) + CodeMirror | Easier to style, but runs on a web view (more memory) and needs both Rust and Node to build |
| Electron | Far too heavy |
| Qt + QScintilla | Capable, but much larger, with stricter licensing |
| Separate Swift and C# apps | Two codebases to maintain |

Size targets (estimates, to be measured): download under 10 MB, startup under 0.5 s,
idle memory under 50 MB.

## Version 1 features

**Files**
- Tabs: new, close, reorder, reopen closed
- Open by dialog, drag and drop, double-click or command line (`simpletext file.py:42`)
- Recent files
- Session restore, including unsaved tabs, after quit or crash
- Safe saving (write a temporary file, then swap it in)
- Notice when another program changes an open file
- UTF-8 and UTF-16 with or without BOM, Windows-1252; LF, CRLF and CR, detected and preserved

**Editing**
- Unlimited undo and redo
- Multiple cursors and column (block) selection
- Find and replace with regular expressions, in one file or all open tabs
- Go to line
- Duplicate, move, delete, sort and de-duplicate lines
- Change case, trim trailing whitespace, convert tabs and spaces
- Toggle comment, auto-indent, brace matching
- Autocomplete from words already in the file

**Command palette** (Ctrl/Cmd+Shift+P)
- Search every menu action by name and run it, with its shortcut shown

**Find in files**
- Search a chosen folder, with regular expressions and file name filters
- Results list that jumps to the matching line
- Runs in the background, can be cancelled, skips binary files

**JSON and XML tools**
- Format or minify the file or selection
- Validate and jump to the first error
- Formatting keeps JSON key order and number text as written

**Code display**
- Syntax coloring, chosen from the file extension or first line, changeable by hand
- First set: plain text, C, C++, C#, Java, JavaScript, TypeScript, Python, HTML, CSS,
  JSON, XML, YAML, TOML, Markdown, SQL, shell, batch, PowerShell, Rust, Go, PHP, Ruby, Swift
- Code folding, line numbers, word wrap, zoom, show whitespace
- Light and dark themes that can follow the system

**Interface**
- One window: menu bar, tabs, editor, status bar (line, column, language, encoding, line ending)
- Ctrl shortcuts on Windows, Cmd on Mac
- No toolbar clutter, sign-in, telemetry or network access

**Not in version 1:** plugins, debugger, built-in terminal, language servers, cloud sync.

## Project layout

```
CMakeLists.txt
src/       app, main window, editor tab, find/replace, file I/O, settings, languages
themes/    light and dark color definitions
tests/     file I/O, encodings, language detection, settings
packaging/ icons, Mac app bundle, Windows installer
.github/workflows/build.yml
```

## Building it

Needs Git, CMake and a compiler: Xcode Command Line Tools on Mac, or Visual Studio
Build Tools (C++ workload) on Windows.

```
git clone https://github.com/maxjlaughlin/SimpleText.git
cd SimpleText
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The first build also downloads and compiles wxWidgets, so it takes several minutes.
Later builds are much faster. 
## Distribution

- Mac: `SimpleText.app` in a zip or DMG, Apple Silicon and Intel.
- Windows: a portable zip, with an installer later.
- Unsigned downloads trigger security warnings (Gatekeeper, SmartScreen). Removing them
  requires paid certificates (Apple's developer program is about $99 a year).
  Building it yourself avoids the download warning.

## Milestones

Each one ends with something you can run.

1. Window, one editor, open and save, builds on both systems in GitHub Actions
2. Tabs, recent files, command line, encodings and line endings
3. Syntax coloring, language detection, folding, themes
4. Find and replace, line tools, multiple cursors, command palette
5. Session restore, external change detection, settings
6. Find in files, JSON and XML tools
7. Icons, packaging, first release

## Risks

- Each language needs its colors mapped by hand; this is the bulk of milestone 3.
- Mac and Windows differ in menus, shortcuts and dark mode, so both need hands-on testing.
  Automated builds show that it compiles, not that it feels right.
- Very large files (hundreds of MB) need highlighting and folding switched off.

## Feature ideas (not yet accepted)

- Folder sidebar
- Compare two files side by side
- Split view
- Markdown preview
- Bookmarks
- Macro record and replay
- Text tools: Base64 and URL encode/decode, hashes, timestamps
- Follow a growing log file
- Function list for the current file
