// XAZA BASS STEREO (catalogue 053) - DSP engine. C++20, no JUCE, no allocation in process().
// Stereo width per frequency band, aimed at the low end (latency 0):
//
//   M = (L+R)/2, S = (L-R)/2. Both go through the same 4-band LR4 tree with allpass phase compensation
//   (crossovers f1 < f2 < f3, Core MultibandSplitter), so M_k and S_k share one phase response.
//   S_out = sum_k W_k * S_k,  M_out = sum_k M_k (= allpass of M),  L = M_out + S_out, R = M_out - S_out.
//   W_k = 0: band k mono, 1: unchanged, 2: side doubled (+6.02 dB).
//   With every W_k = 1 the output is the input through the crossover allpass (flat magnitude, measured).
//   Mid is never changed in magnitude, whatever the widths.
// Per-band meters: correlation = (E[M^2] - E[S^2]) / (E[M^2] + E[S^2]) (= normalised E[L R]) and side/mid ratio in dB,
// from 300 ms power averages of the output bands.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>

namespace xaza::bst
{
using namespace xaza::dsp;

constexpr int numBands = 4;

enum class Listen { Off = 0, Side = 1 };

struct Params
{
    std::array<double, 3> crossoverHz { 60.0, 150.0, 400.0 };   // f1 20..250, f2 40..600, f3 80..2000 (kept in order, >= 1/3 octave apart)
    std::array<double, numBands> width { 0.0, 0.5, 1.0, 1.0 };     // 0 .. 2 per band (low -> high)
    Listen listen = Listen::Off;
    double outputDb = 0.0;
};

class Engine
{
public:
    std::array<std::atomic<float>, numBands> correlation {}, sideToMidDb {};
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    Engine() noexcept { for (int k = 0; k < numBands; ++k) { correlation[(size_t) k].store (1.0f); sideToMidDb[(size_t) k].store (-120.0f); } }

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        const auto f = ordered (p.crossoverHz);
        cur = f;
        splitM.prepare (fs, { f[0], f[1], f[2] });
        splitS.prepare (fs, { f[0], f[1], f[2] });
        for (int k = 0; k < numBands; ++k) smW[(size_t) k].prepare (fs, 0.02, p.width[(size_t) k]);
        smOut.prepare (fs, 0.02, p.outputDb);
        aMeter = timeConstantCoeff (0.3, fs);
        aGlide = timeConstantCoeff (0.02, fs / grid);
        reset();
    }

    void reset() noexcept
    {
        splitM.reset(); splitS.reset();
        for (auto& e : eM) e = 0.0;
        for (auto& e : eS) e = 0.0;
        phase = 0;
    }

    void setParams (const Params& np) noexcept
    {
        p = np;
        for (auto& w : p.width) w = std::clamp (w, 0.0, 2.0);
        for (int k = 0; k < numBands; ++k) smW[(size_t) k].setTarget (p.width[(size_t) k]);
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        target = ordered (p.crossoverHz);
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        for (int k = 0; k < numBands; ++k) smW[(size_t) k].snap (p.width[(size_t) k]);
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
        cur = target;
        for (int i = 0; i < 3; ++i) { splitM.setCrossover (i, cur[(size_t) i]); splitS.setCrossover (i, cur[(size_t) i]); }
    }

    /** f1 < f2 < f3 with at least 1/3 octave between them, inside the ranges, below 0.45 fs. */
    std::array<double, 3> ordered (std::array<double, 3> f) const noexcept
    {
        const double r = std::exp2 (1.0 / 3.0), ny = 0.45 * fs;
        f[0] = std::clamp (f[0], 20.0, std::min (250.0, ny));
        f[1] = std::clamp (std::max (f[1], f[0] * r), 40.0, std::min (600.0, ny));
        f[2] = std::clamp (std::max (f[2], f[1] * r), 80.0, std::min (2000.0, ny));
        return f;
    }

    const std::array<double, 3>& crossovers() const noexcept { return cur; }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        if (channels < 2)
        {
            for (int i = 0; i < n; ++i) { ch[0][i] = (float) (ch[0][i] * smOut.next()); outPk = std::max (outPk, std::abs (ch[0][i])); }
            storePeaks (inPk, outPk);
            return;
        }
        double m[numBands], s[numBands];
        for (int i = 0; i < n; ++i)
        {
            if (++phase >= grid)
            {
                phase = 0;
                for (int k = 0; k < 3; ++k)
                    if (! exactlyEqual (cur[(size_t) k], target[(size_t) k]))
                    {
                        double v = std::exp (std::log (target[(size_t) k]) + aGlide * (std::log (cur[(size_t) k]) - std::log (target[(size_t) k])));
                        if (std::abs (std::log (v / target[(size_t) k])) < 1.0e-4) v = target[(size_t) k];
                        cur[(size_t) k] = v;
                        splitM.setCrossover (k, v); splitS.setCrossover (k, v);
                    }
            }
            const double l = ch[0][i], r = ch[1][i];
            splitM.process (0.5 * (l + r), m);
            splitS.process (0.5 * (l - r), s);
            double mo = 0.0, so = 0.0;
            for (int k = 0; k < numBands; ++k)
            {
                const double w = smW[(size_t) k].next();
                const double sk = w * s[k];
                mo += m[k]; so += sk;
                eM[(size_t) k] = m[k] * m[k] + aMeter * (eM[(size_t) k] - m[k] * m[k]);
                eS[(size_t) k] = sk * sk + aMeter * (eS[(size_t) k] - sk * sk);
            }
            const double g = smOut.next();
            double yl, yr;
            if (p.listen == Listen::Side) { yl = so * g; yr = -so * g; }
            else { yl = (mo + so) * g; yr = (mo - so) * g; }
            ch[0][i] = (float) yl; ch[1][i] = (float) yr;
            outPk = std::max ({ outPk, std::abs ((float) yl), std::abs ((float) yr) });
        }
        for (int k = 0; k < numBands; ++k)
        {
            const double em = eM[(size_t) k], es = eS[(size_t) k], t = em + es;
            correlation[(size_t) k].store (t > 1.0e-12 ? (float) ((em - es) / t) : 1.0f, std::memory_order_relaxed);
            sideToMidDb[(size_t) k].store (em > 1.0e-14 ? (float) std::max (-120.0, powerToDb (std::max (es, 1.0e-24) / em)) : -120.0f, std::memory_order_relaxed);
        }
        storePeaks (inPk, outPk);
    }

private:
    static constexpr int grid = 32;
    void storePeaks (float i, float o) noexcept { inputPeakDb.store ((float) gainToDb (i, -120.0)); outputPeakDb.store ((float) gainToDb (o, -120.0)); }

    double fs = 48000.0, aMeter = 0.0, aGlide = 0.0;
    int channels = 2, phase = 0;
    Params p;
    std::array<double, 3> cur { 60.0, 150.0, 400.0 }, target { 60.0, 150.0, 400.0 };
    MultibandSplitter splitM, splitS;
    std::array<LinearSmoother, numBands> smW;
    GainSmoother smOut;
    std::array<double, numBands> eM {}, eS {};
};
} // namespace xaza::bst
