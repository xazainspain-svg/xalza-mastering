// XAZA MULTIBAND COMP (catalogue 025) - DSP engine. C++20, no JUCE, no allocation in process() (except when the
// number of bands changes). Latency 0.
// Signal flow:
//   input -> (optional M/S encode) -> LR4 tree, 2..4 bands (allpass-compensated: sum of bands = allpass of input)
//   each band, per channel: detector (peak <-> RMS, sine-calibrated) -> stereo link (max) -> soft-knee gain computer
//              -> attack/release smoothing in dB -> gain x makeup x on/solo gain
//   sum of bands -> (M/S decode) -> global mix against the sum of the dry bands (same allpass phase) -> output gain
// Delta: sum of (compressed band - dry band), before makeup: exactly what the compression removes.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <vector>

namespace xaza::mbcomp
{
using namespace xaza::dsp;

inline constexpr int maxBands = 4;

struct BandParams
{
    bool on = true, solo = false;
    double thresholdDb = -20.0;   // -60 .. 0
    double ratio = 2.0;           // 1 .. 20
    double attackMs = 10.0;       // 0.1 .. 200
    double releaseMs = 150.0;     // 5 .. 2000
    double makeupDb = 0.0;        // -12 .. +24
};

enum class StereoMode { Stereo = 0, MidSide = 1 };

struct Params
{
    int numBands = 3;
    std::array<double, maxBands - 1> crossoverHz { 150.0, 2000.0, 8000.0 };
    double kneeDb = 6.0;          // 0 .. 24 (all bands)
    double detectorRms = 0.0;     // 0 = peak, 1 = RMS (10 ms)
    double link = 1.0;            // 0 .. 1 (Stereo mode)
    StereoMode stereo = StereoMode::Stereo;
    double mix = 1.0;
    bool delta = false;
    double outputDb = 0.0;
    std::array<BandParams, maxBands> bands {};
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f };
    std::array<std::atomic<float>, maxBands> grDb {}, levelDb {};   // per band: min gain reduction / max detector level in the block
    Meters() { for (auto& g : grDb) g.store (0.0f); for (auto& l : levelDb) l.store (-120.0f); }
};

inline double bandGainDb (double levelDb, const BandParams& b, double kneeDb) noexcept
{
    return compressorGainDb (levelDb, std::clamp (b.thresholdDb, -60.0, 0.0), std::clamp (b.ratio, 1.0, 20.0), std::clamp (kneeDb, 0.0, 24.0));
}

class Engine
{
public:
    Meters meters;

    void prepare (double sampleRate, int maximumBlock, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        maxBlock = std::max (16, maximumBlock);
        aRms = timeConstantCoeff (0.010, fs);
        xoVec.reserve (maxBands);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        for (auto& b : bandState) { b.thr.prepare (fs, 0.02, -20.0); b.invRatio.prepare (fs, 0.02, 0.5); b.makeup.prepare (fs, 0.02, 0.0); b.gain.prepare (fs, 0.02, 1.0); }
        smKnee.prepare (fs, 0.02, p.kneeDb);
        snapParams (p);
        reset();
    }

    void reset()
    {
        for (auto& s : splitter) s.reset();
        for (auto& b : bandState) { b.ms = {}; b.y = {}; }
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np)
    {
        if (np.numBands != p.numBands) { p = np; rebuildSplitter(); }
        p = np;
        applyTargets();
    }

    void snapParams (const Params& np)
    {
        p = np;
        rebuildSplitter();
        applyTargets();
        smOut.snapDb (p.outputDb); smMix.snap (std::clamp (p.mix, 0.0, 1.0)); smKnee.snap (std::clamp (p.kneeDb, 0.0, 24.0));
        for (auto& b : bandState) { b.thr.snap (b.thr.getTarget()); b.invRatio.snap (b.invRatio.getTarget()); b.makeup.snapDb (b.makeupTarget); b.gain.snap (b.gain.getTarget()); }
    }

    /** In-place stereo (or mono: ch[1] may be null). */
    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        std::array<double, maxBands> minGr {}, maxLev {};
        maxLev.fill (-240.0);
        const bool msMode = p.stereo == StereoMode::MidSide && channels == 2;
        const double link = msMode ? 0.0 : std::clamp (p.link, 0.0, 1.0);
        const double rmsAmt = std::clamp (p.detectorRms, 0.0, 1.0);
        const int nb = std::clamp (p.numBands, 2, maxBands);

        for (int i = 0; i < n; ++i)
        {
            if ((counter++ & 31) == 0) smoothCrossovers (32);
            double x[2] { ch[0][i], channels > 1 ? (double) ch[1][i] : 0.0 };
            if (msMode) { const double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]); x[0] = m; x[1] = s; }
            double bands[2][MultibandSplitter::maxBands];
            for (int c = 0; c < channels; ++c) splitter[(size_t) c].process (x[c], bands[c]);

            const double knee = smKnee.next(), mix = smMix.next(), outG = smOut.next();
            double wet[2] { 0, 0 }, dry[2] { 0, 0 }, removed[2] { 0, 0 };
            for (int b = 0; b < nb; ++b)
            {
                auto& st = bandState[(size_t) b];
                const double thr = st.thr.next(), ratio = 1.0 / st.invRatio.next(), mk = st.makeup.next(), bg = st.gain.next();
                double lev[2] { -240.0, -240.0 };
                for (int c = 0; c < channels; ++c)
                {
                    const double s = bands[c][b];
                    st.ms[(size_t) c] = s * s + aRms * (st.ms[(size_t) c] - s * s);
                    const double pk = std::abs (s), rms = std::sqrt (2.0 * st.ms[(size_t) c]);
                    lev[c] = gainToDb (pk + rmsAmt * (rms - pk), -240.0);
                }
                if (channels == 2 && link > 0.0)
                {
                    const double lmax = std::max (lev[0], lev[1]);
                    lev[0] += link * (lmax - lev[0]); lev[1] += link * (lmax - lev[1]);
                }
                for (int c = 0; c < channels; ++c)
                {
                    maxLev[(size_t) b] = std::max (maxLev[(size_t) b], lev[c]);
                    const double gc = compressorGainDb (lev[c], thr, ratio, knee);
                    double& y = st.y[(size_t) c];
                    y = gc + (gc < y ? st.aAtt : st.aRel) * (y - gc);
                    minGr[(size_t) b] = std::min (minGr[(size_t) b], y);
                    const double s = bands[c][b], comp = s * dbToGain (y);
                    wet[c] += comp * mk * bg;
                    dry[c] += s * bg;
                    removed[c] += (comp - s) * bg;
                }
            }
            for (int c = 0; c < channels; ++c) wet[c] = p.delta ? removed[c] : dry[c] + mix * (wet[c] - dry[c]);
            if (msMode) { const double l = wet[0] + wet[1], r = wet[0] - wet[1]; wet[0] = l; wet[1] = r; }
            for (int c = 0; c < channels; ++c)
            {
                const float y = (float) (wet[c] * outG);
                ch[c][i] = y;
                outPk = std::max (outPk, std::abs (y));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPk, -120.0));
        for (int b = 0; b < maxBands; ++b)
        {
            meters.grDb[(size_t) b].store (b < nb ? (float) std::max (-48.0, minGr[(size_t) b]) : 0.0f);
            meters.levelDb[(size_t) b].store (b < nb ? (float) std::max (-120.0, maxLev[(size_t) b]) : -120.0f);
        }
    }

    /** Current (smoothed) crossover frequencies, for the editor. */
    double crossover (int i) const noexcept { return xoSmooth[(size_t) std::clamp (i, 0, maxBands - 2)]; }

private:
    struct BandState
    {
        LinearSmoother thr, invRatio, gain;
        GainSmoother makeup;
        std::array<double, 2> ms {}, y {};
        double aAtt = 0, aRel = 0, makeupTarget = 0;
    };

    void applyTargets()
    {
        const int nb = std::clamp (p.numBands, 2, maxBands);
        bool anySolo = false;
        for (int b = 0; b < nb; ++b) anySolo = anySolo || p.bands[(size_t) b].solo;
        for (int b = 0; b < maxBands; ++b)
        {
            const auto& bp = p.bands[(size_t) b];
            auto& st = bandState[(size_t) b];
            const bool active = bp.on;
            st.thr.setTarget (active ? std::clamp (bp.thresholdDb, -60.0, 0.0) : 0.0);
            st.invRatio.setTarget (active ? 1.0 / std::clamp (bp.ratio, 1.0, 20.0) : 1.0);
            st.makeupTarget = active ? std::clamp (bp.makeupDb, -12.0, 24.0) : 0.0;
            st.makeup.setTargetDb (st.makeupTarget);
            st.gain.setTarget (anySolo && ! bp.solo ? 0.0 : 1.0);
            st.aAtt = timeConstantCoeff (std::clamp (bp.attackMs, 0.1, 200.0) * 0.001, fs);
            st.aRel = timeConstantCoeff (std::clamp (bp.releaseMs, 5.0, 2000.0) * 0.001, fs);
        }
        smKnee.setTarget (std::clamp (p.kneeDb, 0.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smOut.setTargetDb (p.outputDb);
    }

    std::array<double, maxBands - 1> sortedCrossovers() const noexcept
    {
        std::array<double, maxBands - 1> xo = p.crossoverHz;
        const double hiLim = std::min (20000.0, 0.45 * fs);
        for (auto& x : xo) x = std::clamp (x, 20.0, hiLim);
        for (int i = 1; i < maxBands - 1; ++i) xo[(size_t) i] = std::max (xo[(size_t) i], xo[(size_t) (i - 1)] * 1.26);
        for (auto& x : xo) x = std::min (x, hiLim);
        return xo;
    }

    void rebuildSplitter()
    {
        const auto xo = sortedCrossovers();
        xoVec.clear();
        for (int i = 0; i < std::clamp (p.numBands, 2, maxBands) - 1; ++i) xoVec.push_back (xo[(size_t) i]);
        for (auto& s : splitter) s.prepare (fs, xoVec);
        xoSmooth = xo;
    }

    void smoothCrossovers (int m) noexcept
    {
        const auto target = sortedCrossovers();
        const double a = std::exp (-(double) m / (0.03 * fs));
        for (int i = 0; i < p.numBands - 1; ++i)
        {
            double& cur = xoSmooth[(size_t) i];
            const double t = target[(size_t) i];
            if (std::abs (std::log (cur / t)) < 1.0e-6) continue;
            cur = std::exp (std::log (t) + a * (std::log (cur) - std::log (t)));
            for (auto& s : splitter) s.setCrossover (i, cur);
        }
    }

    double fs = 48000.0, aRms = 0.0;
    int channels = 2, maxBlock = 512;
    unsigned counter = 0;
    Params p;
    std::array<MultibandSplitter, 2> splitter;
    std::vector<double> xoVec;
    std::array<double, maxBands - 1> xoSmooth { 150.0, 2000.0, 8000.0 };
    std::array<BandState, maxBands> bandState;
    LinearSmoother smKnee, smMix;
    GainSmoother smOut;
};
} // namespace xaza::mbcomp
