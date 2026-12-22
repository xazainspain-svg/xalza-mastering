// XAZA STEREO WIDENER (catalogue 054) - DSP engine. C++20, no JUCE, no allocation in process().
// Mono-compatible widening (latency 0):
//
//   M = (L+R)/2, S = (L-R)/2
//   A = Amount * D( LP2(HP4(M)) )      band-limited copy of the mid (HP4 = two Butterworth 2nd-order at Low Cut,
//                                       LP2 at High Cut), decorrelated by D:
//        Haas:    D = delay of T ms (L and R get complementary comb filters)
//        Diffuse: D = 4 Schroeder allpasses in series (g 0.6, delays 1.3 / 2.9 / 4.7 / 7.1 ms x Size), flat magnitude
//   S' = Width * S + A,   L = M + S', R = M - S'
// L + R = 2M whatever Amount, Mode or Width: the mono sum is the input mono sum (only float rounding).
// Amount 0 and Width 100 %: the output is the input, bit exact (the path is skipped).
// Meters: input and output correlation (E[LR] / sqrt(E[L^2] E[R^2]), 300 ms averages).
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <vector>

namespace xaza::wide
{
using namespace xaza::dsp;

enum class Mode { Haas = 0, Diffuse = 1 };

struct Params
{
    double amount = 0.5;      // 0 .. 1
    Mode mode = Mode::Diffuse;
    double delayMs = 12.0;    // Haas: 3 .. 30
    double size = 1.0;        // Diffuse: 0.5 .. 2
    double lowCutHz = 300.0;  // 20 .. 1000: nothing below is widened
    double highCutHz = 16000.0; // 2000 .. 20000
    double width = 1.0;       // 0 .. 2, existing side
    double outputDb = 0.0;
};

/** Last output samples for a vector scope (every 4th sample, written by the audio thread). */
struct Scope
{
    static constexpr int size = 1024;
    std::array<std::atomic<float>, size> l {}, r {};
    std::atomic<int> write { 0 };
};

class Engine
{
public:
    static constexpr double apDelaysMs[4] { 1.3, 2.9, 4.7, 7.1 };
    static constexpr double apGain = 0.6;
    Scope scope;
    std::atomic<float> inCorrelation { 1.0f }, outCorrelation { 1.0f }, inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        const int maxHaas = (int) std::ceil (0.030 * fs) + 2;
        haas.assign ((size_t) maxHaas + 2, 0.0);
        for (int k = 0; k < 4; ++k) { ap[(size_t) k].assign ((size_t) std::ceil (apDelaysMs[k] * 2.0 * 0.001 * fs) + 2, 0.0); }
        smAmount.prepare (fs, 0.02, p.amount);
        smWidth.prepare (fs, 0.02, p.width);
        smOut.prepare (fs, 0.02, p.outputDb);
        smDelay.prepare (fs, 0.05, p.delayMs * 0.001 * fs);
        smMode.prepare (fs, 0.02, p.mode == Mode::Diffuse ? 1.0 : 0.0);
        aMeter = timeConstantCoeff (0.3, fs);
        coefLo = coefHi = -1.0;
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : hp) b.reset();
        lp.reset();
        std::fill (haas.begin(), haas.end(), 0.0); haasPos = 0;
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.0);
        apPos = { 0, 0, 0, 0 };
        for (auto& e : eIn) e = 0.0;
        for (auto& e : eOut) e = 0.0;
    }

    void setParams (const Params& np) noexcept
    {
        p = np;
        p.amount = std::clamp (p.amount, 0.0, 1.0);
        p.width = std::clamp (p.width, 0.0, 2.0);
        p.size = std::clamp (p.size, 0.5, 2.0);
        smAmount.setTarget (p.amount);
        smWidth.setTarget (p.width);
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        smDelay.setTarget (std::clamp (p.delayMs, 3.0, 30.0) * 0.001 * fs);
        smMode.setTarget (p.mode == Mode::Diffuse ? 1.0 : 0.0);
        for (int k = 0; k < 4; ++k) apLen[(size_t) k] = std::clamp ((int) std::lround (apDelaysMs[k] * p.size * 0.001 * fs), 1, (int) ap[(size_t) k].size() - 1);
        const double lo = std::clamp (p.lowCutHz, 20.0, std::min (1000.0, 0.45 * fs)), hi = std::clamp (p.highCutHz, 2000.0, std::min (20000.0, 0.45 * fs));
        if (! exactlyEqual (lo, coefLo) || ! exactlyEqual (hi, coefHi))
        {
            coefLo = lo; coefHi = hi;
            const auto h = designBiquad (FilterType::HighPass, fs, lo, 0.7071067811865476);
            for (auto& b : hp) b.setCoeffs (h);
            lp.setCoeffs (designBiquad (FilterType::LowPass, fs, hi, 0.7071067811865476));
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smAmount.snap (p.amount); smWidth.snap (p.width);
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
        smDelay.snap (std::clamp (p.delayMs, 3.0, 30.0) * 0.001 * fs);
        smMode.snap (p.mode == Mode::Diffuse ? 1.0 : 0.0);
    }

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
        for (int i = 0; i < n; ++i)
        {
            const double l = ch[0][i], r = ch[1][i];
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            const double amt = smAmount.next(), wd = smWidth.next(), g = smOut.next(), dl = smDelay.next();
            // the decorrelation path always runs (state stays valid when Amount moves away from 0)
            const double band = lp.process (hp[1].process (hp[0].process (m)));
            double dcor = 0.0;
            // Haas line (fractional delay, linear interpolation, always written)
            const int hs = (int) haas.size();
            haas[(size_t) haasPos] = band;
            double rp = haasPos - dl; if (rp < 0.0) rp += hs;
            const int i0 = (int) rp, i1 = (i0 + 1) % hs; const double fr = rp - i0;
            const double hv = haas[(size_t) i0] + fr * (haas[(size_t) i1] - haas[(size_t) i0]);
            if (++haasPos >= hs) haasPos = 0;
            {
                dcor = band;
                for (int k = 0; k < 4; ++k)
                {
                    auto& buf = ap[(size_t) k];
                    const int len = apLen[(size_t) k], sz = (int) buf.size();
                    int ri = apPos[(size_t) k] - len; if (ri < 0) ri += sz;
                    const double d = buf[(size_t) ri];
                    const double v = dcor + apGain * d;      // Schroeder allpass: v[n] = x[n] + g v[n-L], y[n] = -g v[n] + v[n-L]
                    buf[(size_t) apPos[(size_t) k]] = v;
                    dcor = d - apGain * v;
                    if (++apPos[(size_t) k] >= sz) apPos[(size_t) k] = 0;
                }
            }
            const double xm = smMode.next();   // 0 Haas .. 1 Diffuse, 20 ms crossfade on a mode switch
            dcor = hv + xm * (dcor - hv);
            double yl = l, yr = r;
            if (! (amt <= 0.0 && exactlyEqual (wd, 1.0)))
            {
                const double s2 = wd * s + amt * dcor;
                yl = m + s2; yr = m - s2;
            }
            yl *= g; yr *= g;
            ch[0][i] = (float) yl; ch[1][i] = (float) yr;
            eIn[0] = l * r + aMeter * (eIn[0] - l * r); eIn[1] = l * l + aMeter * (eIn[1] - l * l); eIn[2] = r * r + aMeter * (eIn[2] - r * r);
            eOut[0] = yl * yr + aMeter * (eOut[0] - yl * yr); eOut[1] = yl * yl + aMeter * (eOut[1] - yl * yl); eOut[2] = yr * yr + aMeter * (eOut[2] - yr * yr);
            outPk = std::max ({ outPk, std::abs ((float) yl), std::abs ((float) yr) });
            if ((++scopeCount & 3) == 0)
            {
                const int w = scope.write.load (std::memory_order_relaxed);
                scope.l[(size_t) w].store ((float) yl, std::memory_order_relaxed);
                scope.r[(size_t) w].store ((float) yr, std::memory_order_relaxed);
                scope.write.store ((w + 1) & (Scope::size - 1), std::memory_order_release);
            }
        }
        auto corr = [] (const std::array<double, 3>& e) { const double d = std::sqrt (e[1] * e[2]); return d > 1.0e-12 ? (float) std::clamp (e[0] / d, -1.0, 1.0) : 1.0f; };
        inCorrelation.store (corr (eIn), std::memory_order_relaxed);
        outCorrelation.store (corr (eOut), std::memory_order_relaxed);
        storePeaks (inPk, outPk);
    }

private:
    void storePeaks (float i, float o) noexcept { inputPeakDb.store ((float) gainToDb (i, -120.0)); outputPeakDb.store ((float) gainToDb (o, -120.0)); }

    double fs = 48000.0, aMeter = 0.0, coefLo = -1.0, coefHi = -1.0;
    int channels = 2;
    unsigned scopeCount = 0;
    Params p;
    std::array<Biquad, 2> hp;
    Biquad lp;
    std::vector<double> haas;
    int haasPos = 0;
    std::array<std::vector<double>, 4> ap;
    std::array<int, 4> apLen { 1, 1, 1, 1 }, apPos { 0, 0, 0, 0 };
    LinearSmoother smAmount, smWidth, smDelay, smMode;
    GainSmoother smOut;
    std::array<double, 3> eIn {}, eOut {};
};
} // namespace xaza::wide
