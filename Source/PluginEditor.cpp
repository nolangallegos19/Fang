#include "PluginEditor.h"

using namespace fang;

FangAudioProcessorEditor::FangAudioProcessorEditor (FangAudioProcessor& p)
    : AudioProcessorEditor (&p), fangProcessor (p), history (p), meter (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (history);
    addAndMakeVisible (meter);

    struct KnobSpec { Knob* knob; const juce::String* id; const char* tip; };
    const KnobSpec specs[] = {
        { &inputKnob,   &IDs::input,   "Drives the signal into the fixed threshold. More input = more compression and more grit." },
        { &outputKnob,  &IDs::output,  "Level of the compressed signal. With Mix below 100%, this also sets how loud the compressed side is against the dry." },
        { &attackKnob,  &IDs::attack,  "How fast it grabs, from 20 to 800 microseconds. Slower lets more of each word's consonant through." },
        { &releaseKnob, &IDs::release, "Base recovery time. Flow shortens it on rap and lengthens it on sung notes." },
        { &flowKnob,    &IDs::flow,    "Adaptive release. Fang listens for choppy, dense delivery (rap) vs held notes (singing). Higher = it reacts more: faster release on bars, smoother release on melodies. 0% = plain fixed release." },
        { &colourKnob,  &IDs::colour,  "FET grit: harmonics that grow as the compressor works harder." },
        { &hpfKnob,     &IDs::scHpf,   "High-pass on the detector only, so low-end rumble and plosives don't trigger extra compression. The audio itself isn't filtered." },
        { &mixKnob,     &IDs::mix,     "Blend with the dry signal for parallel compression." },
    };

    for (const auto& s : specs)
    {
        s.knob->setColour (Colours::accent);
        s.knob->attach (p.apvts, *s.id);
        s.knob->slider.setTooltip (s.tip);
        addAndMakeVisible (*s.knob);
    }

    for (int i = 0; i < (int) ratioButtons.size(); ++i)
    {
        auto& b = ratioButtons[(size_t) i];
        b.setButtonText (ratioNames()[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i] { setRatio (i); };
        if (i == 4)
        {
            b.setColour (juce::TextButton::buttonOnColourId, Colours::danger);
            b.setTooltip ("All buttons: over-compresses past the threshold, adds grit and pump. Aggressive.");
        }
        addAndMakeVisible (b);
    }

    listenButton.setClickingTogglesState (true);
    listenButton.setTooltip ("Hear what the detector hears (the sidechain after the HPF)");
    addAndMakeVisible (listenButton);
    listenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, IDs::listen, listenButton);

    osBox.addItemList ({ "Off", "2x", "4x" }, 1);
    osBox.setTooltip ("Oversampling keeps the FET grit and fast attack clean of aliasing. Adds a little latency.");
    addAndMakeVisible (osBox);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, IDs::oversampling, osBox);

    osLabel.setText ("OVERSAMPLING", juce::dontSendNotification);
    osLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    osLabel.setColour (juce::Label::textColourId, Colours::textDim);
    osLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (osLabel);

    setResizable (true, true);
    setResizeLimits (860, 560, 1700, 1100);
    setSize (980, 620);

    timerCallback();
    startTimerHz (20);
}

FangAudioProcessorEditor::~FangAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FangAudioProcessorEditor::setRatio (int index)
{
    if (auto* prm = fangProcessor.apvts.getParameter (IDs::ratio))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
    timerCallback();
}

void FangAudioProcessorEditor::timerCallback()
{
    const int ratio = juce::roundToInt (fangProcessor.apvts.getRawParameterValue (IDs::ratio)->load());
    for (int i = 0; i < (int) ratioButtons.size(); ++i)
        ratioButtons[(size_t) i].setToggleState (i == ratio, juce::dontSendNotification);

    flowKnob.setColour (Colours::flow (fangProcessor.currentFlow.load()));
}

void FangAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);

    // Header
    auto h = headerArea.toFloat();
    g.setColour (Colours::accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("FANG", h.removeFromLeft (76.0f), juce::Justification::centredLeft);

    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("FET COMPRESSOR", h.removeFromLeft (200.0f), juce::Justification::centredLeft);

    for (const auto& grp : groups)
    {
        const auto r = grp.bounds.toFloat();
        g.setColour (Colours::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Colours::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (grp.title, grp.bounds.reduced (14, 8).removeFromTop (20), juce::Justification::centredLeft);
    }
}

void FangAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    headerArea = r.removeFromTop (36);
    {
        auto h = headerArea;
        osBox.setBounds (h.removeFromRight (80).withSizeKeepingCentre (80, 26));
        osLabel.setBounds (h.removeFromRight (110));
    }

    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (juce::jlimit (200, 260, getHeight() / 3));
    r.removeFromBottom (12);

    meter.setBounds (r.removeFromRight (juce::jlimit (240, 360, r.getWidth() / 3)));
    r.removeFromRight (12);
    history.setBounds (r);

    // Bottom: GAIN (2 knobs) | TIMING (2 knobs) | RATIO (buttons) | VOCAL (4 knobs)
    const int gap = 12;
    const int ratioW = 92;
    const int knobW = (bottom.getWidth() - ratioW - gap * 3 - 6 * 8) / 8;

    auto place = [&] (int idx, int width)
    {
        groups[(size_t) idx].bounds = bottom.removeFromLeft (width);
        bottom.removeFromLeft (gap);
        auto inner = groups[(size_t) idx].bounds.reduced (6, 8);
        inner.removeFromTop (26);
        return inner;
    };

    auto layoutKnobs = [&] (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs)
    {
        const int w = area.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
            k->setBounds (area.removeFromLeft (w).reduced (2, 0));
    };

    layoutKnobs (place (0, knobW * 2 + 12), { &inputKnob, &outputKnob });
    layoutKnobs (place (1, knobW * 2 + 12), { &attackKnob, &releaseKnob });

    {
        auto area = place (2, ratioW).reduced (8, 0);
        const int bh = juce::jmin (30, (area.getHeight() - 4 * 5) / 5);
        for (auto& b : ratioButtons)
        {
            b.setBounds (area.removeFromTop (bh));
            area.removeFromTop (5);
        }
    }

    {
        groups[3].bounds = bottom;
        auto inner = bottom.reduced (6, 8);
        auto top = inner.removeFromTop (26);
        listenButton.setBounds (top.removeFromRight (70).withSizeKeepingCentre (64, 22).translated (-6, 0));
        layoutKnobs (inner, { &flowKnob, &colourKnob, &hpfKnob, &mixKnob });
    }
}
