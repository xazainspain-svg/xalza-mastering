#pragma once

namespace xalza
{
/** Compressor engine for the XAZA MIX compressors (FC1 FET, OC1 opto, BC1 bus, VC1 vari-mu).
    Feed-forward, stereo-linked, no lookahead (the wet path stays aligned with the dry path for the
    parallel mix). Every style has its own detector, gain curve and ballistics; the harmonic colour is
    added afterwards by the oversampled ColorStage, so the gain cell itself never aliases.
    The peak detectors use a 10 ms sliding maximum: no ripple on steady tones above 100 Hz, so the
    gain does not modulate (no THD from the detector) even with the fastest release. */
/** 10 ms sliding maximum in 16 sub-windows (no ripple on steady tones above 100 Hz). */
struct SlidingMax10
{
    static constexpr int numSub = 16;
    float subMax[numSub] {}, current = 0.0f;
    int subPos = 0, subCount = 0, subLen = 30;
    void prepare (double fs) { subLen = juce::jmax (1, (int) std::round (0.010 * fs / numSub)); reset(); }
    void reset() noexcept { std::fill (std::begin (subMax), std::end (subMax), 0.0f); subPos = subCount = 0; current = 0.0f; }
    float operator() (float x) noexcept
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
};

class MixCompressor
{
public:
    enum Style { fet, opto, bus, varimu };

    int style = bus;
    float thresholdDb = -18.0f, ratio = 4.0f, kneeDb = 2.0f;
    float attackMs = 1.0f, releaseMs = 300.0f;
    bool autoRelease = false;   // bus / vari-mu: dual release (fast transients, slow sustained)
    bool allButtons = false;    // FET: over-compression of the "all ratios in" mode
    bool limitMode = false;     // opto: limit (higher ratio, harder knee)
    float emphasisDb = 0.0f;    // opto: detector HF emphasis (key high shelf)
    float keyHpfHz = 0.0f;      // key high pass (0 = off)

    void prepare (double newFs)
    {
        fs = newFs;
        peakMax.prepare (fs);
        rmsMax.prepare (fs);
        lastHpf = lastEmph = -1.0f;
        reset();
    }
    void reset() noexcept
    {
        peakMax.reset(); rmsMax.reset();
        rms = 0.0f; peakDb = 0.0f; gainDb = fastDb = slowDb = 0.0f; held = 0.0f;
        hp.reset(); shelf.reset();
    }

    /** Static curve: gain in dB (<= 0) for a detector level in dB. */
    float curveDb (float levelDb) const noexcept
    {
        const auto over = levelDb - thresholdDb;
        if (style == varimu)
        {
            // remote-cutoff tube: the ratio grows with the level, from 1:1 at the threshold to the
            // nominal ratio 18 dB above it (very wide, level-dependent knee)
            if (over <= 0.0f) return 0.0f;
            // integrate the slope so the curve stays monotonic: d(out)/d(in) = 1/r(in)
            const auto k = (ratio - 1.0f) / 18.0f;
            const auto x = juce::jmin (over, 18.0f);
            float out = std::log1p (k * x) / juce::jmax (1.0e-6f, k);
            if (over > 18.0f) out += (over - 18.0f) / ratio;
            return out - over;
        }
        const auto knee = juce::jmax (0.0f, kneeDb);
        const auto slope = 1.0f / juce::jmax (1.0f, ratio) - 1.0f;
        float g;
        if (knee > 0.0f && std::abs (over) <= knee * 0.5f)
        {
            const auto x = over + knee * 0.5f;
            g = slope * x * x / (2.0f * knee);
        }
        else g = over > 0.0f ? slope * over : 0.0f;
        if (allButtons && over > 0.0f) g -= juce::jmin (6.0f, over * 0.12f);   // over-compression: output falls when pushed
        return g;
    }

    /** Detector level (linear) for one sample of the key (already linked). */
    float detect (float key) noexcept
    {
        const auto pk = peakMax (key);
        if (style == fet) return pk;
        const auto c = std::exp (-1.0f / (0.010f * (float) fs));
        rms = c * rms + (1.0f - c) * key * key;
        // the one-pole RMS ripples at twice the signal frequency: hold its 10 ms maximum, so the
        // gain does not follow the waveform (no detector THD) on tones above 100 Hz
        const auto r = rmsMax (std::sqrt (rms) * 1.41421356f);
        if (style == opto || style == varimu) return r;   // program level: sine RMS reads as its peak
        return 0.5f * (pk + r);                            // bus: VCA, between peak and RMS
    }

    /** One sample of ballistics. Returns the gain in dB. */
    float step (float key) noexcept
    {
        const auto target = curveDb (juce::Decibels::gainToDecibels (detect (key), -120.0f));
        const auto coef = [this] (float ms) { return std::exp (-1.0f / (0.001f * juce::jmax (0.01f, ms) * (float) fs)); };
        if (style == opto)
        {
            // optical cell: ~10 ms attack; release in two stages, the second slower the longer
            // the cell was lit (memory of the photo-resistor)
            held = target < -1.0f ? juce::jmin (1.0f, held + 0.5f / (float) fs) : juce::jmax (0.0f, held - 0.25f / (float) fs);
            const bool down = target < gainDb;
            if (down) peakDb = juce::jmin (peakDb, target);
            else if (gainDb > -0.1f) peakDb = 0.0f;
            // first half of the recovery fast (60 ms), the rest 0.5..5 s
            const float ms = down ? attackMs : (gainDb < 0.5f * peakDb ? 60.0f : 500.0f + 4500.0f * held);
            const auto a = coef (ms);
            gainDb = a * gainDb + (1.0f - a) * target;
            return gainDb;
        }
        if (autoRelease)
        {
            // dual release: a fast state (release/4, transients) and a slow one (release*4, attack x3,
            // sustained material); the deeper of the two wins
            const auto af = coef (target < fastDb ? attackMs : releaseMs * 0.25f);
            const auto as = coef (target < slowDb ? attackMs * 3.0f : releaseMs * 4.0f);
            fastDb = af * fastDb + (1.0f - af) * target;
            slowDb = as * slowDb + (1.0f - as) * target;
            gainDb = juce::jmin (fastDb, slowDb);
            return gainDb;
        }
        const auto a = coef (target < gainDb ? attackMs : releaseMs);
        gainDb = a * gainDb + (1.0f - a) * target;
        return gainDb;
    }

    /** Key conditioning (high pass / opto emphasis) for one sample of one channel. */
    float key (int ch, float x) noexcept
    {
        if (keyHpfHz != lastHpf)
        {
            lastHpf = keyHpfHz;
            if (keyHpfHz > 10.0f) hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, keyHpfHz, 0.7071, 0.0));
        }
        if (emphasisDb != lastEmph)
        {
            lastEmph = emphasisDb;
            shelf.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highShelf, fs, 2500.0, 0.7071, emphasisDb));
        }
        if (keyHpfHz > 10.0f) x = hp.process (ch, x);
        if (emphasisDb > 0.05f) x = shelf.process (ch, x);
        return x;
    }

    float getGainDb() const noexcept { return gainDb; }

private:
    double fs = 48000.0;
    SlidingMax10 peakMax, rmsMax;
    float rms = 0.0f, peakDb = 0.0f, gainDb = 0.0f, fastDb = 0.0f, slowDb = 0.0f, held = 0.0f;
    float lastHpf = -1.0f, lastEmph = -1.0f;
    Biquad hp, shelf;
};

/** Shared processing of the four MIX compressors: key (internal / external), linked detector,
    gain with makeup, parallel mix (aligned, no lookahead) and the colour stage. */
struct MixCompChain
{
    MixCompressor comp;
    ColorStage color;
    std::vector<float> gains;
    float lastMix = -1.0f, lastIn = -1.0f;

    void prepare (double sr, int block, int ch)
    {
        comp.prepare (sr);
        color.prepare (sr, block, ch);
        gains.assign ((size_t) juce::jmax (32, block), 1.0f);
        lastMix = lastIn = -1.0f;
    }

    /** inputDb: gain into the compressor (FET / vari-mu drive). Returns the deepest gain of the block. */
    float process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& keySrc, bool external,
                   float inputDb, float mix, float colorAmount, int colorModel) noexcept
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (2, buffer.getNumChannels());
        if ((size_t) n > gains.size()) return 0.0f;
        const auto inB = juce::Decibels::decibelsToGain (inputDb);
        const auto inA = lastIn < 0.0f ? inB : lastIn;
        const auto mixA = lastMix < 0.0f ? mix : lastMix;
        lastIn = inB; lastMix = mix;
        const int kch = juce::jmin (2, keySrc.getNumChannels());
        float deepest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const auto t = (float) (i + 1) / (float) n;
            const auto ig = inA + (inB - inA) * t;
            float pk = 0.0f;
            for (int c = 0; c < kch; ++c)
                pk = juce::jmax (pk, std::abs (comp.key (c, keySrc.getSample (c, i) * (external ? 1.0f : ig))));
            const auto g = comp.step (pk);
            deepest = juce::jmin (deepest, g);
            gains[(size_t) i] = juce::Decibels::decibelsToGain (g) * ig;
        }
        for (int c = 0; c < ch; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const auto t = (float) (i + 1) / (float) n;
                const auto m = mixA + (mix - mixA) * t;
                d[i] = d[i] * (m * gains[(size_t) i] + (1.0f - m));
            }
        }
        color.process (buffer, colorAmount, colorModel, false);   // PluginBase auto gain covers it all
        return deepest;
    }
};
} // namespace xalza
