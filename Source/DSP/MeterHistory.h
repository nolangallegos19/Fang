#pragma once

#include <array>
#include <juce_core/juce_core.h>

namespace fang
{

/** One slice of metering, about 10 ms of audio. Levels are in dBFS, GR in dB (<= 0). */
struct MeterFrame
{
    float inDb = -100.0f;  // after Input gain (what the detector sees)
    float outDb = -100.0f;
    float grDb = 0.0f;     // deepest gain reduction in the slice
    float flow = 0.5f;     // 0 = sustained / sung, 1 = dense / rap
};

/** Lock-free single-producer / single-consumer queue of meter frames. */
class MeterHistory
{
public:
    void push (const MeterFrame& f)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0)
            frames[(size_t) s1] = f;
        else if (n2 > 0)
            frames[(size_t) s2] = f;
        fifo.finishedWrite (n1 + n2);
    }

    template <typename Fn>
    void popAll (Fn&& fn)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) fn (frames[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) fn (frames[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);
    }

private:
    static constexpr int capacity = 2048;
    juce::AbstractFifo fifo { capacity };
    std::array<MeterFrame, capacity> frames {};
};

} // namespace fang
