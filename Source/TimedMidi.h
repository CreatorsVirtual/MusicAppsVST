#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <chrono>
#include <vector>

namespace ma
{
/** Wall-clock time in milliseconds since the Unix epoch, sub-millisecond resolution.
    The same clock the page uses (performance.timeOrigin + performance.now()). */
inline double epochNowMs() noexcept
{
    using namespace std::chrono;
    return (double) duration_cast<microseconds> (system_clock::now().time_since_epoch()).count() / 1000.0;
}

struct TimedMidi
{
    double epochMs = 0.0;
    juce::uint8 bytes[3] {};
    juce::uint8 len = 0;
};

/** Single-producer / single-consumer queue of short MIDI messages. Lock-free, fixed size. */
class MidiFifo
{
public:
    explicit MidiFifo (int capacity) : fifo (capacity), data ((size_t) capacity) {}

    bool push (const TimedMidi& m) noexcept
    {
        const auto scope = fifo.write (1);
        if (scope.blockSize1 > 0)      { data[(size_t) scope.startIndex1] = m; return true; }
        if (scope.blockSize2 > 0)      { data[(size_t) scope.startIndex2] = m; return true; }
        return false;  // full: drop
    }

    template <typename Fn>
    int popAll (Fn&& fn) noexcept
    {
        const auto scope = fifo.read (fifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i) fn (data[(size_t) (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i) fn (data[(size_t) (scope.startIndex2 + i)]);
        return scope.blockSize1 + scope.blockSize2;
    }

    int getNumReady() const noexcept { return fifo.getNumReady(); }

private:
    juce::AbstractFifo fifo;
    std::vector<TimedMidi> data;
};
} // namespace ma
