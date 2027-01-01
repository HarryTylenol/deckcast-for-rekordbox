# Build for Windows x64

Use 64-bit Python 3.10+, curl and the [LLVM-MinGW UCRT toolchain](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215). Put the extracted toolchain's `bin` directory on PATH. Use the x64 [OBS Studio 33.0.1 distribution](https://github.com/obsproject/obs-studio/releases/tag/33.0.1). From the repository root in PowerShell run

```powershell
python windows/build.py --obs "C:\Program Files\obs-studio\bin\64bit\obs.dll"
```

The script downloads the same OBS and SIMDe headers as the macOS build. It verifies the expected imports against obs.dll, creates an import library, links the plugin and checks its exports. On Windows it runs the synthetic deck, GDI+ and UI Automation tests, then loads the module with the supplied libobs to check registration and source properties. Keep the other OBS DLLs next to obs.dll for this check.

For a macOS cross-build, use the macOS LLVM-MinGW package and pass the path to the extracted Windows obs.dll. Windows runtime checks are skipped. Run the portable tests separately with

```sh
clang++ -std=c++17 -fsanitize=address,undefined windows/Tests.cpp -o build/deck-test
build/deck-test
```

The output is `build/windows/DeckCast-Windows-x64-preview.zip`. See [installation and live checks](INSTALL.md). Automated tests do not confirm that a particular rekordbox version exposes all live values.
