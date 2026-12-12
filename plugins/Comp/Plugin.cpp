#include <JuceHeader.h>
using namespace xalza;

/** XAZA COMP: mastering bus compressor (glue). Soft knee, sidechain HPF, parallel mix. */
class CompPlugin : public PluginBase
{
public:
    CompPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("threshold", "Threshold", -40.0f, 0.0f, -14.0f, "dB", 1));
        l.add (floatParam ("ratio", "Ratio", 1.0f, 10.0f, 2.0f, ":1", 1, 3.0f));
        l.add (floatParam ("attack", "Attack", 0.1f, 100.0f, 10.0f, "ms", 1, 10.0f));
        l.add (floatParam ("release", "Release", 10.0f, 1200.0f, 120.0f, "ms", 0, 150.0f));
        l.add (floatParam ("knee", "Knee", 0.0f, 12.0f, 6.0f, "dB", 1));
        l.add (floatParam ("scHpf", "SC HPF", 10.0f, 300.0f, 60.0f, "Hz", 0, 60.0f));
        l.add (floatParam ("makeup", "Makeup", 0.0f, 18.0f, 0.0f, "dB", 1));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        return l;
    }

    void prepareDsp (double sr, int, int ch) override { comp.prepare (sr, ch); }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        comp.thresholdDb = param ("threshold");
        comp.ratio = param ("ratio");
        comp.kneeDb = param ("knee");
        comp.makeupDb = param ("makeup");
        comp.mix = param ("mix") * 0.01f;
        comp.setTimes (param ("attack"), param ("release"));
        comp.setSidechainHighPass (param ("scHpf"));
        juce::dsp::AudioBlock<float> block (buffer);
        reportGainReduction (comp.process (block));
    }

    EditorSpec editorSpec() const override
    {
        return { "Comp", "Mastering bus compressor",
                 { { "Compressor", { "threshold", "ratio", "attack", "release", "knee" } },
                   { "Sidechain / output", { "scHpf", "makeup", "mix" } } },
                 true, VisualEngine::gainReduction };
    }

private:
    Compressor comp;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CompPlugin(); }
