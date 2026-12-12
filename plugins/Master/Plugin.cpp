#include <JuceHeader.h>
using namespace xalza;

/** XAZA MASTER: one-window mastering chain.
    EQ (low shelf, mid bell, high shelf) -> glue compressor -> stereo (width + mono bass)
    -> [4x oversampled] saturation -> look-ahead true-peak limiter. Each module can be bypassed. */
class MasterPlugin : public PluginBase
{
public:
    static constexpr double lookaheadMs = 1.5;
    MasterPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (boolParam ("eqOn", "EQ", true));
        l.add (floatParam ("lowGain", "Low", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (floatParam ("midFreq", "Mid freq", 200.0f, 8000.0f, 1500.0f, "Hz", 0, 1500.0f));
        l.add (floatParam ("midGain", "Mid", -12.0f, 12.0f, 0.0f, "dB", 1));
        l.add (floatParam ("highGain", "High", -12.0f, 12.0f, 0.0f, "dB", 1));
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
        xover.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch }, 2);
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) ch, 2,
                 juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os->initProcessing ((size_t) block);
        dcBlock.reset();
        dcBlock.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, sr * (double) os->getOversamplingFactor(), 8.0, 0.707, 0.0));
        const int factor = (int) os->getOversamplingFactor();
        const int baseLookahead = juce::jmax (1, (int) std::round (lookaheadMs * 0.001 * sr));
        limiter.prepare (sr * factor, ch, 1000.0 * baseLookahead / sr);
        setLatencySamples ((int) os->getLatencyInSamples() + baseLookahead);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        juce::dsp::AudioBlock<float> block (buffer);

        if (flag ("eqOn"))
            for (int b = 0; b < 3; ++b) { eq[(size_t) b].setCoeffs (eqCoeffs (b, fs)); eq[(size_t) b].process (block); }

        if (flag ("compOn"))
        {
            comp.thresholdDb = param ("compThr");
            comp.ratio = param ("compRatio");
            comp.setTimes (param ("compAttack"), param ("compRelease"));
            reportGainReduction (comp.process (block));
        }

        if (flag ("widthOn") && ch >= 2)
        {
            const float monoHz = param ("monoBass"), w = param ("width") * 0.01f;
            const bool mono = monoHz > 21.0f;
            xover.setFrequency (0, juce::jmax (30.0f, monoHz));
            xover.process (buffer);
            for (int b = 0; b < 2; ++b)
            {
                const float bw = (b == 0 && mono) ? 0.0f : w;
                auto* l = xover.getBand (b).getWritePointer (0);
                auto* r = xover.getBand (b).getWritePointer (1);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]) * bw;
                    l[i] = m + s; r[i] = m - s;
                }
            }
            xover.sum (buffer, n);
        }

        block.multiplyBy (juce::Decibels::decibelsToGain (param ("gain")));
        auto up = os->processSamplesUp (block);
        if (flag ("satOn"))
        {
            const float drive = juce::Decibels::decibelsToGain (param ("satDrive"));
            const auto type = (shaper::Type) choice ("satType");
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i) d[i] = dcBlock.process ((int) c, shaper::apply (type, d[i] * drive) / drive);
            }
        }
        limiter.setCeiling (juce::Decibels::decibelsToGain (param ("ceiling")));
        limiter.setReleaseMs (param ("release"));
        limiter.setAutoRelease (0.5f);
        limiter.process (up);
        os->processSamplesDown (block);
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

    EditorSpec editorSpec() const override
    {
        return { "Master", "Complete mastering chain",
                 { { "EQ", { "eqOn", "lowGain", "midFreq", "midGain", "highGain" } },
                   { "Compressor", { "compOn", "compThr", "compRatio", "compAttack", "compRelease" } },
                   { "Stereo", { "widthOn", "width", "monoBass" } },
                   { "Saturation", { "satOn", "satDrive", "satType" } },
                   { "Limiter", { "gain", "ceiling", "release" } } },
                 true, VisualEngine::loudness };
    }

private:
    double fs = 48000.0;
    std::array<Biquad, 3> eq;
    Compressor comp;
    Crossover xover;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    Biquad dcBlock;   // removes the offset of the asymmetric (tube) curve
    LookaheadLimiter limiter;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterPlugin(); }
