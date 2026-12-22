// XAZA PRECISION COMP (catalogue 015) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a precision compressor with selectable styles, range, lookahead,
// sidechain filters with audition and auto gain; no other product's code, behaviour, style names or presets are copied.
//
// Latency: constant 10 ms (rounded to samples). The audio path is delayed by the full 10 ms; the detector input is delayed
//   by (10 ms - Lookahead), so the detector sees the signal Lookahead earlier than it is applied. Latency never changes.
// Sidechain: internal signal -> optional 2nd-order high-pass (20 .. 1000 Hz) -> optional 2nd-order low-pass (200 .. 20000 Hz).
//   Audition sends the filtered sidechain (aligned with the latency) to the output instead of the compressed signal.
// Styles (detector window; gain smoothing; program release scale):
//   Clean peak; one pole; -    Bus RMS 10 ms; one pole; release x (1 + |GR|/12 dB)    Vocal RMS 3 ms; two stages
//   Bass  RMS 25 ms; two stages  Punch peak; two stages (rounder attack lets more of a transient through)
//   Opto  RMS 10 ms; one pole; release x (1 + |GR|/6 dB)
//   Two stages = two one-poles in series, each with half the time constant.
// Static curve: threshold, ratio 1 .. 20, knee 0 .. 24 dB (Core compressorGainDb), limited to Range (0 .. 60 dB).
// Stereo link 0 .. 100 % (in dB, towards the louder channel). Auto gain adds -0.5 x (static gain at 0 dBFS).
// Output gain, Mix against the delayed dry signal.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::prc
{
using namespace xaza::dsp;

inline constexpr double maxLookaheadS = 0.010;

enum class Style { Clean = 0, Bus = 1, Vocal = 2, Bass = 3, Punch = 4, Opto = 5 };
struct StyleDef { double windowS; bool twoStage; double programScaleDb; };
inline constexpr StyleDef styles[] = { { 0.0, false, 0.0 }, { 0.010, false, 12.0 }, { 0.003, true, 0.0 }, { 0.025, true, 0.0 }, { 0.0, true, 0.0 }, { 0.010, false, 6.0 } };
inline const StyleDef& styleDef (Style s) noexcept { return styles[std::clamp ((int) s, 0, 5)]; }

struct Params
{
    Style style = Style::Clean;
    double thresholdDb = -18.0;   // -60 .. 0
    double ratio = 4.0;           // 1 .. 20
    double kneeDb = 6.0;          // 0 .. 24
    double rangeDb = 60.0;        // 0 .. 60 (largest gain reduction)
    double attackMs = 5.0;        // 0.05 .. 250
    double releaseMs = 100.0;     // 10 .. 2500
    double lookaheadMs = 0.0;     // 0 .. 10
    double scHpfHz = 0.0;         // 0 = off, else 20 .. 1000
    double scLpfHz = 0.0;         // 0 = off, else 200 .. 20000
    bool audition = false;
    double link = 1.0;            // 0 .. 1
    bool autoGain = false;
    double outputDb = 0.0;        // -24 .. +24
    double mix = 1.0;             // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };
};

/** Static gain (dB, <= 0, limited to -Range) for a detector level in dB. */
inline double staticGainDb (double levelDb, const Params& p) noexcept
{
    const double g = compressorGainDb (levelDb, p.thresholdDb, std::clamp (p.ratio, 1.0, 20.0), std::clamp (p.kneeDb, 0.0, 24.0));
    return std::max (g, -std::clamp (p.rangeDb, 0.0, 60.0));
}

inline double autoGainDb (const Params& p) noexcept { return p.autoGain ? -0.5 * staticGainDb (0.0, p) : 0.0; }

/** Steady-state output for a constant (DC) input level, Mix 100 %, sidechain filters off. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept { return inDb + staticGainDb (inDb, p) + p.outputDb + autoGainDb (p); }

/** Program styles: seconds for the gain reduction to recover from g0 to g1 dB (target 0 dB). */
inline double programReleaseSeconds (double g0, double g1, double releaseS, double scaleDb) noexcept
{
    return releaseS * (std::log (g0 / g1) + (scaleDb > 0.0 ? (g0 - g1) / scaleDb : 0.0));
}

class Engine
{
public:
    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        lat = (int) std::lround (maxLookaheadS * fs);
        mainDelay.prepare (channels, lat + 1); mainDelay.setDelay (lat);
        scDelay.prepare (channels, lat + 1);
        auDelay.prepare (channels, lat + 1);
        smThr.prepare (fs, 0.02, p.thresholdDb);
        smOut.prepare (fs, 0.02, p.outputDb + autoGainDb (p));
        smMix.prepare (fs, 0.02, p.mix);
        smAud.prepare (fs, 0.02, p.audition ? 1.0 : 0.0);
        appliedHpf = appliedLpf = -1.0;
        style = p.style;
        setParams (p);
        reset();
    }

    void reset()
    {
        mainDelay.reset(); scDelay.reset(); auDelay.reset();
        for (auto& b : hpf) b.reset();
        for (auto& b : lpf) b.reset();
        power = {}; y1 = {}; y = {};
    }

    int latency() const noexcept { return lat; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (std::clamp (p.thresholdDb, -60.0, 0.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 24.0) + autoGainDb (p));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smAud.setTarget (p.audition ? 1.0 : 0.0);
        ratio = std::clamp (p.ratio, 1.0, 20.0);
        knee = std::clamp (p.kneeDb, 0.0, 24.0);
        range = std::clamp (p.rangeDb, 0.0, 60.0);
        link = std::clamp (p.link, 0.0, 1.0);
        if (p.style != style) { style = p.style; power = {}; }
        const auto& sd = styleDef (style);
        aWin = sd.windowS > 0.0 ? timeConstantCoeff (sd.windowS, fs) : 0.0;
        const double tA = std::clamp (p.attackMs, 0.05, 250.0) * 0.001;
        tRel = std::clamp (p.releaseMs, 10.0, 2500.0) * 0.001;
        aAtt = timeConstantCoeff (tA, fs); aRel = timeConstantCoeff (tRel, fs);
        aAtt2 = timeConstantCoeff (0.5 * tA, fs); aRel2 = timeConstantCoeff (0.5 * tRel, fs);
        const int la = (int) std::lround (std::clamp (p.lookaheadMs, 0.0, maxLookaheadS * 1000.0) * 0.001 * fs);
        scDelay.setDelay (std::max (0, lat - la));
        auDelay.setDelay (lat);
        const double hz = p.scHpfHz >= 20.0 ? std::min (p.scHpfHz, 1000.0) : 0.0;
        if (hz < appliedHpf || hz > appliedHpf)
        {
            if (hz > 0.0) { const auto k = designBiquad (FilterType::HighPass, fs, hz, 0.7071067811865476); for (auto& b : hpf) b.setCoeffs (k); }
            appliedHpf = hz;
        }
        const double lz = p.scLpfHz >= 200.0 ? std::min (p.scLpfHz, std::min (20000.0, 0.45 * fs)) : 0.0;
        if (lz < appliedLpf || lz > appliedLpf)
        {
            if (lz > 0.0) { const auto k = designBiquad (FilterType::LowPass, fs, lz, 0.7071067811865476); for (auto& b : lpf) b.setCoeffs (k); }
            appliedLpf = lz;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smThr.snap (std::clamp (np.thresholdDb, -60.0, 0.0));
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 24.0) + autoGainDb (np));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        smAud.snap (np.audition ? 1.0 : 0.0);
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        const auto& sd = styleDef (style);
        double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, detMax = -240.0;
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next(), out = smOut.next(), mix = smMix.next(), aud = smAud.next();
            std::array<double, 2> lev { -240.0, -240.0 }, d {}, a {};
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                inPeak = std::max (inPeak, std::abs (x));
                double s = x;
                if (appliedHpf > 0.0) s = hpf[(size_t) c].process (s);
                if (appliedLpf > 0.0) s = lpf[(size_t) c].process (s);
                a[(size_t) c] = auDelay.process (c, (float) s);
                d[(size_t) c] = mainDelay.process (c, (float) x);
                const double sd2 = scDelay.process (c, (float) s);
                if (aWin > 0.0)
                {
                    auto& pw = power[(size_t) c];
                    pw = sd2 * sd2 + aWin * (pw - sd2 * sd2);
                    lev[(size_t) c] = powerToDb (pw, -240.0);
                }
                else lev[(size_t) c] = gainToDb (std::abs (sd2), -240.0);
            }
            const double lmax = channels > 1 ? std::max (lev[0], lev[1]) : lev[0];
            detMax = std::max (detMax, lmax);
            for (int c = 0; c < channels; ++c)
            {
                const double l = lev[(size_t) c] + link * (lmax - lev[(size_t) c]);
                const double G = std::max (compressorGainDb (l, thr, ratio, knee), -range);
                const double g = smooth ((size_t) c, G, sd);
                minGr = std::min (minGr, g);
                const double dry = d[(size_t) c];
                double o = dry + mix * (dry * dbToGain (g) * out - dry);
                o += aud * (a[(size_t) c] - o);
                ch[c][i] = (float) o;
                outPeak = std::max (outPeak, std::abs (o));
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-60.0, minGr));
        meters.detectorDb.store ((float) std::max (-120.0, detMax));
    }

    Meters meters;

private:
    double smooth (size_t c, double G, const StyleDef& sd) noexcept
    {
        auto& g = y[c];
        if (sd.twoStage)
        {
            auto& s = y1[c];
            s = G + (G < s ? aAtt2 : aRel2) * (s - G);
            g = s + (s < g ? aAtt2 : aRel2) * (g - s);
        }
        else if (G < g) g = G + aAtt * (g - G);
        else if (sd.programScaleDb > 0.0) g = G + std::exp (-1.0 / (tRel * (1.0 + std::abs (g) / sd.programScaleDb) * fs)) * (g - G);
        else g = G + aRel * (g - G);
        return g;
    }

    double fs = 48000.0, aWin = 0.0, aAtt = 0.0, aRel = 0.0, aAtt2 = 0.0, aRel2 = 0.0, tRel = 0.1, ratio = 4.0, knee = 6.0, range = 60.0, link = 1.0;
    double appliedHpf = -1.0, appliedLpf = -1.0;
    std::array<double, 2> power {}, y1 {}, y {};
    std::array<Biquad, 2> hpf, lpf;
    int channels = 2, lat = 480;
    Style style = Style::Clean;
    Params p;
    DelayLine mainDelay, scDelay, auDelay;
    LinearSmoother smThr, smMix, smAud;
    GainSmoother smOut;
};
} // namespace xaza::prc
