#include <JuceHeader.h>
using namespace xalza;

/** XAZA VD1: vocal de-esser. Detects in a band (2..12 kHz) and reduces either only that band
    (Split: out = x + (g - 1) * bandpass(x), exactly x at g = 1, the rest of the voice untouched) or
    the whole signal (Wide). Absolute threshold or Relative (the band against the full voice, so
    the de-essing follows the singer's level). Range caps the reduction. Listen solos the band.
    The auto gain compensates only the colour stage, never the de-essing. */
class SibilancePlugin : public PluginBase
{
public:
    SibilancePlugin() : PluginBase (layout(), Options { true, true, false }) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("freq", "Frequency", 2000.0f, 12000.0f, 6500.0f, "Hz", 0, 5500.0f));
        l.add (floatParam ("q", "Q", 0.5f, 4.0f, 1.2f, "", 2, 1.4f));
        l.add (floatParam ("threshold", "Threshold", -60.0f, 0.0f, -28.0f, "dB", 1));
        l.add (floatParam ("range", "Range", 0.0f, 24.0f, 8.0f, "dB", 1));
        l.add (choiceParam ("mode", "Mode", { "Split", "Wide" }, 0));
        l.add (choiceParam ("detect", "Detect", { "Absolute", "Relative" }, 0));
        l.add (floatParam ("release", "Release", 20.0f, 300.0f, 70.0f, "ms", 0, 80.0f));
        l.add (boolParam ("listen", "Listen", false));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 2));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 15.0f, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        color.prepare (sr, block, ch);
        setLatencySamples (color.getLatencySamples());
        bp.reset(); det.reset();
        lastF = lastQ = -1.0f;
        envBand = envFull = 0.0f;
        gainDb = 0.0f;
        holdLeft = 0;
        juce::ignoreUnused (block);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (2, buffer.getNumChannels());
        if (param ("freq") != lastF || param ("q") != lastQ)
        {
            lastF = param ("freq"); lastQ = param ("q");
            const auto f = juce::jmin ((double) lastF, 0.45 * fs);
            const auto k = BiquadCoeffs::make (BiquadCoeffs::bandPass, fs, f, lastQ, 0.0);
            bp.setCoeffs (k); det.setCoeffs (k);
        }
        const bool split = choice ("mode") == 0, rel = choice ("detect") == 1, listen = flag ("listen");
        const auto thr = param ("threshold"), range = param ("range");
        const auto atk = std::exp (-1.0f / (0.0005f * (float) fs));
        const auto relC = std::exp (-1.0f / (0.001f * param ("release") * (float) fs));
        const auto envC = std::exp (-1.0f / (0.005f * (float) fs));
        const int hold = (int) (0.002 * fs);
        float deepest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float band = 0.0f, full = 0.0f;
            float b[2] {};
            for (int c = 0; c < ch; ++c)
            {
                const auto x = buffer.getSample (c, i);
                b[c] = bp.process (c, x);
                band = juce::jmax (band, std::abs (det.process (c, x)));
                full = juce::jmax (full, std::abs (x));
            }
            // peak envelopes: instant attack with 2 ms hold, 5 ms decay
            if (band >= envBand) { envBand = band; holdLeft = hold; }
            else if (--holdLeft < 0) envBand = envC * envBand + (1.0f - envC) * band;
            envFull = juce::jmax (full, envC * envFull + (1.0f - envC) * full);
            auto lvl = juce::Decibels::gainToDecibels (envBand, -120.0f);
            if (rel) lvl -= juce::Decibels::gainToDecibels (envFull, -120.0f);   // band relative to the voice (0 dB = all sibilance)
            const auto over = lvl - thr;
            // soft knee 4 dB, ratio ~6:1, capped at the range
            float target = 0.0f;
            if (over > 2.0f) target = -(over * (1.0f - 1.0f / 6.0f));
            else if (over > -2.0f) target = -(1.0f - 1.0f / 6.0f) * (over + 2.0f) * (over + 2.0f) / 8.0f;
            target = juce::jmax (-range, target);
            const auto a = target < gainDb ? atk : relC;
            gainDb = a * gainDb + (1.0f - a) * target;
            deepest = juce::jmin (deepest, gainDb);
            const auto g = juce::Decibels::decibelsToGain (gainDb);
            for (int c = 0; c < ch; ++c)
            {
                const auto x = buffer.getSample (c, i);
                float y;
                if (listen) y = b[c];
                else if (split) y = x + (g - 1.0f) * b[c];
                else y = x * g;
                buffer.setSample (c, i, y);
            }
        }
        reportGainReduction (juce::jmax (-60.0f, deepest));
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), flag ("autoGain"));
        applyGainRamp (buffer, "output");
    }

    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Female Vocal", { { "freq", 7500.0f }, { "threshold", -30.0f }, { "range", 8.0f } } },
            { "Male Vocal", { { "freq", 5500.0f }, { "threshold", -30.0f }, { "range", 8.0f } } },
            { "Rap Vocal (Relative)", { { "freq", 6500.0f }, { "detect", 1.0f }, { "threshold", -14.0f }, { "range", 10.0f } } },
            { "Gentle Wide", { { "mode", 1.0f }, { "freq", 6000.0f }, { "threshold", -26.0f }, { "range", 4.0f } } },
            { "Hi-Hat Tamer", { { "freq", 9000.0f }, { "q", 0.8f }, { "threshold", -24.0f }, { "range", 6.0f }, { "release", 40.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "De-Esser", "Vocal de-esser",
                 { { "Detector", { "freq", "q", "threshold", "range", "release" } },
                   { "Mode", { "mode", "detect", "listen" } },
                   { "Color / output", { "colorModel", "color", "output", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0;
    Biquad bp, det;
    ColorStage color;
    float lastF = -1.0f, lastQ = -1.0f, envBand = 0.0f, envFull = 0.0f, gainDb = 0.0f;
    int holdLeft = 0;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SibilancePlugin(); }
