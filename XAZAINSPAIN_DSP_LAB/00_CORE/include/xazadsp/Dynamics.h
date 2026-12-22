// XazaDSP Core - envelope followers, level detectors, delay lines, lookahead peak limiter.
#pragma once
#include "Common.h"

namespace xaza::dsp
{
/** Peak envelope follower: instantaneous |x| with separate attack / release one-poles (seconds = 63 % time). */
class PeakEnvelope
{
public:
    void prepare (double sampleRate, double attackS, double releaseS) noexcept
    {
        fs = sampleRate; setTimes (attackS, releaseS); env = 0.0;
    }
    void setTimes (double attackS, double releaseS) noexcept { aA = timeConstantCoeff (attackS, fs); aR = timeConstantCoeff (releaseS, fs); }
    double process (double x) noexcept
    {
        const double v = std::abs (x);
        env = v + (v > env ? aA : aR) * (env - v);
        return env;
    }
    void reset() noexcept { env = 0.0; }
    double value() const noexcept { return env; }
private:
    double fs = 48000.0, aA = 0.0, aR = 0.0, env = 0.0;
};

/** Exact sliding-window RMS (rectangular window of windowS seconds). Running sum in double,
    re-summed every window to bound rounding drift. */
class RmsDetector
{
public:
    void prepare (double sampleRate, double windowS)
    {
        len = std::max (1, (int) std::lround (sampleRate * windowS));
        buf.assign ((size_t) len, 0.0);
        reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0); sum = 0.0; pos = 0; }
    double process (double x) noexcept
    {
        const double p = x * x;
        sum += p - buf[(size_t) pos];
        buf[(size_t) pos] = p;
        if (++pos == len)
        {
            pos = 0;
            sum = 0.0;
            for (double v : buf) sum += v;
        }
        return std::sqrt (std::max (0.0, sum / len));
    }
private:
    std::vector<double> buf;
    double sum = 0.0;
    int len = 1, pos = 0;
};

/** Hybrid detector: blend between peak (0) and RMS (1) envelopes, both in linear amplitude. */
class HybridDetector
{
public:
    void prepare (double sampleRate, double attackS, double releaseS, double rmsWindowS)
    {
        peak.prepare (sampleRate, attackS, releaseS);
        rms.prepare (sampleRate, rmsWindowS);
    }
    double process (double x, double rmsAmount) noexcept
    {
        const double p = peak.process (x), r = rms.process (x) * std::numbers::sqrt2;   // sine RMS*sqrt2 == peak
        return p + rmsAmount * (r - p);
    }
private:
    PeakEnvelope peak;
    RmsDetector rms;
};

/** Fixed integer delay (latency compensation / lookahead). Max delay set in prepare(). */
class DelayLine
{
public:
    void prepare (int channels, int maxDelay)
    {
        cap = std::max (1, maxDelay + 1);
        buf.assign ((size_t) std::max (1, channels), std::vector<float> ((size_t) cap, 0.0f));
        pos.assign (buf.size(), 0);
        delay = std::min (delay, cap - 1);
    }
    void setDelay (int d) noexcept { delay = std::clamp (d, 0, cap - 1); }
    int getDelay() const noexcept { return delay; }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); std::fill (pos.begin(), pos.end(), 0); }
    float process (int ch, float x) noexcept
    {
        auto& b = buf[(size_t) ch];
        auto& p = pos[(size_t) ch];
        b[(size_t) p] = x;
        int r = p - delay; if (r < 0) r += cap;
        const float y = b[(size_t) r];
        if (++p == cap) p = 0;
        return y;
    }
private:
    std::vector<std::vector<float>> buf;
    std::vector<int> pos;
    int cap = 1, delay = 0;
};

/** Sliding-window minimum over the last `window` samples (monotonic deque in a fixed ring, O(1) amortised). */
class MovingMin
{
public:
    void prepare (int window)
    {
        w = std::max (1, window);
        vals.assign ((size_t) (w + 1), 0.0);
        idx.assign ((size_t) (w + 1), 0);
        reset();
    }
    void reset() noexcept { head = tail = 0; count = 0; t = 0; }
    double process (double v) noexcept
    {
        const int cap = w + 1;
        while (count > 0)
        {
            int back = tail - 1; if (back < 0) back += cap;
            if (vals[(size_t) back] >= v) { tail = back; --count; } else break;
        }
        vals[(size_t) tail] = v; idx[(size_t) tail] = t;
        tail = (tail + 1) % cap; ++count;
        while (idx[(size_t) head] <= t - w) { head = (head + 1) % cap; --count; }
        ++t;
        return vals[(size_t) head];
    }
private:
    std::vector<double> vals;
    std::vector<long long> idx;
    int w = 1, head = 0, tail = 0, count = 0;
    long long t = 0;
};

/** Lookahead peak limiter with a provable no-overshoot guarantee on the detected level:
        gd[n]  = min(1, ceiling / d[n])                 (d = detector, e.g. true-peak estimate)
        gm[n]  = min(gd[n-L .. n])                      (moving minimum, L+1 samples)
        gr[n]  = min(gm[n], release(gr[n-1]))           (exponential release towards 1)
        g[n]   = mean(gr[n-L+1 .. n])                   (box smoothing, L samples)
    Every averaged term is <= gd[n-L], so the output x[n-L] * g[n] never exceeds the ceiling at the detector.
    Latency L. Channels are linked (one gain). */
class LookaheadLimiter
{
public:
    void prepare (double sampleRate, int channels, double lookaheadS, double releaseS)
    {
        fs = sampleRate;
        L = std::max (1, (int) std::lround (lookaheadS * sampleRate));
        minFilt.prepare (L + 1);
        box.assign ((size_t) L, 1.0);
        delay.prepare (channels, L);
        delay.setDelay (L);
        setRelease (releaseS);
        reset();
    }
    void setRelease (double releaseS) noexcept { aR = timeConstantCoeff (releaseS, fs); }
    void setCeiling (double linear) noexcept { ceiling = linear; }
    int latency() const noexcept { return L; }
    void reset()
    {
        minFilt.reset(); std::fill (box.begin(), box.end(), 1.0); boxSum = L; boxPos = 0; gr = 1.0; delay.reset(); lastGain = 1.0;
    }

    /** detector >= 0 for the newest frame; returns the gain to apply to the frame delayed by latency(). */
    double computeGain (double detector) noexcept
    {
        const double gd = detector > ceiling ? ceiling / detector : 1.0;
        const double gm = minFilt.process (gd);
        gr = std::min (gm, 1.0 + aR * (gr - 1.0));
        boxSum += gr - box[(size_t) boxPos];
        box[(size_t) boxPos] = gr;
        if (++boxPos == L) { boxPos = 0; boxSum = 0.0; for (double v : box) boxSum += v; }
        lastGain = std::min (1.0, boxSum / L);
        return lastGain;
    }
    float delaySample (int ch, float x) noexcept { return delay.process (ch, x); }
    double gain() const noexcept { return lastGain; }

private:
    double fs = 48000.0, aR = 0.0, ceiling = 1.0, gr = 1.0, boxSum = 1.0, lastGain = 1.0;
    int L = 1, boxPos = 0;
    MovingMin minFilt;
    std::vector<double> box;
    DelayLine delay;
};

/** Static compressor gain computer with soft knee (Giannoulis, Massberg, Reiss, JAES 2012). Returns gain in dB (<= 0). */
inline double compressorGainDb (double levelDb, double thresholdDb, double ratio, double kneeDb) noexcept
{
    const double over = levelDb - thresholdDb;
    if (kneeDb > 0.0 && 2.0 * std::abs (over) <= kneeDb)
        return (1.0 / ratio - 1.0) * (over + kneeDb * 0.5) * (over + kneeDb * 0.5) / (2.0 * kneeDb);
    return over > 0.0 ? (1.0 / ratio - 1.0) * over : 0.0;
}
} // namespace xaza::dsp
