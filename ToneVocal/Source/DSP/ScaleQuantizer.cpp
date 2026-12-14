#include "ScaleQuantizer.h"

#include <cmath>
#include <initializer_list>

namespace tv
{
namespace
{
    constexpr uint16_t intervals (std::initializer_list<int> steps)
    {
        uint16_t m = 0;
        for (int s : steps) m = (uint16_t) (m | (1u << s));
        return m;
    }

    constexpr uint16_t kScaleIntervals[] = {
        0x0FFF,                              // Chromatic
        intervals ({ 0, 2, 4, 5, 7, 9, 11 }), // Major
        intervals ({ 0, 2, 3, 5, 7, 8, 10 }), // Natural minor
        intervals ({ 0, 2, 3, 5, 7, 8, 11 }), // Harmonic minor
        intervals ({ 0, 2, 4, 7, 9 }),        // Major pentatonic
        intervals ({ 0, 3, 5, 7, 10 }),       // Minor pentatonic
        intervals ({ 0, 3, 5, 6, 7, 10 }),    // Blues
    };

    inline int pcOf (int midi) noexcept { return ((midi % 12) + 12) % 12; }
}

uint16_t ScaleQuantizer::buildMask (int root, ScaleType type, uint16_t customMask) noexcept
{
    if (type == ScaleType::Custom)
        return (uint16_t) (customMask & 0x0FFF);

    const int idx = (int) type;
    const uint16_t rel = (idx >= 0 && idx < (int) ScaleType::Custom) ? kScaleIntervals[idx] : 0x0FFF;
    root = pcOf (root);

    uint16_t mask = 0;
    for (int i = 0; i < 12; ++i)
        if (rel & (1u << i))
            mask = (uint16_t) (mask | (1u << ((i + root) % 12)));
    return mask;
}

ScaleQuantizer::Result ScaleQuantizer::quantize (float inputMidi, float previousTarget) const noexcept
{
    Result r;
    r.inputMidi = inputMidi;

    const int nearest = (int) std::lround (inputMidi);
    const int nearestPc = pcOf (nearest);

    if ((bypassMask & (1u << nearestPc)) != 0 || scaleMask == 0)
    {
        r.targetMidi = inputMidi;
        r.targetHz = midiToHz (inputMidi);
        r.pitchClass = nearestPc;
        r.bypassed = (bypassMask & (1u << nearestPc)) != 0;
        r.valid = r.bypassed;
        return r;
    }

    int best = nearest;
    float bestDist = 1.0e9f;
    for (int n = nearest - 6; n <= nearest + 6; ++n)
    {
        if ((scaleMask & (1u << pcOf (n))) == 0) continue;
        const float d = std::abs ((float) n - inputMidi);
        if (d < bestDist) { bestDist = d; best = n; }
    }

    // Hysteresis: hold the previous note while the singer sits between two notes.
    if (previousTarget > 0.0f)
    {
        const int prev = (int) std::lround (previousTarget);
        if (prev != best && (scaleMask & (1u << pcOf (prev))) != 0)
        {
            const float dPrev = std::abs ((float) prev - inputMidi);
            if (dPrev < 1.0f && dPrev < bestDist + hysteresis)
                best = prev;
        }
    }

    r.targetMidi = (float) best;
    r.targetHz = midiToHz (r.targetMidi);
    r.offsetSemitones = r.targetMidi - inputMidi;
    r.pitchClass = pcOf (best);
    r.valid = true;
    return r;
}

float ScaleQuantizer::midiToHz (float midi) noexcept { return 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f); }
float ScaleQuantizer::hzToMidi (float hz) noexcept   { return hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : 0.0f; }

const char* ScaleQuantizer::noteName (int pc) noexcept
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[pcOf (pc)];
}
} // namespace tv
