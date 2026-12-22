// XAZA BUS COMP (catalogue 020) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a stereo bus compressor with stepped controls; no circuit is modelled.
//
// Detector: peak level of the sidechain (optional 2nd-order high-pass), fully linked (max of L and R).
//   Feed-forward: the detector reads the input. Feedback: it reads the previous output sample before makeup, so the
//   steady state solves L_out = L_in + G(L_out); above the knee the effective ratio is 2 - 1/R (softer, by design).
// Static curve: soft knee of fixed width (4 dB), ratios 1.5 / 2 / 4 / 10.
// Ballistics in the dB domain: attack 0.1 .. 30 ms, release 0.1 .. 1.2 s, or Auto: a fast follower (release 150 ms)
//   and a slow one (attack 0.5 s, release 1.5 s); gain = the deeper of the two, so short peaks recover quickly and
//   sustained compression recovers slowly (program dependent). Mix (parallel), makeup. Latency 0.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::bus
{
using namespace xaza::dsp;

enum class Topology { FeedForward = 0, Feedback = 1 };

inline constexpr double kneeDb = 4.0;
inline constexpr double autoFastReleaseS = 0.15, autoSlowAttackS = 0.5, autoSlowReleaseS = 1.5;

struct Params
{
    double thresholdDb = -10.0;   // -40 .. 0
    double ratio = 4.0;           // 1.5, 2, 4, 10
    double attackMs = 10.0;       // 0.1 .. 30
    double releaseMs = 300.0;     // 100 .. 1200; <= 0 means Auto
    Topology topology = Topology::FeedForward;
    double sidechainHpfHz = 0.0;  // 0 = off, else 20 .. 400
    double makeupDb = 0.0;        // 0 .. +20
    double mix = 1.0;             // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };   // detectorDb = linked input peak
};

/** Static gain (dB, <= 0) for a detector level in dB. */
inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    return compressorGainDb (levelDb, p.thresholdDb, std::max (1.0, p.ratio), kneeDb);
}

/** Steady-state output level for a constant input level (feed-forward: L + G(L); feedback: fixed point). */
inline double steadyOutputDb (double inDb, const Params& p) noexcept
{
    if (p.topology == Topology::FeedForward) return inDb + staticGainDb (inDb, p);
    double lo = inDb - 60.0, hi = inDb;   // f(y) = inDb + G(y) - y is decreasing in y
    for (int i = 0; i < 80; ++i) { const double y = 0.5 * (lo + hi); if (inDb + staticGainDb (y, p) - y > 0.0) lo = y; else hi = y; }
    return 0.5 * (lo + hi);
}

class Engine
{
public:
    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        smThr.prepare (fs, 0.02, p.thresholdDb);
        smMakeup.prepare (fs, 0.02, p.makeupDb);
        smMix.prepare (fs, 0.02, p.mix);
        appliedHpf = -1.0;
        setParams (p);
        reset();
    }

    void reset()
    {
        for (auto& b : hpf) b.reset();
        yFast = ySlow = 0.0; prevOut = {};
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        p.ratio = std::clamp (p.ratio, 1.0, 20.0);
        smThr.setTarget (std::clamp (p.thresholdDb, -40.0, 0.0));
        smMakeup.setTargetDb (std::clamp (p.makeupDb, 0.0, 20.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        autoRel = p.releaseMs <= 0.0;
        aAtt = timeConstantCoeff (std::clamp (p.attackMs, 0.1, 30.0) * 0.001, fs);
        aRel = timeConstantCoeff (autoRel ? autoFastReleaseS : std::clamp (p.releaseMs, 100.0, 1200.0) * 0.001, fs);
        aSlowAtt = timeConstantCoeff (autoSlowAttackS, fs);
        aSlowRel = timeConstantCoeff (autoSlowReleaseS, fs);
        const double hz = p.sidechainHpfHz >= 20.0 ? std::min (p.sidechainHpfHz, 400.0) : 0.0;
        if (hz < appliedHpf || hz > appliedHpf)
        {
            if (hz > 0.0)
            {
                const auto k = designBiquad (FilterType::HighPass, fs, hz, 0.7071067811865476);
                for (auto& b : hpf) b.setCoeffs (k);
            }
            appliedHpf = hz;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smThr.snap (std::clamp (np.thresholdDb, -40.0, 0.0));
        smMakeup.snapDb (std::clamp (np.makeupDb, 0.0, 20.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        const bool fb = p.topology == Topology::Feedback, useHpf = appliedHpf > 0.0;
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), makeup = smMakeup.next(), mix = smMix.next();
            const double x[2] { ch[0][i], channels > 1 ? ch[1][i] : 0.0 };
            double pk = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                inPeak = std::max (inPeak, std::abs (x[c]));
                double s = fb ? prevOut[(size_t) c] : x[c];
                if (useHpf) s = hpf[(size_t) c].process (s);
                pk = std::max (pk, std::abs (s));
            }
            const double lev = gainToDb (pk, -240.0);
            const double gc = compressorGainDb (lev, thr, p.ratio, kneeDb);
            yFast = gc + (gc < yFast ? aAtt : aRel) * (yFast - gc);
            double g = yFast;
            if (autoRel)
            {
                ySlow = gc + (gc < ySlow ? aSlowAtt : aSlowRel) * (ySlow - gc);
                g = std::min (yFast, ySlow);
            }
            minGr = std::min (minGr, g);
            const double lin = dbToGain (g);
            for (int c = 0; c < channels; ++c)
            {
                const double comp = x[c] * lin;
                prevOut[(size_t) c] = comp;
                const double y = x[c] + mix * (comp * makeup - x[c]);
                ch[c][i] = (float) y;
                outPeak = std::max (outPeak, std::abs (y));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) gainToDb (inPeak, -120.0));   // input level (curve dot; x of the steady-state curve)
    }

    Meters meters;

private:
    double fs = 48000.0, aAtt = 0.0, aRel = 0.0, aSlowAtt = 0.0, aSlowRel = 0.0, appliedHpf = -1.0, yFast = 0.0, ySlow = 0.0;
    int channels = 2;
    bool autoRel = false;
    Params p;
    std::array<Biquad, 2> hpf;
    std::array<double, 2> prevOut {};
    LinearSmoother smThr, smMix;
    GainSmoother smMakeup;
};
} // namespace xaza::bus
