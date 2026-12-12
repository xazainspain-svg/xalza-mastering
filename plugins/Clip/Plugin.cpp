#include <JuceHeader.h>
using namespace xalza;

/** XAZA CLIP: 16x linear-phase oversampled, ADAA anti-aliased soft/hard clipper with drive and parallel mix,
    followed by a base-rate true-peak safety stage so the output never exceeds the ceiling in dBTP. */
class ClipPlugin : public PluginBase
{
public:
    ClipPlugin() : PluginBase (layout(), false) {}   // peak tool: the ceiling sets the level (like a limiter)

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("drive", "Drive", 0.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("ceiling", "Ceiling", -12.0f, 0.0f, -0.3f, "dB", 1));
        l.add (floatParam ("knee", "Softness", 0.0f, 100.0f, 30.0f, "%", 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 6.0f, 0.0f, "dB", 1));
        l.add (boolParam ("delta", "Delta", false));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        os.prepare (ch, sr <= 50000.0 ? 16 : (sr <= 100000.0 ? 8 : 4), 64, block, 1.0, 10.0, Adaa1::latency());   // hard clipping needs the headroom
        adaa.prepare (ch);
        safety.prepare (sr, ch, 1.0, true);
        safety.setReleaseMs (15.0f);
        safety.setAutoRelease (0.0f);
        const auto latency = os.getLatencyInSamples() + safety.getLatencySamples();
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples (os.getLatencyInSamples() + 1);
        dryDelay.setDelay ((float) os.getLatencyInSamples());
        setLatencySamples (latency);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const auto n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (dry.getNumSamples() < n) dry.setSize (ch, n, false, false, true);
        applyGainRamp (buffer, "drive");
        for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);

        clipper.threshold = juce::Decibels::decibelsToGain (param ("ceiling"));
        clipper.knee = param ("knee") * 0.01f * 0.9f;
        juce::dsp::AudioBlock<float> block (buffer);
        auto up = os.processSamplesUp (block);
        // anti-derivative anti-aliasing on top of the 16x oversampling (harmonics above the oversampled Nyquist)
        auto f = [this] (double x) { return (double) clipper.processSample ((float) x); };
        auto F = [this] (double x) { return clipper.antiderivative (x); };
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i) d[i] = adaa.process ((int) c, d[i], f, F);
        }
        os.processSamplesDown (block);

        // latency-aligned dry path for mix and delta
        float deepest = 0.0f;
        const float mix = param ("mix") * 0.01f;
        const bool delta = flag ("delta");
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i)
            {
                dryDelay.pushSample (c, dry.getSample (c, i));
                const auto d = dryDelay.popSample (c);
                const auto wet = buffer.getSample (c, i);
                if (std::abs (d) > 1.0e-4f) deepest = juce::jmin (deepest, juce::Decibels::gainToDecibels (std::abs (wet) / std::abs (d) + 1.0e-6f));
                buffer.setSample (c, i, delta ? d - wet : wet * mix + d * (1.0f - mix));
            }
        reportGainReduction (juce::jmax (-24.0f, deepest));
        applyGainRamp (buffer, "output");
        // true-peak safety (passes the delta signal through with the same latency)
        safety.setCeiling (delta ? 64.0f : clipper.threshold);
        safety.process (block);
    }

    EditorSpec editorSpec() const override
    {
        return { "Clip", "Oversampled clipper",
                 { { "Clipper", { "drive", "ceiling", "knee" } }, { "Output", { "mix", "output", "delta" } } },
                 true, VisualEngine::oscilloscope };
    }

private:
    LinearOversampler os;
    LookaheadLimiter safety;
    SoftClipper clipper;
    Adaa1 adaa;
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1024 };
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClipPlugin(); }
