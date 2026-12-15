#include <JuceHeader.h>
using namespace xalza;

/** XAZA DL1: mixing delay. Tempo-synced or free time, stereo / ping-pong / mono, filters and soft
    saturation inside the feedback loop (every repeat darker and rounder), tape-style modulation,
    ducking by the dry signal, wet width, insert-friendly mix law (dry stays at unity up to 50 %). */
class DelayPlugin : public PluginBase
{
public:
    DelayPlugin() : PluginBase (layout(), Options { true, true, false }) {}

    static juce::StringArray divisionNames()
    {
        return { "1/64", "1/32 T", "1/32", "1/16 T", "1/32 D", "1/16", "1/8 T", "1/16 D", "1/8",
                 "1/4 T", "1/8 D", "1/4", "1/2 T", "1/4 D", "1/2", "1/2 D", "1/1" };
    }
    static double divisionBeats (int i)
    {
        const double v[] = { 0.0625, 0.125 * 2.0 / 3.0, 0.125, 0.25 * 2.0 / 3.0, 0.1875, 0.25, 0.5 * 2.0 / 3.0, 0.375, 0.5,
                             2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0 };
        return v[juce::jlimit (0, 16, i)];
    }
    static constexpr double maxSeconds = 4.0;

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (boolParam ("sync", "Sync", true));
        l.add (choiceParam ("division", "Division", divisionNames(), 11));
        l.add (floatParam ("time", "Time", 1.0f, 4000.0f, 375.0f, "ms", 0, 400.0f));
        l.add (choiceParam ("mode", "Mode", { "Stereo", "Ping-pong", "Mono" }, 0));
        l.add (floatParam ("offset", "R offset", -50.0f, 50.0f, 0.0f, "%", 0));
        l.add (floatParam ("feedback", "Feedback", 0.0f, 100.0f, 35.0f, "%", 0));
        l.add (floatParam ("hpf", "Low cut", 20.0f, 2000.0f, 120.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("lpf", "High cut", 1000.0f, 20000.0f, 9000.0f, "Hz", 0, 6000.0f));
        l.add (floatParam ("drive", "Drive", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("modDepth", "Mod depth", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("modRate", "Mod rate", 0.05f, 5.0f, 0.6f, "Hz", 2, 0.8f));
        l.add (floatParam ("duck", "Ducking", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 25.0f, "%", 0));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 0));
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
        line.prepare (2, (int) std::ceil (sr * (maxSeconds + 0.01)) + 8);
        for (auto* f : { &hp, &lp }) f->reset();
        lastHp = lastLp = -1.0f;
        curL = curR = (float) targetSamples (0);
        lfo = 0.0;
        env = 0.0f;
        glide = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        envA = std::exp (-1.0f / (0.005f * (float) sr));
        envR = std::exp (-1.0f / (0.25f * (float) sr));
    }

    /** Delay in samples for the left (0) or right (1) line. */
    double targetSamples (int side) const
    {
        const auto sec = flag ("sync") ? divisionBeats (choice ("division")) * 60.0 / transport().bpm
                                       : (double) param ("time") * 0.001;
        auto s = sec * fs;
        if (side == 1 && choice ("mode") == 0) s *= 1.0 + param ("offset") * 0.01;
        return juce::jlimit (2.0, maxSeconds * fs, s);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        if (param ("hpf") != lastHp) { lastHp = param ("hpf"); hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, lastHp, 0.7071, 0.0)); }
        if (param ("lpf") != lastLp) { lastLp = param ("lpf"); lp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, lastLp, 0.7071, 0.0)); }
        const auto tL = (float) targetSamples (0), tR = (float) targetSamples (1);
        const auto mode = choice ("mode");
        const auto fbA = paramStart ("feedback") * 0.01f, fbB = param ("feedback") * 0.01f;
        const auto mixA = paramStart ("mix") * 0.01f, mixB = param ("mix") * 0.01f;
        const auto widthA = paramStart ("width") * 0.01f, widthB = param ("width") * 0.01f;
        const auto drive = param ("drive") * 0.01f, k = 1.0f + drive * 4.0f;
        const auto depth = param ("modDepth") * 0.01f * 0.003f * (float) fs;   // up to 3 ms
        const auto lfoInc = param ("modRate") / fs;
        const auto duck = param ("duck") * 0.01f;
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getWritePointer (channels > 1 ? 1 : 0);

        for (int i = 0; i < n; ++i)
        {
            const auto t = (float) (i + 1) / (float) n;
            const auto fb = fbA + (fbB - fbA) * t, mix = mixA + (mixB - mixA) * t, width = widthA + (widthB - widthA) * t;
            curL += (tL - curL) * glide;
            curR += (tR - curR) * glide;
            lfo += lfoInc;
            if (lfo >= 1.0) lfo -= 1.0;
            const auto ph = juce::MathConstants<double>::twoPi * lfo;
            const auto mL = depth * (0.5f + 0.5f * (float) std::sin (ph)), mR = depth * (0.5f + 0.5f * (float) std::cos (ph));

            const auto xL = L[i], xR = channels > 1 ? R[i] : L[i];
            auto rL = line.read (0, curL + mL), rR = line.read (1, (mode == 2 ? curL + mL : curR + mR));
            float wL, wR;
            const auto mono = 0.5f * (xL + xR);
            if (mode == 1)      { wL = mono + fb * rR; wR = fb * rL; }      // ping-pong
            else if (mode == 2) { wL = mono + fb * rL; wR = wL; rR = rL; }  // mono
            else                { wL = xL + fb * rL; wR = xR + fb * rR; }   // stereo
            wL = lp.process (0, hp.process (0, wL));
            wR = lp.process (1, hp.process (1, wR));
            if (drive > 0.0f) { wL = std::tanh (k * wL) / k; wR = std::tanh (k * wR) / k; }
            line.write (0, wL);
            line.write (1, wR);
            line.advance();

            // wet: width, ducking by the dry level
            const auto m = 0.5f * (rL + rR), s = 0.5f * (rL - rR) * width;
            auto yL = m + s, yR = m - s;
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
        // tail: time until the repeats fall 60 dB
        const auto fbNow = juce::jmax (0.001f, fbB);
        setTailSeconds (juce::jmin (30.0, (double) juce::jmax (tL, tR) / fs * (1.0 + std::log (0.001) / std::log ((double) juce::jmin (0.999f, fbNow)))));
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Slap", { { "sync", 0.0f }, { "time", 95.0f }, { "feedback", 8.0f }, { "hpf", 300.0f }, { "lpf", 5000.0f }, { "mix", 18.0f }, { "drive", 20.0f } } },
            { "Vocal 1/4 Ducked", { { "division", 11.0f }, { "feedback", 30.0f }, { "hpf", 250.0f }, { "lpf", 6000.0f }, { "duck", 60.0f }, { "mix", 30.0f } } },
            { "Ping-Pong 1/8 D", { { "division", 10.0f }, { "mode", 1.0f }, { "feedback", 40.0f }, { "hpf", 200.0f }, { "lpf", 7000.0f }, { "mix", 25.0f } } },
            { "Tape Echo", { { "division", 10.0f }, { "feedback", 50.0f }, { "lpf", 3500.0f }, { "hpf", 150.0f }, { "drive", 45.0f }, { "modDepth", 25.0f }, { "modRate", 0.5f }, { "mix", 25.0f } } },
            { "Wide Doubler", { { "sync", 0.0f }, { "time", 18.0f }, { "offset", 35.0f }, { "feedback", 0.0f }, { "modDepth", 30.0f }, { "modRate", 0.3f }, { "width", 200.0f }, { "mix", 35.0f } } },
            { "Dub Throw", { { "division", 11.0f }, { "mode", 1.0f }, { "feedback", 70.0f }, { "lpf", 2500.0f }, { "hpf", 300.0f }, { "drive", 35.0f }, { "mix", 40.0f } } },
            { "Send 100% Wet", { { "division", 11.0f }, { "feedback", 35.0f }, { "mix", 100.0f } } },
        };
    }

    // auto gain compensates only the colour stage (ColorStage measures its own in/out), never the
    // echoes itself
    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    EditorSpec editorSpec() const override
    {
        return { "Delay", "Mixing delay",
                 { { "Time", { "sync", "division", "time", "mode", "offset" } },
                   { "Feedback", { "feedback", "hpf", "lpf", "drive" } },
                   { "Character", { "modDepth", "modRate", "duck", "width" } },
                   { "Output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 false, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0, lfo = 0.0;
    int channels = 2;
    FracDelay line;
    Biquad hp, lp;
    float lastHp = -1.0f, lastLp = -1.0f, curL = 0.0f, curR = 0.0f, glide = 0.001f, env = 0.0f, envA = 0.0f, envR = 0.0f;
    ColorStage color;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DelayPlugin(); }
