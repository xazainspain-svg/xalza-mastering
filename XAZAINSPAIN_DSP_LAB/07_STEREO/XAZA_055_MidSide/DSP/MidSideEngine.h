// XAZA MID/SIDE (catalogue 055) - DSP engine. C++20, no JUCE, no allocation in process(). Latency 0.
// Signal flow (stereo):
//   L,R -> input matrix (swap / polarity / L-R or M-S input)          -> M, S
//   M -> mid gain;  S -> side gain x width
//   mono bass: M -> LR4 low+high (allpass), S -> LR4 high only; crossfaded with the direct path (k = 0..1),
//              so above the cutoff M and S keep the same phase and the image is unchanged
//   M,S -> output matrix (listen Stereo / Mid / Side, L-R or M-S output, balance) -> output gain
// Every matrix coefficient and gain is ramped linearly (20 ms): switching any control is click-free.
// When every target is neutral and nothing is ramping, the input is passed through untouched (bit-exact).
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <cmath>

namespace xaza::ms
{
using namespace xaza::dsp;

enum class Listen { Stereo, Mid, Side };

struct Params
{
    double midDb = 0.0;          // -24 .. +12
    double sideDb = 0.0;         // -24 .. +12
    double width = 1.0;          // 0 .. 2 (multiplies the side gain; 0 = mono)
    double balance = 0.0;        // -1 (left) .. +1 (right); centre law 0 dB, the far side goes to -inf
    bool monoBass = false;
    double monoHz = 120.0;       // 20 .. 500
    bool swap = false, invertL = false, invertR = false;
    bool inputMs = false;        // input already M/S encoded (L = M, R = S)
    bool outputMs = false;       // write M/S instead of L/R (L = M, R = S)
    Listen listen = Listen::Stereo;
    double outputDb = 0.0;       // -24 .. +12
};

inline bool isNeutral (const Params& p) noexcept
{
    return p.midDb == 0.0 && p.sideDb == 0.0 && p.width == 1.0 && p.balance == 0.0 && ! p.monoBass
        && ! p.swap && ! p.invertL && ! p.invertR && p.inputMs == p.outputMs && p.listen == Listen::Stereo && p.outputDb == 0.0;
}

struct Meters
{
    std::atomic<float> correlationIn { 0.0f }, correlationOut { 0.0f };   // -1 .. +1 (0 when silent)
    std::atomic<float> midDb { -120.0f }, sideDb { -120.0f };             // output RMS, 300 ms
    std::atomic<float> sideToMidDb { -120.0f };                           // output S/M energy ratio
    std::atomic<float> monoSumDb { 0.0f };                                // mono sum energy relative to stereo (dB, <= +3)
    std::atomic<float> peakL { -120.0f }, peakR { -120.0f };              // output block peaks
    std::atomic<float> balanceOut { 0.0f };                               // (R-L)/(R+L) energy, -1 .. +1
};

/** Lock-free ring of output samples for the goniometer (audio thread writes, editor reads). */
struct Scope
{
    static constexpr int size = 4096;
    std::array<std::atomic<float>, size> l {}, r {};
    std::atomic<int> write { 0 };
};

class Engine
{
public:
    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate;
        chans = numChannels > 1 ? 2 : 1;
        for (auto& s : coef) s.prepare (fs, 0.02, 0.0);
        midG.prepare (fs, 0.02, 1.0); sideG.prepare (fs, 0.02, 1.0); outG.prepare (fs, 0.02, 1.0); monoK.prepare (fs, 0.02, 0.0);
        xoM.prepare (fs, 120.0); xoS.prepare (fs, 120.0);
        logHz = currentLogHz = std::log (120.0);
        hzAlpha = timeConstantCoeff (0.03, fs / (double) hzStep);
        avgCoeff = timeConstantCoeff (0.3, fs);
        resetMeters();
        snapParams (params);
    }

    void setParams (const Params& p) noexcept
    {
        params = p;
        std::array<double, 8> t {}; targets (p, t);
        for (size_t i = 0; i < 8; ++i) coef[i].setTarget (t[i]);
        midG.setTarget (dbToGain (p.midDb));
        sideG.setTarget (dbToGain (p.sideDb) * p.width);
        outG.setTarget (dbToGain (p.outputDb));
        monoK.setTarget (p.monoBass ? 1.0 : 0.0);
        logHz = std::log (std::clamp (p.monoHz, 20.0, 500.0));
    }

    void snapParams (const Params& p) noexcept
    {
        setParams (p);
        for (auto& s : coef) s.snap (s.getTarget());
        midG.snap (midG.getTarget()); sideG.snap (sideG.getTarget()); outG.snap (outG.getTarget()); monoK.snap (monoK.getTarget());
        currentLogHz = logHz;
        xoM.setFrequency (std::exp (currentLogHz)); xoS.setFrequency (std::exp (currentLogHz));
    }

    void reset() noexcept { xoM.reset(); xoS.reset(); resetMeters(); }

    /** Test hook: never take the bit-exact pass-through shortcut. */
    void setForceProcessing (bool f) noexcept { forceProcessing = f; }

    void process (float* const* ch, int n) noexcept
    {
        if (chans == 1) { processMono (ch[0], n); return; }
        float* L = ch[0]; float* R = ch[1];
        const bool passThrough = ! forceProcessing && isNeutral (params) && ! ramping();
        float pkL = 0.0f, pkR = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if ((counter++ & (hzStep - 1)) == 0 && currentLogHz != logHz)
            {
                currentLogHz = std::abs (logHz - currentLogHz) < 1.0e-4 ? logHz : logHz + hzAlpha * (currentLogHz - logHz);
                const double f = std::exp (currentLogHz);
                xoM.setFrequency (f); xoS.setFrequency (f);
            }
            const double l = finite (L[i]), r = finite (R[i]);
            accumulate (inAcc, l, r);
            double c[8]; for (int k = 0; k < 8; ++k) c[k] = coef[(size_t) k].next();
            double m = c[0] * l + c[1] * r, s = c[2] * l + c[3] * r;
            m *= midG.next(); s *= sideG.next();
            double mLo, mHi, sLo, sHi;
            xoM.process (m, mLo, mHi); xoS.process (s, sLo, sHi);
            const double k = monoK.next();
            m += k * (mLo + mHi - m);
            s += k * (sHi - s);
            const double g = outG.next();
            double ol = (c[4] * m + c[5] * s) * g, orr = (c[6] * m + c[7] * s) * g;
            if (passThrough) { ol = l; orr = r; }
            else { L[i] = (float) ol; R[i] = (float) orr; }
            accumulate (outAcc, ol, orr);
            pkL = std::max (pkL, std::abs ((float) ol)); pkR = std::max (pkR, std::abs ((float) orr));
            pushScope ((float) ol, (float) orr);
        }
        publish (pkL, pkR);
    }

    const Meters& meters() const noexcept { return meterState; }
    Scope& scope() noexcept { return scopeState; }
    const Params& currentParams() const noexcept { return params; }

    /** Output matrix targets (for the editor's routing display): [mL, sL, mR, sR]. */
    static std::array<double, 4> outputMatrix (const Params& p) noexcept { std::array<double, 8> t {}; targets (p, t); return { t[4], t[5], t[6], t[7] }; }

private:
    struct Acc { double ll = 0, rr = 0, lr = 0; };

    static double finite (float x) noexcept { return std::isfinite (x) ? (double) x : 0.0; }

    static void targets (const Params& p, std::array<double, 8>& t) noexcept
    {
        // Input pre-matrix (swap, polarity): X = P * [l r]
        double p00 = p.swap ? 0 : 1, p01 = p.swap ? 1 : 0, p10 = p.swap ? 1 : 0, p11 = p.swap ? 0 : 1;
        if (p.invertL) { p00 = -p00; p01 = -p01; }
        if (p.invertR) { p10 = -p10; p11 = -p11; }
        // Encode: [M S] = E * X
        const double e00 = p.inputMs ? 1 : 0.5, e01 = p.inputMs ? 0 : 0.5, e10 = p.inputMs ? 0 : 0.5, e11 = p.inputMs ? 1 : -0.5;
        t[0] = e00 * p00 + e01 * p10; t[1] = e00 * p01 + e01 * p11;
        t[2] = e10 * p00 + e11 * p10; t[3] = e10 * p01 + e11 * p11;
        // Output: listen / format, then balance
        double mL = 1, sL = 1, mR = 1, sR = -1;
        if (p.listen == Listen::Mid)       { mL = 1; sL = 0; mR = 1; sR = 0; }
        else if (p.listen == Listen::Side) { mL = 0; sL = 1; mR = 0; sR = 1; }
        else if (p.outputMs)               { mL = 1; sL = 0; mR = 0; sR = 1; }
        const double b = std::clamp (p.balance, -1.0, 1.0);
        const double gl = b > 0 ? 1.0 - b : 1.0, gr = b < 0 ? 1.0 + b : 1.0;
        t[4] = mL * gl; t[5] = sL * gl; t[6] = mR * gr; t[7] = sR * gr;
    }

    bool ramping() const noexcept
    {
        for (const auto& s : coef) if (s.isSmoothing()) return true;
        return midG.isSmoothing() || sideG.isSmoothing() || outG.isSmoothing() || monoK.isSmoothing() || monoK.getCurrent() != 0.0;
    }

    void accumulate (Acc& a, double l, double r) noexcept
    {
        a.ll = l * l + avgCoeff * (a.ll - l * l);
        a.rr = r * r + avgCoeff * (a.rr - r * r);
        a.lr = l * r + avgCoeff * (a.lr - l * r);
    }

    static float corr (const Acc& a) noexcept
    {
        const double d = std::sqrt (a.ll * a.rr);
        return d > 1.0e-12 ? (float) std::clamp (a.lr / d, -1.0, 1.0) : 0.0f;
    }

    void pushScope (float l, float r) noexcept
    {
        const int w = scopeWrite;
        scopeState.l[(size_t) w].store (l, std::memory_order_relaxed);
        scopeState.r[(size_t) w].store (r, std::memory_order_relaxed);
        scopeWrite = (w + 1) & (Scope::size - 1);
    }

    void publish (float pkL, float pkR) noexcept
    {
        scopeState.write.store (scopeWrite, std::memory_order_release);
        auto& m = meterState;
        m.correlationIn.store (corr (inAcc), std::memory_order_relaxed);
        m.correlationOut.store (corr (outAcc), std::memory_order_relaxed);
        const double mid = 0.25 * (outAcc.ll + outAcc.rr + 2 * outAcc.lr), side = 0.25 * (outAcc.ll + outAcc.rr - 2 * outAcc.lr);
        m.midDb.store ((float) powerToDb (mid, -120.0), std::memory_order_relaxed);
        m.sideDb.store ((float) powerToDb (side, -120.0), std::memory_order_relaxed);
        m.sideToMidDb.store (mid > 1.0e-12 ? (float) std::clamp (powerToDb (side, -240.0) - powerToDb (mid, -240.0), -120.0, 120.0) : -120.0f, std::memory_order_relaxed);
        const double stereo = 0.5 * (outAcc.ll + outAcc.rr);
        // mono sum (L+R)/2 relative to the average channel energy: 0 dB for identical channels, -inf for opposite
        m.monoSumDb.store (stereo > 1.0e-12 ? (float) std::max (-60.0, powerToDb (mid / stereo, -240.0)) : 0.0f, std::memory_order_relaxed);
        m.peakL.store ((float) gainToDb (pkL, -120.0), std::memory_order_relaxed);
        m.peakR.store ((float) gainToDb (pkR, -120.0), std::memory_order_relaxed);
        const double e = outAcc.ll + outAcc.rr;
        m.balanceOut.store (e > 1.0e-12 ? (float) ((outAcc.rr - outAcc.ll) / e) : 0.0f, std::memory_order_relaxed);
    }

    void processMono (float* x, int n) noexcept
    {
        // Mono: only the mid path exists (mid gain, output gain); side, width, mono bass and balance have no effect.
        const bool passThrough = ! forceProcessing && params.midDb == 0.0 && params.outputDb == 0.0 && ! midG.isSmoothing() && ! outG.isSmoothing();
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double v = finite (x[i]);
            const double y = v * midG.next() * outG.next();
            if (! passThrough) x[i] = (float) y;
            accumulate (outAcc, y, y); accumulate (inAcc, v, v);
            pk = std::max (pk, std::abs ((float) y));
            pushScope ((float) y, (float) y);
        }
        publish (pk, pk);
    }

    void resetMeters() noexcept { inAcc = {}; outAcc = {}; }

    static constexpr int hzStep = 32;
    double fs = 48000.0;
    int chans = 2;
    Params params;
    std::array<LinearSmoother, 8> coef;
    LinearSmoother midG, sideG, outG, monoK;
    LR4Crossover xoM, xoS;
    double logHz = 0, currentLogHz = 0, hzAlpha = 0, avgCoeff = 0;
    unsigned counter = 0;
    bool forceProcessing = false;
    Acc inAcc, outAcc;
    Meters meterState;
    Scope scopeState;
    int scopeWrite = 0;
};
} // namespace xaza::ms
