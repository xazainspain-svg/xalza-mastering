#pragma once

namespace xalza
{
/** Attack/release smoother in the dB domain (branching). */
struct GainSmoother
{
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, value = 0.0f;
    void setTimes (double fs, float attackMs, float releaseMs) noexcept
    {
        attackCoeff = (float) std::exp (-1.0 / (juce::jmax (0.01f, attackMs) * 0.001 * fs));
        releaseCoeff = (float) std::exp (-1.0 / (juce::jmax (0.1f, releaseMs) * 0.001 * fs));
    }
    /** target <= 0 is reduction: moving down uses attack, moving up uses release. */
    float process (float target) noexcept
    {
        const auto c = target < value ? attackCoeff : releaseCoeff;
        value = target + (value - target) * c;
        return value;
    }
};

/** Feed-forward compressor with soft knee, stereo-linked peak detector and optional sidechain
    high-pass. Gain computed in dB; parallel mix. No latency. */
class Compressor
{
public:
    float thresholdDb = -18.0f, ratio = 2.0f, kneeDb = 6.0f, makeupDb = 0.0f, mix = 1.0f;

    void prepare (double newFs, int numChannels)
    {
        fs = newFs;
        channels = juce::jmin (numChannels, Biquad::maxChannels);
        setTimes (10.0f, 120.0f);
        setSidechainHighPass (0.0f);
        reset();
    }
    void reset() noexcept { smoother.value = 0.0f; sc.reset(); }
    void setTimes (float attackMs, float releaseMs) noexcept { smoother.setTimes (fs, attackMs, releaseMs); }
    void setSidechainHighPass (float hz) noexcept
    {
        scEnabled = hz > 10.0f;
        if (scEnabled) sc.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, hz, 0.707, 0.0));
    }

    /** Static curve: gain change in dB (<= 0) for a detector level in dB. */
    float computeGainDb (float levelDb) const noexcept
    {
        const auto over = levelDb - thresholdDb;
        const auto slope = 1.0f / juce::jmax (1.0f, ratio) - 1.0f;
        if (kneeDb > 0.0f && std::abs (over) <= kneeDb * 0.5f)
        {
            const auto x = over + kneeDb * 0.5f;
            return slope * x * x / (2.0f * kneeDb);
        }
        return over > 0.0f ? slope * over : 0.0f;
    }

    /** Processes in place. Returns the deepest gain reduction of the block (dB, <= 0). */
    float process (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        const auto n = (int) block.getNumSamples();
        const auto ch = juce::jmin ((int) block.getNumChannels(), channels);
        const auto makeup = juce::Decibels::decibelsToGain (makeupDb);
        float deepest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < ch; ++c)
            {
                auto x = block.getSample (c, i);
                if (scEnabled) x = sc.process (c, x);
                peak = juce::jmax (peak, std::abs (x));
            }
            const auto levelDb = juce::Decibels::gainToDecibels (peak, -120.0f);
            const auto g = smoother.process (computeGainDb (levelDb));
            deepest = juce::jmin (deepest, g);
            const auto wet = juce::Decibels::decibelsToGain (g) * makeup;
            const auto gain = mix * wet + (1.0f - mix);
            for (int c = 0; c < ch; ++c)
                block.setSample (c, i, block.getSample (c, i) * gain);
        }
        return deepest;
    }

    /** Detector-only step for external gain use (multiband, de-esser). Returns smoothed gain dB. */
    float detect (float levelLinear) noexcept
    {
        return smoother.process (computeGainDb (juce::Decibels::gainToDecibels (levelLinear, -120.0f)));
    }

private:
    double fs = 48000.0;
    int channels = 2;
    GainSmoother smoother;
    Biquad sc;
    bool scEnabled = false;
};

/** Waveshapers for saturation. All are odd-ish, unity slope at 0, bounded. */
namespace shaper
{
    enum Type { tape, tube, transistor, fold };
    inline float apply (Type t, float x) noexcept
    {
        switch (t)
        {
            case tape:       return std::tanh (x);
            case tube:       { const auto b = 0.25f, tb = std::tanh (b); return (std::tanh (x + b) - tb) / (1.0f - tb * tb); }   // asymmetric -> even harmonics, unity slope at 0
            case transistor: return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f);               // harder knee
            case fold:       return std::sin (x);   // smooth wavefolder (no kink, so it can be anti-aliased)
        }
        return x;
    }
    /** Antiderivative for ADAA; false for curves without a closed form (transistor). */
    inline bool hasAntiderivative (Type t) noexcept { return t != transistor; }
    inline double antiderivative (Type t, double x) noexcept
    {
        switch (t)
        {
            case tape:  return logCosh (x);
            case tube:  { const double b = 0.25, tb = std::tanh (b); return (logCosh (x + b) - x * tb) / (1.0 - tb * tb); }
            case fold:  return 1.0 - std::cos (x);
            default:    return 0.5 * x * x;
        }
    }
}
/** Compressor with selectable character, detector, topology, direction and release behaviour.
    Characters are original models of classic behaviours (no circuit clones):
      clean   transparent feed-forward, dB-domain smoothing
      vca     tighter knee, RMS-weighted detection, punchy
      opto    slower attack, two-stage program-dependent release, soft curve
      fet     very fast attack, hard knee, gain-dependent odd harmonics
      tube    ratio grows with gain reduction (vari-mu-like), very soft knee, even harmonics */
class CompressorPro
{
public:
    enum Character { clean, vca, opto, fet, tube };
    enum Detector { peak, rms };
    enum Topology { feedForward, feedBack };
    enum Direction { downward, upward };
    static juce::StringArray characterNames() { return { "Clean", "VCA", "Opto", "FET", "Tube" }; }
    static juce::StringArray detectorNames()  { return { "Peak", "RMS" }; }
    static juce::StringArray topologyNames()  { return { "Feed-forward", "Feedback" }; }
    static juce::StringArray directionNames() { return { "Downward", "Upward" }; }

    int character = clean, detector = peak, topology = feedForward, direction = downward;
    bool autoRelease = false;
    float thresholdDb = -18.0f, ratio = 2.0f, kneeDb = 6.0f, makeupDb = 0.0f, mix = 1.0f;
    float lastMakeup = -1.0f, lastMix = -1.0f;   // previous block's values for the per-sample ramp
    float attackMs = 10.0f, releaseMs = 120.0f;

    void prepare (double newFs, int numChannels)
    {
        fs = newFs;
        channels = juce::jmin (numChannels, Biquad::maxChannels);
        dc.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, 8.0, 0.707, 0.0));
        subLen = juce::jmax (1, (int) std::round (0.010 * fs / numSub));
        setSidechainHighPass (0.0f);
        reset();
    }
    void reset() noexcept { std::fill (std::begin (subMax), std::end (subMax), 0.0f); subPos = subCount = 0; current = 0.0f; gainDb = 0.0f; rmsState = 0.0f; fbLevel = 0.0f; slowEnv = fastEnv = 0.0f; hold = 0.0f; sc.reset(); dc.reset(); }
    void setSidechainHighPass (float hz) noexcept
    {
        scEnabled = hz > 10.0f;
        if (scEnabled) sc.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, hz, 0.707, 0.0));
    }

    /** Static curve in dB for the current character / direction (negative = cut, positive = boost). */
    float curveDb (float levelDb) const noexcept
    {
        const auto knee = character == vca ? kneeDb * 0.5f : character == fet ? kneeDb * 0.25f
                        : character == opto ? kneeDb + 6.0f : character == tube ? kneeDb + 10.0f : kneeDb;
        auto r = juce::jmax (1.0f, ratio);
        if (direction == upward)
        {
            // boost below threshold, never above; gated 40 dB under threshold, capped at +12 dB
            const auto under = thresholdDb - levelDb;
            if (under <= 0.0f || under > 40.0f) return 0.0f;
            return juce::jmin (12.0f, under * (1.0f - 1.0f / r));
        }
        const auto over = levelDb - thresholdDb;
        if (character == tube) r = 1.0f + (r - 1.0f) * juce::jlimit (0.3f, 1.5f, over / 12.0f);   // ratio grows with level
        const auto slope = 1.0f / r - 1.0f;
        if (knee > 0.0f && std::abs (over) <= knee * 0.5f)
        {
            const auto x = over + knee * 0.5f;
            return slope * x * x / (2.0f * knee);
        }
        return over > 0.0f ? slope * over : 0.0f;
    }

    /** Detector + ballistics for one sample of (linked) level. Returns the smoothed gain in dB. */
    float step (float inputLevel) noexcept
    {
        // peak detector: 10 ms sliding maximum (no ripple on steady tones above 100 Hz -> no gain-induced THD)
        float x = slidingMax (topology == feedBack ? fbLevel : inputLevel);
        if (detector == rms || character == vca)
        {
            const auto c = std::exp (-1.0f / (0.010f * (float) fs));
            rmsState = c * rmsState + (1.0f - c) * x * x;
            const auto r = std::sqrt (rmsState) * 1.414f;
            x = detector == rms ? r : 0.5f * (x + r);
        }
        const auto target = curveDb (juce::Decibels::gainToDecibels (x, -120.0f));

        auto atk = attackMs, rel = releaseMs;
        if (character == opto) atk = juce::jmax (10.0f, atk * 2.0f);
        if (character == fet)  atk = juce::jmax (0.02f, atk * 0.3f);

        // program-dependent release: sustained material (slow ~ fast envelope) releases slower
        const auto ca = std::exp (-1.0f / (0.002f * (float) fs)), cs = std::exp (-1.0f / (0.300f * (float) fs));
        fastEnv = ca * fastEnv + (1.0f - ca) * inputLevel;
        slowEnv = cs * slowEnv + (1.0f - cs) * inputLevel;
        if (autoRelease)
        {
            const auto crest = juce::Decibels::gainToDecibels ((fastEnv + 1.0e-9f) / (slowEnv + 1.0e-9f));
            rel *= juce::jmap (juce::jlimit (0.0f, 1.0f, crest / 6.0f), 4.0f, 0.6f);
        }
        if (character == opto)
        {
            // two-stage: fast first part, then slower the longer the reduction was held
            hold = target < -1.0f ? juce::jmin (1.0f, hold + 1.0f / (float) fs) : juce::jmax (0.0f, hold - 0.5f / (float) fs);
            rel *= 0.5f + 3.5f * hold;
        }
        const bool moving = direction == upward ? target > gainDb : target < gainDb;
        const auto ms = moving ? atk : rel;
        const auto coeff = std::exp (-1.0f / (0.001f * juce::jmax (0.01f, ms) * (float) fs));
        gainDb = coeff * gainDb + (1.0f - coeff) * target;
        return gainDb;
    }

    /** Processes in place. Returns the deepest reduction (or largest boost for upward) of the block. */
    float process (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        const auto n = (int) block.getNumSamples();
        const auto ch = juce::jmin ((int) block.getNumChannels(), channels);
        // makeup and mix ramp per sample from the previous block's values (no zipper on automation)
        const auto makeupB = juce::Decibels::decibelsToGain (makeupDb);
        const auto makeupA = lastMakeup < 0.0f ? makeupB : lastMakeup;
        const auto mixA = lastMix < 0.0f ? mix : lastMix;
        lastMakeup = makeupB; lastMix = mix;
        float extreme = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const auto t = (float) (i + 1) / (float) n;
            const auto makeup = makeupA + (makeupB - makeupA) * t;
            const auto mixNow = mixA + (mix - mixA) * t;
            float pk = 0.0f;
            for (int c = 0; c < ch; ++c)
            {
                auto x = block.getSample (c, i);
                if (scEnabled) x = sc.process (c, x);
                pk = juce::jmax (pk, std::abs (x));
            }
            const auto g = step (pk);
            extreme = direction == upward ? juce::jmax (extreme, g) : juce::jmin (extreme, g);
            const auto wet = juce::Decibels::decibelsToGain (g) * makeup;
            float outPk = 0.0f;
            for (int c = 0; c < ch; ++c)
            {
                const auto x = block.getSample (c, i);
                auto y = x * wet;
                y = colour (c, y, g);
                y = mixNow * y + (1.0f - mixNow) * x;
                block.setSample (c, i, y);
                outPk = juce::jmax (outPk, std::abs (y));
            }
            fbLevel = outPk / juce::jmax (1.0e-6f, makeup);
        }
        return extreme;
    }

private:
    static constexpr int numSub = 16;
    float slidingMax (float x) noexcept
    {
        current = juce::jmax (current, x);
        float m = current;
        for (auto v : subMax) m = juce::jmax (m, v);
        if (++subCount >= subLen)
        {
            subMax[subPos] = current;
            subPos = (subPos + 1) % numSub;
            current = 0.0f;
            subCount = 0;
        }
        return m;
    }

    float colour (int c, float y, float gDb) noexcept
    {
        const auto amount = std::abs (gDb);
        if (character == fet && amount > 0.1f)
        {
            const auto k = 1.0f + amount / 20.0f;
            return std::tanh (y * k) / k;
        }
        if (character == tube && amount > 0.1f)
        {
            const auto d = 1.0f + amount / 30.0f;
            return dc.process (c, shaper::apply (shaper::tube, y * d) / d);
        }
        return y;
    }

    double fs = 48000.0;
    int channels = 2;
    float gainDb = 0.0f, rmsState = 0.0f, fbLevel = 0.0f, slowEnv = 0.0f, fastEnv = 0.0f, hold = 0.0f;
    float subMax[numSub] {}, current = 0.0f;
    int subPos = 0, subCount = 0, subLen = 30;
    Biquad sc, dc;
    bool scEnabled = false;
};

} // namespace xalza
