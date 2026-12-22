// XAZA PROGRAM EQ (catalogue 008) - program EQ with stepped frequencies and separate boost and
// attenuation controls that can be used together.
//
// Low section  (20 / 30 / 60 / 100 Hz): Boost = 2nd-order low shelf at f (Q 1.0), up to +13.5 dB;
//              Atten = 1st-order low shelf at f, down to -17.5 dB. Used together they make a
//              bump below f and a dip above it (same corner, different slopes).
// High boost   (3 / 4 / 5 / 8 / 10 / 12 / 16 kHz): bell, Bandwidth from sharp (Q 2.5) to broad
//              (Q 0.4), up to +16 dB.
// High atten   (5 / 10 / 20 kHz): 1st-order high shelf at f, down to -16 dB.
// Knobs 0-10: boost dB = 1.35 x knob (low) / 1.6 x knob (high); atten dB = -1.75 x (low) / -1.6 x (high).
// Series sections, magnitude-matched biquads (XazaDSP MatchedFilter), minimum phase, latency 0.
// Linked stereo. Values glide over 20 ms (stepped frequencies too), coefficients every 32 samples.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::pgm
{
using namespace xaza::dsp;

inline constexpr std::array<double, 4> lowFreqs { 20.0, 30.0, 60.0, 100.0 };
inline constexpr std::array<double, 7> highFreqs { 3000.0, 4000.0, 5000.0, 8000.0, 10000.0, 12000.0, 16000.0 };
inline constexpr std::array<double, 3> attenFreqs { 5000.0, 10000.0, 20000.0 };
inline constexpr double lowBoostPerStep = 1.35, lowAttenPerStep = 1.75, highBoostPerStep = 1.6, highAttenPerStep = 1.6;
inline constexpr int numSections = 4;

struct Params
{
    int lowFreq = 2, highFreq = 4, attenFreq = 1;   // indices into the lists above
    double lowBoost = 0.0, lowAtten = 0.0;          // knob 0..10
    double highBoost = 0.0, bandwidth = 5.0;        // bandwidth 0 (sharp) .. 10 (broad)
    double highAtten = 0.0;
    double outputDb = 0.0;
};

/** Continuous internal state (frequencies in Hz) so that stepped changes can glide. */
struct Values
{
    double lowF = 60.0, highF = 10000.0, attenF = 10000.0;
    double lowBoostDb = 0.0, lowAttenDb = 0.0, highBoostDb = 0.0, highQ = 1.0, highAttenDb = 0.0, outputDb = 0.0;
};

inline double bandwidthToQ (double bw) { return 2.5 * std::pow (0.4 / 2.5, std::clamp (bw, 0.0, 10.0) / 10.0); }

inline Values toValues (const Params& p)
{
    Values v;
    v.lowF = lowFreqs[(size_t) std::clamp (p.lowFreq, 0, (int) lowFreqs.size() - 1)];
    v.highF = highFreqs[(size_t) std::clamp (p.highFreq, 0, (int) highFreqs.size() - 1)];
    v.attenF = attenFreqs[(size_t) std::clamp (p.attenFreq, 0, (int) attenFreqs.size() - 1)];
    v.lowBoostDb = lowBoostPerStep * std::clamp (p.lowBoost, 0.0, 10.0);
    v.lowAttenDb = -lowAttenPerStep * std::clamp (p.lowAtten, 0.0, 10.0);
    v.highBoostDb = highBoostPerStep * std::clamp (p.highBoost, 0.0, 10.0);
    v.highQ = bandwidthToQ (p.bandwidth);
    v.highAttenDb = -highAttenPerStep * std::clamp (p.highAtten, 0.0, 10.0);
    v.outputDb = p.outputDb;
    return v;
}

struct Sections { std::array<BiquadCoeffs, numSections> c {}; std::array<bool, numSections> on {}; };

inline BiquadCoeffs firstOrderShelf (bool low, double gainDb, double fs, double f)
{
    const double sg = std::sqrt (dbToGain (gainDb));   // half the gain (dB) at f
    const analog::Prototype p = low ? analog::Prototype { 0.0, 1.0, sg, 0.0, 1.0, 1.0 / sg } : analog::Prototype { 0.0, sg, 1.0, 0.0, 1.0 / sg, 1.0 };
    BiquadCoeffs c;
    if (designMatched (p, fs, f, c)) return c;
    return designBiquad (low ? FilterType::LowShelf : FilterType::HighShelf, fs, f, 0.5, gainDb);
}

inline void design (const Values& v, double fs, Sections& s)
{
    auto nz = [] (double db) { return std::abs (db) > 1.0e-9; };
    const double ny = 0.49 * fs;
    s.on[0] = nz (v.lowBoostDb);
    if (s.on[0]) { if (! designMatched (analog::lowShelf (v.lowBoostDb, 1.0), fs, v.lowF, s.c[0])) s.c[0] = designBiquad (FilterType::LowShelf, fs, v.lowF, 1.0, v.lowBoostDb); }
    s.on[1] = nz (v.lowAttenDb);
    if (s.on[1]) s.c[1] = firstOrderShelf (true, v.lowAttenDb, fs, v.lowF);
    s.on[2] = nz (v.highBoostDb);
    if (s.on[2])
    {
        const double f = std::min (v.highF, ny);
        if (! designMatched (analog::bell (v.highBoostDb, v.highQ), fs, f, s.c[2])) s.c[2] = designBiquad (FilterType::Bell, fs, f, v.highQ, v.highBoostDb);
    }
    s.on[3] = nz (v.highAttenDb);
    if (s.on[3]) s.c[3] = firstOrderShelf (false, v.highAttenDb, fs, std::min (v.attenF, ny));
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
        cur.lowF = approach (cur.lowF, target.lowF, smoothK, true, moved);
        cur.highF = approach (cur.highF, target.highF, smoothK, true, moved);
        cur.attenF = approach (cur.attenF, target.attenF, smoothK, true, moved);
        cur.highQ = approach (cur.highQ, target.highQ, smoothK, true, moved);
        cur.lowBoostDb = approach (cur.lowBoostDb, target.lowBoostDb, smoothK, false, moved);
        cur.lowAttenDb = approach (cur.lowAttenDb, target.lowAttenDb, smoothK, false, moved);
        cur.highBoostDb = approach (cur.highBoostDb, target.highBoostDb, smoothK, false, moved);
        cur.highAttenDb = approach (cur.highAttenDb, target.highAttenDb, smoothK, false, moved);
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
} // namespace xaza::pgm
