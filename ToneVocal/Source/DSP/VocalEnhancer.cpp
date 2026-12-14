#include "VocalEnhancer.h"

#include <algorithm>
#include <cmath>

namespace tv
{
namespace { constexpr double kTwoPi = 6.283185307179586; }

void Biquad::set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
{
    b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
    a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
}

void Biquad::setPeak (double fs, double f, double q, double gainDb) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = kTwoPi * f / fs, cs = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    set (1.0 + alpha * A, -2.0 * cs, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * cs, 1.0 - alpha / A);
}

void Biquad::setHighShelf (double fs, double f, double gainDb) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = kTwoPi * f / fs, cs = std::cos (w0);
    const double alpha = std::sin (w0) / std::sqrt (2.0); // shelf slope S = 1
    const double sA = 2.0 * std::sqrt (A) * alpha;
    set (A * ((A + 1) + (A - 1) * cs + sA),
         -2.0 * A * ((A - 1) + (A + 1) * cs),
         A * ((A + 1) + (A - 1) * cs - sA),
         (A + 1) - (A - 1) * cs + sA,
         2.0 * ((A - 1) - (A + 1) * cs),
         (A + 1) - (A - 1) * cs - sA);
}

void Biquad::setHighPass (double fs, double f, double q) noexcept
{
    const double w0 = kTwoPi * f / fs, cs = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    set ((1.0 + cs) * 0.5, -(1.0 + cs), (1.0 + cs) * 0.5, 1.0 + alpha, -2.0 * cs, 1.0 - alpha);
}

void VocalEnhancer::prepare (double sampleRate)
{
    fs = sampleRate;
    attackCoeff  = (float) std::exp (-1.0 / (0.005 * fs));
    releaseCoeff = (float) std::exp (-1.0 / (0.090 * fs));
    limRelease   = (float) std::exp (-1.0 / (0.080 * fs));
    clarity = punch = -1.0f; // force coefficient update
    setParameters (0.0f, 0.0f);
    reset();
}

void VocalEnhancer::reset() noexcept
{
    lowCut.reset(); presence.reset(); air.reset();
    env = 0.0f;
    limGain = 1.0f;
}

void VocalEnhancer::setParameters (float clarity01, float punch01) noexcept
{
    clarity01 = std::clamp (clarity01, 0.0f, 1.0f);
    punch01   = std::clamp (punch01, 0.0f, 1.0f);

    if (std::abs (clarity01 - clarity) > 1.0e-4f)
    {
        clarity = clarity01;
        lowCut.setHighPass (fs, 20.0 + 70.0 * clarity, 0.707);
        presence.setPeak (fs, 3200.0, 0.9, 5.0 * clarity);
        air.setHighShelf (fs, std::min (10000.0, fs * 0.42), 6.0 * clarity);
    }

    if (std::abs (punch01 - punch) > 1.0e-4f)
    {
        punch = punch01;
        thresholdDb = -6.0f - 18.0f * punch;
        ratio       = 1.0f + 5.0f * punch;
        makeupDb    = -thresholdDb * (1.0f - 1.0f / ratio) * 0.6f;
    }
}

void VocalEnhancer::processFrame (float* frame, int numChannels, float outputGainLinear) noexcept
{
    numChannels = std::min (numChannels, maxChannels);

    float peak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float x = frame[ch];
        x = lowCut.process (ch, x);
        x = presence.process (ch, x);
        x = air.process (ch, x);
        frame[ch] = x;
        peak = std::max (peak, std::abs (x));
    }

    // Linked compressor
    env = peak > env ? attackCoeff * env + (1.0f - attackCoeff) * peak
                     : releaseCoeff * env + (1.0f - releaseCoeff) * peak;
    const float envDb = 20.0f * std::log10 (std::max (env, 1.0e-6f));
    float gainDb = makeupDb;
    if (envDb > thresholdDb)
        gainDb += (thresholdDb + (envDb - thresholdDb) / ratio) - envDb;
    const float compGain = std::pow (10.0f, gainDb / 20.0f) * outputGainLinear;

    // Zero-latency peak limiter: instant attack, smooth release
    float outPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        frame[ch] *= compGain;
        outPeak = std::max (outPeak, std::abs (frame[ch]));
    }
    const float target = outPeak > limCeiling ? limCeiling / outPeak : 1.0f;
    limGain = target < limGain ? target : limRelease * limGain + (1.0f - limRelease) * target;

    for (int ch = 0; ch < numChannels; ++ch)
        frame[ch] *= limGain;
}
} // namespace tv
