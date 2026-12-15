#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace fang
{

/** Needle gain-reduction meter with a peak-hold readout. */
class GrMeter final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit GrMeter (FangAudioProcessor&);
    ~GrMeter() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { peakDb = 0.0f; repaint(); }

private:
    void timerCallback() override;
    static float grToNorm (float grDb); // 0 dB -> 0, 20 dB -> 1 (compressed scale)

    FangAudioProcessor& processor;
    float needleDb = 0.0f; // positive dB of reduction
    float peakDb = 0.0f;
    int peakHoldTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrMeter)
};

} // namespace fang
