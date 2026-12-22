// XAZA OPTO COMP (catalogue 017) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a two-control program-dependent leveller; no circuit is modelled.
//
// Detector: stereo RMS (mean of the channel powers, one-pole 5 ms), optional 2nd-order high-pass on the detector only.
// Static curve: threshold = -0.4 dB per % of Peak Reduction (0 .. -40 dBFS);
//   Compress: ratio 3, knee 18 dB. Limit: ratio 12, knee 8 dB.
// Program-dependent release ("memory"): the gain is the weighted sum of two dB-domain followers of the static gain:
//   fast (weight 0.6): attack 10 ms, release 80 ms;  slow (weight 0.4): attack 0.8 s, release 2.5 s.
//   After a short peak only the fast part is charged, so it recovers in tens of ms; after sustained compression the
//   slow part is charged too, so recovery has two stages (quick first, then slow). Both settle on the static gain, so
//   the steady-state curve is exact. Own model, documented in ALGORITHM.md. Mix (parallel), Gain. Latency 0.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::opto
{
using namespace xaza::dsp;

enum class Mode { Compress = 0, Limit = 1 };

inline constexpr double detectorS = 0.005, fastAttackS = 0.010, fastReleaseS = 0.080, slowAttackS = 0.8, slowReleaseS = 2.5, fastWeight = 0.6;

struct Params
{
    double peakReduction = 30.0;  // 0 .. 100 %
    double gainDb = 0.0;          // 0 .. +30
    Mode mode = Mode::Compress;
    double sidechainHpfHz = 0.0;  // 0 = off, else 20 .. 400
    double mix = 1.0;             // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };   // detectorDb = detector RMS level
};

inline double thresholdFor (double peakReduction) noexcept { return -0.4 * std::clamp (peakReduction, 0.0, 100.0); }
inline double ratioFor (Mode m) noexcept { return m == Mode::Limit ? 12.0 : 3.0; }
inline double kneeFor (Mode m) noexcept { return m == Mode::Limit ? 8.0 : 18.0; }

/** Static gain (dB, <= 0) for a detector level in dB. */
inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    return compressorGainDb (levelDb, thresholdFor (p.peakReduction), ratioFor (p.mode), kneeFor (p.mode));
}

/** Steady-state output level for a constant (DC) input level, Mix 100 %. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept { return inDb + staticGainDb (inDb, p) + p.gainDb; }

class Engine
{
public:
    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        smThr.prepare (fs, 0.02, thresholdFor (p.peakReduction));
        smGain.prepare (fs, 0.02, p.gainDb);
        smMix.prepare (fs, 0.02, p.mix);
        aDet = timeConstantCoeff (detectorS, fs);
        aFa = timeConstantCoeff (fastAttackS, fs); aFr = timeConstantCoeff (fastReleaseS, fs);
        aSa = timeConstantCoeff (slowAttackS, fs); aSr = timeConstantCoeff (slowReleaseS, fs);
        appliedHpf = -1.0;
        setParams (p);
        reset();
    }

    void reset()
    {
        for (auto& b : hpf) b.reset();
        power = 0.0; yFast = ySlow = 0.0;
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (thresholdFor (p.peakReduction));
        smGain.setTargetDb (std::clamp (p.gainDb, 0.0, 30.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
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
        smThr.snap (thresholdFor (np.peakReduction));
        smGain.snapDb (std::clamp (np.gainDb, 0.0, 30.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        const bool useHpf = appliedHpf > 0.0;
        const double ratio = ratioFor (p.mode), knee = kneeFor (p.mode);
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), gain = smGain.next(), mix = smMix.next();
            const double x[2] { ch[0][i], channels > 1 ? ch[1][i] : 0.0 };
            double pw = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                inPeak = std::max (inPeak, std::abs (x[c]));
                const double s = useHpf ? hpf[(size_t) c].process (x[c]) : x[c];
                pw += s * s;
            }
            power = pw / channels + aDet * (power - pw / channels);
            const double gc = compressorGainDb (powerToDb (power, -240.0), thr, ratio, knee);
            yFast = gc + (gc < yFast ? aFa : aFr) * (yFast - gc);
            ySlow = gc + (gc < ySlow ? aSa : aSr) * (ySlow - gc);
            const double g = fastWeight * yFast + (1.0 - fastWeight) * ySlow;
            minGr = std::min (minGr, g);
            const double lin = dbToGain (g) * gain;
            for (int c = 0; c < channels; ++c)
            {
                const double y = x[c] + mix * (x[c] * lin - x[c]);
                ch[c][i] = (float) y;
                outPeak = std::max (outPeak, std::abs (y));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) powerToDb (power, -120.0));
    }

    Meters meters;

private:
    double fs = 48000.0, aDet = 0.0, aFa = 0.0, aFr = 0.0, aSa = 0.0, aSr = 0.0, appliedHpf = -1.0, power = 0.0, yFast = 0.0, ySlow = 0.0;
    int channels = 2;
    Params p;
    std::array<Biquad, 2> hpf;
    LinearSmoother smThr, smMix;
    GainSmoother smGain;
};
} // namespace xaza::opto
