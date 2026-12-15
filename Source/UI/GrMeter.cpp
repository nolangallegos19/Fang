#include "GrMeter.h"
#include "FangLookAndFeel.h"

namespace fang
{

GrMeter::GrMeter (FangAudioProcessor& p) : processor (p)
{
    setTooltip ("Gain reduction. Click to reset the peak readout.");
    startTimerHz (60);
}

GrMeter::~GrMeter() { stopTimer(); }

void GrMeter::timerCallback()
{
    const float target = -processor.currentGrDb.load();

    // Needle ballistics: quick rise, about 300 ms fall.
    if (target > needleDb)
        needleDb += 0.6f * (target - needleDb);
    else
        needleDb += 0.09f * (target - needleDb);

    if (target > peakDb)
    {
        peakDb = target;
        peakHoldTicks = 120;
    }
    else if (peakHoldTicks > 0 && --peakHoldTicks == 0)
        peakDb = target;

    repaint();
}

float GrMeter::grToNorm (float grDb)
{
    // Square-root scale: spreads out the 0-6 dB region where vocals usually sit.
    return std::sqrt (juce::jlimit (0.0f, 20.0f, grDb) / 20.0f);
}

void GrMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (Colours::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    auto area = bounds.reduced (12.0f, 8.0f);
    auto header = area.removeFromTop (22.0f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (Colours::textDim);
    g.drawText ("GAIN REDUCTION", header, juce::Justification::centredLeft);


    // Meter face: an arc over a pivot that sits at the bottom of the face.
    const float startA = juce::degreesToRadians (-70.0f), endA = juce::degreesToRadians (70.0f);
    auto face = area.reduced (0.0f, 4.0f);
    const float readoutH = 48.0f;
    const float radius = juce::jmin (face.getWidth() * 0.5f / (std::sin (endA) * 1.1f), (face.getHeight() - readoutH) / 1.06f);
    const float top = face.getY() + (face.getHeight() - (radius * 1.06f + readoutH)) * 0.5f;
    const juce::Point<float> pivot { face.getCentreX(), top + radius * 1.06f };
    auto readout = juce::Rectangle<float> (face.getX(), pivot.y + 4.0f, face.getWidth(), readoutH - 4.0f);

    auto angleFor = [&] (float gr) { return startA + grToNorm (gr) * (endA - startA); };

    // Scale arc
    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, radius * 0.9f, radius * 0.9f, 0.0f, startA, endA, true);
    g.setColour (Colours::outline.brighter (0.2f));
    g.strokePath (arc, juce::PathStrokeType (2.0f));

    // Danger zone past 10 dB
    juce::Path hot;
    hot.addCentredArc (pivot.x, pivot.y, radius * 0.9f, radius * 0.9f, 0.0f, angleFor (10.0f), endA, true);
    g.setColour (Colours::danger.withAlpha (0.7f));
    g.strokePath (hot, juce::PathStrokeType (3.0f));

    // Ticks and labels
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    for (float db : { 0.0f, 1.0f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f, 15.0f, 20.0f })
    {
        const float a = angleFor (db);
        const auto p0 = pivot.getPointOnCircumference (radius * 0.9f, a);
        const auto p1 = pivot.getPointOnCircumference (radius * 0.83f, a);
        g.setColour (Colours::textDim);
        g.drawLine ({ p0, p1 }, 1.5f);

        const auto lp = pivot.getPointOnCircumference (radius * 0.99f, a);
        g.setColour (db >= 10.0f ? Colours::danger : Colours::textDim);
        g.drawText (db < 0.5f ? "0" : "-" + juce::String ((int) db),
                    juce::Rectangle<float> (28.0f, 14.0f).withCentre (lp), juce::Justification::centred);
    }

    // Minor ticks
    for (int half = 1; half < 40; ++half)
    {
        if (half > 10 && half % 2 != 0)
            continue;
        const float db = (float) half * 0.5f;
        const float a = angleFor (db);
        g.setColour (Colours::outline.brighter (0.3f));
        g.drawLine ({ pivot.getPointOnCircumference (radius * 0.9f, a), pivot.getPointOnCircumference (radius * 0.87f, a) }, 1.0f);
    }

    // Peak marker
    if (peakDb > 0.1f)
    {
        const float a = angleFor (peakDb);
        g.setColour (Colours::gr.withAlpha (0.6f));
        g.drawLine ({ pivot.getPointOnCircumference (radius * 0.92f, a), pivot.getPointOnCircumference (radius * 0.80f, a) }, 2.5f);
    }

    // Needle and hub
    {
        const float a = angleFor (needleDb);
        const auto tip = pivot.getPointOnCircumference (radius * 0.86f, a);
        const auto base = pivot.getPointOnCircumference (radius * 0.08f, a);
        g.setColour (Colours::gr.withAlpha (0.22f));
        g.drawLine ({ base, tip }, 6.0f);
        g.setColour (Colours::gr);
        g.drawLine ({ base, tip }, 2.2f);

        const float hubR = juce::jmax (6.0f, radius * 0.07f);
        juce::Path hub;
        hub.addPieSegment (juce::Rectangle<float> (hubR * 2.0f, hubR * 2.0f).withCentre (pivot),
                           juce::degreesToRadians (-90.0f), juce::degreesToRadians (90.0f), 0.0f);
        g.setColour (Colours::panelLight.brighter (0.2f));
        g.fillPath (hub);
    }

    // Readout
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    const float shown = needleDb < 0.05f ? 0.0f : -needleDb;
    g.drawText (juce::String (shown, 1), readout.removeFromTop (26.0f), juce::Justification::centred);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText ("dB   peak " + juce::String (-peakDb, 1), readout, juce::Justification::centred);
}

} // namespace fang
