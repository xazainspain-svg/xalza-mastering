// XAZA MULTIMODE COMP (catalogue 012) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a mastering / bus compressor with three gain-smoothing modes,
// a sidechain high-pass and Link / M-S / Dual stereo modes; no other product's code or behaviour is copied.
//
// Detector (per processing channel): mean square with a 1 ms window, optional 2nd-order sidechain high-pass in front.
// Static curve: threshold, ratio 1 .. 10, knee 0 .. 18 dB (Core compressorGainDb).
// Gain smoothing in dB, towards the target G (<= 0):
//   Clean  : one pole, attack when G < y, release otherwise.
//   Program: as Clean, but the release time grows with the depth of the gain reduction:
//            tau = Release * (1 + |y| / 12 dB) (twice as slow at 12 dB GR, three times at 24 dB).
//   Smooth : two one-poles in series, each with half the time constant (rounder corners, less ripple).
// Stereo: Link (both channels follow the louder detector), M/S (Mid and Side compressed separately), Dual (L, R separately).
// Output gain, Mix. Latency 0.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::mmc
{
using namespace xaza::dsp;

inline constexpr double detectorWindowS = 0.001;
inline constexpr double programScaleDb = 12.0;

enum class Mode { Clean = 0, Program = 1, Smooth = 2 };
enum class Stereo { Link = 0, MidSide = 1, Dual = 2 };

struct Params
{
    double thresholdDb = -18.0;   // -40 .. 0
    double ratio = 2.0;           // 1 .. 10
    double kneeDb = 6.0;          // 0 .. 18
    double attackMs = 10.0;       // 0.05 .. 100
    double releaseMs = 150.0;     // 10 .. 2000
    Mode mode = Mode::Clean;
    double sidechainHpfHz = 0.0;  // 0 = off, else 20 .. 500
    Stereo stereo = Stereo::Link;
    double outputDb = 0.0;        // -12 .. +24
    double mix = 1.0;             // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };
};

inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    return compressorGainDb (levelDb, p.thresholdDb, std::clamp (p.ratio, 1.0, 10.0), std::clamp (p.kneeDb, 0.0, 18.0));
}

/** Steady-state output level for a constant (DC) input level, Mix 100 %, sidechain filter off. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept { return inDb + staticGainDb (inDb, p) + p.outputDb; }

/** Program mode: seconds for the gain reduction to recover from g0 to g1 dB (g0 > g1 > 0) with the target at 0 dB. */
inline double programReleaseSeconds (double g0, double g1, double releaseS) noexcept
{
    return releaseS * (std::log (g0 / g1) + (g0 - g1) / programScaleDb);
}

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
        aWin = timeConstantCoeff (detectorWindowS, fs);
        appliedHpf = -1.0;
        setParams (p);
        reset();
    }

    void reset()
    {
        power = {}; y1 = {}; y = {};
        for (auto& b : hpf) b.reset();
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (std::clamp (p.thresholdDb, -40.0, 0.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -12.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        ratio = std::clamp (p.ratio, 1.0, 10.0);
        knee = std::clamp (p.kneeDb, 0.0, 18.0);
        tAtt = std::clamp (p.attackMs, 0.05, 100.0) * 0.001;
        tRel = std::clamp (p.releaseMs, 10.0, 2000.0) * 0.001;
        aAtt = timeConstantCoeff (tAtt, fs);
        aRel = timeConstantCoeff (tRel, fs);
        aAtt2 = timeConstantCoeff (0.5 * tAtt, fs);
        aRel2 = timeConstantCoeff (0.5 * tRel, fs);
        if (p.stereo != stereo) { stereo = p.stereo; y1 = {}; y = {}; power = {}; for (auto& b : hpf) b.reset(); }
        const double hz = p.sidechainHpfHz >= 20.0 ? std::min (p.sidechainHpfHz, 500.0) : 0.0;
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
        smOut.snapDb (std::clamp (np.outputDb, -12.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        const bool ms = channels > 1 && stereo == Stereo::MidSide, link = channels > 1 && stereo == Stereo::Link;
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, detMax = -240.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), out = smOut.next(), mix = smMix.next();
            std::array<double, 2> x { ch[0][i], channels > 1 ? (double) ch[1][i] : 0.0 }, v = x;
            for (int c = 0; c < channels; ++c) inPeak = std::max (inPeak, std::abs (x[(size_t) c]));
            if (ms) v = { 0.5 * (x[0] + x[1]), 0.5 * (x[0] - x[1]) };
            std::array<double, 2> lev { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double s = appliedHpf > 0.0 ? hpf[(size_t) c].process (v[(size_t) c]) : v[(size_t) c];
                auto& pw = power[(size_t) c];
                pw = s * s + aWin * (pw - s * s);
                lev[(size_t) c] = powerToDb (pw, -240.0);
            }
            if (link) lev[0] = lev[1] = std::max (lev[0], lev[1]);
            detMax = std::max ({ detMax, lev[0], channels > 1 ? lev[1] : -240.0 });
            std::array<double, 2> o {};
            for (int c = 0; c < channels; ++c)
            {
                const double G = compressorGainDb (lev[(size_t) c], thr, ratio, knee);
                const double g = smooth ((size_t) c, G);
                minGr = std::min (minGr, g);
                o[(size_t) c] = v[(size_t) c] * dbToGain (g);
            }
            if (ms) o = { o[0] + o[1], o[0] - o[1] };
            for (int c = 0; c < channels; ++c)
            {
                const double d = x[(size_t) c], r = d + mix * (o[(size_t) c] * out - d);
                ch[c][i] = (float) r;
                outPeak = std::max (outPeak, std::abs (r));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) std::max (-120.0, detMax));
    }

    Meters meters;

private:
    double smooth (size_t c, double G) noexcept
    {
        auto& g = y[c];
        switch (p.mode)
        {
            case Mode::Program:
            {
                if (G < g) { g = G + aAtt * (g - G); break; }
                const double a = std::exp (-1.0 / (tRel * (1.0 + std::abs (g) / programScaleDb) * fs));
                g = G + a * (g - G);
                break;
            }
            case Mode::Smooth:
            {
                auto& s = y1[c];
                s = G + (G < s ? aAtt2 : aRel2) * (s - G);
                g = s + (s < g ? aAtt2 : aRel2) * (g - s);
                break;
            }
            case Mode::Clean:
            default:
                g = G + (G < g ? aAtt : aRel) * (g - G);
                break;
        }
        return g;
    }

    double fs = 48000.0, aWin = 0.0, aAtt = 0.0, aRel = 0.0, aAtt2 = 0.0, aRel2 = 0.0, tAtt = 0.01, tRel = 0.15, ratio = 2.0, knee = 6.0, appliedHpf = -1.0;
    std::array<double, 2> power {}, y1 {}, y {};
    std::array<Biquad, 2> hpf;
    int channels = 2;
    Stereo stereo = Stereo::Link;
    Params p;
    LinearSmoother smThr, smMix;
    GainSmoother smOut;
};
} // namespace xaza::mmc
