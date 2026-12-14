#pragma once

#include <cstddef>

#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

namespace tv
{
/** YIN monophonic pitch detector.
    The difference function is computed through an FFT autocorrelation, so a
    2048-sample window costs three FFTs per analysis instead of O(N^2).
    analyse() performs no allocation and is safe on the audio thread. */
class PitchDetector
{
public:
    struct Result
    {
        float frequencyHz   = 0.0f;
        float periodSamples = 0.0f;
        float confidence    = 0.0f; // 1 - CMNDF minimum
        float rms           = 0.0f;
        bool  voiced        = false;
    };

    void prepare (double sampleRate, int windowSize);
    void setRange (float lowHz, float highHz) noexcept;
    void setThreshold (float newThreshold) noexcept { threshold = newThreshold; }
    void setGate (float linearRms) noexcept         { gate = linearRms; }

    /** frame: windowSize contiguous samples, oldest first. */
    Result analyse (const float* frame) noexcept;

    int getWindowSize() const noexcept { return windowSize; }

private:
    double sampleRate = 48000.0;
    int windowSize = 2048, halfWindow = 1024;

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> fftA, fftX, cmndf;
    std::vector<double> prefix;

    float lowHz = 70.0f, highHz = 1000.0f;
    float threshold = 0.15f;
    float gate = 0.0015f; // ~ -56 dBFS
};
} // namespace tv
