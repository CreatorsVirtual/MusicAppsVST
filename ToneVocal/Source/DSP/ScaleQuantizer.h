#pragma once

#include <cstddef>

#include <cstdint>

namespace tv
{
enum class ScaleType : int
{
    Chromatic = 0,
    Major,
    NaturalMinor,
    HarmonicMinor,
    MajorPentatonic,
    MinorPentatonic,
    Blues,
    Custom,
    NumScales
};

/** Maps a detected MIDI pitch (fractional) to the nearest allowed scale note.
    Masks are absolute pitch classes, bit 0 = C ... bit 11 = B. */
class ScaleQuantizer
{
public:
    struct Result
    {
        float inputMidi       = 0.0f;
        float targetMidi      = 0.0f;
        float targetHz        = 0.0f;
        float offsetSemitones = 0.0f; // target - input
        int   pitchClass      = -1;
        bool  bypassed        = false; // input note is on a bypassed key: pass uncorrected
        bool  valid           = false;
    };

    static uint16_t buildMask (int root, ScaleType type, uint16_t customMask) noexcept;

    void setMasks (uint16_t scale, uint16_t bypass) noexcept { scaleMask = scale & 0x0FFF; bypassMask = bypass & 0x0FFF; }
    void setHysteresis (float semitones) noexcept             { hysteresis = semitones; }

    /** previousTarget <= 0 disables hysteresis. */
    Result quantize (float inputMidi, float previousTarget) const noexcept;

    static float midiToHz (float midi) noexcept;
    static float hzToMidi (float hz) noexcept;
    static const char* noteName (int pitchClass) noexcept;

private:
    uint16_t scaleMask  = 0x0FFF;
    uint16_t bypassMask = 0;
    float hysteresis = 0.15f;
};
} // namespace tv
