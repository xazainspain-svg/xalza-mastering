#include <JuceHeader.h>
using namespace xalza;

namespace
{
/** Zero-latency chain of EQ bands (stereo route) built on EqEngine::design: a changed band ramps
    its coefficients per sample across the sub-block, like the XAZA EQ8. */
template <int N>
struct BandChain
{
    std::array<EqEngine::Band, N> bands {}, cache {};
    std::array<std::array<Biquad, EqEngine::maxSections>, N> filters;
    double fs = 48000.0;

    void prepare (double sr) { fs = sr; reset(); }
    void reset() { for (auto& b : filters) for (auto& f : b) f.reset(); cache = {}; }

    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int ch = juce::jmin (2, buffer.getNumChannels()), n = buffer.getNumSamples();
        for (int bi = 0; bi < N; ++bi)
        {
            const auto& b = bands[(size_t) bi];
            if (! b.on) continue;
            std::array<BiquadCoeffs, EqEngine::maxSections> sec, from;
            const int ns = EqEngine::design (b, fs, sec);
            auto& c0 = cache[(size_t) bi];
            const bool changed = ! (c0 == b);
            const bool ramp = changed && c0.on && c0.shape == b.shape && c0.slope == b.slope;
            if (changed)
            {
                for (int s = 0; s < ns; ++s) { from[(size_t) s] = filters[(size_t) bi][(size_t) s].coeffs(); filters[(size_t) bi][(size_t) s].setCoeffs (sec[(size_t) s]); }
                c0 = b;
            }
            for (int c = 0; c < ch; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                for (int s = 0; s < ns; ++s)
                {
                    auto& f = filters[(size_t) bi][(size_t) s];
                    if (ramp)
                    {
                        const auto a = from[(size_t) s], z = sec[(size_t) s];
                        for (int i = 0; i < n; ++i)
                        {
                            const double t = (double) (i + 1) / n;
                            f.setCoeffs ({ a.b0 + (z.b0 - a.b0) * t, a.b1 + (z.b1 - a.b1) * t, a.b2 + (z.b2 - a.b2) * t,
                                           a.a1 + (z.a1 - a.a1) * t, a.a2 + (z.a2 - a.a2) * t });
                            d[i] = f.process (c, d[i]);
                        }
                    }
                    else
                        for (int i = 0; i < n; ++i) d[i] = f.process (c, d[i]);
                }
            }
        }
    }

    double responseDb (double hz) const
    {
        double db = 0.0;
        for (auto& b : bands) db += EqEngine::bandDb (b, hz, fs, false);
        return db;
    }
};

/** Click-free on/off: a 10 ms linear fade between the bypassed and processed signal. */
struct Fade
{
    float value = 0.0f, step = 0.001f;
    void prepare (double fs, bool on) { step = 1.0f / (0.010f * (float) fs); value = on ? 1.0f : 0.0f; }
    bool active (bool on) const noexcept { return on || value > 0.0f; }
    /** out = dry + (wet - dry) * fade, fade moving towards on/off per sample. */
    void mix (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& dry, bool on) noexcept
    {
        const int n = wet.getNumSamples(), ch = wet.getNumChannels();
        const auto target = on ? 1.0f : 0.0f;
        if (value == target && on) return;
        const auto start = value;
        for (int c = 0; c < ch; ++c)
        {
            auto v = start;
            auto* w = wet.getWritePointer (c);
            const auto* d = dry.getReadPointer (c);
            for (int i = 0; i < n; ++i)
            {
                v = on ? juce::jmin (1.0f, v + step) : juce::jmax (0.0f, v - step);
                w[i] = d[i] + (w[i] - d[i]) * v;
            }
            value = v;
        }
    }
};
} // namespace

/** XAZA CS1: mixing channel strip. Input trim and polarity, high/low cut, gate, 4-band EQ,
    compressor (five characters, EQ before or after), oversampled ADAA saturation, balance, width.
    A console colour stage (Tape / Tube / Console) is on by default; auto gain (on by default)
    matches the output loudness to the input. Every section switches with a 10 ms fade; with all
    sections and the colour off the strip is a clean delay of its fixed latency (62 samples @48k). */
class StripPlugin : public PluginBase
{
public:
    StripPlugin() : PluginBase (layout(), Options { true, true, false }) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("inTrim", "Trim", -24.0f, 24.0f, 0.0f, "dB", 1));
        l.add (boolParam ("invert", "Phase", false));
        l.add (boolParam ("hpfOn", "LC", false));
        l.add (floatParam ("hpf", "LC Hz", 20.0f, 1000.0f, 80.0f, "Hz", 0, 120.0f));
        l.add (choiceParam ("hpfSlope", "Slope", { "12", "24", "36", "48" }, 1));
        l.add (boolParam ("lpfOn", "HC", false));
        l.add (floatParam ("lpf", "HC Hz", 1000.0f, 22000.0f, 18000.0f, "Hz", 0, 8000.0f));

        l.add (boolParam ("gateOn", "Gate", false));
        l.add (floatParam ("gateThr", "Thr", -80.0f, 0.0f, -50.0f, "dB", 1));
        l.add (floatParam ("gateRange", "Range", 0.0f, 80.0f, 30.0f, "dB", 1));
        l.add (floatParam ("gateRelease", "Rel", 5.0f, 1000.0f, 120.0f, "ms", 0, 120.0f));

        l.add (floatParam ("lowG", "Low", -18.0f, 18.0f, 0.0f, "dB", 1));
        l.add (floatParam ("lowF", "Low Hz", 30.0f, 500.0f, 100.0f, "Hz", 0, 120.0f));
        l.add (floatParam ("lmG", "Lo-mid", -18.0f, 18.0f, 0.0f, "dB", 1));
        l.add (floatParam ("lmF", "LM Hz", 100.0f, 2000.0f, 400.0f, "Hz", 0, 450.0f));
        l.add (floatParam ("lmQ", "LM Q", 0.3f, 8.0f, 1.0f, "", 2, 1.2f));
        l.add (floatParam ("hmG", "Hi-mid", -18.0f, 18.0f, 0.0f, "dB", 1));
        l.add (floatParam ("hmF", "HM Hz", 600.0f, 10000.0f, 2500.0f, "Hz", 0, 2500.0f));
        l.add (floatParam ("hmQ", "HM Q", 0.3f, 8.0f, 1.0f, "", 2, 1.2f));
        l.add (floatParam ("highG", "High", -18.0f, 18.0f, 0.0f, "dB", 1));
        l.add (floatParam ("highF", "Hi Hz", 2000.0f, 20000.0f, 10000.0f, "Hz", 0, 8000.0f));

        l.add (boolParam ("compOn", "Comp", false));
        l.add (choiceParam ("compChar", "Character", CompressorPro::characterNames(), 1));
        l.add (floatParam ("compThr", "Threshold", -60.0f, 0.0f, -18.0f, "dB", 1));
        l.add (floatParam ("compRatio", "Ratio", 1.0f, 20.0f, 3.0f, ":1", 1, 3.0f));
        l.add (floatParam ("compAttack", "Comp att", 0.1f, 100.0f, 10.0f, "ms", 1, 10.0f));
        l.add (floatParam ("compRelease", "Comp rel", 10.0f, 2000.0f, 150.0f, "ms", 0, 150.0f));
        l.add (floatParam ("compMakeup", "Makeup", -12.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("compMix", "Comp mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (choiceParam ("order", "Order", { "EQ > Comp", "Comp > EQ" }, 0));

        l.add (boolParam ("satOn", "Sat", false));
        l.add (floatParam ("satDrive", "Drive", 0.0f, 24.0f, 6.0f, "dB", 1));
        l.add (choiceParam ("satType", "Type", { "Tape", "Tube" }, 0));

        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 2));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 35.0f, "%", 0));
        l.add (floatParam ("pan", "Balance", -100.0f, 100.0f, 0.0f, "", 0));
        l.add (floatParam ("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
        return l;
    }

    static constexpr int osTaps = 32;

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        channels = ch;
        hpChain.prepare (sr);
        lpChain.prepare (sr);
        eq.prepare (sr);
        gate.prepare (sr);
        comp.prepare (sr, ch);
        const int factor = sr <= 50000.0 ? 8 : (sr <= 100000.0 ? 4 : 2);
        os.prepare (ch, factor, osTaps, block, 1.0, 10.0, Adaa1::latency());
        adaa.prepare (ch);
        dcBlock.prepare (sr * factor, ch);
        satDry.prepare (ch, os.getLatencyInSamples());
        satDry.setDelay (os.getLatencyInSamples());
        color.prepare (sr, block, ch);
        setLatencySamples (os.getLatencyInSamples() + color.getLatencySamples());
        dry.setSize (ch, block);
        gateFade.prepare (sr, flag ("gateOn"));
        compFade.prepare (sr, flag ("compOn"));
        satFade.prepare (sr, flag ("satOn"));
        hpFade.prepare (sr, flag ("hpfOn"));
        lpFade.prepare (sr, flag ("lpfOn"));
        satPreroll = 0;
        satRunning = flag ("satOn");
        prevPanL = prevPanR = -1.0f;
    }

    void readBands()
    {
        auto& hp = hpChain.bands[0];
        hp.on = true; hp.shape = EqEngine::lowCut; hp.slope = choice ("hpfSlope") + 1; hp.hz = param ("hpf"); hp.q = 0.7071f;
        auto& lp = lpChain.bands[0];
        lp.on = true; lp.shape = EqEngine::highCut; lp.slope = 2; lp.hz = param ("lpf"); lp.q = 0.7071f;
        auto set = [] (EqEngine::Band& b, int shape, float hz, float g, float q) { b.on = true; b.shape = shape; b.hz = hz; b.gainDb = g; b.q = q; };
        set (eq.bands[0], EqEngine::lowShelf, param ("lowF"), param ("lowG"), 0.71f);
        set (eq.bands[1], EqEngine::bell, param ("lmF"), param ("lmG"), param ("lmQ"));
        set (eq.bands[2], EqEngine::bell, param ("hmF"), param ("hmG"), param ("hmQ"));
        set (eq.bands[3], EqEngine::highShelf, param ("highF"), param ("highG"), 0.71f);
    }

    void runComp (juce::AudioBuffer<float>& buffer)
    {
        const bool on = flag ("compOn");
        if (! compFade.active (on)) return;
        if (on && compFade.value == 0.0f) comp.reset();
        comp.character = choice ("compChar");
        comp.thresholdDb = param ("compThr");
        comp.ratio = param ("compRatio");
        comp.kneeDb = 6.0f;
        comp.attackMs = param ("compAttack");
        comp.releaseMs = param ("compRelease");
        comp.makeupDb = param ("compMakeup");
        comp.mix = param ("compMix") * 0.01f;
        copyDry (buffer);
        juce::dsp::AudioBlock<float> block (buffer);
        const auto g = comp.process (block);
        compFade.mix (buffer, dry, on);
        if (on && g < 0.0f) reportGainReduction (g);
    }

    void copyDry (const juce::AudioBuffer<float>& buffer)
    {
        for (int c = 0; c < buffer.getNumChannels(); ++c) dry.copyFrom (c, 0, buffer, c, 0, buffer.getNumSamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (dry.getNumSamples() < n) return;
        readBands();

        // input: trim (ramped) and polarity
        {
            auto a = juce::Decibels::decibelsToGain (paramStart ("inTrim")), b = juce::Decibels::decibelsToGain (param ("inTrim"));
            if (flag ("invert")) { a = -a; b = -b; }
            if (a == b) { if (b != 1.0f) buffer.applyGain (b); }
            else buffer.applyGainRamp (0, n, a, b);
        }

        // high / low cut (each keeps running while it fades out)
        for (auto [chain, fade, id] : { std::tuple { &hpChain, &hpFade, "hpfOn" }, std::tuple { &lpChain, &lpFade, "lpfOn" } })
        {
            const bool on = flag (id);
            if (! fade->active (on)) continue;
            if (on && fade->value == 0.0f) chain->reset();
            copyDry (buffer);
            chain->process (buffer);
            fade->mix (buffer, dry, on);
        }

        // gate (keyed by its own, filtered input)
        {
            const bool on = flag ("gateOn");
            if (gateFade.active (on))
            {
                if (on && gateFade.value == 0.0f) gate.reset();
                gate.thresholdDb = param ("gateThr");
                gate.rangeDb = param ("gateRange");
                gate.releaseMs = param ("gateRelease");
                gate.attackMs = 0.3f; gate.holdMs = 25.0f; gate.hysteresisDb = 4.0f;
                copyDry (buffer);
                float deepest = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    float pk = 0.0f;
                    for (int c = 0; c < ch; ++c) pk = juce::jmax (pk, std::abs (buffer.getSample (c, i)));
                    const auto g = gate.step (pk);
                    deepest = juce::jmin (deepest, gate.getGainDb());
                    for (int c = 0; c < ch; ++c) buffer.setSample (c, i, buffer.getSample (c, i) * g);
                }
                gateFade.mix (buffer, dry, on);
                if (on && deepest < 0.0f) reportGainReduction (juce::jmax (-60.0f, deepest));
            }
        }

        if (choice ("order") == 0) { eq.process (buffer); runComp (buffer); }
        else                       { runComp (buffer); eq.process (buffer); }

        // saturation: oversampled + ADAA; the bypassed path is the same fixed delay
        {
            const bool on = flag ("satOn");
            copyDry (buffer);
            juce::AudioBuffer<float> dryView (dry.getArrayOfWritePointers(), ch, 0, n);   // this sub-block only
            satDry.process (dryView);
            if (satFade.active (on))
            {
                if (! satRunning) { os.reset(); adaa.reset(); satPreroll = 2 * osTaps; satRunning = true; }
                juce::dsp::AudioBlock<float> block (buffer);
                const auto driveA = juce::Decibels::decibelsToGain (paramStart ("satDrive")), driveB = juce::Decibels::decibelsToGain (param ("satDrive"));
                const auto type = choice ("satType") == 1 ? shaper::tube : shaper::tape;
                auto up = os.processSamplesUp (block);
                const auto upN = up.getNumSamples();
                for (size_t c = 0; c < up.getNumChannels(); ++c)
                {
                    auto* d = up.getChannelPointer (c);
                    for (size_t i = 0; i < upN; ++i)
                    {
                        const auto drive = driveA + (driveB - driveA) * (float) (i + 1) / (float) upN;
                        // drive into the curve, back out by the same gain: level-neutral for small signals
                        const auto y = adaa.process ((int) c, d[i] * drive,
                                                     [type] (double v) { return (double) shaper::apply (type, (float) v); },
                                                     [type] (double v) { return shaper::antiderivative (type, v); }) / drive;
                        d[i] = type == shaper::tube ? dcBlock.process ((int) c, y) : y;
                    }
                }
                os.processSamplesDown (block);
                if (satPreroll > 0)
                {   // the freshly reset oversampler is not valid yet: stay on the dry path meanwhile
                    satPreroll -= n;
                    for (int c = 0; c < ch; ++c) buffer.copyFrom (c, 0, dry, c, 0, n);
                }
                else
                    satFade.mix (buffer, dry, on);
                if (! on && satFade.value <= 0.0f) satRunning = false;
            }
            else
                for (int c = 0; c < ch; ++c) buffer.copyFrom (c, 0, dry, c, 0, n);
        }

        // console colour (its own level compensation is off here: the strip's auto gain covers everything)
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), false);

        // balance and width
        if (ch > 1)
        {
            const auto w = param ("width") * 0.01f, w0 = paramStart ("width") * 0.01f;
            const auto pan = param ("pan") * 0.01f;
            const auto gL = pan > 0.0f ? std::cos (pan * juce::MathConstants<float>::halfPi) : 1.0f;
            const auto gR = pan < 0.0f ? std::cos (-pan * juce::MathConstants<float>::halfPi) : 1.0f;
            const auto gL0 = prevPanL < 0.0f ? gL : prevPanL, gR0 = prevPanR < 0.0f ? gR : prevPanR;
            prevPanL = gL; prevPanR = gR;
            if (! (w == 1.0f && w0 == 1.0f && gL == 1.0f && gR == 1.0f && gL0 == 1.0f && gR0 == 1.0f))
            {
                auto* L = buffer.getWritePointer (0);
                auto* R = buffer.getWritePointer (1);
                for (int i = 0; i < n; ++i)
                {
                    const auto t = (float) (i + 1) / (float) n;
                    const auto wi = w0 + (w - w0) * t;
                    const auto m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * wi;
                    L[i] = (m + s) * (gL0 + (gL - gL0) * t);
                    R[i] = (m - s) * (gR0 + (gR - gR0) * t);
                }
            }
        }
        applyGainRamp (buffer, "output");
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            double db = 0.0;
            if (flag ("hpfOn")) { EqEngine::Band b; b.on = true; b.shape = EqEngine::lowCut; b.slope = choice ("hpfSlope") + 1; b.hz = param ("hpf"); b.q = 0.7071f; db += EqEngine::bandDb (b, hz, sr, false); }
            if (flag ("lpfOn")) { EqEngine::Band b; b.on = true; b.shape = EqEngine::highCut; b.slope = 2; b.hz = param ("lpf"); b.q = 0.7071f; db += EqEngine::bandDb (b, hz, sr, false); }
            const char* g[] = { "lowG", "lmG", "hmG", "highG" };
            const char* f[] = { "lowF", "lmF", "hmF", "highF" };
            const int shapes[] = { EqEngine::lowShelf, EqEngine::bell, EqEngine::bell, EqEngine::highShelf };
            const float qs[] = { 0.71f, param ("lmQ"), param ("hmQ"), 0.71f };
            for (int k = 0; k < 4; ++k)
            {
                EqEngine::Band b; b.on = true; b.shape = shapes[k]; b.hz = param (f[k]); b.gainDb = param (g[k]); b.q = qs[k];
                db += EqEngine::bandDb (b, hz, sr, false);
            }
            const auto ag = flag ("autoGain") ? getAutoGainDb() : 0.0f;
            return (float) db + param ("inTrim") + param ("output") + ag;
        };
        s.eqNodes = [this]
        {
            return std::vector<EqNode> { { param ("lowF"), param ("lowG"), true }, { param ("lmF"), param ("lmG"), true },
                                         { param ("hmF"), param ("hmG"), true }, { param ("highF"), param ("highG"), true } };
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            const char* f[] = { "lowF", "lmF", "hmF", "highF" };
            const char* g[] = { "lowG", "lmG", "hmG", "highG" };
            if (i < 0 || i > 3) return;
            for (auto [p, v] : { std::pair { f[i], hz }, std::pair { g[i], db } })
                if (auto* prm = state.getParameter (p))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        };
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Lead", { { "hpfOn", 1.0f }, { "hpf", 90.0f }, { "lmG", -2.0f }, { "lmF", 300.0f }, { "hmG", 2.0f }, { "hmF", 3500.0f }, { "highG", 2.5f }, { "highF", 11000.0f },
                              { "compOn", 1.0f }, { "compChar", 2.0f }, { "compThr", -22.0f }, { "compRatio", 3.0f }, { "compAttack", 8.0f }, { "compRelease", 120.0f }, { "compMakeup", 3.0f } } },
            { "Rap Vocal Upfront", { { "hpfOn", 1.0f }, { "hpf", 110.0f }, { "lmG", -3.0f }, { "lmF", 350.0f }, { "hmG", 3.0f }, { "hmF", 4000.0f }, { "compOn", 1.0f }, { "compChar", 3.0f },
                                     { "compThr", -24.0f }, { "compRatio", 4.0f }, { "compAttack", 3.0f }, { "compRelease", 80.0f }, { "compMakeup", 4.0f }, { "satOn", 1.0f }, { "satDrive", 5.0f } } },
            { "Kick Punch", { { "lowG", 3.0f }, { "lowF", 60.0f }, { "lmG", -4.0f }, { "lmF", 350.0f }, { "lmQ", 1.5f }, { "hmG", 3.0f }, { "hmF", 4000.0f }, { "gateOn", 1.0f }, { "gateThr", -35.0f },
                              { "compOn", 1.0f }, { "compChar", 1.0f }, { "compThr", -16.0f }, { "compRatio", 4.0f }, { "compAttack", 15.0f }, { "compRelease", 80.0f }, { "compMakeup", 2.0f } } },
            { "Snare Crack", { { "hpfOn", 1.0f }, { "hpf", 100.0f }, { "lmG", 2.0f }, { "lmF", 200.0f }, { "hmG", -2.0f }, { "hmF", 900.0f }, { "highG", 3.0f }, { "highF", 8000.0f },
                               { "compOn", 1.0f }, { "compChar", 3.0f }, { "compThr", -20.0f }, { "compRatio", 5.0f }, { "compAttack", 5.0f }, { "compRelease", 100.0f }, { "compMakeup", 3.0f } } },
            { "808 Weight", { { "lpfOn", 1.0f }, { "lpf", 6000.0f }, { "lowG", 2.0f }, { "lowF", 55.0f }, { "lmG", -2.0f }, { "lmF", 250.0f }, { "satOn", 1.0f }, { "satDrive", 8.0f }, { "satType", 1.0f } } },
            { "Acoustic Guitar", { { "hpfOn", 1.0f }, { "hpf", 80.0f }, { "lmG", -3.0f }, { "lmF", 220.0f }, { "highG", 2.0f }, { "highF", 9000.0f }, { "compOn", 1.0f }, { "compChar", 2.0f }, { "compThr", -20.0f }, { "compRatio", 2.5f } } },
            { "Bus Glue", { { "compOn", 1.0f }, { "compChar", 1.0f }, { "compThr", -18.0f }, { "compRatio", 2.0f }, { "compAttack", 30.0f }, { "compRelease", 200.0f }, { "compMakeup", 1.5f }, { "satOn", 1.0f }, { "satDrive", 3.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Strip", "Mixing channel strip",
                 { { "Input / filters", { "inTrim", "invert", "hpfOn", "hpf", "hpfSlope", "lpfOn", "lpf" } },
                   { "Gate", { "gateOn", "gateThr", "gateRange", "gateRelease" } },
                   { "EQ", { "lowG", "lowF", "lmG", "lmF", "lmQ", "hmG", "hmF", "hmQ", "highG", "highF" } },
                   { "Compressor", { "compOn", "compChar", "order", "compThr", "compRatio", "compAttack", "compRelease", "compMakeup", "compMix" } },
                   { "Saturation / color", { "satOn", "satDrive", "satType", "colorModel", "color" } },
                   { "Output", { "pan", "width", "output", "autoGain" } } },
                 true, VisualEngine::equalizer, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0;
    int channels = 2, satPreroll = 0;
    bool satRunning = false;
    float prevPanL = -1.0f, prevPanR = -1.0f;
    BandChain<1> hpChain, lpChain;
    BandChain<4> eq;
    GateEngine gate;
    CompressorPro comp;
    LinearOversampler os;
    Adaa1 adaa;
    DcBlocker dcBlock;
    SampleDelay satDry;
    ColorStage color;
    juce::AudioBuffer<float> dry;
    Fade gateFade, compFade, satFade, hpFade, lpFade;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StripPlugin(); }
