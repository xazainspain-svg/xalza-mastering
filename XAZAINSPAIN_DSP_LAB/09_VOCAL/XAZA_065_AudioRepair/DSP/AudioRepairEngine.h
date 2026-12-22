// XAZA AUDIO REPAIR - engine (catalogue 065). Original implementation, functional inspiration only.
// Real-time repair chain per channel:
//   1) De-clip: runs of samples at/over the clip level are redrawn with a cubic through the neighbouring slopes.
//   2) De-click: impulsive samples are found where both the forward and the backward LPC residual are far above the
//      block's robust residual level; the gap is filled by forward/backward LPC extrapolation, cross-faded.
//   3) De-hum: narrow notches at the mains frequency and its harmonics.
//   4) De-noise: STFT Wiener gain (decision-directed SNR) against a learned or adaptively tracked noise spectrum,
//      limited by the Reduction floor.
// Stages 1-2 work on blocks with look-ahead; every stage that is off passes audio untouched, and with all stages off
// the output is the exactly delayed input.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace xaza::rep
{
inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

struct Settings
{
    bool declip = false;   float clipLevelDb = -0.3f;
    bool declick = false;  float clickSensitivity = 50.0f;      // 0..100
    bool dehum = false;    float humHz = 50.0f; int humHarmonics = 6;
    bool denoise = false;  float reductionDb = 12.0f; float noiseSensitivityDb = 0.0f; bool adaptive = false; bool learn = false;
    bool listenRemoved = false;
};

/** LPC by autocorrelation + Levinson-Durbin on an already windowed signal. a[0..order-1]: x[n] ~ sum a[k] x[n-1-k]. */
inline bool lpc (const float* xw, int n, int order, double* a, std::vector<double>& work)
{
    work.assign ((size_t) order + 1, 0.0);
    for (int lag = 0; lag <= order; ++lag)
    {
        double s = 0;
        for (int i = lag; i < n; ++i) s += (double) xw[i] * xw[i - lag];
        work[(size_t) lag] = s;
    }
    if (work[0] <= 1e-20) return false;
    work[0] *= 1.0 + 1e-9;   // white-noise correction
    double err = work[0];
    double tmp[64];
    for (int k = 0; k < order; ++k) a[k] = 0.0;
    for (int i = 0; i < order; ++i)
    {
        double acc = work[(size_t) i + 1];
        for (int j = 0; j < i; ++j) acc -= a[j] * work[(size_t) (i - j)];
        const double kk = acc / err;
        for (int j = 0; j < i; ++j) tmp[j] = a[j] - kk * a[i - 1 - j];
        for (int j = 0; j < i; ++j) a[j] = tmp[j];
        a[i] = kk;
        err *= (1.0 - kk * kk);
        if (err <= 0) return false;
    }
    return true;
}

class RepairEngine
{
public:
    static constexpr int K = 512, LA = 128, C = 256, Order = 16, MaxClick = 48, MaxClip = 64;
    std::atomic<int> clicksFixed { 0 }, clipsFixed { 0 };

    // spectrum display (channel 0, dB) and noise profile; written by the audio thread, read by the UI
    std::vector<float> dispIn, dispOut, dispNoise;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate; chans = std::clamp (numChannels, 1, 2);
        N = nextPow2 ((int) std::lround (fs * 0.0427));          // 2048 at 48 kHz
        bins = N / 2 + 1;
        R = nextPow2 (K + LA + C + 4 * MaxClip + 64);
        for (auto& ch : chs)
        {
            ch.ring.assign ((size_t) R, 0.0f);
            ch.stft.prepare (N, N / 4);
            ch.noise.assign ((size_t) bins, 0.0); ch.learnAcc.assign ((size_t) bins, 0.0);
            ch.smooth.assign ((size_t) bins, 0.0); ch.smooth2.assign ((size_t) bins, 0.0); ch.smoothFl.assign ((size_t) bins, 0.0); ch.lastPow.assign ((size_t) bins, 0.0); ch.prevClean.assign ((size_t) bins, 0.0); ch.gain.assign ((size_t) bins, 1.0);
            ch.dry.assign ((size_t) nextPow2 (K + LA + N + 8), 0.0f);
            ch.tdOut.assign ((size_t) nextPow2 (N + 8), 0.0f);
        }
        win.resize ((size_t) (C + K + LA)); winW.resize (win.size()); lpcWin.resize (win.size());
        for (size_t j = 0; j < lpcWin.size(); ++j) lpcWin[j] = (float) (0.5 - 0.5 * std::cos (dsp::twoPi * (double) j / (double) (lpcWin.size() - 1)));
        dispIn.assign ((size_t) bins, -120.0f); dispOut.assign ((size_t) bins, -120.0f); dispNoise.assign ((size_t) bins, -120.0f);
        reset();
    }

    int getLatency() const { return K + LA + N; }
    int numBins() const { return bins; }
    double sampleRate() const { return fs; }
    bool hasProfile() const { return chs[0].profileFrames > 0; }

    void reset()
    {
        for (auto& ch : chs)
        {
            std::fill (ch.ring.begin(), ch.ring.end(), 0.0f);
            std::fill (ch.dry.begin(), ch.dry.end(), 0.0f);
            std::fill (ch.tdOut.begin(), ch.tdOut.end(), 0.0f);
            ch.stft.reset();
            for (auto& b : ch.hum) b.reset();
            std::fill (ch.smooth.begin(), ch.smooth.end(), 0.0); std::fill (ch.prevClean.begin(), ch.prevClean.end(), 0.0);
            std::fill (ch.gain.begin(), ch.gain.end(), 1.0);
            if (ch.profileFrames == 0) std::fill (ch.noise.begin(), ch.noise.end(), 0.0);
            ch.minTrack.assign ((size_t) bins, 1e30); ch.trackFrames = 0;
            std::fill (ch.smooth2.begin(), ch.smooth2.end(), 0.0); std::fill (ch.smoothFl.begin(), ch.smoothFl.end(), 0.0); std::fill (ch.lastPow.begin(), ch.lastPow.end(), 0.0); ch.est.assign ((size_t) bins, 0.0); ch.valid.assign ((size_t) bins, 0);
        }
        n = 0; nextBlock = 0; dryPos = 0; wetMix = 0.0f; humMix = 0.0f;
        humBuiltHz = -1.0f; humBuiltH = -1;
    }

    void clearProfile() { for (auto& ch : chs) { std::fill (ch.noise.begin(), ch.noise.end(), 0.0); std::fill (ch.learnAcc.begin(), ch.learnAcc.end(), 0.0); ch.profileFrames = 0; ch.learnFrames = 0; } }
    /** noise profile (power per bin, channel c) for saving / restoring. */
    const std::vector<double>& profile (int c) const { return chs[(size_t) c].noise; }
    void setProfile (int c, const std::vector<double>& p)
    {
        auto& ch = chs[(size_t) c];
        if ((int) p.size() != bins) return;
        ch.noise = p; ch.profileFrames = 1;
    }

    void process (float* const* io, int numCh, int len, const Settings& s)
    {
        const int ch = std::min (numCh, chans);
        settings = s;
        if (s.dehum && (std::abs (s.humHz - humBuiltHz) > 1e-6f || s.humHarmonics != humBuiltH)) buildHum (s.humHz, s.humHarmonics);
        const float humStep = 1.0f / (float) (0.02 * fs), wetStep = humStep;
        int done = 0;
        while (done < len)
        {
            // advance up to the next block boundary of the time-domain stage
            const int64_t due = nextBlock + K + LA;
            const int take = (int) std::min<int64_t> (len - done, due - n);
            for (int c = 0; c < ch; ++c)
            {
                auto& st = chs[(size_t) c];
                for (int i = 0; i < take; ++i) st.ring[(size_t) ((n + i) & (R - 1))] = io[c][done + i];
            }
            for (int i = 0; i < take; ++i)
            {
                const int64_t outIdx = n + i - (K + LA);
                const float hm = humMix, wm = wetMix;
                for (int c = 0; c < ch; ++c)
                {
                    auto& st = chs[(size_t) c];
                    const float xin = io[c][done + i];
                    // dry path delayed by the whole latency
                    const size_t dmask = st.dry.size() - 1;
                    st.dry[(size_t) ((dryPos + i) & (int64_t) dmask)] = xin;
                    const float dryOut = st.dry[(size_t) ((dryPos + i - getLatency()) & (int64_t) dmask)];
                    float y = outIdx >= 0 ? st.ring[(size_t) (outIdx & (R - 1))] : 0.0f;
                    if (hm > 0.0f)
                    {
                        double h = y;
                        for (int k = 0; k < humBuiltH; ++k) h = st.hum[(size_t) k].process (h);
                        y += hm * ((float) h - y);
                    }
                    else for (int k = 0; k < humBuiltH; ++k) st.hum[(size_t) k].reset();
                    // STFT stage (always running so it can fade in); with wet = 0 its output is not used
                    float z;
                    st.stft.process (&y, &z, 1, [this, c] (dsp::Stft::Complex* b, int nb) { spectral (c, b, nb); });
                    // the time-domain-repaired signal delayed by the STFT latency, for the wet = 0 path
                    const int64_t tmask = (int64_t) st.tdOut.size() - 1;
                    st.tdOut[(size_t) ((dryPos + i) & tmask)] = y;
                    const float yDelayed = st.tdOut[(size_t) ((dryPos + i - N) & tmask)];
                    float out = wm <= 0.0f ? yDelayed : (wm >= 1.0f ? z : yDelayed + wm * (z - yDelayed));
                    if (! (s.declip || s.declick || s.dehum || s.denoise || hm > 0.0f || wm > 0.0f)) out = dryOut;
                    io[c][done + i] = s.listenRemoved ? dryOut - out : out;
                }
                humMix = std::clamp (humMix + (s.dehum ? humStep : -humStep), 0.0f, 1.0f);
                wetMix = std::clamp (wetMix + (s.denoise ? wetStep : -wetStep), 0.0f, 1.0f);
            }
            n += take; dryPos += take; done += take;
            if (n == due)
            {
                for (int c = 0; c < ch; ++c) timeDomainBlock (c, nextBlock, s);
                nextBlock += K;
            }
        }
    }

private:
    struct Chan
    {
        std::vector<float> ring, dry, tdOut;
        dsp::Stft stft;
        dsp::Biquad hum[16];
        std::vector<double> noise, learnAcc, smooth, smooth2, smoothFl, lastPow, prevClean, gain, minTrack, est;
        std::vector<uint8_t> valid;
        int trackFrames = 0;
        int profileFrames = 0, learnFrames = 0;
    };

    float& at (Chan& ch, int64_t i) { return ch.ring[(size_t) (i & (R - 1))]; }

    void buildHum (float hz, int harmonics)
    {
        humBuiltHz = hz; humBuiltH = std::clamp (harmonics, 1, 16);
        for (int k = 0; k < humBuiltH; ++k)
        {
            const double f = hz * (k + 1);
            dsp::BiquadCoeffs c;
            if (f < 0.45 * fs)
            {
                const double w0 = dsp::twoPi * f / fs, bw = 2.0;                  // 2 Hz wide notches
                const double q = f / bw, alpha = std::sin (w0) / (2 * q), a0 = 1 + alpha;
                c.b0 = 1 / a0; c.b1 = -2 * std::cos (w0) / a0; c.b2 = 1 / a0; c.a1 = -2 * std::cos (w0) / a0; c.a2 = (1 - alpha) / a0;
            }
            for (auto& ch : chs) ch.hum[(size_t) k].setCoeffs (c);
        }
    }

    void timeDomainBlock (int c, int64_t p, const Settings& s)
    {
        auto& ch = chs[(size_t) c];
        if (s.declip) declip (ch, p, s);
        if (s.declick) declick (ch, p, s);
    }

    void declip (Chan& ch, int64_t p, const Settings& s)
    {
        const float thr = (float) std::pow (10.0, s.clipLevelDb / 20.0) * 0.999f;
        for (int64_t i = p; i < p + K; ++i)
        {
            if (std::abs (at (ch, i)) < thr || std::abs (at (ch, i - 1)) >= thr) continue;
            int64_t e = i;
            while (e + 1 < p + K + LA - 3 && e - i < MaxClip && std::abs (at (ch, e + 1)) >= thr && (at (ch, e + 1) > 0) == (at (ch, i) > 0)) ++e;
            if (e == i || e - i >= MaxClip) { i = e; continue; }        // single samples are not clipping; too long: leave
            // cubic Hermite from (i-1) to (e+1) with the outside slopes
            const double y0 = at (ch, i - 1), y1 = at (ch, e + 1);
            const double m0 = y0 - at (ch, i - 2), m1 = at (ch, e + 2) - y1;
            const double L = (double) (e - i + 2);
            const float sign = at (ch, i) > 0 ? 1.0f : -1.0f;
            for (int64_t k = i; k <= e; ++k)
            {
                const double t = (double) (k - (i - 1)) / L, t2 = t * t, t3 = t2 * t;
                const double v = (2 * t3 - 3 * t2 + 1) * y0 + (t3 - 2 * t2 + t) * m0 * L + (-2 * t3 + 3 * t2) * y1 + (t3 - t2) * m1 * L;
                at (ch, k) = sign * std::max ((float) std::abs (v), std::abs (at (ch, k)));
            }
            clipsFixed.fetch_add (1, std::memory_order_relaxed);
            i = e;
        }
    }

    void declick (Chan& ch, int64_t p, const Settings& s)
    {
        const int len = C + K + LA;
        for (int j = 0; j < len; ++j) win[(size_t) j] = at (ch, p - C + j);
        for (int j = 0; j < len; ++j) winW[(size_t) j] = win[(size_t) j] * lpcWin[(size_t) j];
        double a[Order];
        if (! lpc (winW.data(), len, Order, a, work)) return;
        // forward and backward residual over the block (+ look-ahead for regions that cross the end)
        const int span = K + LA - Order;
        res.resize ((size_t) span); resB.resize ((size_t) span);
        for (int j = 0; j < span; ++j)
        {
            const int idx = C + j;
            double f = win[(size_t) idx], b = win[(size_t) idx];
            for (int k = 0; k < Order; ++k) { f -= a[k] * win[(size_t) (idx - 1 - k)]; b -= a[k] * win[(size_t) (idx + 1 + k)]; }
            res[(size_t) j] = (float) f; resB[(size_t) j] = (float) b;
        }
        mad.assign (res.begin(), res.begin() + K);
        for (auto& v : mad) v = std::abs (v);
        std::nth_element (mad.begin(), mad.begin() + K / 2, mad.end());
        double rms = 0; for (int j = C; j < C + K; ++j) rms += (double) win[(size_t) j] * win[(size_t) j];
        rms = std::sqrt (rms / K);
        const double sigma = 1.4826 * mad[(size_t) K / 2];
        const double T = 12.0 - 0.08 * std::clamp (s.clickSensitivity, 0.0f, 100.0f);        // 12 .. 4 sigma
        const double thr = std::max (T * sigma, 2e-3 * rms + 1e-6);
        // 1) find the click regions
        int nReg = 0;
        int regS[64], regE[64];
        // a click starts where the forward residual jumps (it stays high for Order samples after the click) and ends
        // where the backward residual falls back (it is high for Order samples before the click)
        for (int j = 0; j < K && nReg < 64; ++j)
        {
            if (! (std::abs (res[(size_t) j]) > thr && j + 1 < span && (std::abs (resB[(size_t) j]) > thr || std::abs (resB[(size_t) j + 1]) > thr))) continue;
            int lastAny = j, e = j;
            for (int g = j; g < span && g <= lastAny + Order + 2; ++g)
            {
                const bool f = std::abs (res[(size_t) g]) > thr, b = std::abs (resB[(size_t) g]) > thr;
                if (f || b) lastAny = g;
                if (b) e = g;
            }
            const int s0 = std::max (0, j - 3), e0 = e + 2;
            if (e0 - s0 + 1 <= MaxClick && C + e0 + Order < len) { regS[nReg] = s0; regE[nReg] = e0; ++nReg; }
            j = e0;
        }
        if (nReg == 0) return;
        // 2) refit the predictor without the clicks (they would dominate the autocorrelation)
        for (int r = 0; r < nReg; ++r) for (int q = regS[r]; q <= regE[r]; ++q) winW[(size_t) (C + q)] = 0.0f;
        if (! lpc (winW.data(), len, Order, a, work)) return;
        // 3) least-squares AR interpolation: the missing samples minimise the prediction-error energy around them
        double rb[Order + 1];
        {
            double b[Order + 1]; b[0] = 1.0; for (int k = 0; k < Order; ++k) b[k + 1] = -a[k];
            for (int l = 0; l <= Order; ++l) { double q = 0; for (int k = 0; k + l <= Order; ++k) q += b[k] * b[k + l]; rb[l] = q; }
        }
        for (int r = 0; r < nReg; ++r)
        {
            const int s0 = regS[r], e0 = regE[r], L = e0 - s0 + 1;
            double M[MaxClick * MaxClick], v[MaxClick];
            for (int m = 0; m < L; ++m)
            {
                for (int q = 0; q < L; ++q) M[m * L + q] = std::abs (m - q) <= Order ? rb[std::abs (m - q)] : 0.0;
                double acc = 0;
                for (int d = 1; d <= Order; ++d)
                {
                    if (m - d < 0) acc += rb[d] * win[(size_t) (C + s0 + m - d)];
                    if (m + d >= L) acc += rb[d] * win[(size_t) (C + s0 + m + d)];
                }
                v[m] = -acc;
            }
            // Cholesky (M is symmetric positive definite)
            bool ok = true;
            for (int c2 = 0; c2 < L && ok; ++c2)
            {
                double d = M[c2 * L + c2];
                for (int k = 0; k < c2; ++k) d -= M[c2 * L + k] * M[c2 * L + k];
                if (! (d > 1e-12)) { ok = false; break; }
                d = std::sqrt (d); M[c2 * L + c2] = d;
                for (int rr = c2 + 1; rr < L; ++rr)
                {
                    double q = M[rr * L + c2];
                    for (int k = 0; k < c2; ++k) q -= M[rr * L + k] * M[c2 * L + k];
                    M[rr * L + c2] = q / d;
                }
            }
            if (! ok) continue;
            for (int m = 0; m < L; ++m) { double q = v[m]; for (int k = 0; k < m; ++k) q -= M[m * L + k] * v[k]; v[m] = q / M[m * L + m]; }
            for (int m = L - 1; m >= 0; --m) { double q = v[m]; for (int k = m + 1; k < L; ++k) q -= M[k * L + m] * v[k]; v[m] = q / M[m * L + m]; }
            for (int q = 0; q < L; ++q)
            {
                const float val = (float) v[q];
                win[(size_t) (C + s0 + q)] = val;
                at (ch, p + s0 + q) = val;
            }
            clicksFixed.fetch_add (1, std::memory_order_relaxed);
        }
    }

    void spectral (int c, dsp::Stft::Complex* b, int nb)
    {
        auto& ch = chs[(size_t) c];
        const auto& s = settings;
        const double scale = 1.0 / ((double) N * N);
        // noise estimate: learning, adaptive tracking or the stored profile
        if (s.learn)
        {
            for (int k = 0; k < nb; ++k) ch.learnAcc[(size_t) k] += std::norm (b[k]) * scale;
            ++ch.learnFrames;
            for (int k = 0; k < nb; ++k) ch.noise[(size_t) k] = ch.learnAcc[(size_t) k] / ch.learnFrames;
            ch.profileFrames = ch.learnFrames;
        }
        else { ch.learnFrames = 0; std::fill (ch.learnAcc.begin(), ch.learnAcc.end(), 0.0); }
        const double hopSec = (N / 4) / fs;
        // adaptive estimate: per-bin power and its frame-to-frame change, smoothed over 200 ms. Noise power in a bin
        // jumps from frame to frame (change ~ the mean itself), a steady or slowly moving partial hardly changes. The minimum of the smoothed power is
        // followed down at once and up at 3 dB/s only while the bin fluctuates like noise; bins that never did take
        // the estimate of the nearest noise-like bin. A factor of 1.5 corrects the minimum to the mean.
        const double aSm = std::exp (-hopSec / 0.05), aFl = std::exp (-hopSec / 0.2), rise = std::pow (10.0, 3.0 * hopSec / 10.0);
        const bool warm = ++ch.trackFrames > (int) (3.0 * 0.2 / hopSec);
        for (int k = 0; k < nb; ++k)
        {
            const double pw = std::norm (b[k]) * scale;
            auto& sm = ch.smooth[(size_t) k]; auto& s2 = ch.smooth2[(size_t) k];
            const double dev = pw - ch.lastPow[(size_t) k];
            ch.lastPow[(size_t) k] = pw;
            sm = aSm * sm + (1 - aSm) * pw;
            s2 = aFl * s2 + (1 - aFl) * 0.5 * dev * dev;
            ch.smoothFl[(size_t) k] = aFl * ch.smoothFl[(size_t) k] + (1 - aFl) * pw;
            auto& mt = ch.minTrack[(size_t) k];
            const bool noiseLike = warm && s2 > 0.4 * ch.smoothFl[(size_t) k] * ch.smoothFl[(size_t) k];
            if (noiseLike) { mt = ch.valid[(size_t) k] ? std::min (sm, mt * rise) : sm; ch.valid[(size_t) k] = 1; }
            else if (ch.valid[(size_t) k] && sm < mt) mt = sm;
        }
        {
            int last = -1;
            for (int k = 0; k < nb; ++k)
            {
                if (ch.valid[(size_t) k]) { ch.est[(size_t) k] = ch.minTrack[(size_t) k] * 1.5; last = k; }
                else ch.est[(size_t) k] = last >= 0 ? ch.minTrack[(size_t) last] * 1.5 : -1.0;
            }
            last = -1;
            for (int k = nb - 1; k >= 0; --k)
            {
                if (ch.valid[(size_t) k]) last = k;
                else if (last >= 0 && (ch.est[(size_t) k] < 0 || ch.minTrack[(size_t) last] * 1.5 < ch.est[(size_t) k])) ch.est[(size_t) k] = ch.minTrack[(size_t) last] * 1.5;
            }
            for (int k = 0; k < nb; ++k) if (ch.est[(size_t) k] < 0) ch.est[(size_t) k] = 0.0;
        }
        const bool active = s.denoise && (s.adaptive || ch.profileFrames > 0) && ! s.learn;
        const double floorG = std::pow (10.0, -std::max (0.0f, s.reductionDb) / 20.0), beta = std::pow (10.0, s.noiseSensitivityDb / 10.0);
        for (int k = 0; k < nb; ++k)
        {
            const double pw = std::norm (b[k]) * scale;
            double g = 1.0;
            if (active)
            {
                const double nz = beta * (s.adaptive ? ch.est[(size_t) k] : ch.noise[(size_t) k]) + 1e-30;
                const double post = pw / nz;
                const double xi = 0.96 * ch.prevClean[(size_t) k] / nz + (1.0 - 0.96) * std::max (post - 1.0, 0.0);
                g = std::max (floorG, xi / (1.0 + xi));
                ch.prevClean[(size_t) k] = g * g * pw;
            }
            else ch.prevClean[(size_t) k] = pw;
            ch.gain[(size_t) k] = g;
        }
        for (int k = 0; k < nb; ++k)
        {
            const double g = active ? (0.25 * ch.gain[(size_t) std::max (0, k - 1)] + 0.5 * ch.gain[(size_t) k] + 0.25 * ch.gain[(size_t) std::min (nb - 1, k + 1)]) : 1.0;
            if (c == 0)
            {
                const double pw = std::norm (b[k]) * scale;
                dispIn[(size_t) k] = (float) (10.0 * std::log10 (pw + 1e-14));
                dispOut[(size_t) k] = (float) (10.0 * std::log10 (pw * g * g + 1e-14));
                dispNoise[(size_t) k] = (float) (10.0 * std::log10 ((s.adaptive ? ch.est[(size_t) k] : ch.noise[(size_t) k]) + 1e-14));
            }
            b[k] *= g;
        }
    }

    double fs = 48000.0;
    int chans = 2, N = 2048, bins = 1025, R = 2048;
    Chan chs[2];
    Settings settings;
    std::vector<float> win, winW, lpcWin, res, resB, mad;
    std::vector<double> work;
    int64_t n = 0, nextBlock = 0, dryPos = 0;
    float wetMix = 0.0f, humMix = 0.0f, humBuiltHz = -1.0f;
    int humBuiltH = 0;
};
} // namespace xaza::rep
