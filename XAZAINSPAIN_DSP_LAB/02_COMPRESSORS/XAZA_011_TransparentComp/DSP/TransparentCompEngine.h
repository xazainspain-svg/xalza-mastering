// XAZA TRANSPARENT COMP - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. See ALGORITHM.md for the signal flow and the design decisions.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::tcomp
{
using namespace xaza::dsp;

enum class StereoMode { Stereo = 0, MidSide = 1 };

struct Params
{
    double thresholdDb = -18.0;  // -60 .. 0
    double ratio = 2.0;          // 1 .. 20
    double kneeDb = 6.0;         // 0 .. 24
    double attackMs = 10.0;      // 0.05 .. 200
    double releaseMs = 150.0;    // 5 .. 3000
    double autoRelease = 0.0;    // 0 .. 1: program-dependent release (slow after sustained compression, fast after short peaks)
    double detectorRms = 0.0;    // 0 = peak, 1 = RMS (10 ms, sine-calibrated)
    double sidechainHpfHz = 0.0; // 0 = off, else 20 .. 400 Hz (2nd order)
    double link = 1.0;           // 0 .. 1 (Stereo mode)
    StereoMode stereo = StereoMode::Stereo;
    double makeupDb = 0.0;       // -12 .. +24
    bool autoMakeup = false;     // adds -0.5 * G(0 dBFS): half the static reduction of a full-scale level
    double mix = 1.0;            // 0 .. 1 (parallel)
    bool delta = false;          // monitor what the compressor removes (compressed before makeup - input)
    double outputDb = 0.0;       // -24 .. +12
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };
};

/** Static curve (soft knee, Giannoulis / Massberg / Reiss 2012), dB in -> gain dB (<= 0). */
inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    return compressorGainDb (levelDb, p.thresholdDb, std::max (1.0, p.ratio), std::max (0.0, p.kneeDb));
}

inline double autoMakeupDb (const Params& p) noexcept { return -0.5 * staticGainDb (0.0, p); }

class Engine
{
public:
    void prepare (double sampleRate, int maximumBlock, int numChannels)
    {
        fs = sampleRate;
        maxBlock = std::max (16, maximumBlock);
        channels = std::clamp (numChannels, 1, 2);
        aRms = timeConstantCoeff (0.010, fs);
        smThr.prepare (fs, 0.02, p.thresholdDb);
        smInvRatio.prepare (fs, 0.02, 1.0 / std::max (1.0, p.ratio));
        smKnee.prepare (fs, 0.02, p.kneeDb);
        smMakeup.prepare (fs, 0.02, totalMakeup (p));
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        appliedHpf = -1.0;
        reset();
    }

    void reset()
    {
        for (auto& b : hpf) b.reset();
        ms = {}; yFast = {}; ySlow = {};
    }

    int latency() const noexcept { return 0; }

    /** Audio thread, before process(); never allocates. */
    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (std::clamp (p.thresholdDb, -60.0, 0.0));
        smInvRatio.setTarget (1.0 / std::clamp (p.ratio, 1.0, 20.0));
        smKnee.setTarget (std::clamp (p.kneeDb, 0.0, 24.0));
        smMakeup.setTargetDb (totalMakeup (p));
        smOut.setTargetDb (p.outputDb);
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        const double att = std::clamp (p.attackMs, 0.05, 200.0) * 0.001, rel = std::clamp (p.releaseMs, 5.0, 3000.0) * 0.001;
        aAtt = timeConstantCoeff (att, fs);
        aRel = timeConstantCoeff (rel, fs);
        // slow envelope of the automatic release: attack and release 5x the release time, so short peaks
        // barely move it while sustained compression pulls it down and then holds the gain longer
        aAttSlow = timeConstantCoeff (5.0 * rel, fs);
        aRelSlow = timeConstantCoeff (5.0 * rel, fs);
        const double hz = p.sidechainHpfHz >= 20.0 ? std::min (p.sidechainHpfHz, 400.0) : 0.0;
        if (hz < appliedHpf || hz > appliedHpf)
        {
            if (hz > 0.0)
            {
                const auto k = designBiquad (FilterType::HighPass, fs, hz, 0.7071067811865476);
                for (auto& b : hpf) b.setCoeffs (k);   // state kept: no click when moving the frequency
            }
            appliedHpf = hz;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smThr.snap (std::clamp (np.thresholdDb, -60.0, 0.0));
        smInvRatio.snap (1.0 / std::clamp (np.ratio, 1.0, 20.0));
        smKnee.snap (std::clamp (np.kneeDb, 0.0, 24.0));
        smMakeup.snapDb (totalMakeup (np));
        smOut.snapDb (np.outputDb);
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        for (int start = 0; start < n; start += maxBlock)
        {
            const int len = std::min (maxBlock, n - start);
            float* sub[2] = { ch[0] + start, channels > 1 ? ch[1] + start : nullptr };
            processBlock (sub, len);
        }
    }

    Meters meters;

private:
    static double totalMakeup (const Params& q) noexcept { return q.makeupDb + (q.autoMakeup ? autoMakeupDb (q) : 0.0); }

    void processBlock (float* const* ch, int n) noexcept
    {
        const bool msMode = p.stereo == StereoMode::MidSide && channels == 2;
        const double link = msMode ? 0.0 : std::clamp (p.link, 0.0, 1.0);
        const double rmsAmt = std::clamp (p.detectorRms, 0.0, 1.0), autoRel = std::clamp (p.autoRelease, 0.0, 1.0);
        const bool useHpf = appliedHpf > 0.0;
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, maxLevel = -240.0;

        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), invR = smInvRatio.next(), knee = smKnee.next();
            const double makeup = smMakeup.next(), outG = smOut.next(), mix = smMix.next();
            const double ratio = 1.0 / invR;

            float x[2] { ch[0][i], channels > 1 ? ch[1][i] : 0.0f };
            for (int c = 0; c < channels; ++c) inPeak = std::max (inPeak, (double) std::abs (x[c]));
            if (msMode) MidSide::encode (x[0], x[1]);

            double lev[2] { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c)
            {
                double s = x[c];
                if (useHpf) s = hpf[(size_t) c].process (s);
                ms[(size_t) c] = s * s + aRms * (ms[(size_t) c] - s * s);
                const double pk = std::abs (s), rms = std::sqrt (2.0 * ms[(size_t) c]);   // sine-calibrated: rms * sqrt2 == peak
                lev[c] = gainToDb (pk + rmsAmt * (rms - pk), -240.0);
            }
            if (channels == 2 && link > 0.0)
            {
                const double lmax = std::max (lev[0], lev[1]);
                lev[0] += link * (lmax - lev[0]);
                lev[1] += link * (lmax - lev[1]);
            }

            double g[2] { 0.0, 0.0 };
            for (int c = 0; c < channels; ++c)
            {
                maxLevel = std::max (maxLevel, lev[c]);
                const double gc = compressorGainDb (lev[c], thr, ratio, knee);
                double& yf = yFast[(size_t) c];
                double& ys = ySlow[(size_t) c];
                yf = gc + (gc < yf ? aAtt : aRel) * (yf - gc);       // branching smoothing in the dB domain
                ys = gc + (gc < ys ? aAttSlow : aRelSlow) * (ys - gc);
                g[c] = yf + autoRel * (std::min (yf, ys) - yf);
                minGr = std::min (minGr, g[c]);
            }

            for (int c = 0; c < channels; ++c)
            {
                const double comp = x[c] * dbToGain (g[c]);
                x[c] = (float) (p.delta ? comp - x[c] : comp * makeup);
            }
            if (msMode) MidSide::decode (x[0], x[1]);

            for (int c = 0; c < channels; ++c)
            {
                const double d = ch[c][i];
                double y = p.delta ? x[c] : d + mix * (x[c] - d);
                y *= outG;
                ch[c][i] = (float) y;
                outPeak = std::max (outPeak, std::abs (y));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) std::max (-120.0, maxLevel));
    }

    double fs = 48000.0, aRms = 0.0, aAtt = 0.0, aRel = 0.0, aAttSlow = 0.0, aRelSlow = 0.0, appliedHpf = -1.0;
    int maxBlock = 512, channels = 2;
    Params p;
    std::array<Biquad, 2> hpf;   // sidechain high-pass, 2nd-order Butterworth (12 dB/oct)
    std::array<double, 2> ms {}, yFast {}, ySlow {};
    LinearSmoother smThr, smInvRatio, smKnee, smMix;
    GainSmoother smMakeup, smOut;
};
} // namespace xaza::tcomp
