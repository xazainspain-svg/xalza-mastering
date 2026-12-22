// XAZA NOTE EDITOR (catalogue 062): pitch engine (capture along the host timeline + per-frame edits in graph mode).
// Ported from the XAZA TUNE engine of the XAZA mastering collection (same owner, own code), without JUCE.
//   PitchDetector  - YIN on a decimated copy + sub-sample refinement at full rate.
//   Controller     - scale / MIDI / graph targets, retune speed, humanize, flex, vibrato, transpose.
//   TuneEngine     - pitch-synchronous overlap-add (PSOLA) shifter with formant control,
//                    fixed latency = 2 x the longest period of the selected input type.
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

namespace xaza::ned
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
/** YIN (cumulative mean normalised difference) on a ~11 kHz decimated signal for robustness and
    speed, then the period is refined on the full-rate signal around that estimate (parabolic
    interpolation), giving sub-cent accuracy on steady tones. Octave errors are suppressed by
    preferring the previous period when it is (almost) as periodic as the new candidate. */
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = detail::jmax (1, (int) (sr / 11000.0));
        srd = sr / decim;
        const auto tauMaxD = (int) std::ceil (srd / lowestDetectableHz) + 4;
        dsize = detail::nextPowerOfTwo (tauMaxD * 2 + 64);
        dbuf.assign ((size_t) dsize, 0.0f);
        diff.assign ((size_t) tauMaxD + 8, 0.0f);
        fsize = detail::nextPowerOfTwo ((tauMaxD * 2 + 64) * decim);
        fbuf.assign ((size_t) fsize, 0.0f);
        aa1.lowPass (sr, detail::jmin (0.42 * srd, 4200.0), 0.5412);
        aa2.lowPass (sr, detail::jmin (0.42 * srd, 4200.0), 1.3066);
        hp.highPass (sr, 25.0, 0.7071);
        hopD = detail::jmax (8, (int) std::round (0.0025 * srd));
        setRange (80.0f, 1000.0f);
        reset();
    }

    void reset()
    {
        std::fill (dbuf.begin(), dbuf.end(), 0.0f);
        std::fill (fbuf.begin(), fbuf.end(), 0.0f);
        aa1.reset(); aa2.reset(); hp.reset();
        dpos = fpos = 0; phase = 0; hopCount = 0;
        hz = 0.0f; voiced = false; confidence = 0.0f; prevTau = 0.0f;
        hist[0] = hist[1] = hist[2] = 0.0f;
        energy = 0.0f;
    }

    void setRange (float fminHz, float fmaxHz) noexcept
    {
        fmin = detail::jmax (lowestDetectableHz, fminHz);
        fmax = fmaxHz;
        tauMaxD = detail::jmin ((int) diff.size() - 4, (int) std::ceil (srd / fmin) + 2);
        tauMinD = detail::jmax (2, (int) std::floor (srd / fmax) - 1);
        window = tauMaxD;
    }

    /** 0 = strict (only very periodic input is corrected) .. 1 = relaxed. */
    void setTracking (float relaxed01) noexcept { threshold = 0.06f + 0.24f * detail::jlimit (0.0f, 1.0f, relaxed01); }

    /** Push one sample. Returns true when a new estimate is available (every ~2.5 ms). */
    bool push (float x) noexcept
    {
        const auto y = aa2.process (aa1.process (hp.process (x)));
        fbuf[(size_t) (fpos++ & (fsize - 1))] = y;
        energy += (y * y - energy) * 0.002f;
        if (++phase < decim) return false;
        phase = 0;
        dbuf[(size_t) (dpos++ & (dsize - 1))] = y;
        if (++hopCount < hopD) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    float hz = 0.0f, confidence = 0.0f;
    bool voiced = false;
    /** Samples between the newest input and the centre of the analysed window. */
    int analysisDelay() const noexcept { return (window + tauMaxD) * decim / 2; }
    double getSampleRate() const noexcept { return sr; }

private:
    float d (int i) const noexcept { return dbuf[(size_t) ((dpos + i) & (dsize - 1))]; }          // i < 0: past
    float f (int64_t i) const noexcept { return fbuf[(size_t) ((fpos + i) & (fsize - 1))]; }

    void analyse() noexcept
    {
        const auto total = window + tauMaxD;
        const auto start = -total;
        // energy gate (about -60 dBFS RMS)
        if (energy < 1.0e-6f) { setUnvoiced(); return; }

        diff[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMaxD; ++tau)
        {
            float acc = 0.0f;
            for (int j = 0; j < window; ++j)
            {
                const auto dd = d (start + j) - d (start + j + tau);
                acc += dd * dd;
            }
            running += acc;
            diff[(size_t) tau] = running > 0.0f ? acc * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = tauMinD; tau <= tauMaxD; ++tau)
            if (diff[(size_t) tau] < threshold)
            {
                while (tau + 1 <= tauMaxD && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        if (best < 0)
        {
            float mn = 1.0e9f;
            for (int tau = tauMinD; tau <= tauMaxD; ++tau)
                if (diff[(size_t) tau] < mn) { mn = diff[(size_t) tau]; best = tau; }
            if (mn > threshold * 1.6f) { setUnvoiced(); return; }
        }

        // octave guard: stay on the previous period if it is nearly as good
        if (voiced && prevTau > 0.0f)
        {
            const auto pt = (int) std::round (prevTau);
            const auto ratio = (float) best / prevTau;
            // only guard against sudden sub-octave jumps; a valid shorter period always wins
            const bool octave = std::abs (ratio - 2.0f) < 0.08f;
            if (octave && pt >= tauMinD && pt <= tauMaxD - 1)
            {
                int t = pt;
                while (t > tauMinD && diff[(size_t) t - 1] < diff[(size_t) t]) --t;
                while (t < tauMaxD && diff[(size_t) t + 1] < diff[(size_t) t]) ++t;
                if (diff[(size_t) t] < diff[(size_t) best] + 0.1f) best = t;
            }
        }
        if (best <= 1 || best >= tauMaxD) { setUnvoiced(); return; }

        // parabolic interpolation on the decimated CMNDF
        const auto y0 = diff[(size_t) best - 1], y1 = diff[(size_t) best], y2 = diff[(size_t) best + 1];
        const auto den = y0 - 2.0f * y1 + y2;
        const auto tauD = (float) best + (std::abs (den) > 1.0e-9f ? 0.5f * (y0 - y2) / den : 0.0f);
        confidence = detail::jlimit (0.0f, 1.0f, 1.0f - y1);

        // refine at full rate
        auto tauF = tauD * (float) decim;
        if (decim > 1)
        {
            const auto wF = window * decim;
            const auto lo = detail::jmax (2, (int) std::floor (tauF) - decim - 1);
            const auto hi = (int) std::ceil (tauF) + decim + 1;
            const auto fstart = -(int64_t) (wF + hi + 1);
            float bestV = 1.0e30f, vm = 0, vp = 0;
            int bt = -1;
            float prev = 0.0f, cur = 0.0f;
            for (int t = lo; t <= hi; ++t)
            {
                float acc = 0.0f;
                for (int j = 0; j < wF; ++j)
                {
                    const auto dd = f (fstart + j) - f (fstart + j + t);
                    acc += dd * dd;
                }
                if (acc < bestV) { bestV = acc; bt = t; vm = prev; }
                if (t == bt + 1) vp = acc;
                prev = acc;
                cur = acc;
            }
            (void) cur;
            if (bt > lo && bt < hi)
            {
                const auto dn = vm - 2.0f * bestV + vp;
                tauF = (float) bt + (std::abs (dn) > 1.0e-12f ? 0.5f * (vm - vp) / dn : 0.0f);
            }
        }

        const auto newHz = (float) (sr / tauF);
        if (newHz < fmin * 0.97f || newHz > fmax * 1.03f) { setUnvoiced(); return; }
        prevTau = tauD;

        // median of 3 (in the log domain) once voiced
        hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = std::log2 (newHz);
        if (voicedRun >= 2)
        {
            const auto a = hist[0], b = hist[1], c = hist[2];
            const auto med = std::max (std::min (a, b), std::min (std::max (a, b), c));
            // only use the median against outliers (> 30 cents); keep full resolution otherwise
            hz = std::abs (c - med) > 0.025f ? std::exp2 (med) : newHz;
        }
        else
            hz = newHz;
        ++voicedRun;
        voiced = true;
    }

    void setUnvoiced() noexcept { voiced = false; voicedRun = 0; confidence = 0.0f; prevTau = 0.0f; }

    double sr = 48000.0, srd = 12000.0;
    int decim = 4, dsize = 0, fsize = 0, hopD = 30, phase = 0, hopCount = 0;
    int tauMaxD = 150, tauMinD = 8, window = 150, voicedRun = 0;
    int64_t dpos = 0, fpos = 0;
    float fmin = 80.0f, fmax = 1000.0f, threshold = 0.15f, prevTau = 0.0f, energy = 0.0f;
    float hist[3] {};
    std::vector<float> dbuf, fbuf, diff;
    Biquad aa1, aa2, hp;
};

// ---- graph (offline-style) track ---------------------------------------------------------------
/** Pitch captured along the host timeline at 100 frames/s, plus the user's per-frame shift.
    Written by the audio thread (capture), edited by the UI; plain atomics, no locks. */
class GraphTrack
{
public:
    static constexpr int framesPerSecond = 100;
    static constexpr int capacity = framesPerSecond * 60 * 20;   // 20 minutes

    GraphTrack() : det (new std::atomic<float>[capacity]), shift (new std::atomic<float>[capacity]) { clearAll(); }

    void clearAll() noexcept
    {
        for (int i = 0; i < capacity; ++i) { det[i].store (kNoPitch); shift[i].store (0.0f); }
        used.store (0);
    }
    void clearEdits() noexcept { for (int i = 0; i < capacity; ++i) shift[i].store (0.0f); }

    static int frameOf (double seconds) noexcept { return (int) std::floor (seconds * framesPerSecond); }
    bool valid (int f) const noexcept { return f >= 0 && f < capacity; }

    void capture (int f, float midi) noexcept
    {
        if (! valid (f)) return;
        det[f].store (midi, std::memory_order_relaxed);
        if (f + 1 > used.load (std::memory_order_relaxed)) used.store (f + 1, std::memory_order_relaxed);
    }
    float detected (int f) const noexcept { return valid (f) ? det[f].load (std::memory_order_relaxed) : kNoPitch; }
    float edit (int f) const noexcept     { return valid (f) ? shift[f].load (std::memory_order_relaxed) : 0.0f; }
    void setEdit (int f, float semis) noexcept { if (valid (f)) shift[f].store (semis, std::memory_order_relaxed); }
    int numFrames() const noexcept { return used.load (std::memory_order_relaxed); }

    std::vector<uint8_t> toBlock() const
    {
        const auto n = numFrames();
        std::vector<uint8_t> mb ((size_t) n * 8 + 4, 0);
        auto* p = reinterpret_cast<char*> (mb.data());
        std::memcpy (p, &n, 4);
        for (int i = 0; i < n; ++i)
        {
            const float a = det[i].load(), b = shift[i].load();
            std::memcpy (p + 4 + i * 8, &a, 4);
            std::memcpy (p + 8 + i * 8, &b, 4);
        }
        return mb;
    }
    void fromBlock (const void* data, size_t bytes) noexcept
    {
        clearAll();
        if (bytes < 4) return;
        int n = 0;
        std::memcpy (&n, data, 4);
        n = detail::jlimit (0, detail::jmin (capacity, (int) ((bytes - 4) / 8)), n);
        const auto* p = static_cast<const char*> (data);
        for (int i = 0; i < n; ++i)
        {
            float a, b;
            std::memcpy (&a, p + 4 + i * 8, 4);
            std::memcpy (&b, p + 8 + i * 8, 4);
            det[i].store (std::isfinite (a) ? a : kNoPitch);
            shift[i].store (std::isfinite (b) ? detail::jlimit (-36.0f, 36.0f, b) : 0.0f);
        }
        used.store (n);
    }

private:
    std::unique_ptr<std::atomic<float>[]> det, shift;
    std::atomic<int> used { 0 };
};

// ---- correction controller ---------------------------------------------------------------------
struct Settings
{
    int key = 0, scale = 0, inputType = 1, mode = 0 /*0 auto, 1 graph*/, midiMode = 0, vibShape = 0;
    uint16_t customMask = 0x0fff;
    float a4 = 440.0f, retuneMs = 20.0f, humanize = 0.0f, flex = 0.0f, tracking = 0.5f;
    float naturalVib = 1.0f, vibRate = 5.5f, vibDepthCents = 0.0f, vibDelayMs = 300.0f, vibOnsetMs = 400.0f,
          vibVariation = 0.0f, vibAmp = 0.0f;
    float transpose = 0.0f, fineCents = 0.0f, formantSemis = 0.0f, throat = 1.0f;
    bool hardTune = false, formantPreserve = true, capture = false;
    float straighten = 0.0f;
};

/** What the UI shows for one control tick. */
struct DisplayFrame
{
    float inMidi = kNoPitch, outMidi = kNoPitch, target = kNoPitch, correctionCents = 0.0f;
    bool voiced = false;
};

class Controller
{
public:
    void prepare (double hopSeconds) { dt = (float) hopSeconds; reset(); }
    void reset()
    {
        c = 0.0f; target = kNoPitch; hold = 0.0f; wasVoiced = false;
        trend1 = trend2 = 0.0f; vibPhase = 0.0f; noteTime = 0.0f; rnd = 0x1234567u; varRate = varDepth = 0.0f;
        shiftSemis = 0.0f; amp = 1.0f;
    }

    /** midi notes currently held (for MIDI target mode). */
    std::array<bool, 128>* held = nullptr;
    GraphTrack* graph = nullptr;

    float shiftSemis = 0.0f;   // total pitch shift to apply to voiced input
    float amp = 1.0f;          // created-vibrato amplitude modulation
    DisplayFrame frame;

    void update (const Settings& s, bool voiced, float hz, bool hostPlaying, double hostSeconds) noexcept
    {
        frame = {};
        const auto graphFrame = hostPlaying ? GraphTrack::frameOf (hostSeconds) : -1;
        if (! voiced || hz <= 0.0f)
        {
            if (s.capture && graph != nullptr && graphFrame >= 0) graph->capture (graphFrame, kNoPitch);   // overwrite older takes
            if (wasVoiced) { target = kNoPitch; }
            wasVoiced = false;
            shiftSemis = 0.0f;
            amp = 1.0f;
            c = 0.0f;
            return;
        }

        const auto midiIn = hzToMidi (hz, s.a4);
        if (s.capture && graph != nullptr && graphFrame >= 0) graph->capture (graphFrame, midiIn);

        // slow pitch trend (2-pole, ~3 Hz) separates natural vibrato from the melody
        const auto onset = ! wasVoiced;
        const auto kT = 1.0f - std::exp (-dt * (float) detail::twoPi * 3.0f);
        if (onset) { trend1 = trend2 = midiIn; hold = 0.0f; noteTime = 0.0f; c = 0.0f; vibPhase = 0.0f; }
        trend1 += (midiIn - trend1) * kT;
        trend2 += (trend1 - trend2) * kT;
        const auto vib = midiIn - trend2;
        const auto natural = s.hardTune ? 0.0f : (s.naturalVib - 1.0f) * vib;
        const auto shaped = midiIn + natural;      // pitch curve with natural vibrato rescaled

        float corr = 0.0f;
        bool graphEdit = false;
        if (s.mode == 1)
        {
            // graph mode: the user's edit for this frame (relative shift), nothing automatic
            // while capturing the input passes unchanged (the edits belong to the previous take)
            if (graph != nullptr && graphFrame >= 0 && ! s.capture) { corr = graph->edit (graphFrame); graphEdit = true; }
            target = kNoPitch;
            c = corr;
        }
        else
        {
            const auto t = chooseTarget (s, midiIn);
            if (t != target) { if (target != kNoPitch) noteTime = 0.0f; target = t; hold = 0.0f; }
            hold += dt;
            noteTime += dt;

            if (target != kNoPitch)
            {
                auto desired = target - shaped;
                if (! s.hardTune && s.flex > 0.0f)
                {
                    // flex: correct only when the singer is near the note; leave expressive deviations
                    const auto zone = detail::jmap (s.flex, 100.0f, 8.0f);
                    const auto devC = std::abs (desired) * 100.0f;
                    desired *= 1.0f / (1.0f + std::pow (devC / zone, 4.0f));
                }
                float tauMs = s.hardTune ? 0.0f : s.retuneMs;
                if (! s.hardTune && s.humanize > 0.0f)
                {
                    const auto sustain = detail::jlimit (0.0f, 1.0f, (hold - 0.12f) / 0.25f);
                    tauMs += s.humanize * sustain * (150.0f + 2.0f * s.retuneMs);
                }
                if (tauMs <= 0.5f) c = desired;
                else c += (desired - c) * (1.0f - std::exp (-dt * 1000.0f / tauMs));
            }
            else
                c += (0.0f - c) * 0.2f;
            corr = c;
        }

        // created vibrato
        float created = 0.0f;
        amp = 1.0f;
        if (s.vibDepthCents > 0.0f && ! graphEdit)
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
        shiftSemis = detail::jlimit (-36.0f, 36.0f, (s.mode == 1 ? corr : natural + corr) + created + transpose);
        wasVoiced = true;

        frame.voiced = true;
        frame.inMidi = midiIn;
        frame.outMidi = midiIn + shiftSemis;
        frame.target = target;
        frame.correctionCents = (shiftSemis - transpose) * 100.0f;
    }

private:
    float chooseTarget (const Settings& s, float midi) const noexcept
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
                        // hysteresis toward the current target
                        const auto dd = (float) n == target ? d - 0.15f : d;
                        if (dd < bd) { bd = dd; best = (float) n; }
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
            auto d = std::abs ((float) n - midi);
            if (! s.hardTune && (float) n == target) d -= 0.12f;   // note hysteresis
            if (d < bd) { bd = d; best = (float) n; }
        }
        return best;
    }

    float nextRandom() noexcept { rnd = rnd * 1664525u + 1013904223u; return (float) (rnd >> 8) / 16777216.0f; }

    float dt = 0.0025f, c = 0.0f, target = kNoPitch, hold = 0.0f, trend1 = 0.0f, trend2 = 0.0f;
    float vibPhase = 0.0f, noteTime = 0.0f, varRate = 0.0f, varDepth = 0.0f;
    uint32_t rnd = 0x1234567u;
    bool wasVoiced = false;
};

// ---- engine ------------------------------------------------------------------------------------
/** Detector + controller + PSOLA shifter. Mono analysis, all channels shifted with the same
    pitch marks (keeps the stereo image coherent). Fixed latency = 2 * Tmax. */
class TuneEngine
{
public:
    static constexpr int maxChannels = 2;

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = detail::jlimit (1, maxChannels, numChannels);
        detector.prepare (sr);
        const auto tmaxAlloc = (int) std::ceil (sr / lowestDetectableHz) + 8;
        size = detail::nextPowerOfTwo (tmaxAlloc * 6 + 16);
        for (int c = 0; c < maxChannels; ++c)
        {
            in[(size_t) c].assign ((size_t) size, 0.0f);
            acc[(size_t) c].assign ((size_t) size, 0.0f);
        }
        controller.prepare (0.0025);
        controller.graph = &graph;
        controller.held = &held;
        held.fill (false);
        configure (settings.inputType);
        reset();
    }

    /** Input type decides detection range and latency. Safe on the audio thread (no allocation). */
    void configure (int inputType)
    {
        currentType = detail::jlimit (0, (int) inputTypes.size() - 1, inputType);
        const auto& t = inputTypes[(size_t) currentType];
        detector.setRange (t.fmin, t.fmax);
        tmax = (int) std::ceil (sr / t.fmin);
        latency = 2 * tmax;
        tUnvoiced = (double) tmax * 0.4;
    }

    void reset()
    {
        for (int c = 0; c < maxChannels; ++c)
        {
            std::fill (in[(size_t) c].begin(), in[(size_t) c].end(), 0.0f);
            std::fill (acc[(size_t) c].begin(), acc[(size_t) c].end(), 0.0f);
        }
        detector.reset();
        controller.reset();
        n = 0;
        nextA = 0.0;
        nextS = 0.0;
        marksCount = 0;
        markHead = 0;
        lastHz = 0.0f; unvoicedFor = 1.0; lastGrainVoiced = false;
        wetGain = 0.0f; wetCoeff = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
        curT = tUnvoiced; curR = 1.0f; curF = 1.0f; curAmp = 1.0f; curVoiced = false;
    }

    int getLatency() const noexcept { return latency; }
    int getInputType() const noexcept { return currentType; }

    Settings settings;
    GraphTrack graph;
    std::array<bool, 128> held {};
    PitchDetector detector;
    Controller controller;

    /** Display frames for the UI (lock-free single producer / single consumer). */
    static constexpr int fifoSize = 1024;
    detail::Fifo fifo { fifoSize };
    std::array<DisplayFrame, fifoSize> fifoData;

    /** Host timeline of the first sample in the next process() call. */
    void setHostPosition (bool playing, double seconds) noexcept { hostPlaying = playing; hostSeconds = seconds; }

    void process (float* const* io, int numCh, int numSamples, float mixStart, float mixEnd) noexcept
    {
        numCh = detail::jmin (numCh, channels);
        detector.setTracking (settings.tracking);
        if (settings.inputType != currentType) { configure (settings.inputType); }
        const auto mask = size - 1;

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                in[(size_t) c][(size_t) (n & mask)] = io[c][i];
                mono += io[c][i];
            }
            mono /= (float) numCh;

            if (detector.push (mono))
            {
                const auto delay = detector.analysisDelay();
                const auto secs = hostSeconds + (double) (i - delay) / sr;
                // hangover: short dropouts inside a note keep the last pitch (no scoops / clicks)
                auto v = detector.voiced;
                if (v) unvoicedFor = 0.0;
                else if ((unvoicedFor += 0.0025) < 0.03 && lastHz > 0.0f) v = true;
                if (detector.voiced) lastHz = detector.hz;
                controller.update (settings, v, v ? lastHz : 0.0f, hostPlaying, secs);
                curVoiced = controller.frame.voiced;
                if (curVoiced)
                {
                    curT = sr / lastHz;
                    curR = std::exp2 (controller.shiftSemis / 12.0f);
                    auto f = std::exp2 (settings.formantSemis / 12.0f) / detail::jmax (0.3f, settings.throat);
                    if (! settings.formantPreserve) f *= curR;
                    curF = detail::jlimit (0.5f, 2.0f, f);
                    curAmp = controller.amp;
                }
                else
                {
                    curT = tUnvoiced; curR = 1.0f; curF = 1.0f; curAmp = 1.0f;
                }
                pushDisplay (controller.frame);
            }

            const auto P = (double) (n - tmax);
            while (nextA <= P)
            {
                addMark ({ nextA, curT, curR, curF, curAmp, curVoiced });
                nextA += detail::jmax (8.0, curT);
            }
            // one sample behind the mark frontier so the mark a grain belongs to always exists
            while (nextS <= P - 1.0 && marksCount > 0)
                synthesise();

            // emit
            const auto x = (n - latency) & mask;
            auto mix = mixStart + (mixEnd - mixStart) * (float) i / (float) numSamples;
            if (settings.mode == 1)
            {
                // graph mode: the shifter is heard only around edited frames (dry elsewhere, 5 ms fades), so a capture
                // pass and unedited regions are the exact delayed input
                bool active = false;
                if (hostPlaying && ! settings.capture)
                {
                    const auto f = GraphTrack::frameOf (hostSeconds + (double) (i - latency) / sr);
                    for (int k = f - 2; k <= f + 2 && ! active; ++k) active = std::abs (graph.edit (k)) > 1.0e-4f;
                }
                wetGain += ((active ? 1.0f : 0.0f) - wetGain) * wetCoeff;
                if (! active && wetGain < 1.0e-4f) wetGain = 0.0f;
                mix *= wetGain;
            }
            for (int c = 0; c < numCh; ++c)
            {
                auto& a = acc[(size_t) c][(size_t) x];
                const auto dry = in[(size_t) c][(size_t) x];
                const auto wet = a;
                io[c][i] = wet * mix + dry * (1.0f - mix);
                a = 0.0f;
            }
            ++n;
        }
        hostSeconds += numSamples / sr;
    }

private:
    struct Mark { double pos, T; float r, f, amp; bool voiced; };

    void addMark (const Mark& m) noexcept
    {
        marks[(size_t) markHead] = m;
        markHead = (markHead + 1) % (int) marks.size();
        marksCount = detail::jmin (marksCount + 1, (int) marks.size());
    }

    const Mark& nearestMark (double s) const noexcept
    {
        int bestIdx = (markHead - 1 + (int) marks.size()) % (int) marks.size();
        double bd = 1.0e18;
        for (int k = 1; k <= marksCount; ++k)
        {
            const auto idx = (markHead - k + (int) marks.size()) % (int) marks.size();
            const auto d = std::abs (marks[(size_t) idx].pos - s);
            if (d < bd) { bd = d; bestIdx = idx; }
            if (marks[(size_t) idx].pos < s - 4.0 * (double) tmax) break;
        }
        return marks[(size_t) bestIdx];
    }

    void synthesise() noexcept
    {
        const auto& m = nearestMark (nextS);
        double s = nextS;
        const bool unityish = std::abs (m.r - 1.0f) < 0.0015f && std::abs (m.f - 1.0f) < 0.0015f;
        if (! m.voiced || ! lastGrainVoiced)
            s = m.pos;                       // unvoiced / note onset: time-aligned with the input
        lastGrainVoiced = m.voiced;
        const auto tSyn = m.T / (double) m.r;
        // grain half-length: one analysis period (formant-scaled), never longer than the synthesis
        // period when raising pitch (keeps one glottal pulse per grain), with enough overlap
        const auto cap = (double) tmax * detail::jmin (1.0, 1.0 / (double) m.f) - 2.0;
        const auto R = detail::jlimit (4.0, detail::jmax (4.0, cap), detail::jmax (0.6 * tSyn, detail::jmin (tSyn, m.T / (double) m.f)));
        // energy compensation: overlapping grains add coherently, gaps lose power
        const auto g = R >= tSyn ? tSyn / R : std::sqrt (tSyn / R);
        addGrain (s, m.pos, R, (double) m.f, (float) (m.amp * g));

        auto next = s + tSyn;
        if (m.voiced && unityish)
        {
            // drift back into alignment with the analysis marks (keeps dry/wet phase-coherent)
            const auto delta = (m.pos + m.T) - next;   // where the following analysis mark will be
            next += detail::jlimit (-0.001 * m.T, 0.001 * m.T, delta * 0.05);
        }
        nextS = next;
    }

    void addGrain (double s, double a, double R, double f, float amp) noexcept
    {
        const auto mask = size - 1;
        const auto x0 = (int64_t) std::ceil (s - R), x1 = (int64_t) std::floor (s + R);
        const auto invR = detail::pi / R;
        for (auto x = x0; x <= x1; ++x)
        {
            const auto k = (double) x - s;
            const auto w = (float) (0.5 + 0.5 * std::cos (k * invR));
            if (w <= 0.0f) continue;
            const auto pos = a + k * f;
            const auto ip = (int64_t) std::floor (pos);
            const auto fr = (float) (pos - (double) ip);
            const auto xi = (size_t) (x & mask);
            for (int c = 0; c < channels; ++c)
            {
                const auto& b = in[(size_t) c];
                const auto ym1 = b[(size_t) ((ip - 1) & mask)], y0 = b[(size_t) (ip & mask)],
                           y1 = b[(size_t) ((ip + 1) & mask)], y2 = b[(size_t) ((ip + 2) & mask)];
                // 4-point Hermite
                const auto c1 = 0.5f * (y1 - ym1);
                const auto c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
                const auto c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
                const auto v = ((c3 * fr + c2) * fr + c1) * fr + y0;
                acc[(size_t) c][xi] += w * amp * v;
            }
        }
    }

    void pushDisplay (const DisplayFrame& f) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) fifoData[(size_t) s1] = f;
        else if (n2 > 0) fifoData[(size_t) s2] = f;
        fifo.finishedWrite (n1 + n2);
    }

    double sr = 48000.0, nextA = 0.0, nextS = 0.0, tUnvoiced = 240.0, curT = 240.0;
    double hostSeconds = 0.0, unvoicedFor = 1.0;
    float lastHz = 0.0f;
    bool hostPlaying = false;
    int channels = 2, size = 0, tmax = 600, latency = 1200, currentType = 1;
    int64_t n = 0;
    float curR = 1.0f, curF = 1.0f, curAmp = 1.0f, wetGain = 0.0f, wetCoeff = 0.01f;
    bool curVoiced = false, lastGrainVoiced = false;
    std::array<std::vector<float>, maxChannels> in, acc;
    std::array<Mark, 64> marks {};
    int markHead = 0, marksCount = 0;
};
} // namespace xaza::ned
