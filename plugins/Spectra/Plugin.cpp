#include <JuceHeader.h>
using namespace xalza;

/** XAZA SPECTRA: dynamic spectral EQ. STFT resonance suppressor + spectrum compressor with
    focus range, tilt, linked / mid / side detection, delta and mix. The live reduction curve
    is drawn on the CRT (Equalizer mode). Latency = FFT size (2048 / 4096 / 8192 by sample rate). */
class SpectraPlugin : public PluginBase
{
public:
    SpectraPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("sharpness", "Sharpness", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("selectivity", "Selectivity", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("compress", "Compress", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("attack", "Attack", 0.5f, 50.0f, 5.0f, "ms", 1, 5.0f));
        l.add (floatParam ("release", "Release", 10.0f, 500.0f, 80.0f, "ms", 0, 80.0f));
        l.add (floatParam ("lowHz", "Low focus", 20.0f, 2000.0f, 20.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("highHz", "High focus", 1000.0f, 20000.0f, 20000.0f, "Hz", 0, 6000.0f));
        l.add (floatParam ("tilt", "Tilt", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (choiceParam ("mode", "Mode", { "Linked", "Mid", "Side" }, 0));
        l.add (boolParam ("delta", "Delta", false));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        shaper.prepare (sr, ch);
        const int lat = shaper.getLatencySamples();
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples (lat + 1);
        dryDelay.setDelay ((float) lat);
        dryDelay.reset();
        mixGain.reset (sr, 0.05);
        outGain.reset (sr, 0.05);
        mixGain.setCurrentAndTargetValue (param ("mix") * 0.01f);
        outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        setLatencySamples (lat);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (dry.getNumSamples() < n) dry.setSize (ch, n, false, false, true);
        for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);

        SpectralShaper::Settings s;
        s.depth = param ("depth") * 0.01f;
        s.sharpness = param ("sharpness") * 0.01f;
        s.selectivity = param ("selectivity") * 0.01f;
        s.compress = param ("compress") * 0.01f;
        s.attackMs = param ("attack");
        s.releaseMs = param ("release");
        s.lowHz = param ("lowHz");
        s.highHz = juce::jmax (param ("highHz"), s.lowHz * 1.5f);
        s.tilt = param ("tilt") * 0.01f;
        const int mode = choice ("mode");
        const bool ms = mode > 0 && ch > 1;
        s.active[0] = ! ms || mode == 1;
        s.active[1] = ! ms || mode == 2;

        juce::dsp::AudioBlock<float> block (buffer);
        if (ms) midside::encode (block);
        shaper.process (block, s);
        if (ms) midside::decode (block);
        reportGainReduction (shaper.popDeepest());

        mixGain.setTargetValue (param ("mix") * 0.01f);
        outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        const bool delta = flag ("delta");
        for (int i = 0; i < n; ++i)
        {
            const float m = mixGain.getNextValue(), o = outGain.getNextValue();
            for (int c = 0; c < ch; ++c)
            {
                dryDelay.pushSample (c, dry.getSample (c, i));
                const float d = dryDelay.popSample (c), w = buffer.getSample (c, i);
                buffer.setSample (c, i, delta ? (d - w) : (w * m + d * (1.0f - m)) * o);
            }
        }
    }

    void addVisualHooks (VisualSources& src) override
    {
        src.eqResponseDb = [this] (float hz) { return shaper.reductionAt (hz); };
        src.eqNodes = [] { return std::vector<EqNode>{}; };
        src.setEqNode = [] (int, float, float) {};
    }

    EditorSpec editorSpec() const override
    {
        return { "Spectra", "Dynamic spectral equaliser",
                 { { "Resonances", { "depth", "sharpness", "selectivity" } },
                   { "Spectrum", { "compress", "attack", "release" } },
                   { "Focus", { "lowHz", "highHz", "tilt", "mode" } },
                   { "Output", { "delta", "mix", "output" } } },
                 true, VisualEngine::equalizer };
    }

private:
    SpectralShaper shaper;
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 8193 };
    juce::SmoothedValue<float> mixGain, outGain;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpectraPlugin(); }
