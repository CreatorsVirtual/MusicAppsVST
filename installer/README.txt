MUSIC APPS AS VST3 PLUGINS - Studio One 5 Professional (Windows x64)          version 1.1 (2026-12-15)
=====================================================================
Folder: D:\MusicApps\VST3   (portable: copy the whole D:\MusicApps folder to the second PC)

PLUGIN                 TYPE IN STUDIO ONE            WHAT IT IS
ChopShop XT            Instrument (Creators Virtual)  ChopShop XT; slices drag straight onto Studio One tracks
ChordLab XT            Instrument                     ChordLab XT; MIDI straight to Studio One tracks; dark mode, piano mode
STRATA-16              Instrument                     STRATA-16; follows Studio One tempo/start/stop; kit auto-assign
MPC Sample Companion   Instrument                     The MPC Sample PC Companion
Crate Lab              Instrument                     Crate Lab; mixes/stems/chops drag onto Studio One tracks
ToneVocal              Effect                         ToneVocal 1.1 (= 1.0.0 + skins). 1.0.0 stays in D:\ToneVocal

The five app plugins run the same HTML as the standalone apps in D:\MusicApps. The standalone launchers
(.bat files) keep working as before; the previous app versions are in ..\Archives\Before 1.1 (2026-12-15).

WHAT'S NEW IN 1.1
- Crash fix: Studio One could crash (stack overflow) when several of these plugins were open in one song
  and you switched between them. Pages are now created once per plugin and never re-created; JUCE's
  WebView2 code is patched so a failed start retries instead of recursing; the plugin window is moved
  to safety if Studio One closes its parent window first.
- RENDERS bar (bottom of every plugin): everything an app exports (ChopShop kits, Crate Lab mix / stems /
  chops, STRATA stems, ChordLab .mid) is saved as real files and listed there. Drag any item onto a
  Studio One track, an Impact XT / Sample One XT pad, or the arranger. A folder item (stems, kit folder)
  drags all its files at once. Files live in %LOCALAPPDATA%\MusicAppsVST\<app>\Renders (Folder button).
- ChopShop XT: each pad has a small drag handle (bottom-right corner). Press and drag it to drop that slice
  as a WAV on a track; it also lands in the Renders bar. Dragging the pad itself still reorders pads.
- Crate Lab: "Export mix / stems / chops" go to the Renders bar (stems and chops as one folder item).
- STRATA-16: GENERATE > Starter templates > "auto-assign roles to my kit" (on by default). Each template
  role (kick, snare, clap, hats, rim, perc, FX, slice) goes to the loaded sound that matches it - by file
  name first, then the slot's engine, then a quick listen - so any kit works without moving sounds.
  Each role has a slot menu to override; RESET SLOT CHOICES clears them; untick to use the old fixed slots.
- ChordLab XT: Dark mode (header button: Dark / Light / Auto). Keyboard modes above the keyboard:
    Pads        MIDI notes trigger the 16 pads (as before)
    Piano       notes play as notes; computer keys A W S E D F T G Y H U J K O L P ; = piano, Z / X octave
    Chord keys  every key (MIDI, mouse or computer keys) plays the in-scale chord built on that note,
                with the pad voicing settings (bass on the bass channel)
- Skins: Skin menu in every plugin's top bar (and in ToneVocal's header): Original, Studio Grey,
  Midnight Blue, Amber Console, Neon Night, Forest, Paper (light), High Contrast. One choice applies to
  all MusicApps plugins and ToneVocal (open plugins follow within a second).

INSTALL (this PC or the second PC)
1. Close Studio One.
2. Run "Install VST3 Plugins.bat" (asks for admin). It:
   - copies every *.vst3 folder here to C:\Program Files\Common Files\VST3
   - refreshes each plugin's app from ..\ChopShop-XT, ..\ChordLab-XT, ..\STRATA16, ..\MPC-Sample-Companion,
     ..\Crate Lab, so the plugin runs the same version as the standalone app (re-run after updating an app)
   - checks the Microsoft WebView2 runtime (built into Windows 11 / current Windows 10)
3. Studio One: Options > Locations > VST Plug-Ins > make sure C:\Program Files\Common Files\VST3 is listed,
   tick Scan at startup, Apply, restart. If a plugin is missing: same page > Reset Blocklist, restart.

FIRST USE IN A SONG
- Drag the plugin from Instruments > Creators Virtual onto the song (creates an instrument track).
- Inside the app, pick the MIDI ports "Host MIDI In (Studio One)" / "Host MIDI Out (Studio One)"
  (STRATA-16: MASTER FX > MIDI bridge > ENABLE MIDI; ChordLab: MIDI I/O > Enable Web MIDI).
  The choice is remembered for new instances.
- No loopMIDI needed inside Studio One. (Keep loopMIDI only for the standalone apps.)

ROUTING THE APP'S MIDI TO A SOUND (ChordLab -> Omnisphere, STRATA-16 -> Impact XT)
1. Add the sound (e.g. Impact XT) on its own instrument track.
2. On that track's input, choose the plugin: e.g. "STRATA-16" (or "ChordLab XT > Ch 1" / "Ch 2" for the
   chord/bass split). Turn Monitor on. Record-arm to record the MIDI.
3. STRATA-16: in its MIDI bridge tick "send notes (ch 10)" and "follow clock in". Studio One's Play/Stop
   now starts/stops STRATA at the song tempo. If hits sound late, set Offset (top bar) to about -60 ms.
4. ChordLab bass split: ChordLab button "Omnisphere split: chords ch1 / bass ch2", then two Omnisphere tracks
   with inputs ChordLab XT Ch 1 and Ch 2 (same idea as the loopMIDI setup, without loopMIDI).

PLUGIN TOP BAR
  Host clock     send Studio One's tempo / start / stop / MIDI clock to the app (on for STRATA + ChordLab)
  Hardware MIDI  also list real MIDI ports inside the app (MPC Companion: on). A port Studio One already
                 uses can't be opened twice; disable it in Studio One > External Devices first.
  Offset         shift the app's MIDI earlier/later (ms)
  Skin           colour skin for all MusicApps plugins and ToneVocal
  Reload         reload the app with this instance's saved data
  Data folder    %LOCALAPPDATA%\MusicAppsVST\<app>

WHAT IS SAVED
- Each plugin instance stores the app's settings/session and its Renders list inside the Studio One song
  (so it travels with the .song file). New instances start from the last-used settings on that PC.
- Samples that the apps keep in browser storage (STRATA kits, MPC audio) are per PC: use each app's
  save/export (e.g. STRATA: SAVE PROJECT FILE) to move them, same as the standalone apps.
- Rendered files are on the PC that made them. Before moving a song to the second PC, let Studio One copy
  external files into the song folder (its "copy external files" option when saving), so the audio travels.
- The app keeps running when the plugin window is closed (sequencer, MIDI, autosave).

KNOWN LIMITS
- App audio (previews, STRATA's own engine) plays through Windows audio, not through Studio One.
  With an exclusive ASIO driver (ASIO4ALL) that device may be busy, so previews may be silent; use the
  MIDI routing above for the real sound, or pick a different Windows output device.
- Crate Lab: "HQ separation (Demucs)" exists only in the Crate Lab desktop app (CrateLab-Setup-1.3.1.exe);
  the plugin uses Crate Lab's built-in fast separation.
- ChopShop pad handle: if a direct drag does not start, the slice is still in the Renders bar - drag it
  from there.
- Skins recolour each app's main colours; a few fixed colours (waveforms, piano keys, MPC device look)
  stay as designed.

IF STUDIO ONE STILL CRASHES
  Send the newest file from %LOCALAPPDATA%\CrashDumps ("Studio One.exe.*.dmp"). The plugins can be removed
  with "Uninstall VST3 Plugins.bat" without affecting your songs.

BUILDING THE PLUGINS (only if Source\ changed)
  Source\MusicAppsVST is a CMake/JUCE 8 project (repository: github.com/CreatorsVirtual/musicappsvst).
  Pushing to that repository builds all six on Windows and uploads "MusicApps-VST3-Win64".
  Download it from the run's Summary page, unzip into this folder, run Install VST3 Plugins.bat.
  Local alternative: Source\MusicAppsVST\build.bat (Visual Studio 2022 + CMake + Git).
