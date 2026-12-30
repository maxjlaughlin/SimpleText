# SimpleText

Lightweight native text/code editor for macOS and Windows. Design and milestones: `PLAN.md`.

## Stack
C++17, wxWidgets 3.4.0 (wxStyledTextCtrl = Scintilla), CMake. CI: `.github/workflows/build.yml`.

## Commands
- Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release --parallel`
- Test: `ctest --test-dir build -C Release --output-on-failure`
- Tests only, without wxWidgets: add `-DSIMPLETEXT_BUILD_APP=OFF`
- Linux (development only, not a release target) needs `libgtk-3-dev`.

## Conventions
- `src/file_io.*`, `src/file_argument.*`, `src/language.*`, `src/line_tools.*`, `src/session.*`, `src/find_in_files.*`, `src/json_tools.*` and `src/xml_format.*` stay free of wxWidgets so they can be tested alone.
- Never change a user's bytes on load/save; refuse files that can't round-trip.
- Keep it light: no web views, no network access, no telemetry.
