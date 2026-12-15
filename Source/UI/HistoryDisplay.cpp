#include "HistoryDisplay.h"
#include "FangLookAndFeel.h"

namespace fang
{

HistoryDisplay::HistoryDisplay (FangAudioProcessor& p) : processor (p), frames ((size_t) numFrames)
{
    setOpaque (true);
    startTimerHz (60);
}

HistoryDisplay::~HistoryDisplay() { stopTimer(); }

void HistoryDisplay::timerCallback()
{
    bool any = false;
    processor.history.popAll ([this, &any] (const MeterFrame& f)
    {
        frames[(size_t) writePos] = f;
        writePos = (writePos + 1) % numFrames;
        any = true;
    });

    const float target = processor.currentFlow.load();
    shownFlow += 0.2f * (target - shownFlow);

    juce::ignoreUnused (any);
    repaint();
}

float HistoryDisplay::dbToY (float db, juce::Rectangle<float> area) const
{
    const float t = (juce::jlimit (bottomDb, topDb, db) - topDb) / (bottomDb - topDb);
    return area.getY() + t * area.getHeight();
}

void HistoryDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (bounds, 8.0f);

    auto area = bounds.reduced (1.0f);
    auto header = area.removeFromTop (30.0f).reduced (12.0f, 0.0f);
    auto strip = area.removeFromBottom (8.0f).reduced (12.0f, 0.0f).translated (0.0f, -4.0f);
    auto plot = area.reduced (12.0f, 4.0f);
    plot.removeFromRight (34.0f);
    strip = strip.withX (plot.getX()).withWidth (plot.getWidth());

    // Header: title + live flow state
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (Colours::textDim);
    g.drawText ("HISTORY", header, juce::Justification::centredLeft);

    {
        auto h = header;
        auto singR = h.removeFromRight (44.0f);
        auto bar = h.removeFromRight (90.0f).withSizeKeepingCentre (90.0f, 6.0f);
        auto rapR = h.removeFromRight (40.0f);

        g.setColour (Colours::rap.withAlpha (0.35f + 0.65f * shownFlow));
        g.drawText ("RAP", rapR, juce::Justification::centredRight);
        g.setColour (Colours::sing.withAlpha (0.35f + 0.65f * (1.0f - shownFlow)));
        g.drawText ("SING", singR, juce::Justification::centredLeft);

        bar = bar.reduced (6.0f, 0.0f);
        juce::ColourGradient grad (Colours::rap, bar.getX(), 0.0f, Colours::sing, bar.getRight(), 0.0f, false);
        g.setGradientFill (grad);
        g.setOpacity (0.35f);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setOpacity (1.0f);
        const float x = bar.getX() + (1.0f - shownFlow) * bar.getWidth();
        g.setColour (Colours::text);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ x, bar.getCentreY() }));
        g.setColour (Colours::flow (shownFlow));
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ x, bar.getCentreY() }));
    }

    // Grid
    g.setFont (juce::FontOptions (10.0f));
    for (float db : { 0.0f, -12.0f, -24.0f, -36.0f, -48.0f })
    {
        const float y = dbToY (db, plot);
        g.setColour (Colours::outline.withAlpha (0.6f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (Colours::textDim.withAlpha (0.7f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (plot.getRight() + 4.0f, y - 7.0f, 30.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    const float w = plot.getWidth();
    const float dx = w / (float) (numFrames - 1);
    auto frameAt = [this] (int i) -> const MeterFrame& { return frames[(size_t) ((writePos + i) % numFrames)]; };

    // Input level (after Input gain), as a filled shape
    {
        juce::Path p;
        p.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < numFrames; ++i)
            p.lineTo (plot.getX() + (float) i * dx, dbToY (frameAt (i).inDb, plot));
        juce::Path line (p);
        p.lineTo (plot.getRight(), plot.getBottom());
        p.closeSubPath();
        g.setColour (Colours::textDim.withAlpha (0.16f));
        g.fillPath (p);
        g.setColour (Colours::textDim.withAlpha (0.45f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // Output level line
    {
        juce::Path p;
        for (int i = 0; i < numFrames; ++i)
        {
            const juce::Point<float> pt { plot.getX() + (float) i * dx, dbToY (frameAt (i).outDb, plot) };
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (Colours::text.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (1.3f));
    }

    // Threshold
    {
        const float y = dbToY (FetCompressor::thresholdDb, plot);
        juce::Path dash;
        dash.startNewSubPath (plot.getX(), y);
        dash.lineTo (plot.getRight(), y);
        juce::Path dashed;
        const float pattern[] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, dash, pattern, 2);
        g.setColour (Colours::accent.withAlpha (0.5f));
        g.fillPath (dashed);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText ("THRESHOLD", juce::Rectangle<float> (plot.getX() + 4.0f, y - 14.0f, 80.0f, 12.0f),
                    juce::Justification::centredLeft);
    }

    // Gain reduction, hanging from the top (0 dB GR at the top edge, same dB scale)
    {
        const float scale = plot.getHeight() / (topDb - bottomDb);
        juce::Path fill, line;
        fill.startNewSubPath (plot.getX(), plot.getY());
        for (int i = 0; i < numFrames; ++i)
        {
            const float gr = juce::jlimit (0.0f, topDb - bottomDb, -frameAt (i).grDb);
            const juce::Point<float> pt { plot.getX() + (float) i * dx, plot.getY() + gr * scale };
            fill.lineTo (pt);
            if (i == 0) line.startNewSubPath (pt); else line.lineTo (pt);
        }
        fill.lineTo (plot.getRight(), plot.getY());
        fill.closeSubPath();

        g.setGradientFill (juce::ColourGradient (Colours::gr.withAlpha (0.35f), 0.0f, plot.getY(),
                                                 Colours::gr.withAlpha (0.08f), 0.0f, plot.getY() + plot.getHeight() * 0.5f, false));
        g.fillPath (fill);
        g.setColour (Colours::gr);
        g.strokePath (line, juce::PathStrokeType (1.6f));
    }

    // Flow strip
    for (int i = 0; i < numFrames; i += 2)
    {
        const auto& f = frameAt (i);
        const float x = strip.getX() + (float) i * (strip.getWidth() / (float) numFrames);
        g.setColour (f.inDb < -70.0f ? Colours::outline : Colours::flow (f.flow));
        g.fillRect (x, strip.getY(), strip.getWidth() / (float) numFrames * 2.0f + 0.5f, strip.getHeight());
    }

    g.setColour (Colours::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);
}

} // namespace fang
