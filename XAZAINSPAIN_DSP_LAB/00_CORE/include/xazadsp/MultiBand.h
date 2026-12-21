// XazaDSP Core - Mid/Side and Linkwitz-Riley crossovers.
#pragma once
#include "Biquad.h"

namespace xaza::dsp
{
/** Mid/Side with the energy-preserving 1/2 convention: M = (L+R)/2, S = (L-R)/2, L = M+S, R = M-S (exact inverse). */
struct MidSide
{
    static void encode (float& l, float& r) noexcept { const float m = 0.5f * (l + r), s = 0.5f * (l - r); l = m; r = s; }
    static void decode (float& m, float& s) noexcept { const float l = m + s, r = m - s; m = l; s = r; }
};

/** 4th-order Linkwitz-Riley two-way split (two cascaded Butterworth biquads per side).
    low + high is an allpass (flat magnitude, phase of a 2nd-order allpass at fc). */
class LR4Crossover
{
public:
    void prepare (double sampleRate, double freq)
    {
        fs = sampleRate; setFrequency (freq); reset();
    }
    void setFrequency (double freq) noexcept
    {
        const auto lp = designBiquad (FilterType::LowPass, fs, freq, std::numbers::sqrt2 / 2.0);
        const auto hp = designBiquad (FilterType::HighPass, fs, freq, std::numbers::sqrt2 / 2.0);
        for (auto& b : lo) b.setCoeffs (lp);
        for (auto& b : hi) b.setCoeffs (hp);
        ap = designBiquad (FilterType::AllPass, fs, freq, std::numbers::sqrt2 / 2.0);
    }
    void reset() noexcept { for (auto& b : lo) b.reset(); for (auto& b : hi) b.reset(); }
    void process (double x, double& low, double& high) noexcept
    {
        low = lo[1].process (lo[0].process (x));
        high = hi[1].process (hi[0].process (x));
    }
    /** Allpass with the same phase as low+high: apply to other bands of a 3+ band split for phase alignment. */
    BiquadCoeffs allpassCoeffs() const noexcept { return ap; }
private:
    double fs = 48000.0;
    Biquad lo[2], hi[2];
    BiquadCoeffs ap;
};

/** N-band LR4 tree with allpass phase compensation, so the sum of bands is a pure allpass. Max 6 bands. */
class MultibandSplitter
{
public:
    static constexpr int maxBands = 6;
    void prepare (double sampleRate, const std::vector<double>& crossoverHz)
    {
        nb = std::min ((int) crossoverHz.size() + 1, maxBands);
        for (int i = 0; i < nb - 1; ++i) xo[i].prepare (sampleRate, crossoverHz[(size_t) i]);
        // band k (after split i, k < i) needs the allpass of every later crossover j > k
        for (int k = 0; k < nb; ++k)
            for (int j = 0; j < nb - 1; ++j) { comp[k][j].setCoeffs (xo[j].allpassCoeffs()); comp[k][j].reset(); }
    }
    int numBands() const noexcept { return nb; }
    /** Moves crossover i (0 .. numBands-2) without resetting the filter state (for smoothed automation). */
    void setCrossover (int i, double hz) noexcept
    {
        if (i < 0 || i >= nb - 1) return;
        xo[i].setFrequency (hz);
        for (int k = 0; k < nb; ++k) comp[k][i].setCoeffs (xo[i].allpassCoeffs());
    }
    /** Splits x into bands[0..nb-1] (low -> high). */
    void process (double x, double* bands) noexcept
    {
        double rest = x;
        for (int i = 0; i < nb - 1; ++i)
        {
            double low, high;
            xo[i].process (rest, low, high);
            bands[i] = low;
            rest = high;
        }
        bands[nb - 1] = rest;
        for (int k = 0; k < nb - 1; ++k)
            for (int j = k + 1; j < nb - 1; ++j) bands[k] = comp[k][j].process (bands[k]);
    }
    void reset() noexcept { for (auto& x : xo) x.reset(); for (auto& r : comp) for (auto& b : r) b.reset(); }
private:
    int nb = 2;
    LR4Crossover xo[maxBands - 1];
    Biquad comp[maxBands][maxBands - 1];
};
} // namespace xaza::dsp
