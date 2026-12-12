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
        float compress = 0.0f;      // 0..1   spectral compression amount
        float attackMs = 5.0f, releaseMs = 80.0f;
        float lowHz = 20.0f, highHz = 20000.0f;
        float tilt = 0.0f;          // -1..1  favour lows (-) or highs (+)
        bool active[maxChannels] { true, true };
    };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = juce::jlimit (1, maxChannels, numChannels);
        const int order = sampleRate <= 50000.0 ? 11 : sampleRate <= 100000.0 ? 12 : 13;
        fft = std::make_unique<juce::dsp::FFT> (order);
        size = 1 << order;
        hop = size / 4;
        bins = size / 2 + 1;
        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
        for (int c = 0; c < maxChannels; ++c)
        {
            inFifo[c].assign ((size_t) size, 0.0f);
            outFifo[c].assign ((size_t) size, 0.0f);
            spectrum[c].assign ((size_t) size * 2, 0.0f);
        }
        levelDb.assign ((size_t) bins, -120.0f);
        prefix.assign ((size_t) bins + 1, 0.0);
        slowDb.assign ((size_t) bins, -120.0f);
        targetDb.assign ((size_t) bins, 0.0f);
        gainDb.assign ((size_t) bins, 0.0f);
        smoothDb.assign ((size_t) bins, 0.0f);
        fill = 0;
        for (auto& d : display) d = 0.0f;
    }

    int getLatencySamples() const noexcept { return size; }

    /** Reduction (dB, <= 0) at a frequency, for the screen. Lock-free. */
    float reductionAt (float hz) const noexcept
    {
        const auto pos = (std::log2 (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log2 (1000.0f)) * (displayPoints - 1);
        const auto i = juce::jlimit (0, displayPoints - 2, (int) pos);
        const auto t = pos - (float) i;
        return display[(size_t) i].load() * (1.0f - t) + display[(size_t) i + 1].load() * t;
    }
    float popDeepest() noexcept { return deepest.exchange (0.0f); }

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
            prefix[(size_t) k + 1] = prefix[(size_t) k] + db;
        }

        const float frameRate = (float) (fs / hop);
        const float slowCoeff = std::exp (-1.0f / (1.5f * frameRate));                   // 1.5 s spectral average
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

            slowDb[(size_t) k] = slowCoeff * slowDb[(size_t) k] + (1.0f - slowCoeff) * lvl;
            const auto res = juce::jlimit (0.0f, 18.0f, (lvl - env - offset) * 0.8f) * s.depth;
            const auto cmp = juce::jlimit (0.0f, 12.0f, (lvl - slowDb[(size_t) k] - 3.0f) * 0.5f) * s.compress;

            // focus range with half-octave fades, tilt as a depth multiplier
            const auto hz = (float) k * binHz;
            float w = 1.0f;
            if (hz < s.lowHz)  w *= juce::jlimit (0.0f, 1.0f, 1.0f + 2.0f * std::log2 (hz / s.lowHz));
            if (hz > s.highHz) w *= juce::jlimit (0.0f, 1.0f, 1.0f - 2.0f * std::log2 (hz / s.highHz));
            w *= juce::jlimit (0.0f, 2.0f, std::exp2 (s.tilt * std::log2 (hz / 1000.0f) * 0.5f));
            // ignore near-silent bins (no gain riding on the noise floor)
            if (lvl < -90.0f) w = 0.0f;
            targetDb[(size_t) k] = -juce::jmin (24.0f, (res + cmp) * w);
        }
        targetDb[0] = 0.0f;

        // time smoothing per bin, then a 3-bin frequency smoothing to avoid spectral holes
        for (int k = 0; k < bins; ++k)
        {
            auto& g = gainDb[(size_t) k];
            const auto t = targetDb[(size_t) k];
            g = t < g ? atk * g + (1.0f - atk) * t : rel * g + (1.0f - rel) * t;
        }
        float worst = 0.0f;
        for (int k = 0; k < bins; ++k)
        {
            const auto a = gainDb[(size_t) juce::jmax (0, k - 1)], b = gainDb[(size_t) k], c = gainDb[(size_t) juce::jmin (bins - 1, k + 1)];
            smoothDb[(size_t) k] = 0.25f * a + 0.5f * b + 0.25f * c;
            worst = juce::jmin (worst, smoothDb[(size_t) k]);
        }
        if (worst < deepest.load()) deepest = worst;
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
            fft->performRealOnlyInverseTransform (sp.data());

            auto& out = outFifo[c];
            std::copy (out.begin() + hop, out.end(), out.begin());
            std::fill (out.end() - hop, out.end(), 0.0f);
            for (int i = 0; i < size; ++i) out[(size_t) i] += sp[(size_t) i] * window[(size_t) i] * (1.0f / 1.5f);

            auto& in = inFifo[c];
            std::copy (in.begin() + hop, in.end(), in.begin());
        }
    }

    double fs = 48000.0;
    int channels = 2, size = 2048, hop = 512, bins = 1025, fill = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window;
    std::array<std::vector<float>, maxChannels> inFifo, outFifo, spectrum;
    std::vector<float> levelDb, slowDb, targetDb, gainDb, smoothDb;
    std::vector<double> prefix;
    std::array<std::atomic<float>, displayPoints> display {};
    std::atomic<float> deepest { 0.0f };
};
} // namespace xalza
