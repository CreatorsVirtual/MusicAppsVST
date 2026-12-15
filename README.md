# MusicApps VST3

Studio One 5 Professional VST3 instruments that host the existing offline HTML apps **unchanged**:
ChopShop XT, ChordLab XT, STRATA-16, MPC Sample Companion and Crate Lab (JUCE 8 + WebView2, Windows x64), plus ToneVocal (native).
`ToneVocal/` holds the ToneVocal 1.0.0 source (native DSP + editor); CI builds it as a check.

## How it works
- Each plugin embeds its app HTML byte-for-byte (`apps/`) and also ships it in
  `Contents/Resources/app/`, which the plugin prefers, so the installer can refresh it from `D:\MusicApps`.
- `Source/bridge.js` is injected before the app's scripts:
  - **Web MIDI shim**: adds `Host MIDI In (Studio One)` / `Host MIDI Out (Studio One)` ports. Page timestamps map
    to sample positions in `processBlock`; host MIDI reaches the page with exact `timeStamp`s.
  - **Host clock**: Studio One transport becomes SPP + Start/Continue/Stop + 24 ppq clock on the host input.
  - **Per-instance localStorage**, saved in the plugin state (in the song). New instances start from the
    last-used settings on the PC.
- The page lives in a persistent off-screen window owned by the processor and is docked into the editor
  while it is open, so the app keeps running when the plugin window is closed.

## Build
- **GitHub Actions**: push this folder to a repository and the workflow `.github/workflows/build-vst3.yml`
  builds all four plugins. Download the `MusicApps-VST3-Win64` artifact.
- **Local**: `build.bat` (Visual Studio 2022 C++, CMake 3.22+, Git). It fetches JUCE 8.0.9 and the WebView2 SDK.
- **Tests (Linux/macOS)**: `cmake -B build -DMA_BUILD_TESTS=ON && cmake --build build --target MaProcessorTest`.

## Layout
| Path | What |
|---|---|
| `apps/` | App HTML copied from D:\MusicApps (do not edit here; update the standalone app and re-run the installer) |
| `Source/` | Processor, editor, host window, Win32 docking, bridge.js |
| `installer/` | `Install VST3 Plugins.bat`, `install.ps1`, uninstall, README.txt |
| `tests/ProcessorTest.cpp` | Clock, MIDI timing and state round-trip tests |
