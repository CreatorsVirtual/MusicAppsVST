#pragma once

#include <cstddef>

#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
#include <vector>

namespace tv
{
/** Real-time TD-PSOLA pitch shifter with formant scaling.

    Timeline: every buffer is indexed by an absolute sample clock. Output time
    equals input time minus a fixed latency (= analysis window), which gives the
    synthesis stage enough look-ahead for full two-period grains.

    - Analysis marks are placed one period apart, snapped to the local waveform
      peak so grains are pitch-synchronous.
    - Synthesis marks are spaced by period / ratio. Each takes the nearest
      analysis grain, Hann-windowed, and overlap-adds it into an accumulator.
    - Formant ratio resamples the grain contents (throat length) independently
      of grain spacing (pitch). PSOLA keeps the spectral envelope by design,
      so formantRatio = 1 is natural formant preservation.

    All memory is allocated in prepare(); the per-sample path is allocation and lock free. */
class PitchShifter
{
public:
    static constexpr float minFormantRatio = 0.5f;
    static constexpr float maxFormantRatio = 1.5f;

    void prepare (double sampleRate, int windowSize);
    void reset() noexcept;

    void writeInput (float x) noexcept;
    void copyLatest (float* dest, int numSamples) const noexcept;

    /** Pitch information for the analysis frame centred at centreTime (absolute samples). */
    void pushControl (int64_t centreTime, float periodSamples, bool voiced, float pitchRatio, float formantRatio) noexcept;

    /** Call once per sample after writeInput(). Returns the shifted sample, latency-aligned. */
    float readOutput() noexcept;

    int64_t getWritePosition() const noexcept { return writePos; }
    int getLatencySamples() const noexcept    { return latency; }

private:
    struct Control
    {
        int64_t time = 0;
        float period = 0.0f, ratio = 1.0f, formant = 1.0f;
        bool voiced = false;
    };

    Control lookup (double t) const noexcept;
    void generateAnalysisMarks() noexcept;
    bool findNearestMark (double t, float maxDistance, double& markOut) const noexcept;
    void synthesiseGrain (double ts, double ta, float halfLength, float gamma) noexcept;
    float readInput (double pos) const noexcept;
    float window (float x) const noexcept;

    static constexpr int kWinTableSize = 1024;

    double sampleRate = 48000.0;
    int latency = 2048;
    int ringSize = 8192;
    int64_t ringMask = 8191;

    std::vector<float> inRing, acc, wsum, winTable;

    std::array<Control, 128> controls {};
    int controlHead = 0, controlCount = 0;

    std::array<int64_t, 1024> marks {};
    int markHead = 0, markCount = 0;

    int64_t writePos = 0;
    int64_t lastMark = 0;
    double nextSynth = 0.0;
    float hCap = 800.0f;
    float unvoicedPeriod = 240.0f;
};
} // namespace tv
