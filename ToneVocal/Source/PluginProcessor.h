#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <vector>

#include "DSP/PitchDetector.h"
#include "DSP/PitchShifter.h"
#include "DSP/ScaleQuantizer.h"
#include "DSP/VocalEnhancer.h"

class ToneVocalAudioProcessor : public juce::AudioProcessor
{
public:
    ToneVocalAudioProcessor();
    ~ToneVocalAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static const juce::StringArray& keyNames();
    static const juce::StringArray& scaleNames();

    // Message-thread helpers for the editor (read atomics only)
    uint16_t getScaleMask() const noexcept;
    uint16_t getBypassMask() const noexcept;
    tv::ScaleType getScaleType() const noexcept;
    double getLatencyMs() const noexcept { return currentSampleRate > 0 ? 1000.0 * getLatencySamples() / currentSampleRate : 0.0; }

    juce::AudioProcessorValueTreeState apvts;

    /** Written by the audio thread once per analysis hop, read by the editor timer. */
    struct Meter
    {
        std::atomic<float> inputMidi  { 0.0f };
        std::atomic<float> outputMidi { 0.0f };
        std::atomic<float> inputHz    { 0.0f };
        std::atomic<float> cents      { 0.0f }; // correction applied (output - input)
        std::atomic<bool>  voiced     { false };
    } meter;

private:
    class DelayLine
    {
    public:
        void prepare (int delaySamples) { buffer.assign ((size_t) juce::jmax (1, delaySamples), 0.0f); pos = 0; }
        void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); pos = 0; }
        inline float process (float x) noexcept
        {
            const float y = buffer[(size_t) pos];
            buffer[(size_t) pos] = x;
            if (++pos >= (int) buffer.size()) pos = 0;
            return y;
        }
    private:
        std::vector<float> buffer;
        int pos = 0;
    };

    void runAnalysis() noexcept;
    void updateBlockParameters() noexcept;

    static constexpr int kMaxChannels = tv::VocalEnhancer::maxChannels;

    tv::PitchDetector detector;
    tv::PitchShifter shifter;
    tv::ScaleQuantizer quantizer;
    tv::VocalEnhancer enhancer;
    std::array<DelayLine, kMaxChannels> dryDelay;

    std::vector<float> analysisFrame;
    int windowSize = 2048, hopSize = 256, hopCounter = 0;
    double currentSampleRate = 0.0;

    juce::SmoothedValue<float> inputGain, outputGain, mixAmount, bypassAmount;

    // Pitch-control state (audio thread only)
    bool  wasVoiced = false;
    float lastTarget = 0.0f, smoothedTarget = 0.0f, slowInput = 0.0f;
    float noteHeldSec = 0.0f, vibratoPhase = 0.0f;
    float lastPeriod = 0.0f;

    // Cached parameter pointers (lock-free reads)
    std::atomic<float>* pKey = nullptr;  std::atomic<float>* pScale = nullptr;
    std::atomic<float>* pRetune = nullptr; std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pFormant = nullptr; std::atomic<float>* pFormantCorr = nullptr;
    std::atomic<float>* pTranspose = nullptr;
    std::atomic<float>* pVibRate = nullptr; std::atomic<float>* pVibDepth = nullptr;
    std::atomic<float>* pDetLow = nullptr; std::atomic<float>* pDetHigh = nullptr;
    std::atomic<float>* pInGain = nullptr; std::atomic<float>* pOutGain = nullptr;
    std::atomic<float>* pClarity = nullptr; std::atomic<float>* pPunch = nullptr;
    std::atomic<float>* pMix = nullptr; std::atomic<float>* pBypass = nullptr;
    std::array<std::atomic<float>*, 12> pNoteOn {}, pNoteBypass {};

    // Per-block snapshot
    float retuneMs = 50.0f, humanize = 0.0f, formantRatio = 1.0f, transpose = 0.0f;
    float vibRate = 5.0f, vibDepth = 0.0f;
    bool formantCorrection = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneVocalAudioProcessor)
};
