#include <JuceHeader.h>
using namespace xalza;

/** XAZA MULTIBAND: 4-band compressor on a phase-coherent LR4 crossover. Linked detection per band. */
class MultibandPlugin : public PluginBase
{
public:
    static constexpr int numBands = 4;
    MultibandPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("x1", "Split 1", 40.0f, 500.0f, 120.0f, "Hz", 0, 120.0f));
        l.add (floatParam ("x2", "Split 2", 300.0f, 4000.0f, 1000.0f, "Hz", 0, 1000.0f));
        l.add (floatParam ("x3", "Split 3", 2000.0f, 14000.0f, 6000.0f, "Hz", 0, 6000.0f));
        for (int b = 1; b <= numBands; ++b)
        {
            const auto n = juce::String (b);
            l.add (floatParam ("thr" + n, "Threshold " + n, -40.0f, 0.0f, -18.0f, "dB", 1));
            l.add (floatParam ("ratio" + n, "Ratio " + n, 1.0f, 10.0f, 2.0f, ":1", 1, 3.0f));
            l.add (floatParam ("gain" + n, "Gain " + n, -12.0f, 12.0f, 0.0f, "dB", 1));
        }
        l.add (floatParam ("attack", "Attack", 0.1f, 100.0f, 10.0f, "ms", 1, 10.0f));
        l.add (floatParam ("release", "Release", 10.0f, 1200.0f, 150.0f, "ms", 0, 150.0f));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        xover.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch }, numBands);
        for (auto& c : comps) c.prepare (sr, ch);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        const float mix = param ("mix") * 0.01f, out = juce::Decibels::decibelsToGain (param ("output"));

        const float x1 = param ("x1"), x2 = juce::jmax (param ("x2"), x1 * 1.5f), x3 = juce::jmax (param ("x3"), x2 * 1.5f);
        xover.setFrequency (0, x1); xover.setFrequency (1, x2); xover.setFrequency (2, x3);
        xover.process (buffer);

        float deepest = 0.0f;
        for (int b = 0; b < numBands; ++b)
        {
            const auto id = juce::String (b + 1);
            auto& comp = comps[(size_t) b];
            comp.thresholdDb = param ("thr" + id);
            comp.ratio = param ("ratio" + id);
            comp.kneeDb = 6.0f;
            comp.setTimes (param ("attack"), param ("release"));
            const float makeup = juce::Decibels::decibelsToGain (param ("gain" + id));
            auto& band = xover.getBand (b);
            for (int i = 0; i < n; ++i)
            {
                float peak = 0.0f;
                for (int c = 0; c < ch; ++c) peak = juce::jmax (peak, std::abs (band.getSample (c, i)));
                const float gDb = comp.detect (peak);
                deepest = juce::jmin (deepest, gDb);
                // parallel mix applied per band: the dry part shares the crossover phase, so no comb filtering
                const float g = (mix * juce::Decibels::decibelsToGain (gDb) + (1.0f - mix)) * makeup * out;
                for (int c = 0; c < ch; ++c) band.setSample (c, i, band.getSample (c, i) * g);
            }
        }
        xover.sum (buffer, n);
        reportGainReduction (deepest);
    }

    EditorSpec editorSpec() const override
    {
        EditorSpec s { "Multiband", "4-band mastering compressor", { { "Crossover", { "x1", "x2", "x3" } } },
                       true, VisualEngine::spectrum };
        const char* names[] = { "Low", "Low mid", "High mid", "High" };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            s.groups.push_back ({ names[b], { "thr" + n, "ratio" + n, "gain" + n } });
        }
        s.groups.push_back ({ "Global", { "attack", "release", "mix", "output" } });
        return s;
    }

private:
    Crossover xover;
    std::array<Compressor, numBands> comps;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandPlugin(); }
