// XAZA VOCAL LEVELER (catalogue 072) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a one-knob vocal chain (downward expander/gate, compressor with
// automatic make-up, look-ahead peak ceiling). No product is modelled; values below are own design choices.
//
// Detector: stereo RMS (mean of the channel powers, one-pole 5 ms), optional 2nd-order high-pass on the detector only.
// Gate (downward expander): below Gate threshold the gain falls 3 dB per dB, at most 40 dB. Opening 0.5 ms;
//   closing waits 50 ms (hold) and then moves with an 80 ms time constant. Gate at -80 dBFS = off.
// Compression knob C (0..100 %): threshold -0.36*C dBFS RMS, ratio 1 + 0.05*C (1..6), knee 12 dB.
//   Attack 5 ms, release Fast 60 / Medium 150 / Slow 400 ms (dB-domain one-pole). C = 0 is exactly unity.
// Auto make-up: + the static gain reduction at -18 dBFS RMS, so a -18 dBFS RMS vocal keeps its level.
// Ceiling: look-ahead (2 ms) peak limiter. Required gain r = min(1, ceiling/|x|) over the channels; running minimum over
//   L+1 samples, 60 ms release, then a moving average over L+1 samples. Every average that touches sample m contains
//   only values <= r[m], so the delayed output never exceeds the ceiling (up to float rounding). Latency L = round(2 ms).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::vlv
{
using namespace xaza::dsp;

enum class Release { Fast = 0, Medium = 1, Slow = 2 };

inline constexpr double detectorS = 0.005, attackS = 0.005, gateOpenS = 0.0005, gateHoldS = 0.050, gateCloseS = 0.080,
                        gateSlope = 3.0, gateRangeDb = 40.0, gateOffDb = -79.9, kneeDb = 12.0, makeupRefDb = -18.0,
                        lookaheadS = 0.002, limiterReleaseS = 0.060;

struct Params
{
    double gateDb = -80.0;        // -80 (off) .. -20 dBFS RMS
    double compression = 40.0;    // 0 .. 100 %
    Release release = Release::Medium;
    bool autoMakeup = true;
    double ceilingDb = -1.0;      // -12 .. 0 dBFS (sample peak)
    double outputDb = 0.0;        // -12 .. +12 (before the ceiling)
    double sidechainHpfHz = 0.0;  // 0 = off, else 20 .. 400
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, gateDb { 0.0f },
                       limiterDb { 0.0f }, detectorDb { -120.0f };
};

inline double thresholdFor (double c) noexcept { return -0.36 * std::clamp (c, 0.0, 100.0); }
inline double ratioFor (double c) noexcept { return 1.0 + 0.05 * std::clamp (c, 0.0, 100.0); }
inline double releaseSeconds (Release r) noexcept { return r == Release::Fast ? 0.060 : (r == Release::Slow ? 0.400 : 0.150); }
inline double compGainDb (double levelDb, double c) noexcept { return compressorGainDb (levelDb, thresholdFor (c), ratioFor (c), kneeDb); }
inline double makeupDb (const Params& p) noexcept { return p.autoMakeup ? -compGainDb (makeupRefDb, p.compression) : 0.0; }
inline double gateGainDb (double levelDb, double gateDb) noexcept
{
    if (gateDb <= gateOffDb || levelDb >= gateDb) return 0.0;
    return std::max (-gateRangeDb, gateSlope * (levelDb - gateDb));
}

/** Steady-state RMS output for a steady RMS input level (ceiling not included). */
inline double steadyOutputDb (double inDb, const Params& p) noexcept
{
    return inDb + gateGainDb (inDb, p.gateDb) + compGainDb (inDb, p.compression) + makeupDb (p) + p.outputDb;
}

inline int lookaheadSamples (double fs) noexcept { return (int) std::lround (lookaheadS * fs); }

class Engine
{
public:
    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        L = lookaheadSamples (fs);
        win = L + 1;
        for (auto& d : delay) d.assign ((size_t) L, 0.0);
        minIdx.assign ((size_t) win, 0); minVal.assign ((size_t) win, 1.0); boxBuf.assign ((size_t) win, 1.0);
        smThr.prepare (fs, 0.02, thresholdFor (p.compression));
        smRatio.prepare (fs, 0.02, ratioFor (p.compression));
        smGate.prepare (fs, 0.02, p.gateDb);
        smMakeup.prepare (fs, 0.02, makeupDb (p) + p.outputDb);
        smCeil.prepare (fs, 0.02, p.ceilingDb);
        aDet = timeConstantCoeff (detectorS, fs);
        aAtt = timeConstantCoeff (attackS, fs);
        aOpen = timeConstantCoeff (gateOpenS, fs); aClose = timeConstantCoeff (gateCloseS, fs);
        holdSamples = (int) std::lround (gateHoldS * fs);
        aLimRel = timeConstantCoeff (limiterReleaseS, fs);
        appliedHpf = -1.0;
        setParams (p);
        reset();
    }

    void reset()
    {
        for (auto& b : hpf) b.reset();
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0);
        std::fill (boxBuf.begin(), boxBuf.end(), 1.0);
        power = 0.0; yComp = 0.0; yGate = 0.0; holdLeft = 0;
        head = tail = 0; count = 0; pos = 0; dpos = 0; t = 0; gRel = 1.0; boxSum = (double) win;
    }

    int latency() const noexcept { return L; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        aRel = timeConstantCoeff (releaseSeconds (p.release), fs);
        smThr.setTarget (thresholdFor (p.compression));
        smRatio.setTarget (ratioFor (p.compression));
        smGate.setTarget (std::clamp (p.gateDb, -80.0, -20.0));
        smMakeup.setTarget (makeupDb (p) + std::clamp (p.outputDb, -12.0, 12.0));
        smCeil.setTarget (std::clamp (p.ceilingDb, -12.0, 0.0));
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
        smThr.snap (thresholdFor (np.compression));
        smRatio.snap (ratioFor (np.compression));
        smGate.snap (std::clamp (np.gateDb, -80.0, -20.0));
        smMakeup.snap (makeupDb (np) + std::clamp (np.outputDb, -12.0, 12.0));
        smCeil.snap (std::clamp (np.ceilingDb, -12.0, 0.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        const bool useHpf = appliedHpf > 0.0;
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, minGate = 0.0, minLim = 1.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), ratio = smRatio.next(), gateThr = smGate.next(), mk = smMakeup.next(), ceil = dbToGain (smCeil.next());
            const double x[2] { ch[0][i], channels > 1 ? ch[1][i] : 0.0 };
            double pw = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                inPeak = std::max (inPeak, std::abs (x[c]));
                const double s = useHpf ? hpf[(size_t) c].process (x[c]) : x[c];
                pw += s * s;
            }
            power = pw / channels + aDet * (power - pw / channels);
            const double lvl = powerToDb (power, -240.0);

            const double gc = compressorGainDb (lvl, thr, ratio, kneeDb);
            yComp = gc + (gc < yComp ? aAtt : aRel) * (yComp - gc);

            const double gg = gateGainDb (lvl, gateThr);
            if (gg >= yGate) { yGate = gg + aOpen * (yGate - gg); holdLeft = holdSamples; }
            else if (holdLeft > 0) --holdLeft;
            else yGate = gg + aClose * (yGate - gg);

            minGr = std::min (minGr, yComp); minGate = std::min (minGate, yGate);
            const double lin = dbToGain (yComp + yGate + mk);

            // look-ahead ceiling
            double v[2] {}, pk = 0.0;
            for (int c = 0; c < channels; ++c) { v[c] = x[c] * lin; pk = std::max (pk, std::abs (v[c])); }
            const double r = pk > ceil ? ceil / pk : 1.0;
            while (count > 0 && minIdx[(size_t) head] <= t - win) { head = (head + 1) % win; --count; }   // keep [t-L, t]
            while (count > 0 && minVal[(size_t) ((tail + win - 1) % win)] >= r) { tail = (tail + win - 1) % win; --count; }
            minVal[(size_t) tail] = r; minIdx[(size_t) tail] = t; tail = (tail + 1) % win; ++count;
            const double gmin = minVal[(size_t) head];
            gRel = std::min (gmin, 1.0 - aLimRel * (1.0 - gRel));
            boxSum += gRel - boxBuf[(size_t) pos];
            boxBuf[(size_t) pos] = gRel;
            const double g = std::min (1.0, boxSum / (double) win);
            minLim = std::min (minLim, g);
            for (int c = 0; c < channels; ++c)
            {
                auto& d = delay[(size_t) c];
                const double y = d[(size_t) dpos] * g;   // written exactly L samples ago
                d[(size_t) dpos] = v[c];
                ch[c][i] = (float) y;
                outPeak = std::max (outPeak, std::abs (y));
            }
            pos = (pos + 1) % win;
            dpos = (dpos + 1) % L;
            ++t;
            if ((t & 0xffff) == 0) { boxSum = 0.0; for (double b : boxBuf) boxSum += b; }   // remove rounding drift
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.gateDb.store ((float) std::max (-48.0, minGate));
        meters.limiterDb.store ((float) gainToDb (minLim, -48.0));
        meters.detectorDb.store ((float) powerToDb (power, -120.0));
    }

    Meters meters;

private:
    double fs = 48000.0, aDet = 0.0, aAtt = 0.0, aRel = 0.0, aOpen = 0.0, aClose = 0.0, aLimRel = 0.0, appliedHpf = -1.0;
    double power = 0.0, yComp = 0.0, yGate = 0.0, gRel = 1.0, boxSum = 1.0;
    int channels = 2, L = 96, win = 97, holdSamples = 0, holdLeft = 0, head = 0, tail = 0, count = 0, pos = 0, dpos = 0;
    long long t = 0;
    Params p;
    std::array<Biquad, 2> hpf;
    std::array<std::vector<double>, 2> delay;
    std::vector<long long> minIdx;
    std::vector<double> minVal, boxBuf;
    LinearSmoother smThr, smRatio, smGate, smMakeup, smCeil;
};
} // namespace xaza::vlv
