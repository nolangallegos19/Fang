#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fang
{

namespace Colours
{
    inline const juce::Colour background   { 0xff0d0e12 };
    inline const juce::Colour panel        { 0xff15171d };
    inline const juce::Colour panelLight   { 0xff1f222a };
    inline const juce::Colour outline      { 0xff2a2e38 };
    inline const juce::Colour text         { 0xffe6e8ee };
    inline const juce::Colour textDim      { 0xff8a90a0 };
    inline const juce::Colour accent       { 0xffc4f53d }; // venom green
    inline const juce::Colour gr           { 0xffc4f53d }; // gain reduction
    inline const juce::Colour danger       { 0xffff5a5f }; // ALL mode
    inline const juce::Colour rap          { 0xffff8a3d }; // dense / choppy
    inline const juce::Colour sing         { 0xff59b8ff }; // sustained / melodic

    /** 0 = sing colour, 1 = rap colour. */
    inline juce::Colour flow (float f) { return sing.interpolatedWith (rap, juce::jlimit (0.0f, 1.0f, f)); }
}

class FangLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    FangLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOverButton, bool isButtonDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isMouseOverButton, bool isButtonDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

} // namespace fang
