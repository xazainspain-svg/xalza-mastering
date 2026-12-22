// XAZA AIR EXCITER (catalogue 075) - DSP engine. C++20, no JUCE, no allocation in process(). Latency 0.
// Original design: high-frequency "air" that backs off on loud, bright material, plus an optional harmonic exciter.
//
//   boost       y = x + aM * BP(x) + aH * HP(x),  a = 10^(G/20) - 1 (parallel: no extra phase shift at 0 dB)
//               BP: band-pass, constant 0 dB peak, Q 0.7 at Mid Air Freq (so the boost is exactly G there);
//               HP: 1st-order high-pass at High Air Freq, so x + aH*HP is exactly a first-order high shelf (G above).
//               Both filters are positive real (Re H >= 0), so the sum never dips below 0 dB for G >= 0.
//               Response = |1 + aM*BP(e^jw) + aH*HP(e^jw)| (responseDb, used by the editor and the tests).
//   dynamics    detector: mean square of HP 4 kHz of the mid signal, one-pole 3 ms, in dBFS.
//               reduction fraction r = Smooth * clamp((level - Sensitivity) / 12 dB, 0, 1);
//               applied gains G * (1 - r), dB-domain glide: 1 ms when reducing, 60 ms when recovering.
//   harmonics   e = HP 3 kHz (x); d = ADAA[tanh(4e + 0.2) - tanh(0.2)] / 4 - (e + e[-1]) / 2 (distortion only, the linear
//               part cancels exactly), high-passed again at 3 kHz and added with Harmonics (0..1). Asymmetry -> even and odd.
//   output      Mix (parallel), Output gain. With both boosts and Harmonics at 0 the output equals the input bit exactly.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <complex>

namespace xaza::axc
{
using namespace xaza::dsp;

struct Params
{
    double midAirDb = 3.0;       // 0 .. 12
    double midAirHz = 5000.0;    // 2000 .. 8000
    double highAirDb = 4.0;      // 0 .. 12
    double highAirHz = 10000.0;  // 6000 .. 20000
    double sensitivityDb = -30.0;// -60 .. 0 dBFS (band RMS where the boost starts to back off)
    double smooth = 0.5;         // 0 .. 1
    double harmonics = 0.0;      // 0 .. 1
    double mix = 1.0;            // 0 .. 1
    double outputDb = 0.0;       // -12 .. 12
};

struct Gains { double mid = 0.0, high = 0.0; };

inline constexpr double kBpQ = 0.7, kHpQ = 0.7071067811865476, kDetHz = 4000.0, kHarmHz = 3000.0, kDrive = 4.0, kBias = 0.2,
                        kDetS = 0.003, kAttS = 0.001, kRelS = 0.060, kRangeDb = 12.0;

inline BiquadCoeffs midFilter (const Params& p, double fs) { return designBiquad (FilterType::BandPass, fs, std::min (p.midAirHz, 0.45 * fs), kBpQ); }
inline BiquadCoeffs highFilter (const Params& p, double fs) { return designBiquad (FilterType::HighPass1, fs, std::min (p.highAirHz, 0.45 * fs)); }

inline std::complex<double> response (const BiquadCoeffs& k, double f, double fs)
{
    const std::complex<double> z1 = std::polar (1.0, -twoPi * f / fs), z2 = z1 * z1;
    return (k.b0 + k.b1 * z1 + k.b2 * z2) / (1.0 + k.a1 * z1 + k.a2 * z2);
}

/** Magnitude (dB) of the boost section with the given gains (no harmonics, no mix). */
inline double responseDb (const Params& p, const Gains& g, double f, double fs)
{
    const double aM = dbToGain (g.mid) - 1.0, aH = dbToGain (g.high) - 1.0;
    return gainToDb (std::abs (1.0 + aM * response (midFilter (p, fs), f, fs) + aH * response (highFilter (p, fs), f, fs)), -240.0);
}

/** Fraction of the boost removed at a steady detector level. */
inline double reductionFor (const Params& p, double levelDb) { return std::clamp (p.smooth, 0.0, 1.0) * std::clamp ((levelDb - p.sensitivityDb) / kRangeDb, 0.0, 1.0); }

class Engine
{
public:
    std::atomic<float> levelDb { -120.0f }, reduction { 0.0f }, midNow { 0.0f }, highNow { 0.0f }, inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        aDet = timeConstantCoeff (kDetS, fs); aAtt = timeConstantCoeff (kAttS, fs); aRel = timeConstantCoeff (kRelS, fs);
        const auto d = designBiquad (FilterType::HighPass, fs, kDetHz, kHpQ);
        det.setCoeffs (d);
        const auto h = designBiquad (FilterType::HighPass, fs, kHarmHz, kHpQ);
        for (int c = 0; c < 2; ++c) { hIn[c].setCoeffs (h); hOut[c].setCoeffs (h); }
        smMix.prepare (fs, 0.02, p.mix); smOut.prepare (fs, 0.02, p.outputDb); smHarm.prepare (fs, 0.02, p.harmonics);
        setParams (p);
        reset();
    }

    void reset() noexcept
    {
        det.reset(); power = 0.0;
        for (int c = 0; c < 2; ++c) { bp[c].reset(); hp[c].reset(); hIn[c].reset(); hOut[c].reset(); u1[c] = 0.0; F1[c] = logcoshB (0.0); e1[c] = 0.0; }
        gMid = targetMid(); gHigh = targetHigh();
    }

    void setParams (const Params& np) noexcept
    {
        const bool f = np.midAirHz != p.midAirHz || np.highAirHz != p.highAirHz || ! configured;
        p = np;
        if (f) { const auto m = midFilter (p, fs), h = highFilter (p, fs); for (int c = 0; c < 2; ++c) { bp[c].setCoeffs (m); hp[c].setCoeffs (h); } configured = true; }
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0)); smOut.setTargetDb (std::clamp (p.outputDb, -12.0, 12.0)); smHarm.setTarget (std::clamp (p.harmonics, 0.0, 1.0));
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smMix.snap (std::clamp (np.mix, 0.0, 1.0)); smOut.snapDb (std::clamp (np.outputDb, -12.0, 12.0)); smHarm.snap (std::clamp (np.harmonics, 0.0, 1.0));
        gMid = targetMid(); gHigh = targetHigh();
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        double inPk = 0.0, outPk = 0.0, maxR = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double m = channels == 2 ? 0.5 * ((double) ch[0][i] + ch[1][i]) : (double) ch[0][i];
            const double dv = det.process (m);
            power = dv * dv + aDet * (power - dv * dv);
            const double r = reductionFor (p, powerToDb (power, -240.0));
            maxR = std::max (maxR, r);
            const double tm = targetMid() * (1.0 - r), th = targetHigh() * (1.0 - r);
            gMid = tm + (tm < gMid ? aAtt : aRel) * (gMid - tm);
            gHigh = th + (th < gHigh ? aAtt : aRel) * (gHigh - th);
            if (targetMid() == 0.0 && std::abs (gMid) < 1.0e-6) gMid = 0.0;
            if (targetHigh() == 0.0 && std::abs (gHigh) < 1.0e-6) gHigh = 0.0;
            const double aM = dbToGain (gMid) - 1.0, aH = dbToGain (gHigh) - 1.0;
            const double mx = smMix.next(), out = smOut.next(), hm = smHarm.next();
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                inPk = std::max (inPk, std::abs (x));
                double y = x + aM * bp[c].process (x) + aH * hp[c].process (x);
                const double e = hIn[c].process (x);
                if (hm > 0.0 || p.harmonics > 0.0)
                {
                    const double u = kDrive * e, F = logcoshB (u), du = u - u1[c];
                    const double sat = std::abs (du) > 1.0e-7 ? (F - F1[c]) / du : (std::tanh (0.5 * (u + u1[c]) + kBias) - std::tanh (kBias));
                    const double d = sat / kDrive - 0.5 * (e + e1[c]);
                    y += hm * hOut[c].process (d);
                    u1[c] = u; F1[c] = F;
                }
                else { u1[c] = kDrive * e; F1[c] = logcoshB (u1[c]); }
                e1[c] = e;
                const double o = (x + mx * (y - x)) * out;
                ch[c][i] = (float) o;
                outPk = std::max (outPk, std::abs (o));
            }
        }
        levelDb.store ((float) powerToDb (power, -120.0)); reduction.store ((float) maxR);
        midNow.store ((float) gMid); highNow.store ((float) gHigh);
        inputPeakDb.store ((float) gainToDb (inPk, -120.0)); outputPeakDb.store ((float) gainToDb (outPk, -120.0));
    }

private:
    // antiderivative of tanh(u + b) - tanh(b): logcosh(u + b) - tanh(b) * u
    static double logcoshB (double u) noexcept { const double v = u + kBias, a = std::abs (v); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453 - std::tanh (kBias) * u; }
    double targetMid() const noexcept { return std::clamp (p.midAirDb, 0.0, 12.0); }
    double targetHigh() const noexcept { return std::clamp (p.highAirDb, 0.0, 12.0); }

    Params p;
    double fs = 48000.0, aDet = 0, aAtt = 0, aRel = 0, power = 0, gMid = 0, gHigh = 0;
    int channels = 2;
    bool configured = false;
    Biquad det, bp[2], hp[2], hIn[2], hOut[2];
    double u1[2] {}, F1[2] {}, e1[2] {};
    LinearSmoother smMix, smHarm;
    GainSmoother smOut;
};
} // namespace xaza::axc
