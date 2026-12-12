#include <JuceHeader.h>
using namespace xalza;

/** XAZA TRANSIENT: level-independent transient designer. Attack = fast vs slow-attack envelope,
    sustain = slow vs fast-release envelope; both in dB, so the result does not depend on input level. */
class TransientPlugin : public PluginBase
{
public:
    TransientPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("attack", "Attack", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("sustain", "Sustain", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("speed", "Speed", 5.0f, 80.0f, 20.0f, "ms", 0, 20.0f));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int, int) override { fs = sr; fastAtk = slowAtk = fastRel = slowRel = 0.0f; }

    static float coeff (double fs, float ms) { return std::exp (-1.0f / (0.001f * ms * (float) fs)); }
    static float follow (float env, float x, float a, float r) { return x > env ? a * env + (1.0f - a) * x : r * env + (1.0f - r) * x; }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        const float speed = param ("speed");
        const float aFast = coeff (fs, 0.3f), aSlow = coeff (fs, speed), rFast = coeff (fs, speed), rSlow = coeff (fs, speed * 12.0f);
        const float atkAmt = param ("attack") * 0.01f, susAmt = param ("sustain") * 0.01f;
        const float mix = param ("mix") * 0.01f, out = juce::Decibels::decibelsToGain (param ("output"));
        float deepest = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            for (int c = 0; c < ch; ++c) x = juce::jmax (x, std::abs (buffer.getSample (c, i)));
            fastAtk = follow (fastAtk, x, aFast, rFast);
            slowAtk = follow (slowAtk, x, aSlow, rFast);
            fastRel = follow (fastRel, x, aFast, rFast);
            slowRel = follow (slowRel, x, aFast, rSlow);
            const auto db = [] (float v) { return juce::Decibels::gainToDecibels (v, -100.0f); };
            const float transient = juce::jmax (0.0f, db (fastAtk) - db (slowAtk));
            const float tail = juce::jmax (0.0f, db (slowRel) - db (fastRel));
            const float gDb = juce::jlimit (-18.0f, 18.0f, atkAmt * transient * 1.5f + susAmt * tail);
            deepest = juce::jmin (deepest, gDb);
            const float g = mix * juce::Decibels::decibelsToGain (gDb) + (1.0f - mix);
            for (int c = 0; c < ch; ++c) buffer.setSample (c, i, buffer.getSample (c, i) * g * out);
        }
        reportGainReduction (deepest);
    }

    EditorSpec editorSpec() const override
    {
        return { "Transient", "Transient designer",
                 { { "Shape", { "attack", "sustain", "speed" } },
                   { "Output", { "mix", "output" } } },
                 true, VisualEngine::waveform };
    }

private:
    double fs = 48000.0;
    float fastAtk = 0.0f, slowAtk = 0.0f, fastRel = 0.0f, slowRel = 0.0f;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransientPlugin(); }
