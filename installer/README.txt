MUSIC APPS AS VST3 PLUGINS - Studio One 5 Professional (Windows x64)
=====================================================================
Folder: D:\MusicApps\VST3   (portable: copy the whole D:\MusicApps folder to the second PC)

PLUGIN                 TYPE IN STUDIO ONE            WHAT IT IS
ChopShop XT            Instrument (Creators Virtual)  The ChopShop XT HTML app inside the plugin window
ChordLab XT            Instrument                     ChordLab XT; its MIDI goes straight to Studio One tracks
STRATA-16              Instrument                     STRATA-16; follows Studio One tempo/start/stop, notes out ch 10
MPC Sample Companion   Instrument                     The MPC Sample PC Companion
Crate Lab              Instrument                     Crate Lab (built-in stem split, rack, export)
ToneVocal              Effect                         Unchanged ToneVocal 1.0.0 build

The five app plugins run the SAME HTML as the standalone apps in D:\MusicApps (not edited). The
standalone launchers (.bat files) keep working exactly as before.

INSTALL (this PC or the second PC)
1. Close Studio One.
2. Run "Install VST3 Plugins.bat" (asks for admin). It:
   - copies every *.vst3 folder here to C:\Program Files\Common Files\VST3
   - refreshes each plugin's app from ..\ChopShop-XT, ..\ChordLab-XT, ..\STRATA16, ..\MPC-Sample-Companion, ..\Crate Lab,
     so the plugin always runs the same version as the standalone app (re-run after updating an app)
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
  Reload         restart the app with this instance's saved data
  Data folder    %LOCALAPPDATA%\MusicAppsVST\<app>

WHAT IS SAVED
- Each plugin instance stores the app's settings/session inside the Studio One song (so it travels with
  the .song file to the second PC). New instances start from the last-used settings on that PC.
- Samples that the apps keep in browser storage (STRATA kits, MPC audio) are per PC: use each app's
  save/export (e.g. STRATA: SAVE PROJECT FILE) to move them, same as the standalone apps.
- The app keeps running when the plugin window is closed (sequencer, MIDI, autosave).

KNOWN LIMITS
- App audio (previews, STRATA's own engine) plays through Windows audio, not through Studio One.
  With an exclusive ASIO driver (ASIO4ALL) that device may be busy, so previews may be silent; use the
  MIDI routing above for the real sound, or pick a different Windows output device.
- Crate Lab: "HQ separation (Demucs)" exists only in the Crate Lab desktop app (CrateLab-Setup-1.3.1.exe);
  the plugin uses Crate Lab's built-in fast separation.
- Drag-out of WAVs from ChopShop: use the export ZIP if drag & drop into Studio One does not work.

BUILDING THE PLUGINS (only if Source\ changed)
  Source\MusicAppsVST is a CMake/JUCE 8 project. Run its "Prepare GitHub build.bat" once, then push the
  folder to a GitHub repository (or unzip ..\Archives\MusicAppsVST-Source.zip, which already has it): the
  workflow builds all five on Windows (and ToneVocal from its source as a check:
  ToneVocal-built-from-source\; the installed ToneVocal stays the original 1.0.0 build) and uploads "MusicApps-VST3-Win64".
  Download it from the run's Summary page, unzip into this folder, run Install VST3 Plugins.bat.
  Local alternative: Source\MusicAppsVST\build.bat (Visual Studio 2022 + CMake + Git).
