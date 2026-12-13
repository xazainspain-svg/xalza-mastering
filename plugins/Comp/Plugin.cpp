#include <JuceHeader.h>
using namespace xalza;

/** XAZA COMP: mastering compressor with selectable character (clean, VCA, opto, FET, tube),
    detector (peak / RMS), topology (feed-forward / feedback), direction (downward / upward),
    manual or program-dependent release, sidechain HPF and parallel mix. */
class CompPlugin : public PluginBase
{
public:
    CompPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("character", "Character", CompressorPro::characterNames(), 0));
        l.add (choiceParam ("detector", "Detector", CompressorPro::detectorNames(), 0));
        l.add (choiceParam ("topology", "Topology", CompressorPro::topologyNames(), 0));
        l.add (choiceParam ("direction", "Direction", CompressorPro::directionNames(), 0));
        l.add (floatParam ("threshold", "Threshold", -60.0f, 0.0f, -14.0f, "dB", 1));
        l.add (floatParam ("ratio", "Ratio", 1.0f, 20.0f, 2.0f, ":1", 1, 3.0f));
        l.add (floatParam ("knee", "Knee", 0.0f, 24.0f, 6.0f, "dB", 1));
        l.add (floatParam ("attack", "Attack", 0.02f, 200.0f, 10.0f, "ms", 2, 10.0f));
        l.add (floatParam ("release", "Release", 5.0f, 2500.0f, 120.0f, "ms", 0, 150.0f));
        l.add (boolParam ("autoRelease", "Auto rel", false));
        l.add (floatParam ("scHpf", "SC HPF", 10.0f, 500.0f, 10.0f, "Hz", 0, 80.0f));
        l.add (floatParam ("makeup", "Makeup", -12.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        return l;
    }

    void prepareDsp (double sr, int, int ch) override { comp.prepare (sr, ch); }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        comp.character = choice ("character");
        comp.detector = choice ("detector");
        comp.topology = choice ("topology");
        comp.direction = choice ("direction");
        comp.thresholdDb = param ("threshold");
        comp.ratio = param ("ratio");
        comp.kneeDb = param ("knee");
        comp.attackMs = param ("attack");
        comp.releaseMs = param ("release");
        comp.autoRelease = flag ("autoRelease");
        comp.makeupDb = param ("makeup");
        comp.mix = param ("mix") * 0.01f;
        comp.setSidechainHighPass (param ("scHpf"));
        juce::dsp::AudioBlock<float> block (buffer);
        const auto g = comp.process (block);
        if (g < 0.0f) reportGainReduction (g);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Master Glue 1.5:1", { { "character", 1.0f }, { "ratio", 1.5f }, { "threshold", -18.0f }, { "attack", 30.0f }, { "release", 200.0f }, { "autoRelease", 1.0f }, { "knee", 8.0f }, { "scHpf", 90.0f } } },
            { "Bus Punch", { { "character", 1.0f }, { "ratio", 4.0f }, { "threshold", -20.0f }, { "attack", 10.0f }, { "release", 100.0f }, { "makeup", 2.0f } } },
            { "Opto Smooth", { { "character", 2.0f }, { "ratio", 3.0f }, { "threshold", -22.0f }, { "attack", 15.0f }, { "release", 400.0f }, { "detector", 1.0f } } },
            { "FET Aggressive", { { "character", 3.0f }, { "ratio", 6.0f }, { "threshold", -24.0f }, { "attack", 1.0f }, { "release", 80.0f }, { "mix", 50.0f } } },
            { "Tube Warmth", { { "character", 4.0f }, { "ratio", 2.0f }, { "threshold", -18.0f }, { "attack", 20.0f }, { "release", 250.0f }, { "topology", 1.0f } } },
            { "Parallel NY", { { "character", 1.0f }, { "ratio", 8.0f }, { "threshold", -30.0f }, { "attack", 3.0f }, { "release", 120.0f }, { "mix", 35.0f }, { "makeup", 6.0f } } },
            { "Upward Detail", { { "direction", 1.0f }, { "ratio", 1.6f }, { "threshold", -36.0f }, { "attack", 20.0f }, { "release", 200.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Comp", "Mastering compressor",
                 { { "Model", { "character", "detector", "topology", "direction" } },
                   { "Compressor", { "threshold", "ratio", "knee", "attack", "release", "autoRelease" } },
                   { "Sidechain / output", { "scHpf", "makeup", "mix" } } },
                 true, VisualEngine::gainReduction };
    }

private:
    CompressorPro comp;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CompPlugin(); }
