#include <JuceHeader.h>
using namespace xalza;

/** XAZA SAT: oversampled (4x) harmonic saturation. Tape / tube / transistor / fold curves,
    pre/de-emphasis tone tilt, auto gain and a latency-aligned parallel mix. */
class SatPlugin : public PluginBase
{
public:
    SatPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("drive", "Drive", 0.0f, 24.0f, 6.0f, "dB", 1));
        l.add (choiceParam ("type", "Type", { "Tape", "Tube", "Transistor", "Fold" }, 0));
        l.add (floatParam ("tone", "Tone", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (boolParam ("autoGain", "Auto gain", true));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) ch, 2,
                 juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os->initProcessing ((size_t) block);
        dcBlock.reset();
        dcBlock.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, sr * (double) os->getOversamplingFactor(), 8.0, 0.707, 0.0));
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples ((int) os->getLatencyInSamples() + 1);
        dryDelay.setDelay (os->getLatencyInSamples());
        pre.reset(); post.reset();
        setLatencySamples ((int) os->getLatencyInSamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (dry.getNumSamples() < n) dry.setSize (ch, n, false, false, true);
        for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);

        // tone: emphasise highs (or lows) into the shaper, undo it afterwards -> tilts the harmonics only
        const double tiltDb = param ("tone") * 0.06;   // +-6 dB
        pre.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highShelf, fs, 1500.0, 0.6, tiltDb));
        post.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highShelf, fs, 1500.0, 0.6, -tiltDb));

        juce::dsp::AudioBlock<float> block (buffer);
        pre.process (block);
        const float drive = juce::Decibels::decibelsToGain (param ("drive"));
        const auto type = (shaper::Type) choice ("type");
        const float comp = flag ("autoGain") ? 1.0f / std::sqrt (drive) : 1.0f;
        auto up = os->processSamplesUp (block);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                d[i] = dcBlock.process ((int) c, shaper::apply (type, d[i] * drive) * comp);
        }
        os->processSamplesDown (block);
        post.process (block);

        const float mix = param ("mix") * 0.01f, out = juce::Decibels::decibelsToGain (param ("output"));
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i)
            {
                dryDelay.pushSample (c, dry.getSample (c, i));
                const auto d = dryDelay.popSample (c);
                buffer.setSample (c, i, (buffer.getSample (c, i) * mix + d * (1.0f - mix)) * out);
            }
    }

    EditorSpec editorSpec() const override
    {
        return { "Sat", "Harmonic saturation",
                 { { "Saturation", { "drive", "type", "tone" } },
                   { "Output", { "autoGain", "mix", "output" } } },
                 false, VisualEngine::spectrum };
    }

private:
    double fs = 48000.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    Biquad dcBlock;   // removes the offset of the asymmetric (tube) curve
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 64 };
    Biquad pre, post;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SatPlugin(); }
