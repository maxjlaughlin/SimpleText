# SimpleText

A small, native text and code editor for macOS and Windows. See [PLAN.md](PLAN.md) for where it is headed.

**Status:** milestone 1. One window, open and save UTF-8 text, undo and redo. No tabs or syntax coloring yet.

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

## Test

```
ctest --test-dir build -C Release --output-on-failure
```

## Ready-made downloads

Each push builds both versions on GitHub. Open the **Actions** tab, pick a run, and download the file under **Artifacts**.
They are not signed with a paid certificate, so expect a warning the first time:

- **Mac:** try to open it, then allow it under System Settings > Privacy & Security.
- **Windows:** choose **More info**, then **Run anyway**.
