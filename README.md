# ShardHex

> ⚠️ **Disclaimer:** 100% vibe-coded. Built with C++20, Qt5 Widgets, and memory-mapped file I/O (`QFile::map`).

Fast, zero-bloat C++20 binary and hex editor built on **Qt5 Widgets**.

## Features
- **Memory-Mapped Loading**: Opens large binaries, executables, and game archives via `QFile::map`.
- **Direct Hex Editing & Patching**: Edit bytes in place with dirty-byte highlighting, single-step `Ctrl+Z` undo, and `Ctrl+S` saving.
- **Multi-Tab Workspace**: Open multiple binaries side by side with unsaved-changes tracking (`*`).
- **Live Data Inspector**: Real-time decoding of `int8`–`int64`, `uint8`–`uint32`, `float32`, `double64`, and 8-bit binary under the cursor.
- **Search & Navigation**: Jump to hex offsets (`Ctrl+G`), search ASCII strings or hex byte patterns (`Ctrl+F`), and toggle `Windows-1251` Cyrillic decoding.

## Build (Visual Studio 2019)
```powershell
cmake -B build -G "Visual Studio 16 2019" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/Qt5.14.2/5.14.2/msvc2017_64"
cmake --build build --config Release
windeployqt.exe build\Release\ShardHex.exe
```

## License
[MIT](LICENSE)
