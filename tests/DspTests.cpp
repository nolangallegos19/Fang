// Offline checks for the Fang DSP. Build with -DFANG_BUILD_TESTS=ON.
#include "PluginProcessor.h"
#include <cstdio>
#include <functional>

using namespace fang;

static void setParam (FangAudioProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

/** Runs `seconds` of a generated signal through the processor.
    Returns output/input RMS ratio in dB over the second half. */
static float run (FangAudioProcessor& p, double sr, double seconds, const std::function<float (double)>& gen,
                  bool& finite, float& peak, float* avgFlow = nullptr, float* avgGr = nullptr)
{
    const int block = 512;
    const int blocks = (int) (seconds * sr / block);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    double inSq = 0.0, outSq = 0.0, flowSum = 0.0, grSum = 0.0;
    int counted = 0;
    finite = true;
    peak = 0.0f;
    long long n = 0;

    for (int b = 0; b < blocks; ++b)
    {
        double blockIn = 0.0;
        for (int i = 0; i < block; ++i)
        {
            const float x = gen ((double) n++ / sr);
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
            blockIn += (double) x * x;
        }
        p.processBlock (buf, midi);
        if (b >= blocks / 2)
        {
            inSq += blockIn;
            for (int i = 0; i < block; ++i)
            {
                const float y = buf.getSample (0, i);
                if (! std::isfinite (y)) finite = false;
                peak = juce::jmax (peak, std::abs (y));
                outSq += (double) y * y;
            }
            flowSum += p.currentFlow.load();
            grSum += p.currentGrDb.load();
            ++counted;
        }
    }
    if (avgFlow) *avgFlow = (float) (flowSum / juce::jmax (1, counted));
    if (avgGr) *avgGr = (float) (grSum / juce::jmax (1, counted));
    return (float) (10.0 * std::log10 ((outSq + 1e-20) / (inSq + 1e-20)));
}

static std::function<float (double)> sine (float freq, float amp)
{
    return [=] (double t) { return amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * t); };
}

// Choppy, dense delivery: ~7 syllables a second, short decaying bursts with gaps.
static float rapSignal (double t)
{
    static juce::Random rng (7);
    const double syl = 1.0 / 7.0;
    const double ph = std::fmod (t, syl) / syl;
    const int idx = (int) (t / syl);
    const float accent = (idx % 4 == 0) ? 1.0f : (idx % 2 == 0 ? 0.7f : 0.5f);
    const float env = ph < 0.65 ? accent * (float) std::exp (-ph * 4.0) : 0.03f;
    const double f0 = 170.0 + 25.0 * std::sin (t * 3.1);
    double saw = 0.0;
    for (int h = 1; h <= 12; ++h)
        saw += std::sin (juce::MathConstants<double>::twoPi * f0 * h * t) / h;
    return 0.35f * env * ((float) saw * 0.6f + 0.15f * (rng.nextFloat() * 2.0f - 1.0f));
}

// Held, melodic notes: 1.5 s notes with vibrato and gentle level wobble, brief dips between.
static float singSignal (double t)
{
    const double note = 1.5;
    const double ph = std::fmod (t, note);
    const int idx = (int) (t / note);
    const double base = 220.0 * std::pow (2.0, ((idx * 5) % 7) / 12.0);
    const double vib = 1.0 + 0.012 * std::sin (juce::MathConstants<double>::twoPi * 5.5 * t);
    const float wobble = 1.0f + 0.12f * (float) std::sin (juce::MathConstants<double>::twoPi * 5.5 * t + 1.0);
    float env = 1.0f;
    if (ph < 0.06) env = (float) (ph / 0.06);
    else if (ph > note - 0.08) env = (float) ((note - ph) / 0.08);
    double saw = 0.0;
    for (int h = 1; h <= 12; ++h)
        saw += std::sin (juce::MathConstants<double>::twoPi * base * vib * h * t) / h;
    return 0.3f * env * wobble * (float) saw * 0.6f;
}

static int snapshot (const juce::File& out)
{
    FangAudioProcessor p;
    setParam (p, IDs::input, 8.0f);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (980, 620);

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    long long n = 0;
    const double sr = 48000.0;
    // ~3 s of singing, then ~3 s of rap, so the history shows both.
    for (int frame = 0; frame < 300; ++frame)
    {
        for (int k = 0; k < 2; ++k)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) n++ / sr;
                const float x = t < 3.2 ? singSignal (t) : rapSignal (t);
                buf.setSample (0, i, x);
                buf.setSample (1, i, x);
            }
            p.processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (frame % 5 == 0 ? 17 : 1);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    return juce::PNGImageFormat().writeImageToStream (img, os) ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File (juce::String (argv[2])));

    int failures = 0;
    const double sr = 48000.0;
    auto check = [&] (bool ok, const char* fmt, auto... args)
    {
        if (! ok) ++failures;
        std::printf ("[%s] ", ok ? "ok" : "FAIL");
        std::printf (fmt, args...);
        std::printf ("\n");
    };

    // 1. Below threshold with Color at 0: transparent at every oversampling setting.
    for (int os = 0; os < 3; ++os)
    {
        float worst = 0.0f;
        bool allFinite = true;
        for (float f : { 40.0f, 200.0f, 1000.0f, 5000.0f, 12000.0f })
        {
            FangAudioProcessor p;
            setParam (p, IDs::oversampling, (float) os);
            setParam (p, IDs::colour, 0.0f);
            p.prepareToPlay (sr, 512);
            bool finite; float peak;
            worst = juce::jmax (worst, std::abs (run (p, sr, 1.0, sine (f, 0.03f), finite, peak)));
            allFinite = allFinite && finite;
        }
        FangAudioProcessor p;
        setParam (p, IDs::oversampling, (float) os);
        p.prepareToPlay (sr, 512);
        check (allFinite && worst < 0.1f, "transparent below threshold os=%dx  worst %.3f dB  latency %d",
               1 << os, worst, p.getLatencySamples());
    }

    // 2. Static ratios: a steady sine 20 dB over threshold (peak level).
    {
        const float overDb = 20.0f;
        const float amp = juce::Decibels::decibelsToGain (FetCompressor::thresholdDb + overDb);
        const float expected[] = { overDb * (1.0f - 1.0f / 4), overDb * (1.0f - 1.0f / 8),
                                   overDb * (1.0f - 1.0f / 12), overDb * (1.0f - 1.0f / 20), 0.0f };
        for (int r = 0; r < 5; ++r)
        {
            FangAudioProcessor p;
            setParam (p, IDs::ratio, (float) r);
            setParam (p, IDs::colour, 0.0f);
            setParam (p, IDs::flow, 0.0f);
            setParam (p, IDs::release, 300.0f);
            p.prepareToPlay (sr, 512);
            bool finite; float peak; float flow, gr;
            const float g = run (p, sr, 2.0, sine (1000.0f, amp), finite, peak, &flow, &gr);
            if (r < 4)
                check (finite && std::abs (-g - expected[r]) < 1.5f,
                       "ratio %-3s  20 dB over: gain %.2f dB (expected about %.2f)", ratioNames()[r].toRawUTF8(), g, -expected[r]);
            else
                check (finite && -g > overDb, "ratio ALL  20 dB over: gain %.2f dB (over-compresses past %.0f)", g, -overDb);
        }
    }

    // 3. Parallel mix with no compression must not comb-filter (dry and wet aligned).
    for (int os = 0; os < 3; ++os)
    {
        float worst = 0.0f;
        for (float f : { 100.0f, 1000.0f, 6000.0f, 15000.0f })
        {
            FangAudioProcessor p;
            setParam (p, IDs::oversampling, (float) os);
            setParam (p, IDs::colour, 0.0f);
            setParam (p, IDs::mix, 50.0f);
            p.prepareToPlay (sr, 512);
            bool finite; float peak;
            worst = juce::jmax (worst, std::abs (run (p, sr, 1.0, sine (f, 0.02f), finite, peak)));
        }
        check (worst < 0.1f, "50%% mix, no compression os=%dx  worst %.3f dB", 1 << os, worst);
    }

    // 4. Flow detector: rap reads as dense, held notes read as sustained.
    {
        float flowRap = 0, flowSing = 0, grRap = 0, grSing = 0;
        bool finite; float peak;
        {
            FangAudioProcessor p;
            setParam (p, IDs::input, 6.0f);
            p.prepareToPlay (sr, 512);
            run (p, sr, 6.0, rapSignal, finite, peak, &flowRap, &grRap);
        }
        {
            FangAudioProcessor p;
            setParam (p, IDs::input, 6.0f);
            p.prepareToPlay (sr, 512);
            run (p, sr, 6.0, singSignal, finite, peak, &flowSing, &grSing);
        }
        check (flowRap > 0.7f, "flow on rap      %.2f  (avg GR %.1f dB)", flowRap, grRap);
        check (flowSing < 0.3f, "flow on singing  %.2f  (avg GR %.1f dB)", flowSing, grSing);
    }

    // 5. Extreme settings stay finite and bounded.
    for (int r = 0; r < 5; ++r)
    {
        FangAudioProcessor p;
        setParam (p, IDs::ratio, (float) r);
        setParam (p, IDs::input, 36.0f);
        setParam (p, IDs::colour, 100.0f);
        setParam (p, IDs::attack, 0.02f);
        setParam (p, IDs::release, 50.0f);
        setParam (p, IDs::oversampling, 2.0f);
        p.prepareToPlay (sr, 512);
        bool finite; float peak;
        run (p, sr, 1.0, sine (80.0f, 0.9f), finite, peak);
        check (finite && peak < 2.0f, "extreme: ratio %-3s input +36, color 100%%: peak %.2f", ratioNames()[r].toRawUTF8(), peak);
    }

    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
