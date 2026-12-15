#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace fang;

namespace
{
    juce::String dbToString (float db, int) { return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB"; }
    juce::String percentToString (float p, int) { return juce::String (juce::roundToInt (p)) + "%"; }

    juce::String attackToString (float ms, int)
    {
        return juce::String (juce::roundToInt (ms * 1000.0f)) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb5s"));
    }

    float stringToAttack (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        const float v = t.getFloatValue();
        return t.endsWith ("ms") ? v : v / 1000.0f; // plain numbers are microseconds
    }

    juce::String releaseToString (float ms, int)
    {
        if (ms >= 1000.0f)
            return juce::String (ms / 1000.0f, 2) + " s";
        return juce::String (juce::roundToInt (ms)) + " ms";
    }

    float stringToRelease (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        const float v = t.getFloatValue();
        return (t.endsWith ("s") && ! t.endsWith ("ms")) ? v * 1000.0f : v;
    }

    juce::String hpfToString (float hz, int)
    {
        if (hz <= 20.5f)
            return "Off";
        return juce::String (juce::roundToInt (hz)) + " Hz";
    }

    float stringToFloat (const juce::String& text)
    {
        if (text.trim().equalsIgnoreCase ("off"))
            return 20.0f;
        return text.trim().getFloatValue();
    }

    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float start, float end, float norm) { return start * std::pow (end / start, norm); },
                 [] (float start, float end, float value) { return std::log (value / start) / std::log (end / start); },
                 [] (float, float, float value) { return value; } };
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout FangAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto attr = [] (auto toString, auto fromString)
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction (toString)
                                              .withValueFromStringFunction (fromString);
    };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::input, 1 }, "Input",
                                                       NormalisableRange<float> (-12.0f, 36.0f, 0.01f), 0.0f,
                                                       attr (dbToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::output, 1 }, "Output",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
                                                       attr (dbToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::attack, 1 }, "Attack",
                                                       logRange (0.02f, 0.8f), 0.3f,
                                                       attr (attackToString, stringToAttack)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::release, 1 }, "Release",
                                                       logRange (50.0f, 1100.0f), 120.0f,
                                                       attr (releaseToString, stringToRelease)));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::ratio, 1 }, "Ratio", ratioNames(), 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::flow, 1 }, "Flow",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f,
                                                       attr (percentToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::colour, 1 }, "Color",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
                                                       attr (percentToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::scHpf, 1 }, "Sidechain HPF",
                                                       logRange (20.0f, 500.0f), 100.0f,
                                                       attr (hpfToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::mix, 1 }, "Mix",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                       attr (percentToString, stringToFloat)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::listen, 1 }, "Sidechain Listen", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::oversampling, 1 }, "Oversampling",
                                                        StringArray { "Off", "2x", "4x" }, 1));
    return layout;
}

//==============================================================================
FangAudioProcessor::FangAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FANG", createParameterLayout())
{
    inputParam   = apvts.getRawParameterValue (IDs::input);
    outputParam  = apvts.getRawParameterValue (IDs::output);
    attackParam  = apvts.getRawParameterValue (IDs::attack);
    releaseParam = apvts.getRawParameterValue (IDs::release);
    ratioParam   = apvts.getRawParameterValue (IDs::ratio);
    flowParam    = apvts.getRawParameterValue (IDs::flow);
    colourParam  = apvts.getRawParameterValue (IDs::colour);
    scHpfParam   = apvts.getRawParameterValue (IDs::scHpf);
    mixParam     = apvts.getRawParameterValue (IDs::mix);
    listenParam  = apvts.getRawParameterValue (IDs::listen);
    osParam      = apvts.getRawParameterValue (IDs::oversampling);
}

bool FangAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

//==============================================================================
void FangAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseSampleRate = sampleRate;
    maxBlockSize = juce::jmax (1, samplesPerBlock);

    for (size_t i = 0; i < oversamplers.size(); ++i)
    {
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversamplers[i]->initProcessing ((size_t) maxBlockSize);
    }

    updateOversampling (true);
}

void FangAudioProcessor::updateOversampling (bool force)
{
    const int newIndex = juce::jlimit (0, 2, (int) std::lround (osParam->load()));
    if (newIndex == osIndex && ! force)
        return;

    osIndex = newIndex;
    osSampleRate = baseSampleRate * (double) (1 << osIndex);
    oversamplers[(size_t) osIndex]->reset();

    updateSettings();
    comp.prepare (osSampleRate);

    inGain.reset (osSampleRate, 0.03);
    outGain.reset (osSampleRate, 0.03);
    mix.reset (osSampleRate, 0.03);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    mix.setCurrentAndTargetValue (mixParam->load() / 100.0f);

    frameLength = juce::jmax (1, juce::roundToInt (osSampleRate / 100.0));
    frameCounter = 0;
    frameIn = frameOut = 0.0f;
    frameGr = 0.0f;

    setLatencySamples (juce::roundToInt (oversamplers[(size_t) osIndex]->getLatencyInSamples()));
}

void FangAudioProcessor::updateSettings()
{
    FetCompressor::Settings s;
    s.attackMs   = attackParam->load();
    s.releaseMs  = releaseParam->load();
    s.ratio      = (Ratio) juce::jlimit (0, (int) Ratio::count - 1, (int) std::lround (ratioParam->load()));
    s.flowAmount = flowParam->load() / 100.0f;
    s.colour     = colourParam->load() / 100.0f;
    s.scHpfHz    = scHpfParam->load();
    comp.setSettings (s);
}

//==============================================================================
void FangAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples == 0)
        return;

    // Hosts are allowed to send blocks larger than promised; split them up.
    if (numSamples > maxBlockSize)
    {
        for (int start = 0; start < numSamples; start += maxBlockSize)
        {
            const int len = juce::jmin (maxBlockSize, numSamples - start);
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);
            juce::MidiBuffer dummy;
            processBlock (sub, dummy);
        }
        return;
    }

    const int numCh = juce::jmin (2, numOut);
    const bool stereo = numCh > 1;

    updateOversampling (false);
    updateSettings();

    inGain.setTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    mix.setTargetValue (mixParam->load() / 100.0f);
    const bool listen = listenParam->load() > 0.5f;

    juce::dsp::AudioBlock<float> block (buffer);
    auto io = block.getSubsetChannelBlock (0, (size_t) numCh);
    auto& os = *oversamplers[(size_t) osIndex];
    auto up = os.processSamplesUp (io);

    float* L = up.getChannelPointer (0);
    float* R = stereo ? up.getChannelPointer (1) : nullptr;
    const int n = (int) up.getNumSamples();

    for (int s = 0; s < n; ++s)
    {
        const float dryL = L[s];
        const float dryR = stereo ? R[s] : dryL;

        const float gi = inGain.getNextValue();
        float l = dryL * gi, r = dryR * gi;
        frameIn = juce::jmax (frameIn, std::abs (l), std::abs (r));

        comp.process (l, r, stereo, listen);

        const float go = outGain.getNextValue();
        const float m = mix.getNextValue();
        float outL, outR;
        if (listen)
        {
            outL = l;
            outR = r;
        }
        else
        {
            // Dry is the untouched input; Output only scales the compressed signal,
            // so it sets the wet/dry balance for parallel compression.
            outL = dryL + m * (l * go - dryL);
            outR = dryR + m * (r * go - dryR);
        }

        L[s] = outL;
        if (stereo)
            R[s] = outR;

        frameOut = juce::jmax (frameOut, std::abs (outL), std::abs (outR));
        frameGr = juce::jmin (frameGr, comp.getGainReductionDb());

        if (++frameCounter >= frameLength)
        {
            MeterFrame f;
            f.inDb = juce::Decibels::gainToDecibels (frameIn, -100.0f);
            f.outDb = juce::Decibels::gainToDecibels (frameOut, -100.0f);
            f.grDb = frameGr;
            f.flow = comp.getFlow();
            history.push (f);
            frameCounter = 0;
            frameIn = frameOut = 0.0f;
            frameGr = 0.0f;
        }
    }

    os.processSamplesDown (io);

    currentGrDb.store (comp.getGainReductionDb());
    currentFlow.store (comp.getFlow());
}

//==============================================================================
void FangAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FangAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* FangAudioProcessor::createEditor()
{
    return new FangAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FangAudioProcessor();
}
