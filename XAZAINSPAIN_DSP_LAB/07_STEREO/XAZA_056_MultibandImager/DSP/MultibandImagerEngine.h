// XAZA MULTIBAND IMAGER (catalogue 056) - DSP engine. C++20, no JUCE, no allocation in process().
// Four-band stereo image control (latency 0): per band, the width of the existing side and a mono-compatible widening.
//
//   M = (L+R)/2, S = (L-R)/2, both split by the same 4-band LR4 tree with allpass compensation (crossovers f1 < f2 < f3)
//   per band k:  S'_k = Width_k * S_k + Widen_k * D_k(M_k)
//                D_k = 4 Schroeder allpasses in series (g 0.6, 1.3 / 2.9 / 4.7 / 7.1 ms x Size), flat magnitude
//   M' = sum M_k (the crossover allpass of M),  S' = sum S'_k,  L = M' + S', R = M' - S'
// L + R = 2 M': the mono sum keeps the input's magnitude at every frequency whatever the settings (phase of the crossover).
// Per-band meters (300 ms): correlation = E[L_k R_k] / sqrt(E[L_k^2] E[R_k^2]) with L_k = M_k + S'_k, R_k = M_k - S'_k.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <vector>

namespace xaza::mbi
{
using namespace xaza::dsp;

constexpr int numBands = 4;

struct Params
{
    std::array<double, 3> crossoverHz { 120.0, 800.0, 5000.0 };   // f1 40..500, f2 150..3000, f3 1000..12000 (ordered, >= 1/2 octave apart)
    std::array<double, numBands> width { 1.0, 1.0, 1.0, 1.0 };    // 0 .. 2, existing side per band
    std::array<double, numBands> widen { 0.0, 0.0, 0.2, 0.3 };    // 0 .. 1, generated side per band
    double size = 1.0;                                            // 0.5 .. 2 (allpass delays)
    double outputDb = 0.0;
};

/** Series of 4 Schroeder allpasses (flat magnitude, dense phase). */
class Diffuser
{
public:
    static constexpr double delaysMs[4] { 1.3, 2.9, 4.7, 7.1 };
    static constexpr double g = 0.6;
    void prepare (double fs) { for (int k = 0; k < 4; ++k) buf[(size_t) k].assign ((size_t) std::ceil (delaysMs[k] * 2.0 * 0.001 * fs) + 2, 0.0); reset(); }
    void reset() noexcept { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0); pos = { 0, 0, 0, 0 }; }
    void setSize (double size, double fs) noexcept
    {
        for (int k = 0; k < 4; ++k) len[(size_t) k] = std::clamp ((int) std::lround (delaysMs[k] * size * 0.001 * fs), 1, (int) buf[(size_t) k].size() - 1);
    }
    double process (double x) noexcept
    {
        for (int k = 0; k < 4; ++k)
        {
            auto& b = buf[(size_t) k];
            const int sz = (int) b.size();
            int ri = pos[(size_t) k] - len[(size_t) k]; if (ri < 0) ri += sz;
            const double d = b[(size_t) ri], v = x + g * d;
            b[(size_t) pos[(size_t) k]] = v;
            x = d - g * v;
            if (++pos[(size_t) k] >= sz) pos[(size_t) k] = 0;
        }
        return x;
    }
private:
    std::array<std::vector<double>, 4> buf;
    std::array<int, 4> len { 1, 1, 1, 1 }, pos { 0, 0, 0, 0 };
};

/** Last output samples for a vector scope (every 4th sample). */
struct Scope
{
    static constexpr int size = 1024;
    std::array<std::atomic<float>, size> l {}, r {};
    std::atomic<int> write { 0 };
};

class Engine
{
public:
    Scope scope;
    std::array<std::atomic<float>, numBands> correlation {};
    std::atomic<float> outCorrelation { 1.0f }, inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    Engine() noexcept { for (auto& c : correlation) c.store (1.0f); }

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        cur = target = ordered (p.crossoverHz);
        splitM.prepare (fs, { cur[0], cur[1], cur[2] });
        splitS.prepare (fs, { cur[0], cur[1], cur[2] });
        for (auto& d : diff) d.prepare (fs);
        for (int k = 0; k < numBands; ++k) { smW[(size_t) k].prepare (fs, 0.02, p.width[(size_t) k]); smA[(size_t) k].prepare (fs, 0.02, p.widen[(size_t) k]); }
        smOut.prepare (fs, 0.02, p.outputDb);
        aMeter = timeConstantCoeff (0.3, fs);
        aGlide = timeConstantCoeff (0.02, fs / grid);
        lastSize = -1.0;
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        splitM.reset(); splitS.reset();
        for (auto& d : diff) d.reset();
        for (auto& e : eB) e = {};
        eAll = {};
        phase = 0;
    }

    std::array<double, 3> ordered (std::array<double, 3> f) const noexcept
    {
        const double r = std::sqrt (2.0), ny = 0.45 * fs;
        f[0] = std::clamp (f[0], 40.0, std::min (500.0, ny));
        f[1] = std::clamp (std::max (f[1], f[0] * r), 150.0, std::min (3000.0, ny));
        f[2] = std::clamp (std::max (f[2], f[1] * r), 1000.0, std::min (12000.0, ny));
        return f;
    }

    void setParams (const Params& np) noexcept
    {
        p = np;
        for (auto& w : p.width) w = std::clamp (w, 0.0, 2.0);
        for (auto& a : p.widen) a = std::clamp (a, 0.0, 1.0);
        for (int k = 0; k < numBands; ++k) { smW[(size_t) k].setTarget (p.width[(size_t) k]); smA[(size_t) k].setTarget (p.widen[(size_t) k]); }
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        target = ordered (p.crossoverHz);
        if (! exactlyEqual (p.size, lastSize)) { lastSize = p.size; for (auto& d : diff) d.setSize (std::clamp (p.size, 0.5, 2.0), fs); }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        for (int k = 0; k < numBands; ++k) { smW[(size_t) k].snap (p.width[(size_t) k]); smA[(size_t) k].snap (p.widen[(size_t) k]); }
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
        cur = target;
        for (int i = 0; i < 3; ++i) { splitM.setCrossover (i, cur[(size_t) i]); splitS.setCrossover (i, cur[(size_t) i]); }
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
                const double sk = smW[(size_t) k].next() * s[k] + smA[(size_t) k].next() * diff[(size_t) k].process (m[k]);
                mo += m[k]; so += sk;
                auto& e = eB[(size_t) k];
                const double lk = m[k] + sk, rk = m[k] - sk;
                e[0] = lk * rk + aMeter * (e[0] - lk * rk); e[1] = lk * lk + aMeter * (e[1] - lk * lk); e[2] = rk * rk + aMeter * (e[2] - rk * rk);
            }
            const double g = smOut.next();
            const double yl = (mo + so) * g, yr = (mo - so) * g;
            ch[0][i] = (float) yl; ch[1][i] = (float) yr;
            eAll[0] = yl * yr + aMeter * (eAll[0] - yl * yr); eAll[1] = yl * yl + aMeter * (eAll[1] - yl * yl); eAll[2] = yr * yr + aMeter * (eAll[2] - yr * yr);
            outPk = std::max ({ outPk, std::abs ((float) yl), std::abs ((float) yr) });
            if ((++scopeCount & 3) == 0)
            {
                const int w = scope.write.load (std::memory_order_relaxed);
                scope.l[(size_t) w].store ((float) yl, std::memory_order_relaxed);
                scope.r[(size_t) w].store ((float) yr, std::memory_order_relaxed);
                scope.write.store ((w + 1) & (Scope::size - 1), std::memory_order_release);
            }
        }
        for (int k = 0; k < numBands; ++k) correlation[(size_t) k].store (corr (eB[(size_t) k]), std::memory_order_relaxed);
        outCorrelation.store (corr (eAll), std::memory_order_relaxed);
        storePeaks (inPk, outPk);
    }

private:
    static constexpr int grid = 32;
    static float corr (const std::array<double, 3>& e) noexcept { const double d = std::sqrt (e[1] * e[2]); return d > 1.0e-12 ? (float) std::clamp (e[0] / d, -1.0, 1.0) : 1.0f; }
    void storePeaks (float i, float o) noexcept { inputPeakDb.store ((float) gainToDb (i, -120.0)); outputPeakDb.store ((float) gainToDb (o, -120.0)); }

    double fs = 48000.0, aMeter = 0.0, aGlide = 0.0, lastSize = -1.0;
    int channels = 2, phase = 0;
    unsigned scopeCount = 0;
    Params p;
    std::array<double, 3> cur { 120.0, 800.0, 5000.0 }, target { 120.0, 800.0, 5000.0 };
    MultibandSplitter splitM, splitS;
    std::array<Diffuser, numBands> diff;
    std::array<LinearSmoother, numBands> smW, smA;
    GainSmoother smOut;
    std::array<std::array<double, 3>, numBands> eB {};
    std::array<double, 3> eAll {};
};
} // namespace xaza::mbi
