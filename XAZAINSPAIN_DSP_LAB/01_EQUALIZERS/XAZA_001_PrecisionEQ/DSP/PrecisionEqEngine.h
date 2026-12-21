// XAZA PRECISION EQ (catalogue 001) - engine. JUCE-free, depends only on XazaDSP Core.
//
// 8 bands: bell, low/high shelf, low/high cut (6..96 dB/oct), notch, tilt.
// Per-band routing: stereo, mid, side, left, right.
// Minimum phase, zero latency. Bells, shelves and cuts use magnitude-matched designs
// (xazadsp/MatchedFilter.h), so the response follows the analog prototype up to Nyquist
// instead of cramping. The curve the editor draws is the response of the exact digital
// coefficients the audio path runs (responseDb), so display = processing.
//
// Automation: frequency (log), gain (dB) and Q (log) are smoothed over 20 ms and the
// coefficients are redesigned every 16 samples on a fixed grid (output does not depend on
// the host block size). Discrete changes (on/off, type, slope, route) fade the band out,
// switch, and fade it back in (2 x 15 ms), so there is no click.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <xazadsp/MatchedFilter.h>
#include <array>
#include <atomic>

namespace xaza::eq
{
using namespace xaza::dsp;

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut, Notch, Tilt };
enum class Route { Stereo, Mid, Side, Left, Right };

inline constexpr int numBands = 8, maxSections = 8, gridSize = 16;
inline constexpr int slopesDbPerOct[] = { 6, 12, 18, 24, 36, 48, 72, 96 };
inline constexpr int numSlopes = 8;
inline constexpr double minFreq = 10.0, maxFreq = 30000.0;

inline const char* typeName (BandType t)
{
    static const char* n[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Tilt" };
    return n[(int) t];
}
inline const char* routeName (Route r)
{
    static const char* n[] = { "Stereo", "Mid", "Side", "Left", "Right" };
    return n[(int) r];
}

struct Band
{
    bool on = false;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.7071067811865476;
    int slope = 1;                    // index into slopesDbPerOct (cuts only)
    Route route = Route::Stereo;

    bool sameDiscrete (const Band& o) const noexcept { return on == o.on && type == o.type && slope == o.slope && route == o.route; }
};

struct Params
{
    std::array<Band, numBands> bands {};
    double outputDb = 0.0;
    bool autoGain = false;
};

struct Sections
{
    std::array<BiquadCoeffs, maxSections> c {};
    int count = 0;
};

/** True when the band type uses the gain parameter. */
inline bool usesGain (BandType t) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf || t == BandType::Tilt; }
/** True when the band type uses Q (cuts: only the 12 dB/oct slope, which is a single resonant section). */
inline bool usesQ (BandType t, int slope) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf || t == BandType::Notch || ((t == BandType::LowCut || t == BandType::HighCut) && slope == 1); }

/** Matched design with bilinear fallback. */
inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

/** Digital sections of one band with continuous values (freq, gain, q) at rate fs. */
inline void designBand (BandType type, int slope, double freq, double gainDb, double q, double fs, Sections& out)
{
    out.count = 0;
    freq = std::clamp (freq, minFreq, std::min (maxFreq, 0.49 * fs));
    q = std::clamp (q, 0.1, 40.0);
    auto add = [&] (const BiquadCoeffs& c) { if (out.count < maxSections) out.c[(size_t) out.count++] = c; };
    const bool neutralGain = std::abs (gainDb) < 1.0e-9;

    switch (type)
    {
        case BandType::Bell:
            if (neutralGain) { add ({}); return; }   // identity section (keeps the section count fixed while gain moves)
            if (gainDb > 0.0) add (matchedOr (analog::bell (gainDb, q), fs, freq, FilterType::Bell, q, gainDb));
            else
            {
                // cut = exact inverse of the matched boost: boost and cut of the same band cancel to 0 dB
                const auto b = matchedOr (analog::bell (-gainDb, q), fs, freq, FilterType::Bell, q, -gainDb);
                const BiquadCoeffs inv { 1.0 / b.b0, b.a1 / b.b0, b.a2 / b.b0, b.b1 / b.b0, b.b2 / b.b0 };
                add (inv.isStable() ? inv : designBiquad (FilterType::Bell, fs, freq, q, gainDb));
            }
            return;
        case BandType::LowShelf:
            add (neutralGain ? BiquadCoeffs {} : matchedOr (analog::lowShelf (gainDb, q), fs, freq, FilterType::LowShelf, q, gainDb));
            return;
        case BandType::HighShelf:
            add (neutralGain ? BiquadCoeffs {} : matchedOr (analog::highShelf (gainDb, q), fs, freq, FilterType::HighShelf, q, gainDb));
            return;
        case BandType::Tilt:
            add (neutralGain ? BiquadCoeffs {} : matchedOr (analog::tilt1 (gainDb), fs, freq, FilterType::Tilt1, q, gainDb));
            return;
        case BandType::Notch:
            add (designBiquad (FilterType::Notch, fs, freq, q));   // bilinear: exact null at freq
            return;
        case BandType::LowCut:
        case BandType::HighCut:
        {
            const bool hp = type == BandType::LowCut;
            const int order = slopesDbPerOct[std::clamp (slope, 0, numSlopes - 1)] / 6;
            if (order % 2 == 1)
                add (matchedOr (hp ? analog::highPass1() : analog::lowPass1(), fs, freq, hp ? FilterType::HighPass1 : FilterType::LowPass1, q, 0.0));
            for (int k = 1; k <= order / 2; ++k)
            {
                // Butterworth pole pairs; a single 2nd-order section (12 dB/oct) takes the user Q
                const double qk = order == 2 ? q : 1.0 / (2.0 * std::cos ((2.0 * k - 1.0) * pi / (2.0 * order)));
                add (matchedOr (hp ? analog::highPass2 (qk) : analog::lowPass2 (qk), fs, freq, hp ? FilterType::HighPass : FilterType::LowPass, qk, 0.0));
            }
            return;
        }
    }
}

inline std::complex<double> sectionsResponse (const Sections& s, double f, double fs)
{
    std::complex<double> h { 1.0, 0.0 };
    for (int i = 0; i < s.count; ++i) h *= s.c[(size_t) i].response (f, fs);
    return h;
}

/** Response in dB of a whole parameter set as designed at fs. which: 0 = all bands except Side
    (what a centred / mono signal hears through the left channel), 1 = left path, 2 = right path,
    3 = mid path, 4 = side path. */
inline double responseDb (const Params& p, double fs, double f, int which = 0)
{
    std::complex<double> h { 1.0, 0.0 };
    for (const auto& b : p.bands)
    {
        if (! b.on) continue;
        bool applies = false;
        switch (b.route)
        {
            case Route::Stereo: applies = true; break;
            case Route::Mid:    applies = which != 4; break;
            case Route::Side:   applies = which == 4; break;
            case Route::Left:   applies = which == 0 || which == 1; break;
            case Route::Right:  applies = which == 2; break;
        }
        if (! applies) continue;
        Sections s;
        designBand (b.type, b.slope, b.freq, b.gainDb, b.q, fs, s);
        h *= sectionsResponse (s, f, fs);
    }
    return gainToDb (std::abs (h));
}

/** Static loudness compensation (dB) for "auto gain": the inverse of the K-weighted power gain of
    the curve for a pink-noise-like spectrum (equal weight per log-frequency point, 20 Hz-20 kHz),
    averaged over the left and right paths. Side bands are left out (an estimate for typical,
    mostly-centred programme; see ALGORITHM.md). */
inline double autoGainDb (const Params& p, double fs, int channels)
{
    BiquadCoeffs ks, kh;
    kWeightingCoeffs (fs, ks, kh);
    double num = 0.0, den = 0.0;
    const double top = std::min (20000.0, 0.49 * fs);
    constexpr int points = 120;
    for (int i = 0; i < points; ++i)
    {
        const double f = 20.0 * std::pow (top / 20.0, (i + 0.5) / points);
        const double w = std::norm (ks.response (f, fs) * kh.response (f, fs));
        const double l = dbToGain (responseDb (p, fs, f, 1)), r = dbToGain (responseDb (p, fs, f, 2));
        num += w * (channels > 1 ? 0.5 * (l * l + r * r) : l * l);
        den += w;
    }
    return num > 0.0 ? -powerToDb (num / den) : 0.0;
}

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, autoGainDb { 0.0f };
};

class Engine
{
public:
    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        const double gridRate = fs / gridSize;
        for (auto& b : bands)
        {
            b.logF.prepare (gridRate, 0.02, std::log (b.target.freq));
            b.gain.prepare (gridRate, 0.02, b.target.gainDb);
            b.logQ.prepare (gridRate, 0.02, std::log (b.target.q));
            b.mix.prepare (fs, 0.015, b.active.on ? 1.0 : 0.0);
            b.resetState();
            b.dirty = true;
        }
        out.prepare (fs, 0.05, params.outputDb);
        gridPos = 0;
        snapParams (params);
    }

    /** Sets the targets (smoothed). Call once per host block. */
    void setParams (const Params& p)
    {
        const bool changed = ! sameParams (p, params);
        params = p;
        for (int i = 0; i < numBands; ++i)
        {
            auto& b = bands[(size_t) i];
            b.target = p.bands[(size_t) i];
            b.target.freq = std::clamp (b.target.freq, minFreq, maxFreq);
            b.target.q = std::clamp (b.target.q, 0.1, 40.0);
            b.logF.setTarget (std::log (b.target.freq));
            b.gain.setTarget (b.target.gainDb);
            b.logQ.setTarget (std::log (b.target.q));
            if (! b.target.sameDiscrete (b.active)) b.mix.setTarget (0.0);   // fade out, switch, fade in
        }
        if (changed) updateOutputTarget();
    }

    /** Jumps to the parameters with no smoothing (prepare, preset load, offline tests). */
    void snapParams (const Params& p)
    {
        params = p;
        for (int i = 0; i < numBands; ++i)
        {
            auto& b = bands[(size_t) i];
            b.target = b.active = p.bands[(size_t) i];
            b.target.freq = b.active.freq = std::clamp (b.target.freq, minFreq, maxFreq);
            b.target.q = b.active.q = std::clamp (b.target.q, 0.1, 40.0);
            b.logF.snap (std::log (b.target.freq));
            b.gain.snap (b.target.gainDb);
            b.logQ.snap (std::log (b.target.q));
            b.mix.snap (b.active.on ? 1.0 : 0.0);
            b.resetState();
            b.dirty = true;
            b.redesign (fs, true);
        }
        updateOutputTarget();
        out.snapDb (outTargetDb);
    }

    void process (float* const* ch, int n) noexcept
    {
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i]));

        int done = 0;
        while (done < n)
        {
            if (gridPos == 0) tick();
            const int len = std::min (n - done, gridSize - gridPos);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < len; ++i) work[(size_t) c][(size_t) i] = (double) ch[c][done + i];

            for (auto& b : bands) runBand (b, len);

            for (int i = 0; i < len; ++i)
            {
                const double g = out.next();
                for (int c = 0; c < channels; ++c)
                {
                    const float y = (float) (work[(size_t) c][(size_t) i] * g);
                    ch[c][done + i] = y;
                    outPk = std::max (outPk, std::abs (y));
                }
            }
            done += len;
            gridPos = (gridPos + len) % gridSize;
        }
        meters.inPeakDb.store ((float) gainToDb (inPk, -120.0), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (outPk, -120.0), std::memory_order_relaxed);
    }

    const Params& getParams() const noexcept { return params; }
    double sampleRate() const noexcept { return fs; }
    int latency() const noexcept { return 0; }
    Meters meters;

private:
    struct BandState
    {
        Band target, active;
        LinearSmoother logF, gain, logQ, mix;
        Sections from, to;                 // coefficients are interpolated from -> to across each grid step
        bool interpolating = false, identity = true;
        std::array<std::array<std::array<double, 2>, maxSections>, 2> z {};   // [channel][section] TDF-II state
        bool dirty = true;
        double curF = 0, curG = 0, curQ = 0;

        void resetState() { for (auto& c : z) for (auto& s : c) s = { 0.0, 0.0 }; }

        static bool same (const BiquadCoeffs& a, const BiquadCoeffs& b)
        {
            return exactlyEqual (a.b0, b.b0) && exactlyEqual (a.b1, b.b1) && exactlyEqual (a.b2, b.b2) && exactlyEqual (a.a1, b.a1) && exactlyEqual (a.a2, b.a2);
        }
        static bool isIdentity (const BiquadCoeffs& c) { return same (c, BiquadCoeffs {}); }

        /** New target coefficients for the end of the next grid step. snap = no interpolation. */
        void redesign (double fs, bool snap)
        {
            from = to;
            const double f = std::exp (logF.getCurrent()), g = gain.getCurrent(), q = std::exp (logQ.getCurrent());
            if (dirty || ! exactlyEqual (f, curF) || ! exactlyEqual (g, curG) || ! exactlyEqual (q, curQ))
            {
                designBand (active.type, active.slope, f, g, q, fs, to);
                curF = f; curG = g; curQ = q;
            }
            if (dirty || snap || from.count != to.count) from = to;
            dirty = false;
            interpolating = false;
            identity = true;
            for (int i = 0; i < to.count; ++i)
            {
                const auto &a = from.c[(size_t) i], &b = to.c[(size_t) i];
                if (! same (a, b)) interpolating = true;
                if (! isIdentity (a) || ! isIdentity (b)) identity = false;
            }
        }
    };

    static bool sameParams (const Params& a, const Params& b)
    {
        if (! exactlyEqual (a.outputDb, b.outputDb) || a.autoGain != b.autoGain) return false;
        for (int i = 0; i < numBands; ++i)
        {
            const auto &x = a.bands[(size_t) i], &y = b.bands[(size_t) i];
            if (! x.sameDiscrete (y) || ! exactlyEqual (x.freq, y.freq) || ! exactlyEqual (x.gainDb, y.gainDb) || ! exactlyEqual (x.q, y.q)) return false;
        }
        return true;
    }

    void updateOutputTarget()
    {
        const double ag = params.autoGain ? autoGainDb (params, fs, channels) : 0.0;
        meters.autoGainDb.store ((float) ag, std::memory_order_relaxed);
        outTargetDb = params.outputDb + ag;
        out.setTargetDb (outTargetDb);
    }

    /** Once per 16-sample grid step: advance the continuous smoothers, apply pending discrete changes. */
    void tick()
    {
        for (auto& b : bands)
        {
            if (! b.target.sameDiscrete (b.active) && ! b.mix.isSmoothing() && b.mix.getCurrent() <= 0.0)
            {
                // faded out: switch the discrete settings, clear the filter memory, jump to the targets
                b.active = b.target;
                b.logF.snap (std::log (b.target.freq));
                b.gain.snap (b.target.gainDb);
                b.logQ.snap (std::log (b.target.q));
                b.resetState();
                b.dirty = true;
                b.mix.setTarget (b.active.on ? 1.0 : 0.0);
            }
            b.logF.next(); b.gain.next(); b.logQ.next();
            if (b.active.on || b.mix.getCurrent() > 0.0 || b.mix.isSmoothing()) b.redesign (fs, false);
        }
    }

    void filterChannel (BandState& b, int c, double* x, int len) noexcept
    {
        auto& st = b.z[(size_t) c];
        for (int i = 0; i < len; ++i)
        {
            double y = x[i];
            const double t = (double) (gridPos + i + 1) / gridSize;   // reaches `to` at the end of the grid step
            for (int s = 0; s < b.to.count; ++s)
            {
                auto k = b.to.c[(size_t) s];
                if (b.interpolating)
                {
                    const auto& f = b.from.c[(size_t) s];
                    k = { f.b0 + t * (k.b0 - f.b0), f.b1 + t * (k.b1 - f.b1), f.b2 + t * (k.b2 - f.b2),
                          f.a1 + t * (k.a1 - f.a1), f.a2 + t * (k.a2 - f.a2) };
                }
                auto& zz = st[(size_t) s];
                const double in = y;
                y = k.b0 * in + zz[0];
                zz[0] = k.b1 * in - k.a1 * y + zz[1];
                zz[1] = k.b2 * in - k.a2 * y;
            }
            x[i] = fadingNow ? x[i] + mixBuf[(size_t) i] * (y - x[i]) : y;
        }
    }

    void runBand (BandState& b, int len) noexcept
    {
        const bool fading = b.mix.isSmoothing();
        if (! fading && b.mix.getCurrent() <= 0.0) return;    // off
        for (int i = 0; i < len; ++i) mixBuf[(size_t) i] = b.mix.next();
        fadingNow = fading || mixBuf[(size_t) len - 1] < 1.0;
        if (b.identity) return;                               // neutral (0 dB) band: exact identity

        const bool stereo = channels == 2;
        switch (b.active.route)
        {
            case Route::Stereo:
                for (int c = 0; c < channels; ++c) filterChannel (b, c, work[(size_t) c].data(), len);
                break;
            case Route::Left:
                filterChannel (b, 0, work[0].data(), len);
                break;
            case Route::Right:
                if (stereo) filterChannel (b, 1, work[1].data(), len);
                break;
            case Route::Mid:
            case Route::Side:
            {
                if (! stereo) { if (b.active.route == Route::Mid) filterChannel (b, 0, work[0].data(), len); break; }
                std::array<double, gridSize> m {}, s {};
                for (int i = 0; i < len; ++i)
                {
                    m[(size_t) i] = 0.5 * (work[0][(size_t) i] + work[1][(size_t) i]);
                    s[(size_t) i] = 0.5 * (work[0][(size_t) i] - work[1][(size_t) i]);
                }
                filterChannel (b, 0, b.active.route == Route::Mid ? m.data() : s.data(), len);
                for (int i = 0; i < len; ++i)
                {
                    work[0][(size_t) i] = m[(size_t) i] + s[(size_t) i];
                    work[1][(size_t) i] = m[(size_t) i] - s[(size_t) i];
                }
                break;
            }
        }
    }

    double fs = 48000.0;
    int channels = 2, gridPos = 0;
    bool fadingNow = false;
    Params params;
    std::array<BandState, numBands> bands {};
    GainSmoother out;
    double outTargetDb = 0.0;
    std::array<std::array<double, gridSize>, 2> work {};
    std::array<double, gridSize> mixBuf {};
};
} // namespace xaza::eq
