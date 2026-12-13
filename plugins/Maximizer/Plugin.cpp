#include <JuceHeader.h>
using namespace xalza;

/** XAZA MAXIMIZER: loudness maximizer that aims at a LUFS target.
    Loudness control: feed-forward from the input loudness plus a slow feedback trim that learns how
    much loudness the limiter takes away:
      Off        manual drive only
      Integrated gain = target - input integrated loudness (BS.1770, gated): reaches the target and
                 keeps the macro-dynamics (quiet parts stay quiet)
      Ride       gain = target - input momentary loudness (smoothed 1.5 s): rides the level up and down
                 so every passage sits at the target
    The loudness gain is limited to +-Range and added to the manual drive. Peaks: base-rate true-peak limiter
    (8x inter-sample detection), so the output never exceeds the ceiling in dBTP.
    It sets the level by design, so it has no auto gain. */
class MaximizerPlugin : public PluginBase
{
public:
    MaximizerPlugin() : PluginBase (layout(), false) {}

    static juce::StringArray platformNames()
    {
        return { "Custom", "Spotify -14", "Apple Music -16", "YouTube -14", "Tidal -14", "Amazon -14", "Deezer -15", "Club / CD -9" };
    }
    static float platformTarget (int i, float custom)
    {
        const float t[] = { custom, -14.0f, -16.0f, -14.0f, -14.0f, -14.0f, -15.0f, -9.0f };
        return t[juce::jlimit (0, 7, i)];
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("platform", "Platform", platformNames(), 1));
        l.add (floatParam ("target", "Target", -24.0f, -5.0f, -14.0f, "LUFS", 1));
        l.add (choiceParam ("loudness", "Loudness", { "Off", "Integrated", "Ride" }, 1));
        l.add (floatParam ("range", "Range", 0.0f, 24.0f, 12.0f, "dB", 1));
        l.add (floatParam ("drive", "Drive", -12.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("ceiling", "Ceiling", -3.0f, 0.0f, -1.0f, "dBTP", 1));
        l.add (floatParam ("release", "Release", 1.0f, 1000.0f, 100.0f, "ms", 0, 100.0f));
        l.add (choiceParam ("character", "Character", { "Transparent", "Balanced", "Aggressive" }, 1));
        l.add (floatParam ("link", "Stereo link", 0.0f, 100.0f, 100.0f, "%", 0));
        return l;
    }

    void prepareDsp (double sr, int, int ch) override
    {
        fs = sr;
        limiter.prepare (sr, ch, 1.5, true);
        meter.prepare (sr, ch);
        inMeter.prepare (sr, ch);
        rideDb = trimDb = 0.0f;
        inSmooth = -23.0f;
        limiterTouched = false;
        rideStart = rideEnd = 0.0f;
        setLatencySamples (limiter.getLatencySamples());
    }

    float getTarget() const { return platformTarget (choice ("platform"), param ("target")); }
    float getRideDb() const noexcept { return rideNow.load(); }
    float getOutputShortTerm() const noexcept { return meter.getShortTerm(); }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        const int mode = choice ("loudness");
        const float range = param ("range");

        inMeter.process (buffer);
        rideStart = rideDb;
        if (mode > 0)
        {
            const float target = getTarget();
            const float inLoud = mode == 2 ? inMeter.getMomentary() : inMeter.getIntegrated();
            if (inLoud > -60.0f)   // gate: never chase silence
            {
                // smoothed input loudness for Ride (the momentary value moves every 100 ms)
                const float k = 1.0f - std::exp (-(float) n / (1.5f * (float) fs));
                inSmooth = mode == 2 ? inSmooth + (inLoud - inSmooth) * k : inLoud;
                // feedback trim: what the limiter takes away (slow, +-6 dB)
                // (compares like with like: integrated output in Integrated mode, short-term in Ride;
                //  frozen while the range limit holds the gain, so it never winds up in quiet passages)
                const float out = mode == 2 ? meter.getShortTerm() : meter.getIntegrated();
                const float open = target - inSmooth + trimDb - param ("drive");
                const bool clamped = open > range || open < -range;
                if (out > -50.0f && limiterTouched && ! clamped)
                    trimDb = juce::jlimit (-6.0f, 6.0f, trimDb + (target - out) * (float) n / (8.0f * (float) fs));
                const float want = juce::jlimit (-range, range, open);
                const float glide = 1.0f - std::exp (-(float) n / ((mode == 2 ? 0.2f : 1.0f) * (float) fs));
                rideDb += (want - rideDb) * glide;
            }
        }
        else
        {
            rideDb *= std::exp (-(float) n / (0.5f * (float) fs));   // glide back to 0 when switched off
            trimDb = 0.0f;
        }
        rideEnd = rideDb;
        rideNow = rideDb;

        // drive (ramped) + loudness ride (ramped)
        const float a = juce::Decibels::decibelsToGain (paramStart ("drive") + rideStart);
        const float b = juce::Decibels::decibelsToGain (param ("drive") + rideEnd);
        buffer.applyGainRamp (0, n, a, b);

        const int character = choice ("character");
        const float autoRel[] = { 0.9f, 0.5f, 0.15f };
        limiter.setCeiling (juce::Decibels::decibelsToGain (param ("ceiling")));
        limiter.setReleaseMs (param ("release"));
        limiter.setHoldMs (juce::jmin (10.0f, param ("release")));
        limiter.setAutoRelease (autoRel[juce::jlimit (0, 2, character)]);
        limiter.setStereoLink (param ("link") * 0.01f);
        juce::dsp::AudioBlock<float> block (buffer);
        limiter.process (block);
        const float gr = juce::Decibels::gainToDecibels (limiter.popMinGain(), -60.0f);
        limiterTouched = true;
        reportGainReduction (gr);

        meter.process (buffer);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Spotify -14", { { "platform", 1.0f } } },
            { "Apple Music -16", { { "platform", 2.0f } } },
            { "YouTube -14", { { "platform", 3.0f } } },
            { "Club -9 Aggressive", { { "platform", 7.0f }, { "range", 18.0f }, { "character", 2.0f } } },
            { "Ride -14 Transparent", { { "platform", 1.0f }, { "loudness", 2.0f }, { "range", 18.0f }, { "character", 0.0f } } },
            { "Manual Brickwall", { { "platform", 0.0f }, { "loudness", 0.0f }, { "drive", 4.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Maximizer", "Loudness maximizer",
                 { { "Target", { "platform", "target", "loudness", "range" } },
                   { "Limiter", { "drive", "ceiling", "release", "character", "link" } } },
                 true, VisualEngine::loudness };
    }

private:
    double fs = 48000.0;
    LookaheadLimiter limiter;
    LoudnessMeter meter, inMeter;
    float trimDb = 0.0f, inSmooth = -23.0f;
    bool limiterTouched = false;
    float rideDb = 0.0f, rideStart = 0.0f, rideEnd = 0.0f;
    std::atomic<float> rideNow { 0.0f };
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MaximizerPlugin(); }
