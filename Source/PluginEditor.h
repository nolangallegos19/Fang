#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/FangLookAndFeel.h"
#include "UI/GrMeter.h"
#include "UI/HistoryDisplay.h"
#include "UI/Knob.h"

class FangAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FangAudioProcessorEditor (FangAudioProcessor&);
    ~FangAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setRatio (int index);

    FangAudioProcessor& fangProcessor;
    fang::FangLookAndFeel lnf; // declared before components so it outlives them

    fang::HistoryDisplay history;
    fang::GrMeter meter;

    fang::Knob inputKnob { "Input" }, outputKnob { "Output" };
    fang::Knob attackKnob { "Attack" }, releaseKnob { "Release" };
    fang::Knob flowKnob { "Flow" }, colourKnob { "Color" }, hpfKnob { "SC HPF" }, mixKnob { "Mix" };

    std::array<juce::TextButton, 5> ratioButtons;
    juce::TextButton listenButton { "LISTEN" };
    juce::ComboBox osBox;
    juce::Label osLabel;
    juce::TooltipWindow tooltips { this, 600 };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;

    juce::Rectangle<int> headerArea;
    struct Group { juce::String title; juce::Rectangle<int> bounds; };
    std::array<Group, 4> groups { { { "GAIN", {} }, { "TIMING", {} }, { "RATIO", {} }, { "VOCAL", {} } } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FangAudioProcessorEditor)
};
