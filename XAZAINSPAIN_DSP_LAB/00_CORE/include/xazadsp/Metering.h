// XazaDSP Core - ITU-R BS.1770-4 / EBU R128 loudness, true peak, stereo correlation, gain matching.
#pragma once
#include "Biquad.h"
#include "Fir.h"
#include <array>

namespace xaza::dsp
{
/** K-weighting filter (BS.1770-4) for any sample rate: the two biquads are derived from their analogue
    prototypes (pre-shelf ~+4 dB above 1.68 kHz, RLB high-pass ~38 Hz) so they match the published
    48 kHz coefficients exactly and stay consistent at 44.1 .. 192 kHz. */
inline void kWeightingCoeffs (double fs, BiquadCoeffs& shelf, BiquadCoeffs& hp) noexcept
{
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (pi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                  2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (pi * f0 / fs), a0 = 1.0 + K / Q + K * K;
        hp = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
    }
}

/** Loudness meter: momentary (400 ms), short-term (3 s), gated integrated (BS.1770-4) and loudness range
    (EBU Tech 3342). Integrated / LRA use 0.01 LU histograms: no allocation while running, unlimited duration,
    quantisation error <= 0.005 LU. Channel weights: 1.0 for L/R/C, 1.41 for surrounds (setWeight). */
class LoudnessMeter
{
public:
    static constexpr double floorLufs = -200.0;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::max (1, numChannels);
        BiquadCoeffs s, h;
        kWeightingCoeffs (fs, s, h);
        shelf.assign ((size_t) channels, {}); hp.assign ((size_t) channels, {});
        for (int c = 0; c < channels; ++c) { shelf[(size_t) c].setCoeffs (s); hp[(size_t) c].setCoeffs (h); }
        weights.assign ((size_t) channels, 1.0);
        segLen = (int) std::lround (fs * 0.1);
        histI.assign (bins, 0); histS.assign (bins, 0);
        reset();
    }
    void setWeight (int ch, double w) { weights[(size_t) ch] = w; }

    void reset()
    {
        for (auto& f : shelf) f.reset();
        for (auto& f : hp) f.reset();
        segSum = 0.0; segCount = 0; segs.fill (0.0); segIdx = 0; segsFilled = 0;
        std::fill (histI.begin(), histI.end(), 0); std::fill (histS.begin(), histS.end(), 0);
        momentary = shortTerm = floorLufs; maxMomentary = maxShortTerm = floorLufs;
    }

    /** Interleaving-free: one call per frame with a pointer to `channels` samples. */
    void processFrame (const float* frame) noexcept
    {
        double sum = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            const double y = hp[(size_t) c].process (shelf[(size_t) c].process ((double) frame[c]));
            sum += weights[(size_t) c] * y * y;
        }
        segSum += sum;
        if (++segCount == segLen) closeSegment();
    }

    /** Non-interleaved block. */
    void process (const float* const* chans, int n) noexcept
    {
        float frame[16];
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < std::min (channels, 16); ++c) frame[c] = chans[c][i];
            processFrame (frame);
        }
    }

    double getMomentary() const noexcept { return momentary; }
    double getShortTerm() const noexcept { return shortTerm; }
    double getMaxMomentary() const noexcept { return maxMomentary; }
    double getMaxShortTerm() const noexcept { return maxShortTerm; }

    double getIntegrated() const noexcept
    {
        const double absGate = gatedMean (histI, -70.0);
        if (absGate <= floorLufs) return floorLufs;
        return gatedMean (histI, absGate - 10.0);
    }

    /** EBU Tech 3342: short-term values (10 per second), absolute gate -70, relative gate -20 LU, L95 - L10. */
    double getLoudnessRange() const noexcept
    {
        const double absMean = gatedMean (histS, -70.0);
        if (absMean <= floorLufs) return 0.0;
        const double gate = absMean - 20.0;
        const int first = std::max (0, binOf (gate));
        long long total = 0;
        for (int b = first; b < bins; ++b) total += histS[(size_t) b];
        if (total == 0) return 0.0;
        auto percentile = [&] (double q)
        {
            const long long target = (long long) std::ceil (q * (double) total);
            long long acc = 0;
            for (int b = first; b < bins; ++b) { acc += histS[(size_t) b]; if (acc >= std::max (1LL, target)) return centre (b); }
            return centre (bins - 1);
        };
        return percentile (0.95) - percentile (0.10);
    }

    static double powerToLufs (double meanSquare) noexcept { return meanSquare > 0.0 ? -0.691 + 10.0 * std::log10 (meanSquare) : floorLufs; }

private:
    static constexpr double histLo = -70.0, histStep = 0.01;
    static constexpr int bins = 8001;   // -70 .. +10 LUFS
    static int binOf (double l) noexcept { return (int) std::floor ((l - histLo) / histStep + 0.5); }
    static double centre (int b) noexcept { return histLo + b * histStep; }

    void closeSegment() noexcept
    {
        segs[(size_t) segIdx] = segSum / segLen;
        segIdx = (segIdx + 1) % 30;
        segSum = 0.0; segCount = 0;
        ++segsFilled;
        auto meanOf = [&] (int count)
        {
            double s = 0.0;
            for (int k = 1; k <= count; ++k) s += segs[(size_t) ((segIdx - k + 30) % 30)];
            return s / count;
        };
        if (segsFilled >= 4)
        {
            momentary = powerToLufs (meanOf (4));
            maxMomentary = std::max (maxMomentary, momentary);
            const int b = binOf (momentary);
            if (momentary > -70.0 && b >= 0 && b < bins) ++histI[(size_t) b];   // blocks at/below -70 are gated anyway
        }
        if (segsFilled >= 30)
        {
            shortTerm = powerToLufs (meanOf (30));
            maxShortTerm = std::max (maxShortTerm, shortTerm);
            const int b = binOf (shortTerm);
            if (shortTerm > -70.0 && b >= 0 && b < bins) ++histS[(size_t) b];
        }
    }

    /** Loudness of the mean power of the histogram blocks above gate (strictly greater, per BS.1770). */
    static double gatedMean (const std::vector<long long>& h, double gate) noexcept
    {
        double p = 0.0; long long n = 0;
        for (int b = 0; b < bins; ++b)
        {
            const double l = centre (b);
            if (h[(size_t) b] == 0 || l <= gate) continue;
            p += (double) h[(size_t) b] * std::pow (10.0, (l + 0.691) / 10.0);
            n += h[(size_t) b];
        }
        return n == 0 ? floorLufs : powerToLufs (p / (double) n);
    }

    double fs = 48000.0;
    int channels = 2, segLen = 4800, segCount = 0, segIdx = 0;
    long long segsFilled = 0;
    double segSum = 0.0, momentary = floorLufs, shortTerm = floorLufs, maxMomentary = floorLufs, maxShortTerm = floorLufs;
    std::array<double, 30> segs {};
    std::vector<Biquad> shelf, hp;
    std::vector<double> weights;
    std::vector<long long> histI, histS;
};

/** True-peak detector (BS.1770-4 Annex 2 method: oversample >= 4x at 48 kHz, take the absolute maximum).
    Factor auto-selected so the oversampled rate is >= 192 kHz. process() returns the true peak of the newest
    reconstructed interval (delayed by latency() samples). */
class TruePeakDetector
{
public:
    void prepare (double sampleRate, int numChannels, int forcedFactor = 0, int tapsPerPhase = 32)
    {
        factor = forcedFactor > 0 ? forcedFactor : std::max (1, nextPowerOfTwo ((int) std::ceil (192000.0 / sampleRate - 1.0e-9)));
        taps = std::max (4, tapsPerPhase & ~1);
        coeffs.assign ((size_t) (factor * taps), 0.0f);
        for (int p = 0; p < factor; ++p)
        {
            double sum = 0.0;
            for (int j = 0; j < taps; ++j) sum += kaiserSinc ((double) p / factor - (j - taps / 2 + 1), 1.0, taps * 0.5, 8.0);
            for (int j = 0; j < taps; ++j)
                coeffs[(size_t) (p * taps + j)] = (float) (kaiserSinc ((double) p / factor - (j - taps / 2 + 1), 1.0, taps * 0.5, 8.0) / sum);
        }
        hist.assign ((size_t) std::max (1, numChannels), std::vector<float> ((size_t) (2 * taps), 0.0f));
        pos.assign (hist.size(), 0);
        maxPeak = 0.0;
    }
    void reset() { for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f); std::fill (pos.begin(), pos.end(), 0); maxPeak = 0.0; }
    int latency() const noexcept { return taps / 2; }
    int getFactor() const noexcept { return factor; }

    double process (int ch, float x) noexcept
    {
        auto& h = hist[(size_t) ch];
        auto& p = pos[(size_t) ch];
        h[(size_t) p] = h[(size_t) (p + taps)] = x;
        p = (p + 1) % taps;
        const float* w = h.data() + p;
        double pk = std::abs ((double) w[taps / 2 - 1]);   // phase 0 is the sample itself
        for (int ph = 1; ph < factor; ++ph)
            pk = std::max (pk, (double) std::abs (dot (w, coeffs.data() + ph * taps, taps)));
        maxPeak = std::max (maxPeak, pk);
        return pk;
    }
    void resetMax() noexcept { maxPeak = 0.0; }
    double getMaxTruePeak() const noexcept { return maxPeak; }
    double getMaxTruePeakDb() const noexcept { return gainToDb (maxPeak); }

private:
    int factor = 4, taps = 32;
    std::vector<float> coeffs;
    std::vector<std::vector<float>> hist;
    std::vector<int> pos;
    double maxPeak = 0.0;
};

/** Stereo phase correlation (Pearson, exponentially averaged), -1 .. +1; 0 for silence. */
class CorrelationMeter
{
public:
    void prepare (double sampleRate, double integrationS = 0.3) noexcept { a = timeConstantCoeff (integrationS, sampleRate); reset(); }
    void reset() noexcept { lr = ll = rr = 0.0; }
    double process (double l, double r) noexcept
    {
        lr = l * r + a * (lr - l * r);
        ll = l * l + a * (ll - l * l);
        rr = r * r + a * (rr - r * r);
        return value();
    }
    double value() const noexcept
    {
        const double d = std::sqrt (ll * rr);
        return d > 1.0e-20 ? std::clamp (lr / d, -1.0, 1.0) : 0.0;
    }
private:
    double a = 0.0, lr = 0.0, ll = 0.0, rr = 0.0;
};

/** Crest factor (peak / RMS in dB) over the whole run. */
class CrestFactorMeter
{
public:
    void reset() noexcept { peak = 0.0; sumSq = 0.0; n = 0; }
    void process (double x) noexcept { peak = std::max (peak, std::abs (x)); sumSq += x * x; ++n; }
    double rmsDb() const noexcept { return n ? powerToDb (sumSq / (double) n) : -240.0; }
    double peakDb() const noexcept { return gainToDb (peak); }
    double crestDb() const noexcept { return peakDb() - rmsDb(); }
private:
    double peak = 0.0, sumSq = 0.0;
    long long n = 0;
};

/** Gain (dB) that brings `measuredLufs` to `referenceLufs`, clamped. For level-matched A/B comparisons. */
inline double matchGainDb (double referenceLufs, double measuredLufs, double maxDb = 24.0) noexcept
{
    if (referenceLufs <= LoudnessMeter::floorLufs || measuredLufs <= LoudnessMeter::floorLufs) return 0.0;
    return std::clamp (referenceLufs - measuredLufs, -maxDb, maxDb);
}
} // namespace xaza::dsp
