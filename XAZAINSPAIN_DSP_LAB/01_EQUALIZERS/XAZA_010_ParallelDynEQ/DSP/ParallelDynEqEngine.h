// XAZA PARALLEL DYN EQ (catalogue 010) - dynamic EQ built as a parallel network, with per-band
// external sidechain, band solo and a wideband compressor.
//
// Signal: x -> optional Low Cut / High Cut (series, static) -> parallel network -> compressor -> output
//   parallel network:  y = x + sum_k (G_k - 1) * F_k(x)
//   F_k: Bell = band-pass at f, Q (0 dB, zero phase at f -> exact gain at f);
//        Low Shelf = 2nd-order low-pass (Q); High Shelf = 2nd-order high-pass (Q) (exact gain at DC / Nyquist)
//   G_k = 10^((static + dynamic) / 20). Each branch is a fixed filter times a gain, so the dynamic gain
//   changes without redesigning a filter and is interpolated per sample (no zipper, no filter state jumps).
//   The branches do not feed each other: a dynamic band moves only its own region.
// Dynamics per band: detector = the band's own filter F_k on the input or on the external sidechain,
//   mean square over 5 ms; offset = sign(range) * min(|range|, -compressorGainDb(level, thr, ratio, 6 dB)),
//   attack / release on the offset (one pole, dB).
// Solo: output = sum of the soloed branches F_k(x) (listen to a band's region; dynamics still run).
// Compressor: feed-forward, RMS 5 ms on max(L, R) after the EQ, knee 6 dB, attack / release in dB, makeup.
// Routing per band: Stereo (linked), Mid or Side. Minimum phase, latency 0, block-size independent.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::pde
{
using namespace xaza::dsp;

inline constexpr int numBands = 6, maxCutSections = 4;
inline constexpr double minFreq = 10.0, maxFreq = 30000.0, detectorMs = 5.0, kneeDb = 6.0;
inline constexpr int slopesDbPerOct[] = { 12, 24, 36, 48 };

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut };
enum class Route { Stereo, Mid, Side };

struct Band
{
    bool on = false;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.707;
    int slope = 1;
    Route route = Route::Stereo;
    bool dynamic = false, sidechain = false, solo = false;
    double thresholdDb = -30.0, ratio = 3.0, rangeDb = -6.0, attackMs = 10.0, releaseMs = 150.0;
};

struct Compressor
{
    bool on = false;
    double thresholdDb = -12.0, ratio = 2.0, attackMs = 10.0, releaseMs = 150.0, makeupDb = 0.0;
};

struct Params
{
    std::array<Band, numBands> bands {};
    Compressor comp {};
    double outputDb = 0.0;
};

inline bool isParallel (BandType t) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf; }
inline bool canBeDynamic (BandType t) { return isParallel (t); }
inline bool usesGain (BandType t) { return isParallel (t); }

inline double dynamicOffsetDb (const Band& b, double levelDb)
{
    if (! b.dynamic || ! canBeDynamic (b.type) || exactlyEqual (b.rangeDb, 0.0)) return 0.0;
    const double amount = -compressorGainDb (levelDb, b.thresholdDb, std::max (1.0, b.ratio), kneeDb);
    return b.rangeDb < 0.0 ? -std::min (-b.rangeDb, amount) : std::min (b.rangeDb, amount);
}

inline double clampFreq (double f, double fs) { return std::clamp (f, minFreq, std::min (maxFreq, 0.49 * fs)); }

/** Branch filter F_k of a parallel band. */
inline BiquadCoeffs branchFilter (const Band& b, double fs)
{
    const double f = clampFreq (b.freq, fs), q = std::clamp (b.q, 0.1, 30.0);
    switch (b.type)
    {
        case BandType::LowShelf:  return designBiquad (FilterType::LowPass, fs, f, q);
        case BandType::HighShelf: return designBiquad (FilterType::HighPass, fs, f, q);
        case BandType::Bell:
        case BandType::LowCut:
        case BandType::HighCut:   break;
    }
    return designBiquad (FilterType::BandPass, fs, f, q);
}

struct CutSections { std::array<BiquadCoeffs, maxCutSections> c {}; int count = 0; };

inline void designCut (const Band& b, double fs, CutSections& out)
{
    out.count = 0;
    if (! b.on || isParallel (b.type)) return;
    const double f = clampFreq (b.freq, fs), q = std::clamp (b.q, 0.1, 30.0);
    const bool hp = b.type == BandType::LowCut;
    const int order = slopesDbPerOct[std::clamp (b.slope, 0, 3)] / 6;
    for (int k = 1; k <= order / 2 && out.count < maxCutSections; ++k)
    {
        const double qk = order == 2 ? q : 1.0 / (2.0 * std::cos ((2.0 * k - 1.0) * pi / (2.0 * order)));
        BiquadCoeffs c;
        if (! designMatched (hp ? analog::highPass2 (qk) : analog::lowPass2 (qk), fs, f, c))
            c = designBiquad (hp ? FilterType::HighPass : FilterType::LowPass, fs, f, qk, 0.0);
        out.c[(size_t) out.count++] = c;
    }
}

inline bool bandOnPath (const Band& b, int path) { return b.route == Route::Stereo || (path == 0 ? b.route == Route::Mid : b.route == Route::Side); }

/** Response of the EQ (no compressor) on path 0 = Mid / L+R, 1 = Side; offsets = dynamic dB per band. */
inline double responseDb (const Params& p, double fs, double f, int path = 0, const double* offsets = nullptr, int onlyBand = -1)
{
    std::complex<double> cut { 1.0, 0.0 }, par { 1.0, 0.0 };
    for (int i = 0; i < numBands; ++i)
    {
        const auto& b = p.bands[(size_t) i];
        if (! b.on || ! bandOnPath (b, path) || (onlyBand >= 0 && onlyBand != i)) continue;
        if (isParallel (b.type))
            par += (dbToGain (b.gainDb + (offsets != nullptr ? offsets[i] : 0.0)) - 1.0) * branchFilter (b, fs).response (f, fs);
        else
        {
            CutSections s; designCut (b, fs, s);
            for (int k = 0; k < s.count; ++k) cut *= s.c[(size_t) k].response (f, fs);
        }
    }
    return gainToDb (std::abs (cut * par)) + (onlyBand >= 0 ? 0.0 : p.outputDb);
}

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, compGrDb { 0.0f };
    std::array<std::atomic<float>, numBands> offsetDb {}, levelDb {};
};

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        detK = 1.0 - std::exp (-1.0 / (detectorMs * 0.001 * fs));
        reset();
    }

    void reset()
    {
        for (auto& p : cutState) for (auto& b : p) for (auto& s : b) s = {};
        for (auto& p : brState) for (auto& s : p) s = {};
        for (auto& b : detState) for (auto& s : b) s = {};
        for (auto& b : ms) b = {};
        offset.fill (0.0);
        for (auto& p : mulNow) p.fill (0.0);
        compMs = 0.0; compGr = 0.0; compGain = compGainNow = dbToGain (cur.comp.makeupDb);
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p)
    {
        target = cur = p; outGain = dbToGain (p.outputDb); offset.fill (0.0);
        compMs = 0.0; compGr = 0.0; compGain = compGainNow = dbToGain (p.comp.makeupDb);
        design();
        for (int k = 0; k < 2; ++k) mulNow[(size_t) k] = mulTarget[(size_t) k];
    }
    int latency() const noexcept { return 0; }
    double currentOffsetDb (int band) const noexcept { return offset[(size_t) band]; }
    double compressorGrDb() const noexcept { return compGr; }
    Meters meters;

    /** sc: external sidechain (nullptr = none); scChannels 1 or 2. */
    void process (float* const* ch, const float* const* sc, int scChannels, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            const double frac = (double) (chunkPos + 1) / chunk;
            chunkPos = (chunkPos + 1) % chunk;
            const double l = ch[0][i], r = channels > 1 ? ch[1][i] : l;
            double sl = 0.0, sr = 0.0;
            if (sc != nullptr && scChannels > 0) { sl = sc[0][i]; sr = scChannels > 1 ? sc[1][i] : sl; }
            const bool ms_ = anyMs && channels > 1;
            double a = ms_ ? 0.5 * (l + r) : l, b = ms_ ? 0.5 * (l - r) : r;
            if (anyCut) { a = runCut (0, a); if (channels > 1) b = runCut (1, b); }
            double o[2] = { a, b };
            if (anyParallel || anyDet)
            {
                const double sa = ms_ ? 0.5 * (sl + sr) : sl, sb = ms_ ? 0.5 * (sl - sr) : sr;
                for (int k = 0; k < (channels > 1 ? 2 : 1); ++k)
                {
                    const double x = k == 0 ? a : b, sx = k == 0 ? sa : sb;
                    double sum = 0.0, solo = 0.0;
                    for (int band = 0; band < numBands; ++band)
                    {
                        if (! brActive[(size_t) k][(size_t) band]) continue;
                        const double y = biquad (brCoeffs[(size_t) band], brState[(size_t) k][(size_t) band], x);
                        const double m = mulNow[(size_t) k][(size_t) band] + frac * (mulTarget[(size_t) k][(size_t) band] - mulNow[(size_t) k][(size_t) band]);
                        sum += m * y;
                        if (cur.bands[(size_t) band].solo) solo += y;
                        if (detActive[(size_t) band])
                        {
                            const double d = cur.bands[(size_t) band].sidechain ? biquad (brCoeffs[(size_t) band], detState[(size_t) band][(size_t) k], sx) : y;
                            ms[(size_t) band][(size_t) k] += detK * (d * d - ms[(size_t) band][(size_t) k]);
                        }
                    }
                    o[k] = anySolo ? solo : x + sum;
                }
                if (channels == 1) o[1] = o[0];
            }
            double ol = ms_ ? o[0] + o[1] : o[0], orr = ms_ ? o[0] - o[1] : o[1];
            if (cur.comp.on && ! anySolo)
            {
                const double pk = channels > 1 ? std::max (ol * ol, orr * orr) : ol * ol;
                compMs += detK * (pk - compMs);
                const double g = compGainNow + frac * (compGain - compGainNow);
                ol *= g; orr *= g;
            }
            ol *= outGain; orr *= outGain;
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            ch[0][i] = (float) ol;
            pkOut = std::max (pkOut, (float) std::abs (ol));
            if (channels > 1) { ch[1][i] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
            if (chunkPos == 0) { for (int k = 0; k < 2; ++k) mulNow[(size_t) k] = mulTarget[(size_t) k]; compGainNow = compGain; }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.compGrDb.store ((float) compGr, std::memory_order_relaxed);
        for (int b = 0; b < numBands; ++b)
        {
            meters.offsetDb[(size_t) b].store ((float) offset[(size_t) b], std::memory_order_relaxed);
            meters.levelDb[(size_t) b].store ((float) levelDb (b), std::memory_order_relaxed);
        }
    }

private:
    using State = std::array<double, 2>;

    static double biquad (const BiquadCoeffs& c, State& z, double x)
    {
        const double y = c.b0 * x + z[0];
        z[0] = c.b1 * x - c.a1 * y + z[1];
        z[1] = c.b2 * x - c.a2 * y;
        return y;
    }

    double runCut (int p, double x)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto& s = cuts[(size_t) p][(size_t) b];
            for (int k = 0; k < s.count; ++k) x = biquad (s.c[(size_t) k], cutState[(size_t) p][(size_t) b][(size_t) k], x);
        }
        return x;
    }

    double levelDb (int b) const
    {
        const auto& v = ms[(size_t) b];
        return powerToDb (std::max ({ v[0], v[1], 1.0e-12 }));
    }

    static double approach (double c, double t, double k, bool logDomain, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        moved = true;
        const double nx = logDomain ? c * std::pow (t / c, k) : c + (t - c) * k;
        return std::abs (nx - t) <= (logDomain ? 1.0e-4 * t : 1.0e-4) ? t : nx;
    }

    static double ballistics (double cur, double want, double attackMs, double releaseMs, bool grows, double fs)
    {
        const double tau = grows ? attackMs : releaseMs;
        const double k = 1.0 - std::exp (-chunk / (std::max (0.1, tau) * 0.001 * fs));
        const double nx = cur + (want - cur) * k;
        return std::abs (nx - want) < 1.0e-5 ? want : nx;
    }

    void advance()
    {
        bool redesign = false;
        for (int b = 0; b < numBands; ++b)
        {
            auto& c = cur.bands[(size_t) b];
            const auto& t = target.bands[(size_t) b];
            if (c.on != t.on || c.type != t.type || c.slope != t.slope || c.route != t.route || c.dynamic != t.dynamic || c.sidechain != t.sidechain || c.solo != t.solo)
            {
                if (c.type != t.type || c.slope != t.slope || c.route != t.route)
                {
                    for (auto& p : cutState) for (auto& s : p[(size_t) b]) s = {};
                    for (auto& p : brState) p[(size_t) b] = {};
                    detState[(size_t) b] = {}; ms[(size_t) b] = {};
                }
                if (c.sidechain != t.sidechain) { detState[(size_t) b] = {}; ms[(size_t) b] = {}; }
                c.on = t.on; c.type = t.type; c.slope = t.slope; c.route = t.route; c.dynamic = t.dynamic; c.sidechain = t.sidechain; c.solo = t.solo;
                redesign = true;
            }
            const double f0 = c.freq, q0 = c.q;
            bool moved = false;
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.q = approach (c.q, t.q, smoothK, true, moved);
            redesign = redesign || ! exactlyEqual (f0, c.freq) || ! exactlyEqual (q0, c.q);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
            c.thresholdDb = t.thresholdDb; c.ratio = t.ratio; c.rangeDb = t.rangeDb; c.attackMs = t.attackMs; c.releaseMs = t.releaseMs;
            const double want = c.on ? dynamicOffsetDb (c, levelDb (b)) : 0.0;
            double& o = offset[(size_t) b];
            if (! exactlyEqual (o, want)) o = ballistics (o, want, c.attackMs, c.releaseMs, std::abs (want) > std::abs (o), fs);
        }
        bool movedOut = false;
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, movedOut);
        outGain = dbToGain (cur.outputDb);
        if (cur.comp.on != target.comp.on) { compMs = 0.0; compGr = 0.0; compGain = compGainNow = dbToGain (target.comp.makeupDb); }
        cur.comp = target.comp;
        if (cur.comp.on)
        {
            const double want = compressorGainDb (powerToDb (std::max (compMs, 1.0e-12)), cur.comp.thresholdDb, std::max (1.0, cur.comp.ratio), kneeDb);
            if (! exactlyEqual (compGr, want)) compGr = ballistics (compGr, want, cur.comp.attackMs, cur.comp.releaseMs, want < compGr, fs);
            compGain = dbToGain (compGr + cur.comp.makeupDb);
        }
        if (redesign) design();
        else updateMultipliers();
    }

    void updateMultipliers()
    {
        for (int p = 0; p < 2; ++p)
            for (int b = 0; b < numBands; ++b)
                mulTarget[(size_t) p][(size_t) b] = brActive[(size_t) p][(size_t) b] ? dbToGain (cur.bands[(size_t) b].gainDb + offset[(size_t) b]) - 1.0 : 0.0;
    }

    void design()
    {
        anyMs = anyCut = anyParallel = anyDet = anySolo = false;
        for (const auto& b : cur.bands) anyMs = anyMs || (b.on && b.route != Route::Stereo);
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = cur.bands[(size_t) b];
            const bool par = d.on && isParallel (d.type);
            if (par) brCoeffs[(size_t) b] = branchFilter (d, fs);
            for (int p = 0; p < 2; ++p)
            {
                const bool here = ! anyMs || bandOnPath (d, p);
                auto& s = cuts[(size_t) p][(size_t) b];
                if (d.on && here) designCut (d, fs, s); else s.count = 0;
                anyCut = anyCut || s.count > 0;
                const bool was = brActive[(size_t) p][(size_t) b];
                brActive[(size_t) p][(size_t) b] = par && here;
                if (brActive[(size_t) p][(size_t) b] && ! was) { brState[(size_t) p][(size_t) b] = {}; mulNow[(size_t) p][(size_t) b] = 0.0; }
                anyParallel = anyParallel || brActive[(size_t) p][(size_t) b];
            }
            detActive[(size_t) b] = par && d.dynamic;
            anyDet = anyDet || detActive[(size_t) b];
            anySolo = anySolo || (par && d.solo);
        }
        if (anyMs != wasMs)
        {
            for (auto& p : cutState) for (auto& b : p) for (auto& s : b) s = {};
            for (auto& p : brState) for (auto& s : p) s = {};
            wasMs = anyMs;
        }
        updateMultipliers();
    }

    double fs = 48000.0, smoothK = 0.1, detK = 0.01, outGain = 1.0, compMs = 0.0, compGr = 0.0, compGain = 1.0, compGainNow = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyMs = false, wasMs = false, anyCut = false, anyParallel = false, anyDet = false, anySolo = false;
    Params target, cur;
    std::array<double, numBands> offset {};
    std::array<std::array<CutSections, numBands>, 2> cuts {};
    std::array<std::array<std::array<State, maxCutSections>, numBands>, 2> cutState {};
    std::array<BiquadCoeffs, numBands> brCoeffs {};
    std::array<std::array<bool, numBands>, 2> brActive {};
    std::array<std::array<State, numBands>, 2> brState {};
    std::array<std::array<double, numBands>, 2> mulNow {}, mulTarget {};
    std::array<bool, numBands> detActive {};
    std::array<std::array<State, 2>, numBands> detState {};
    std::array<std::array<double, 2>, numBands> ms {};
};
} // namespace xaza::pde
