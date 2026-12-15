#include <JuceHeader.h>
using namespace xalza;

/** XAZA RV1: mixing reverb on an original 8-line feedback delay network. Pre-delay, size, decay
    (RT60) with bass multiplier and damping, diffusion, early reflections, modulation, wet low/high
    cut, width, ducking by the dry signal and an insert-friendly mix law (dry at unity up to 50 %). */
class ReverbPlugin : public PluginBase
{
public:
    ReverbPlugin() : PluginBase (layout(), Options { true, true, false }) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("predelay", "Pre-delay", 0.0f, 250.0f, 10.0f, "ms", 0, 40.0f));
        l.add (floatParam ("size", "Size", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("decay", "Decay", 0.2f, 20.0f, 1.6f, "s", 2, 2.0f));
        l.add (floatParam ("bass", "Bass mult", 0.5f, 2.0f, 1.1f, "x", 2, 1.0f));
        l.add (floatParam ("damp", "Damping", 1000.0f, 20000.0f, 6000.0f, "Hz", 0, 5000.0f));
        l.add (floatParam ("diffusion", "Diffusion", 0.0f, 100.0f, 70.0f, "%", 0));
        l.add (floatParam ("early", "Early", 0.0f, 100.0f, 35.0f, "%", 0));
        l.add (floatParam ("mod", "Modulation", 0.0f, 100.0f, 30.0f, "%", 0));
        l.add (floatParam ("lowCut", "Low cut", 20.0f, 1000.0f, 120.0f, "Hz", 0, 150.0f));
        l.add (floatParam ("highCut", "High cut", 1000.0f, 20000.0f, 12000.0f, "Hz", 0, 6000.0f));
        l.add (floatParam ("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("duck", "Ducking", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 25.0f, "%", 0));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 1));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 35.0f, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        color.prepare (sr, block, ch);
        setLatencySamples (color.getLatencySamples());
        channels = ch;
        readParams();
        fdn.prepare (sr);
        fdn.update();
        pre.prepare (2, (int) std::ceil (0.26 * sr) + 8);
        preCur = juce::jmax (2.0f, param ("predelay") * 0.001f * (float) sr);
        for (auto* f : { &lc1, &lc2, &hc1, &hc2 }) f->reset();
        lastLc = lastHc = -1.0f;
        env = 0.0f;
        envA = std::exp (-1.0f / (0.005f * (float) sr));
        envR = std::exp (-1.0f / (0.3f * (float) sr));
        glide = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
    }

    void readParams()
    {
        fdn.sizeScale = 0.3f + 1.3f * param ("size") * 0.01f;
        fdn.decaySeconds = param ("decay");
        fdn.bassMult = param ("bass");
        fdn.dampHz = param ("damp");
        fdn.modAmount = param ("mod") * 0.01f;
        fdn.diffusion = param ("diffusion") * 0.01f;
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        readParams();
        fdn.update();
        if (param ("lowCut") != lastLc)
        {
            lastLc = param ("lowCut");
            lc1.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, lastLc, 0.5412, 0.0));
            lc2.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, lastLc, 1.3066, 0.0));
        }
        if (param ("highCut") != lastHc)
        {
            lastHc = param ("highCut");
            hc1.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, lastHc, 0.5412, 0.0));
            hc2.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, lastHc, 1.3066, 0.0));
        }
        const auto preTarget = juce::jmax (2.0f, param ("predelay") * 0.001f * (float) fs);
        const auto earlyA = paramStart ("early") * 0.01f, earlyB = param ("early") * 0.01f;
        const auto mixA = paramStart ("mix") * 0.01f, mixB = param ("mix") * 0.01f;
        const auto widthA = paramStart ("width") * 0.01f, widthB = param ("width") * 0.01f;
        const auto duck = param ("duck") * 0.01f;
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getWritePointer (channels > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i)
        {
            const auto t = (float) (i + 1) / (float) n;
            const auto early = earlyA + (earlyB - earlyA) * t, mix = mixA + (mixB - mixA) * t, width = widthA + (widthB - widthA) * t;
            const auto xL = L[i], xR = channels > 1 ? R[i] : L[i];
            pre.write (0, xL);
            pre.write (1, xR);
            pre.advance();
            preCur += (preTarget - preCur) * glide;
            const auto pL = pre.read (0, preCur), pR = pre.read (1, preCur);
            float lateL, lateR, erL, erR;
            fdn.process (pL, pR, lateL, lateR, erL, erR);
            // early / late balance: the late field stays at unity, early reflections added on top
            auto yL = lateL + early * erL, yR = lateR + early * erR;
            yL = hc2.process (0, hc1.process (0, lc2.process (0, lc1.process (0, yL))));
            yR = hc2.process (1, hc1.process (1, lc2.process (1, lc1.process (1, yR))));
            const auto m = 0.5f * (yL + yR), s = 0.5f * (yL - yR) * width;
            yL = m + s; yR = m - s;
            const auto pk = juce::jmax (std::abs (xL), std::abs (xR));
            env = pk > env ? pk + (env - pk) * envA : pk + (env - pk) * envR;
            if (duck > 0.0f)
            {
                const auto over = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (env, -150.0f) + 50.0f) / 30.0f);
                const auto g = juce::Decibels::decibelsToGain (-30.0f * duck * over);
                yL *= g; yR *= g;
            }
            const auto dryG = juce::jmin (1.0f, 2.0f * (1.0f - mix)), wetG = juce::jmin (1.0f, 2.0f * mix);
            if (channels > 1) { L[i] = xL * dryG + yL * wetG; R[i] = xR * dryG + yR * wetG; }
            else L[i] = xL * dryG + 0.5f * (yL + yR) * wetG;
        }
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), flag ("autoGain"));
        applyGainRamp (buffer, "output");
        setTailSeconds (param ("predelay") * 0.001 + juce::jmax (1.0f, param ("bass")) * param ("decay") * 1.2 + 0.2);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Plate", { { "predelay", 25.0f }, { "size", 40.0f }, { "decay", 1.6f }, { "damp", 8000.0f }, { "diffusion", 85.0f }, { "early", 10.0f }, { "lowCut", 250.0f }, { "highCut", 11000.0f }, { "mix", 20.0f } } },
            { "Small Room", { { "predelay", 2.0f }, { "size", 15.0f }, { "decay", 0.5f }, { "damp", 7000.0f }, { "early", 60.0f }, { "lowCut", 150.0f }, { "mix", 18.0f } } },
            { "Big Hall", { { "predelay", 30.0f }, { "size", 90.0f }, { "decay", 3.5f }, { "bass", 1.3f }, { "damp", 5000.0f }, { "early", 25.0f }, { "mod", 40.0f }, { "mix", 25.0f } } },
            { "Snare Chamber", { { "predelay", 8.0f }, { "size", 45.0f }, { "decay", 1.2f }, { "damp", 6500.0f }, { "early", 40.0f }, { "lowCut", 300.0f }, { "mix", 22.0f } } },
            { "Ducked Vocal Space", { { "predelay", 40.0f }, { "size", 60.0f }, { "decay", 2.2f }, { "lowCut", 300.0f }, { "duck", 60.0f }, { "mix", 28.0f } } },
            { "Ambient Wash", { { "predelay", 60.0f }, { "size", 100.0f }, { "decay", 9.0f }, { "bass", 1.2f }, { "damp", 4000.0f }, { "mod", 70.0f }, { "early", 5.0f }, { "width", 140.0f }, { "mix", 40.0f } } },
            { "Send 100% Wet", { { "mix", 100.0f } } },
        };
    }

    // auto gain compensates only the colour stage (ColorStage measures its own in/out), never the
    // reverb itself
    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    EditorSpec editorSpec() const override
    {
        return { "Reverb", "Mixing reverb",
                 { { "Space", { "predelay", "size", "decay", "bass", "damp" } },
                   { "Texture", { "diffusion", "early", "mod" } },
                   { "Wet", { "lowCut", "highCut", "width", "duck" } },
                   { "Output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 false, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0;
    int channels = 2;
    FdnReverb fdn;
    FracDelay pre;
    Biquad lc1, lc2, hc1, hc2;
    float lastLc = -1.0f, lastHc = -1.0f, preCur = 2.0f, env = 0.0f, envA = 0.0f, envR = 0.0f, glide = 0.001f;
    ColorStage color;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReverbPlugin(); }
