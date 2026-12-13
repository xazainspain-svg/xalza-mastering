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
        l.add (choiceParam ("latency", "Latency", { "Standard", "Low" }, 0));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        // Standard: 64-tap oversampler + 1 ms safety look-ahead, 96-tap detector (163 samples at 48 kHz)
        // Low: 32-tap oversampler (flat to 20 kHz) + 0.5 ms look-ahead, 32-tap detector (75 samples)
        const int factor = sr <= 50000.0 ? 16 : (sr <= 100000.0 ? 8 : 4);   // hard clipping needs the headroom
        oss[0].prepare (ch, factor, 64, block, 1.0, 10.0, Adaa1::latency());
        oss[1].prepare (ch, factor, 32, block, 1.0, 7.0, Adaa1::latency());
        adaa.prepare (ch);
        safeties[0].prepare (sr, ch, 1.0, true);
        safeties[1].prepare (sr, ch, 0.5, true, 32);
        for (auto& s : safeties) { s.setReleaseMs (15.0f); s.setAutoRelease (0.0f); }
        dry.setSize (ch, block);
        dryDelay.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
        dryDelay.setMaximumDelayInSamples (oss[0].getLatencyInSamples() + 1);
        const auto* lowParam = state.getRawParameterValue ("latency");
        applyLatencyMode (lowParam != nullptr && lowParam->load() > 0.5f);
    }

    void applyLatencyMode (bool newLow)
    {
        low = newLow;
        oss[low].reset(); safeties[low].reset(); adaa.reset();
        dryDelay.reset();
        dryDelay.setDelay ((float) oss[low].getLatencyInSamples());
        setLatencySamples (oss[low].getLatencyInSamples() + safeties[low].getLatencySamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        if ((choice ("latency") == 1) != low) applyLatencyMode (choice ("latency") == 1);
        auto& os = oss[low];
        auto& safety = safeties[low];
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

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Transparent Peaks", { { "drive", 2.0f }, { "ceiling", -1.0f }, { "knee", 40.0f } } },
            { "Loud Master", { { "drive", 6.0f }, { "ceiling", -1.0f }, { "knee", 30.0f } } },
            { "Hard Clip Drums", { { "drive", 8.0f }, { "ceiling", -0.5f }, { "knee", 0.0f } } },
            { "Soft Saturated", { { "drive", 5.0f }, { "ceiling", -1.0f }, { "knee", 90.0f } } },
            { "Parallel Crunch", { { "drive", 12.0f }, { "ceiling", -3.0f }, { "knee", 20.0f }, { "mix", 30.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Clip", "Oversampled clipper",
                 { { "Clipper", { "drive", "ceiling", "knee" } }, { "Output", { "mix", "output", "delta", "latency" } } },
                 true, VisualEngine::oscilloscope };
    }

private:
    LinearOversampler oss[2];
    LookaheadLimiter safeties[2];
    bool low = false;
    SoftClipper clipper;
    Adaa1 adaa;
    juce::AudioBuffer<float> dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1024 };
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClipPlugin(); }
