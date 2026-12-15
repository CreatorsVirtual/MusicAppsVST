// Headless test of the processor's timing logic (no browser): host clock generation,
// page->host MIDI placement by timestamp, offset, and state save/restore.
#include "PluginProcessor.h"
#include "Renders.h"
#include "Skins.h"
#include <cstdio>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

struct FakePlayHead : juce::AudioPlayHead
{
    bool playing = false; double ppq = 0.0, bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setIsPlaying (playing); p.setBpm (bpm); p.setPpqPosition (ppq); return p;
    }
};

static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<WebAppProcessor> p (dynamic_cast<WebAppProcessor*> (createPluginFilter()));
    const double sr = 48000.0; const int bs = 480;   // 10 ms blocks
    p->setRateAndBufferSizeDetails (sr, bs);
    p->prepareToPlay (sr, bs);
    FakePlayHead ph; p->setPlayHead (&ph);
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;

    auto runBlock = [&]
    {
        midi.clear();
        p->processBlock (buf, midi);
        if (ph.playing) ph.ppq += bs * (ph.bpm / 60.0 / sr);
    };

    // ---- host clock: 120 BPM, 1 second of playback -> 2 beats -> 48 ticks, Start first
    p->hostClock = true;
    runBlock(); p->takeQueuedForApp();
    ph.playing = true; ph.ppq = 0.0;
    std::vector<ma::TimedMidi> q;
    // Blocks paced in real time (10 ms each), like an audio driver
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 100; ++i) { while (juce::Time::getMillisecondCounterHiRes() < t0 + i * 10.0) juce::Thread::sleep (1);
                                    runBlock(); auto v = p->takeQueuedForApp(); q.insert (q.end(), v.begin(), v.end()); }
    int ticks = 0, starts = 0, spp = 0; double first = -1, last = -1;
    for (auto& m : q) { if (m.bytes[0] == 0xF8) { ++ticks; if (first < 0) first = m.epochMs; last = m.epochMs; }
                        if (m.bytes[0] == 0xFA) ++starts; if (m.bytes[0] == 0xF2) ++spp; }
    std::printf ("      ticks=%d starts=%d spp=%d span=%.2f ms\n", ticks, starts, spp, last - first);
    check (starts == 1 && spp == 1 && q.size() > 2 && q[0].bytes[0] == 0xF2 && q[1].bytes[0] == 0xFA, "Start sequence: SPP then 0xFA");
    const int expectTicks = (int) std::ceil (ph.ppq * 24.0);   // ticks k with k/24 < final position
    check (ticks == expectTicks && ticks >= 48 && ticks <= 49, "48 clock ticks per second at 120 BPM (+ the one exactly on the edge)");
    bool increasing = true; double prevT = -1;
    for (auto& m : q) if (m.bytes[0] == 0xF8) { if (m.epochMs < prevT) increasing = false; prevT = m.epochMs; }
    check (increasing, "tick timestamps strictly ordered");
    const double expectSpan = 47 * (60000.0 / 120.0 / 24.0);
    check (std::abs ((last - first) - expectSpan) < 15.0, "tick spacing follows host tempo (within timeline smoothing)");

    // Long run at an awkward tempo/block size: tick count must be exact (no duplicates at block edges)
    {
        ph.playing = false; runBlock(); p->takeQueuedForApp();
        ph.bpm = 93.0; ph.ppq = 0.0; ph.playing = true;
        int n = 0; for (int i = 0; i < 4000; ++i) { runBlock(); for (auto& m : p->takeQueuedForApp()) if (m.bytes[0] == 0xF8) ++n; }
        const int expect = (int) std::ceil (ph.ppq * 24.0);
        std::printf ("      93 BPM, 40 s: ticks=%d expected=%d\n", n, expect);
        check (n == expect, "exact tick count over 40 s at 93 BPM");
        ph.bpm = 120.0;
    }

    // stop
    ph.playing = false; runBlock(); auto sv = p->takeQueuedForApp();
    check (sv.size() == 1 && sv[0].bytes[0] == 0xFC, "Stop sends 0xFC");

    // loop jump while playing -> FC, SPP, FB
    ph.playing = true; ph.ppq = 8.0; runBlock(); p->takeQueuedForApp();
    for (int i = 0; i < 5; ++i) runBlock();
    p->takeQueuedForApp();
    ph.ppq = 4.0; runBlock(); auto jv = p->takeQueuedForApp();
    check (jv.size() >= 3 && jv[0].bytes[0] == 0xFC && jv[1].bytes[0] == 0xF2 && jv[2].bytes[0] == 0xFB, "Loop jump: 0xFC, SPP, 0xFB");
    ph.playing = false; runBlock(); p->takeQueuedForApp();

    // ---- host MIDI in -> page with sample-accurate timestamps
    midi.clear(); midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 240);
    p->processBlock (buf, midi);
    auto iv = p->takeQueuedForApp();
    check (iv.size() == 1 && iv[0].bytes[0] == 0x90 && iv[0].bytes[1] == 60, "host note reaches the page queue");

    // ---- page -> host placement: message 25 ms in the future lands ~2.5 blocks later at the right offset
    {   // settle timeline in real time (as a host would call processBlock)
        const double s0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 30; ++i) { while (juce::Time::getMillisecondCounterHiRes() < s0 + i * 10.0) juce::Thread::sleep (1); runBlock(); }
    }
    const double t = ma::epochNowMs() + 25.0;
    juce::Array<juce::var> item; item.add (t); item.add (0x99); item.add (36); item.add (110);
    juce::Array<juce::var> items; items.add (juce::var (item));
    auto* obj = new juce::DynamicObject(); obj->setProperty ("m", juce::var (items));
    p->onAppMidi (juce::var (obj));
    int foundBlock = -1, foundPos = -1;
    for (int b = 0; b < 10 && foundBlock < 0; ++b)
    {
        midi.clear(); p->processBlock (buf, midi);
        for (const auto meta : midi) if (meta.getMessage().isNoteOn()) { foundBlock = b; foundPos = meta.samplePosition; }
        juce::Thread::sleep (10);
    }
    std::printf ("      future note emitted in block %d at sample %d\n", foundBlock, foundPos);
    check (foundBlock >= 1 && foundBlock <= 4, "future-stamped note is held, then emitted ~25 ms later");

    // immediate message (no timestamp -> now) goes out in the next block
    juce::Array<juce::var> i2; i2.add (ma::epochNowMs()); i2.add (0x90); i2.add (48); i2.add (90);
    juce::Array<juce::var> its2; its2.add (juce::var (i2));
    auto* o2 = new juce::DynamicObject(); o2->setProperty ("m", juce::var (its2));
    p->onAppMidi (juce::var (o2));
    midi.clear(); p->processBlock (buf, midi);
    check (midi.getNumEvents() == 1, "immediate note goes out in the next block");

    // ---- state round trip
    p->onAppState ("{\"strata16_v1\":\"{\\\"bpm\\\":93}\"}", p->getPageGeneration());
    p->offsetMs = -60.0f; p->hostClock = false;
    juce::MemoryBlock mb; p->getStateInformation (mb);
    std::unique_ptr<WebAppProcessor> p2 (dynamic_cast<WebAppProcessor*> (createPluginFilter()));
    p2->setStateInformation (mb.getData(), (int) mb.getSize());
    check (p2->getSnapshotJson() == p->getSnapshotJson() && p2->offsetMs.load() == -60.0f && ! p2->hostClock.load(), "state save/restore round trip");
    const auto stale = p2->getPageGeneration() - 1;
    p2->onAppState ("{\"stale\":\"1\"}", stale);
    check (p2->getSnapshotJson() == p->getSnapshotJson(), "late save from a replaced page is ignored");
    check (p2->getBridgeScript().contains ("\"strata16_v1\"") && p2->getBridgeScript().contains ("__MA_BRIDGE__"), "bridge script carries the restored snapshot");
    std::printf ("      state blob: %d bytes (gzip)\n", (int) mb.getSize());

    // ---- Renders: chunked upload, zip -> groups, state
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ma_renders_test");
        tmp.deleteRecursively();
        RenderStore rs (tmp);
        juce::MemoryBlock wav; for (int i = 0; i < 3000; ++i) wav.append ("RIFFdata", 8);
        const int id = rs.beginFile ("kick 01.wav", "");
        const auto half = wav.getSize() / 2;
        bool ok = rs.appendBase64 (id, juce::Base64::toBase64 (wav.getData(), half));
        ok = ok && rs.appendBase64 (id, juce::Base64::toBase64 ((const char*) wav.getData() + half, wav.getSize() - half));
        const auto res = rs.endFile (id);
        juce::MemoryBlock back; juce::File (res["path"].toString()).loadFileAsData (back);
        check (ok && back == wav && rs.getItems().size() == 1, "chunked upload writes the exact bytes and lists the file");

        // zip with two folders of WAVs + a MIDI file (like a ChopShop kit export)
        juce::ZipFile::Builder zb;
        for (auto folder : { "ImpactXT", "SampleOneXT" })
            for (int i = 1; i <= 3; ++i)
                zb.addEntry (new juce::MemoryInputStream (wav, true), 0, juce::String (folder) + "/A0" + juce::String (i) + ".wav", juce::Time::getCurrentTime());
        zb.addEntry (new juce::MemoryInputStream (wav, true), 0, "ImpactXT/kit.mid", juce::Time::getCurrentTime());
        juce::MemoryOutputStream zipData; zb.writeToStream (zipData, nullptr);
        const int z = rs.beginFile ("Chops kit.zip", "");
        rs.appendBase64 (z, juce::Base64::toBase64 (zipData.getData(), zipData.getDataSize()));
        rs.endFile (z);
        int groups = 0, groupFiles = 0, midis = 0;
        for (auto& it : rs.getItems()) { if (it.isGroup) { ++groups; groupFiles += it.paths.size(); } if (it.label.endsWith (".mid")) ++midis; }
        std::printf ("      items=%d groups=%d groupFiles=%d midi=%d\n", rs.getItems().size(), groups, groupFiles, midis);
        check (groups == 2 && groupFiles == 6 && midis == 1, "kit zip unpacks into one draggable group per folder (+ MIDI)");

        const int g1 = rs.beginFile ("drums.wav", "Crate Lab 12-00-00");
        rs.appendBase64 (g1, juce::Base64::toBase64 (wav.getData(), wav.getSize())); rs.endFile (g1);
        const int g2 = rs.beginFile ("bass.wav", "Crate Lab 12-00-00");
        rs.appendBase64 (g2, juce::Base64::toBase64 (wav.getData(), wav.getSize())); rs.endFile (g2);
        bool stemGroup = false;
        for (auto& it : rs.getItems()) if (it.isGroup && it.label == "Crate Lab 12-00-00" && it.paths.size() == 2) stemGroup = true;
        check (stemGroup, "files saved into one folder (Crate Lab stems) form a group");

        RenderStore rs2 (tmp); rs2.fromValueTree (rs.toValueTree());
        check (rs2.getItems().size() == rs.getItems().size(), "renders list survives save/restore");
        const int bad = rs.beginFile ("x.wav", ""); rs.endFile (-bad);
        check (! tmp.findChildFiles (juce::File::findFiles, true, "x*.wav").size(), "aborted upload leaves no file");
        tmp.deleteRecursively();
    }

    // ---- Skins: global setting shared by all plugins
    {
        auto& sk = ma::Skins::get();
        const auto f = ma::Skins::getSettingsFile();
        const bool hadFile = f.existsAsFile(); const auto before = hadFile ? f.loadFileAsString() : juce::String();
        sk.setCurrentId ("midnight");
        check (sk.getCurrentId() == "midnight" && f.loadFileAsString().contains ("midnight"), "skin choice is written to the shared settings file");
        check (sk.colour ("accent", juce::Colours::black) == juce::Colour (0xff7b8cff), "skin palette colour lookup");
        check (sk.getAppMap ("strata-16")["--ac"].toString() == "accent", "per-app CSS variable map");
        sk.setCurrentId ("original");
        if (hadFile) f.replaceWithText (before); else f.deleteFile();
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
