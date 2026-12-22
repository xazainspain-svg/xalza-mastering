// XAZA TONAL BALANCE (catalogue 022) - DSP engine. C++20, no JUCE, no allocation in process().
// Adaptive tonal processor: measures the long-term spectral balance in 1/3-octave bands and moves it,
// slowly and within limits, towards a target tilt. Original design for the XAZAINSPAIN DSP Lab.
//
//   P(band)     = power of the linked (L+R power mean) spectrum in each 1/3-octave band (fractional bin overlap,
//                 so white noise reads exactly +3.01 dB/oct), averaged over Speed seconds (power domain)
//   deviation   = 10 log10 P - Tilt * log2(f / 1 kHz); its region-weighted mean is removed (only the SHAPE is corrected,
//                 not the level), then it is smoothed across +-Resolution/2 octaves
//   correction  = clamp(-Amount * deviation, -MaxCut, +MaxBoost) * region weight, glided (100 ms) per band
//   bin gain    = correction interpolated in log-frequency between band centres, real (zero phase)
// The analysis freezes while the signal is below Gate (silence does not drag the curve) or while Hold is on.
// STFT: sqrt-Hann WOLA, hop N/4, N = 2048 (<= 50 kHz), 4096 (<= 100 kHz), 8192 above (~23/21 Hz bins). Latency N.
// With Amount 0 every gain is exactly 1 and the output is the input delayed by N.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::tonal
{
using namespace xaza::dsp;

struct Params
{
    double amount = 0.5;            // 0 .. 1
    double tiltDbOct = -3.0;        // -6 .. +3: target slope of the 1/3-octave band levels (0 = pink noise)
    double maxBoostDb = 4.0;        // 0 .. 12
    double maxCutDb = 6.0;          // 0 .. 12
    double speedSec = 3.0;          // 0.2 .. 20: analysis averaging
    double resolutionOct = 1.0;     // 0.33 .. 3: smoothing of the correction across frequency
    double lowHz = 30.0, highHz = 18000.0;
    double gateDb = -50.0;          // -80 .. -20 dBFS: region level below which the analysis freezes
    bool hold = false;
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

    // display (relaxed atomics, written once per frame)
    std::array<std::atomic<float>, maxBands> measuredDb {};   // measured band level (dB), region mean aligned to the target
    std::array<std::atomic<float>, maxBands> targetDb {};     // target tilt, region mean 0
    std::array<std::atomic<float>, maxBands> appliedDb {};    // correction being applied
    std::atomic<int> numBandsUsed { 0 };
    std::atomic<bool> gateOpen { false };
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    static int fftSizeFor (double sampleRate) noexcept { return sampleRate <= 50000.0 ? 2048 : (sampleRate <= 100000.0 ? 4096 : 8192); }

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
        powScale = (2.0 / wsum) * (2.0 / wsum) * 0.5;   // full-scale sine in one bin -> 0.5 (mean square)
        for (int c = 0; c < 2; ++c) { inRing[(size_t) c].assign ((size_t) N, 0.0); outRing[(size_t) c].assign ((size_t) N, 0.0); X[(size_t) c].assign ((size_t) nb, {}); }
        frame.assign ((size_t) N, 0.0);
        binGain.assign ((size_t) nb, 1.0);
        // bands below Nyquist, with fractional bin overlaps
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
        // per-bin interpolation between band centres (log frequency)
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
        for (int c = 0; c < 2; ++c) { std::fill (inRing[(size_t) c].begin(), inRing[(size_t) c].end(), 0.0); std::fill (outRing[(size_t) c].begin(), outRing[(size_t) c].end(), 0.0); }
        avg.fill (0.0); applied.fill (0.0); primed = false;
        std::fill (binGain.begin(), binGain.end(), 1.0);
        w = count = 0;
    }

    int latency() const noexcept { return N; }
    int numBands() const noexcept { return bands; }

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

    /** Current applied correction (dB) of band b (for tests and display). */
    double appliedBandDb (int b) const noexcept { return applied[(size_t) b]; }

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
    }

private:
    struct Ov { int bin; double w; };

    void runFrame() noexcept
    {
        for (int c = 0; c < channels; ++c)
        {
            const auto& ring = inRing[(size_t) c];
            for (int k = 0; k < N; ++k) frame[(size_t) k] = ring[(size_t) ((w + k) % N)] * win[(size_t) k];
            fft.forwardReal (frame.data(), X[(size_t) c].data());
        }
        const auto& L = X[0];
        const auto& R = X[channels == 2 ? 1 : 0];
        const double frameSec = hop / fs;

        // 1. band powers and the gate (mean band power in the region)
        std::array<double, maxBands> bp {}, wt {};
        double gateSum = 0.0, gateW = 0.0;
        for (int b = 0; b < bands; ++b)
        {
            double s = 0.0;
            for (const auto& o : overlap[(size_t) b]) s += o.w * 0.5 * (std::norm (L[(size_t) o.bin]) + std::norm (R[(size_t) o.bin]));
            bp[(size_t) b] = s * powScale;
            wt[(size_t) b] = regionWeight (p, bandCentre (b));
            gateSum += wt[(size_t) b] * bp[(size_t) b]; gateW += wt[(size_t) b];
        }
        const bool open = 10.0 * std::log10 (gateSum + 1.0e-30) > std::clamp (p.gateDb, -80.0, -20.0);   // region level (mean square, dBFS)
        gateOpen.store (open, std::memory_order_relaxed);
        if (open && ! p.hold)
        {
            if (! primed) { for (int b = 0; b < bands; ++b) avg[(size_t) b] = bp[(size_t) b]; primed = true; }
            const double a = 1.0 - std::exp (-frameSec / std::clamp (p.speedSec, 0.2, 20.0));
            for (int b = 0; b < bands; ++b) avg[(size_t) b] += a * (bp[(size_t) b] - avg[(size_t) b]);
        }

        // 2. deviation from the target tilt, region mean removed, smoothed across bands
        std::array<double, maxBands> dev {}, sm {}, tgt {};
        double mean = 0.0, mw = 0.0;
        for (int b = 0; b < bands; ++b)
        {
            tgt[(size_t) b] = std::clamp (p.tiltDbOct, -6.0, 3.0) * std::log2 (bandCentre (b) / 1000.0);
            dev[(size_t) b] = 10.0 * std::log10 (avg[(size_t) b] + 1.0e-20) - tgt[(size_t) b];
            mean += wt[(size_t) b] * dev[(size_t) b]; mw += wt[(size_t) b];
        }
        mean = mw > 0.0 ? mean / mw : 0.0;
        const double halfBands = 1.5 * std::clamp (p.resolutionOct, 0.33, 3.0);   // +-resolution/2 octaves in bands
        for (int b = 0; b < bands; ++b)
        {
            double s = 0.0, sw = 0.0;
            for (int j = std::max (0, b - (int) halfBands - 1); j <= std::min (bands - 1, b + (int) halfBands + 1); ++j)
            {
                const double tri = std::max (0.0, 1.0 - std::abs (j - b) / (halfBands + 1.0)) * wt[(size_t) j];
                s += tri * (dev[(size_t) j] - mean); sw += tri;
            }
            sm[(size_t) b] = sw > 1.0e-9 ? s / sw : 0.0;
        }

        // 3. correction, limits, glide
        const double amount = primed ? std::clamp (p.amount, 0.0, 1.0) : 0.0;
        const double boost = std::clamp (p.maxBoostDb, 0.0, 12.0), cut = std::clamp (p.maxCutDb, 0.0, 12.0);
        const double glide = std::exp (-frameSec / 0.1);
        for (int b = 0; b < bands; ++b)
        {
            const double target = std::clamp (-amount * sm[(size_t) b], -cut, boost) * wt[(size_t) b];
            double& c = applied[(size_t) b];
            c = target + glide * (c - target);
            if (std::abs (c - target) < 1.0e-7) c = target;
        }

        // 4. per-bin gains and synthesis
        bool any = false;
        for (int b = 0; b < bands; ++b) any = any || applied[(size_t) b] != 0.0;
        for (int k = 0; k < nb; ++k)
        {
            double gk = 1.0;
            if (any)
            {
                const int i0 = interpBand[(size_t) k]; const double t = interpFrac[(size_t) k];
                gk = std::pow (10.0, ((1.0 - t) * applied[(size_t) i0] + t * applied[(size_t) i0 + 1]) / 20.0);
            }
            binGain[(size_t) k] = gk;
        }
        for (int c = 0; c < channels; ++c)
        {
            auto& Xc = X[(size_t) c];
            if (any) for (int k = 0; k < nb; ++k) Xc[(size_t) k] *= binGain[(size_t) k];
            fft.inverseReal (Xc.data(), frame.data());
            auto& o = outRing[(size_t) c];
            for (int k = 0; k < N; ++k) o[(size_t) ((w + k) % N)] += frame[(size_t) k] * win[(size_t) k] * norm;
        }

        double tmean = 0.0;
        for (int b = 0; b < bands; ++b) tmean += mw > 0.0 ? wt[(size_t) b] * tgt[(size_t) b] / mw : 0.0;
        for (int b = 0; b < bands; ++b)
        {
            measuredDb[(size_t) b].store ((float) (primed ? dev[(size_t) b] - mean + tgt[(size_t) b] - tmean : tgt[(size_t) b] - tmean), std::memory_order_relaxed);
            targetDb[(size_t) b].store ((float) (tgt[(size_t) b] - tmean), std::memory_order_relaxed);
            appliedDb[(size_t) b].store ((float) applied[(size_t) b], std::memory_order_relaxed);
        }
    }

    double fs = 48000.0, norm = 1.0, powScale = 1.0;
    int channels = 2, N = 2048, hop = 512, nb = 1025, w = 0, count = 0, bands = 0;
    bool primed = false;
    Params p;
    Fft fft;
    std::vector<double> win, frame, binGain, interpFrac;
    std::vector<int> interpBand;
    std::array<std::vector<double>, 2> inRing, outRing;
    std::array<std::vector<Complex>, 2> X;
    std::array<std::vector<Ov>, maxBands> overlap;
    std::array<double, maxBands> avg {}, applied {};
    LinearSmoother smMix;
    GainSmoother smOut;
};
} // namespace xaza::tonal
