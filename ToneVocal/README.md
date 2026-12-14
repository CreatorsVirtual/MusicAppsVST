# ToneVocal by Creators Virtual

Real-time monophonic pitch correction and vocal enhancement, VST3 (64-bit), built with JUCE 8 and tested against the behaviour Studio One 5 Professional expects (fixed latency reporting, host bypass parameter, sample-accurate smoothing).

## Install on any PC (no build tools needed)

1. Close Studio One.
2. Run `ToneVocal-1.0.0-Win64-Setup.exe` (needs admin). SmartScreen may warn because the installer is unsigned: **More info > Run anyway**.
3. It installs `ToneVocal.vst3` to `C:\Program Files\Common Files\VST3\` and adds an uninstaller to **Settings > Apps**.
4. Open Studio One and follow "Load in Studio One 5 Professional" below.

No installer? Unzip `ToneVocal-1.0.0-Win64-VST3.zip` and copy the `ToneVocal.vst3` folder into `C:\Program Files\Common Files\VST3\`.

The prebuilt binary is 64-bit, statically linked (no Visual C++ redistributable needed), and uses only DLLs that ship with Windows 10/11.

## Requirements to build from source (Windows)

- Visual Studio 2019 or 2022 with the **Desktop development with C++** workload
- CMake 3.22 or newer
- Git (CMake uses it to download JUCE 8.0.4 on first configure)

`build.bat` checks for all three before it builds. To check by hand from a Developer Command Prompt: `cmake --version`, `git --version`, `cl`.

## Build

```bat
cd ToneVocal
build.bat
```

Or manually:

```bat
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

To use an existing JUCE checkout instead of downloading: `cmake -S . -B build -A x64 -DTONEVOCAL_JUCE_PATH=C:/SDKs/JUCE`

**Output:** `build\ToneVocal_artefacts\Release\VST3\ToneVocal.vst3`

After the build, CMake tries to copy the bundle to `C:\Program Files\Common Files\VST3\`. This needs an Administrator prompt. If it isn't run as admin, the build still succeeds with a warning and you copy the `ToneVocal.vst3` folder there yourself. Turn the copy off with `-DTONEVOCAL_COPY_TO_SYSTEM=OFF`.

## Rebuild the installer

Install NSIS (https://nsis.sourceforge.io), build the plugin, then run `makensis installer\ToneVocal.nsi`.

## Cross-build from Linux (how the shipped binary was made)

JUCE 8 dropped MinGW, so the cross build uses JUCE 7.0.12 (the source compiles against both):

```sh
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake -DCMAKE_BUILD_TYPE=Release \
      -DTONEVOCAL_JUCE_PATH=/path/to/JUCE-7.0.12 -DTONEVOCAL_COPY_TO_SYSTEM=OFF -DTONEVOCAL_VST3_MANIFEST=OFF
cmake --build build-win --target ToneVocal_VST3
makensis installer/ToneVocal.nsi
```

## Offline test

`-DTONEVOCAL_BUILD_TESTS=ON` builds `ToneVocalTest`: a 452 Hz tone through the plugin at 44.1/48/96 kHz, mono/stereo, block sizes 1–2048; checks output is finite, under 0 dBFS, corrected to 440 Hz, and that state save/restore round-trips.

## Load in Studio One 5 Professional

1. **Studio One > Options > Locations > VST Plug-Ins.** Make sure `C:\Program Files\Common Files\VST3` is listed (or add the folder you copied to).
2. Tick **Scan at startup**, click **Apply**, and restart Studio One.
3. If ToneVocal doesn't appear, click **Reset Blocklist** in the same tab and restart again.
4. In the Browser, open **Effects** and drag ToneVocal (vendor: Creators Virtual) onto a mono or stereo vocal track.

The plugin reports about 43 ms of latency (2048 samples at 48 kHz). Studio One's delay compensation lines it up automatically. While you are tracking live through it, turn on Studio One's **Low Latency Monitoring** or monitor the dry signal.

## Signal flow

```
in -> input gain -> mono sum -> YIN detector (40 ms window, hop = window/8)
                          \-> PSOLA shifter (ratio from scale/retune/humanize/vibrato/transpose)
   -> dry/wet mix -> Enhance (low cut, presence, air, compressor) -> output gain -> peak limiter
   -> latency-matched bypass crossfade -> out
```

## Source map

- `Source/DSP/PitchDetector`: YIN pitch detection. The difference function is computed with FFT autocorrelation, so each hop costs three FFTs. Track Low / Track High set the search range.
- `Source/DSP/ScaleQuantizer`: picks the nearest note in the chosen key and scale (7 scales plus Custom), with hysteresis so the target doesn't flip back and forth, and per-note bypass.
- `Source/DSP/PitchShifter`: TD-PSOLA pitch shifting. Analysis marks are snapped to waveform peaks, grains are Hann-windowed and overlap-added with weight normalisation. Formants are scaled by resampling inside each grain. Formant Correction ON keeps the formants of the voice; OFF lets them follow the pitch.
- `Source/DSP/VocalEnhancer`: the Clarity and Punch controls (low cut, presence and air EQ, compressor), followed by a zero-latency limiter at -0.5 dBFS.
- `Source/PluginProcessor`: parameters, control logic (retune glide, humanize, vibrato), and meters written to atomics for the UI.
- `Source/PluginEditor`: custom LookAndFeel, piano strip, cents gauge and knobs. The window is resizable from 80 % to 160 % at a fixed aspect ratio.

## Real-time safety

- All buffers are allocated in `prepareToPlay`.
- `processBlock` has no allocation, no locks and no I/O.
- Parameters are read through cached `std::atomic<float>*` pointers.
- Gains, mix and bypass use `juce::SmoothedValue`.
- The meters go to the editor through relaxed atomics.

## Controls

- **Key / Scale:** root note and scale. Clicking a key on the piano switches to Custom, starting from the scale that was showing. Right-click or shift-click a key to bypass that note (it passes through uncorrected).
- **Retune Speed:** 0 ms is hard-tune. 400 ms is transparent.
- **Humanize:** keeps the singer's own vibrato and drift on sustained notes.
- **Formant:** ±100 % moves formants by up to ±6 semitones.
- **Mix:** dry/wet blend.
- **Transpose:** ±12 semitones.
- **Track Low / High:** the pitch detection range.
- **Vibrato Rate / Depth:** adds synthetic vibrato, which fades in on held notes.
- **Clarity:** brightness and definition.
- **Punch:** compression with automatic make-up gain, for a louder, denser vocal.
- **Input / Output:** gain trims. A safety limiter sits after the output gain.
