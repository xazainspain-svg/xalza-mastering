// XAZA PARALLEL EQ (catalogue 007) - mastering EQ with a parallel ("passive-style") band network.
//
// The four bands are not cascaded: each one is a filter on the input, and their outputs are added
//   y = x + sum_k s_k * a_k * F_k(x),   a_k = |10^(G_k / 20) - 1|,  s_k = +1 boost, -1 cut
// F_k: Bell -> band-pass with 0 dB and 0 deg at f (so the gain at f is exactly G when the band is
// alone); Low Shelf -> 2nd-order low-pass, High Shelf -> 2nd-order high-pass (Q above 0.707 gives
// a resonant shelf). Neighbouring bands therefore interact: two boosts close together add up
// between them, a boost and a cut partly cancel. A cut path 1 - a * F keeps its zeros in the left
// half-plane (a < 1), so the network stays minimum phase.
// After the network: high-pass and low-pass filters (12 dB/oct, Butterworth, Off or 10 Hz-1 kHz /
// 2-40 kHz). Filters are bilinear with pre-warping at f (exact gain and phase at f). Linked stereo.
// Values glide over 20 ms, coefficients every 32 samples (block-size independent), latency 0.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::prl
{
using namespace xaza::dsp;

inline constexpr int numBands = 4;
inline constexpr double maxGainDb = 20.0;
enum class BandType { Bell, LowShelf, HighShelf };

struct Band
{
    bool on = true;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.7;
};

struct Params
{
    std::array<Band, numBands> bands {};
    bool hpOn = false, lpOn = false;
    double hpFreq = 20.0, lpFreq = 22000.0, outputDb = 0.0;
};

/** Path filter and its signed amount; returns false when the band does nothing. */
inline bool designPath (const Band& b, double fs, BiquadCoeffs& c, double& amount)
{
    const double g = std::clamp (b.gainDb, -maxGainDb, maxGainDb);
    if (! b.on || std::abs (g) < 1.0e-9) return false;
    const double f = std::clamp (b.freq, 10.0, 0.45 * fs), q = std::clamp (b.q, 0.2, 10.0);
    amount = dbToGain (g) - 1.0;   // > 0 boost, in (-1, 0) cut
    switch (b.type)
    {
        case BandType::Bell:      c = designBiquad (FilterType::BandPass, fs, f, q); break;   // 0 dB, 0 deg at f
        case BandType::LowShelf:  c = designBiquad (FilterType::LowPass, fs, f, q); break;
        case BandType::HighShelf: c = designBiquad (FilterType::HighPass, fs, f, q); break;
    }
    return true;
}

inline bool designHp (const Params& p, double fs, BiquadCoeffs& c) { if (! p.hpOn) return false; c = designBiquad (FilterType::HighPass, fs, std::clamp (p.hpFreq, 10.0, 1000.0), 0.7071067811865476); return true; }
inline bool designLp (const Params& p, double fs, BiquadCoeffs& c) { if (! p.lpOn || p.lpFreq >= 0.49 * fs) return false; c = designBiquad (FilterType::LowPass, fs, std::clamp (p.lpFreq, 2000.0, 40000.0), 0.7071067811865476); return true; }

/** Complex response of the whole processor (without output gain); `only` >= 0: that band alone. */
inline std::complex<double> response (const Params& p, double fs, double f, int only = -1, bool filters = true)
{
    std::complex<double> h { 1.0, 0.0 };
    for (int k = 0; k < numBands; ++k)
    {
        if (only >= 0 && k != only) continue;
        BiquadCoeffs c; double a = 0.0;
        if (designPath (p.bands[(size_t) k], fs, c, a)) h += a * c.response (f, fs);
    }
    if (filters)
    {
        BiquadCoeffs c;
        if (designHp (p, fs, c)) h *= c.response (f, fs);
        if (designLp (p, fs, c)) h *= c.response (f, fs);
    }
    return h;
}

inline double responseDb (const Params& p, double fs, double f) { return gainToDb (std::abs (response (p, fs, f))) + p.outputDb; }

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        reset();
    }

    void reset()
    {
        for (auto& b : state) for (auto& s : b) s = {};
        for (auto& f : fstate) for (auto& s : f) s = {};
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; design(); outGain = dbToGain (cur.outputDb); }
    int latency() const noexcept { return 0; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            chunkPos = (chunkPos + 1) % chunk;
            const double l = ch[0][i], r = channels > 1 ? ch[1][i] : l;
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            double o[2] = { l, r };
            if (anyActive)
                for (int k = 0; k < channels; ++k)
                {
                    const double x = k == 0 ? l : r;
                    double y = x;
                    for (int b = 0; b < numBands; ++b)
                        if (active[(size_t) b]) y += amount[(size_t) b] * run (coeffs[(size_t) b], state[(size_t) b][(size_t) k], x);
                    if (hpActive) y = run (hp, fstate[0][(size_t) k], y);
                    if (lpActive) y = run (lp, fstate[1][(size_t) k], y);
                    o[k] = y;
                }
            o[0] *= outGain; o[1] *= outGain;
            ch[0][i] = (float) o[0];
            pkOut = std::max (pkOut, (float) std::abs (o[0]));
            if (channels > 1) { ch[1][i] = (float) o[1]; pkOut = std::max (pkOut, (float) std::abs (o[1])); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    static double run (const BiquadCoeffs& c, State& z, double x)
    {
        const double y = c.b0 * x + z[0];
        z[0] = c.b1 * x - c.a1 * y + z[1];
        z[1] = c.b2 * x - c.a2 * y;
        return y;
    }

    static double approach (double c, double t, double k, bool logDomain, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        moved = true;
        const double nx = logDomain ? c * std::pow (t / c, k) : c + (t - c) * k;
        return std::abs (nx - t) <= (logDomain ? 1.0e-4 * t : 1.0e-4) ? t : nx;
    }

    void advance()
    {
        bool moved = false;
        for (int b = 0; b < numBands; ++b)
        {
            auto& c = cur.bands[(size_t) b];
            const auto& t = target.bands[(size_t) b];
            if (c.on != t.on || c.type != t.type)
            {
                if (c.type != t.type) state[(size_t) b] = {};
                c.on = t.on; c.type = t.type; moved = true;
            }
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.q = approach (c.q, t.q, smoothK, true, moved);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
        }
        if (cur.hpOn != target.hpOn) { cur.hpOn = target.hpOn; fstate[0] = {}; moved = true; }
        if (cur.lpOn != target.lpOn) { cur.lpOn = target.lpOn; fstate[1] = {}; moved = true; }
        cur.hpFreq = approach (cur.hpFreq, target.hpFreq, smoothK, true, moved);
        cur.lpFreq = approach (cur.lpFreq, target.lpFreq, smoothK, true, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        if (moved) design();
    }

    void design()
    {
        anyActive = false;
        for (int b = 0; b < numBands; ++b)
        {
            const bool was = active[(size_t) b];
            active[(size_t) b] = designPath (cur.bands[(size_t) b], fs, coeffs[(size_t) b], amount[(size_t) b]);
            if (active[(size_t) b] && ! was) state[(size_t) b] = {};
            anyActive = anyActive || active[(size_t) b];
        }
        hpActive = designHp (cur, fs, hp);
        lpActive = designLp (cur, fs, lp);
        anyActive = anyActive || hpActive || lpActive;
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false, hpActive = false, lpActive = false;
    Params target, cur;
    std::array<BiquadCoeffs, numBands> coeffs {};
    std::array<double, numBands> amount {};
    std::array<bool, numBands> active {};
    std::array<std::array<State, 2>, numBands> state {};
    BiquadCoeffs hp, lp;
    std::array<std::array<State, 2>, 2> fstate {};
};
} // namespace xaza::prl
