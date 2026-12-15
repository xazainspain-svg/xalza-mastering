#include <JuceHeader.h>
using namespace xalza;

/** XAZA SD1: sidechain ducker. Ducks the track when the external key (e.g. the kick) is above the
    threshold, or on a tempo-synced shape when no routing is available. Full band (a pure gain: with
    no ducking the output is the input, bit for bit), or lows / highs only through a Linkwitz-Riley
    24 dB/oct split (flat magnitude, crossover phase while a band mode is selected). Optional lookahead. Colour stage at the output (auto gain = the colour's level only). */
class DuckPlugin : public PluginBase
{
public:
    DuckPlugin() : PluginBase (layout(), Options { true, true, true }) {}

    static juce::StringArray lookaheadNames() { return { "Off", "1 ms", "3 ms", "5 ms" }; }
    static float lookaheadMs (int i) { const float v[] = { 0.0f, 1.0f, 3.0f, 5.0f }; return v[juce::jlimit (0, 3, i)]; }
    static juce::StringArray rateNames() { return { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/4 D", "1/8 D" }; }
    static double rateBeats (int i) { const double v[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 }; return v[juce::jlimit (0, 8, i)]; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("source", "Source", { "Sidechain", "Tempo" }, 0));
        l.add (floatParam ("threshold", "Threshold", -60.0f, 0.0f, -24.0f, "dB", 1));
        l.add (floatParam ("depth", "Depth", 0.0f, 48.0f, 10.0f, "dB", 1));
        l.add (floatParam ("attack", "Attack", 0.1f, 100.0f, 2.0f, "ms", 1, 10.0f));
        l.add (floatParam ("hold", "Hold", 0.0f, 500.0f, 20.0f, "ms", 0, 60.0f));
        l.add (floatParam ("release", "Release", 10.0f, 2000.0f, 180.0f, "ms", 0, 200.0f));
        l.add (choiceParam ("rate", "Rate", rateNames(), 2));
        l.add (choiceParam ("band", "Band", { "Full", "Lows", "Highs" }, 0));
        l.add (floatParam ("split", "Split", 40.0f, 2000.0f, 150.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("scHpf", "Key HPF", 20.0f, 2000.0f, 20.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("scLpf", "Key LPF", 100.0f, 20000.0f, 20000.0f, "Hz", 0, 2000.0f));
        l.add (choiceParam ("lookahead", "Lookahead", lookaheadNames(), 0));
        l.add (boolParam ("listen", "Key listen", false));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 0));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 35.0f, "%", 0));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        hp.reset(); lp.reset();
        lastHp = lastLp = -1.0f;
        split.prepare (sr);
        detector.prepare (sr, 0.010);
        amount = 0.0f;
        holdLeft = 0;
        freePpq = 0.0;
        delay.prepare (ch, (int) std::ceil (0.005 * sr) + 1);
        color.prepare (sr, block, ch);
        lastLookahead = -1;
        updateLookahead();
        gains.assign ((size_t) block, 1.0f);
        key.setSize (2, block);
    }

    void updateLookahead()
    {
        if (choice ("lookahead") == lastLookahead) return;
        lastLookahead = choice ("lookahead");
        const auto d = (int) std::round (lookaheadMs (lastLookahead) * 0.001 * fs);
        delay.setDelay (d);
        setLatencySamples (d + color.getLatencySamples());
    }

    /** Tempo shape: 0..1 duck amount at a position (seconds) inside the cycle. The attack happens
        before the beat, so the duck is full on the beat itself. */
    static float tempoShape (double t, double period, double att, double hold, double rel) noexcept
    {
        auto x = std::fmod (t + att, period);
        if (x < 0.0) x += period;
        if (x < att) return (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * x / att));
        x -= att;
        if (x < hold) return 1.0f;
        x -= hold;
        if (x < rel) return (float) (0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * x / rel));
        return 0.0f;
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        updateLookahead();
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (gains.size() < (size_t) n) return;
        const auto depth = param ("depth"), thr = param ("threshold");
        const auto att = param ("attack"), hold = param ("hold"), rel = param ("release");
        if (param ("scHpf") != lastHp) { lastHp = param ("scHpf"); hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, lastHp, 0.7071, 0.0)); }
        if (param ("scLpf") != lastLp) { lastLp = param ("scLpf"); lp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, lastLp, 0.7071, 0.0)); }
        const bool useHp = lastHp > 20.5f, useLp = lastLp < 19900.0f;
        split.setFrequency (param ("split"));
        float deepest = 0.0f;

        if (choice ("source") == 1)
        {
            // tempo: host position when playing, free-running at the host tempo otherwise
            const auto& tp = transport();
            const auto bpm = tp.bpm;
            const auto beats = rateBeats (choice ("rate"));
            const auto period = beats * 60.0 / bpm;
            double pos = tp.playing && tp.hasPpq ? tp.ppq : freePpq;
            const auto ppqPerSample = bpm / (60.0 * fs);
            // the audio is delayed by the lookahead: shift the shape by the same amount
            pos -= (double) delay.getDelay() * ppqPerSample;   // the colour stage delays gain and audio alike
            for (int i = 0; i < n; ++i)
            {
                const auto tSec = (pos + i * ppqPerSample) * 60.0 / bpm;
                const auto a = tempoShape (std::fmod (tSec, period), period,
                                           juce::jmin ((double) att * 0.001, period * 0.25),
                                           juce::jmin ((double) hold * 0.001, period * 0.25),
                                           juce::jmin ((double) rel * 0.001, period * 0.7));
                const auto gDb = -depth * a;
                gains[(size_t) i] = juce::Decibels::decibelsToGain (gDb, -200.0f);
                deepest = juce::jmin (deepest, gDb);
            }
            freePpq = (tp.playing && tp.hasPpq ? tp.ppq : freePpq) + n * ppqPerSample;
            if (flag ("listen"))
                buffer.clear();
        }
        else
        {
            const bool haveKey = hasSidechainSignal();
            const auto& src = sidechain();
            const int kch = haveKey ? juce::jmin (2, src.getNumChannels()) : 0;
            const auto ca = std::exp (-1.0f / (0.001f * att * (float) fs));
            const auto cr = std::exp (-1.0f / (0.001f * rel * (float) fs));
            const auto holdN = (int) (0.001f * hold * (float) fs);
            for (int i = 0; i < n; ++i)
            {
                float pk = 0.0f;
                for (int c = 0; c < kch; ++c)
                {
                    auto x = src.getSample (c, i);
                    if (useHp) x = hp.process (c, x);
                    if (useLp) x = lp.process (c, x);
                    key.setSample (c, i, x);
                    pk = juce::jmax (pk, std::abs (x));
                }
                // 6 dB soft knee centred on the threshold, on a ripple-free level
                const auto levelDb = juce::Decibels::gainToDecibels (detector.process (pk), -150.0f);
                const auto target = juce::jlimit (0.0f, 1.0f, (levelDb - thr) / 6.0f + 0.5f);
                if (target >= amount) { amount = target + (amount - target) * ca; holdLeft = holdN; }
                else if (holdLeft > 0) --holdLeft;
                else amount = target + (amount - target) * cr;
                const auto gDb = -depth * amount;
                gains[(size_t) i] = juce::Decibels::decibelsToGain (gDb, -200.0f);
                deepest = juce::jmin (deepest, gDb);
            }
            if (flag ("listen"))
            {
                if (kch == 0) buffer.clear();
                else for (int c = 0; c < ch; ++c) buffer.copyFrom (c, 0, key, juce::jmin (c, kch - 1), 0, n);
            }
        }

        delay.process (buffer);
        if (! flag ("listen"))
        {
            const auto band = choice ("band");
            for (int c = 0; c < ch; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    float low, high;
                    split.process (c, d[i], low, high);   // always running: no state jump when the band changes
                    const auto g = gains[(size_t) i];
                    d[i] = band == 0 ? d[i] * g : band == 1 ? g * low + high : low + g * high;
                }
            }
        }
        reportGainReduction (juce::jmax (-60.0f, deepest));
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), flag ("autoGain"));
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Kick > Bass (Lows)", { { "band", 1.0f }, { "split", 180.0f }, { "depth", 12.0f }, { "attack", 1.0f }, { "hold", 10.0f }, { "release", 120.0f }, { "scLpf", 200.0f }, { "lookahead", 1.0f } } },
            { "Kick > 808", { { "band", 0.0f }, { "depth", 18.0f }, { "attack", 0.5f }, { "hold", 15.0f }, { "release", 160.0f }, { "scLpf", 150.0f }, { "lookahead", 2.0f } } },
            { "Vocal > Music Bed", { { "band", 0.0f }, { "threshold", -36.0f }, { "depth", 4.0f }, { "attack", 20.0f }, { "hold", 100.0f }, { "release", 400.0f }, { "scHpf", 150.0f } } },
            { "Vocal > Synth Highs", { { "band", 2.0f }, { "split", 1500.0f }, { "threshold", -36.0f }, { "depth", 5.0f }, { "attack", 10.0f }, { "release", 250.0f } } },
            { "Tempo Pump 1/4", { { "source", 1.0f }, { "rate", 2.0f }, { "depth", 14.0f }, { "attack", 3.0f }, { "hold", 10.0f }, { "release", 220.0f } } },
            { "Tempo Pump 1/8 Lows", { { "source", 1.0f }, { "rate", 3.0f }, { "band", 1.0f }, { "split", 200.0f }, { "depth", 18.0f }, { "attack", 2.0f }, { "release", 110.0f } } },
        };
    }

    // auto gain compensates only the colour stage (ColorStage measures its own in/out), never the
    // ducking itself
    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    EditorSpec editorSpec() const override
    {
        return { "Duck", "Sidechain ducker",
                 { { "Trigger", { "source", "rate", "threshold", "lookahead" } },
                   { "Duck", { "depth", "attack", "hold", "release" } },
                   { "Band / key", { "band", "split", "scHpf", "scLpf", "listen" } },
                   { "Color", { "colorModel", "color", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0, freePpq = 0.0;
    int lastLookahead = -1, holdLeft = 0;
    float lastHp = -1.0f, lastLp = -1.0f, amount = 0.0f;
    Biquad hp, lp;
    Lr4Split split;
    SlidingMax detector;
    SampleDelay delay;
    std::vector<float> gains;
    juce::AudioBuffer<float> key;
    ColorStage color;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DuckPlugin(); }
