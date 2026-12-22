// XAZA VOCAL ALIGNER - engine (catalogue 063). Original implementation, functional inspiration only.
// 1) Capture: while the host plays, guide (sidechain) and dub (main input) are reduced to 16 log-band energies,
//    100 frames per second, stored on the host timeline.
// 2) Alignment (message thread): banded DTW between the two feature tracks -> dub offset per guide frame
//    (silent guide gaps interpolated, smoothed, clamped, monotonic warp).
// 3) Playback: the live dub is read through the offset map by WSOLA (pitch preserved), with a fixed latency
//    that covers the largest allowed shift. Where the offset is zero the output is the exactly delayed input.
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

namespace xaza::val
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
    std::atomic<int> first { -1 }, last { -1 };     // captured frame range (inclusive)

    Capture() : guide ((size_t) kMaxFrames * kBands, 0), dub ((size_t) kMaxFrames * kBands, 0) {}
    void clear() { std::fill (guide.begin(), guide.end(), 0); std::fill (dub.begin(), dub.end(), 0); first = -1; last = -1; }
    bool empty() const { return first.load() < 0; }
    static uint8_t encode (double db) { return (uint8_t) std::clamp ((int) std::lround ((db + 110.0) * 2.0), 1, 255); }
    static float decode (uint8_t c) { return c == 0 ? -110.0f : (float) c * 0.5f - 110.0f; }
    void store (int f, const float* g, const float* d)
    {
        if (f < 0 || f >= kMaxFrames) return;
        for (int b = 0; b < kBands; ++b) { guide[(size_t) (f * kBands + b)] = encode (g[b]); dub[(size_t) (f * kBands + b)] = encode (d[b]); }
        if (first.load() < 0 || f < first.load()) first = f;
        if (f > last.load()) last = f;
    }
    float level (const std::vector<uint8_t>& t, int f) const   // mean band level of a frame (dB)
    {
        float s = 0; for (int b = 0; b < kBands; ++b) s += decode (t[(size_t) (f * kBands + b)]); return s / kBands;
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

// ------------------------------------------------------------------------------------------------------------
// Alignment (message thread)

struct AlignSettings
{
    int maxShiftFrames = 25;      // band of the DTW and clamp of the result
    float smoothMs = 20.0f;       // moving-average length of the offset curve
    float penalty = 1.0f;         // extra cost (dB) of a non-diagonal DTW step
};

struct AlignResult
{
    int f0 = 0;                   // frame index of offset[0]
    std::vector<float> offset;    // dub offset in frames (dub time = guide time + offset)
    float meanAbsMs = 0, maxAbsMs = 0;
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

    r.f0 = f0 - kMapPad;
    r.offset.assign ((size_t) (G + 2 * kMapPad), 0.0f);
    for (int i = 0; i < kMapPad; ++i)
    {
        const float w = (float) (i + 1) / (kMapPad + 1);
        r.offset[(size_t) i] = off.front() * w;
        r.offset[(size_t) (G + 2 * kMapPad - 1 - i)] = off.back() * w;
    }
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

class AlignEngine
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
        R = nextPow2 (2 * (maxShiftAll + T + N + H) + 4 * N);
        for (auto& r : inRing) r.assign ((size_t) R, 0.0f);
        for (auto& r : outAcc) r.assign ((size_t) R, 0.0f);
        idAcc.assign ((size_t) R, 0);
        hostAt.assign ((size_t) R, -1);
        monoA.resize ((size_t) N); monoB.resize ((size_t) N);
        for (auto& m : maps) m.assign ((size_t) kMaxFrames + 2 * kMapPad + 8, 0.0f);
        setMaxShift (maxShiftMs);
        reset();
    }

    void setMaxShift (double ms)
    {
        shift = std::min (maxShiftAll, (int) std::ceil (fs * ms * 0.001));
        latency = shift + T + N + std::max (4, N / 256);
    }
    int getLatency() const { return latency; }
    int getMaxShiftSamples() const { return shift; }

    void reset()
    {
        for (auto& r : inRing) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : outAcc) std::fill (r.begin(), r.end(), 0.0f);
        std::fill (idAcc.begin(), idAcc.end(), (uint8_t) 0);
        for (int j = 0; j < N / 2; ++j) idAcc[(size_t) j] = 1;   // virtual identity frame before the first one
        std::fill (hostAt.begin(), hostAt.end(), -1);
        m = 0; prevPos = 0; prevIdentity = true; capFill = 0;
        std::fill (gRing.begin(), gRing.end(), 0.0f); std::fill (dRing.begin(), dRing.end(), 0.0f); ringPos = 0;
        lastFrame = std::numeric_limits<int64_t>::min();
    }

    // ---- map (message thread writes, audio thread reads) ----
    void setMap (const AlignResult& r)
    {
        const int next = 1 - active.load();
        for (int i = 0; i < 200 && reading.load() == next; ++i) std::this_thread::sleep_for (std::chrono::microseconds (250));
        auto& dst = maps[(size_t) next];
        const int n = std::min ((int) r.offset.size(), (int) dst.size());
        std::copy (r.offset.begin(), r.offset.begin() + n, dst.begin());
        mapF0[next] = r.f0; mapLen[next] = r.valid() ? n : 0;
        active = next;
    }
    void clearMap() { setMap (AlignResult {}); }

    /** dub offset in samples for a host sample position (0 outside the map). */
    double offsetAt (int64_t hostSample, int idx) const
    {
        if (mapLen[idx] <= 0 || hostSample < 0) return 0.0;
        const double f = (double) hostSample * kFps / fs - mapF0[idx];
        if (f < 0.0 || f >= mapLen[idx] - 1) return 0.0;
        const int i = (int) f; const double t = f - i;
        const auto& mp = maps[(size_t) idx];
        return (mp[(size_t) i] + (mp[(size_t) i + 1] - mp[(size_t) i]) * t) * fs / kFps;
    }

    /** io: dub in / aligned out. guide: sidechain (may be null). hostStart: host sample of io[.][0]; playing: host runs. */
    void process (float* const* io, int numCh, const float* const* guide, int guideCh, int n, int64_t hostStart, bool playing,
                  bool doCapture, float amount)
    {
        const int idx = active.load(); reading = idx;
        const int ch = std::min (numCh, chans);
        for (int i = 0; i < n; ++i)
        {
            const int64_t host = playing ? hostStart + i : -1;
            float dub = 0.0f;
            for (int c = 0; c < ch; ++c) { inRing[(size_t) c][(size_t) (m & (R - 1))] = io[c][i]; dub += io[c][i]; }
            dub /= (float) ch;
            hostAt[(size_t) (m & (R - 1))] = host;
            if (doCapture && host >= 0)
            {
                float gs = 0.0f;
                if (guide != nullptr && guideCh > 0) { for (int c = 0; c < guideCh; ++c) gs += guide[c][i]; gs /= (float) guideCh; }
                captureSample (host, gs, dub);
            }
            else capFill = 0;

            // WSOLA frame whose output window starts now
            const int64_t o = m - latency + N / 2;
            if (o >= N / 2 && ((o % H) == 0)) synthFrame (o, idx, amount, ch);
            // emit
            const int64_t e = m - latency;
            for (int c = 0; c < ch; ++c)
            {
                float y = 0.0f;
                if (e >= 0)
                {
                    const size_t k = (size_t) (e & (R - 1));
                    y = idAcc[k] >= 2 ? inRing[(size_t) c][k] : outAcc[(size_t) c][k];
                    outAcc[(size_t) c][k] = 0.0f;
                }
                io[c][i] = y;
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
        if (capFill < aw) { ++capFill; return; }
        const int64_t centre = host - aw / 2;
        const int64_t f = (int64_t) std::floor ((double) centre * kFps / fs);
        if (f == lastFrame) return;
        lastFrame = f;
        analyser.analyse (gRing.data(), ringPos, gb);
        analyserDub.analyse (dRing.data(), ringPos, db);
        capture.store ((int) f, gb, db);
    }

    void synthFrame (int64_t o, int idx, float amount, int ch)
    {
        const int64_t host = hostAt[(size_t) (o & (R - 1))];
        double off = host >= 0 ? offsetAt (host, idx) * amount : 0.0;
        off = std::clamp (off, (double) -shift, (double) shift);
        int64_t pos;
        bool identity = false;
        if (std::abs (off) < 0.5 && prevIdentity) { pos = o; identity = true; }
        else
        {
            const int64_t target = o + (int64_t) std::llround (off), cont = prevPos + H;
            // natural continuation (mono); search cost kept constant across sample rates
            const int stride = std::max (2, N / 512), step = std::max (4, N / 256);
            for (int j = 0; j < N; ++j) monoB[(size_t) j] = mono (cont - N / 2 + j, ch);
            auto score = [&] (int64_t p)
            {
                double xy = 0, yy = 1e-12;
                for (int j = 0; j < N; j += stride) { const float a = mono (p - N / 2 + j, ch); xy += a * monoB[(size_t) j]; yy += a * a; }
                return xy / std::sqrt (yy);
            };
            int64_t best = target; double bs = score (target);                 // ties keep the target position
            for (int d = -T; d <= T; d += step) { if (d == 0) continue; const double sc = score (target + d); if (sc > bs) { bs = sc; best = target + d; } }
            const int64_t coarse = best;
            for (int d = 1 - step; d < step; ++d) { if (d == 0) continue; const double sc = score (coarse + d); if (sc > bs) { bs = sc; best = coarse + d; } }
            pos = best;
            if (pos == o && std::abs (off) < 0.5) identity = true;
        }
        const int64_t newest = m, oldest = m - R + N;
        pos = std::clamp (pos, oldest + N / 2, newest - N / 2);
        for (int c = 0; c < ch; ++c)
            for (int j = 0; j < N; ++j)
                outAcc[(size_t) c][(size_t) ((o - N / 2 + j) & (R - 1))] += win[(size_t) j] * inRing[(size_t) c][(size_t) ((pos - N / 2 + j) & (R - 1))];
        if (identity)
            for (int j = 0; j < N; ++j) ++idAcc[(size_t) ((o - N / 2 + j) & (R - 1))];
        prevPos = pos; prevIdentity = identity;
    }

    float mono (int64_t p, int ch) const
    {
        const size_t k = (size_t) (p & (R - 1));
        return ch > 1 ? 0.5f * (inRing[0][k] + inRing[1][k]) : inRing[0][k];
    }

    double fs = 48000.0;
    int chans = 2, N = 1024, H = 512, T = 256, R = 1, shift = 0, maxShiftAll = 0, latency = 0;
    std::vector<float> win, monoA, monoB;
    std::vector<float> inRing[2], outAcc[2];
    std::vector<uint8_t> idAcc;
    std::vector<int64_t> hostAt;
    int64_t m = 0, prevPos = 0;
    bool prevIdentity = true;
    // capture
    BandAnalyser analyser, analyserDub;
    int aw = 1024, ringPos = 0, capFill = 0;
    std::vector<float> gRing, dRing;
    float gb[kBands] {}, db[kBands] {};
    int64_t lastFrame = 0;
    // offset maps (double buffered)
    std::vector<float> maps[2];
    int mapF0[2] {}, mapLen[2] {};
    std::atomic<int> active { 0 }, reading { -1 };
};
} // namespace xaza::val
