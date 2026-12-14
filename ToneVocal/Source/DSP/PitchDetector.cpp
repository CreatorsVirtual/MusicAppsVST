#include "PitchDetector.h"

#include <algorithm>
#include <cmath>

namespace tv
{
void PitchDetector::prepare (double newSampleRate, int newWindowSize)
{
    sampleRate = newSampleRate;
    windowSize = juce::nextPowerOfTwo (juce::jmax (256, newWindowSize));
    halfWindow = windowSize / 2;

    const int order = (int) std::lround (std::log2 ((double) windowSize));
    fft = std::make_unique<juce::dsp::FFT> (order);

    fftA.assign ((size_t) windowSize * 2, 0.0f);
    fftX.assign ((size_t) windowSize * 2, 0.0f);
    cmndf.assign ((size_t) halfWindow + 1, 1.0f);
    prefix.assign ((size_t) windowSize + 1, 0.0);
}

void PitchDetector::setRange (float newLow, float newHigh) noexcept
{
    lowHz  = juce::jlimit (30.0f, 1000.0f, newLow);
    highHz = juce::jlimit (lowHz * 1.5f, 3000.0f, newHigh);
}

PitchDetector::Result PitchDetector::analyse (const float* frame) noexcept
{
    Result r;

    // Energy prefix sums: prefix[i] = sum_{j<i} x[j]^2
    prefix[0] = 0.0;
    for (int i = 0; i < windowSize; ++i)
        prefix[(size_t) i + 1] = prefix[(size_t) i] + (double) frame[i] * (double) frame[i];

    r.rms = (float) std::sqrt (prefix[(size_t) windowSize] / (double) windowSize);
    if (r.rms < gate)
        return r;

    // Cross term c(tau) = sum_{j<W/2} x[j] * x[j+tau] via FFT.
    // With an FFT of size W no circular wrap occurs for tau <= W/2.
    std::fill (fftA.begin(), fftA.end(), 0.0f);
    std::fill (fftX.begin(), fftX.end(), 0.0f);
    std::copy (frame, frame + halfWindow, fftA.begin());
    std::copy (frame, frame + windowSize, fftX.begin());

    fft->performRealOnlyForwardTransform (fftA.data());
    fft->performRealOnlyForwardTransform (fftX.data());

    for (int k = 0; k < windowSize; ++k)
    {
        const float ar = fftA[(size_t) (2 * k)], ai = fftA[(size_t) (2 * k + 1)];
        const float xr = fftX[(size_t) (2 * k)], xi = fftX[(size_t) (2 * k + 1)];
        fftX[(size_t) (2 * k)]     = ar * xr + ai * xi; // conj(A) * X
        fftX[(size_t) (2 * k + 1)] = ar * xi - ai * xr;
    }

    fft->performRealOnlyInverseTransform (fftX.data());

    // Self-calibrate the inverse-FFT scaling: c(0) is known exactly.
    const double c0Exact = prefix[(size_t) halfWindow];
    const double c0Fft   = (double) fftX[0];
    if (std::abs (c0Fft) < 1.0e-12)
        return r;
    const double scale = c0Exact / c0Fft;

    // Difference function and cumulative mean normalised difference (CMNDF)
    const double e1 = prefix[(size_t) halfWindow];
    double running = 0.0;
    cmndf[0] = 1.0f;

    for (int tau = 1; tau <= halfWindow; ++tau)
    {
        const double e2 = prefix[(size_t) (tau + halfWindow)] - prefix[(size_t) tau];
        const double d  = std::max (0.0, e1 + e2 - 2.0 * scale * (double) fftX[(size_t) tau]);
        running += d;
        cmndf[(size_t) tau] = running > 0.0 ? (float) (d * (double) tau / running) : 1.0f;
    }

    const int tauMin = juce::jmax (2, (int) std::floor (sampleRate / (double) highHz));
    const int tauMax = juce::jmin (halfWindow - 1, (int) std::ceil (sampleRate / (double) lowHz));
    if (tauMin >= tauMax)
        return r;

    // Absolute threshold: first dip below threshold, then descend to its local minimum.
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (cmndf[(size_t) tau] < threshold)
        {
            while (tau + 1 <= tauMax && cmndf[(size_t) tau + 1] < cmndf[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    }

    bool confident = true;
    if (best < 0)
    {
        best = tauMin;
        for (int tau = tauMin + 1; tau <= tauMax; ++tau)
            if (cmndf[(size_t) tau] < cmndf[(size_t) best])
                best = tau;
        confident = cmndf[(size_t) best] < 0.3f;
    }

    // Parabolic interpolation for sub-sample period
    float period = (float) best;
    if (best > 1 && best < halfWindow)
    {
        const float y0 = cmndf[(size_t) best - 1], y1 = cmndf[(size_t) best], y2 = cmndf[(size_t) best + 1];
        const float denom = y0 - 2.0f * y1 + y2;
        if (std::abs (denom) > 1.0e-9f)
            period += juce::jlimit (-1.0f, 1.0f, 0.5f * (y0 - y2) / denom);
    }

    r.periodSamples = period;
    r.frequencyHz   = (float) (sampleRate / (double) period);
    r.confidence    = juce::jlimit (0.0f, 1.0f, 1.0f - cmndf[(size_t) best]);
    r.voiced        = confident && r.frequencyHz >= lowHz * 0.97f && r.frequencyHz <= highHz * 1.03f;
    return r;
}
} // namespace tv
