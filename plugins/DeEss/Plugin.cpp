#include <JuceHeader.h>
using namespace xalza;

/** XAZA DE-ESS: sibilance control, linked detector, listen mode to audition the detector band.
    Modes (all only reduce, never boost, and are exactly x when idle):
      Split  dynamic band cut y = x + (g - 1) * BP(x) around the frequency (|H| stays between g and 1)
      Wide   broadband gain g, detector high-passed
      Shelf  dynamic high shelf from two first-order stages y = x + (sqrt(g) - 1) * HP1(x)
    No auto gain: the reduction is the purpose of the plugin, compensating it would undo it. */
class DeEssPlugin : public PluginBase
{
public:
    DeEssPlugin() : PluginBase (layout(), false) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("freq", "Frequency", 2000.0f, 14000.0f, 6500.0f, "Hz", 0, 6000.0f));
        l.add (floatParam ("threshold", "Threshold", -60.0f, 0.0f, -30.0f, "dB", 1));
        l.add (floatParam ("range", "Range", 0.0f, 24.0f, 8.0f, "dB", 1));
        l.add (choiceParam ("mode", "Mode", { "Split", "Wide", "Shelf" }, 0));
        l.add (boolParam ("listen", "Listen", false));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int, int) override
    {
        fs = sr;
        detector.reset(); split.reset(); band.reset(); env = 0.0f;
        for (auto& f : shelf) f.reset();
        atk = std::exp (-1.0f / (0.0005f * (float) sr));
        rel = std::exp (-1.0f / (0.06f * (float) sr));
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (buffer.getNumChannels(), Biquad::maxChannels);
        const int mode = choice ("mode");
        const auto hp = BiquadCoeffs::make (BiquadCoeffs::highPass, fs, param ("freq"), 0.707, 0.0);
        const auto bp = BiquadCoeffs::make (BiquadCoeffs::bandPass, fs, param ("freq"), 1.0, 0.0);
        detector.setCoeffs (mode == 0 ? bp : hp); split.setCoeffs (hp); band.setCoeffs (bp);
        for (auto& f : shelf) f.setFrequency (param ("freq"), fs);
        const float thr = param ("threshold"), range = param ("range");
        const bool listen = flag ("listen");
        float deepest = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float lvl = 0.0f;
            for (int c = 0; c < ch; ++c) lvl = juce::jmax (lvl, std::abs (detector.process (c, buffer.getSample (c, i))));
            env = lvl > env ? atk * env + (1.0f - atk) * lvl : rel * env + (1.0f - rel) * lvl;
            const float over = juce::Decibels::gainToDecibels (env, -120.0f) - thr;
            const float redDb = -juce::jlimit (0.0f, range, over * 0.75f);
            deepest = juce::jmin (deepest, redDb);
            const float g = juce::Decibels::decibelsToGain (redDb);
            for (int c = 0; c < ch; ++c)
            {
                const float x = buffer.getSample (c, i);
                float y;
                if (mode == 0)
                {
                    const float b = band.process (c, x);
                    y = listen ? b * g : x + (g - 1.0f) * b;
                }
                else if (listen) y = split.process (c, x) * g;
                else if (mode == 1) y = x * g;
                else
                {
                    const float k = std::sqrt (g) - 1.0f;
                    const float y1 = x + k * shelf[0].process (c, x);
                    y = y1 + k * shelf[1].process (c, y1);
                }
                buffer.setSample (c, i, y);
            }
        }
        reportGainReduction (deepest);
        applyGainRamp (buffer, "output");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Classic 6.5k", { { "freq", 6500.0f }, { "threshold", -30.0f }, { "range", 6.0f }, { "mode", 0.0f } } },
            { "Bright Female 8k", { { "freq", 8000.0f }, { "threshold", -32.0f }, { "range", 8.0f }, { "mode", 0.0f } } },
            { "Mix Bus Gentle", { { "freq", 7000.0f }, { "threshold", -26.0f }, { "range", 4.0f }, { "mode", 2.0f } } },
            { "Hard Sibilance", { { "freq", 6000.0f }, { "threshold", -38.0f }, { "range", 12.0f }, { "mode", 0.0f } } },
            { "Broadband Duck", { { "freq", 5500.0f }, { "threshold", -30.0f }, { "range", 5.0f }, { "mode", 1.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "De-Ess", "Sibilance processor",
                 { { "Detector", { "freq", "threshold", "range" } },
                   { "Mode", { "mode", "listen", "output" } } },
                 true, VisualEngine::spectrum };
    }

private:
    double fs = 48000.0;
    Biquad detector, split, band;
    struct FirstOrderHp
    {
        float b0 = 1.0f, a1 = 0.0f;
        std::array<float, Biquad::maxChannels> x1 {}, y1 {};
        void setFrequency (float hz, double sr)
        {
            const auto k = (float) std::tan (juce::MathConstants<double>::pi * juce::jmin ((double) hz, 0.49 * sr) / sr);
            b0 = 1.0f / (1.0f + k);
            a1 = (k - 1.0f) / (k + 1.0f);
        }
        void reset() { x1.fill (0.0f); y1.fill (0.0f); }
        float process (int c, float x) noexcept
        {
            const auto y = b0 * (x - x1[(size_t) c]) - a1 * y1[(size_t) c];
            x1[(size_t) c] = x; y1[(size_t) c] = y;
            return y;
        }
    };
    std::array<FirstOrderHp, 2> shelf;
    float env = 0.0f, atk = 0.0f, rel = 0.0f;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeEssPlugin(); }
