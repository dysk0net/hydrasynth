# hydrasynth (byte)

A private, personal-use build that runs ASM's Hydrasynth Desktop firmware on an
emulated main board, as a Windows VST3.

Based on [Sydrahynth](https://github.com/systemfreund/sydrahynth) by systemfreund
(commit 12cd2bc), which does the emulation. Changes here: Windows port, renamed,
new front-panel design and bottom bar.

Licensed AGPL-3.0-only like the original (see `LICENSE`). Not affiliated with or
endorsed by Ashun Sound Machines; "Hydrasynth" is their trademark. The firmware,
patch banks and manual are ASM's and are **not** in this repository.

## Build

GitHub Actions builds it on every push to `main` (workflow "Windows VST3"); the
result is the `hydrasynth-windows` artifact of the run. See `docs/INSTALL.txt`.

Locally on Windows (Visual Studio 2022 with the "C++ Clang tools" component,
Git Bash, Boost headers):

    sh scripts/fetch-deps.sh
    cmake -S . -B build -A x64 -T ClangCL -DBoost_INCLUDE_DIR=C:/path/to/boost
    cmake --build build --config Release --target hydrasynth_VST3

On Linux: `scripts/fetch-deps.sh && cmake -S . -B build -G Ninja && cmake --build build`.

## Layout

- `src/` the emulator (CPU, DSPs, panel)
- `plugin/` the JUCE plugin and the front panel (`PanelView.cpp`, `Style.h`)
- `docs/hardware.md` notes on the emulated hardware (from upstream)
