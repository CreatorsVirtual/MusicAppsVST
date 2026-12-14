#pragma once

#include <cstddef>

#include <array>

namespace tv
{
/** Transposed direct form II biquad with per-channel state (RBJ cookbook designs). */
struct Biquad
{
    static constexpr int maxChannels = 8;

    void setPeak (double fs, double f, double q, double gainDb) noexcept;
    void setHighShelf (double fs, double f, double gainDb) noexcept;
    void setHighPass (double fs, double f, double q) noexcept;
    void reset() noexcept { z1.fill (0.0f); z2.fill (0.0f); }

    inline float process (int ch, float x) noexcept
    {
        const float y = b0 * x + z1[(size_t) ch];
        z1[(size_t) ch] = b1 * x - a1 * y + z2[(size_t) ch];
        z2[(size_t) ch] = b2 * x - a2 * y;
        return y;
    }

private:
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept;
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<float, maxChannels> z1 {}, z2 {};
};

/** "Crisp, louder, punchier" vocal finisher:
    Clarity -> rising low cut + presence peak (3.2 kHz) + air shelf (10 kHz)
    Punch   -> linked feed-forward compressor with auto make-up
    Always  -> output gain, then a zero-latency peak limiter at -0.5 dBFS. */
class VocalEnhancer
{
public:
    static constexpr int maxChannels = Biquad::maxChannels;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setParameters (float clarity01, float punch01) noexcept;

    /** frame: one sample per channel. Processes in place. */
    void processFrame (float* frame, int numChannels, float outputGainLinear) noexcept;

private:
    double fs = 48000.0;
    float clarity = -1.0f, punch = -1.0f;

    Biquad lowCut, presence, air;

    float attackCoeff = 0, releaseCoeff = 0, env = 0;
    float thresholdDb = 0, ratio = 1, makeupDb = 0;

    float limGain = 1.0f, limRelease = 0;
    static constexpr float limCeiling = 0.944f; // -0.5 dBFS
};
} // namespace tv
