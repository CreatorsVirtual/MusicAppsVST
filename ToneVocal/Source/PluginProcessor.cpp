#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr uint16_t kDefaultCustom = 0x0AB5; // C major: C D E F G A B

    String fmtUnit (float v, int decimals, const char* unit, bool sign = false)
    {
        String s (v, decimals);
        if (sign && v > 0.0f) s = "+" + s;
        return s + unit;
    }
}

const StringArray& ToneVocalAudioProcessor::keyNames()
{
    static const StringArray names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names;
}

const StringArray& ToneVocalAudioProcessor::scaleNames()
{
    static const StringArray names { "Chromatic", "Major", "Natural Minor", "Harmonic Minor",
                                     "Major Pentatonic", "Minor Pentatonic", "Blues", "Custom" };
    return names;
}

AudioProcessorValueTreeState::ParameterLayout ToneVocalAudioProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const char* name, float lo, float hi, float step, float def, float skew,
                               std::function<String (float, int)> toText)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                           NormalisableRange<float> (lo, hi, step, skew), def,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction (std::move (toText))));
    };

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames(), 1));

    addFloat ("retune",   "Retune Speed", 0.0f, 400.0f, 1.0f, 50.0f, 0.5f, [] (float v, int) { return fmtUnit (v, 0, " ms"); });
    addFloat ("humanize", "Humanize",     0.0f, 100.0f, 1.0f, 25.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " %"); });
    addFloat ("formant",  "Formant",   -100.0f, 100.0f, 1.0f,  0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " %", true); });
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "formantCorr", 1 }, "Formant Correction", true));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0,
                                                     AudioParameterIntAttributes().withStringFromValueFunction (
                                                         [] (int v, int) { return (v > 0 ? "+" : "") + String (v) + " st"; })));

    addFloat ("vibRate",  "Vibrato Rate",  0.5f, 10.0f, 0.1f, 5.5f, 1.0f, [] (float v, int) { return fmtUnit (v, 1, " Hz"); });
    addFloat ("vibDepth", "Vibrato Depth", 0.0f, 100.0f, 1.0f, 0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " ct"); });

    addFloat ("detLow",  "Track Low",   50.0f,  250.0f, 1.0f,   70.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " Hz"); });
    addFloat ("detHigh", "Track High", 300.0f, 1500.0f, 1.0f, 1000.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " Hz"); });

    addFloat ("inGain",  "Input",  -24.0f, 24.0f, 0.1f, 0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 1, " dB", true); });
    addFloat ("outGain", "Output", -24.0f, 24.0f, 0.1f, 0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 1, " dB", true); });

    addFloat ("clarity", "Clarity", 0.0f, 100.0f, 1.0f, 0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " %"); });
    addFloat ("punch",   "Punch",   0.0f, 100.0f, 1.0f, 0.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " %"); });

    addFloat ("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, 1.0f, [] (float v, int) { return fmtUnit (v, 0, " %"); });
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));

    for (int i = 0; i < 12; ++i)
    {
        const String n = keyNames()[i];
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "note" + String (i), 1 }, "Custom " + n, ((kDefaultCustom >> i) & 1) != 0));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "byp" + String (i), 1 }, "Bypass " + n, false));
    }

    return layout;
}

ToneVocalAudioProcessor::ToneVocalAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ToneVocal", createParameterLayout())
{
    pKey = apvts.getRawParameterValue ("key");
    pScale = apvts.getRawParameterValue ("scale");
    pRetune = apvts.getRawParameterValue ("retune");
    pHumanize = apvts.getRawParameterValue ("humanize");
    pFormant = apvts.getRawParameterValue ("formant");
    pFormantCorr = apvts.getRawParameterValue ("formantCorr");
    pTranspose = apvts.getRawParameterValue ("transpose");
    pVibRate = apvts.getRawParameterValue ("vibRate");
    pVibDepth = apvts.getRawParameterValue ("vibDepth");
    pDetLow = apvts.getRawParameterValue ("detLow");
    pDetHigh = apvts.getRawParameterValue ("detHigh");
    pInGain = apvts.getRawParameterValue ("inGain");
    pOutGain = apvts.getRawParameterValue ("outGain");
    pClarity = apvts.getRawParameterValue ("clarity");
    pPunch = apvts.getRawParameterValue ("punch");
    pMix = apvts.getRawParameterValue ("mix");
    pBypass = apvts.getRawParameterValue ("bypass");
    for (int i = 0; i < 12; ++i)
    {
        pNoteOn[(size_t) i] = apvts.getRawParameterValue ("note" + String (i));
        pNoteBypass[(size_t) i] = apvts.getRawParameterValue ("byp" + String (i));
    }
}

bool ToneVocalAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

AudioProcessorParameter* ToneVocalAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter ("bypass");
}

uint16_t ToneVocalAudioProcessor::getScaleMask() const noexcept
{
    uint16_t custom = 0;
    for (int i = 0; i < 12; ++i)
        if (pNoteOn[(size_t) i]->load() > 0.5f)
            custom = (uint16_t) (custom | (1u << i));
    return tv::ScaleQuantizer::buildMask ((int) pKey->load(), getScaleType(), custom);
}

uint16_t ToneVocalAudioProcessor::getBypassMask() const noexcept
{
    uint16_t m = 0;
    for (int i = 0; i < 12; ++i)
        if (pNoteBypass[(size_t) i]->load() > 0.5f)
            m = (uint16_t) (m | (1u << i));
    return m;
}

tv::ScaleType ToneVocalAudioProcessor::getScaleType() const noexcept
{
    return (tv::ScaleType) jlimit (0, (int) tv::ScaleType::Custom, (int) pScale->load());
}

void ToneVocalAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    // ~40 ms analysis window (power of two) for solid tracking of deep voices.
    windowSize = nextPowerOfTwo ((int) std::ceil (sampleRate * 0.040));
    hopSize = windowSize / 8;
    hopCounter = 0;
    analysisFrame.assign ((size_t) windowSize, 0.0f);

    detector.prepare (sampleRate, windowSize);
    shifter.prepare (sampleRate, windowSize);
    enhancer.prepare (sampleRate);

    for (auto& d : dryDelay)
        d.prepare (shifter.getLatencySamples());

    setLatencySamples (shifter.getLatencySamples());

    inputGain.reset (sampleRate, 0.05);
    outputGain.reset (sampleRate, 0.05);
    mixAmount.reset (sampleRate, 0.03);
    bypassAmount.reset (sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pInGain->load()));
    outputGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOutGain->load()));
    mixAmount.setCurrentAndTargetValue (pMix->load() * 0.01f);
    bypassAmount.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    wasVoiced = false;
    lastTarget = smoothedTarget = slowInput = 0.0f;
    noteHeldSec = vibratoPhase = lastPeriod = 0.0f;
    meter.voiced.store (false);
}

void ToneVocalAudioProcessor::updateBlockParameters() noexcept
{
    quantizer.setMasks (getScaleMask(), getBypassMask());
    detector.setRange (pDetLow->load(), pDetHigh->load());

    retuneMs = pRetune->load();
    humanize = pHumanize->load() * 0.01f;
    // +/-100 % maps to +/-6 semitones of formant movement
    formantRatio = std::pow (2.0f, pFormant->load() * 0.01f * 0.5f);
    formantCorrection = pFormantCorr->load() > 0.5f;
    transpose = std::round (pTranspose->load());
    vibRate = pVibRate->load();
    vibDepth = pVibDepth->load() * 0.01f; // cents -> semitones

    inputGain.setTargetValue (Decibels::decibelsToGain (pInGain->load()));
    outputGain.setTargetValue (Decibels::decibelsToGain (pOutGain->load()));
    mixAmount.setTargetValue (pMix->load() * 0.01f);
    bypassAmount.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    enhancer.setParameters (pClarity->load() * 0.01f, pPunch->load() * 0.01f);
}

void ToneVocalAudioProcessor::runAnalysis() noexcept
{
    shifter.copyLatest (analysisFrame.data(), windowSize);
    const auto res = detector.analyse (analysisFrame.data());
    const float hopSec = (float) hopSize / (float) currentSampleRate;
    const int64_t centre = shifter.getWritePosition() - windowSize / 2;

    float ratio = 1.0f;

    if (res.voiced)
    {
        const float inMidi = tv::ScaleQuantizer::hzToMidi (res.frequencyHz);
        const auto q = quantizer.quantize (inMidi, wasVoiced ? lastTarget : 0.0f);
        const float target = q.valid && ! q.bypassed ? q.targetMidi : inMidi;

        const bool newNote = ! wasVoiced || std::abs (target - lastTarget) > 0.5f;
        if (newNote)
        {
            noteHeldSec = 0.0f;
            slowInput = inMidi;
            if (! wasVoiced)
            {
                // Hard tune snaps immediately; slower speeds glide in from the sung pitch.
                smoothedTarget = retuneMs <= 0.5f ? target : inMidi;
                vibratoPhase = 0.0f;
            }
        }
        else
        {
            noteHeldSec += hopSec;
        }
        lastTarget = target;

        // Retune speed: one-pole glide reaching ~95 % of the target in retuneMs.
        if (retuneMs <= 0.5f)
            smoothedTarget = target;
        else
        {
            const float tau = retuneMs * 0.001f / 3.0f;
            const float k = std::exp (-hopSec / tau);
            smoothedTarget = target + (smoothedTarget - target) * k;
        }

        // Humanize: on sustained notes, keep the singer's own vibrato/drift around the target.
        slowInput += (inMidi - slowInput) * (1.0f - std::exp (-hopSec / 0.15f));
        const float sustain = jlimit (0.0f, 1.0f, (noteHeldSec - 0.08f) / 0.25f);
        const float deviation = (inMidi - slowInput) * humanize * sustain;

        // Vibrato generator fades in on held notes
        vibratoPhase += MathConstants<float>::twoPi * vibRate * hopSec;
        if (vibratoPhase > MathConstants<float>::twoPi) vibratoPhase -= MathConstants<float>::twoPi;
        const float vib = vibDepth * std::sin (vibratoPhase) * jlimit (0.0f, 1.0f, noteHeldSec / 0.3f);

        const float outMidi = (q.bypassed ? inMidi : smoothedTarget) + deviation + vib + transpose;
        ratio = jlimit (0.25f, 4.0f, std::pow (2.0f, (outMidi - inMidi) / 12.0f));

        lastPeriod = res.periodSamples;
        wasVoiced = true;

        meter.inputMidi.store (inMidi, std::memory_order_relaxed);
        meter.outputMidi.store (outMidi, std::memory_order_relaxed);
        meter.inputHz.store (res.frequencyHz, std::memory_order_relaxed);
        meter.cents.store ((outMidi - inMidi) * 100.0f, std::memory_order_relaxed);
        meter.voiced.store (true, std::memory_order_relaxed);
    }
    else
    {
        wasVoiced = false;
        noteHeldSec = 0.0f;
        meter.voiced.store (false, std::memory_order_relaxed);
    }

    // Formant correction ON: formants stay put (PSOLA default) plus user offset.
    // OFF: formants follow the pitch shift (classic "chipmunk" character).
    const float gamma = formantCorrection ? formantRatio : formantRatio * ratio;
    shifter.pushControl (centre, res.voiced ? res.periodSamples : lastPeriod, res.voiced, ratio, gamma);
}

void ToneVocalAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn = jmin (getTotalNumInputChannels(), kMaxChannels);
    const int numOut = jmin (getTotalNumOutputChannels(), kMaxChannels);
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        if (ch >= numIn)
            buffer.clear (ch, 0, numSamples);

    if (numIn == 0 || numOut == 0 || analysisFrame.empty())
        return;

    updateBlockParameters();

    float* channels[kMaxChannels] {};
    for (int ch = 0; ch < jmax (numIn, numOut); ++ch)
        channels[ch] = buffer.getWritePointer (ch);

    float raw[kMaxChannels] {};
    float frame[kMaxChannels] {};
    float dryDelayed[kMaxChannels] {};
    const float invIn = 1.0f / (float) numIn;

    for (int i = 0; i < numSamples; ++i)
    {
        float mono = 0.0f;
        for (int ch = 0; ch < numIn; ++ch)
        {
            raw[ch] = channels[ch][i];
            mono += raw[ch];
        }
        mono *= invIn;

        const float gIn = inputGain.getNextValue();
        shifter.writeInput (mono * gIn);

        if (++hopCounter >= hopSize)
        {
            hopCounter = 0;
            runAnalysis();
        }

        const float wet = shifter.readOutput();
        const float mix = mixAmount.getNextValue();
        const float gOut = outputGain.getNextValue();
        const float byp = bypassAmount.getNextValue();

        for (int ch = 0; ch < numOut; ++ch)
        {
            dryDelayed[ch] = dryDelay[(size_t) ch].process (raw[jmin (ch, numIn - 1)]);
            const float dry = dryDelayed[ch] * gIn;
            frame[ch] = dry + (wet - dry) * mix;
        }

        enhancer.processFrame (frame, numOut, gOut);

        // Latency-matched bypass crossfade keeps Studio One's delay compensation valid.
        for (int ch = 0; ch < numOut; ++ch)
            channels[ch][i] = frame[ch] + (dryDelayed[ch] - frame[ch]) * byp;
    }
}

void ToneVocalAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ToneVocalAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ToneVocalAudioProcessor::createEditor()
{
    return new ToneVocalAudioProcessorEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ToneVocalAudioProcessor();
}
