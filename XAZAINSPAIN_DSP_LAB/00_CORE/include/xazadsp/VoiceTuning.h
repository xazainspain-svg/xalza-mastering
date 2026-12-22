// XazaDSP Core - VoiceTuning.h: everything the pitch plug-ins share (061 Pitch Corrector, 062 Note Editor).
//   PitchDetector  - normalised square difference, several candidates per frame, Viterbi over time.
//   KeyDetector    - held notes against key profiles.
//   Controller     - scale / MIDI target, retune speed, humanize, flex, vibrato, transpose.
//   Shifter        - read pointer that tunes by speed and transposes by re-placing glottal periods.
//   TuneEngine     - detector + controller (or an external edit source) + shifter + harmony voices.
// No allocation after prepare(); everything below runs on the audio thread.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xaza::voice
{
namespace detail
{
    template <typename T> constexpr T jmax (T a, T b) noexcept { return a < b ? b : a; }
    template <typename T> constexpr T jmin (T a, T b) noexcept { return b < a ? b : a; }
    template <typename T> constexpr T jlimit (T lo, T hi, T v) noexcept { return v < lo ? lo : (hi < v ? hi : v); }
    template <typename T> constexpr T jmap (T v, T lo, T hi) noexcept { return lo + v * (hi - lo); }
    inline int nextPowerOfTwo (int n) noexcept { int p = 1; while (p < n) p <<= 1; return p; }
    constexpr double pi = 3.14159265358979323846, twoPi = 2.0 * pi;

    /** Lock-free single producer / single consumer index pair (same API subset as detail::AbstractFifo). */
    class Fifo
    {
    public:
        explicit Fifo (int capacity) : size (capacity) {}
        void prepareToWrite (int num, int& s1, int& n1, int& s2, int& n2) const noexcept
        {
            const int w = write.load (std::memory_order_relaxed), r = read.load (std::memory_order_acquire);
            const int free = (r <= w ? size - (w - r) : r - w) - 1;
            num = std::min (num, free);
            s1 = w; n1 = std::min (num, size - w); s2 = 0; n2 = std::max (0, num - n1);
        }
        void finishedWrite (int num) noexcept { if (num > 0) write.store ((write.load (std::memory_order_relaxed) + num) % size, std::memory_order_release); }
        void prepareToRead (int num, int& s1, int& n1, int& s2, int& n2) const noexcept
        {
            const int r = read.load (std::memory_order_relaxed), w = write.load (std::memory_order_acquire);
            const int ready = w >= r ? w - r : size - (r - w);
            num = std::min (num, ready);
            s1 = r; n1 = std::min (num, size - r); s2 = 0; n2 = std::max (0, num - n1);
        }
        void finishedRead (int num) noexcept { if (num > 0) read.store ((read.load (std::memory_order_relaxed) + num) % size, std::memory_order_release); }
    private:
        int size;
        std::atomic<int> read { 0 }, write { 0 };
    };
}

inline constexpr float kNoPitch = -1000.0f;

inline float hzToMidi (float hz, float a4) noexcept   { return 69.0f + 12.0f * std::log2 (hz / a4); }
inline float midiToHz (float m, float a4) noexcept    { return a4 * std::exp2 ((m - 69.0f) / 12.0f); }

// ---- scales ------------------------------------------------------------------------------------
inline const std::array<const char*, 17>& scaleNames()
{
    static const std::array<const char*, 17> n { "Chromatic", "Major", "Minor", "Harmonic Minor", "Melodic Minor",
                                       "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian",
                                       "Major Pentatonic", "Minor Pentatonic", "Blues", "Whole Tone",
                                       "Phrygian Dominant", "Hungarian Minor", "Custom" };
    return n;
}
inline constexpr int customScale = 16;

/** Bit i = pitch class i (relative to the key) is in the scale. */
inline uint16_t scaleMaskRelative (int scale) noexcept
{
    auto m = [] (std::initializer_list<int> notes) { uint16_t v = 0; for (auto n : notes) v |= (uint16_t) (1u << n); return v; };
    switch (scale)
    {
        case 1:  return m ({ 0, 2, 4, 5, 7, 9, 11 });
        case 2:  return m ({ 0, 2, 3, 5, 7, 8, 10 });
        case 3:  return m ({ 0, 2, 3, 5, 7, 8, 11 });
        case 4:  return m ({ 0, 2, 3, 5, 7, 9, 11 });
        case 5:  return m ({ 0, 2, 3, 5, 7, 9, 10 });
        case 6:  return m ({ 0, 1, 3, 5, 7, 8, 10 });
        case 7:  return m ({ 0, 2, 4, 6, 7, 9, 11 });
        case 8:  return m ({ 0, 2, 4, 5, 7, 9, 10 });
        case 9:  return m ({ 0, 1, 3, 5, 6, 8, 10 });
        case 10: return m ({ 0, 2, 4, 7, 9 });
        case 11: return m ({ 0, 3, 5, 7, 10 });
        case 12: return m ({ 0, 3, 5, 6, 7, 10 });
        case 13: return m ({ 0, 2, 4, 6, 8, 10 });
        case 14: return m ({ 0, 1, 4, 5, 7, 8, 10 });
        case 15: return m ({ 0, 2, 3, 6, 7, 8, 11 });
        default: return 0x0fff;
    }
}

/** Absolute pitch-class mask (bit 0 = C). */
inline uint16_t scaleMaskAbsolute (int scale, int key, uint16_t customMask) noexcept
{
    if (scale == customScale) return customMask & 0x0fff;
    const auto rel = scaleMaskRelative (scale);
    uint16_t out = 0;
    for (int i = 0; i < 12; ++i)
        if (rel & (1u << i)) out |= (uint16_t) (1u << ((i + key) % 12));
    return out;
}

/** Input types: detection range and therefore latency. */
struct InputType { const char* name; float fmin, fmax; };
inline constexpr std::array<InputType, 5> inputTypes { { { "Soprano", 110.0f, 1400.0f },
                                                         { "Alto / Tenor", 80.0f, 1000.0f },
                                                         { "Low Male", 55.0f, 600.0f },
                                                         { "Instrument", 50.0f, 1600.0f },
                                                         { "Bass Instrument", 30.0f, 500.0f } } };
inline constexpr float lowestDetectableHz = 30.0f;

// ---- small filters -----------------------------------------------------------------------------
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowPass (double sr, double hz, double q)
    {
        const auto w = detail::twoPi * hz / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
    }
    void highPass (double sr, double hz, double q)
    {
        const auto w = detail::twoPi * hz / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b0 = (float) ((1.0 + c) * 0.5 / a0); b1 = (float) (-(1.0 + c) / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
    }
    float process (float x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
};

// ---- pitch detector ----------------------------------------------------------------------------
/** One pitch estimate. `time` is the sample index the estimate describes (centre of the compared windows). */
struct PitchEstimate { double time = 0.0; float hz = 0.0f, confidence = 0.0f; bool voiced = false; };

/** Normalised square difference on a ~11 kHz copy with a window that follows the lag, several candidates per
    frame and a Viterbi search over time (jumping octave or dropping the voice costs more than a slightly worse
    match), then refinement on the full-rate signal. The decision may wait `lookahead` frames for context. */
class PitchDetector
{
public:
    static constexpr int maxLookahead = 4;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = detail::jmax (1, (int) (sr / 11000.0));
        srd = sr / decim;
        hopD = detail::jmax (8, (int) std::round (0.0025 * srd));
        winMin = (int) std::round (0.010 * srd);
        const auto maxLag = (int) std::ceil (srd / lowestDetectableHz) + 4;
        const auto span = 3 * maxLag + (maxLookahead + 1) * hopD + 64;
        dsize = detail::nextPowerOfTwo (span);
        fsize = detail::nextPowerOfTwo (span * decim);
        dbuf.assign ((size_t) dsize, 0.0f);
        fbuf.assign ((size_t) fsize, 0.0f);
        nsdf.assign ((size_t) maxLag + 8, 0.0f);
        aa1.lowPass (sr, detail::jmin (0.42 * srd, 4200.0), 0.5412);
        aa2.lowPass (sr, detail::jmin (0.42 * srd, 4200.0), 1.3066);
        hp.highPass (sr, 40.0, 0.7071);
        setRange (80.0f, 1000.0f);
        reset();
    }

    void reset()
    {
        std::fill (dbuf.begin(), dbuf.end(), 0.0f);
        std::fill (fbuf.begin(), fbuf.end(), 0.0f);
        aa1.reset(); aa2.reset(); hp.reset();
        dpos = fpos = 0; phase = hopCount = 0;
        for (auto& fr : frames) fr = {};
        head = 0;
        level = 0.0f;
        estimate = {};
    }

    void setRange (float fminHz, float fmaxHz) noexcept
    {
        fmin = detail::jmax (lowestDetectableHz, fminHz);
        fmax = fmaxHz;
        lagMax = detail::jmin ((int) nsdf.size() - 4, (int) std::ceil (srd / fmin) + 2);
        lagMin = detail::jmax (2, (int) std::floor (srd / fmax) - 1);
    }
    /** 0 = strict (only very periodic input is corrected) .. 1 = relaxed. */
    void setTracking (float relaxed01) noexcept { unvoicedScore = 0.90f - 0.40f * detail::jlimit (0.0f, 1.0f, relaxed01); }
    /** Frames (2.5 ms each) the decision waits for context. */
    void setLookahead (int f) noexcept { lookahead = detail::jlimit (0, maxLookahead, f); }

    /** Push one sample. Returns true when `estimate` was updated (every ~2.5 ms). */
    bool push (float x) noexcept
    {
        const auto y = aa2.process (aa1.process (hp.process (x)));
        fbuf[(size_t) (fpos++ & (fsize - 1))] = y;
        if (++phase < decim) return false;
        phase = 0;
        dbuf[(size_t) (dpos++ & (dsize - 1))] = y;
        if (++hopCount < hopD) return false;
        hopCount = 0;
        analyse();
        decide();
        return true;
    }

    PitchEstimate estimate;
    double getSampleRate() const noexcept { return sr; }

private:
    static constexpr int maxCand = 6;
    struct Candidate { float lag = 0.0f, strength = 0.0f, cost = 0.0f; int back = 0; };
    struct Frame { std::array<Candidate, maxCand + 1> c {}; int num = 1; int64_t end = 0; };   // c[0] = unvoiced

    float d (int64_t i) const noexcept { return dbuf[(size_t) (i & (dsize - 1))]; }
    float f (int64_t i) const noexcept { return fbuf[(size_t) (i & (fsize - 1))]; }
    int windowFor (int lag) const noexcept { return detail::jmax (winMin, lag + lag / 4); }

    void analyse() noexcept
    {
        const auto& prev = frames[(size_t) head];
        head = (head + 1) % (int) frames.size();
        auto& fr = frames[(size_t) head];
        fr.num = 1;
        fr.end = fpos;
        fr.c[0] = { 0.0f, unvoicedScore, 0.0f, 0 };

        float energy = 0.0f;
        for (int j = 1; j <= winMin; ++j) energy += d (dpos - j) * d (dpos - j);
        energy /= (float) winMin;
        level = detail::jmax (energy, level * 0.9975f);                       // peak level, falls ~4.3 dB/s
        const bool audible = energy > 1.0e-7f && energy > level * 3.0e-5f;     // -70 dBFS, 45 dB under the phrase
        if (audible)
        {
            for (int lag = lagMin - 1; lag <= lagMax + 1; ++lag)
            {
                const auto w = windowFor (lag);
                float xy = 0.0f, e = 1.0e-12f;
                for (int j = 1; j <= w; ++j)
                {
                    const auto a = d (dpos - j), b = d (dpos - j - lag);
                    xy += a * b; e += a * a + b * b;
                }
                nsdf[(size_t) lag] = 2.0f * xy / e;
            }
            for (int lag = lagMin; lag <= lagMax; ++lag)
            {
                const auto y0 = nsdf[(size_t) lag - 1], y1 = nsdf[(size_t) lag], y2 = nsdf[(size_t) lag + 1];
                if (y1 < 0.35f || y1 < y0 || y1 <= y2) continue;
                const auto den = y0 - 2.0f * y1 + y2;
                const auto off = den < -1.0e-9f ? 0.5f * (y0 - y2) / den : 0.0f;
                Candidate k;
                k.lag = (float) lag + off;
                // multiples of the period match equally well: prefer the shortest
                k.strength = y1 - 0.25f * (y0 - y2) * off - 0.025f * std::log2 (k.lag / (float) lagMin);
                if (fr.num <= maxCand) fr.c[(size_t) fr.num++] = k;
                else
                {
                    int weakest = 1;
                    for (int i = 2; i <= maxCand; ++i) if (fr.c[(size_t) i].strength < fr.c[(size_t) weakest].strength) weakest = i;
                    if (k.strength > fr.c[(size_t) weakest].strength) fr.c[(size_t) weakest] = k;
                }
            }
        }

        // Viterbi step
        float top = -1.0e9f;
        for (int i = 0; i < fr.num; ++i)
        {
            auto& c = fr.c[(size_t) i];
            float best = -1.0e9f;
            for (int j = 0; j < prev.num; ++j)
            {
                const auto& p = prev.c[(size_t) j];
                float t = p.cost;
                if ((i == 0) != (j == 0)) t -= 0.25f;
                else if (i != 0) t -= detail::jmin (1.2f, 1.4f * std::abs (std::log2 (c.lag / p.lag)));
                if (t > best) { best = t; c.back = j; }
            }
            c.cost = best + c.strength;
            top = detail::jmax (top, c.cost);
        }
        for (int i = 0; i < fr.num; ++i) fr.c[(size_t) i].cost -= top;
    }

    void decide() noexcept
    {
        int idx = 0, at = head;
        for (int i = 1; i < frames[(size_t) at].num; ++i)
            if (frames[(size_t) at].c[(size_t) i].cost > frames[(size_t) at].c[(size_t) idx].cost) idx = i;
        for (int k = 0; k < lookahead; ++k)
        {
            idx = frames[(size_t) at].c[(size_t) idx].back;
            at = (at + (int) frames.size() - 1) % (int) frames.size();
        }
        const auto& fr = frames[(size_t) at];
        const auto& c = fr.c[(size_t) idx];
        estimate.voiced = idx != 0;
        if (! estimate.voiced)
        {
            estimate.time = (double) fr.end - 0.5 * winMin * decim;
            estimate.confidence = 0.0f;
            return;
        }
        const auto lag = refine (c.lag * (float) decim, fr.end);
        estimate.hz = detail::jlimit (fmin * 0.95f, fmax * 1.05f, (float) (sr / lag));
        estimate.confidence = detail::jlimit (0.0f, 1.0f, c.strength);
        estimate.time = (double) fr.end - 0.5 * (windowFor ((int) c.lag) * decim + lag);
    }

    double refine (float lag0, int64_t end) const noexcept
    {
        if (decim == 1) return lag0;
        const auto w = windowFor ((int) (lag0 / (float) decim)) * decim;
        const auto lo = detail::jmax (2, (int) std::floor (lag0) - decim), hi = (int) std::ceil (lag0) + decim;
        std::array<float, 64> v {};
        int best = -1;
        for (int t = lo; t <= hi && t - lo < (int) v.size(); ++t)
        {
            float xy = 0.0f, e = 1.0e-12f;
            for (int j = 1; j <= w; ++j)
            {
                const auto a = f (end - j), b = f (end - j - t);
                xy += (a - b) * (a - b); e += a * a + b * b;
            }
            v[(size_t) (t - lo)] = xy / e;
            if (best < 0 || v[(size_t) (t - lo)] < v[(size_t) best]) best = t - lo;
        }
        if (best <= 0 || best >= hi - lo) return lag0;
        const auto y0 = v[(size_t) best - 1], y1 = v[(size_t) best], y2 = v[(size_t) best + 1], den = y0 - 2.0f * y1 + y2;
        return lo + best + (den > 1.0e-12f ? 0.5 * (double) (y0 - y2) / den : 0.0);
    }

    double sr = 48000.0, srd = 12000.0;
    int decim = 4, dsize = 0, fsize = 0, hopD = 30, winMin = 120, phase = 0, hopCount = 0, lagMin = 8, lagMax = 150;
    int lookahead = 0, head = 0;
    int64_t dpos = 0, fpos = 0;
    float fmin = 80.0f, fmax = 1000.0f, unvoicedScore = 0.7f, level = 0.0f;
    std::array<Frame, maxLookahead + 2> frames {};
    std::vector<float> dbuf, fbuf, nsdf;
    Biquad aa1, aa2, hp;
};

// ---- key detector ------------------------------------------------------------------------------
/** Listens to the held notes and proposes the key: duration histogram against major / minor key profiles. */
class KeyDetector
{
public:
    struct Result { int key = -1, scale = 1; float certainty = 0.0f; };   // key -1 = not enough singing yet

    void reset() noexcept { hist.fill (0.0f); seconds = 0.0f; count = 0; last = kNoPitch; publish ({}); }

    void push (bool voiced, float midi, float dt) noexcept
    {
        const bool steady = voiced && last != kNoPitch && std::abs (midi - last) < 0.12f;
        last = voiced ? midi : kNoPitch;
        if (steady)
        {
            const auto lower = std::floor (midi), frac = midi - lower;
            const auto pc = ((int) lower % 12 + 12) % 12;
            hist[(size_t) pc] += dt * (1.0f - frac);
            hist[(size_t) ((pc + 1) % 12)] += dt * frac;
            seconds += dt;
        }
        if (++count >= 100)
        {
            count = 0;
            for (auto& h : hist) h *= 0.996f;          // forgets a previous song in about a minute
            if (seconds > 3.0f) evaluate();
        }
    }

    /** Best key for a histogram of seconds per pitch class. */
    static Result estimate (const std::array<float, 12>& hist) noexcept
    {
        static constexpr float major[12] { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        static constexpr float minor[12] { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        float mh = 0.0f; for (auto h : hist) mh += h / 12.0f;
        float best = -2.0f, second = -2.0f; Result r;
        for (int scale = 1; scale <= 2; ++scale)
        {
            const auto* p = scale == 1 ? major : minor;
            float mp = 0.0f; for (int i = 0; i < 12; ++i) mp += p[i] / 12.0f;
            for (int k = 0; k < 12; ++k)
            {
                float xy = 0.0f, xx = 1.0e-9f, yy = 1.0e-9f;
                for (int i = 0; i < 12; ++i)
                {
                    const auto a = hist[(size_t) ((i + k) % 12)] - mh, b = p[i] - mp;
                    xy += a * b; xx += a * a; yy += b * b;
                }
                const auto corr = xy / std::sqrt (xx * yy);
                if (corr > best) { second = best; best = corr; r.key = k; r.scale = scale; }
                else if (corr > second) second = corr;
            }
        }
        r.certainty = detail::jlimit (0.0f, 1.0f, best) * detail::jlimit (0.3f, 1.0f, (best - second) * 8.0f);
        return r;
    }

    Result get() const noexcept
    {
        const auto v = packed.load (std::memory_order_relaxed);
        return v < 0 ? Result {} : Result { v & 15, (v >> 4) & 3, (float) (v >> 8) / 1000.0f };
    }

private:
    void publish (Result r) noexcept { packed.store (r.key < 0 ? -1 : r.key | (r.scale << 4) | ((int) (r.certainty * 1000.0f) << 8), std::memory_order_relaxed); }

    void evaluate() noexcept { publish (estimate (hist)); }

    std::array<float, 12> hist {};
    float seconds = 0.0f, last = kNoPitch;
    int count = 0;
    std::atomic<int> packed { -1 };
};

// ---- correction controller ---------------------------------------------------------------------
/** Harmony intervals. The voice lands on the scale note nearest to `semis` away from the corrected note; when two are
    equally near, a fifth takes the smaller interval and a fourth the larger one (that is how they fall in a scale). */
struct HarmonyInterval { const char* name; float semis; bool wider; };
inline constexpr std::array<HarmonyInterval, 10> harmonyIntervals { { { "Off", 0.0f, false }, { "Double", 0.0f, false },
    { "3rd above", 3.5f, false }, { "4th above", 5.0f, true }, { "5th above", 7.0f, false }, { "Octave above", 12.0f, false },
    { "3rd below", -3.5f, false }, { "4th below", -5.0f, true }, { "6th below", -8.5f, false }, { "Octave below", -12.0f, false } } };
inline constexpr int maxHarmonies = 2;
struct HarmonyVoice { int interval = 0; float gain = 0.5f, pan = 0.0f; };   // pan -1..1

struct Settings
{
    int key = 0, scale = 0, inputType = 1, midiMode = 0, vibShape = 0;
    uint16_t customMask = 0x0fff;
    float a4 = 440.0f, retuneMs = 20.0f, humanize = 0.0f, flex = 0.0f, tracking = 0.5f;
    float naturalVib = 1.0f, vibRate = 5.5f, vibDepthCents = 0.0f, vibDelayMs = 300.0f, vibOnsetMs = 400.0f,
          vibVariation = 0.0f, vibAmp = 0.0f;
    float transpose = 0.0f, fineCents = 0.0f, formantSemis = 0.0f, throat = 1.0f;
    bool classic = false;      // always the note nearest to the pitch of this instant: jumps and trills between notes
    bool hardTune = false, formantPreserve = true, liveMode = false;
    std::array<HarmonyVoice, maxHarmonies> harmony {};
};

/** What the UI shows for one control tick. */
struct DisplayFrame
{
    float inMidi = kNoPitch, outMidi = kNoPitch, target = kNoPitch, correctionCents = 0.0f;
    std::array<float, maxHarmonies> harmony { kNoPitch, kNoPitch };
    bool voiced = false;
};

class Controller
{
public:
    void prepare (double hopSeconds) { dt = (float) hopSeconds; reset(); }
    void reset()
    {
        c = 0.0f; target = kNoPitch; hold = 0.0f; wasVoiced = false;
        trend1 = trend2 = centre = 0.0f; vibPhase = 0.0f; noteTime = 0.0f; rnd = 0x1234567u; varRate = varDepth = 0.0f;
        shiftSemis = correction = beyond = 0.0f; gap = 1.0f; resume = kNoPitch; amp = 1.0f;
    }

    /** midi notes currently held (for MIDI target mode). */
    std::array<bool, 128>* held = nullptr;

    float shiftSemis = 0.0f;   // total pitch shift to apply to voiced input
    float correction = 0.0f;   // the part of it that is tuning (without transpose)
    float amp = 1.0f;          // created-vibrato amplitude modulation
    DisplayFrame frame;

    void update (const Settings& s, bool voiced, float hz) noexcept
    {
        frame = {};
        if (! voiced || hz <= 0.0f)
        {
            if (target != kNoPitch) { resume = target; gap = 0.0f; }
            gap += dt;
            target = kNoPitch;
            wasVoiced = false;
            shiftSemis = correction = c = 0.0f;
            amp = 1.0f;
            return;
        }

        const auto midiIn = hzToMidi (hz, s.a4);
        const auto onset = ! wasVoiced;
        // slow pitch trend (2-pole, ~3 Hz) separates natural vibrato from the melody
        const auto kT = 1.0f - std::exp (-dt * (float) detail::twoPi * 3.0f);
        if (onset) { trend1 = trend2 = midiIn; hold = noteTime = beyond = vibPhase = 0.0f; centre = midiIn; }
        trend1 += (midiIn - trend1) * kT;
        trend2 += (trend1 - trend2) * kT;
        const auto natural = s.hardTune ? 0.0f : (s.naturalVib - 1.0f) * (midiIn - trend2);
        const auto shaped = midiIn + natural;      // pitch curve with natural vibrato rescaled

        const auto t = chooseTarget (s, midiIn);
        if (t != target) { if (target != kNoPitch) noteTime = 0.0f; target = t; hold = 0.0f; centre = shaped; }
        hold += dt;
        noteTime += dt;

        if (target != kNoPitch)
        {
            // centre of the note: mean since it started, then over the last 180 ms (one vibrato cycle)
            centre += (shaped - centre) * detail::jmax (dt / 0.18f, dt / (hold + dt));
            const auto keep = s.hardTune ? 0.0f : s.humanize;                 // share of the singer's own movement that stays
            auto desired = target - (shaped + keep * (centre - shaped));
            if (! s.hardTune && ! s.classic && s.flex > 0.0f)
            {
                // flex: correct only when the singer is near the note; leave expressive deviations
                const auto zone = detail::jmap (s.flex, 100.0f, 8.0f);
                desired *= 1.0f / (1.0f + std::pow (std::abs (desired) * 100.0f / zone, 4.0f));
            }
            const auto tauMs = s.hardTune ? 0.0f : s.retuneMs;
            if (tauMs <= 0.5f) c = desired;
            else if (onset) c = desired * std::exp (-tauMs / 60.0f);   // a new note has no pitch before it to glide from
            else c += (desired - c) * (1.0f - std::exp (-dt * 1000.0f / tauMs));
        }
        else
            c += (0.0f - c) * 0.2f;

        // created vibrato
        float created = 0.0f;
        amp = 1.0f;
        if (s.vibDepthCents > 0.0f)
        {
            // variation: slow random walk of rate and depth
            varRate += (nextRandom() * 2.0f - 1.0f) * 0.15f - varRate * 0.02f;
            varDepth += (nextRandom() * 2.0f - 1.0f) * 0.15f - varDepth * 0.02f;
            const auto rate = s.vibRate * (1.0f + 0.25f * s.vibVariation * detail::jlimit (-1.0f, 1.0f, varRate));
            const auto depth = s.vibDepthCents * (1.0f + 0.4f * s.vibVariation * detail::jlimit (-1.0f, 1.0f, varDepth));
            const auto since = noteTime * 1000.0f - s.vibDelayMs;
            const auto ramp = since <= 0.0f ? 0.0f : (s.vibOnsetMs <= 1.0f ? 1.0f : detail::jmin (1.0f, since / s.vibOnsetMs));
            vibPhase += rate * dt;
            vibPhase -= std::floor (vibPhase);
            float w = 0.0f;
            switch (s.vibShape)
            {
                case 1:  w = 1.0f - 4.0f * std::abs (vibPhase - 0.5f); break;                          // triangle
                case 2:  w = std::tanh (6.0f * std::sin ((float) detail::twoPi * vibPhase)) / std::tanh (6.0f); break; // square
                case 3:  w = 2.0f * vibPhase - 1.0f; break;                                           // saw
                default: w = std::sin ((float) detail::twoPi * vibPhase); break;
            }
            created = ramp * depth * 0.01f * w;
            amp = 1.0f + ramp * s.vibAmp * 0.5f * w;
        }

        const auto transpose = s.transpose + s.fineCents * 0.01f;
        shiftSemis = detail::jlimit (-36.0f, 36.0f, natural + c + created + transpose);
        correction = shiftSemis - transpose;
        wasVoiced = true;

        frame.voiced = true;
        frame.inMidi = midiIn;
        frame.outMidi = midiIn + shiftSemis;
        frame.target = target;
        frame.correctionCents = correction * 100.0f;
    }

    /** Note a harmony voice sings over the current target, in semitones from it. */
    float harmonyOffset (const Settings& s, int interval) const noexcept
    {
        const auto& h = harmonyIntervals[(size_t) detail::jlimit (0, (int) harmonyIntervals.size() - 1, interval)];
        if (target == kNoPitch || h.semis == 0.0f || std::abs (h.semis) == 12.0f) return h.semis;
        const auto bias = (h.wider ? 0.01f : -0.01f) * (h.semis > 0.0f ? 1.0f : -1.0f);
        const auto note = nearestNote (s, target + h.semis + bias);
        return note == kNoPitch ? std::round (h.semis + bias) : note - target;
    }

private:
    float chooseTarget (const Settings& s, float midi) noexcept
    {
        const auto nearest = nearestNote (s, midi);
        if (s.classic) return nearest;
        // a consonant in the middle of a note must not make it land on the neighbour
        if (target == kNoPitch && gap < 0.15f && std::abs (resume - midi) < 0.75f && allowed (s, resume)) return resume;
        if (target == kNoPitch || nearest == kNoPitch || nearest == target || ! allowed (s, target)) { beyond = 0.0f; return nearest; }
        // Leaving a note: at once when the voice is practically on the next one, otherwise when the centre of the
        // note (vibrato averaged out) has crossed the midpoint. Wide vibrato no longer flips the target.
        auto past = [&] (float m) { return std::abs (target - m) - std::abs (nearest - m); };   // 0 at the midpoint
        beyond += dt;
        if (past (midi) < 0.8f && (beyond < 0.02f || past (centre) < 0.12f)) return target;
        beyond = 0.0f;
        return nearest;
    }

    bool allowed (const Settings& s, float note) const noexcept { return nearestNote (s, note) == note; }

    float nearestNote (const Settings& s, float midi) const noexcept
    {
        uint16_t mask = scaleMaskAbsolute (s.scale, s.key, s.customMask);
        bool anyHeld = false;
        if (s.midiMode != 0 && held != nullptr)
        {
            if (s.midiMode == 2)   // exact: the nearest held note, in its own octave
            {
                float best = kNoPitch, bd = 1.0e9f;
                for (int n = 0; n < 128; ++n)
                    if ((*held)[(size_t) n])
                    {
                        const auto d = std::abs ((float) n - midi);
                        if (d < bd) { bd = d; best = (float) n; }
                    }
                if (best != kNoPitch) return best;
            }
            else
            {
                uint16_t hm = 0;
                for (int n = 0; n < 128; ++n)
                    if ((*held)[(size_t) n]) { hm |= (uint16_t) (1u << (n % 12)); anyHeld = true; }
                if (anyHeld) mask = hm;
            }
        }
        if (mask == 0) return kNoPitch;
        const auto base = (int) std::floor (midi);
        float best = kNoPitch, bd = 1.0e9f;
        for (int n = base - 12; n <= base + 13; ++n)
        {
            if (n < 0 || n > 127) continue;
            if (! (mask & (1u << (n % 12)))) continue;
            const auto d = std::abs ((float) n - midi);
            if (d < bd) { bd = d; best = (float) n; }
        }
        return best;
    }

    float nextRandom() noexcept { rnd = rnd * 1664525u + 1013904223u; return (float) (rnd >> 8) / 16777216.0f; }

    float dt = 0.0025f, c = 0.0f, target = kNoPitch, hold = 0.0f, trend1 = 0.0f, trend2 = 0.0f, centre = 0.0f;
    float beyond = 0.0f, gap = 1.0f, resume = kNoPitch, vibPhase = 0.0f, noteTime = 0.0f, varRate = 0.0f, varDepth = 0.0f;
    uint32_t rnd = 0x1234567u;
    bool wasVoiced = false;
};

// ---- resampling kernel -------------------------------------------------------------------------
/** 32-tap windowed sinc, linearly interpolated between 256 phases. Phase 0 is an exact copy of the sample.
    Extra tables with a lower cut-off avoid aliasing when the spectrum is moved up (formant shift). */
class SincReader
{
public:
    static constexpr int taps = 32, half = taps / 2, phases = 256, tables = 7;   // cut-off 2^(-t/6)

    void prepare()
    {
        if (! h.empty()) return;
        h.assign ((size_t) (tables * (phases + 1) * taps), 0.0f);
        for (int t = 0; t < tables; ++t)
        {
            const auto fc = std::exp2 (-t / 6.0);
            for (int p = 0; p <= phases; ++p)
            {
                auto* r = h.data() + (size_t) ((t * (phases + 1) + p) * taps);
                double sum = 0.0;
                for (int i = 0; i < taps; ++i)
                {
                    const auto x = (double) (i - half + 1) - (double) p / phases, u = x / half;
                    const auto sinc = std::abs (x) < 1.0e-9 ? fc : std::sin (detail::pi * fc * x) / (detail::pi * x);
                    const auto w = std::abs (u) >= 1.0 ? 0.0 : bessel (7.0 * std::sqrt (1.0 - u * u)) / bessel (7.0);
                    r[i] = (float) (sinc * w);
                    sum += sinc * w;
                }
                for (int i = 0; i < taps; ++i) r[i] = (float) (r[i] / sum);
            }
        }
    }

    float read (const float* ring, int mask, double pos, int table) const noexcept
    {
        const auto fl = std::floor (pos);
        const auto ip = (int64_t) fl;
        const auto ph = (pos - fl) * phases;
        const auto p = (int) ph;
        const auto a = (float) (ph - p);
        const auto* r0 = h.data() + (size_t) ((table * (phases + 1) + p) * taps);
        const auto* r1 = r0 + taps;
        float acc = 0.0f;
        for (int i = 0; i < taps; ++i)
            acc += (r0[i] + a * (r1[i] - r0[i])) * ring[(size_t) ((ip + i - half + 1) & mask)];
        return acc;
    }
    static int tableFor (float rate) noexcept { return rate <= 1.07f ? 0 : detail::jlimit (0, tables - 1, (int) std::ceil (6.0f * std::log2 (rate) - 0.01f)); }

private:
    static double bessel (double x) noexcept { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    std::vector<float> h;
};

// ---- shifter -----------------------------------------------------------------------------------
/** One shifted copy of the voice, read from the input rings. It is a read pointer that runs at the wanted speed:
      - Tuning (up to about a semitone): the voice is read continuously, slightly faster or slower. When the pointer
        has drifted half a period it crossfades to the matching point one period away. Nothing else touches the
        sound, so breath and consonants stay intact.
      - Transpose / formant: once per output period the pointer is re-placed on the next glottal period, so pitch
        (how often) and formants (reading speed) are independent.
    Both are the same code: the re-placing distance T (1 - speed / ratio) is zero in the first case.
      - Causal (monitoring): tuning only, a few samples behind the input. The pointer runs at the wanted speed and,
        when it catches up with the input or falls a period behind, crosses over to the same point of the
        previous / next period. Every comparison uses samples that already exist. */
class Shifter
{
public:
    /** What the shifter should do at one moment of the input. */
    struct Plan { double time = -1.0e9, period = 240.0; float follow = 0.0f, extra = 0.0f, formant = 0.0f, amp = 1.0f; bool voiced = false; };

    void prepare (double sampleRate, const SincReader& reader, const float* ring, int ringMask) noexcept
    {
        sr = sampleRate; sinc = &reader; ring0 = ring; mask = ringMask;
        restPeriod = 0.005 * sr;
    }

    void setCausal (bool shouldBeCausal) noexcept { causal = shouldBeCausal; }

    void restart (int64_t firstOutput) noexcept
    {
        fading = false;
        plans.fill ({});
        planHead = 0; planRead = 0;
        now = {};
        now.period = restPeriod;
        const auto x = (double) firstOutput;
        posA = posB = x - 1.0; segStart = x - 1.0; segLen = 1.0e-3; reachA = reachB = 1.0; gainA = gainB = 1.0f;
        speed = 1.0; table = 0; wasVoiced = false;
        inPower = outPower = 0.0; levelGain = 1.0f;
    }

    const Plan& latest() const noexcept { return plans[(size_t) planHead]; }
    void push (Plan p) noexcept
    {
        p.time = detail::jmax (p.time, latest().time + 1.0);
        if (! p.voiced)
        {
            p.follow = latest().follow * 0.6f;       // glide back to the original speed
            if (std::abs (p.follow) < 1.0e-4f) p.follow = 0.0f;
            p.period = restPeriod;
        }
        planHead = (planHead + 1) % (int) plans.size();
        plans[(size_t) planHead] = p;
    }

    /** Moves the read pointers to output sample x; `samplesSoFar` input samples exist. */
    void advance (int64_t x, int64_t samplesSoFar) noexcept
    {
        available = samplesSoFar;
        readPlan ((double) x);
        if (causal) { advanceCausal ((double) x); return; }
        const auto shapeFormant = now.voiced ? now.formant : 0.0f;
        speed = (double) std::exp2 (now.follow + shapeFormant);
        if ((double) x >= segStart + segLen) nextSegment ((double) x);
        else { posA += lastSpeed; posB += lastSpeed; }
        if (! now.voiced || (std::abs (now.follow) < 2.0e-4f && std::abs (now.extra) < 1.0e-4f && std::abs (now.formant) < 1.0e-4f))
        {
            // nothing to shift: drift back onto the untouched signal, then stay exactly on it
            const auto lag = (double) x - posB;
            if (std::abs (lag) < 0.005)
            {
                posA = std::abs (posA + lag - (double) x) < 1.0e-6 ? (double) x : posA + lag;
                posB = (double) x;
                speed = 1.0;
            }
            else speed += detail::jlimit (-1.0, 1.0, lag) * (now.voiced ? 0.0008 : 0.01);
        }
        lastSpeed = speed;
    }

    float render (const float* ring, int64_t x) const noexcept
    {
        if (posA == posB && reachB >= segLen && reachA >= segLen) return sinc->read (ring, mask, posA, table) * now.amp;
        const auto u = (double) x - segStart, v = segLen - u;
        const auto wa = u >= reachA ? 0.0 : 0.5 + 0.5 * std::cos (detail::pi * u / reachA);
        const auto wb = v >= reachB ? 0.0 : 0.5 + 0.5 * std::cos (detail::pi * v / reachB);
        float y = 0.0f;
        if (wa > 0.0) y += (float) wa * gainA * sinc->read (ring, mask, posA, table);
        if (wb > 0.0) y += (float) wb * gainB * sinc->read (ring, mask, posB, table);
        return y * now.amp;
    }

    /** Transposing changes the number of pulses per second; keep the loudness of the input. */
    void balance (float dry, float wet) noexcept
    {
        const auto k = 1.0 / (0.05 * sr);
        inPower += ((double) dry * dry - inPower) * k;
        outPower += ((double) wet * wet - outPower) * k;
        const bool active = now.voiced && (std::abs (now.extra) > 1.0e-3f || std::abs (now.formant) > 1.0e-3f) && inPower > 1.0e-7;
        const auto want = active ? (float) std::sqrt (detail::jlimit (0.3, 3.0, inPower / (outPower + 1.0e-12))) : 1.0f;
        levelGain += (want - levelGain) * (float) k;
    }

    float gain() const noexcept { return levelGain; }
    bool voicedNow() const noexcept { return now.voiced; }

private:
    /** Interpolated plan for output sample x (kept in `now`). */
    void readPlan (double x) noexcept
    {
        const auto count = (int) plans.size();
        while (planRead != planHead && plans[(size_t) ((planRead + 1) % count)].time <= x) planRead = (planRead + 1) % count;
        const auto& a = plans[(size_t) planRead];
        now = a;
        if (planRead == planHead) return;
        const auto& b = plans[(size_t) ((planRead + 1) % count)];
        if (a.voiced != b.voiced) { if (x > 0.5 * (a.time + b.time)) now = b; return; }
        const auto t = (float) detail::jlimit (0.0, 1.0, (x - a.time) / (b.time - a.time));
        now.follow += t * (b.follow - a.follow);
        now.extra += t * (b.extra - a.extra);
        now.formant += t * (b.formant - a.formant);
        now.amp += t * (b.amp - a.amp);
        now.period += (double) t * (b.period - a.period);
    }

    void advanceCausal (double x) noexcept
    {
        const auto newest = (double) (available - SincReader::half - 2);
        posA += lastSpeed; posB += lastSpeed;
        if (fading && x >= segStart + segLen) { fading = false; posA = posB; gainA = 1.0f; }
        const bool tuned = now.voiced && std::abs (now.follow) >= 2.0e-4f;
        speed = tuned ? (double) std::exp2 (now.follow) : 1.0;
        const auto lag = x - posB;
        if (! fading)
        {
            posA = posB; segStart = x; segLen = 1.0; reachA = reachB = 1.0;       // one reader
            table = SincReader::tableFor ((float) speed);
            const auto T = now.period;
            if (! now.voiced && std::abs (lag) > 0.005) fadeTo (x, x, restPeriod);
            else if (now.voiced)
            {
                // while the fade runs the old reader still moves ahead
                const auto run = detail::jmax (0.0, speed - 1.0) * T;
                double jump = 0.0;
                if (posB + run + 1.0 >= newest && speed > 1.0) jump = -T;
                else if (lag > 1.08 * T && posB + T + run + 1.0 < newest) jump = T;
                if (jump != 0.0)
                {
                    // both windows end in the past
                    const auto back = 0.5 * T + 0.08 * T + 6.0;
                    fadeTo (x, posB + jump + bestMatch (posB - back, posB + jump - back, T, newest), T);
                }
            }
        }
        if (! tuned && ! fading)
        {
            // nothing to shift: drift back onto the untouched signal, then stay exactly on it
            const auto now0 = x - posB;
            if (std::abs (now0) < 0.005) posA = posB = x;
            else speed = 1.0 + detail::jlimit (-1.0, 1.0, now0) * 0.0008;
        }
        lastSpeed = speed;
    }

    void fadeTo (double x, double position, double length) noexcept
    {
        posB = position; segStart = x; segLen = length; reachA = reachB = length; gainA = gainB = 1.0f; fading = true;
    }

    void nextSegment (double x) noexcept
    {
        const auto late = x - (segStart + segLen);          // sub-sample remainder
        posA = posB + lastSpeed;                              // the incoming reader becomes the current one
        const bool fullWindow = reachB >= segLen;
        reachA = reachB; gainA = gainB;
        segStart = x - late;
        table = SincReader::tableFor ((float) speed);

        const auto T = now.period, ratio = (double) std::exp2 (now.follow + now.extra);
        const auto newest = (double) (available - SincReader::half - 2);
        const bool psola = now.voiced && (std::abs (now.extra) > 1.0e-3f || std::abs (now.formant) > 1.0e-3f);
        segLen = now.voiced ? detail::jmax (8.0, T / ratio) : restPeriod;
        reachB = segLen; gainB = 1.0f;
        if (fullWindow && ! psola) reachA = segLen;          // both fades span the whole segment: they add up to exactly 1
        if (! wasVoiced && ! now.voiced) { posB = posA; wasVoiced = false; return; }

        // where the current reader would be at the end of the segment, and where the next period is
        const auto here = posA - speed * late;                // position at segStart
        auto arrive = psola ? here + T : here + speed * segLen;
        const auto end = segStart + segLen;
        double jump = 0.0;
        if (now.voiced)
        {
            const auto off = (end - arrive) / T;
            if (std::abs (off) > 0.55) jump = std::round (off) * T;
            while (arrive + jump > newest) jump -= T;
        }
        if (psola && ! wasVoiced) arrive += glottalOffset (arrive + jump, T, newest);
        if (now.voiced && (psola || jump != 0.0) && wasVoiced)
        {
            const auto centre = psola ? here : arrive;
            arrive = arrive + jump + bestMatch (centre, arrive + jump, T, newest);
            if (psola) arrive += detail::jlimit (-0.002 * T, 0.002 * T, 0.05 * glottalOffset (arrive, T, newest));
            jump = 0.0;
        }
        posB = arrive + jump - speed * segLen + speed * late;
        if (psola)
        {
            // one glottal pulse per output period: the window never reaches the neighbouring pulse
            const auto reach = T / (double) speed;
            reachB = detail::jmax (0.6 * segLen, detail::jmin (segLen, reach));
        }
        wasVoiced = now.voiced;
    }

    /** Small shift around `there` that makes one period look most like the one around `from`. */
    double bestMatch (double from, double there, double T, double newest) const noexcept
    {
        const auto* b = ring0;
        const auto step = detail::jmax (1, (int) (sr / 48000.0 + 0.5));      // coarse search at high sample rates
        const auto range = detail::jmax (2, (int) (0.08 * T)), len = (int) T;
        const auto a0 = (int64_t) std::floor (from) - len / 2;
        const auto fr = from - std::floor (from);
        const auto b0 = (int64_t) std::floor (there - fr + 0.5) - len / 2;
        if ((double) (b0 + len + range + 2) > newest || (double) (a0 + len) > newest) return 0.0;
        float best = -2.0f; int at = 0;
        auto corr = [&] (int s)
        {
            float xy = 0.0f, e = 1.0e-12f;
            for (int i = 0; i < len; i += step)
            {
                const auto u = b[(size_t) ((a0 + i) & mask)], v = b[(size_t) ((b0 + s + i) & mask)];
                xy += u * v; e += u * u + v * v;
            }
            return 2.0f * xy / e;
        };
        for (int s = -range; s <= range; s += step) { const auto c = corr (s); if (c > best) { best = c; at = s; } }
        if (step > 1)
            for (int s = at - step + 1, last = at + step; s < last; ++s) { const auto c = corr (s); if (c > best) { best = c; at = s; } }
        if (best < 0.3f) return 0.0;
        const auto y0 = corr (at - 1), y2 = corr (at + 1), den = y0 - 2.0f * best + y2;
        const auto frac = den < -1.0e-9f ? detail::jlimit (-0.5f, 0.5f, 0.5f * (y0 - y2) / den) : 0.0f;
        return (double) (b0 + at + len / 2) + fr + (double) frac - there;
    }

    /** Distance from `p` to the strongest point (glottal pulse) of the period around it. */
    double glottalOffset (double p, double T, double newest) const noexcept
    {
        const auto* b = ring0;
        const auto h = (int) (0.5 * T), w = detail::jmax (2, (int) (0.0004 * sr));
        const auto c = (int64_t) std::floor (p);
        if ((double) (c + h + w) > newest) return 0.0;
        float acc = 0.0f, best = -1.0f; int at = 0;
        for (int i = -h - w; i <= h + w; ++i)
        {
            const auto v = b[(size_t) ((c + i) & mask)], o = b[(size_t) ((c + i - 2 * w - 1) & mask)];
            acc += v * v;
            if (i - 2 * w - 1 >= -h - w) acc -= o * o;
            if (i >= -h + w && acc > best) { best = acc; at = i - w; }
        }
        return at;
    }

    double sr = 48000.0, restPeriod = 240.0;
    const SincReader* sinc = nullptr;
    const float* ring0 = nullptr;   // the match is made on the first channel, for all channels
    int mask = 0;
    int64_t available = 0;

    std::array<Plan, 64> plans {};
    int planHead = 0, planRead = 0;
    Plan now;

    double posA = 0.0, posB = 0.0, segStart = 0.0, segLen = 1.0, reachA = 1.0, reachB = 1.0, speed = 1.0, lastSpeed = 1.0;
    float gainA = 1.0f, gainB = 1.0f, levelGain = 1.0f;
    int table = 0;
    bool wasVoiced = false, causal = false, fading = false;
    double inPower = 0.0, outPower = 0.0;
};

// ---- engine ------------------------------------------------------------------------------------
/** Replaces the automatic correction by edits made on a recorded take (Note Editor). */
struct EditSource
{
    virtual ~EditSource() = default;
    /** Called for every estimate, on the audio thread. `sample` counts input samples since reset().
        `follow`: tuning that is read as speed; `extra`: transposition with formants kept (both in semitones). */
    virtual void edit (double sample, bool voiced, float midi, float& follow, float& extra) noexcept = 0;
};

/** Detector + controller + shifter. Mono analysis; every channel is read from the same positions (keeps the
    stereo image). Harmony voices read the same input a few milliseconds later. */
class TuneEngine
{
public:
    static constexpr int maxChannels = 2;

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = detail::jlimit (1, maxChannels, numChannels);
        needsWindows = false; currentLive = settings.liveMode;
        needsWindows = currentLive && transposes();
        detector.prepare (sr);
        sinc.prepare();
        const auto tmaxAlloc = (int) std::ceil (sr / lowestDetectableHz) + 8;
        size = detail::nextPowerOfTwo (tmaxAlloc * 6 + 256);
        for (auto& b : in) b.assign ((size_t) size, 0.0f);
        main.prepare (sr, sinc, in[0].data(), size - 1);
        for (auto& h : harmonies) h.shifter.prepare (sr, sinc, in[0].data(), size - 1);
        smoothing = (float) (1.0 - std::exp (-1.0 / (0.006 * sr)));
        controller.prepare (0.0025);
        controller.held = &held;
        held.fill (false);
        configure();
        reset();
    }

    void reset()
    {
        for (auto& b : in) std::fill (b.begin(), b.end(), 0.0f);
        detector.reset();
        controller.reset();
        keyDetector.reset();
        n = 0;
        restart();
        lastHz = 0.0f; unvoicedFor = 1.0f; leapFor = 0; lastMidi = kNoPitch; slope = 0.0f; rnd = 0x2468acfu;
    }

    int getLatency() const noexcept { return latency; }
    int getInputType() const noexcept { return currentType; }
    int64_t samplesProcessed() const noexcept { return n; }

    Settings settings;
    EditSource* edits = nullptr;   // when set, the controller does not correct
    std::array<bool, 128> held {};
    PitchDetector detector;
    KeyDetector keyDetector;
    Controller controller;

    /** Display frames for the UI (lock-free single producer / single consumer). */
    static constexpr int fifoSize = 1024;
    detail::Fifo fifo { fifoSize };
    std::array<DisplayFrame, fifoSize> fifoData;

    void process (float* const* io, int numCh, int numSamples, float mixStart, float mixEnd) noexcept
    {
        numCh = detail::jmin (numCh, channels);
        detector.setTracking (settings.tracking);
        if (settings.inputType != currentType || settings.liveMode != currentLive) { needsWindows = false; configure(); restart(); }
        if (currentLive && ! needsWindows && transposes()) { needsWindows = true; configure(); restart(); }   // stays so until Live is switched again
        const auto mask = size - 1;

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                in[(size_t) c][(size_t) (n & mask)] = io[c][i];
                mono += io[c][i];
            }
            ++n;
            if (detector.push (mono / (float) numCh)) newEstimate();

            const auto x = n - 1 - latency;
            main.advance (x, n);
            const auto mix = mixStart + (mixEnd - mixStart) * (float) i / (float) numSamples;
            for (int c = 0; c < numCh; ++c)
            {
                const auto dry = in[(size_t) c][(size_t) (x & mask)];
                const auto wet = main.render (in[(size_t) c].data(), x);
                if (c == 0) main.balance (dry, wet);
                io[c][i] = wet * main.gain() * mix + dry * (1.0f - mix);
            }
            for (int k = 0; k < maxHarmonies; ++k) addHarmony (k, io, numCh, i, x);
        }
    }

private:
    struct Harmony
    {
        Shifter shifter;
        float level = 0.0f, detune = 0.0f, offset = 0.0f;
        bool sounding = false;
        std::array<float, maxChannels> gain {};
        bool running = false;
    };

    void addHarmony (int k, float* const* io, int numCh, int i, int64_t mainX) noexcept
    {
        auto& h = harmonies[(size_t) k];
        const auto& s = settings.harmony[(size_t) k];
        const bool on = s.interval > 0;
        // a singer never comes in on the same millisecond: 13 and 21 ms behind the lead
        const auto x = mainX - (int64_t) ((k == 0 ? 0.013 : 0.021) * sr) - harmonyWait;
        if (on && ! h.running) { h.shifter.restart (x); h.gain.fill (0.0f); h.level = 0.0f; h.running = true; }
        if (! h.running) return;
        h.shifter.advance (x, n);
        // softer consonants than the lead, so that they do not flam
        h.level += ((h.shifter.voicedNow() ? 1.0f : 0.35f) - h.level) * smoothing;
        const auto mask = size - 1;
        bool audible = on;
        for (int c = 0; c < numCh; ++c)
        {
            const auto pan = numCh < 2 ? 1.0f : std::sqrt (detail::jlimit (0.0f, 2.0f, c == 0 ? 1.0f - s.pan : 1.0f + s.pan));
            auto& g = h.gain[(size_t) c];
            g += ((on ? s.gain * pan : 0.0f) - g) * smoothing;
            audible = audible || g > 1.0e-5f;
            const auto wet = h.shifter.render (in[(size_t) c].data(), x);
            if (c == 0) h.shifter.balance (in[0][(size_t) (x & mask)], wet);
            io[c][i] += wet * h.shifter.gain() * h.level * g;
        }
        h.running = audible;
    }

    /** Settings that place whole glottal periods, which takes some look-ahead: transposition, formants, far-away targets. */
    bool transposes() const noexcept
    {
        if (edits != nullptr || settings.midiMode != 0 || settings.transpose != 0.0f || settings.formantSemis != 0.0f || settings.throat != 1.0f
            || std::abs (settings.fineCents) > 50.0f) return true;
        const auto mask = scaleMaskAbsolute (settings.scale, settings.key, settings.customMask);
        if (mask == 0) return false;
        int gap = 0;                                                             // widest hole of the scale, in semitones
        for (int i = 0, since = 0; i < 24; ++i) { ++since; if ((mask >> (i % 12)) & 1) { if (i >= 12 || since < 12) gap = detail::jmax (gap, since); since = 0; } }
        return gap > 4;
    }

    bool causalLive() const noexcept { return currentLive && ! needsWindows; }

    /** Voice type and latency mode decide the detection range and the latency. No allocation. */
    void configure() noexcept
    {
        currentType = detail::jlimit (0, (int) inputTypes.size() - 1, settings.inputType);
        settings.inputType = currentType;
        currentLive = settings.liveMode;
        const auto& t = inputTypes[(size_t) currentType];
        detector.setRange (t.fmin, t.fmax);
        detector.setLookahead (currentLive ? 0 : 3);
        const auto tmax = (int) std::ceil (sr / t.fmin);
        main.setCausal (causalLive());
        harmonyWait = causalLive() ? (int) std::ceil (0.62 * tmax) : 0;          // they place whole periods
        latency = causalLive() ? SincReader::half + 8 : currentLive ? (int) std::ceil (0.62 * tmax) + SincReader::half + 8 : 2 * tmax;
    }

    void restart() noexcept
    {
        main.restart (n - latency);
        for (auto& h : harmonies) { h.running = false; h.detune = 0.0f; }
    }

    void newEstimate() noexcept
    {
        const auto& e = detector.estimate;
        // short dropouts inside a note and its fading end keep the last pitch
        bool v = e.voiced;
        if (v)
        {
            // a jump of more than a fifth inside a note has to be confirmed by the next estimates
            const bool leap = unvoicedFor < 0.03f && lastHz > 0.0f && std::abs (std::log2 (e.hz / lastHz)) > 0.6f;
            if (! leap || ++leapFor > 3) { lastHz = e.hz; leapFor = 0; }
            unvoicedFor = 0.0f;
        }
        else if ((unvoicedFor += 0.0025f) < 0.03f && lastHz > 0.0f) v = true;
        keyDetector.push (e.voiced, e.voiced ? hzToMidi (e.hz, settings.a4) : kNoPitch, 0.0025f);

        Shifter::Plan p;
        p.time = e.time;
        p.voiced = v;
        p.formant = std::log2 (std::exp2 (settings.formantSemis / 12.0f) / detail::jmax (0.3f, settings.throat));
        if (edits != nullptr)
        {
            float follow = 0.0f, extra = 0.0f;
            edits->edit (e.time, v, v ? hzToMidi (lastHz, settings.a4) : kNoPitch, follow, extra);
            if (v)
            {
                p.follow = (settings.formantPreserve ? follow : follow + extra) / 12.0f;
                p.extra = settings.formantPreserve ? extra / 12.0f : 0.0f;
                p.period = sr / lastHz;
            }
            main.push (p);
            return;
        }

        auto hz = lastHz;
        if (causalLive())
        {
            // the estimate describes the voice some milliseconds ago: carry its movement on to the present
            const auto midi = v ? hzToMidi (lastHz, 440.0f) : kNoPitch;
            const auto step = v && lastMidi != kNoPitch ? midi - lastMidi : 0.0f;
            slope = std::abs (step) < 1.0f ? slope + (step - slope) * 0.5f : 0.0f;
            lastMidi = midi;
            const auto ahead = (float) (((double) n - e.time) / (0.0025 * sr));
            if (v) hz *= std::exp2 (detail::jlimit (-0.6f, 0.6f, 0.7f * slope * ahead) / 12.0f);
            if (! v) slope = 0.0f;
            p.time = (double) n;
        }
        controller.update (settings, v, v ? hz : 0.0f);
        const auto total = controller.shiftSemis / 12.0f;
        if (v)
        {
            // tuning moves the formants by an inaudible few percent; anything larger keeps them in place
            const auto most = settings.classic ? 1.6f / 12.0f : 1.0f / 12.0f;
            p.follow = causalLive() || ! settings.formantPreserve ? total : detail::jlimit (-most, most, controller.correction / 12.0f);
            p.extra = total - p.follow;
            p.period = sr / lastHz;
            p.amp = controller.amp;
        }
        main.push (p);

        auto frame = controller.frame;
        for (int k = 0; k < maxHarmonies; ++k)
        {
            auto& h = harmonies[(size_t) k];
            const auto interval = settings.harmony[(size_t) k].interval;
            if (interval <= 0) continue;
            h.detune += (nextRandom() * 2.0f - 1.0f) * 0.012f - h.detune * 0.01f;       // slow drift of a few cents, like a second take
            auto q = p;
            if (v)
            {
                // slides to the next chord note in about 20 ms instead of jumping
                const auto want = controller.harmonyOffset (settings, interval);
                h.offset = h.sounding ? h.offset + (want - h.offset) * 0.12f : want;
                q.follow = detail::jlimit (-1.0f / 12.0f, 1.0f / 12.0f, controller.correction / 12.0f);
                q.extra = total - q.follow + (h.offset + h.detune) / 12.0f;
                q.formant += (k == 0 ? -0.035f : 0.03f);                                // another throat
                frame.harmony[(size_t) k] = frame.outMidi + h.offset;
            }
            h.sounding = v;
            h.shifter.push (q);
        }
        pushDisplay (frame);
    }

    float nextRandom() noexcept { rnd = rnd * 1664525u + 1013904223u; return (float) (rnd >> 8) / 16777216.0f; }

    void pushDisplay (const DisplayFrame& f) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) fifoData[(size_t) s1] = f;
        else if (n2 > 0) fifoData[(size_t) s2] = f;
        fifo.finishedWrite (n1 + n2);
    }

    double sr = 48000.0;
    int channels = 2, size = 0, latency = 1200, harmonyWait = 0, currentType = 1;
    bool currentLive = false, needsWindows = false;
    int64_t n = 0;
    std::array<std::vector<float>, maxChannels> in;
    SincReader sinc;
    Shifter main;
    std::array<Harmony, maxHarmonies> harmonies;
    float smoothing = 0.01f, lastHz = 0.0f, unvoicedFor = 1.0f, lastMidi = kNoPitch, slope = 0.0f;
    int leapFor = 0;
    uint32_t rnd = 0x2468acfu;
};
} // namespace xaza::voice
