#include <JuceHeader.h>
using namespace xalza;

/** XAZA SAT: oversampled (8x at 44.1/48 kHz), ADAA anti-aliased harmonic saturation. Tape / tube / transistor / fold curves,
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
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        const int factor = sr <= 50000.0 ? 8 : (sr <= 100000.0 ? 4 : 2);
        os.prepare (ch, factor, 64, block, 1.0, 10.0, Adaa1::latency());
        adaa.prepare (ch);
        dcBlock.prepare (sr * factor, ch);
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples ((int) os.getLatencyInSamples() + 1);
        dryDelay.setDelay (os.getLatencyInSamples());
        pre.reset(); post.reset();
        setLatencySamples ((int) os.getLatencyInSamples());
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
        // drive ramps per (oversampled) sample; level compensation is PluginBase's auto gain
        const float driveA = juce::Decibels::decibelsToGain (paramStart ("drive")), driveB = juce::Decibels::decibelsToGain (param ("drive"));
        const auto type = (shaper::Type) choice ("type");
        auto up = os.processSamplesUp (block);
        const auto upN = up.getNumSamples();
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < upN; ++i)
            {
                const auto drive = driveA + (driveB - driveA) * (float) (i + 1) / (float) upN;
                const auto x = d[i] * drive;
                // ADAA where the curve has a closed-form antiderivative; the transistor curve goes through
                // the same filter (f(x) itself as "F'" via the midpoint path) so latency and response match
                const auto y = shaper::hasAntiderivative (type)
                    ? adaa.process ((int) c, x, [type] (double v) { return (double) shaper::apply (type, (float) v); },
                                                [type] (double v) { return shaper::antiderivative (type, v); })
                    : adaa.processPlain ((int) c, shaper::apply (type, x));
                d[i] = type == shaper::tube ? dcBlock.process ((int) c, y) : y;
            }
        }
        os.processSamplesDown (block);
        post.process (block);

        const float mix = param ("mix") * 0.01f;
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i)
            {
                dryDelay.pushSample (c, dry.getSample (c, i));
                const auto d = dryDelay.popSample (c);
                buffer.setSample (c, i, buffer.getSample (c, i) * mix + d * (1.0f - mix));
            }
        applyGainRamp (buffer, "output");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Tape Glue", { { "drive", 4.0f }, { "type", 0.0f } } },
            { "Tube Warmth", { { "drive", 6.0f }, { "type", 1.0f }, { "tone", -20.0f } } },
            { "Transistor Edge", { { "drive", 8.0f }, { "type", 2.0f }, { "tone", 20.0f } } },
            { "Subtle Master", { { "drive", 2.0f }, { "type", 0.0f }, { "mix", 60.0f } } },
            { "Fold FX", { { "drive", 10.0f }, { "type", 3.0f }, { "mix", 40.0f } } },
            { "Bright Harmonics", { { "drive", 6.0f }, { "type", 0.0f }, { "tone", 60.0f } } },
        };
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
    LinearOversampler os;
    Adaa1 adaa;
    DcBlocker dcBlock;   // removes the offset of the asymmetric (tube) curve only
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 256 };
    Biquad pre, post;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SatPlugin(); }
