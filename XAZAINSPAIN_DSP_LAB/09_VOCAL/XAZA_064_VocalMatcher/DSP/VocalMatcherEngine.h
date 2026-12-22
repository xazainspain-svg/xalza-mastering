// XAZA VOCAL MATCHER - engine (catalogue 064). Original implementation, functional inspiration only.
// Transfers timing, pitch and level contour of a guide vocal (sidechain) onto a dub (main input).
// 1) Capture: while the host plays, guide and dub are reduced to 16 log-band energies and a pitch value (YIN at
//    ~12 kHz), 100 frames per second, stored on the host timeline.
// 2) Matching (message thread): banded DTW -> dub time offset per guide frame; then pitch difference (semitones,
//    slow note-level part + detail part) and level-contour difference (dB) between the guide and the aligned dub.
// 3) Playback: the live dub is read through the offset map by WSOLA whose grains are resampled by the pitch ratio
//    (time kept, pitch moved), then the gain map is applied. With no change the output is the exactly delayed input.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <thread>
#include <vector>

namespace xaza::vmt
{
constexpr int kBands = 16;
constexpr double kFps = 100.0;                       // feature frames per second
constexpr int kMaxFrames = 20 * 60 * 100;           // 20 minutes of take
constexpr int kMapPad = 10;                         // frames of fade to zero offset outside the take
constexpr double kMaxShiftChoicesMs[] = { 125.0, 250.0, 500.0 };
constexpr float kSilentDb = -40.0f;                 // frame mean level (relative to take peak) treated as silence

inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

/** Captured features of guide and dub. 0 = frame not captured, otherwise level = code / 2 - 110 dB. */
struct Capture
{
    std::vector<uint8_t> guide, dub;
    std::vector<float> guidePitch, dubPitch;        // MIDI note, 0 = unvoiced
    std::atomic<int> first { -1 }, last { -1 };     // captured frame range (inclusive)

    Capture() : guide ((size_t) kMaxFrames * kBands, 0), dub ((size_t) kMaxFrames * kBands, 0),
                guidePitch ((size_t) kMaxFrames, 0.0f), dubPitch ((size_t) kMaxFrames, 0.0f) {}
    void clear()
    {
        std::fill (guide.begin(), guide.end(), 0); std::fill (dub.begin(), dub.end(), 0);
        std::fill (guidePitch.begin(), guidePitch.end(), 0.0f); std::fill (dubPitch.begin(), dubPitch.end(), 0.0f);
        first = -1; last = -1;
    }
    bool empty() const { return first.load() < 0; }
    static uint8_t encode (double db) { return (uint8_t) std::clamp ((int) std::lround ((db + 110.0) * 2.0), 1, 255); }
    static float decode (uint8_t c) { return c == 0 ? -110.0f : (float) c * 0.5f - 110.0f; }
    void store (int f, const float* g, const float* d, float gp, float dp)
    {
        if (f < 0 || f >= kMaxFrames) return;
        guidePitch[(size_t) f] = gp; dubPitch[(size_t) f] = dp;
        for (int b = 0; b < kBands; ++b) { guide[(size_t) (f * kBands + b)] = encode (g[b]); dub[(size_t) (f * kBands + b)] = encode (d[b]); }
        if (first.load() < 0 || f < first.load()) first = f;
        if (f > last.load()) last = f;
    }
    float level (const std::vector<uint8_t>& t, int f) const   // mean band level of a frame (dB)
    {
        float s = 0; for (int b = 0; b < kBands; ++b) s += decode (t[(size_t) (f * kBands + b)]); return s / kBands;
    }
    float power (const std::vector<uint8_t>& t, int f) const   // broadband level of a frame (dB)
    {
        double s = 0; for (int b = 0; b < kBands; ++b) s += std::pow (10.0, decode (t[(size_t) (f * kBands + b)]) * 0.1);
        return (float) (10.0 * std::log10 (s / kBands + 1e-20));
    }
};

/** 16 log-spaced band energies (100 Hz - 7 kHz) of a Hann window of ~20 ms. */
class BandAnalyser
{
public:
    void prepare (double fs)
    {
        win = nextPow2 ((int) std::ceil (fs * 0.02));
        fft.prepare (win);
        window.resize ((size_t) win); buf.assign ((size_t) win, 0.0); bins.resize ((size_t) win / 2 + 1);
        for (int i = 0; i < win; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (dsp::twoPi * i / win);
        double wsum = 0; for (double w : window) wsum += w * w;
        norm = 1.0 / (wsum * win * 0.5);
        const double lo = 100.0, hi = std::min (7000.0, 0.45 * fs);
        for (int b = 0; b <= kBands; ++b)
        {
            const double hz = lo * std::pow (hi / lo, (double) b / kBands);
            edge[b] = std::clamp ((int) std::lround (hz * win / fs), 1, win / 2);
        }
        for (int b = 1; b <= kBands; ++b) edge[b] = std::max (edge[b], edge[b - 1] + 1);
    }
    int size() const { return win; }
    /** ring: circular buffer of length size(), newest sample at index (pos - 1). */
    void analyse (const float* ring, int pos, float* out)
    {
        for (int i = 0; i < win; ++i) buf[(size_t) i] = ring[(pos + i) & (win - 1)] * window[(size_t) i];
        fft.forwardReal (buf.data(), bins.data());
        for (int b = 0; b < kBands; ++b)
        {
            double e = 0;
            for (int k = edge[b]; k < edge[b + 1]; ++k) e += std::norm (bins[(size_t) k]);
            out[b] = (float) (10.0 * std::log10 (e * norm / (edge[b + 1] - edge[b]) + 1e-12));
        }
    }

private:
    int win = 1024;
    dsp::Fft fft;
    std::vector<double> window, buf;
    std::vector<dsp::Fft::Complex> bins;
    double norm = 1.0;
    int edge[kBands + 1] {};
};

/** YIN pitch detector on a ~12 kHz decimated signal (box average), 30 ms window, 70 - 1000 Hz. */
class PitchTracker
{
public:
    void prepare (double fs)
    {
        dec = std::max (1, (int) std::lround (fs / 12000.0));
        fsd = fs / dec;
        w = (int) std::lround (0.03 * fsd); minLag = (int) std::floor (fsd / 1000.0); maxLag = (int) std::ceil (fsd / 70.0);
        size = nextPow2 (w + maxLag + 2);
        ring.assign ((size_t) size, 0.0f); d.assign ((size_t) maxLag + 2, 0.0f); lin.assign ((size_t) (w + maxLag + 2), 0.0f);
        reset();
    }
    void reset() { std::fill (ring.begin(), ring.end(), 0.0f); pos = 0; acc = 0; cnt = 0; }
    void push (float x)
    {
        acc += x;
        if (++cnt < dec) return;
        ring[(size_t) pos] = acc / (float) dec; pos = (pos + 1) & (size - 1); acc = 0; cnt = 0;
    }
    /** MIDI note of the latest window, 0 if unvoiced. */
    float detect()
    {
        const int len = w + maxLag;
        double e = 0;
        for (int i = 0; i < len; ++i) { lin[(size_t) i] = ring[(size_t) ((pos - len + i) & (size - 1))]; e += (double) lin[(size_t) i] * lin[(size_t) i]; }
        if (e / len < 1e-6) return 0.0f;                          // below -60 dBFS
        double run = 0;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            double s = 0;
            for (int i = 0; i < w; ++i) { const double v = (double) lin[(size_t) i] - lin[(size_t) (i + tau)]; s += v * v; }
            run += s;
            d[(size_t) tau] = (float) (run > 0 ? s * tau / run : 1.0);
        }
        int best = -1;
        for (int tau = std::max (2, minLag); tau < maxLag; ++tau)
            if (d[(size_t) tau] < 0.15f) { while (tau + 1 < maxLag && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau; best = tau; break; }
        if (best < 0) return 0.0f;
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2 * b + c, frac = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
        const double hz = fsd / (best + std::clamp (frac, -0.5, 0.5));
        return (float) (69.0 + 12.0 * std::log2 (hz / 440.0));
    }

private:
    int dec = 4, w = 360, minLag = 12, maxLag = 171, size = 1024, pos = 0, cnt = 0;
    double fsd = 12000.0;
    float acc = 0;
    std::vector<float> ring, d, lin;
};

// ------------------------------------------------------------------------------------------------------------
// Matching (message thread)

struct AlignSettings
{
    int maxShiftFrames = 25;      // band of the DTW and clamp of the result
    float smoothMs = 20.0f;       // moving-average length of the offset curve
    float penalty = 1.0f;         // extra cost (dB) of a non-diagonal DTW step
    float pitchDetail = 1.0f;     // 0 = only the slow (note-level) pitch difference, 1 = the full pitch curve of the guide
};

struct AlignResult
{
    int f0 = 0;                   // frame index of offset[0]
    std::vector<float> offset;    // dub offset in frames (dub time = guide time + offset)
    std::vector<float> pitch;     // pitch shift to apply (semitones)
    std::vector<float> gain;      // level change to apply (dB)
    float meanAbsMs = 0, maxAbsMs = 0, meanAbsCents = 0, meanAbsDb = 0;
    bool valid() const { return ! offset.empty(); }
};

namespace detail
{
    inline void boxSmooth (std::vector<float>& v, int half)
    {
        if (half < 1 || v.size() < 3) return;
        std::vector<double> c (v.size() + 1, 0.0);
        for (size_t i = 0; i < v.size(); ++i) c[i + 1] = c[i] + v[i];
        const int n = (int) v.size();
        for (int i = 0; i < n; ++i)
        {
            const int a = std::max (0, i - half), b = std::min (n - 1, i + half);
            v[(size_t) i] = (float) ((c[(size_t) b + 1] - c[(size_t) a]) / (b - a + 1));
        }
    }
}

inline AlignResult computeAlignment (const Capture& cap, const AlignSettings& s)
{
    AlignResult r;
    const int f0 = cap.first.load(), f1 = cap.last.load();
    if (f0 < 0 || f1 - f0 < 10) return r;
    const int G = f1 - f0 + 1, B = std::max (1, s.maxShiftFrames), K = 2 * B + 1;

    // level-normalised features: relative to each take's loudest frame, floor at -60 dB
    std::vector<float> fg ((size_t) G * kBands), fd ((size_t) G * kBands), gl ((size_t) G);
    float pg = -200, pd = -200;
    for (int i = 0; i < G; ++i) { pg = std::max (pg, cap.level (cap.guide, f0 + i)); pd = std::max (pd, cap.level (cap.dub, f0 + i)); }
    for (int i = 0; i < G; ++i)
    {
        float sum = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const size_t k = (size_t) ((f0 + i) * kBands + b);
            fg[(size_t) i * kBands + b] = std::max (-60.0f, Capture::decode (cap.guide[k]) - pg);
            fd[(size_t) i * kBands + b] = std::max (-60.0f, Capture::decode (cap.dub[k]) - pd);
            sum += fg[(size_t) i * kBands + b];
        }
        gl[(size_t) i] = sum / kBands;
    }
    auto dist = [&] (int g, int d)
    {
        float e = 0;
        for (int b = 0; b < kBands; ++b) e += std::abs (fg[(size_t) g * kBands + b] - fd[(size_t) d * kBands + b]);
        return e / kBands;
    };

    // banded DTW: cell (g, k) is guide frame g against dub frame d = g + k - B
    constexpr float inf = std::numeric_limits<float>::infinity();
    std::vector<float> D ((size_t) G * K, inf);
    std::vector<uint8_t> bp ((size_t) G * K, 0);
    for (int g = 0; g < G; ++g)
        for (int k = 0; k < K; ++k)
        {
            const int d = g + k - B;
            if (d < 0 || d >= G) continue;
            const float c = dist (g, d);
            float best = inf; uint8_t from = 0;
            if (g == 0 || d == 0) { best = s.penalty * (float) (g + d); from = 3; }     // open start
            if (g > 0)
            {
                const float diag = D[(size_t) (g - 1) * K + k];
                if (diag < best) { best = diag; from = 0; }
                if (k + 1 < K) { const float up = D[(size_t) (g - 1) * K + k + 1] + s.penalty; if (up < best) { best = up; from = 1; } }
            }
            if (k > 0) { const float left = D[(size_t) g * K + k - 1] + s.penalty; if (left < best) { best = left; from = 2; } }
            D[(size_t) g * K + k] = c + best;
            bp[(size_t) g * K + k] = from;
        }
    int k = B; float bestEnd = inf;
    for (int kk = 0; kk < K; ++kk)
    {
        const int d = G - 1 + kk - B;
        if (d < 0 || d >= G) continue;
        const float v = D[(size_t) (G - 1) * K + kk] + s.penalty * (float) std::abs (kk - B);
        if (v < bestEnd) { bestEnd = v; k = kk; }
    }
    std::vector<double> sum ((size_t) G, 0.0); std::vector<int> cnt ((size_t) G, 0);
    for (int g = G - 1; g >= 0;)
    {
        sum[(size_t) g] += k - B; ++cnt[(size_t) g];
        const uint8_t from = bp[(size_t) g * K + k];
        if (from == 3) break;
        if (from == 0) --g;
        else if (from == 1) { --g; ++k; }
        else --k;
    }
    std::vector<float> off ((size_t) G, 0.0f);
    std::vector<bool> known ((size_t) G, false);
    for (int g = 0; g < G; ++g)
        if (cnt[(size_t) g] > 0 && gl[(size_t) g] > kSilentDb) { off[(size_t) g] = (float) (sum[(size_t) g] / cnt[(size_t) g]); known[(size_t) g] = true; }
    // silent guide frames: linear interpolation between the neighbouring sung frames
    int prev = -1;
    for (int g = 0; g <= G; ++g)
    {
        if (g < G && ! known[(size_t) g]) continue;
        const float a = prev >= 0 ? off[(size_t) prev] : (g < G ? off[(size_t) g] : 0.0f);
        const float b = g < G ? off[(size_t) g] : a;
        for (int i = prev + 1; i < g; ++i) off[(size_t) i] = prev < 0 ? b : a + (b - a) * (float) (i - prev) / (float) (g - prev);
        prev = g;
    }
    const int half = std::max (0, (int) std::lround (s.smoothMs * 0.001 * kFps * 0.5));
    detail::boxSmooth (off, half); detail::boxSmooth (off, half);                       // triangular smoothing
    for (int g = 0; g < G; ++g)
    {
        off[(size_t) g] = std::clamp (off[(size_t) g], (float) -B, (float) B);
        if (g > 0 && g + off[(size_t) g] < g - 1 + off[(size_t) g - 1] + 0.2f)          // monotonic warp, slope >= 0.2
            off[(size_t) g] = off[(size_t) g - 1] - 0.8f;
        off[(size_t) g] = std::clamp (off[(size_t) g], (float) -B, (float) B);
    }

    // pitch and level of the guide against the aligned dub
    std::vector<float> psh ((size_t) G, 0.0f), gdb ((size_t) G, 0.0f);
    std::vector<bool> pk ((size_t) G, false);
    double gm = 0, dm = 0; int nm = 0;
    std::vector<float> gp ((size_t) G), dpw ((size_t) G);
    for (int g = 0; g < G; ++g) { gp[(size_t) g] = cap.power (cap.guide, f0 + g); dpw[(size_t) g] = cap.power (cap.dub, f0 + g); }
    const float gpk = *std::max_element (gp.begin(), gp.end()), dpk = *std::max_element (dpw.begin(), dpw.end());
    auto dubFrame = [&] (int g) { return std::clamp ((int) std::lround (g + off[(size_t) g]), 0, G - 1); };
    for (int g = 0; g < G; ++g)
    {
        const int d = dubFrame (g);
        if (gp[(size_t) g] > gpk - 30.0f && dpw[(size_t) d] > dpk - 30.0f) { gm += gp[(size_t) g]; dm += dpw[(size_t) d]; ++nm; }
    }
    if (nm > 0) { gm /= nm; dm /= nm; }
    for (int g = 0; g < G; ++g)
    {
        const int d = dubFrame (g);
        const float a = cap.guidePitch[(size_t) (f0 + g)], b = cap.dubPitch[(size_t) (f0 + d)];
        if (a > 0 && b > 0)
        {
            float diff = a - b;
            diff -= 12.0f * std::round (diff / 12.0f);          // octave slips of either detector fold back (|diff| <= 6 st)
            psh[(size_t) g] = diff; pk[(size_t) g] = true;
        }
        if (gp[(size_t) g] > gpk - 30.0f && dpw[(size_t) d] > dpk - 30.0f)
            gdb[(size_t) g] = std::clamp ((float) ((gp[(size_t) g] - gm) - (dpw[(size_t) d] - dm)), -12.0f, 12.0f);
    }
    {   // median of 5 against octave slips, then fill unvoiced gaps with the nearest voiced value
        auto raw = psh;
        for (int g = 2; g + 2 < G; ++g)
        {
            float v[5]; int n = 0;
            for (int k = -2; k <= 2; ++k) if (pk[(size_t) (g + k)]) v[n++] = raw[(size_t) (g + k)];
            if (pk[(size_t) g] && n >= 3) { std::sort (v, v + n); psh[(size_t) g] = v[n / 2]; }
        }
        int last = -1;
        for (int g = 0; g < G; ++g) if (pk[(size_t) g]) { for (int i = last + 1; i < g; ++i) psh[(size_t) i] = (last < 0 || i - last > g - i) ? psh[(size_t) g] : psh[(size_t) last]; last = g; }
        for (int i = last + 1; i < G && last >= 0; ++i) psh[(size_t) i] = psh[(size_t) last];
    }
    auto slow = psh, fast = psh;
    detail::boxSmooth (slow, 8); detail::boxSmooth (slow, 8);          // ~170 ms triangle: note-level difference
    detail::boxSmooth (fast, 1);                                        // 30 ms
    for (int g = 0; g < G; ++g) psh[(size_t) g] = slow[(size_t) g] + s.pitchDetail * (fast[(size_t) g] - slow[(size_t) g]);
    detail::boxSmooth (gdb, 2); detail::boxSmooth (gdb, 2);

    r.f0 = f0 - kMapPad;
    r.offset.assign ((size_t) (G + 2 * kMapPad), 0.0f);
    r.pitch.assign ((size_t) (G + 2 * kMapPad), 0.0f);
    r.gain.assign ((size_t) (G + 2 * kMapPad), 0.0f);
    for (int i = 0; i < kMapPad; ++i)
    {
        const float w = (float) (i + 1) / (kMapPad + 1);
        const size_t e = (size_t) (G + 2 * kMapPad - 1 - i);
        r.offset[(size_t) i] = off.front() * w;  r.offset[e] = off.back() * w;
        r.pitch[(size_t) i] = psh.front() * w;   r.pitch[e] = psh.back() * w;
        r.gain[(size_t) i] = gdb.front() * w;    r.gain[e] = gdb.back() * w;
    }
    double pc = 0, gc = 0; int np = 0;
    for (int g = 0; g < G; ++g)
    {
        r.pitch[(size_t) (g + kMapPad)] = psh[(size_t) g];
        r.gain[(size_t) (g + kMapPad)] = gdb[(size_t) g];
        if (pk[(size_t) g]) { pc += std::abs (psh[(size_t) g]) * 100.0; gc += std::abs (gdb[(size_t) g]); ++np; }
    }
    r.meanAbsCents = np > 0 ? (float) (pc / np) : 0.0f;
    r.meanAbsDb = np > 0 ? (float) (gc / np) : 0.0f;
    double acc = 0; float mx = 0; int nv = 0;
    for (int g = 0; g < G; ++g)
    {
        r.offset[(size_t) (g + kMapPad)] = off[(size_t) g];
        if (gl[(size_t) g] > kSilentDb) { acc += std::abs (off[(size_t) g]); mx = std::max (mx, std::abs (off[(size_t) g])); ++nv; }
    }
    r.meanAbsMs = nv > 0 ? (float) (acc / nv * 1000.0 / kFps) : 0.0f;
    r.maxAbsMs = mx * (float) (1000.0 / kFps);
    return r;
}

// ------------------------------------------------------------------------------------------------------------
// Real-time engine

class MatchEngine
{
public:
    Capture capture;

    void prepare (double sampleRate, int numChannels, double maxShiftMs)
    {
        fs = sampleRate; chans = std::clamp (numChannels, 1, 2);
        analyser.prepare (fs); analyserDub.prepare (fs);
        aw = analyser.size();
        gRing.assign ((size_t) aw, 0.0f); dRing.assign ((size_t) aw, 0.0f);
        N = nextPow2 ((int) std::ceil (fs * 0.02)); H = N / 2; T = N / 4;
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (dsp::twoPi * i / N));
        maxShiftAll = (int) std::ceil (fs * 0.5);
        R = nextPow2 (2 * (maxShiftAll + T + 2 * N + H) + 4 * N);
        for (auto& r : inRing) r.assign ((size_t) R, 0.0f);
        for (auto& r : outAcc) r.assign ((size_t) R, 0.0f);
        monoRing.assign ((size_t) R, 0.0f);
        idAcc.assign ((size_t) R, 0);
        hostAt.assign ((size_t) R, -1);
        monoA.resize ((size_t) N); monoB.resize ((size_t) N);
        for (auto& b : maps) for (auto& m : b) m.assign ((size_t) kMaxFrames + 2 * kMapPad + 8, 0.0f);
        gTrack.prepare (fs); dTrack.prepare (fs);
        setMaxShift (maxShiftMs);
        reset();
    }

    void setMaxShift (double ms)
    {
        shift = std::min (maxShiftAll, (int) std::ceil (fs * ms * 0.001));
        latency = shift + T + std::max (4, N / 256) + (5 * N) / 4 + 8;      // grains read up to 1.5x wider when the pitch goes up
    }
    int getLatency() const { return latency; }
    int getMaxShiftSamples() const { return shift; }

    void reset()
    {
        for (auto& r : inRing) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : outAcc) std::fill (r.begin(), r.end(), 0.0f);
        std::fill (monoRing.begin(), monoRing.end(), 0.0f);
        std::fill (idAcc.begin(), idAcc.end(), (uint8_t) 0);
        for (int j = 0; j < N / 2; ++j) idAcc[(size_t) j] = 1;   // virtual identity frame before the first one
        std::fill (hostAt.begin(), hostAt.end(), -1);
        m = 0; prevPos = 0; prevIdentity = true; prevRatio = 1.0; capFill = 0;
        gTrack.reset(); dTrack.reset();
        std::fill (gRing.begin(), gRing.end(), 0.0f); std::fill (dRing.begin(), dRing.end(), 0.0f); ringPos = 0;
        lastFrame = std::numeric_limits<int64_t>::min();
    }

    // ---- maps (message thread writes, audio thread reads) ----
    void setMap (const AlignResult& r)
    {
        const int next = 1 - active.load();
        for (int i = 0; i < 200 && reading.load() == next; ++i) std::this_thread::sleep_for (std::chrono::microseconds (250));
        const int n = std::min ((int) r.offset.size(), (int) maps[(size_t) next][0].size());
        const std::vector<float>* src[3] = { &r.offset, &r.pitch, &r.gain };
        for (int k = 0; k < 3; ++k)
        {
            auto& dst = maps[(size_t) next][(size_t) k];
            const int nk = std::min (n, (int) src[k]->size());
            std::copy (src[k]->begin(), src[k]->begin() + nk, dst.begin());
            std::fill (dst.begin() + nk, dst.begin() + n, 0.0f);
        }
        mapF0[next] = r.f0; mapLen[next] = r.valid() ? n : 0;
        active = next;
    }
    void clearMap() { setMap (AlignResult {}); }

    /** map value k (0 offset frames, 1 pitch st, 2 gain dB) at a host sample position (0 outside the map). */
    double mapAt (int k, int64_t hostSample, int idx) const
    {
        if (mapLen[idx] <= 0 || hostSample < 0) return 0.0;
        const double f = (double) hostSample * kFps / fs - mapF0[idx];
        if (f < 0.0 || f >= mapLen[idx] - 1) return 0.0;
        const int i = (int) f; const double t = f - i;
        const auto& mp = maps[(size_t) idx][(size_t) k];
        return mp[(size_t) i] + (mp[(size_t) i + 1] - mp[(size_t) i]) * t;
    }
    double offsetAt (int64_t hostSample, int idx) const { return mapAt (0, hostSample, idx) * fs / kFps; }

    struct Amounts { float timing = 1.0f, pitch = 1.0f, level = 1.0f; };

    /** io: dub in / matched out. guide: sidechain (may be null). hostStart: host sample of io[.][0]; playing: host runs. */
    void process (float* const* io, int numCh, const float* const* guide, int guideCh, int n, int64_t hostStart, bool playing,
                  bool doCapture, Amounts amt)
    {
        const int idx = active.load(); reading = idx;
        const int ch = std::min (numCh, chans);
        for (int i = 0; i < n; ++i)
        {
            const int64_t host = playing ? hostStart + i : -1;
            float dub = 0.0f;
            for (int c = 0; c < ch; ++c) { inRing[(size_t) c][(size_t) (m & (R - 1))] = io[c][i]; dub += io[c][i]; }
            dub /= (float) ch;
            monoRing[(size_t) (m & (R - 1))] = dub;
            hostAt[(size_t) (m & (R - 1))] = host;
            if (doCapture && host >= 0)
            {
                float gs = 0.0f;
                if (guide != nullptr && guideCh > 0) { for (int c = 0; c < guideCh; ++c) gs += guide[c][i]; gs /= (float) guideCh; }
                captureSample (host, gs, dub);
            }
            else capFill = 0;

            // WSOLA grain whose output window starts now
            const int64_t o = m - latency + N / 2;
            if (o >= N / 2 && ((o % H) == 0)) synthFrame (o, idx, amt, ch);
            // emit
            const int64_t e = m - latency;
            float g = 1.0f;
            if (e >= 0 && amt.level > 0.0f)
            {
                const double db = mapAt (2, hostAt[(size_t) (e & (R - 1))], idx) * amt.level;
                if (std::abs (db) > 1e-6) g = (float) std::pow (10.0, db / 20.0);
            }
            for (int c = 0; c < ch; ++c)
            {
                float y = 0.0f;
                if (e >= 0)
                {
                    const size_t k = (size_t) (e & (R - 1));
                    y = idAcc[k] >= 2 ? inRing[(size_t) c][k] : outAcc[(size_t) c][k];
                    outAcc[(size_t) c][k] = 0.0f;
                }
                io[c][i] = g == 1.0f ? y : y * g;
            }
            if (e >= 0) idAcc[(size_t) (e & (R - 1))] = 0;
            ++m;
        }
        reading = -1;
    }

private:
    void captureSample (int64_t host, float g, float d)
    {
        gRing[(size_t) ringPos] = g; dRing[(size_t) ringPos] = d;
        ringPos = (ringPos + 1) & (aw - 1);
        gTrack.push (g); dTrack.push (d);
        if (capFill < aw) { ++capFill; return; }
        const int64_t centre = host - aw / 2;
        const int64_t f = (int64_t) std::floor ((double) centre * kFps / fs);
        if (f == lastFrame) return;
        lastFrame = f;
        analyser.analyse (gRing.data(), ringPos, gb);
        analyserDub.analyse (dRing.data(), ringPos, db);
        capture.store ((int) f, gb, db, gTrack.detect(), dTrack.detect());
    }

    float sampleAt (int c, double p) const    // cubic Hermite read from the input ring
    {
        const double fl = std::floor (p); const float t = (float) (p - fl); const int64_t i = (int64_t) fl;
        const auto& r = inRing[(size_t) c];
        const float y0 = r[(size_t) ((i - 1) & (R - 1))], y1 = r[(size_t) (i & (R - 1))], y2 = r[(size_t) ((i + 1) & (R - 1))], y3 = r[(size_t) ((i + 2) & (R - 1))];
        if (t == 0.0f) return y1;
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    float monoAt (double p) const      // linear read of the mono ring (search only)
    {
        const double fl = std::floor (p); const float t = (float) (p - fl); const int64_t i = (int64_t) fl;
        const float a = monoRing[(size_t) (i & (R - 1))], b = monoRing[(size_t) ((i + 1) & (R - 1))];
        return a + (b - a) * t;
    }

    void synthFrame (int64_t o, int idx, Amounts amt, int ch)
    {
        const int64_t host = hostAt[(size_t) (o & (R - 1))];
        double off = host >= 0 ? offsetAt (host, idx) * amt.timing : 0.0;
        off = std::clamp (off, (double) -shift, (double) shift);
        const double st = host >= 0 ? std::clamp (mapAt (1, host, idx) * amt.pitch, -7.0, 7.0) : 0.0;
        const double r = std::abs (st) < 1e-4 ? 1.0 : std::exp2 (st / 12.0);
        int64_t pos;
        bool identity = false;
        if (std::abs (off) < 0.5 && r == 1.0 && prevIdentity) { pos = o; identity = true; }
        else
        {
            const int64_t target = o + (int64_t) std::llround (off), cont = prevPos + (int64_t) std::llround (prevRatio * H);
            // natural continuation (mono); search cost kept constant across sample rates
            const int stride = std::max (r == 1.0 ? 2 : 4, N / 256), step = std::max (4, N / 256);
            for (int j = 0; j < N; j += stride) monoB[(size_t) j] = monoAt ((double) cont + r * (j - N / 2));
            auto score = [&] (int64_t p)
            {
                double xy = 0, yy = 1e-12;
                for (int j = 0; j < N; j += stride) { const float a = monoAt ((double) p + r * (j - N / 2)); xy += a * monoB[(size_t) j]; yy += a * a; }
                return xy / std::sqrt (yy);
            };
            int64_t best = target; double bs = score (target);                 // ties keep the target position
            for (int d = -T; d <= T; d += step) { if (d == 0) continue; const double sc = score (target + d); if (sc > bs) { bs = sc; best = target + d; } }
            const int64_t coarse = best;
            for (int d = 1 - step; d < step; ++d) { if (d == 0) continue; const double sc = score (coarse + d); if (sc > bs) { bs = sc; best = coarse + d; } }
            pos = best;
            if (pos == o && std::abs (off) < 0.5 && r == 1.0) identity = true;
        }
        const int64_t reach = (int64_t) std::ceil (r * N / 2) + 2;
        pos = std::clamp (pos, m - R + reach + 2, m - reach);
        for (int c = 0; c < ch; ++c)
            for (int j = 0; j < N; ++j)
                outAcc[(size_t) c][(size_t) ((o - N / 2 + j) & (R - 1))] += win[(size_t) j] * (r == 1.0 ? inRing[(size_t) c][(size_t) ((pos - N / 2 + j) & (R - 1))]
                                                                                                         : sampleAt (c, (double) pos + r * (j - N / 2)));
        if (identity)
            for (int j = 0; j < N; ++j) ++idAcc[(size_t) ((o - N / 2 + j) & (R - 1))];
        prevPos = pos; prevIdentity = identity; prevRatio = r;
    }

    double fs = 48000.0;
    int chans = 2, N = 1024, H = 512, T = 256, R = 1, shift = 0, maxShiftAll = 0, latency = 0;
    std::vector<float> win, monoA, monoB, monoRing;
    std::vector<float> inRing[2], outAcc[2];
    std::vector<uint8_t> idAcc;
    std::vector<int64_t> hostAt;
    int64_t m = 0, prevPos = 0;
    double prevRatio = 1.0;
    bool prevIdentity = true;
    // capture
    BandAnalyser analyser, analyserDub;
    PitchTracker gTrack, dTrack;
    int aw = 1024, ringPos = 0, capFill = 0;
    std::vector<float> gRing, dRing;
    float gb[kBands] {}, db[kBands] {};
    int64_t lastFrame = 0;
    // offset / pitch / gain maps (double buffered)
    std::vector<float> maps[2][3];
    int mapF0[2] {}, mapLen[2] {};
    std::atomic<int> active { 0 }, reading { -1 };
};
} // namespace xaza::vmt
