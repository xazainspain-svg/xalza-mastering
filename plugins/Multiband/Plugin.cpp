#include <JuceHeader.h>
using namespace xalza;

/** Linear-phase 4-band split: three windowed-sinc low-passes (FFT convolution) and a delayed dry;
    bands are differences, so they sum back to a pure delay (0 degrees, flat). IRs are rebuilt on a
    worker thread when the split frequencies move and handed to the convolutions by the audio thread:
    juce::dsp::Convolution's command queue takes pushes from one thread only (process() also pushes),
    so loading from the worker raced with the audio thread (empty command -> bad_function_call). */
class LinearSplit : private juce::Thread
{
public:
    static constexpr int firLength = 4095;
    LinearSplit() : juce::Thread ("XAZA linear split") {}
    ~LinearSplit() override { stopThread (2000); }

    int getLatency() const noexcept { return firLength / 2; }

    void prepare (double sampleRate, int maxBlock, int channels, const std::array<float, 3>& hz)
    {
        stopThread (2000);
        fs = sampleRate;
        numCh = channels;
        for (int k = 0; k < 3; ++k)
        {
            wanted[(size_t) k] = hz[(size_t) k];
            built[(size_t) k] = hz[(size_t) k];
            lp[(size_t) k].loadImpulseResponse (makeIr (hz[(size_t) k]), fs, juce::dsp::Convolution::Stereo::no,
                                                juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
            lp[(size_t) k].prepare ({ fs, (juce::uint32) maxBlock, (juce::uint32) channels });
            lp[(size_t) k].reset();
        }
        delay.prepare ({ fs, (juce::uint32) maxBlock, (juce::uint32) channels });
        delay.setMaximumDelayInSamples (getLatency() + 1);
        delay.setDelay ((float) getLatency());
        delay.reset();
        for (auto& b : bands) b.setSize (channels, maxBlock, false, true, true);
        for (auto& b : lpOut) b.setSize (channels, maxBlock, false, true, true);
        for (auto& r : readyFlag) r = false;
        startThread();
    }

    void setFrequencies (const std::array<float, 3>& hz) noexcept
    {
        bool moved = false;
        for (int k = 0; k < 3; ++k)
        {
            wanted[(size_t) k] = hz[(size_t) k];
            moved = moved || std::abs (hz[(size_t) k] - built[(size_t) k]) > 0.002f * built[(size_t) k];
        }
        if (moved) notify();
    }

    void process (const juce::AudioBuffer<float>& in)
    {
        const int n = in.getNumSamples();
        for (int k = 0; k < 3; ++k)   // IRs the worker finished: moved in, no allocation here
            if (readyFlag[(size_t) k].load (std::memory_order_acquire))
            {
                lp[(size_t) k].loadImpulseResponse (std::move (ready[(size_t) k]), fs, juce::dsp::Convolution::Stereo::no,
                                                    juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
                readyFlag[(size_t) k].store (false, std::memory_order_release);
            }
        for (int k = 0; k < 3; ++k)
        {
            for (int c = 0; c < numCh; ++c) lpOut[(size_t) k].copyFrom (c, 0, in, c, 0, n);
            juce::dsp::AudioBlock<float> blk (lpOut[(size_t) k].getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
            lp[(size_t) k].process (juce::dsp::ProcessContextReplacing<float> (blk));
        }
        for (int c = 0; c < numCh; ++c)
        {
            const auto* x = in.getReadPointer (c);
            for (int i = 0; i < n; ++i)
            {
                delay.pushSample (c, x[i]);
                const float d = delay.popSample (c);
                const float l1 = lpOut[0].getSample (c, i), l2 = lpOut[1].getSample (c, i), l3 = lpOut[2].getSample (c, i);
                bands[0].setSample (c, i, l1);
                bands[1].setSample (c, i, l2 - l1);
                bands[2].setSample (c, i, l3 - l2);
                bands[3].setSample (c, i, d - l3);
            }
        }
    }

    juce::AudioBuffer<float>& getBand (int b) noexcept { return bands[(size_t) b]; }

    void sum (juce::AudioBuffer<float>& out, int n) const
    {
        for (int c = 0; c < numCh; ++c)
        {
            out.copyFrom (c, 0, bands[0], c, 0, n);
            for (int b = 1; b < 4; ++b) out.addFrom (c, 0, bands[(size_t) b], c, 0, n);
        }
    }

private:
    juce::AudioBuffer<float> makeIr (float hz) const
    {
        juce::AudioBuffer<float> ir (1, firLength);
        const double fc = 2.0 * hz / fs, half = firLength / 2;
        double sum = 0.0;
        for (int i = 0; i < firLength; ++i)
        {
            const double v = windowedSinc ((double) i - half, fc, half + 1.0, 9.0);
            ir.setSample (0, i, (float) v);
            sum += v;
        }
        ir.applyGain ((float) (1.0 / sum));   // unity DC: bands sum to the delayed input exactly
        return ir;
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            wait (50);   // also re-checks while the audio thread has not taken the last IR yet
            if (threadShouldExit()) return;
            for (int k = 0; k < 3; ++k)
            {
                if (readyFlag[(size_t) k].load (std::memory_order_acquire)) continue;   // not consumed yet
                const float hz = wanted[(size_t) k];
                if (std::abs (hz - built[(size_t) k]) <= 0.002f * built[(size_t) k]) continue;
                built[(size_t) k] = hz;
                ready[(size_t) k] = makeIr (hz);
                readyFlag[(size_t) k].store (true, std::memory_order_release);
            }
        }
    }

    double fs = 48000.0;
    int numCh = 2;
    std::array<std::atomic<float>, 3> wanted {}, built {};
    std::array<juce::dsp::Convolution, 3> lp;
    std::array<juce::AudioBuffer<float>, 3> ready;     // built by the worker, taken by process()
    std::array<std::atomic<bool>, 3> readyFlag {};
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> delay { 4096 };
    std::array<juce::AudioBuffer<float>, 4> bands, lpOut;
};

/** XAZA MULTIBAND: 4-band compressor. Crossover: minimum-phase LR4 (no latency) or linear phase
    (bands sum to a pure delay: no phase shift at any setting). Linked detection per band. */
class MultibandPlugin : public PluginBase
{
public:
    static constexpr int numBands = 4;
    MultibandPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("phase", "Phase", { "Minimum", "Linear" }, 1));
        l.add (floatParam ("x1", "Split 1", 40.0f, 500.0f, 120.0f, "Hz", 0, 120.0f));
        l.add (floatParam ("x2", "Split 2", 300.0f, 4000.0f, 1000.0f, "Hz", 0, 1000.0f));
        l.add (floatParam ("x3", "Split 3", 2000.0f, 14000.0f, 6000.0f, "Hz", 0, 6000.0f));
        for (int b = 1; b <= numBands; ++b)
        {
            const auto n = juce::String (b);
            l.add (floatParam ("thr" + n, "Threshold " + n, -40.0f, 0.0f, -18.0f, "dB", 1));
            l.add (floatParam ("ratio" + n, "Ratio " + n, 1.0f, 10.0f, 2.0f, ":1", 1, 3.0f));
            l.add (floatParam ("gain" + n, "Gain " + n, -12.0f, 12.0f, 0.0f, "dB", 1));
        }
        l.add (choiceParam ("character", "Character", CompressorPro::characterNames(), 0));
        l.add (choiceParam ("detector", "Detector", CompressorPro::detectorNames(), 0));
        l.add (choiceParam ("direction", "Direction", CompressorPro::directionNames(), 0));
        l.add (boolParam ("autoRelease", "Auto rel", false));
        l.add (floatParam ("attack", "Attack", 0.1f, 100.0f, 10.0f, "ms", 1, 10.0f));
        l.add (floatParam ("release", "Release", 10.0f, 1200.0f, 150.0f, "ms", 0, 150.0f));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        xover.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch }, numBands);
        linear.prepare (sr, block, ch, splits());
        for (auto& c : comps) c.prepare (sr, ch);
        lastPhase = choice ("phase");
        setLatencySamples (lastPhase == 1 ? linear.getLatency() : 0);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        const float mix = param ("mix") * 0.01f;

        const float x1 = param ("x1"), x2 = juce::jmax (param ("x2"), x1 * 1.5f), x3 = juce::jmax (param ("x3"), x2 * 1.5f);
        if (choice ("phase") != lastPhase)
        {
            lastPhase = choice ("phase");
            setLatencySamples (lastPhase == 1 ? linear.getLatency() : 0);
        }
        const bool lin = lastPhase == 1;
        xover.setFrequency (0, x1); xover.setFrequency (1, x2); xover.setFrequency (2, x3);
        if (lin) { linear.setFrequencies ({ x1, x2, x3 }); linear.process (buffer); }
        else     xover.process (buffer);

        float deepest = 0.0f;
        for (int b = 0; b < numBands; ++b)
        {
            auto& comp = comps[(size_t) b];
            comp.thresholdDb = param ("thr", b + 1);
            comp.ratio = param ("ratio", b + 1);
            comp.kneeDb = 6.0f;
            comp.character = choice ("character");
            comp.detector = choice ("detector");
            comp.direction = choice ("direction");
            comp.autoRelease = flag ("autoRelease");
            comp.attackMs = param ("attack");
            comp.releaseMs = param ("release");
            char gid[32];
            indexedId (gid, "gain", b + 1);
            const float makeupA = juce::Decibels::decibelsToGain (paramStart (gid)), makeupB = juce::Decibels::decibelsToGain (param (gid));
            const float makeupStep = (makeupB - makeupA) / (float) juce::jmax (1, n);
            auto& band = lin ? linear.getBand (b) : xover.getBand (b);
            for (int i = 0; i < n; ++i)
            {
                float peak = 0.0f;
                for (int c = 0; c < ch; ++c) peak = juce::jmax (peak, std::abs (band.getSample (c, i)));
                const float gDb = comp.step (peak);
                deepest = juce::jmin (deepest, gDb);
                // parallel mix applied per band: the dry part shares the crossover phase, so no comb filtering
                const float g = (mix * juce::Decibels::decibelsToGain (gDb) + (1.0f - mix)) * (makeupA + makeupStep * (float) (i + 1));
                for (int c = 0; c < ch; ++c) band.setSample (c, i, band.getSample (c, i) * g);
            }
        }
        if (lin) linear.sum (buffer, n); else xover.sum (buffer, n);
        reportGainReduction (deepest);
        applyGainRamp (buffer, "output");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Master Gentle 4-Band", { { "thr1", -20.0f }, { "ratio1", 1.6f }, { "thr2", -18.0f }, { "ratio2", 1.4f }, { "thr3", -18.0f }, { "ratio3", 1.4f }, { "thr4", -20.0f }, { "ratio4", 1.6f }, { "autoRelease", 1.0f } } },
            { "Low-End Control", { { "thr1", -24.0f }, { "ratio1", 3.0f }, { "attack", 20.0f }, { "release", 180.0f }, { "ratio2", 1.0f }, { "ratio3", 1.0f }, { "ratio4", 1.0f } } },
            { "De-Harsh Highs", { { "thr3", -24.0f }, { "ratio3", 2.5f }, { "thr4", -24.0f }, { "ratio4", 2.0f }, { "ratio1", 1.0f }, { "ratio2", 1.0f }, { "attack", 5.0f } } },
            { "Loud & Dense", { { "thr1", -22.0f }, { "ratio1", 2.5f }, { "thr2", -22.0f }, { "ratio2", 2.5f }, { "thr3", -22.0f }, { "ratio3", 2.5f }, { "thr4", -22.0f }, { "ratio4", 2.5f }, { "character", 1.0f }, { "output", 1.0f } } },
            { "Upward Rescue", { { "direction", 1.0f }, { "thr1", -36.0f }, { "thr2", -36.0f }, { "thr3", -36.0f }, { "thr4", -36.0f }, { "ratio1", 1.5f }, { "ratio2", 1.5f }, { "ratio3", 1.5f }, { "ratio4", 1.5f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        EditorSpec s { "Multiband", "4-band mastering compressor", { { "Crossover", { "phase", "x1", "x2", "x3" } } },
                       true, VisualEngine::process };
        const char* names[] = { "Low", "Low mid", "High mid", "High" };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            s.groups.push_back ({ names[b], { "thr" + n, "ratio" + n, "gain" + n } });
        }
        s.groups.push_back ({ "Model", { "character", "detector", "direction", "autoRelease" } });
        s.groups.push_back ({ "Global", { "attack", "release", "mix", "output" } });
        return s;
    }

private:
    std::array<float, 3> splits() const
    {
        const float x1 = param ("x1"), x2 = juce::jmax (param ("x2"), x1 * 1.5f), x3 = juce::jmax (param ("x3"), x2 * 1.5f);
        return { x1, x2, x3 };
    }
    Crossover xover;
    LinearSplit linear;
    int lastPhase = 1;
    std::array<CompressorPro, numBands> comps;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandPlugin(); }
