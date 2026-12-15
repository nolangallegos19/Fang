#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace fang
{

enum class Ratio { r4 = 0, r8, r12, r20, all, count };

/** RBJ second-order high-pass, two channels. Used on the sidechain only. */
struct SidechainHighPass
{
    void prepare (double sampleRate) { fs = sampleRate; reset(); setCutoff (cutoff, true); }
    void reset() { z1 = {}; z2 = {}; }

    void setCutoff (float hz, bool force = false)
    {
        if (! force && std::abs (hz - cutoff) < 1.0e-3f)
            return;
        cutoff = hz;
        const double w = 2.0 * 3.14159265358979323846 * std::clamp ((double) hz, 5.0, fs * 0.45) / fs;
        const double cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * 0.70710678);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + cw) * 0.5 / a0);
        b1 = (float) (-(1.0 + cw) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    float process (int ch, float x)
    {
        // Transposed direct form II
        const float y = b0 * x + z1[(size_t) ch];
        z1[(size_t) ch] = b1 * x - a1 * y + z2[(size_t) ch];
        z2[(size_t) ch] = b2 * x - a2 * y;
        return y;
    }

    double fs = 44100.0;
    float cutoff = 100.0f;
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<float, 2> z1 {}, z2 {};
};

/**
    Feed-forward FET-style compressor with an adaptive ("Flow") release.

    - Fixed threshold: the Input gain pushes the signal into it, like the classic hardware.
    - Peak detection with attack in the tens-of-microseconds range.
    - Four ratios plus an "all buttons" curve that over-compresses past the threshold.
    - Flow: a detector that tells dense, choppy material (rap) from sustained material
      (sung notes). Release is shortened on the former and stretched on the latter.
    - Colour: asymmetric soft saturation whose depth grows with gain reduction,
      the way a FET stage gets dirtier the harder it's working.

    Call process() once per sample frame; it runs at whatever rate prepare() was given
    (the oversampled rate in the plugin).
*/
class FetCompressor
{
public:
    static constexpr float thresholdDb = -18.0f;
    static constexpr float maxGrDb = 40.0f;

    struct Settings
    {
        float attackMs = 0.3f;
        float releaseMs = 120.0f;
        Ratio ratio = Ratio::r4;
        float flowAmount = 0.6f; // 0..1
        float colour = 0.4f;     // 0..1
        float scHpfHz = 100.0f;  // <= 20 means off
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hpf.prepare (fs);
        fastAtt  = coeff (2.0);
        fastRel  = coeff (25.0);
        slowCoef = coeff (150.0);
        modCoef  = coeff (250.0);
        flowUp   = coeff (60.0);
        flowDown = coeff (350.0);
        colourCoef = coeff (20.0);
        dcCoef = (float) (1.0 - 2.0 * 3.14159265358979323846 * 4.0 / fs);
        reset();
        updateCoefficients();
    }

    void reset()
    {
        hpf.reset();
        grDb = 0.0f;
        fastEnv = 0.0f;
        slowDb = floorDb;
        modDb = 0.0f;
        flow = 0.5f;
        colourSmoothed = settings.colour;
        dcX1 = {};
        dcY1 = {};
        counter = 0;
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        hpf.setCutoff (s.scHpfHz <= 20.5f ? 5.0f : s.scHpfHz);

        switch (s.ratio)
        {
            case Ratio::r4:  slope = 1.0f / 4.0f  - 1.0f; knee = 10.0f; thr = thresholdDb;        break;
            case Ratio::r8:  slope = 1.0f / 8.0f  - 1.0f; knee = 7.0f;  thr = thresholdDb;        break;
            case Ratio::r12: slope = 1.0f / 12.0f - 1.0f; knee = 5.0f;  thr = thresholdDb;        break;
            case Ratio::r20: slope = 1.0f / 20.0f - 1.0f; knee = 3.0f;  thr = thresholdDb;        break;
            case Ratio::all:
            case Ratio::count:
            default:         slope = -1.12f;               knee = 12.0f; thr = thresholdDb - 4.0f; break;
        }

        updateCoefficients();
    }

    /** Static gain computer: gain change in dB (<= 0) for a detector level in dB. */
    float gainComputer (float levelDb) const
    {
        const float over = levelDb - thr;
        float g;
        if (2.0f * over < -knee)
            g = 0.0f;
        else if (2.0f * over <= knee)
        {
            const float t = over + knee * 0.5f;
            g = slope * t * t / (2.0f * knee);
        }
        else
            g = slope * over;
        return std::max (g, -maxGrDb);
    }

    /** Processes one stereo frame in place. `l`/`r` are the signal after Input gain.
        If `listen` is set, the output is the filtered sidechain instead. */
    void process (float& l, float& r, bool stereo, bool listen)
    {
        const float scL = hpf.process (0, l);
        const float scR = stereo ? hpf.process (1, r) : scL;
        const float level = std::max (std::abs (scL), std::abs (scR));

        updateFlow (level);

        if (++counter >= 16)
        {
            counter = 0;
            updateCoefficients();
        }

        // Gain computer + ballistics in the dB domain
        const float levelDb = 20.0f * std::log10 (level + 1.0e-9f);
        const float target = gainComputer (levelDb);
        if (target < grDb)
            grDb = target + attCoef * (grDb - target);
        else
            grDb = target + relCoef * (grDb - target);

        if (listen)
        {
            l = scL;
            r = scR;
            return;
        }

        const float gain = std::pow (10.0f, grDb * 0.05f);

        // FET colour: more grit the more it's compressing.
        const float grAmount = std::min (1.0f, -grDb / 15.0f);
        colourSmoothed = settings.colour + colourCoef * (colourSmoothed - settings.colour);
        float c = colourSmoothed * (0.3f + 0.7f * grAmount);
        if (settings.ratio == Ratio::all)
            c = std::min (1.0f, c * 1.6f);

        l = colourStage (0, l * gain, c);
        if (stereo)
            r = colourStage (1, r * gain, c);
        else
            r = l;
    }

    float getGainReductionDb() const { return grDb; }
    /** 0 = sustained / melodic, 1 = dense / choppy (rap). */
    float getFlow() const { return flow; }
    float getReleaseMultiplier() const { return releaseMultiplier(); }

private:
    float coeff (double ms) const { return (float) std::exp (-1.0 / (ms * 0.001 * fs)); }

    float releaseMultiplier() const
    {
        const float a = settings.flowAmount;
        const float rapMult = 1.0f - 0.5f * a;  // rap: up to 2x faster
        const float singMult = 1.0f + 3.0f * a; // sung notes: up to 4x slower
        return singMult + flow * (rapMult - singMult);
    }

    void updateCoefficients()
    {
        float attMs = settings.attackMs;
        float relMs = settings.releaseMs * releaseMultiplier();

        // Sustained notes get a slightly softer grab too, so the front of the note survives.
        attMs *= 1.0f + 0.8f * settings.flowAmount * (1.0f - flow);

        if (settings.ratio == Ratio::all)
            relMs *= 0.8f; // the all-buttons pump

        attCoef = coeff ((double) std::max (attMs, 0.005f));
        relCoef = coeff ((double) relMs);
    }

    void updateFlow (float level)
    {
        // Fast peak envelope
        const float a = level > fastEnv ? fastAtt : fastRel;
        fastEnv = level + a * (fastEnv - level);

        const float fastDb = std::max (floorDb, 20.0f * std::log10 (fastEnv + 1.0e-9f));
        slowDb = fastDb + slowCoef * (slowDb - fastDb);

        // How much the short-term level moves around the longer-term level: large for
        // choppy syllables with gaps, small for held notes (even with vibrato).
        const float dev = std::min (15.0f, std::abs (fastDb - slowDb));
        modDb = dev + modCoef * (modDb - dev);

        if (slowDb < floorDb + 6.0f)
            return; // silence: hold the last decision

        const float target = std::clamp ((modDb - 2.0f) / 3.5f, 0.0f, 1.0f);
        const float fc = target > flow ? flowUp : flowDown;
        flow = target + fc * (flow - target);
    }

    float colourStage (int ch, float x, float c)
    {
        float y = x;
        if (c > 1.0e-4f)
        {
            constexpr float headroom = 0.6f;
            const float k = 1.0f + 5.0f * c;
            const float b = 0.2f * c;
            const float tb = std::tanh (k * b);
            const float norm = 1.0f / (k * (1.0f - tb * tb));
            const float u = x * headroom;
            const float shaped = (std::tanh (k * (u + b)) - tb) * norm / headroom;
            y = x + std::min (1.0f, c * 4.0f) * (shaped - x);
        }

        // DC blocker (the asymmetry creates DC)
        const float out = y - dcX1[(size_t) ch] + dcCoef * dcY1[(size_t) ch];
        dcX1[(size_t) ch] = y;
        dcY1[(size_t) ch] = out;
        return out;
    }

    static constexpr float floorDb = thresholdDb - 40.0f;

    Settings settings;
    SidechainHighPass hpf;
    double fs = 44100.0;

    float slope = -0.75f, knee = 10.0f, thr = thresholdDb;
    float attCoef = 0.0f, relCoef = 0.0f;
    float grDb = 0.0f;

    float fastAtt = 0, fastRel = 0, slowCoef = 0, modCoef = 0, flowUp = 0, flowDown = 0;
    float fastEnv = 0.0f, slowDb = floorDb, modDb = 0.0f, flow = 0.5f;

    float colourCoef = 0.0f, colourSmoothed = 0.4f, dcCoef = 0.999f;
    std::array<float, 2> dcX1 {}, dcY1 {};
    int counter = 0;
};

} // namespace fang
