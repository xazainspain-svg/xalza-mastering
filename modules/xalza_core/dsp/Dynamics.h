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
            case tube:       { const auto b = 0.25f; return std::tanh (x + b) - std::tanh (b); }                // asymmetric -> even harmonics
            case transistor: return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f);               // harder knee
            case fold:       return std::sin (juce::jlimit (-2.5f, 2.5f, x)); // wavefolder-lite
        }
        return x;
    }
}
} // namespace xalza
