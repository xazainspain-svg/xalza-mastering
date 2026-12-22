// XAZA AIR EQ (catalogue 009) - broad fixed-frequency mastering EQ with an "air" shelf.
//
// Five wide bells at fixed frequencies (Sub 10 Hz, 40 Hz, 160 Hz, 650 Hz, 2.5 kHz; Q 0.6, +-10 dB)
// and an Air band: boost-only first-order high shelf (half the boost at its frequency) at
// 2.5 / 5 / 10 / 15 / 20 / 40 kHz, up to +15 dB. The shelves are magnitude-matched to the
// analog prototype up to Nyquist, so a 40 kHz Air setting shapes the top of the audio band the
// same way at 44.1, 48 or 96 kHz (no cramping). Series sections, minimum phase, latency 0.
// Linked stereo. Values glide over 20 ms (Air frequency too), coefficients every 32 samples.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>
#include <numbers>

namespace xaza::air
{
using namespace xaza::dsp;

inline constexpr int numBells = 5, numSections = numBells + 1;
inline constexpr std::array<double, numBells> bellFreqs { 10.0, 40.0, 160.0, 650.0, 2500.0 };
inline constexpr std::array<double, 6> airFreqs { 2500.0, 5000.0, 10000.0, 15000.0, 20000.0, 40000.0 };
inline constexpr double bellQ = 0.6, bellRangeDb = 10.0, airMaxDb = 15.0;

struct Params
{
    std::array<double, numBells> gainDb {};   // -10..+10
    int airFreq = 4;                          // index into airFreqs
    double airDb = 0.0;                       // 0..15
    double outputDb = 0.0;
};

struct Values
{
    std::array<double, numBells> gainDb {};
    double airF = 20000.0, airDb = 0.0, outputDb = 0.0;
};

inline Values toValues (const Params& p)
{
    Values v;
    for (int b = 0; b < numBells; ++b) v.gainDb[(size_t) b] = std::clamp (p.gainDb[(size_t) b], -bellRangeDb, bellRangeDb);
    v.airF = airFreqs[(size_t) std::clamp (p.airFreq, 0, (int) airFreqs.size() - 1)];
    v.airDb = std::clamp (p.airDb, 0.0, airMaxDb);
    v.outputDb = p.outputDb;
    return v;
}

/** Analog Air shelf H(s) = (sqrt(G) s + 1) / (s / sqrt(G) + 1), s normalised to the Air frequency. */
inline analog::Prototype airPrototype (double gainDb)
{
    const double sg = std::sqrt (dbToGain (gainDb));
    return { 0.0, sg, 1.0, 0.0, 1.0 / sg, 1.0 };
}

/** First-order digital Air shelf fitted to the analog one at three points: DC, Nyquist and the
    frequency where the analog boost reaches half its Nyquist value in dB. The fit has no bilinear
    cramping: at 40 kHz the shelf still shapes 10-20 kHz like the analog prototype. */
inline BiquadCoeffs designAir (double gainDb, double fc, double fs)
{
    const double g = dbToGain (gainDb), sg = std::sqrt (g);
    const auto proto = airPrototype (gainDb);
    const double gPi = proto.magnitude2 (0.5 * fs / fc);          // power at Nyquist
    const double t = std::sqrt (gPi);                              // half of the Nyquist boost in dB, as power
    const double W = std::sqrt (std::max (0.0, (t - 1.0) / std::max (1.0e-12, g - t / g)));
    const double wm = std::clamp (twoPi * W * fc / fs, 1.0e-4, std::numbers::pi - 1.0e-4);
    const double c = std::cos (wm), u = 0.5 * (1.0 + c), v = 0.5 * (1.0 - c), gm = proto.magnitude2 (W);
    // (1+a)^2 u + gPi (1-a)^2 v = gm (1 + a^2 + 2 a c): palindromic quadratic A a^2 + B a + A = 0
    const double A = u + gPi * v - gm, B = 2.0 * (u - gPi * v - gm * c);
    double a1 = -std::exp (-twoPi * fc * sg / fs);                 // fallback: impulse-invariant pole
    const double disc = B * B - 4.0 * A * A;
    if (std::abs (A) > 1.0e-15 && disc >= 0.0)
    {
        const double r1 = (-B + std::sqrt (disc)) / (2.0 * A), r2 = (-B - std::sqrt (disc)) / (2.0 * A);
        a1 = std::abs (r1) < 1.0 ? r1 : r2;
    }
    const double sp = std::abs (1.0 + a1), sm = std::sqrt (gPi) * std::abs (1.0 - a1);   // |b0+b1|, |b0-b1|
    return { 0.5 * (sp + sm), 0.5 * (sp - sm), 0.0, a1, 0.0 };
}

struct Sections { std::array<BiquadCoeffs, numSections> c {}; std::array<bool, numSections> on {}; };

inline void design (const Values& v, double fs, Sections& s)
{
    for (int b = 0; b < numBells; ++b)
    {
        const double g = v.gainDb[(size_t) b];
        auto& on = s.on[(size_t) b];
        on = std::abs (g) > 1.0e-9;
        if (! on) continue;
        const double f = bellFreqs[(size_t) b];
        BiquadCoeffs c;
        if (g > 0.0) { if (! designMatched (analog::bell (g, bellQ), fs, f, c)) c = designBiquad (FilterType::Bell, fs, f, bellQ, g); }
        else
        {
            BiquadCoeffs u;
            if (! designMatched (analog::bell (-g, bellQ), fs, f, u)) u = designBiquad (FilterType::Bell, fs, f, bellQ, -g);
            c = { 1.0 / u.b0, u.a1 / u.b0, u.a2 / u.b0, u.b1 / u.b0, u.b2 / u.b0 };   // exact inverse of the boost
            if (! c.isStable()) c = designBiquad (FilterType::Bell, fs, f, bellQ, g);
        }
        s.c[(size_t) b] = c;
    }
    auto& on = s.on[numBells];
    on = v.airDb > 1.0e-9;
    if (on) s.c[numBells] = designAir (v.airDb, v.airF, fs);
}

inline double responseDb (const Params& p, double fs, double f, int only = -1)
{
    Sections s; design (toValues (p), fs, s);
    std::complex<double> h { 1.0, 0.0 };
    for (int k = 0; k < numSections; ++k)
        if (s.on[(size_t) k] && (only < 0 || only == k)) h *= s.c[(size_t) k].response (f, fs);
    return gainToDb (std::abs (h)) + (only < 0 ? p.outputDb : 0.0);
}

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
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = toValues (p); }
    void snapParams (const Params& p) { target = cur = toValues (p); rebuild(); }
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
                    for (int s = 0; s < numSections; ++s)
                        if (secs.on[(size_t) s]) o[k] = run (secs.c[(size_t) s], state[(size_t) s][(size_t) k], o[k]);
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
        for (int b = 0; b < numBells; ++b) cur.gainDb[(size_t) b] = approach (cur.gainDb[(size_t) b], target.gainDb[(size_t) b], smoothK, false, moved);
        cur.airF = approach (cur.airF, target.airF, smoothK, true, moved);
        cur.airDb = approach (cur.airDb, target.airDb, smoothK, false, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        if (moved) rebuild();
    }

    void rebuild()
    {
        const auto was = secs.on;
        design (cur, fs, secs);
        anyActive = false;
        for (int s = 0; s < numSections; ++s)
        {
            if (secs.on[(size_t) s] && ! was[(size_t) s]) state[(size_t) s] = {};
            anyActive = anyActive || secs.on[(size_t) s];
        }
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false;
    Values target, cur;
    Sections secs;
    std::array<std::array<State, 2>, numSections> state {};
};
} // namespace xaza::air
