// XAZA PRECISION EQ - resonance mode (spectral, per band). JUCE-free, depends only on XazaDSP Core.
//
// A band in resonance mode does not filter. It defines a region of the spectrum (its type, frequency
// and Q give a weight per frequency) where narrow peaks that stand above the local spectral envelope
// are pulled down, frame by frame:
//
//   level(k)    = bin level in dBFS (a full-scale sine reads 0 dB), power averaged over ~25 ms so that the
//                 random per-bin peaks of noise do not read as resonances (stationary peaks do)
//   envelope(k) = mean of level over +-width/2 octaves around k (prefix sums, O(bins) per band)
//   excess(k)   = level(k) - envelope(k) - sensitivity
//   target(k)   = min(depth, excess * (1 - 1/ratio)) * weight(k)   (0 when excess <= 0 or level < -80 dBFS)
//
// Each band smooths its target per bin with its attack / release (per frame), the bands of one
// route are combined with max(), the result is dilated by one bin (a sine's main lobe is reduced as
// a whole) and applied as a real gain per bin (zero phase per frame).
// Routes: Stereo (linked: detection on max(|L|^2, |R|^2), same gain on both), Mid, Side, Left, Right.
// Mid/Side are derived from the L/R spectra (linear), so one STFT per channel serves every route.
//
// STFT: sqrt-Hann WOLA, hop N/4, N = 1024 (<= 50 kHz), 2048 (<= 100 kHz), 4096 above: about 21 ms of
// latency, reported only while at least one band is in resonance mode. With no excess the gains are
// exactly 1 and the output is the input delayed by N (reconstruction error ~1e-15).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::eq
{
using namespace xaza::dsp;

struct ResoBand
{
    bool on = false;
    int route = 0;          // Route: 0 Stereo, 1 Mid, 2 Side, 3 Left, 4 Right
    int shape = 0;          // 0 band (bell-like), 1 low region, 2 high region, 3 full band
    double freq = 1000.0, q = 1.0, sensDb = 6.0, widthOct = 1.0, depthDb = 6.0, ratio = 4.0, attackMs = 5.0, releaseMs = 80.0;
};

inline constexpr int resoBands = 24, resoCurvePoints = 256;

/** Weight (0..1) of a band's region at frequency f. */
inline double resoWeight (const ResoBand& b, double f)
{
    switch (b.shape)
    {
        case 1: { const double r = f / b.freq; return 1.0 / (1.0 + r * r * r * r); }
        case 2: { const double r = b.freq / std::max (f, 1.0e-9); return 1.0 / (1.0 + r * r * r * r); }
        case 3: return 1.0;
        default:
        {
            const double x = b.q * (f / b.freq - b.freq / std::max (f, 1.0e-9));
            return 1.0 / (1.0 + x * x);
        }
    }
}

inline double resoCurveFreq (int i) { return 20.0 * std::pow (1000.0, (i + 0.5) / resoCurvePoints); }

class ResonanceSuppressor
{
public:
    using Complex = std::complex<double>;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        N = fftSizeFor (fs);
        hop = N / 4;
        nb = N / 2 + 1;
        fft.prepare (N);
        win = window::hann (N, true);
        double wsum = 0.0;
        for (auto& v : win) { v = std::sqrt (v); wsum += v; }
        std::vector<double> acc ((size_t) N, 0.0);
        for (int off = 0; off < N; off += hop)
            for (int i = 0; i < N; ++i) acc[(size_t) ((i + off) % N)] += win[(size_t) i] * win[(size_t) i];
        norm = 1.0 / acc[0];
        levelScale = 2.0 / wsum;   // |X| of a sine of amplitude A at its peak bin ~ A * wsum / 2
        for (int c = 0; c < 2; ++c)
        {
            inRing[(size_t) c].assign ((size_t) N, 0.0);
            outRing[(size_t) c].assign ((size_t) N, 0.0);
            X[(size_t) c].assign ((size_t) nb, {});
        }
        frame.assign ((size_t) N, 0.0);
        for (auto& l : lev) l.assign ((size_t) nb, 0.0);
        for (auto& p : pre) p.assign ((size_t) nb + 1, 0.0);
        for (auto& r : red) r.assign ((size_t) nb, 0.0);
        for (auto& ps : psm) ps.assign ((size_t) nb, 0.0);
        powerCoef = std::exp (-(hop / fs) / 0.025);
        dil.assign ((size_t) nb, 0.0);
        for (auto& s : state) s.assign ((size_t) nb, 0.0);
        for (auto& wv : weight) wv.assign ((size_t) nb, 0.0);
        cached.fill ({});
        cachedValid.fill (false);
        for (int i = 0; i < resoCurvePoints; ++i)
            curveBin[(size_t) i] = std::clamp ((int) std::lround (resoCurveFreq (i) * N / fs), 1, nb - 2);
        running = false;
        fade = 1.0;
        fadeStep = 1.0 / std::max (1.0, 0.005 * fs);   // 5 ms
        resetStreams();
    }

    void setBands (const std::array<ResoBand, resoBands>& b) noexcept
    {
        bands = b;
        wanted = false;
        for (const auto& x : bands) wanted = wanted || x.on;
    }

    static int fftSizeFor (double sampleRate) noexcept { return sampleRate <= 50000.0 ? 1024 : (sampleRate <= 100000.0 ? 2048 : 4096); }

    /** Latency the host should compensate for the current settings. */
    int latency() const noexcept { return wanted ? N : 0; }
    int fftSize() const noexcept { return N; }
    bool isRunning() const noexcept { return running; }

    /** In place, after the IIR bands. When no band is in resonance mode this is a no-op (bit-exact). */
    void process (float* const* ch, int n) noexcept
    {
        if (! running && ! wanted && fadeIn >= 1.0) return;
        for (int i = 0; i < n; ++i)
        {
            if (wanted != running)   // switch with a 5 ms fade out of the old path; the STFT path fades in by itself
            {
                fade -= fadeStep;
                if (fade <= 0.0) { running = wanted; fade = 1.0; resetStreams(); if (! running) fadeIn = 0.0; }
            }
            if (! running)
            {
                const double g = wanted ? fade : (fadeIn = std::min (1.0, fadeIn + fadeStep));
                for (int c = 0; c < channels; ++c) ch[c][i] = (float) (ch[c][i] * g);
                continue;
            }
            const double g = wanted ? 1.0 : fade;
            for (int c = 0; c < channels; ++c)
            {
                inRing[(size_t) c][(size_t) w] = ch[c][i];
                const double y = outRing[(size_t) c][(size_t) w];
                outRing[(size_t) c][(size_t) w] = 0.0;
                ch[c][i] = (float) (y * g);
            }
            w = (w + 1) % N;
            if (++count == hop) { count = 0; runFrame(); }
        }
    }

    std::array<std::atomic<float>, resoCurvePoints> curveDb {};   // live reduction (dB, <= 0), max over routes
    std::array<std::atomic<float>, resoBands> bandDb {};           // deepest reduction of each band (dB, <= 0)

private:
    void resetStreams() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (inRing[(size_t) c].begin(), inRing[(size_t) c].end(), 0.0);
            std::fill (outRing[(size_t) c].begin(), outRing[(size_t) c].end(), 0.0);
        }
        for (auto& s : state) std::fill (s.begin(), s.end(), 0.0);
        for (auto& ps : psm) std::fill (ps.begin(), ps.end(), 0.0);
        w = count = 0;
    }

    void updateWeights (int b) noexcept
    {
        // region weights per bin: recomputed only when the band's shape, frequency or Q changes
        if (cachedValid[(size_t) b] && exactlyEqual (cached[(size_t) b].freq, bands[(size_t) b].freq)
            && exactlyEqual (cached[(size_t) b].q, bands[(size_t) b].q) && cached[(size_t) b].shape == bands[(size_t) b].shape) return;
        auto& wt = weight[(size_t) b];
        for (int k = 0; k < nb; ++k) wt[(size_t) k] = (k == 0 || k == nb - 1) ? 0.0 : resoWeight (bands[(size_t) b], k * fs / N);
        cached[(size_t) b] = bands[(size_t) b];
        cachedValid[(size_t) b] = true;
    }

    void runFrame() noexcept
    {
        for (int c = 0; c < channels; ++c)
        {
            const auto& ring = inRing[(size_t) c];
            for (int k = 0; k < N; ++k) frame[(size_t) k] = ring[(size_t) ((w + k) % N)] * win[(size_t) k];
            fft.forwardReal (frame.data(), X[(size_t) c].data());
        }
        const bool stereo = channels == 2;

        // which routes are in use
        std::array<bool, 5> used {};
        for (const auto& b : bands)
            if (b.on && (stereo || b.route == 0 || b.route == 1 || b.route == 3)) used[(size_t) b.route] = true;

        // level spectra (dBFS) and prefix sums for each used route
        const auto& L = X[0];
        const auto& R = X[stereo ? 1 : 0];
        for (int r = 0; r < 5; ++r)
        {
            std::fill (red[(size_t) r].begin(), red[(size_t) r].end(), 0.0);
            auto& sm = psm[(size_t) r];
            if (! used[(size_t) r]) { std::fill (sm.begin(), sm.end(), 0.0); continue; }
            auto& lv = lev[(size_t) r];
            auto& ps = pre[(size_t) r];
            ps[0] = 0.0;
            for (int k = 0; k < nb; ++k)
            {
                double p = 0.0;
                const Complex l = L[(size_t) k], rr = R[(size_t) k];
                switch (r)
                {
                    case 0: p = stereo ? std::max (std::norm (l), std::norm (rr)) : std::norm (l); break;
                    case 1: p = stereo ? std::norm (0.5 * (l + rr)) : std::norm (l); break;
                    case 2: p = std::norm (0.5 * (l - rr)); break;
                    case 3: p = std::norm (l); break;
                    default: p = std::norm (rr); break;
                }
                double& q = sm[(size_t) k];
                q = p + powerCoef * (q - p);
                lv[(size_t) k] = 10.0 * std::log10 (q * levelScale * levelScale + 1.0e-30);
                ps[(size_t) k + 1] = ps[(size_t) k] + lv[(size_t) k];
            }
        }

        const double frameSec = hop / fs;
        for (int bi = 0; bi < resoBands; ++bi)
        {
            const auto& b = bands[(size_t) bi];
            auto& st = state[(size_t) bi];
            if (! b.on || ! used[(size_t) b.route])
            {
                std::fill (st.begin(), st.end(), 0.0);
                bandDb[(size_t) bi].store (0.0f, std::memory_order_relaxed);
                continue;
            }
            updateWeights (bi);
            const auto& lv = lev[(size_t) b.route];
            const auto& ps = pre[(size_t) b.route];
            const auto& wt = weight[(size_t) bi];
            auto& rd = red[(size_t) b.route];
            const double half = std::exp2 (0.5 * std::clamp (b.widthOct, 0.1, 4.0));
            const double slope = 1.0 - 1.0 / std::max (1.0, b.ratio);
            const double depth = std::max (0.0, b.depthDb);
            const double aAtt = std::exp (-frameSec / std::max (1.0e-4, b.attackMs * 0.001));
            const double aRel = std::exp (-frameSec / std::max (1.0e-4, b.releaseMs * 0.001));
            double deepest = 0.0;
            for (int k = 1; k < nb - 1; ++k)
            {
                double target = 0.0;
                const double wk = wt[(size_t) k];
                if (wk > 1.0e-4 && lv[(size_t) k] > -80.0)
                {
                    int lo = (int) std::floor (k / half), hi = (int) std::ceil (k * half);
                    if (hi - lo < 4) { lo = k - 2; hi = k + 2; }
                    lo = std::max (1, lo); hi = std::min (nb - 2, hi);
                    const double env = (ps[(size_t) hi + 1] - ps[(size_t) lo]) / (hi - lo + 1);
                    const double excess = lv[(size_t) k] - env - b.sensDb;
                    if (excess > 0.0) target = std::min (depth, excess * slope) * wk;
                }
                double s = st[(size_t) k];
                s = target + (target > s ? aAtt : aRel) * (s - target);
                if (std::abs (s - target) < 1.0e-6) s = target;   // settles exactly (no excess -> gain exactly 1)
                st[(size_t) k] = s;
                rd[(size_t) k] = std::max (rd[(size_t) k], s);
                deepest = std::max (deepest, s);
            }
            bandDb[(size_t) bi].store ((float) -deepest, std::memory_order_relaxed);
        }

        // dilate by one bin and turn into linear gains
        for (int r = 0; r < 5; ++r)
        {
            if (! used[(size_t) r]) continue;
            auto& rd = red[(size_t) r];
            for (int k = 0; k < nb; ++k)
            {
                double m = rd[(size_t) k];
                if (k > 0) m = std::max (m, rd[(size_t) k - 1]);
                if (k < nb - 1) m = std::max (m, rd[(size_t) k + 1]);
                dil[(size_t) k] = m;
            }
            for (int k = 0; k < nb; ++k) rd[(size_t) k] = dil[(size_t) k] > 0.0 ? std::pow (10.0, -dil[(size_t) k] / 20.0) : 1.0;
            // keep dB for the display in lev (no longer needed this frame)
            for (int k = 0; k < nb; ++k) lev[(size_t) r][(size_t) k] = dil[(size_t) k];
        }

        // apply: Mid/Side first, then Stereo (linked) and Left/Right
        auto& XL = X[0];
        auto& XR = X[1];
        for (int k = 0; k < nb; ++k)
        {
            if (stereo)
            {
                Complex l = XL[(size_t) k], r = XR[(size_t) k];
                if (used[1] || used[2])
                {
                    const Complex m = 0.5 * (l + r) * (used[1] ? red[1][(size_t) k] : 1.0);
                    const Complex s = 0.5 * (l - r) * (used[2] ? red[2][(size_t) k] : 1.0);
                    l = m + s; r = m - s;
                }
                const double gs = used[0] ? red[0][(size_t) k] : 1.0;
                XL[(size_t) k] = l * gs * (used[3] ? red[3][(size_t) k] : 1.0);
                XR[(size_t) k] = r * gs * (used[4] ? red[4][(size_t) k] : 1.0);
            }
            else
            {
                double g = 1.0;
                for (int r : { 0, 1, 3 }) if (used[(size_t) r]) g *= red[(size_t) r][(size_t) k];
                XL[(size_t) k] *= g;
            }
        }

        for (int c = 0; c < channels; ++c)
        {
            fft.inverseReal (X[(size_t) c].data(), frame.data());
            auto& o = outRing[(size_t) c];
            for (int k = 0; k < N; ++k) o[(size_t) ((w + k) % N)] += frame[(size_t) k] * win[(size_t) k] * norm;
        }

        // display: max reduction over routes at log-spaced points
        if (++displayFrames >= 2)
        {
            displayFrames = 0;
            for (int i = 0; i < resoCurvePoints; ++i)
            {
                double m = 0.0;
                for (int r = 0; r < 5; ++r) if (used[(size_t) r]) m = std::max (m, lev[(size_t) r][(size_t) curveBin[(size_t) i]]);
                curveDb[(size_t) i].store ((float) -m, std::memory_order_relaxed);
            }
        }
    }

    double fs = 48000.0, powerCoef = 0.8, norm = 1.0, levelScale = 1.0, fade = 1.0, fadeIn = 1.0, fadeStep = 0.01;
    int channels = 2, N = 1024, hop = 256, nb = 513, w = 0, count = 0, displayFrames = 0;
    bool running = false, wanted = false;
    Fft fft;
    std::vector<double> win, frame, dil;
    std::array<std::vector<double>, 2> inRing, outRing;
    std::array<std::vector<Complex>, 2> X;
    std::array<std::vector<double>, 5> lev, pre, red, psm;
    std::array<std::vector<double>, resoBands> state, weight;
    std::array<ResoBand, resoBands> bands {}, cached {};
    std::array<bool, resoBands> cachedValid {};
    std::array<int, resoCurvePoints> curveBin {};
};
} // namespace xaza::eq
