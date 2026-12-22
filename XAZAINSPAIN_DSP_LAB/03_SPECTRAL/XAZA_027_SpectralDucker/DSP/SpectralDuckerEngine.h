// XAZA SPECTRAL DUCKER (catalogue 027) - DSP engine. C++20, no JUCE, no allocation in process().
// Sidechain-driven spectral ducking: the main signal is turned down only in the frequency regions where the
// sidechain (e.g. a vocal) has energy, so both stay audible without a broadband level drop. Original design.
//
//   S(band)    = sidechain power (mean of L/R) in 1/3-octave bands (fractional bin overlap), in dBFS
//   e(band)    = S smoothed with Attack (rising) / Release (falling), per STFT frame, in dB
//   r(band)    = clamp((e - Threshold) * Amount, 0, Range) * region weight, widened over +-Resolution/2 octaves (max-kernel)
//   bin gain   = -r interpolated in log-frequency between band centres, real (zero phase), applied to the main signal
// STFT: sqrt-Hann WOLA, hop N/4, N = 1024 (<= 50 kHz), 2048 (<= 100 kHz), 4096 above (~47 Hz bins). Latency N.
// Without sidechain (null or below Threshold) every gain is exactly 1: output = main input delayed by N.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::duck
{
using namespace xaza::dsp;

struct Params
{
    double amount = 0.5;            // 0 .. 1: dB of cut per dB of sidechain above Threshold
    double thresholdDb = -50.0;     // -80 .. 0 dBFS (sidechain band level)
    double rangeDb = 9.0;           // 0 .. 24
    double attackMs = 10.0;         // 1 .. 200
    double releaseMs = 150.0;       // 10 .. 2000
    double resolutionOct = 0.67;    // 0.33 .. 3: smoothing of the cut across frequency
    double lowHz = 60.0, highHz = 16000.0;
    double mix = 1.0;
    bool delta = false;
    double outputDb = 0.0;
};

inline constexpr int maxBands = 31;
inline double bandCentre (int b) { return 20.0 * std::exp2 (b / 3.0); }

inline double regionWeight (const Params& p, double f) noexcept
{
    const double lo = f / std::max (1.0, p.lowHz), hi = std::max (1.0, p.highHz) / std::max (f, 1.0e-9);
    const double a = lo * lo * lo * lo, b = hi * hi * hi * hi;
    return a / (1.0 + a) * b / (1.0 + b);
}

class Engine
{
public:
    using Complex = std::complex<double>;

    std::array<std::atomic<float>, maxBands> sidechainDb {};   // smoothed sidechain band level (dBFS)
    std::array<std::atomic<float>, maxBands> mainDb {};        // main band level (dBFS), display
    std::array<std::atomic<float>, maxBands> cutDb {};         // cut applied (dB, <= 0)
    std::atomic<int> numBandsUsed { 0 };
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, sidechainPeakDb { -120.0f };

    static int fftSizeFor (double sampleRate) noexcept { return sampleRate <= 50000.0 ? 1024 : (sampleRate <= 100000.0 ? 2048 : 4096); }

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        N = fftSizeFor (fs); hop = N / 4; nb = N / 2 + 1;
        fft.prepare (N);
        win = window::hann (N, true);
        double wsum = 0.0;
        for (auto& v : win) { v = std::sqrt (v); wsum += v; }
        std::vector<double> acc ((size_t) N, 0.0);
        for (int off = 0; off < N; off += hop)
            for (int i = 0; i < N; ++i) acc[(size_t) ((i + off) % N)] += win[(size_t) i] * win[(size_t) i];
        norm = 1.0 / acc[0];
        powScale = (2.0 / wsum) * (2.0 / wsum) * 0.5;
        for (int c = 0; c < 2; ++c)
        {
            inRing[(size_t) c].assign ((size_t) N, 0.0); outRing[(size_t) c].assign ((size_t) N, 0.0); scRing[(size_t) c].assign ((size_t) N, 0.0);
            X[(size_t) c].assign ((size_t) nb, {}); S[(size_t) c].assign ((size_t) nb, {});
        }
        frame.assign ((size_t) N, 0.0);
        binGain.assign ((size_t) nb, 1.0);
        const double df = fs / N;
        bands = 0;
        for (int b = 0; b < maxBands && bandCentre (b) * std::exp2 (1.0 / 6.0) < 0.5 * fs; ++b) bands = b + 1;
        for (int b = 0; b < bands; ++b)
        {
            auto& ov = overlap[(size_t) b];
            ov.clear();
            const double lo = bandCentre (b) * std::exp2 (-1.0 / 6.0), hi = bandCentre (b) * std::exp2 (1.0 / 6.0);
            for (int k = std::max (1, (int) std::floor (lo / df)); k <= std::min (nb - 1, (int) std::ceil (hi / df)); ++k)
            {
                const double a = std::max (lo, (k - 0.5) * df), e = std::min (hi, (k + 0.5) * df);
                if (e > a) ov.push_back ({ k, (e - a) / df });
            }
        }
        interpBand.assign ((size_t) nb, 0); interpFrac.assign ((size_t) nb, 0.0);
        for (int k = 0; k < nb; ++k)
        {
            const double pos = std::clamp (3.0 * std::log2 (std::max (k * df, 1.0) / 20.0), 0.0, (double) (bands - 1));
            const int i0 = std::min ((int) pos, bands - 2);
            interpBand[(size_t) k] = i0; interpFrac[(size_t) k] = pos - i0;
        }
        numBandsUsed.store (bands);
        smMix.prepare (fs, 0.02, p.mix); smOut.prepare (fs, 0.02, p.outputDb);
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (inRing[(size_t) c].begin(), inRing[(size_t) c].end(), 0.0);
            std::fill (outRing[(size_t) c].begin(), outRing[(size_t) c].end(), 0.0);
            std::fill (scRing[(size_t) c].begin(), scRing[(size_t) c].end(), 0.0);
        }
        env.fill (-200.0); cut.fill (0.0);
        w = count = 0;
    }

    int latency() const noexcept { return N; }
    int numBands() const noexcept { return bands; }
    double cutBandDb (int b) const noexcept { return cut[(size_t) b]; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smMix.snap (std::clamp (np.mix, 0.0, 1.0)); smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
    }

    /** main: in place (ch[1] may be null for mono). sc: sidechain channels (nullptr = no sidechain); scChannels 1 or 2. */
    void process (float* const* ch, const float* const* sc, int scChannels, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f, scPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        const int scc = sc == nullptr ? 0 : std::clamp (scChannels, 1, 2);
        for (int i = 0; i < n; ++i)
        {
            const double mix = smMix.next(), g = smOut.next();
            for (int c = 0; c < 2; ++c)
            {
                double s = 0.0;
                if (scc > 0) { const float v = sc[std::min (c, scc - 1)][i]; s = std::isfinite (v) ? (double) v : 0.0; scPk = std::max (scPk, (float) std::abs (s)); }
                scRing[(size_t) c][(size_t) w] = s;
            }
            for (int c = 0; c < channels; ++c)
            {
                const double dry = inRing[(size_t) c][(size_t) w];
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
        sidechainPeakDb.store ((float) gainToDb (scPk, -120.0));
    }

private:
    struct Ov { int bin; double w; };

    double bandPower (const std::vector<Complex>& A, const std::vector<Complex>& B, int b) const noexcept
    {
        double s = 0.0;
        for (const auto& o : overlap[(size_t) b]) s += o.w * 0.5 * (std::norm (A[(size_t) o.bin]) + std::norm (B[(size_t) o.bin]));
        return s * powScale;
    }

    void runFrame() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            if (c < channels)
            {
                const auto& ring = inRing[(size_t) c];
                for (int k = 0; k < N; ++k) frame[(size_t) k] = ring[(size_t) ((w + k) % N)] * win[(size_t) k];
                fft.forwardReal (frame.data(), X[(size_t) c].data());
            }
            const auto& sr = scRing[(size_t) c];
            for (int k = 0; k < N; ++k) frame[(size_t) k] = sr[(size_t) ((w + k) % N)] * win[(size_t) k];
            fft.forwardReal (frame.data(), S[(size_t) c].data());
        }
        const double frameSec = hop / fs;
        const double aAtt = std::exp (-frameSec / (std::clamp (p.attackMs, 1.0, 200.0) * 0.001));
        const double aRel = std::exp (-frameSec / (std::clamp (p.releaseMs, 10.0, 2000.0) * 0.001));
        const double thr = std::clamp (p.thresholdDb, -80.0, 0.0), amount = std::clamp (p.amount, 0.0, 1.0), range = std::clamp (p.rangeDb, 0.0, 24.0);

        std::array<double, maxBands> raw {}, wt {};
        for (int b = 0; b < bands; ++b)
        {
            const double lv = 10.0 * std::log10 (bandPower (S[0], S[1], b) + 1.0e-30);
            double& e = env[(size_t) b];
            e = lv > e ? lv + aAtt * (e - lv) : lv + aRel * (e - lv);
            wt[(size_t) b] = regionWeight (p, bandCentre (b));
            raw[(size_t) b] = e > thr ? std::min (range, (e - thr) * amount) * wt[(size_t) b] : 0.0;
        }
        const double halfBands = 1.5 * std::clamp (p.resolutionOct, 0.33, 3.0);
        bool any = false;
        for (int b = 0; b < bands; ++b)
        {
            // spread with a triangular max-kernel: a cut widens over +-Resolution/2 octaves but keeps its depth
            double m = 0.0;
            for (int j = std::max (0, b - (int) halfBands - 1); j <= std::min (bands - 1, b + (int) halfBands + 1); ++j)
                m = std::max (m, raw[(size_t) j] * std::max (0.0, 1.0 - std::abs (j - b) / (halfBands + 1.0)));
            cut[(size_t) b] = std::min (range, m);
            any = any || cut[(size_t) b] > 0.0;
        }
        for (int k = 0; k < nb; ++k)
        {
            double gk = 1.0;
            if (any)
            {
                const int i0 = interpBand[(size_t) k]; const double t = interpFrac[(size_t) k];
                const double c = (1.0 - t) * cut[(size_t) i0] + t * cut[(size_t) i0 + 1];
                gk = c > 0.0 ? std::pow (10.0, -c / 20.0) : 1.0;
            }
            binGain[(size_t) k] = gk;
        }
        const auto& M1 = X[(size_t) (channels > 1 ? 1 : 0)];
        for (int b = 0; b < bands; ++b)   // display: main band level before the cut
            mainDb[(size_t) b].store ((float) std::max (-120.0, 10.0 * std::log10 (bandPower (X[0], M1, b) + 1.0e-30)), std::memory_order_relaxed);
        for (int c = 0; c < channels; ++c)
        {
            auto& Xc = X[(size_t) c];
            if (any) for (int k = 0; k < nb; ++k) Xc[(size_t) k] *= binGain[(size_t) k];
            fft.inverseReal (Xc.data(), frame.data());
            auto& o = outRing[(size_t) c];
            for (int k = 0; k < N; ++k) o[(size_t) ((w + k) % N)] += frame[(size_t) k] * win[(size_t) k] * norm;
        }
        for (int b = 0; b < bands; ++b)
        {
            sidechainDb[(size_t) b].store ((float) std::max (-120.0, env[(size_t) b]), std::memory_order_relaxed);
            cutDb[(size_t) b].store ((float) -cut[(size_t) b], std::memory_order_relaxed);
        }
    }

    double fs = 48000.0, norm = 1.0, powScale = 1.0;
    int channels = 2, N = 1024, hop = 256, nb = 513, w = 0, count = 0, bands = 0;
    Params p;
    Fft fft;
    std::vector<double> win, frame, binGain, interpFrac;
    std::vector<int> interpBand;
    std::array<std::vector<double>, 2> inRing, outRing, scRing;
    std::array<std::vector<Complex>, 2> X, S;
    std::array<std::vector<Ov>, maxBands> overlap;
    std::array<double, maxBands> env {}, cut {};
    LinearSmoother smMix;
    GainSmoother smOut;
};
} // namespace xaza::duck
