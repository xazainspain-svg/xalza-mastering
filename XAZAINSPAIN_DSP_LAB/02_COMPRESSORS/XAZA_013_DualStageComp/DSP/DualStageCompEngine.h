// XAZA DUAL STAGE COMP (catalogue 013) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: two compressors in series with different behaviour plus an optional
// output colour; no circuit is modelled and no other product's code or behaviour is copied.
//
// Stage 1 ("slow"): RMS detector (10 ms), ratio 2:1, knee 12 dB, own threshold. Program-dependent gain smoothing:
//   y1 = 0.6 * fast + 0.4 * slow, fast follower attack 10 ms / release 60 ms, slow follower attack 300 ms / release 1.5 s.
//   A short peak moves mostly the fast follower (quick recovery); a long loud passage also loads the slow one (slow recovery).
// Stage 2 ("fast"): peak detector on the output of stage 1, stepped ratios 1.2 / 1.5 / 2 / 3 / 4 / 6, knee 3 dB, own
//   threshold, attack 0.1 .. 30 ms, release 50 .. 2000 ms.
// Stereo: Link (one detector level = max of the two channels per stage) or M/S (Mid and Side compressed separately).
// Colour after the stages: Clean, Warm (asymmetric tanh: mostly even harmonics) or Iron (symmetric tanh: odd harmonics),
//   4x oversampled with first-order ADAA, drive k = 1, unity small-signal slope; the added distortion (wet - clean) passes
//   a 5 Hz DC blocker. The clean path is delayed by the same latency (47 samples): with both stages off and Clean the output
//   is the input delayed, bit for bit. Colour changes crossfade in 20 ms.
// Output gain, Mix against the delayed dry signal. Processing in chunks of 32 samples (block-size independent).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::dst
{
using namespace xaza::dsp;

enum class Colour { Clean = 0, Warm = 1, Iron = 2 };
enum class Stereo { Link = 0, MidSide = 1 };

inline constexpr double s1Ratio = 2.0, s1Knee = 12.0, s1RmsS = 0.010, s1FastAttS = 0.010, s1FastRelS = 0.060, s1SlowAttS = 0.300, s1SlowRelS = 1.5, s1FastWeight = 0.6;
inline constexpr double s2Knee = 3.0, dcBlockHz = 5.0, driveK = 1.0, asymBias = 0.2;
inline constexpr double s2Ratios[] = { 1.2, 1.5, 2.0, 3.0, 4.0, 6.0 };
inline constexpr int osFactor = 4, osTaps = 48;

struct Params
{
    bool stage1On = true;
    double stage1ThresholdDb = -20.0;   // -40 .. 0
    bool stage2On = true;
    double stage2ThresholdDb = -14.0;   // -40 .. 0
    int stage2RatioIndex = 2;           // 0 .. 5 (1.2, 1.5, 2, 3, 4, 6)
    double stage2AttackMs = 3.0;        // 0.1 .. 30
    double stage2ReleaseMs = 200.0;     // 50 .. 2000
    Colour colour = Colour::Clean;
    Stereo stereo = Stereo::Link;
    double outputDb = 0.0;              // -12 .. +24
    double mix = 1.0;                   // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, stage1GrDb { 0.0f }, stage2GrDb { 0.0f }, detectorDb { -120.0f };
};

inline double stage2Ratio (int index) noexcept { return s2Ratios[std::clamp (index, 0, 5)]; }

/** Steady-state output level for a constant (DC) input level: stage 1 then stage 2, Clean colour, Mix 100 %. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept
{
    const double g1 = p.stage1On ? compressorGainDb (inDb, p.stage1ThresholdDb, s1Ratio, s1Knee) : 0.0;
    const double l2 = inDb + g1;
    const double g2 = p.stage2On ? compressorGainDb (l2, p.stage2ThresholdDb, stage2Ratio (p.stage2RatioIndex), s2Knee) : 0.0;
    return l2 + g2 + p.outputDb;
}

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        adaa.prepare (channels, osFactor);
        os.prepare (channels, osFactor, osTaps, chunk, 0.95, 10.0, adaa.latency());
        cleanDelay.prepare (channels, os.getLatency()); cleanDelay.setDelay (os.getLatency());
        dryDelay.prepare (channels, os.getLatency());   dryDelay.setDelay (os.getLatency());
        smT1.prepare (fs, 0.02, p.stage1ThresholdDb);
        smT2.prepare (fs, 0.02, p.stage2ThresholdDb);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        smOn.prepare (fs, 0.02, p.colour != Colour::Clean ? 1.0 : 0.0);
        smS1.prepare (fs, 0.02, p.stage1On ? 1.0 : 0.0);
        smS2.prepare (fs, 0.02, p.stage2On ? 1.0 : 0.0);
        dcR = std::exp (-twoPi * dcBlockHz / fs);
        aRms = timeConstantCoeff (s1RmsS, fs);
        aFa = timeConstantCoeff (s1FastAttS, fs); aFr = timeConstantCoeff (s1FastRelS, fs);
        aSa = timeConstantCoeff (s1SlowAttS, fs); aSr = timeConstantCoeff (s1SlowRelS, fs);
        activeMode = p.colour;
        stereo = p.stereo;
        setParams (p);
        reset();
    }

    void reset()
    {
        os.reset(); adaa.reset(); cleanDelay.reset(); dryDelay.reset();
        power = {}; yFast = {}; ySlow = {}; y2 = {}; dcX = {}; dcY = {};
    }

    int latency() const noexcept { return os.getLatency(); }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smT1.setTarget (std::clamp (p.stage1ThresholdDb, -40.0, 0.0));
        smT2.setTarget (std::clamp (p.stage2ThresholdDb, -40.0, 0.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -12.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smS1.setTarget (p.stage1On ? 1.0 : 0.0);
        smS2.setTarget (p.stage2On ? 1.0 : 0.0);
        smOn.setTarget (p.colour != Colour::Clean && p.colour == activeMode ? 1.0 : 0.0);
        ratio2 = stage2Ratio (p.stage2RatioIndex);
        a2a = timeConstantCoeff (std::clamp (p.stage2AttackMs, 0.1, 30.0) * 0.001, fs);
        a2r = timeConstantCoeff (std::clamp (p.stage2ReleaseMs, 50.0, 2000.0) * 0.001, fs);
        if (p.stereo != stereo) { stereo = p.stereo; power = {}; yFast = {}; ySlow = {}; y2 = {}; }
    }

    void snapParams (const Params& np) noexcept
    {
        activeMode = np.colour;
        setParams (np);
        smT1.snap (std::clamp (np.stage1ThresholdDb, -40.0, 0.0));
        smT2.snap (std::clamp (np.stage2ThresholdDb, -40.0, 0.0));
        smOut.snapDb (std::clamp (np.outputDb, -12.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        smS1.snap (np.stage1On ? 1.0 : 0.0);
        smS2.snap (np.stage2On ? 1.0 : 0.0);
        smOn.snap (np.colour != Colour::Clean ? 1.0 : 0.0);
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        inPeak = outPeak = 0.0; minGr = minGr1 = minGr2 = 0.0; detMax = -240.0;
        for (int start = 0; start < n; start += chunk)
        {
            float* sub[2] { ch[0] + start, channels > 1 ? ch[1] + start : nullptr };
            processChunk (sub, std::min (chunk, n - start));
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.stage1GrDb.store ((float) std::max (-48.0, minGr1));
        meters.stage2GrDb.store ((float) std::max (-48.0, minGr2));
        meters.detectorDb.store ((float) std::max (-120.0, detMax));
    }

    Meters meters;

private:
    void processChunk (float* const* ch, int n) noexcept
    {
        if (p.colour != activeMode && ! smOn.isSmoothing() && smOn.getCurrent() <= 0.0)
        {
            activeMode = p.colour;
            adaa.reset(); dcX = {}; dcY = {};
            smOn.setTarget (activeMode != Colour::Clean ? 1.0 : 0.0);
        }
        const bool ms = channels > 1 && stereo == Stereo::MidSide;

        // 1. stage 1 and stage 2 per sample
        for (int i = 0; i < n; ++i)
        {
            const double t1 = smT1.next(), t2 = smT2.next(), on1 = smS1.next(), on2 = smS2.next();
            std::array<double, 2> x { ch[0][i], channels > 1 ? (double) ch[1][i] : 0.0 }, v = x;
            for (int c = 0; c < channels; ++c) { inPeak = std::max (inPeak, std::abs (x[(size_t) c])); dry[(size_t) c][(size_t) i] = (float) x[(size_t) c]; }
            if (ms) v = { 0.5 * (x[0] + x[1]), 0.5 * (x[0] - x[1]) };

            // stage 1: RMS level, two followers
            std::array<double, 2> l1 { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c)
            {
                auto& pw = power[(size_t) c];
                const double s = v[(size_t) c];
                pw = s * s + aRms * (pw - s * s);
                l1[(size_t) c] = powerToDb (pw, -240.0);
            }
            if (! ms && channels > 1) l1[0] = l1[1] = std::max (l1[0], l1[1]);
            detMax = std::max ({ detMax, l1[0], channels > 1 ? l1[1] : -240.0 });
            std::array<double, 2> u {};
            for (int c = 0; c < channels; ++c)
            {
                const double G = compressorGainDb (l1[(size_t) c], t1, s1Ratio, s1Knee);
                auto& f = yFast[(size_t) c]; auto& s = ySlow[(size_t) c];
                f = G + (G < f ? aFa : aFr) * (f - G);
                s = G + (G < s ? aSa : aSr) * (s - G);
                const double g1 = on1 * (s1FastWeight * f + (1.0 - s1FastWeight) * s);
                gr1[(size_t) c] = g1;
                u[(size_t) c] = v[(size_t) c] * dbToGain (g1);
            }

            // stage 2: peak level of the stage-1 output
            std::array<double, 2> l2 { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c) l2[(size_t) c] = gainToDb (std::abs (u[(size_t) c]), -240.0);
            if (! ms && channels > 1) l2[0] = l2[1] = std::max (l2[0], l2[1]);
            for (int c = 0; c < channels; ++c)
            {
                const double G = compressorGainDb (l2[(size_t) c], t2, ratio2, s2Knee);
                auto& g = y2[(size_t) c];
                g = G + (G < g ? a2a : a2r) * (g - G);
                const double g2 = on2 * g;
                minGr1 = std::min (minGr1, gr1[(size_t) c]);
                minGr2 = std::min (minGr2, g2);
                minGr = std::min (minGr, gr1[(size_t) c] + g2);
                u[(size_t) c] *= dbToGain (g2);
            }
            if (ms) u = { u[0] + u[1], u[0] - u[1] };
            for (int c = 0; c < channels; ++c) comp[(size_t) c][(size_t) i] = (float) u[(size_t) c];
        }

        // 2. colour path (4x, ADAA) and clean path (same latency)
        const bool active = smOn.isSmoothing() || smOn.getCurrent() > 0.0;
        if (active && activeMode != Colour::Clean)
        {
            const double b = activeMode == Colour::Warm ? asymBias : 0.0;
            const double kb = driveK * b, t0 = std::tanh (kb), norm = 1.0 / (driveK * (1.0 - t0 * t0));
            for (int c = 0; c < channels; ++c)
            {
                float* w = os.upsample (c, comp[(size_t) c].data(), n);
                for (int j = 0; j < n * osFactor; ++j)
                    w[j] = (float) ((adaa.process (c, driveK * w[j] + kb, [] (double t) { return std::tanh (t); }, [] (double t) { return logCosh (t); }) - t0) * norm);
                os.downsample (c, wet[(size_t) c].data(), n);
            }
        }
        else
            for (int c = 0; c < channels; ++c) { os.upsample (c, comp[(size_t) c].data(), n); os.downsample (c, wet[(size_t) c].data(), n); }

        // 3. clean delay, DC-blocked distortion added with the crossfade, output gain, mix against the delayed dry
        const bool colour = active && activeMode != Colour::Clean;
        for (int i = 0; i < n; ++i)
        {
            const double on = smOn.next(), out = smOut.next(), mix = smMix.next();
            for (int c = 0; c < channels; ++c)
            {
                const double clean = cleanDelay.process (c, comp[(size_t) c][(size_t) i]);
                const double d = dryDelay.process (c, dry[(size_t) c][(size_t) i]);
                double w = clean;
                if (colour)
                {
                    const double diff = wet[(size_t) c][(size_t) i] - clean;
                    dcY[(size_t) c] = diff - dcX[(size_t) c] + dcR * dcY[(size_t) c];
                    dcX[(size_t) c] = diff;
                    w = clean + on * dcY[(size_t) c];
                }
                const double o = d + mix * (w * out - d);
                ch[c][i] = (float) o;
                outPeak = std::max (outPeak, std::abs (o));
            }
        }
    }

    double fs = 48000.0, aRms = 0.0, aFa = 0.0, aFr = 0.0, aSa = 0.0, aSr = 0.0, a2a = 0.0, a2r = 0.0, ratio2 = 2.0, dcR = 0.999;
    double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, minGr1 = 0.0, minGr2 = 0.0, detMax = -240.0;
    std::array<double, 2> power {}, yFast {}, ySlow {}, y2 {}, gr1 {}, dcX {}, dcY {};
    int channels = 2;
    Colour activeMode = Colour::Clean;
    Stereo stereo = Stereo::Link;
    Params p;
    Oversampler os;
    Adaa1 adaa;
    DelayLine cleanDelay, dryDelay;
    std::array<std::array<float, chunk>, 2> comp {}, dry {}, wet {};
    GainSmoother smOut;
    LinearSmoother smT1, smT2, smMix, smOn, smS1, smS2;
};
} // namespace xaza::dst
