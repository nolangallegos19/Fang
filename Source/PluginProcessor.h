#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "DSP/FetCompressor.h"
#include "DSP/MeterHistory.h"

namespace fang
{
namespace IDs
{
    inline const juce::String input        { "input" };
    inline const juce::String output       { "output" };
    inline const juce::String attack       { "attack" };
    inline const juce::String release      { "release" };
    inline const juce::String ratio        { "ratio" };
    inline const juce::String flow         { "flow" };
    inline const juce::String colour       { "colour" };
    inline const juce::String scHpf        { "scHpf" };
    inline const juce::String mix          { "mix" };
    inline const juce::String listen       { "listen" };
    inline const juce::String oversampling { "oversampling" };
}

inline const juce::StringArray& ratioNames()
{
    static const juce::StringArray names { "4:1", "8:1", "12:1", "20:1", "ALL" };
    return names;
}
} // namespace fang

//==============================================================================
class FangAudioProcessor final : public juce::AudioProcessor
{
public:
    FangAudioProcessor();
    ~FangAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Metering (read by the editor)
    fang::MeterHistory history;
    std::atomic<float> currentGrDb { 0.0f }, currentFlow { 0.5f };

private:
    void updateOversampling (bool force);
    void updateSettings();

    std::atomic<float>* inputParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* ratioParam = nullptr;
    std::atomic<float>* flowParam = nullptr;
    std::atomic<float>* colourParam = nullptr;
    std::atomic<float>* scHpfParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* listenParam = nullptr;
    std::atomic<float>* osParam = nullptr;

    fang::FetCompressor comp;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;

    // These run at the oversampled rate.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f };
    juce::SmoothedValue<float> mix { 1.0f };

    double baseSampleRate = 44100.0;
    double osSampleRate = 44100.0;
    int osIndex = -1;
    int maxBlockSize = 512;

    // Meter frame accumulation
    int frameLength = 480, frameCounter = 0;
    float frameIn = 0.0f, frameOut = 0.0f, frameGr = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FangAudioProcessor)
};
