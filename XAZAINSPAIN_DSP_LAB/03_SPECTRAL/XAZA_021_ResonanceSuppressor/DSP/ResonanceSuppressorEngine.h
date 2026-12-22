// XAZA RESONANCE SUPPRESSOR (catalogue 021) - DSP engine. C++20, no JUCE, no allocation in process().
// Dynamic spectral suppression of narrow peaks that stand above the local spectral envelope, frame by frame
// (same detector as Precision EQ's resonance mode, here as a dedicated, single-region processor):
//
//   level(k)    = bin level in dBFS (a full-scale sine reads 0 dB), power averaged over ~25 ms so the random
//                 per-bin peaks of noise do not read as resonances (stationary peaks do)
//   envelope(k) = mean of level over +-Width/2 octaves around k (prefix sums)
//   excess(k)   = level(k) - envelope(k) - Selectivity
//   target(k)   = min(Depth, excess * Amount) * weight(k) * tilt(k)   (0 when excess <= 0 or level < -80 dBFS)
//   weight(k)   = 4th-order band-pass between Low and High; tilt = (f / 1 kHz)^(Tilt / 6.02) clamped to 0..2
//   smoothed per bin with Attack / Release (per frame), dilated by one bin, applied as a real gain (zero phase).
// Detection: Stereo (linked, max(|L|^2, |R|^2), one gain for both), Mid/Side (independent), Mid only, Side only.
// STFT: sqrt-Hann WOLA, hop N/4, N = 1024 (<= 50 kHz), 2048 (<= 100 kHz), 4096 above. Latency N (constant).
// With no excess the gains are exactly 1 and the output is the input delayed by N (error ~1e-15 in double).
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::reso
{
using namespace xaza::dsp;

enum class Detection { Stereo = 0, MidSide = 1, MidOnly = 2, SideOnly = 3 };

struct Params
{
    double depthDb = 6.0;          // 0 .. 24: maximum reduction
    double amount = 0.75;          // 0 .. 1: fraction of the excess removed (1 - 1/ratio)
    double selectivityDb = 6.0;    // 0 .. 24: how far above the envelope a peak must be
    double widthOct = 1.0;         // 0.25 .. 3: envelope width (smaller = only very narrow peaks)
    double attackMs = 5.0;         // 1 .. 100
    double releaseMs = 80.0;       // 10 .. 1000
    double lowHz = 100.0, highHz = 16000.0;
    double tiltDbOct = 0.0;        // -6 .. +6: more (+) or less (-) reduction towards the highs
    Detection detection = Detection::Stereo;
    double mix = 1.0;
    bool delta = false;
    double outputDb = 0.0;
};

inline constexpr int curvePoints = 256;
inline double curveFreq (int i) { return 20.0 * std::pow (1000.0, (i + 0.5) / curvePoints); }

/** Region weight (0..1) at f. */
inline double regionWeight (const Params& p, double f) noexcept
{
    const double lo = f / std::max (1.0, p.lowHz), hi = std::max (1.0, p.highHz) / std::max (f, 1.0e-9);
    const double a = lo * lo * lo * lo, b = hi * hi * hi * hi;
    const double tilt = std::clamp (std::pow (std::max (f, 1.0) / 1000.0, p.tiltDbOct / 6.0206), 0.0, 2.0);
    return a / (1.0 + a) * b / (1.0 + b) * tilt;
}

class Engine
{
public:
    using Complex = std::complex<double>;

    std::array<std::atomic<float>, curvePoints> reductionDb {};   // live reduction (dB, <= 0), max over paths
    std::array<std::atomic<float>, curvePoints> spectrumDb {};    // input level (dBFS, ~25 ms average)
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, maxReductionDb { 0.0f };

    static int fftSizeFor (double sampleRate) noexcept { return sampleRate <= 50000.0 ? 1024 : (sampleRate <= 100000.0 ? 2048 : 4096); }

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
        levelScale = 2.0 / wsum;
        for (int c = 0; c < 2; ++c)
        {
            inRing[(size_t) c].assign ((size_t) N, 0.0);
            outRing[(size_t) c].assign ((size_t) N, 0.0);
            X[(size_t) c].assign ((size_t) nb, {});
        }
        frame.assign ((size_t) N, 0.0);
        for (int r = 0; r < 2; ++r)
        {
            lev[(size_t) r].assign ((size_t) nb, 0.0); pre[(size_t) r].assign ((size_t) nb + 1, 0.0);
            gainDb[(size_t) r].assign ((size_t) nb, 0.0); state[(size_t) r].assign ((size_t) nb, 0.0); psm[(size_t) r].assign ((size_t) nb, 0.0);
        }
        dil.assign ((size_t) nb, 0.0);
        weight.assign ((size_t) nb, 0.0);
        powerCoef = std::exp (-(hop / fs) / 0.025);
        for (int i = 0; i < curvePoints; ++i) curveBin[(size_t) i] = std::clamp ((int) std::lround (curveFreq (i) * N / fs), 1, nb - 2);
        smMix.prepare (fs, 0.02, p.mix); smOut.prepare (fs, 0.02, p.outputDb);
        weightsValid = false;
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c) { std::fill (inRing[(size_t) c].begin(), inRing[(size_t) c].end(), 0.0); std::fill (outRing[(size_t) c].begin(), outRing[(size_t) c].end(), 0.0); }
        for (auto& s : state) std::fill (s.begin(), s.end(), 0.0);
        for (auto& s : psm) std::fill (s.begin(), s.end(), 0.0);
        w = count = 0;
    }

    int latency() const noexcept { return N; }

    void setParams (const Params& np) noexcept
    {
        if (! exactlyEqual (np.lowHz, p.lowHz) || ! exactlyEqual (np.highHz, p.highHz) || ! exactlyEqual (np.tiltDbOct, p.tiltDbOct)) weightsValid = false;
        p = np;
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smMix.snap (std::clamp (np.mix, 0.0, 1.0)); smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
    }

    /** In place, stereo or mono (ch[1] may be null). Output delayed by latency(). */
    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        for (int i = 0; i < n; ++i)
        {
            const double mix = smMix.next(), g = smOut.next();
            for (int c = 0; c < channels; ++c)
            {
                const double dry = inRing[(size_t) c][(size_t) w];   // input from N samples ago
                inRing[(size_t) c][(size_t) w] = ch[c][i];
                const double wet = outRing[(size_t) c][(size_t) w];
                outRing[(size_t) c][(size_t) w] = 0.0;
                const double y = (p.delta ? wet - dry : dry + mix * (wet - dry)) * g;
                ch[c][i] = (float) y;
                outPk = std::max (outPk, std::abs ((float) y));
            }
            w = (w + 1) % N;
            if (++count == hop) { count = 0; runFrame(); }
        }
        inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        outputPeakDb.store ((float) gainToDb (outPk, -120.0));
    }

private:
    void runFrame() noexcept
    {
        for (int c = 0; c < channels; ++c)
        {
            const auto& ring = inRing[(size_t) c];
            for (int k = 0; k < N; ++k) frame[(size_t) k] = ring[(size_t) ((w + k) % N)] * win[(size_t) k];
            fft.forwardReal (frame.data(), X[(size_t) c].data());
        }
        if (! weightsValid)
        {
            for (int k = 0; k < nb; ++k) weight[(size_t) k] = (k == 0 || k == nb - 1) ? 0.0 : regionWeight (p, k * fs / N);
            weightsValid = true;
        }
        const bool stereo = channels == 2;
        const auto det = stereo ? p.detection : Detection::Stereo;
        // path 0: Stereo-linked or Mid; path 1: Side (MidSide / SideOnly)
        const bool use0 = det != Detection::SideOnly, use1 = stereo && (det == Detection::MidSide || det == Detection::SideOnly);
        const auto& L = X[0];
        const auto& R = X[stereo ? 1 : 0];
        const double frameSec = hop / fs;
        const double aAtt = std::exp (-frameSec / (std::clamp (p.attackMs, 1.0, 100.0) * 0.001));
        const double aRel = std::exp (-frameSec / (std::clamp (p.releaseMs, 10.0, 1000.0) * 0.001));
        const double half = std::exp2 (0.5 * std::clamp (p.widthOct, 0.25, 3.0));
        const double depth = std::clamp (p.depthDb, 0.0, 24.0), amount = std::clamp (p.amount, 0.0, 1.0), sens = std::clamp (p.selectivityDb, 0.0, 24.0);
        double deepest = 0.0;

        for (int r = 0; r < 2; ++r)
        {
            auto& gd = gainDb[(size_t) r];
            auto& st = state[(size_t) r];
            if (! (r == 0 ? use0 : use1)) { std::fill (gd.begin(), gd.end(), 0.0); std::fill (st.begin(), st.end(), 0.0); continue; }
            auto& lv = lev[(size_t) r]; auto& ps = pre[(size_t) r]; auto& sm = psm[(size_t) r];
            ps[0] = 0.0;
            for (int k = 0; k < nb; ++k)
            {
                const Complex l = L[(size_t) k], rr = R[(size_t) k];
                double pw;
                if (r == 1) pw = std::norm (0.5 * (l - rr));
                else if (! stereo) pw = std::norm (l);
                else if (det == Detection::Stereo) pw = std::max (std::norm (l), std::norm (rr));
                else pw = std::norm (0.5 * (l + rr));
                double& q = sm[(size_t) k];
                q = pw + powerCoef * (q - pw);
                lv[(size_t) k] = 10.0 * std::log10 (q * levelScale * levelScale + 1.0e-30);
                ps[(size_t) k + 1] = ps[(size_t) k] + lv[(size_t) k];
            }
            for (int k = 1; k < nb - 1; ++k)
            {
                double target = 0.0;
                const double wk = weight[(size_t) k];
                if (wk > 1.0e-4 && lv[(size_t) k] > -80.0)
                {
                    int lo = (int) std::floor (k / half), hi = (int) std::ceil (k * half);
                    if (hi - lo < 4) { lo = k - 2; hi = k + 2; }
                    lo = std::max (1, lo); hi = std::min (nb - 2, hi);
                    const double env = (ps[(size_t) hi + 1] - ps[(size_t) lo]) / (hi - lo + 1);
                    const double excess = lv[(size_t) k] - env - sens;
                    if (excess > 0.0) target = std::min (depth, excess * amount * wk);
                }
                double s = st[(size_t) k];
                s = target + (target > s ? aAtt : aRel) * (s - target);
                if (std::abs (s - target) < 1.0e-6) s = target;
                st[(size_t) k] = s;
            }
            st[0] = st[(size_t) nb - 1] = 0.0;
            for (int k = 0; k < nb; ++k)
            {
                double m = st[(size_t) k];
                if (k > 0) m = std::max (m, st[(size_t) k - 1]);
                if (k < nb - 1) m = std::max (m, st[(size_t) k + 1]);
                gd[(size_t) k] = m;
                deepest = std::max (deepest, m);
            }
        }

        auto lin = [] (double db) { return db > 0.0 ? std::pow (10.0, -db / 20.0) : 1.0; };
        auto& XL = X[0]; auto& XR = X[1];
        for (int k = 0; k < nb; ++k)
        {
            if (! stereo) { XL[(size_t) k] *= lin (gainDb[0][(size_t) k]); continue; }
            if (det == Detection::Stereo)
            {
                const double gg = lin (gainDb[0][(size_t) k]);
                XL[(size_t) k] *= gg; XR[(size_t) k] *= gg;
            }
            else
            {
                const Complex m = 0.5 * (XL[(size_t) k] + XR[(size_t) k]) * (use0 ? lin (gainDb[0][(size_t) k]) : 1.0);
                const Complex s = 0.5 * (XL[(size_t) k] - XR[(size_t) k]) * (use1 ? lin (gainDb[1][(size_t) k]) : 1.0);
                XL[(size_t) k] = m + s; XR[(size_t) k] = m - s;
            }
        }
        for (int c = 0; c < channels; ++c)
        {
            fft.inverseReal (X[(size_t) c].data(), frame.data());
            auto& o = outRing[(size_t) c];
            for (int k = 0; k < N; ++k) o[(size_t) ((w + k) % N)] += frame[(size_t) k] * win[(size_t) k] * norm;
        }
        maxReductionDb.store ((float) -deepest, std::memory_order_relaxed);
        if (++displayFrames >= 2)
        {
            displayFrames = 0;
            const int specPath = use0 ? 0 : 1;
            for (int i = 0; i < curvePoints; ++i)
            {
                const int b = curveBin[(size_t) i];
                reductionDb[(size_t) i].store ((float) -std::max (gainDb[0][(size_t) b], gainDb[1][(size_t) b]), std::memory_order_relaxed);
                spectrumDb[(size_t) i].store ((float) lev[(size_t) specPath][(size_t) b], std::memory_order_relaxed);
            }
        }
    }

    double fs = 48000.0, powerCoef = 0.8, norm = 1.0, levelScale = 1.0;
    int channels = 2, N = 1024, hop = 256, nb = 513, w = 0, count = 0, displayFrames = 0;
    bool weightsValid = false;
    Params p;
    Fft fft;
    std::vector<double> win, frame, dil, weight;
    std::array<std::vector<double>, 2> inRing, outRing;
    std::array<std::vector<Complex>, 2> X;
    std::array<std::vector<double>, 2> lev, pre, gainDb, state, psm;
    std::array<int, curvePoints> curveBin {};
    LinearSmoother smMix;
    GainSmoother smOut;
};
} // namespace xaza::reso
