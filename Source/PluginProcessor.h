#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "TimedMidi.h"
#include "Renders.h"

class HostWindow;

class WebAppProcessor : public juce::AudioProcessor,
                        private juce::AsyncUpdater,
                        private juce::Timer
{
public:
    WebAppProcessor();
    ~WebAppProcessor() override;

    //==================================================================== AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }

    const juce::String getName() const override        { return JucePlugin_Name; }
    bool acceptsMidi() const override                  { return true; }
    bool producesMidi() const override                 { return true; }
    bool isMidiEffect() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 0.0; }

    int getNumPrograms() override                      { return 1; }
    int getCurrentProgram() override                   { return 0; }
    void setCurrentProgram (int) override              {}
    const juce::String getProgramName (int) override   { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==================================================================== message-thread API
    HostWindow* getHostWindow() noexcept               { return hostWindow.get(); }
    void ensureHostWindow();
    void reloadApp();                                  // reloads the page in place (no new WebView)
    void recreateBrowser();                            // last resort: new WebView (Reload when the page never loaded)
    bool isPageReady() const noexcept                  { return pageReady; }
    RenderStore& getRenders() noexcept                 { return renders; }
    void dragFilesOut (const juce::StringArray& paths);

    void onAppMidi (const juce::var& batch);
    void onAppClear();
    void onAppState (const juce::String& json, int generation);
    int getPageGeneration() const noexcept { return pageGeneration.load(); }
    void onAppReady();

    juce::String getSnapshotJson() const;
    juce::File getDataFolder() const;
    juce::File getWebViewProfileFolder() const;
    juce::URL getAppPageUrl();
    juce::String getBridgeScript() const;
    juce::WebBrowserComponent::Options addNativeFunctions (juce::WebBrowserComponent::Options) ;
    juce::var getSkinForPage() const;

    /** Message thread / tests: takes everything queued for the page. */
    std::vector<ma::TimedMidi> takeQueuedForApp();

    // Settings (saved with the song)
    std::atomic<bool>  hostClock   { MA_DEFAULT_HOST_CLOCK != 0 };
    std::atomic<float> offsetMs    { 0.0f };
    bool hardwareMidi = MA_DEFAULT_HARDWARE_MIDI != 0;
    int editorWidth = MA_DEFAULT_WIDTH, editorHeight = MA_DEFAULT_HEIGHT;

private:
    void handleAsyncUpdate() override;
    void timerCallback() override;

    void pushToApp (double epochMs, const juce::uint8* bytes, int len) noexcept;
    void generateClock (int numSamples, double blockStartMs) noexcept;

    void sendRestoreToPage();

    std::unique_ptr<HostWindow> hostWindow;
    bool pageReady = false;
    std::atomic<bool> restoreRequested { false };
    int ticksUntilCreate = 4;
    int ticksWithoutReady = 0;
    int lastSkinChange = -1;
    RenderStore renders;

    void setSnapshot (const juce::String& json);
    std::atomic<int> pageGeneration { 0 };
    mutable juce::SpinLock snapshotLock;
    juce::String snapshotJson;

    // audio-thread state
    double sampleRate = 48000.0;
    double timelineMs = 0.0, lastBlockMs = 0.0;
    bool timelineValid = false;
    bool wasPlaying = false;
    double lastPpqEnd = 0.0;
    juce::int64 nextTick = 0;     // next MIDI clock tick index (24 per quarter note)
    std::vector<ma::TimedMidi> pending;
    int pendingCount = 0;
    std::atomic<bool> clearRequested { false };

    ma::MidiFifo toHost { 8192 };   // page  -> audio thread
    ma::MidiFifo toApp  { 8192 };   // audio -> page

    // transport snapshot for the page
    std::atomic<bool>   tPlaying { false };
    std::atomic<double> tBpm { 120.0 }, tPpq { 0.0 }, tTime { 0.0 };
    bool lastSentPlaying = false; double lastSentBpm = 0.0; int transportDivider = 0;

    JUCE_DECLARE_WEAK_REFERENCEABLE (WebAppProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WebAppProcessor)
};
