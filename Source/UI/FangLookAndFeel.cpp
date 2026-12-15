#include "FangLookAndFeel.h"

namespace fang
{

FangLookAndFeel::FangLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
    setColour (juce::Label::textColourId, Colours::text);
    setColour (juce::Slider::textBoxTextColourId, Colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Colours::accent.withAlpha (0.4f));
    setColour (juce::Slider::rotarySliderFillColourId, Colours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, Colours::outline);
    setColour (juce::TextButton::buttonColourId, Colours::panelLight);
    setColour (juce::TextButton::buttonOnColourId, Colours::accent);
    setColour (juce::TextButton::textColourOffId, Colours::textDim);
    setColour (juce::TextButton::textColourOnId, Colours::background);
    setColour (juce::ComboBox::backgroundColourId, Colours::panelLight);
    setColour (juce::ComboBox::outlineColourId, Colours::outline);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::arrowColourId, Colours::textDim);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, Colours::text);
    setColour (juce::ToggleButton::textColourId, Colours::textDim);
    setColour (juce::ToggleButton::tickColourId, Colours::accent);
    setColour (juce::TextEditor::backgroundColourId, Colours::panel);
    setColour (juce::TextEditor::textColourId, Colours::text);
    setColour (juce::TextEditor::highlightColourId, Colours::accent.withAlpha (0.4f));
    setColour (juce::CaretComponent::caretColourId, Colours::accent);
}

void FangLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float startAngle, float endAngle,
                                        juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcRadius = radius - 3.0f;
    const float lineW = juce::jmax (2.5f, radius * 0.11f);
    const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool enabled = slider.isEnabled();

    // Track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::outline);
    g.strokePath (track, { lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    // Value arc (bipolar sliders fill from the centre)
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float zeroPos = bipolar ? (float) slider.valueToProportionOfLength (0.0) : 0.0f;
    const float a0 = startAngle + zeroPos * (endAngle - startAngle);
    const float a1 = startAngle + sliderPos * (endAngle - startAngle);

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
    g.setColour (enabled ? fill : fill.withSaturation (0.0f).withAlpha (0.4f));
    g.strokePath (value, { lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    // Knob body
    const float bodyR = arcRadius - lineW * 1.6f;
    juce::ColourGradient grad (Colours::panelLight.brighter (0.15f), centre.x, centre.y - bodyR,
                               Colours::panel, centre.x, centre.y + bodyR, false);
    g.setGradientFill (grad);
    g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre), 1.0f);

    // Pointer
    const auto tip = centre.getPointOnCircumference (bodyR * 0.85f, a1);
    const auto base = centre.getPointOnCircumference (bodyR * 0.35f, a1);
    g.setColour (enabled ? Colours::text : Colours::textDim);
    g.drawLine ({ base, tip }, juce::jmax (2.0f, lineW * 0.7f));
}

void FangLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                            bool isMouseOverButton, bool isButtonDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    auto base = on ? button.findColour (juce::TextButton::buttonOnColourId)
                   : button.findColour (juce::TextButton::buttonColourId);

    if (isButtonDown)
        base = base.darker (0.2f);
    else if (isMouseOverButton)
        base = base.brighter (0.12f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 4.0f);

    if (! on)
    {
        g.setColour (Colours::outline);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }
}

void FangLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour (button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                            : juce::TextButton::textColourOffId)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (2), juce::Justification::centred, 1);
}

void FangLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool isMouseOverButton, bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const float h = juce::jmin (16.0f, bounds.getHeight() - 4.0f);
    const auto pill = juce::Rectangle<float> (h * 1.8f, h).withCentre ({ bounds.getX() + h * 0.9f + 2.0f, bounds.getCentreY() });
    const bool on = button.getToggleState();

    g.setColour (on ? Colours::accent : Colours::outline.brighter (isMouseOverButton ? 0.2f : 0.0f));
    g.fillRoundedRectangle (pill, h * 0.5f);

    const float knobD = h - 4.0f;
    const float knobX = on ? pill.getRight() - knobD - 2.0f : pill.getX() + 2.0f;
    g.setColour (on ? Colours::background : Colours::textDim);
    g.fillEllipse (knobX, pill.getY() + 2.0f, knobD, knobD);

    g.setColour (on ? Colours::text : Colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (button.getButtonText(), bounds.withLeft (pill.getRight() + 6.0f), juce::Justification::centredLeft);
}

void FangLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                    int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 12.0f, cy = (float) height * 0.5f;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.0f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

juce::Font FangLookAndFeel::getComboBoxFont (juce::ComboBox&)            { return juce::FontOptions (13.0f); }
juce::Font FangLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return juce::FontOptions (juce::jmin (13.0f, (float) h * 0.55f), juce::Font::bold); }
juce::Font FangLookAndFeel::getLabelFont (juce::Label& l)                { return l.getFont(); }

void FangLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

} // namespace fang
