# AstaHex

**Astafofo Labs · 0.1.0 · C++17 and Qt 6**

Inspect a file byte by byte, find an exact sequence, and compare two revisions at matching offsets. AstaHex opens local files read-only. The viewer does not execute their contents, upload them or write changes.

![AstaHex comparing two sample files in the dark theme](docs/preview.png)

## Try a comparison

1. Open `samples/sample.bin` with **Open file**. A is the original.
2. Choose **Compare** and select `samples/revision.bin` as B.
3. Click **Next difference**. The inspector at offset `0x25` shows A = `05`, B = `41` (the letter A). The next two differences are at `0x26` and `0x5F`.
4. Choose Hex, enter `46 69 6C 65` and click **Find next**. The original contains “File” at `0x40`. Choose UTF-8 to search for text instead.

## Controls

| Action | Control |
| --- | --- |
| Open a local file | Ctrl+O, or pass its path as the first argument |
| Inspect one byte | Select a hex cell to see hexadecimal, decimal, binary and ASCII values |
| Find bytes in A | Ctrl+F, choose Hex or UTF-8, then Enter or F3 |
| Jump to an offset | Ctrl+G, type a hexadecimal offset, then Enter |
| Move 256 bytes | Previous or Next |
| Compare | Compare, Next difference, Close B |
| Appearance | Light mode or Dark mode |

## Behavior and limits

Files are paged in 16 rows of 16 bytes. Searches run in a worker thread with 1 MiB reads and overlap for boundary-spanning patterns. The first search starts at the selected byte. Repeating it starts one byte later and wraps once. Searches are exact and case sensitive. Cancel stops the scan between reads.

Comparison uses absolute offsets, without realigning inserted or deleted data. The ASCII column shows A. A dash in the hex grid marks a byte present only in B. Shading and the difference count apply to the current page. Use regular, stable files and reopen after external changes. No editing or patching is provided.

## Windows x64 build

The included GitHub Actions workflow runs on a push to main or manually from Actions → Windows desktop build → Run workflow. Open the completed run and download AstaHex-Windows-x64 under Artifacts. Extract the entire folder and launch AstaHex.exe on Windows. Keep the Qt DLLs and plugin folders beside the program. The Microsoft Visual C++ 2015–2022 x64 runtime must be installed. This is an unsigned test build, not an installer or Android application.

## Build from source

Install a C++17 compiler, CMake 3.21 or newer and a matching Qt 6.4+ desktop kit with Widgets. Use a shell configured for your Qt kit, or set CMAKE_PREFIX_PATH to the kit directory.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

On Debian with Qt 6.4 or later, the build packages are build-essential, cmake, qt6-base-dev and qt6-qpa-plugins. Run ./build/AstaHex after compilation. Visual Studio builds normally place the executable under build/Release.

The tests cover hex parsing, UTF-8, zero bytes, wraparound, empty files, large offsets, different lengths, chunk boundaries and UI navigation. For a bug report, provide the platform, Qt version, steps and expected result. Use synthetic examples and omit private files.

[Portfolio](https://astafofo-site.vercel.app/) · [Astafofo Labs](https://github.com/Astafofo-Labs) · [Third-party notices](THIRD-PARTY.md)
