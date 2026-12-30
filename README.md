# SimpleText

A small, native text and code editor for macOS and Windows. See [PLAN.md](PLAN.md) for where it is headed.

**Status:** milestone 7, not yet released. Find in files and JSON and XML format, minify and validate, from the Tools menu. Reopens your tabs, including unsaved ones, notices when another program changes an open file, and has a Settings window. Find and replace with regular expressions, line tools, multiple cursors, a command palette (Ctrl/Cmd+Shift+P), syntax coloring and folding for common languages, light and dark themes, tabs, recent files, opening by drag and drop or from the command line, and UTF-8, UTF-16 and Windows-1252 text with any line ending. The Mac build is untested.

## Build

You need Git, CMake 3.24 or newer, and a compiler:

- **Mac:** Xcode Command Line Tools (`xcode-select --install`) and CMake (`brew install cmake`)
- **Windows:** Visual Studio Build Tools with the "Desktop development with C++" workload

```
git clone https://github.com/maxjlaughlin/SimpleText.git
cd SimpleText
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The first build downloads and compiles wxWidgets, so it takes several minutes.

The app is at `build/bin/SimpleText.app` on Mac and `build\bin\Release\SimpleText.exe` on Windows.

## Editing notes

- Ctrl/Cmd+click adds a cursor; Alt/Option+drag selects a column.
- Regular expressions match within one line. In the replacement, `\1` to `\9` are the captured groups.
- Line tools work on the selected lines, or the whole file if nothing is selected.

## Your tabs and settings

Quitting does not ask you to save: tabs and unsaved text come back at the next start, and are also copied aside every few seconds in case of a crash. Closing a single tab still asks. Turn this off in Settings (Ctrl/Cmd+,). If a second copy of SimpleText is running, only the first remembers its tabs, and the second asks before closing.

Settings and stored tabs are kept in `%APPDATA%\SimpleText` on Windows and in your user data folder on Mac.

## Tools

- **Find in files** (Ctrl/Cmd+Shift+F) searches saved files. It skips binary files, files over 32 MB and folders starting with a dot, and stops after 5,000 matching lines. Double-click a result to open it.
- **JSON and XML** format, minify and validate the selection, or the whole file. Only whitespace changes. XML elements that hold text are left exactly as they are.

## Open files from a terminal

Add `:line` or `:line:column` to jump to a place.

```
build/bin/SimpleText.app/Contents/MacOS/SimpleText notes.txt main.py:42
build\bin\Release\SimpleText.exe notes.txt main.py:42
```

## Test

```
ctest --test-dir build -C Release --output-on-failure
```

## Packaging and releases

On Windows, this makes `SimpleText-Windows.zip` (portable: unzip and run):

```
cpack --config build/CPackConfig.cmake -C Release -B build
```

Pushing a version tag such as `v1.0.0` builds both downloads and prepares a **draft** release on GitHub. It stays private until you publish it there. Set the version in `CMakeLists.txt` to match first. Both downloads include `THIRD_PARTY_NOTICES.txt`; keep it with the program.

The icon is drawn by `packaging/make_icon.py`.

## Ready-made downloads

Each push builds both versions on GitHub. Open the **Actions** tab, pick a run, and download the file under **Artifacts**.
They are not signed with a paid certificate, so expect a warning the first time:

- **Mac:** try to open it, then allow it under System Settings > Privacy & Security.
- **Windows:** choose **More info**, then **Run anyway**.
