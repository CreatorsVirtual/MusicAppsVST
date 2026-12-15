#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "HostWindow.h"
#include "Skins.h"
#include <AppBinary.h>

#if JUCE_WINDOWS
 #include "Win32Dock.h"
#endif

namespace
{
const juce::Identifier kRoot { "MusicAppsVST" }, kApp { "app" }, kVersion { "version" },
                       kClock { "hostClock" }, kOffset { "offsetMs" }, kHw { "hardwareMidi" },
                       kW { "w" }, kH { "h" }, kLs { "localStorage" };

juce::String embeddedText (const char* name);

const char* findEmbedded (const char* originalName, int& size)
{
    for (int i = 0; i < AppBinary::namedResourceListSize; ++i)
        if (juce::String (AppBinary::originalFilenames[i]) == originalName)
            return AppBinary::getNamedResource (AppBinary::namedResourceList[i], size);
    size = 0;
    return nullptr;
}
juce::String embeddedText (const char* name)
{
    int size = 0;
    const auto* data = findEmbedded (name, size);
    return data != nullptr ? juce::String::fromUTF8 (data, size) : juce::String();
}

bool isApp (const char* id) { return juce::String (MA_APP_ID) == id; }
} // namespace

//==============================================================================
WebAppProcessor::WebAppProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      renders (getDataFolder().getChildFile ("Renders"))
{
   #if JUCE_WINDOWS
    ma::win32::ensureWebViewBrowserArguments();
   #endif
    ma::Skins::get().loadDefinitions (embeddedText ("skins.json"));
    pending.resize (8192);
    startTimerHz (20);   // creates the page shortly after load (after the host has restored state)
}

WebAppProcessor::~WebAppProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    hostWindow.reset();
}

bool WebAppProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
        && layouts.getMainInputChannelSet().isDisabled();
}

void WebAppProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr > 0 ? sr : 48000.0;
    timelineValid = false;
    pendingCount = 0;
}

//==============================================================================
void WebAppProcessor::pushToApp (double epochMs, const juce::uint8* bytes, int len) noexcept
{
    ma::TimedMidi m;
    m.epochMs = epochMs;
    m.len = (juce::uint8) juce::jlimit (0, 3, len);
    for (int i = 0; i < m.len; ++i) m.bytes[i] = bytes[i];
    toApp.push (m);
}

void WebAppProcessor::generateClock (int numSamples, double blockStartMs) noexcept
{
    auto* ph = getPlayHead();
    if (ph == nullptr) return;
    const auto pos = ph->getPosition();
    if (! pos.hasValue()) return;

    const bool playing = pos->getIsPlaying();
    const double bpm = juce::jlimit (20.0, 999.0, pos->getBpm().orFallback (120.0));
    const auto ppqOpt = pos->getPpqPosition();

    tPlaying.store (playing);
    tBpm.store (bpm);
    if (ppqOpt.hasValue()) tPpq.store (*ppqOpt);
    tTime.store (blockStartMs);

    if (! hostClock.load() || ! ppqOpt.hasValue())
    {
        wasPlaying = playing;
        return;
    }

    const double ppq = *ppqOpt;
    const double ppqPerSample = bpm / 60.0 / sampleRate;
    const double ppqEnd = ppq + numSamples * ppqPerSample;
    const double msPerSample = 1000.0 / sampleRate;

    auto sendSpp = [&] (double at)
    {
        const int sixteenths = juce::jlimit (0, 16383, (int) std::floor (juce::jmax (0.0, ppq) * 4.0 + 1.0e-6));
        const juce::uint8 b[3] { 0xF2, (juce::uint8) (sixteenths & 0x7F), (juce::uint8) ((sixteenths >> 7) & 0x7F) };
        pushToApp (at, b, 3);
    };
    auto send1 = [&] (juce::uint8 status, double at) { pushToApp (at, &status, 1); };

    const auto firstTickAt = [] (double q) { return (juce::int64) std::ceil (q * 24.0 - 1.0e-6); };

    if (playing && ! wasPlaying)
    {
        sendSpp (blockStartMs);
        send1 (ppq < 0.01 ? 0xFA : 0xFB, blockStartMs);
        nextTick = firstTickAt (ppq);
    }
    else if (playing && wasPlaying && (ppq < lastPpqEnd - 1.0e-3 || ppq > lastPpqEnd + 0.25))
    {
        // loop or locate while playing: stop, reposition, continue
        send1 (0xFC, blockStartMs);
        sendSpp (blockStartMs);
        send1 (0xFB, blockStartMs);
        nextTick = firstTickAt (ppq);
    }
    else if (! playing && wasPlaying)
    {
        send1 (0xFC, blockStartMs);
    }

    if (playing)
    {
        // Integer tick counter carried across blocks: no duplicate or missing ticks at block edges.
        if (nextTick < firstTickAt (ppq) - 1) nextTick = firstTickAt (ppq);   // host skipped ahead slightly
        for (int guard = 0; (double) nextTick / 24.0 < ppqEnd && guard < 4096; ++guard, ++nextTick)
        {
            const double offsetSamples = ((double) nextTick / 24.0 - ppq) / ppqPerSample;
            send1 (0xF8, blockStartMs + juce::jmax (0.0, offsetSamples) * msPerSample);
        }
    }

    wasPlaying = playing;
    lastPpqEnd = ppqEnd;
}

void WebAppProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;

    // Smoothed block timeline on the wall clock shared with the page.
    const double now = ma::epochNowMs();
    const double blockMs = n * 1000.0 / sampleRate;
    if (! timelineValid) { timelineMs = now; timelineValid = true; }
    else
    {
        timelineMs += lastBlockMs;
        const double err = now - timelineMs;
        if (std::abs (err) > 40.0) timelineMs = now;
        else                       timelineMs += 0.05 * err;
    }
    lastBlockMs = blockMs;
    const double msPerSample = 1000.0 / sampleRate;

    // 1) host MIDI -> page
    const int readyBefore = toApp.getNumReady();
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isSysEx() || msg.getRawDataSize() > 3) continue;
        pushToApp (timelineMs + meta.samplePosition * msPerSample, msg.getRawData(), msg.getRawDataSize());
    }
    generateClock (n, timelineMs);
    if (toApp.getNumReady() != readyBefore) triggerAsyncUpdate();

    // 2) page MIDI -> host, placed by timestamp
    midi.clear();
    if (clearRequested.exchange (false)) pendingCount = 0;

    toHost.popAll ([this] (const ma::TimedMidi& m)
    {
        if (pendingCount < (int) pending.size()) pending[(size_t) pendingCount++] = m;
    });

    const double offset = offsetMs.load();
    const double blockEnd = timelineMs + blockMs;
    int keep = 0;
    for (int i = 0; i < pendingCount; ++i)
    {
        const auto& m = pending[(size_t) i];
        const double t = m.epochMs + offset;
        if (t < blockEnd)
        {
            const int pos = juce::jlimit (0, n - 1, (int) std::floor ((t - timelineMs) / msPerSample));
            if (m.len > 0) midi.addEvent (m.bytes, m.len, pos);
        }
        else
        {
            pending[(size_t) keep++] = m;
        }
    }
    pendingCount = keep;
}

//==============================================================================
void WebAppProcessor::onAppMidi (const juce::var& batch)
{
    const auto* items = batch["m"].getArray();
    if (items == nullptr) return;

    for (const auto& item : *items)
    {
        const auto* arr = item.getArray();
        if (arr == nullptr || arr->size() < 2) continue;

        ma::TimedMidi m;
        m.epochMs = (double) arr->getReference (0);
        m.len = (juce::uint8) juce::jmin (3, arr->size() - 1);
        for (int i = 0; i < m.len; ++i)
            m.bytes[i] = (juce::uint8) ((int) arr->getReference (i + 1) & 0xFF);
        toHost.push (m);
    }
}

void WebAppProcessor::onAppClear()  { clearRequested.store (true); }
void WebAppProcessor::onAppReady()  { pageReady = true; ticksWithoutReady = 0; }

void WebAppProcessor::onAppState (const juce::String& json, int generation)
{
    // Ignore late saves from a page that has already been replaced (e.g. right after a song load).
    if (generation == pageGeneration.load())
        setSnapshot (json);
}

void WebAppProcessor::setSnapshot (const juce::String& json)
{
    const juce::SpinLock::ScopedLockType sl (snapshotLock);
    snapshotJson = json;
}

juce::String WebAppProcessor::getSnapshotJson() const
{
    const juce::SpinLock::ScopedLockType sl (snapshotLock);
    return snapshotJson;
}

std::vector<ma::TimedMidi> WebAppProcessor::takeQueuedForApp()
{
    std::vector<ma::TimedMidi> v;
    toApp.popAll ([&v] (const ma::TimedMidi& m) { v.push_back (m); });
    return v;
}

void WebAppProcessor::handleAsyncUpdate()
{
    juce::Array<juce::var> items;
    toApp.popAll ([&items] (const ma::TimedMidi& m)
    {
        juce::Array<juce::var> a;
        a.add (m.epochMs);
        for (int i = 0; i < m.len; ++i) a.add ((int) m.bytes[i]);
        items.add (juce::var (a));
    });

    if (items.isEmpty() || ! pageReady || hostWindow == nullptr) return;
    if (auto* b = hostWindow->getBrowser())
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty ("m", juce::var (items));
        b->emitEventIfBrowserIsVisible ("ma_midi_in", juce::var (obj));
    }
}

void WebAppProcessor::timerCallback()
{
    if (hostWindow == nullptr)
    {
        if (--ticksUntilCreate <= 0) ensureHostWindow();
        return;
    }

    if (restoreRequested.load() && pageReady)
        sendRestoreToPage();

    if (! pageReady && ++ticksWithoutReady == 20 * 20)
        DBG ("MusicAppsVST: page not ready after 20 s");   // Reload in the toolbar recreates the WebView

    const int skinChange = ma::Skins::get().getChangeCount();
    if (skinChange != lastSkinChange)
    {
        lastSkinChange = skinChange;
        if (pageReady)
            if (auto* b = hostWindow->getBrowser())
                b->emitEventIfBrowserIsVisible ("ma_skin", getSkinForPage());
    }

    // Host transport info for window.MusicAppsHost (about 10 Hz while playing).
    if (pageReady)
    {
        const bool playing = tPlaying.load();
        const double bpm = tBpm.load();
        const bool changed = playing != lastSentPlaying || std::abs (bpm - lastSentBpm) > 1.0e-3;
        if (changed || (playing && (++transportDivider % 2) == 0))
        {
            lastSentPlaying = playing; lastSentBpm = bpm;
            if (auto* b = hostWindow->getBrowser())
            {
                auto* obj = new juce::DynamicObject();
                obj->setProperty ("playing", playing);
                obj->setProperty ("bpm", bpm);
                obj->setProperty ("ppq", tPpq.load());
                obj->setProperty ("t", tTime.load());
                b->emitEventIfBrowserIsVisible ("ma_transport", juce::var (obj));
            }
        }
    }
}

//==============================================================================
void WebAppProcessor::ensureHostWindow()
{
    if (hostWindow != nullptr) return;
    hostWindow = std::make_unique<HostWindow> (*this);
    pageReady = false;
    restoreRequested.store (false);   // the new page starts with the current snapshot
    ++pageGeneration;
    hostWindow->createBrowser();
}

void WebAppProcessor::reloadApp()
{
    // The WebView is created once per plugin instance. Re-creating WebView2 controllers while
    // another one in the same browser process is shutting down is what triggered the crash, so
    // reloads and song restores happen inside the page instead.
    if (hostWindow == nullptr) { ensureHostWindow(); return; }
    if (! pageReady) { recreateBrowser(); return; }
    restoreRequested.store (true);
    sendRestoreToPage();
}

void WebAppProcessor::recreateBrowser()
{
    if (hostWindow == nullptr) { ensureHostWindow(); return; }
    pageReady = false;
    restoreRequested.store (false);
    onAppClear();
    ++pageGeneration;
    hostWindow->createBrowser();
}

void WebAppProcessor::sendRestoreToPage()
{
    if (hostWindow == nullptr || ! pageReady) return;
    auto* b = hostWindow->getBrowser();
    if (b == nullptr) return;

    restoreRequested.store (false);
    onAppClear();
    const int gen = ++pageGeneration;
    pageReady = false;   // the page reloads and reports ready again

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("json", getSnapshotJson());
    obj->setProperty ("gen", gen);
    obj->setProperty ("hwMidi", hardwareMidi);
    b->emitEventIfBrowserIsVisible ("ma_restore", juce::var (obj));
}

juce::var WebAppProcessor::getSkinForPage() const
{
    auto& skins = ma::Skins::get();
    const auto s = skins.getSkin (skins.getCurrentId());
    return s.isObject() ? s : juce::var();
}

void WebAppProcessor::dragFilesOut (const juce::StringArray& paths)
{
    juce::StringArray ok;
    for (auto& p : paths)
    {
        const juce::File f (p);
        if (f.existsAsFile() && renders.isInside (f)) ok.add (f.getFullPathName());
    }
    if (! ok.isEmpty())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (ok, false, hostWindow.get());
}

juce::WebBrowserComponent::Options WebAppProcessor::addNativeFunctions (juce::WebBrowserComponent::Options o)
{
    return o
        .withNativeFunction ("ma_fileBegin", [this] (const juce::Array<juce::var>& a, auto done)
        {
            done (renders.beginFile (a.size() > 0 ? a[0].toString() : juce::String(),
                                     a.size() > 1 ? a[1].toString() : juce::String()));
        })
        .withNativeFunction ("ma_fileChunk", [this] (const juce::Array<juce::var>& a, auto done)
        {
            done (a.size() > 1 && renders.appendBase64 ((int) a[0], a[1].toString()));
        })
        .withNativeFunction ("ma_fileEnd", [this] (const juce::Array<juce::var>& a, auto done)
        {
            done (renders.endFile (a.size() > 0 ? (int) a[0] : 0));
        })
        .withNativeFunction ("ma_dragFiles", [this] (const juce::Array<juce::var>& a, auto done)
        {
            juce::StringArray paths;
            if (a.size() > 0)
                if (auto* arr = a[0].getArray())
                    for (auto& v : *arr) paths.add (v.toString());
            dragFilesOut (paths);
            done (true);
        });
}

juce::File WebAppProcessor::getDataFolder() const
{
   #if JUCE_WINDOWS
    const auto base = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
   #else
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile ("MusicAppsVST").getChildFile (MA_APP_ID);
}

juce::File WebAppProcessor::getWebViewProfileFolder() const
{
    return getDataFolder().getParentDirectory().getChildFile ("WebView2Profile");
}

juce::URL WebAppProcessor::getAppPageUrl()
{
    // 1) The HTML next to the plugin binary (the installer refreshes it from D:\MusicApps,
    //    so updating the standalone app also updates the plugin).
    const auto binary = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto bundled = binary.getParentDirectory().getParentDirectory()
                               .getChildFile ("Resources").getChildFile ("app").getChildFile (MA_HTML_FILE);
    if (bundled.existsAsFile())
        return juce::URL (bundled);

    // 2) Fallback: the copy compiled into the plugin, extracted to the data folder.
    int size = 0;
    const auto* data = findEmbedded (MA_HTML_FILE, size);
    const auto extracted = getDataFolder().getChildFile ("app").getChildFile (MA_HTML_FILE);
    if (data != nullptr && size > 0)
    {
        juce::MemoryBlock current;
        const bool same = extracted.existsAsFile() && extracted.loadFileAsData (current)
                          && current.getSize() == (size_t) size
                          && std::memcmp (current.getData(), data, (size_t) size) == 0;
        if (! same)
        {
            extracted.getParentDirectory().createDirectory();
            extracted.replaceWithData (data, (size_t) size);
        }
    }
    return juce::URL (extracted);
}

juce::String WebAppProcessor::getBridgeScript() const
{
    int size = 0;
    const auto* data = findEmbedded ("bridge.js", size);
    const juce::String bridge = data != nullptr ? juce::String::fromUTF8 (data, size) : juce::String();

    juce::var snapshot;
    const auto json = getSnapshotJson();
    if (json.isNotEmpty() && juce::JSON::parse (json, snapshot).wasOk() && snapshot.isObject())
    {} else snapshot = juce::var();

    juce::Array<juce::var> prefixes;
    for (const auto& p : juce::StringArray::fromTokens (MA_LS_PREFIXES, "|", ""))
        if (p.isNotEmpty()) prefixes.add (p);

    auto* cfg = new juce::DynamicObject();
    cfg->setProperty ("appId", MA_APP_ID);
    cfg->setProperty ("appName", JucePlugin_Name);
    cfg->setProperty ("hwMidi", hardwareMidi);
    cfg->setProperty ("gen", pageGeneration.load());
    cfg->setProperty ("skin", getSkinForPage());
    cfg->setProperty ("skinMap", ma::Skins::get().getAppMap (MA_APP_ID));
    if (isApp ("chopshop-xt")) cfg->setProperty ("dragHandles", ".pad[draggable=\"true\"]");
    if (isApp ("crate-lab"))   cfg->setProperty ("crateLabApi", true);
    cfg->setProperty ("lsPrefixes", juce::var (prefixes));

    // Snapshot is inserted as raw JSON text (already valid JSON), the rest via JSON::toString.
    juce::String script = "window.__MA_CFG__ = " + juce::JSON::toString (juce::var (cfg), true) + ";\n";
    script << "window.__MA_CFG__.snapshot = " << (snapshot.isObject() ? json : juce::String ("null")) << ";\n";
    script << bridge;
    return script;
}

//==============================================================================
juce::AudioProcessorEditor* WebAppProcessor::createEditor()
{
    ensureHostWindow();
    return new WebAppEditor (*this);
}

void WebAppProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree t (kRoot);
    t.setProperty (kApp, MA_APP_ID, nullptr);
    t.setProperty (kVersion, 1, nullptr);
    t.setProperty (kClock, hostClock.load(), nullptr);
    t.setProperty (kOffset, (double) offsetMs.load(), nullptr);
    t.setProperty (kHw, hardwareMidi, nullptr);
    t.setProperty (kW, editorWidth, nullptr);
    t.setProperty (kH, editorHeight, nullptr);
    t.setProperty (kLs, getSnapshotJson(), nullptr);
    t.appendChild (renders.toValueTree(), nullptr);

    juce::MemoryOutputStream raw (dest, false);
    juce::GZIPCompressorOutputStream gz (raw, 6);
    t.writeToStream (gz);
}

void WebAppProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0) return;
    juce::MemoryInputStream raw (data, (size_t) size, false);
    juce::GZIPDecompressorInputStream gz (raw);
    const auto t = juce::ValueTree::readFromStream (gz);
    if (! t.hasType (kRoot) || t.getProperty (kApp).toString() != MA_APP_ID) return;

    hostClock.store ((bool) t.getProperty (kClock, MA_DEFAULT_HOST_CLOCK != 0));
    offsetMs.store ((float) (double) t.getProperty (kOffset, 0.0));
    hardwareMidi = (bool) t.getProperty (kHw, MA_DEFAULT_HARDWARE_MIDI != 0);
    editorWidth  = juce::jlimit (640, 3840, (int) t.getProperty (kW, MA_DEFAULT_WIDTH));
    editorHeight = juce::jlimit (420, 2160, (int) t.getProperty (kH, MA_DEFAULT_HEIGHT));
    ++pageGeneration;   // from now on, saves from the currently running page are ignored
    setSnapshot (t.getProperty (kLs).toString());

    const auto r = t.getChildWithName ("renders");
    juce::MessageManager::callAsync ([safe = juce::WeakReference<WebAppProcessor> (this), r]
    {
        if (safe != nullptr) safe->renders.fromValueTree (r);
    });

    // A page that already runs reloads itself with the song's data (in place, on the timer).
    if (hostWindow != nullptr)
        restoreRequested.store (true);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WebAppProcessor();
}
