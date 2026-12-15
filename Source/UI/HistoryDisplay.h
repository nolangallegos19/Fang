#pragma once

#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace fang
{

/** Scrolling view of the last few seconds: input level against the threshold,
    gain reduction hanging from the top, output level, and a strip that shows
    whether Flow currently hears rap (orange) or singing (blue). */
class HistoryDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit HistoryDisplay (FangAudioProcessor&);
    ~HistoryDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    float dbToY (float db, juce::Rectangle<float> area) const;

    FangAudioProcessor& processor;
    std::vector<MeterFrame> frames; // ring buffer
    int writePos = 0;
    float shownFlow = 0.5f;

    static constexpr int numFrames = 600; // 6 seconds at 100 frames/s
    static constexpr float topDb = 6.0f, bottomDb = -54.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HistoryDisplay)
};

} // namespace fang
