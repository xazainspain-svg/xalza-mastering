#pragma once

namespace xalza
{
/** Base for the single-purpose spectral plugins (resonances, expansion, impact, micro-dynamics,
    stereo corrector, reference match). Owns the STFT shaper, the latency-aligned dry path,
    delta / mix / output (smoothed) and the optional Linked / Mid / Side mode.
    Subclasses fill the shaper settings in configure(). Required params: delta, mix, output.
    Optional: mode (Linked / Mid / Side), latency (Standard / Low). Latency = FFT size. */
class SpectralPluginBase : public PluginBase
{
public:
    using PluginBase::PluginBase;

    virtual void configure (SpectralShaper::Settings&) = 0;
    /** Optional hook before processing (input analysis). Audio thread. */
    virtual void analyseInput (const juce::AudioBuffer<float>&) {}

    void prepareDsp (double sr, int block, int ch) override
    {
        const auto* lowParam = state.getRawParameterValue ("latency");
        shaper.prepare (sr, ch, lowParam != nullptr && lowParam->load() > 0.5f);
        const int lat = shaper.getLatencySamples();
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples (shaper.getMaxLatencySamples() + 1);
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
        if (hasParam ("latency") && (choice ("latency") == 1) != shaper.isLowLatency())
        {   // Standard <-> Low latency: no allocation; the host is told the new latency
            shaper.setLowLatency (choice ("latency") == 1);
            dryDelay.reset();
            dryDelay.setDelay ((float) shaper.getLatencySamples());
            setLatencySamples (shaper.getLatencySamples());
        }
        for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
        analyseInput (buffer);

        SpectralShaper::Settings s;
        s.depth = 0.0f;
        configure (s);
        const int mode = state.getParameter ("mode") != nullptr ? choice ("mode") : 0;
        const bool ms = mode > 0 && ch > 1;
        s.active[0] = ! ms || mode == 1;
        s.active[1] = ! ms || mode == 2;
        s.msInput = ms;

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

    /** The CRT's Equalizer mode shows the live gain curve. */
    void addVisualHooks (VisualSources& src) override
    {
        src.eqResponseDb = [this] (float hz) { return shaper.reductionAt (hz); };
        src.eqNodes = [] { return std::vector<EqNode>{}; };
        src.setEqNode = [] (int, float, float) {};
    }

    // shared parameter helpers
    static void addFocus (juce::AudioProcessorValueTreeState::ParameterLayout& l)
    {
        l.add (floatParam ("lowHz", "Low focus", 20.0f, 2000.0f, 20.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("highHz", "High focus", 1000.0f, 20000.0f, 20000.0f, "Hz", 0, 6000.0f));
    }
    static void addTimes (juce::AudioProcessorValueTreeState::ParameterLayout& l, float attack, float release)
    {
        l.add (floatParam ("attack", "Attack", 0.5f, 50.0f, attack, "ms", 1, 5.0f));
        l.add (floatParam ("release", "Release", 10.0f, 500.0f, release, "ms", 0, 80.0f));
    }
    static void addMode (juce::AudioProcessorValueTreeState::ParameterLayout& l)
    {
        l.add (choiceParam ("mode", "Mode", { "Linked", "Mid", "Side" }, 0));
    }
    static void addOutput (juce::AudioProcessorValueTreeState::ParameterLayout& l)
    {
        l.add (boolParam ("delta", "Delta", false));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (choiceParam ("latency", "Latency", { "Standard", "Low" }, 0));
    }
    void readFocus (SpectralShaper::Settings& s) const
    {
        s.lowHz = param ("lowHz");
        s.highHz = juce::jmax (param ("highHz"), s.lowHz * 1.5f);
    }
    void readTimes (SpectralShaper::Settings& s) const
    {
        s.attackMs = param ("attack");
        s.releaseMs = param ("release");
    }

protected:
    SpectralShaper shaper;

private:
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 16385 };
    juce::SmoothedValue<float> mixGain, outGain;
};
} // namespace xalza
