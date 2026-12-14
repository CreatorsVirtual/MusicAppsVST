#include "PitchShifter.h"

#include <algorithm>
#include <cmath>

namespace tv
{
void PitchShifter::prepare (double newSampleRate, int windowSize)
{
    sampleRate = newSampleRate;
    latency = juce::jmax (256, windowSize);

    int size = 1;
    while (size < latency * 4) size <<= 1;
    ringSize = size;
    ringMask = (int64_t) size - 1;

    inRing.assign ((size_t) size, 0.0f);
    acc.assign ((size_t) size, 0.0f);
    wsum.assign ((size_t) size, 0.0f);

    winTable.resize ((size_t) kWinTableSize + 2);
    for (int i = 0; i <= kWinTableSize + 1; ++i)
    {
        const double x = juce::jmin (1.0, (double) i / (double) kWinTableSize);
        winTable[(size_t) i] = (float) (0.5 * (1.0 + std::cos (juce::MathConstants<double>::pi * x)));
    }

    // Largest grain half-length that still fits the look-ahead at max formant stretch.
    hCap = std::floor ((float) latency / (1.0f + maxFormantRatio)) - 2.0f;
    unvoicedPeriod = (float) juce::jlimit (32.0, (double) hCap, sampleRate * 0.005);

    reset();
}

void PitchShifter::reset() noexcept
{
    std::fill (inRing.begin(), inRing.end(), 0.0f);
    std::fill (acc.begin(), acc.end(), 0.0f);
    std::fill (wsum.begin(), wsum.end(), 0.0f);
    controlHead = controlCount = 0;
    markHead = markCount = 0;
    writePos = latency;          // pretend `latency` zeros were already written
    lastMark = 0;
    nextSynth = (double) hCap + 1.0;
}

void PitchShifter::writeInput (float x) noexcept
{
    inRing[(size_t) (writePos & ringMask)] = x;
    ++writePos;
}

void PitchShifter::copyLatest (float* dest, int numSamples) const noexcept
{
    const int64_t start = writePos - numSamples;
    for (int i = 0; i < numSamples; ++i)
        dest[i] = inRing[(size_t) ((start + i) & ringMask)];
}

void PitchShifter::pushControl (int64_t centreTime, float periodSamples, bool voiced, float pitchRatio, float formantRatio) noexcept
{
    controls[(size_t) controlHead] = { centreTime, periodSamples, pitchRatio, formantRatio, voiced };
    controlHead = (controlHead + 1) % (int) controls.size();
    controlCount = juce::jmin (controlCount + 1, (int) controls.size());
}

PitchShifter::Control PitchShifter::lookup (double t) const noexcept
{
    if (controlCount == 0)
        return {};

    const int n = (int) controls.size();
    for (int i = 0; i < controlCount; ++i)
    {
        const Control& c0 = controls[(size_t) ((controlHead - 1 - i + n) % n)];
        if ((double) c0.time > t)
            continue;
        if (i == 0)
            return c0;

        const Control& c1 = controls[(size_t) ((controlHead - i + n) % n)];
        const double span = (double) (c1.time - c0.time);
        const float a = span > 0.0 ? (float) juce::jlimit (0.0, 1.0, (t - (double) c0.time) / span) : 0.0f;

        if (c0.voiced != c1.voiced)
            return a < 0.5f ? c0 : c1;

        Control r = c0;
        r.period  += (c1.period  - c0.period)  * a;
        r.ratio   += (c1.ratio   - c0.ratio)   * a;
        r.formant += (c1.formant - c0.formant) * a;
        return r;
    }
    return controls[(size_t) ((controlHead - controlCount + n) % n)];
}

void PitchShifter::generateAnalysisMarks() noexcept
{
    for (int guard = 0; guard < 64; ++guard)
    {
        const Control c = lookup ((double) lastMark);
        const bool voiced = c.voiced && c.period > 1.0f;
        const float p = voiced ? c.period : unvoicedPeriod;
        int64_t candidate = lastMark + (int64_t) std::lround (p);
        const int radius = voiced ? (int) (p * 0.25f) : 0;

        if (candidate + radius + 2 >= writePos)
            break;

        if (radius > 0)
        {
            int64_t best = candidate;
            float bestVal = -1.0e30f;
            for (int64_t pos = candidate - radius; pos <= candidate + radius; ++pos)
            {
                const float v = inRing[(size_t) (pos & ringMask)];
                if (v > bestVal) { bestVal = v; best = pos; }
            }
            candidate = std::max (best, lastMark + (int64_t) std::lround (p * 0.5f));
        }

        marks[(size_t) markHead] = candidate;
        markHead = (markHead + 1) % (int) marks.size();
        markCount = juce::jmin (markCount + 1, (int) marks.size());
        lastMark = candidate;
    }
}

bool PitchShifter::findNearestMark (double t, float maxDistance, double& markOut) const noexcept
{
    if (markCount == 0)
        return false;

    const int n = (int) marks.size();
    double bestDist = 1.0e30;
    double best = t;

    for (int i = 0; i < markCount; ++i)
    {
        const double m = (double) marks[(size_t) ((markHead - 1 - i + n) % n)];
        const double d = std::abs (m - t);
        if (d < bestDist) { bestDist = d; best = m; }
        if (m < t) break; // marks are monotonic: first one behind t ends the search
    }

    if (bestDist > (double) maxDistance)
        return false;
    markOut = best;
    return true;
}

float PitchShifter::window (float x) const noexcept
{
    const float pos = x * (float) kWinTableSize;
    const int i = (int) pos;
    const float f = pos - (float) i;
    return winTable[(size_t) i] + (winTable[(size_t) i + 1] - winTable[(size_t) i]) * f;
}

float PitchShifter::readInput (double pos) const noexcept
{
    const double fl = std::floor (pos);
    const auto i = (int64_t) fl;
    const float f = (float) (pos - fl);
    const float a = inRing[(size_t) (i & ringMask)];
    const float b = inRing[(size_t) ((i + 1) & ringMask)];
    return a + (b - a) * f;
}

void PitchShifter::synthesiseGrain (double ts, double ta, float halfLength, float gamma) noexcept
{
    const auto tsInt = (int64_t) std::floor (ts);
    const double frac = ts - (double) tsInt;
    const int hi = (int) std::ceil (halfLength);
    const double invH = 1.0 / (double) halfLength;

    for (int k = -hi; k <= hi + 1; ++k)
    {
        const double rel = (double) k - frac;
        const double ax = std::abs (rel) * invH;
        if (ax >= 1.0) continue;

        const float w = window ((float) ax);
        const float s = readInput (ta + rel * (double) gamma);
        const auto idx = (size_t) ((tsInt + k) & ringMask);
        acc[idx]  += w * s;
        wsum[idx] += w;
    }
}

float PitchShifter::readOutput() noexcept
{
    generateAnalysisMarks();

    const int64_t tOut = writePos - 1 - latency;

    while (nextSynth - (double) hCap <= (double) tOut)
    {
        const Control c = lookup (nextSynth);
        const bool voiced = c.voiced && c.period > 1.0f;
        const float pIn   = voiced ? c.period : unvoicedPeriod;
        const float ratio = voiced ? juce::jlimit (0.25f, 4.0f, c.ratio) : 1.0f;
        const float pOut  = pIn / ratio;
        const float gamma = juce::jlimit (minFormantRatio, maxFormantRatio, c.formant);

        double ta = nextSynth;
        if (voiced)
        {
            double m;
            if (findNearestMark (nextSynth, pIn, m))
                ta = m;
        }

        // Grain spans two periods of whichever is longer, so down-shifts leave no gaps.
        const double headroom = (double) (writePos - 2) - ta;
        const double tailroom = ta - (double) (writePos - ringSize + 2);
        const double h = std::min ({ (double) std::max (pIn, pOut), (double) hCap,
                                     headroom / (double) gamma, tailroom / (double) gamma });

        if (h >= 2.0)
            synthesiseGrain (nextSynth, ta, (float) h, gamma);

        nextSynth += (double) std::max (8.0f, pOut);
    }

    const auto idx = (size_t) (tOut & ringMask);
    const float w = wsum[idx];
    const float y = w > 1.0e-6f ? acc[idx] / std::max (w, 0.5f) : 0.0f;
    acc[idx] = 0.0f;
    wsum[idx] = 0.0f;
    return y;
}
} // namespace tv
