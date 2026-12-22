// XAZA STEP EQ (catalogue 003) - mastering EQ with stepped (exactly recallable) controls.
//
// Per channel set: high-pass, low shelf, three overlapping bells (Low / Mid / High), high shelf,
// low-pass. Frequencies come from the ISO 266 one-third-octave series, gains move in 0.5 dB
// steps, bandwidths and shelf shapes from fixed lists. Bells are either constant-Q or
// proportional-Q (Q_eff = Q * (1 + |g| / 12): narrower as the gain grows).
// Two sets A and B: Linked (A on both channels), Dual (A = left, B = right) or Mid/Side
// (A = mid, B = side). Minimum phase (magnitude-matched biquads, XazaDSP MatchedFilter), latency 0.
// Values are smoothed over 20 ms (frequency and Q in log scale) and redesigned every 32 samples.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::stq
{
using namespace xaza::dsp;

// ISO 266 one-third-octave preferred frequencies used by the band selectors
inline constexpr double hpfFreqs[]   = { 0, 10, 12.5, 16, 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160 };          // 0 = off
inline constexpr double lowShelfFreqs[] = { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400 };
inline constexpr double lowFreqs[]   = { 16, 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500 };
inline constexpr double midFreqs[]   = { 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000 };
inline constexpr double highFreqs[]  = { 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000, 25000 };
inline constexpr double highShelfFreqs[] = { 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000 };
inline constexpr double lpfFreqs[]   = { 0, 40000, 25000, 20000, 16000, 12500, 10000, 8000 };                      // 0 = off
inline constexpr double bellQs[]     = { 0.35, 0.5, 0.7, 1.0, 1.4, 2.0, 2.8, 4.0 };
inline constexpr double shelfQs[]    = { 0.5, 0.707, 1.0 };                                                       // soft, normal, firm
inline constexpr double gainStep = 0.5, maxGain = 16.0;

template <size_t N> constexpr int count (const double (&)[N]) { return (int) N; }
template <size_t N> double pick (const double (&list)[N], int i) { return list[(size_t) std::clamp (i, 0, (int) N - 1)]; }

enum class Channels { Linked, Dual, MidSide };
enum class QLaw { ConstantQ, ProportionalQ };
enum Section { hpf, lowShelf, lowBell, midBell, highBell, highShelf, lpf, numSections };

/** Step indices of one channel set (what the plugin stores and recalls). */
struct Set
{
    int hpf = 0, lsFreq = 6, lowFreq = 8, midFreq = 7, highFreq = 6, hsFreq = 8, lpf = 0;
    int lowQ = 3, midQ = 3, highQ = 3, lsShape = 1, hsShape = 1;
    double lsGain = 0, lowGain = 0, midGain = 0, highGain = 0, hsGain = 0;   // dB, multiples of 0.5
};

struct Params
{
    std::array<Set, 2> sets {};
    Channels channels = Channels::Linked;
    QLaw qlaw = QLaw::ConstantQ;
    double outputDb = 0.0;
};

inline double snapGain (double g) { return std::clamp (std::round (g / gainStep) * gainStep, -maxGain, maxGain); }

/** Continuous design values of one section. */
struct Value { double freq = 1000.0, gain = 0.0, q = 0.707; bool on = false; };

inline double effectiveQ (double q, double gainDb, QLaw c) { return c == QLaw::ProportionalQ ? q * (1.0 + std::abs (gainDb) / 12.0) : q; }

/** Step indices -> continuous values (frequencies exact, gains snapped to 0.5 dB). */
inline std::array<Value, numSections> values (const Set& s, QLaw c)
{
    std::array<Value, numSections> v {};
    v[hpf] = { pick (hpfFreqs, s.hpf), 0.0, 0.7071067811865476, s.hpf > 0 };
    v[lowShelf] = { pick (lowShelfFreqs, s.lsFreq), snapGain (s.lsGain), pick (shelfQs, s.lsShape), true };
    v[lowBell] = { pick (lowFreqs, s.lowFreq), snapGain (s.lowGain), effectiveQ (pick (bellQs, s.lowQ), snapGain (s.lowGain), c), true };
    v[midBell] = { pick (midFreqs, s.midFreq), snapGain (s.midGain), effectiveQ (pick (bellQs, s.midQ), snapGain (s.midGain), c), true };
    v[highBell] = { pick (highFreqs, s.highFreq), snapGain (s.highGain), effectiveQ (pick (bellQs, s.highQ), snapGain (s.highGain), c), true };
    v[highShelf] = { pick (highShelfFreqs, s.hsFreq), snapGain (s.hsGain), pick (shelfQs, s.hsShape), true };
    v[lpf] = { pick (lpfFreqs, s.lpf), 0.0, 0.7071067811865476, s.lpf > 0 };
    return v;
}

inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

/** One section; returns false when it is neutral (skipped: exact pass-through). */
inline bool designSection (int k, const Value& v, double fs, BiquadCoeffs& out)
{
    const double f = std::clamp (v.freq, 5.0, 0.49 * fs), g = v.gain, q = std::clamp (v.q, 0.1, 30.0);
    if (k == hpf || k == lpf)
    {
        if (! v.on || v.freq >= 0.49 * fs) return false;
        out = matchedOr (k == hpf ? analog::highPass2 (q) : analog::lowPass2 (q), fs, f, k == hpf ? FilterType::HighPass : FilterType::LowPass, q, 0.0);
        return true;
    }
    if (std::abs (g) < 1.0e-9) return false;
    if (k == lowShelf)  { out = matchedOr (analog::lowShelf (g, q), fs, f, FilterType::LowShelf, q, g); return true; }
    if (k == highShelf) { out = matchedOr (analog::highShelf (g, q), fs, f, FilterType::HighShelf, q, g); return true; }
    if (g > 0.0) { out = matchedOr (analog::bell (g, q), fs, f, FilterType::Bell, q, g); return true; }
    const auto c = matchedOr (analog::bell (-g, q), fs, f, FilterType::Bell, q, -g);   // cut = exact inverse of the boost
    const BiquadCoeffs inv { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 };
    out = inv.isStable() ? inv : designBiquad (FilterType::Bell, fs, f, q, g);
    return true;
}

/** Response of one set as designed at fs (without output gain). HPF/LPF are 12 dB/oct. */
inline std::complex<double> response (const Set& s, QLaw c, double fs, double f)
{
    std::complex<double> h { 1.0, 0.0 };
    const auto v = values (s, c);
    for (int k = 0; k < numSections; ++k)
    {
        BiquadCoeffs b;
        if (designSection (k, v[(size_t) k], fs, b)) h *= b.response (f, fs);
    }
    return h;
}

inline double responseDb (const Params& p, int set, double fs, double f) { return gainToDb (std::abs (response (p.sets[(size_t) set], p.qlaw, fs, f))) + p.outputDb; }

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
        for (auto& c : state) for (auto& s : c) s = {};
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p)
    {
        target = p;
        for (int s = 0; s < 2; ++s) cur[(size_t) s] = values (p.sets[(size_t) s], p.qlaw);
        outDb = p.outputDb;
        design();
    }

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
            double ol, orr;
            if (channels == 1) { ol = orr = run (0, 0, l); }
            else if (mode == Channels::MidSide && anyActive)   // flat: no M/S round trip (stays bit-exact)
            {
                const double m = run (0, 0, 0.5 * (l + r)), s = run (1, 1, 0.5 * (l - r));
                ol = m + s; orr = m - s;
            }
            else { ol = run (0, 0, l); orr = run (1, mode == Channels::Dual ? 1 : 0, r); }
            ol *= outGain; orr *= outGain;
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            ch[0][i] = (float) ol;
            pkOut = std::max (pkOut, (float) std::abs (ol));
            if (channels > 1) { ch[1][i] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    /** Channel c through the sections of set s. */
    double run (int c, int s, double x)
    {
        for (int k = 0; k < numSections; ++k)
        {
            if (! active[(size_t) s][(size_t) k]) continue;
            const auto& b = coeffs[(size_t) s][(size_t) k];
            auto& z = state[(size_t) c][(size_t) k];
            const double y = b.b0 * x + z[0];
            z[0] = b.b1 * x - b.a1 * y + z[1];
            z[1] = b.b2 * x - b.a2 * y;
            x = y;
        }
        return x;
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
        if (target.channels != mode) { mode = target.channels; reset(); }
        for (int s = 0; s < 2; ++s)
        {
            const auto t = values (target.sets[(size_t) s], target.qlaw);
            for (int k = 0; k < numSections; ++k)
            {
                auto& c = cur[(size_t) s][(size_t) k];
                const auto& tv = t[(size_t) k];
                if (c.on != tv.on)
                {
                    c = tv; moved = true;                          // filter in / out: immediate
                    for (auto& st : state) st[(size_t) k] = {};
                    continue;
                }
                c.freq = approach (c.freq, tv.freq, smoothK, true, moved);
                c.q = approach (c.q, tv.q, smoothK, true, moved);
                c.gain = approach (c.gain, tv.gain, smoothK, false, moved);
            }
        }
        outDb = approach (outDb, target.outputDb, smoothK, false, moved);
        if (moved) design();
    }

    void design()
    {
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < numSections; ++k)
                active[(size_t) s][(size_t) k] = designSection (k, cur[(size_t) s][(size_t) k], fs, coeffs[(size_t) s][(size_t) k]);
        anyActive = false;
        for (const auto& a : active) for (bool b : a) anyActive = anyActive || b;
        outGain = dbToGain (outDb);
        mode = target.channels;
    }

    double fs = 48000.0, smoothK = 0.1, outDb = 0.0, outGain = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false;
    Channels mode = Channels::Linked;
    Params target;
    std::array<std::array<Value, numSections>, 2> cur {};
    std::array<std::array<BiquadCoeffs, numSections>, 2> coeffs {};
    std::array<std::array<bool, numSections>, 2> active {};
    std::array<std::array<State, numSections>, 2> state {};
};
} // namespace xaza::stq
