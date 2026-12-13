#include <JuceHeader.h>
using namespace xalza;

/** XAZA MASTER: one-window mastering chain.
    EQ (low shelf, mid bell, high shelf) -> glue compressor -> stereo (width + mono bass)
    -> [8x linear-phase oversampled] saturation -> base-rate true-peak limiter.
    Width scales only the side signal (mid is never filtered, so neutral settings are a pure delay). Each module can be bypassed. */
class MasterPlugin : public PluginBase
{
public:
    static constexpr double lookaheadMs = 1.5;
    MasterPlugin() : PluginBase (layout(), false) {}   // ends in a limiter: sets the level itself

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (boolParam ("eqOn", "EQ", true));
        l.add (floatParam ("lowGain", "Low", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (floatParam ("midFreq", "Mid freq", 200.0f, 8000.0f, 1500.0f, "Hz", 0, 1500.0f));
        l.add (floatParam ("midGain", "Mid", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (floatParam ("highGain", "High", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (choiceParam ("lowRoute", "Low route", { "Stereo", "Mid", "Side" }, 0));
        l.add (choiceParam ("midRoute", "Mid route", { "Stereo", "Mid", "Side" }, 0));
        l.add (choiceParam ("highRoute", "High route", { "Stereo", "Mid", "Side" }, 0));
        l.add (boolParam ("compOn", "Comp", true));
        l.add (floatParam ("compThr", "Threshold", -40.0f, 0.0f, -12.0f, "dB", 1));
        l.add (floatParam ("compRatio", "Ratio", 1.0f, 8.0f, 1.5f, ":1", 1, 2.5f));
        l.add (floatParam ("compAttack", "Attack", 0.1f, 100.0f, 30.0f, "ms", 1, 10.0f));
        l.add (floatParam ("compRelease", "Release", 10.0f, 1200.0f, 200.0f, "ms", 0, 150.0f));
        l.add (boolParam ("widthOn", "Stereo", true));
        l.add (floatParam ("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("monoBass", "Mono bass", 20.0f, 300.0f, 20.0f, "Hz", 0, 100.0f));
        l.add (boolParam ("satOn", "Sat", false));
        l.add (floatParam ("satDrive", "Drive", 0.0f, 12.0f, 3.0f, "dB", 1));
        l.add (choiceParam ("satType", "Type", { "Tape", "Tube", "Transistor" }, 0));
        l.add (floatParam ("gain", "Gain", 0.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("ceiling", "Ceiling", -12.0f, 0.0f, -1.0f, "dB", 1));
        l.add (floatParam ("release", "Release", 1.0f, 1000.0f, 60.0f, "ms", 0, 60.0f));
        l.add (choiceParam ("latency", "Latency", { "Standard", "Low" }, 0));
        return l;
    }

    BiquadCoeffs eqCoeffs (int b, double sr) const
    {
        if (b == 0) return BiquadCoeffs::make (BiquadCoeffs::lowShelf, sr, 100.0, 0.71, param ("lowGain"));
        if (b == 1) return BiquadCoeffs::make (BiquadCoeffs::peak, sr, param ("midFreq"), 0.8, param ("midGain"));
        return BiquadCoeffs::make (BiquadCoeffs::highShelf, sr, 10000.0, 0.71, param ("highGain"));
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        for (auto& f : eq) f.reset();
        comp.prepare (sr, ch);
        comp.kneeDb = 6.0f;
        for (auto& f : sideHp) f.reset();
        const int factor = sr <= 50000.0 ? 8 : (sr <= 100000.0 ? 4 : 2);
        // Standard: 64-tap oversampler + 1.5 ms look-ahead, 96-tap detector (187 samples at 48 kHz)
        // Low: 32-tap oversampler (flat to 20 kHz) + 0.5 ms look-ahead, 32-tap detector (75 samples)
        oss[0].prepare (ch, factor, 64, block);
        oss[1].prepare (ch, factor, 32, block, 1.0, 7.0);
        dcBlock.prepare (sr * factor, ch);
        lims[0].prepare (sr, ch, lookaheadMs, true);
        lims[1].prepare (sr, ch, 0.5, true, 32);
        const auto* lowParam = state.getRawParameterValue ("latency");
        low = lowParam != nullptr && lowParam->load() > 0.5f;
        setLatencySamples (oss[low].getLatencyInSamples() + lims[low].getLatencySamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        if ((choice ("latency") == 1) != low)
        {
            low = choice ("latency") == 1;
            oss[low].reset(); lims[low].reset();
            setLatencySamples (oss[low].getLatencyInSamples() + lims[low].getLatencySamples());
        }
        auto& os = oss[low];
        auto& limiter = lims[low];
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        juce::dsp::AudioBlock<float> block (buffer);

        if (flag ("eqOn"))
        {
            const char* routes[] = { "lowRoute", "midRoute", "highRoute" };
            for (int b = 0; b < 3; ++b)
            {
                eq[(size_t) b].setCoeffs (eqCoeffs (b, fs));
                const int route = choice (routes[b]);
                if (route == 0 || ch < 2) { eq[(size_t) b].process (block); continue; }
                midside::encode (block);
                eq[(size_t) b].process (block.getSingleChannelBlock (route == 1 ? 0 : 1));
                midside::decode (block);
            }
        }

        if (flag ("compOn"))
        {
            comp.thresholdDb = param ("compThr");
            comp.ratio = param ("compRatio");
            comp.attackMs = param ("compAttack");
            comp.releaseMs = param ("compRelease");
            reportGainReduction (comp.process (block));
        }

        if (flag ("widthOn") && ch >= 2)
        {
            const float monoHz = param ("monoBass"), w = param ("width") * 0.01f;
            const bool mono = monoHz > 21.0f;
            if (mono)
                for (auto& f : sideHp) f.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, monoHz, 0.7071, 0.0));
            auto* l = buffer.getWritePointer (0);
            auto* r = buffer.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                float s = 0.5f * (l[i] - r[i]);
                if (mono) s = sideHp[1].process (0, sideHp[0].process (0, s));
                s *= w;
                l[i] = m + s; r[i] = m - s;
            }
        }

        applyGainRamp (buffer, "gain");
        auto up = os.processSamplesUp (block);
        if (flag ("satOn"))
        {
            const float drive = juce::Decibels::decibelsToGain (param ("satDrive"));
            const auto type = (shaper::Type) choice ("satType");
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i) { const auto y = shaper::apply (type, d[i] * drive) / drive; d[i] = type == shaper::tube ? dcBlock.process ((int) c, y) : y; }
            }
        }
        limiter.setCeiling (juce::Decibels::decibelsToGain (param ("ceiling")));
        limiter.setReleaseMs (param ("release"));
        limiter.setHoldMs (juce::jmin (10.0f, param ("release")));
        limiter.setAutoRelease (0.5f);
        os.processSamplesDown (block);
        limiter.process (block);
        reportGainReduction (juce::Decibels::gainToDecibels (limiter.popMinGain(), -60.0f));
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            double db = 0;
            for (int b = 0; b < 3; ++b) db += eqCoeffs (b, sr).magnitudeDb (hz, sr);
            return (float) db;
        };
        s.eqNodes = [this]
        {
            return std::vector<EqNode> { { 100.0f, param ("lowGain"), true },
                                         { param ("midFreq"), param ("midGain"), true },
                                         { 10000.0f, param ("highGain"), true } };
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            const char* gains[] = { "lowGain", "midGain", "highGain" };
            auto set = [this] (const char* id, float v)
            {
                if (auto* p = state.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
            };
            set (gains[juce::jlimit (0, 2, i)], db);
            if (i == 1) set ("midFreq", hz);
        };
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Streaming Polish", { { "lowGain", 1.0f }, { "highGain", 1.5f }, { "compThr", -16.0f }, { "compRatio", 1.5f }, { "monoBass", 100.0f }, { "gain", 4.0f } } },
            { "Warm Analog", { { "lowGain", 1.5f }, { "highGain", -0.5f }, { "satOn", 1.0f }, { "satDrive", 3.0f }, { "satType", 1.0f }, { "gain", 4.0f } } },
            { "Loud Modern", { { "highGain", 2.0f }, { "compThr", -18.0f }, { "compRatio", 2.0f }, { "satOn", 1.0f }, { "satDrive", 4.0f }, { "gain", 8.0f }, { "width", 110.0f }, { "monoBass", 120.0f } } },
            { "Gentle Glue", { { "compThr", -14.0f }, { "compRatio", 1.3f }, { "gain", 2.0f } } },
            { "Wide & Bright", { { "highGain", 2.5f }, { "width", 125.0f }, { "monoBass", 110.0f }, { "gain", 3.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Master", "Complete mastering chain",
                 { { "EQ", { "eqOn", "lowGain", "midFreq", "midGain", "highGain", "lowRoute", "midRoute", "highRoute" } },
                   { "Compressor", { "compOn", "compThr", "compRatio", "compAttack", "compRelease" } },
                   { "Stereo", { "widthOn", "width", "monoBass" } },
                   { "Saturation", { "satOn", "satDrive", "satType" } },
                   { "Limiter", { "gain", "ceiling", "release", "latency" } } },
                 true, VisualEngine::loudness };
    }

private:
    double fs = 48000.0;
    std::array<Biquad, 3> eq;
    CompressorPro comp;
    std::array<Biquad, 2> sideHp;   // LR4 high-pass on the side only (mono bass)
    LinearOversampler oss[2];
    bool low = false;
    DcBlocker dcBlock;   // removes the offset of the asymmetric (tube) curve only
    LookaheadLimiter lims[2];
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterPlugin(); }
