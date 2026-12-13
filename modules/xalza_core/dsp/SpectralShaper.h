#pragma once

namespace xalza
{
/** STFT dynamic spectral processor (resonance suppressor + spectrum compressor).
    Hann/Hann windows with 75 % overlap (constant overlap-add), latency = FFT size.
    Per frame and per bin:
      - resonance:  level above a log-frequency smoothed envelope of the same frame
      - compressor: level above that bin's own slow average
    The two reductions are summed, shaped by focus range and tilt, smoothed in time
    (attack/release per bin) and across neighbouring bins, then applied to the spectrum.
    Detection is linked across the active channels, so the stereo image is preserved.
    No allocation after prepare(). */
class SpectralShaper
{
public:
    static constexpr int maxChannels = 2, displayPoints = 128;

    struct Settings
    {
        float depth = 0.5f;         // 0..1   resonance suppression amount
        float sharpness = 0.5f;     // 0..1   narrow (1) or broad (0) resonances
        float selectivity = 0.5f;   // 0..1   how far above the envelope a bin must be
        float compress = 0.0f;      // -1..1  spectral compression (+) or anti-compression / expansion (-)
        float attackMs = 5.0f, releaseMs = 80.0f;
        float lowHz = 20.0f, highHz = 20000.0f;
        float tilt = 0.0f;          // -1..1  favour lows (-) or highs (+)
        float impact = 0.0f;        // 0..1   onset boost per frequency (punch)
        float impactTone = 0.0f;    // -1..1  low punch (-) or attack / click (+)
        float micro = 0.0f;         // -1..1  micro-dynamics: enhance (+) or smooth (-) fast detail
        float stereoFix = 0.0f;     // 0..1   tame anti-phase (side > mid) per frequency
        float monoBelowHz = 0.0f;   // 0 = off, else bins below are made mono (half-octave fade)
        float balanceFix = 0.0f;    // 0..1   pull per-frequency L/R imbalance to the centre
        float match = 0.0f;         // 0..1   amount of the reference match curve
        bool msInput = false;       // channels are already M/S (stereo corrector maps accordingly)
        bool active[maxChannels] { true, true };
    };

    /** Allocates for the standard FFT size (2048 at 44.1/48 kHz, scaled with the rate) and its
        half-size low-latency variant; setLowLatency() switches between them without allocating. */
    void prepare (double sampleRate, int numChannels, bool lowLatency = false)
    {
        fs = sampleRate;
        channels = juce::jlimit (1, maxChannels, numChannels);
        baseOrder = sampleRate <= 50000.0 ? 11 : sampleRate <= 100000.0 ? 12 : 13;
        ffts[0] = std::make_unique<juce::dsp::FFT> (baseOrder);
        ffts[1] = std::make_unique<juce::dsp::FFT> (baseOrder - 1);
        const int maxSize = 1 << baseOrder, maxBins = maxSize / 2 + 1;
        window.assign ((size_t) maxSize, 0.0f);
        for (int c = 0; c < maxChannels; ++c)
        {
            inFifo[c].assign ((size_t) maxSize, 0.0f);
            outFifo[c].assign ((size_t) maxSize, 0.0f);
            spectrum[c].assign ((size_t) maxSize * 2, 0.0f);
        }
        for (auto* v : { &levelDb, &slowDb, &targetDb, &gainDb, &smoothDb, &medDb, &balDb, &binToDisplay })
            v->assign ((size_t) maxBins, 0.0f);
        prefix.assign ((size_t) maxBins + 1, 0.0);
        rotDir.assign ((size_t) maxBins, 0);
        resetLearning();
        configure (lowLatency);
    }

    /** Standard (FFT = 2048 at 48 kHz, latency 42.7 ms) or low latency (1024, 21.3 ms; coarser
        bass resolution). Real-time safe: no allocation; the processing state restarts. */
    void setLowLatency (bool low) noexcept { if (low != lowLatencyMode) configure (low); }
    bool isLowLatency() const noexcept { return lowLatencyMode; }

    int getLatencySamples() const noexcept { return size; }
    int getMaxLatencySamples() const noexcept { return 1 << baseOrder; }

    /** Gain change (dB; negative = cut, positive = expansion boost) at a frequency, for the screen. Lock-free. */
    float reductionAt (float hz) const noexcept
    {
        const auto pos = (std::log2 (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log2 (1000.0f)) * (displayPoints - 1);
        const auto i = juce::jlimit (0, displayPoints - 2, (int) pos);
        const auto t = pos - (float) i;
        return display[(size_t) i].load() * (1.0f - t) + display[(size_t) i + 1].load() * t;
    }
    /** Reference-match curve on the display grid (dB per point). Lock-free; any thread. */
    void setMatchCurve (const std::array<float, displayPoints>& db) noexcept
    {
        for (int i = 0; i < displayPoints; ++i) matchCurve[(size_t) i] = db[(size_t) i];
    }
    float getMatchCurve (int i) const noexcept { return matchCurve[(size_t) i].load(); }

    /** Long-term average input spectrum (dB per display point) learnt since resetLearning(). */
    void resetLearning() noexcept { resetRequest = true; }
    float getLearntDb (int i) const noexcept
    {
        const auto f = (float) learnFrames.load();
        return f > 0 ? 10.0f * std::log10 (learnPower[(size_t) i].load() / f + 1.0e-14f) : -120.0f;
    }
    int getLearntFrames() const noexcept { return learnFrames.load(); }

    float popDeepest() noexcept { return deepest.exchange (0.0f); }
    float popMaxBoost() noexcept { return maxBoost.exchange (0.0f); }

    void process (const juce::dsp::AudioBlock<float>& block, const Settings& s) noexcept
    {
        const int n = (int) block.getNumSamples(), ch = juce::jmin ((int) block.getNumChannels(), channels);
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < ch; ++c)
            {
                inFifo[c][(size_t) (size - hop + fill)] = block.getSample (c, i);
                block.setSample (c, i, outFifo[c][(size_t) fill]);
            }
            if (++fill == hop)
            {
                fill = 0;
                processFrame (ch, s);
            }
        }
    }

private:
    /** Per-bin stereo corrector: mono below a frequency, phase correction of out-of-phase bins and
        per-frequency L/R balance correction (smoothed). Works on L/R or M/S input. */
    void correctStereo (const Settings& s, float binHz, float balCoeff) noexcept
    {
        using C = std::complex<float>;
        auto& a = spectrum[0];
        auto& b = spectrum[1];
        for (int k = 1; k < bins; ++k)
        {
            const C x0 (a[(size_t) (2 * k)], a[(size_t) (2 * k + 1)]), x1 (b[(size_t) (2 * k)], b[(size_t) (2 * k + 1)]);
            C m = s.msInput ? x0 : 0.5f * (x0 + x1);
            C sd = s.msInput ? x1 : 0.5f * (x0 - x1);
            const auto hz = (float) k * binHz;

            if (s.monoBelowHz > 20.0f)
                sd *= juce::jlimit (0.0f, 1.0f, 2.0f * std::log2 (hz / s.monoBelowHz));   // 0 below, fades in over half an octave

            if (s.stereoFix > 0.0f)
            {
                // phase corrector: where L and R are more than 90 degrees apart (they cancel in mono),
                // rotate both towards each other. Keeps each channel's level, restores mono compatibility.
                C l = m + sd, r = m - sd;
                if (std::abs (l) > 1.0e-9f && std::abs (r) > 1.0e-9f)
                {
                    auto d = std::arg (l) - std::arg (r);
                    d = std::remainder (d, juce::MathConstants<float>::twoPi);
                    const auto excess = std::abs (d) - juce::MathConstants<float>::halfPi;
                    if (excess > 0.0f)
                    {
                        // near 180 degrees the direction is ambiguous and would flip between frames
                        // (overlapping frames rotated opposite ways cancel): keep this bin's last direction
                        auto& dir = rotDir[(size_t) k];
                        if (dir == 0 || std::abs (d) < 0.85f * juce::MathConstants<float>::pi) dir = d > 0.0f ? 1 : -1;
                        const auto turn = 0.5f * excess * s.stereoFix * (float) dir;
                        l *= std::polar (1.0f, -turn);
                        r *= std::polar (1.0f, turn);
                        m = 0.5f * (l + r); sd = 0.5f * (l - r);
                    }
                }
            }

            if (s.balanceFix > 0.0f)
            {
                C l = m + sd, r = m - sd;
                const auto bal = juce::jlimit (-12.0f, 12.0f, 20.0f * std::log10 ((std::abs (l) + 1.0e-9f) / (std::abs (r) + 1.0e-9f)));
                auto& sm = balDb[(size_t) k];
                sm = balCoeff * sm + (1.0f - balCoeff) * bal;
                const auto corr = std::pow (10.0f, -sm * s.balanceFix / 40.0f);
                l *= corr; r /= corr;
                m = 0.5f * (l + r); sd = 0.5f * (l - r);
            }

            const C y0 = s.msInput ? m : m + sd, y1 = s.msInput ? sd : m - sd;
            a[(size_t) (2 * k)] = y0.real(); a[(size_t) (2 * k + 1)] = y0.imag();
            b[(size_t) (2 * k)] = y1.real(); b[(size_t) (2 * k + 1)] = y1.imag();
            if (k < size / 2)
            {
                a[(size_t) (2 * (size - k))] = y0.real(); a[(size_t) (2 * (size - k) + 1)] = -y0.imag();
                b[(size_t) (2 * (size - k))] = y1.real(); b[(size_t) (2 * (size - k) + 1)] = -y1.imag();
            }
        }
    }

    void processFrame (int ch, const Settings& s) noexcept
    {
        // analysis
        for (int c = 0; c < ch; ++c)
        {
            auto& sp = spectrum[c];
            std::fill (sp.begin(), sp.end(), 0.0f);
            for (int i = 0; i < size; ++i) sp[(size_t) i] = inFifo[c][(size_t) i] * window[(size_t) i];
            fft->performRealOnlyForwardTransform (sp.data());
        }

        // linked detection over the active channels
        int nActive = 0;
        for (int c = 0; c < ch; ++c) nActive += s.active[c] ? 1 : 0;
        const float norm = 4.0f / (float) size;   // ~ sine peak -> 1.0 with a Hann window
        prefix[0] = 0.0;
        std::fill (displayAcc.begin(), displayAcc.end(), 0.0f);
        std::fill (displayCount.begin(), displayCount.end(), 0);
        for (int k = 0; k < bins; ++k)
        {
            float p = 0.0f;
            for (int c = 0; c < ch; ++c)
                if (s.active[c])
                {
                    const auto re = spectrum[c][(size_t) (2 * k)], im = spectrum[c][(size_t) (2 * k + 1)];
                    p += re * re + im * im;
                }
            const auto db = 10.0f * std::log10 (p / (float) juce::jmax (1, nActive) * norm * norm + 1.0e-14f);
            levelDb[(size_t) k] = db;
            if (k > 0)
            {
                const auto d = (size_t) std::round (binToDisplay[(size_t) k]);
                displayAcc[d] += std::pow (10.0f, db * 0.1f);
                ++displayCount[d];
            }
            prefix[(size_t) k + 1] = prefix[(size_t) k] + db;
        }

        const float frameRate = (float) (fs / hop);
        const float slowCoeff = std::exp (-1.0f / (1.5f * frameRate));                   // 1.5 s spectral average
        const float medCoeff = std::exp (-1.0f / (0.08f * frameRate));                   // 80 ms trend
        const float balCoeff = std::exp (-1.0f / (0.3f * frameRate));                    // 300 ms balance

        // long-term learning of the input spectrum (for the reference agent)
        if (resetRequest.exchange (false))
        {
            for (auto& v : learnPower) v = 0.0f;
            learnFrames = 0;
        }
        {
            float total = 0.0f;
            for (int p = 0; p < displayPoints; ++p) total += displayAcc[(size_t) p];
            if (total > 1.0e-7f)   // skip silence
            {
                for (int p = 0; p < displayPoints; ++p)
                    if (displayCount[(size_t) p] > 0)
                        learnPower[(size_t) p] = learnPower[(size_t) p].load() + displayAcc[(size_t) p] / (float) displayCount[(size_t) p];
                learnFrames = learnFrames.load() + 1;
            }
        }
        const float atk = std::exp (-1.0f / juce::jmax (1.0e-3f, 0.001f * s.attackMs * frameRate));
        const float rel = std::exp (-1.0f / juce::jmax (1.0e-3f, 0.001f * s.releaseMs * frameRate));
        const float octaves = juce::jmap (s.sharpness, 1.0f, 1.0f / 6.0f);              // envelope width
        const float r = std::exp2 (octaves * 0.5f);
        const float offset = juce::jmap (s.selectivity, 0.0f, 12.0f);
        const float binHz = (float) fs / (float) size;

        for (int k = 1; k < bins; ++k)
        {
            const int lo = juce::jlimit (0, bins - 1, juce::jmin (k - 1, (int) std::floor ((float) k / r)));
            const int hi = juce::jlimit (0, bins - 1, juce::jmax (k + 1, (int) std::ceil ((float) k * r)));
            const auto env = (float) ((prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (double) (hi - lo + 1));
            const auto lvl = levelDb[(size_t) k];

            slowDb[(size_t) k] = primed ? slowCoeff * slowDb[(size_t) k] + (1.0f - slowCoeff) * lvl : lvl;
            const auto dev = lvl - (primed ? medDb[(size_t) k] : lvl);   // fast deviation vs ~80 ms trend
            medDb[(size_t) k] = primed ? medCoeff * medDb[(size_t) k] + (1.0f - medCoeff) * lvl : lvl;
            const auto res = juce::jlimit (0.0f, 18.0f, (lvl - env - offset) * 0.8f) * s.depth;
            const auto above = lvl - slowDb[(size_t) k];
            // + : pull bins that rise above their average down (spectral compressor)
            // - : push them further up (anti-compression: restores squashed transients per frequency)
            const auto cmp = s.compress >= 0.0f ? juce::jlimit (0.0f, 12.0f, (above - 3.0f) * 0.5f) * s.compress
                                                : -juce::jlimit (0.0f, 9.0f, (above - 1.0f) * 0.6f) * -s.compress;

            const auto hz = (float) k * binHz;
            // impact: boost onsets (level jumping above its short trend), weighted to lows or highs
            const auto toneW = juce::jlimit (0.0f, 2.0f, 1.0f + s.impactTone * std::log2 (hz / 250.0f) / 3.0f);
            const auto punch = juce::jlimit (0.0f, 8.0f, (dev - 1.0f) * 0.7f) * s.impact * toneW;
            // micro-dynamics: scale the fast deviation itself (+ more detail, - smoother)
            const auto microDb = juce::jlimit (-6.0f, 6.0f, dev) * 0.5f * s.micro;

            // focus range with half-octave fades, tilt as a depth multiplier
            float w = 1.0f;
            if (hz < s.lowHz)  w *= juce::jlimit (0.0f, 1.0f, 1.0f + 2.0f * std::log2 (hz / s.lowHz));
            if (hz > s.highHz) w *= juce::jlimit (0.0f, 1.0f, 1.0f - 2.0f * std::log2 (hz / s.highHz));
            w *= juce::jlimit (0.0f, 2.0f, std::exp2 (s.tilt * std::log2 (hz / 1000.0f) * 0.5f));
            // ignore near-silent bins (no gain riding on the noise floor)
            if (lvl < -90.0f) w = 0.0f;
            targetDb[(size_t) k] = juce::jlimit (-24.0f, 9.0f, (punch + microDb - res - cmp) * w);
        }
        targetDb[0] = 0.0f;
        primed = true;

        // time smoothing per bin, then a 3-bin frequency smoothing to avoid spectral holes
        for (int k = 0; k < bins; ++k)
        {
            auto& g = gainDb[(size_t) k];
            const auto t = targetDb[(size_t) k];
            // moving away from 0 dB (cut or boost) uses attack, returning uses release
            g = std::abs (t) > std::abs (g) ? atk * g + (1.0f - atk) * t : rel * g + (1.0f - rel) * t;
        }
        float worst = 0.0f, best = 0.0f;
        for (int k = 0; k < bins; ++k)
        {
            const auto a = gainDb[(size_t) juce::jmax (0, k - 1)], b = gainDb[(size_t) k], c = gainDb[(size_t) juce::jmin (bins - 1, k + 1)];
            const auto pos = binToDisplay[(size_t) k];
            const auto i0 = (size_t) pos;
            const auto frac = pos - (float) i0;
            const auto matchDb = s.match * (matchCurve[i0].load() * (1.0f - frac) + matchCurve[i0 + 1].load() * frac);
            smoothDb[(size_t) k] = 0.25f * a + 0.5f * b + 0.25f * c + matchDb;
            worst = juce::jmin (worst, smoothDb[(size_t) k]);
            best = juce::jmax (best, smoothDb[(size_t) k]);
        }
        if (worst < deepest.load()) deepest = worst;
        if (best > maxBoost.load()) maxBoost = best;
        for (int p = 0; p < displayPoints; ++p)
        {
            const auto hz = 20.0f * std::pow (1000.0f, (float) p / (displayPoints - 1));
            display[(size_t) p] = smoothDb[(size_t) juce::jlimit (0, bins - 1, (int) std::round (hz / binHz))];
        }

        // apply to the active channels, resynthesise, overlap-add
        for (int c = 0; c < ch; ++c)
        {
            auto& sp = spectrum[c];
            if (s.active[c])
                for (int k = 0; k < bins; ++k)
                {
                    const auto g = juce::Decibels::decibelsToGain (smoothDb[(size_t) k]);
                    sp[(size_t) (2 * k)] *= g;
                    sp[(size_t) (2 * k + 1)] *= g;
                    if (k > 0 && k < size / 2)
                    {
                        sp[(size_t) (2 * (size - k))] *= g;
                        sp[(size_t) (2 * (size - k) + 1)] *= g;
                    }
                }
        }

        if (ch == 2 && (s.stereoFix > 0.0f || s.monoBelowHz > 20.0f || s.balanceFix > 0.0f))
            correctStereo (s, binHz, balCoeff);

        for (int c = 0; c < ch; ++c)
        {
            auto& sp = spectrum[c];
            fft->performRealOnlyInverseTransform (sp.data());

            auto& out = outFifo[c];
            std::copy (out.begin() + hop, out.begin() + size, out.begin());
            std::fill (out.begin() + (size - hop), out.begin() + size, 0.0f);
            for (int i = 0; i < size; ++i) out[(size_t) i] += sp[(size_t) i] * window[(size_t) i] * (1.0f / 1.5f);

            auto& in = inFifo[c];
            std::copy (in.begin() + hop, in.begin() + size, in.begin());
        }
    }

    double fs = 48000.0;
    bool primed = false;
    void configure (bool low) noexcept
    {
        lowLatencyMode = low;
        size = 1 << (baseOrder - (low ? 1 : 0));
        hop = size / 4;
        bins = size / 2 + 1;
        fft = ffts[low ? 1 : 0].get();
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
        for (int c = 0; c < maxChannels; ++c)
        {
            std::fill (inFifo[c].begin(), inFifo[c].end(), 0.0f);
            std::fill (outFifo[c].begin(), outFifo[c].end(), 0.0f);
            std::fill (spectrum[c].begin(), spectrum[c].end(), 0.0f);
        }
        std::fill (levelDb.begin(), levelDb.end(), -120.0f);
        std::fill (slowDb.begin(), slowDb.end(), -120.0f);
        std::fill (medDb.begin(), medDb.end(), -120.0f);
        for (auto* v : { &targetDb, &gainDb, &smoothDb, &balDb }) std::fill (v->begin(), v->end(), 0.0f);
        std::fill (prefix.begin(), prefix.end(), 0.0);
        std::fill (rotDir.begin(), rotDir.end(), (signed char) 0);
        for (int k = 0; k < bins; ++k)
        {
            const auto hz = juce::jmax (20.0f, (float) k * (float) fs / (float) size);
            binToDisplay[(size_t) k] = juce::jlimit (0.0f, (float) displayPoints - 1.001f,
                                                     std::log2 (hz / 20.0f) / std::log2 (1000.0f) * (displayPoints - 1));
        }
        fill = 0;
        primed = false;
        for (auto& d : display) d = 0.0f;
    }

    int channels = 2, size = 2048, hop = 512, bins = 1025, fill = 0, baseOrder = 11;
    bool lowLatencyMode = false;
    std::array<std::unique_ptr<juce::dsp::FFT>, 2> ffts;
    juce::dsp::FFT* fft = nullptr;
    std::vector<float> window;
    std::array<std::vector<float>, maxChannels> inFifo, outFifo, spectrum;
    std::vector<float> levelDb, slowDb, targetDb, gainDb, smoothDb;
    std::vector<double> prefix;
    std::vector<float> medDb, balDb, binToDisplay;
    std::vector<signed char> rotDir;
    std::array<float, displayPoints> displayAcc {};
    std::array<int, displayPoints> displayCount {};
    std::array<std::atomic<float>, displayPoints> matchCurve {}, learnPower {};
    std::atomic<int> learnFrames { 0 };
    std::atomic<bool> resetRequest { false };
    std::array<std::atomic<float>, displayPoints> display {};
    std::atomic<float> deepest { 0.0f }, maxBoost { 0.0f };
};
} // namespace xalza
