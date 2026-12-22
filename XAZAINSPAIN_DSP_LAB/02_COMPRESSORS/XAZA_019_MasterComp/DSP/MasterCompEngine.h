// XAZA MASTER COMP (catalogue 019) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a transparent mastering compressor with separate peak and RMS
// detectors; no other product's code or behaviour is copied.
//
// Per channel two detectors:
//   peak: env = max(|x|, a_pk * env) (instant attack, exponential release "Peak Release"), L_pk = 20 log10(env);
//   RMS : P = one-pole mean square (10 ms window), L_now = 10 log10(P); L_rms = L_now when rising, otherwise it falls
//         towards L_now with the time constant "RMS Release" (dB domain).
//   Detector level L = max(L_rms, L_pk - Crest): Crest sets how far above the RMS level a peak must be to take over.
// Stereo sensitivity (link) s: L_c' = (1 - s) L_c + s max(L_L, L_R); each channel has its own gain.
// Static curve: threshold, ratio 1 .. 20, continuous knee 0 .. 24 dB (Core compressorGainDb).
// Gain smoothing: attack only (the releases live in the detectors). Output gain, Mix. Latency 0.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::mst
{
using namespace xaza::dsp;

inline constexpr double rmsWindowS = 0.010;

struct Params
{
    double thresholdDb = -18.0;   // -40 .. 0
    double ratio = 2.0;           // 1 .. 20
    double kneeDb = 6.0;          // 0 .. 24
    double attackMs = 10.0;       // 0.1 .. 100
    double peakReleaseMs = 80.0;  // 5 .. 1000
    double rmsReleaseMs = 400.0;  // 20 .. 3000
    double crestDb = 12.0;        // 0 .. 30
    double link = 1.0;            // 0 .. 1 (stereo sensitivity)
    double outputDb = 0.0;        // -12 .. +24
    double mix = 1.0;             // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };   // detectorDb = max detector level
};

/** Static gain (dB, <= 0) for a detector level in dB. */
inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    return compressorGainDb (levelDb, p.thresholdDb, std::clamp (p.ratio, 1.0, 20.0), std::clamp (p.kneeDb, 0.0, 24.0));
}

/** Steady-state output level for a constant (DC) input level, Mix 100 % (peak and RMS detectors agree on DC). */
inline double steadyOutputDb (double inDb, const Params& p) noexcept { return inDb + staticGainDb (inDb, p) + p.outputDb; }

class Engine
{
public:
    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        smThr.prepare (fs, 0.02, p.thresholdDb);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        aWin = timeConstantCoeff (rmsWindowS, fs);
        setParams (p);
        reset();
    }

    void reset()
    {
        env = {}; power = {}; lRms = { -240.0, -240.0 }; y = {};
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (std::clamp (p.thresholdDb, -40.0, 0.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -12.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        ratio = std::clamp (p.ratio, 1.0, 20.0);
        knee = std::clamp (p.kneeDb, 0.0, 24.0);
        crest = std::clamp (p.crestDb, 0.0, 30.0);
        link = std::clamp (p.link, 0.0, 1.0);
        aAtt = timeConstantCoeff (std::clamp (p.attackMs, 0.1, 100.0) * 0.001, fs);
        aPk = timeConstantCoeff (std::clamp (p.peakReleaseMs, 5.0, 1000.0) * 0.001, fs);
        aRms = timeConstantCoeff (std::clamp (p.rmsReleaseMs, 20.0, 3000.0) * 0.001, fs);
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smThr.snap (std::clamp (np.thresholdDb, -40.0, 0.0));
        smOut.snapDb (std::clamp (np.outputDb, -12.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, detMax = -240.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), out = smOut.next(), mix = smMix.next();
            std::array<double, 2> lev { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i], ax = std::abs (x);
                inPeak = std::max (inPeak, ax);
                env[(size_t) c] = std::max (ax, aPk * env[(size_t) c]);
                power[(size_t) c] = x * x + aWin * (power[(size_t) c] - x * x);
                const double now = powerToDb (power[(size_t) c], -240.0);
                auto& lr = lRms[(size_t) c];
                lr = now >= lr ? now : now + aRms * (lr - now);
                lev[(size_t) c] = std::max (lr, gainToDb (env[(size_t) c], -240.0) - crest);
            }
            const double lmax = channels > 1 ? std::max (lev[0], lev[1]) : lev[0];
            detMax = std::max (detMax, lmax);
            for (int c = 0; c < channels; ++c)
            {
                const double l = lev[(size_t) c] + link * (lmax - lev[(size_t) c]);
                const double gc = compressorGainDb (l, thr, ratio, knee);
                auto& g = y[(size_t) c];
                g = gc < g ? gc + aAtt * (g - gc) : gc;
                minGr = std::min (minGr, g);
                const double x = ch[c][i];
                const double o = x + mix * (x * dbToGain (g) * out - x);
                ch[c][i] = (float) o;
                outPeak = std::max (outPeak, std::abs (o));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) std::max (-120.0, detMax));
    }

    Meters meters;

private:
    double fs = 48000.0, aWin = 0.0, aAtt = 0.0, aPk = 0.0, aRms = 0.0, ratio = 2.0, knee = 6.0, crest = 12.0, link = 1.0;
    std::array<double, 2> env {}, power {}, lRms { -240.0, -240.0 }, y {};
    int channels = 2;
    Params p;
    LinearSmoother smThr, smMix;
    GainSmoother smOut;
};
} // namespace xaza::mst
