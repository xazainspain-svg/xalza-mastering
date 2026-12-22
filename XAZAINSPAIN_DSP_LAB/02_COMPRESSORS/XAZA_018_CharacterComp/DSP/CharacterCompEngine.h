// XAZA CHARACTER COMP (catalogue 018) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a character compressor with a ratio set, harmonic modes and detector
// emphasis; no circuit is modelled.
//
// Gain: Input (0 .. +30 dB) drives the signal into a fixed threshold (-18 dBFS); Output trims afterwards.
// Ratios: 1:1 (no compression; harmonics only), 2, 3, 4, 6 (soft knee 8 dB), 10, 20 (knee 4 dB), Nuke (infinite, hard knee).
// Detector: peak of the driven signal, linked (max of L and R), optionally filtered:
//   HP: 2nd-order high-pass 100 Hz (bass drives less), Band: +6 dB bell at 6.5 kHz, Q 0.7 (sibilance drives more).
// Ballistics in the dB domain: attack 0.05 .. 30 ms, release 50 .. 3600 ms.
// Harmonics: Clean, 2nd (asymmetric tanh: mostly even harmonics) or 3rd (symmetric tanh: odd harmonics), after the
//   compressor, 4x oversampled with first-order ADAA, fixed drive k = 1.6, unity small-signal slope; the added distortion
//   (wet - clean) passes a 5 Hz DC blocker. Clean path = same signal delayed by the same latency (47 samples), so in
//   Clean mode below the threshold the output is the input delayed, bit for bit. Mode changes crossfade in 20 ms.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::chr
{
using namespace xaza::dsp;

enum class Harmonics { Clean = 0, Second = 1, Third = 2 };
enum class Detector { Normal = 0, HighPass = 1, Band = 2 };

inline constexpr double thresholdDb = -18.0, nukeRatio = 1.0e9, dcBlockHz = 5.0, driveK = 1.6, asymBias = 0.15;
inline constexpr int osFactor = 4, osTaps = 48;
inline constexpr double ratios[] = { 1.0, 2.0, 3.0, 4.0, 6.0, 10.0, 20.0, nukeRatio };

struct Params
{
    double inputDb = 0.0;        // 0 .. +30
    double outputDb = 0.0;       // -24 .. +24
    int ratioIndex = 3;          // 0 .. 7 (1, 2, 3, 4, 6, 10, 20, Nuke)
    double attackMs = 5.0;       // 0.05 .. 30
    double releaseMs = 300.0;    // 50 .. 3600
    Harmonics harmonics = Harmonics::Clean;
    Detector detector = Detector::Normal;
    double mix = 1.0;            // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };   // detectorDb = driven detector peak
};

inline double ratioFor (int index) noexcept { return ratios[std::clamp (index, 0, 7)]; }
inline double kneeFor (int index) noexcept { const int i = std::clamp (index, 0, 7); return i == 7 ? 0.0 : (i >= 5 ? 4.0 : 8.0); }

/** Static gain (dB, <= 0) for a detector level (dB, after Input). */
inline double staticGainDb (double levelDb, int ratioIndex) noexcept
{
    const double r = ratioFor (ratioIndex);
    return r <= 1.0 ? 0.0 : compressorGainDb (levelDb, thresholdDb, r, kneeFor (ratioIndex));
}

/** Steady-state output level (Clean, Mix 100 %, Normal detector) for a constant input level. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept
{
    const double l = inDb + p.inputDb;
    return l + staticGainDb (l, p.ratioIndex) + p.outputDb;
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
        smIn.prepare (fs, 0.02, p.inputDb);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        smOn.prepare (fs, 0.02, p.harmonics != Harmonics::Clean ? 1.0 : 0.0);
        dcR = std::exp (-twoPi * dcBlockHz / fs);
        const auto hp = designBiquad (FilterType::HighPass, fs, 100.0, 0.7071067811865476);
        const auto bp = designBiquad (FilterType::Bell, fs, std::min (6500.0, 0.4 * fs), 0.7, 6.0);
        for (auto& b : detHp) b.setCoeffs (hp);
        for (auto& b : detBand) b.setCoeffs (bp);
        activeMode = p.harmonics;
        setParams (p);
        reset();
    }

    void reset()
    {
        os.reset(); adaa.reset(); cleanDelay.reset(); dryDelay.reset();
        for (auto& b : detHp) b.reset();
        for (auto& b : detBand) b.reset();
        y = 0.0; dcX = {}; dcY = {};
    }

    int latency() const noexcept { return os.getLatency(); }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smIn.setTargetDb (std::clamp (p.inputDb, 0.0, 30.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        // mode change: fade the colour path out, switch the curve when it is silent, fade back in
        smOn.setTarget (p.harmonics != Harmonics::Clean && p.harmonics == activeMode ? 1.0 : 0.0);
        ratio = ratioFor (p.ratioIndex); knee = kneeFor (p.ratioIndex);
        aAtt = timeConstantCoeff (std::clamp (p.attackMs, 0.05, 30.0) * 0.001, fs);
        aRel = timeConstantCoeff (std::clamp (p.releaseMs, 50.0, 3600.0) * 0.001, fs);
    }

    void snapParams (const Params& np) noexcept
    {
        activeMode = np.harmonics;
        setParams (np);
        smIn.snapDb (std::clamp (np.inputDb, 0.0, 30.0));
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        smOn.snap (np.harmonics != Harmonics::Clean ? 1.0 : 0.0);
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        inPeak = outPeak = detPeak = 0.0; minGr = 0.0;
        for (int start = 0; start < n; start += chunk)
        {
            float* sub[2] { ch[0] + start, channels > 1 ? ch[1] + start : nullptr };
            processChunk (sub, std::min (chunk, n - start));
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) gainToDb (detPeak, -120.0));
    }

    Meters meters;

private:
    void processChunk (float* const* ch, int n) noexcept
    {
        // pending mode switch: once the colour path has faded out, take the new mode
        if (p.harmonics != activeMode && ! smOn.isSmoothing() && smOn.getCurrent() <= 0.0)
        {
            activeMode = p.harmonics;
            adaa.reset(); dcX = {}; dcY = {};
            smOn.setTarget (activeMode != Harmonics::Clean ? 1.0 : 0.0);
        }

        // 1. drive, detector, gain computer
        for (int i = 0; i < n; ++i)
        {
            const double in = smIn.next();
            double pk = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                inPeak = std::max (inPeak, std::abs (x));
                dry[(size_t) c][(size_t) i] = (float) x;
                double s = x * in;
                const double hp = detHp[(size_t) c].process (s), band = detBand[(size_t) c].process (s);   // both run: no state jump on switching
                if (p.detector == Detector::HighPass) s = hp; else if (p.detector == Detector::Band) s = band;
                pk = std::max (pk, std::abs (s));
            }
            detPeak = std::max (detPeak, pk);
            const double gc = ratio <= 1.0 ? 0.0 : compressorGainDb (gainToDb (pk, -240.0), thresholdDb, ratio, knee);
            y = gc + (gc < y ? aAtt : aRel) * (y - gc);
            minGr = std::min (minGr, y);
            const double g = in * dbToGain (y);
            for (int c = 0; c < channels; ++c) comp[(size_t) c][(size_t) i] = (float) (ch[c][i] * g);
        }

        // 2. harmonics path (4x, ADAA) and clean path (same latency)
        const bool active = smOn.isSmoothing() || smOn.getCurrent() > 0.0;
        if (active && activeMode != Harmonics::Clean)
        {
            const double b = activeMode == Harmonics::Second ? asymBias : 0.0;
            const double kb = driveK * b, t0 = std::tanh (kb), norm = 1.0 / (driveK * (1.0 - t0 * t0));
            for (int c = 0; c < channels; ++c)
            {
                float* u = os.upsample (c, comp[(size_t) c].data(), n);
                for (int j = 0; j < n * osFactor; ++j)
                    u[j] = (float) ((adaa.process (c, driveK * u[j] + kb, [] (double t) { return std::tanh (t); }, [] (double t) { return logCosh (t); }) - t0) * norm);
                os.downsample (c, wet[(size_t) c].data(), n);
            }
        }
        else
            for (int c = 0; c < channels; ++c) { os.upsample (c, comp[(size_t) c].data(), n); os.downsample (c, wet[(size_t) c].data(), n); }

        // 3. clean delay, DC-blocked distortion added with the crossfade, output gain, mix against the delayed dry
        const bool colour = active && activeMode != Harmonics::Clean;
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

    double fs = 48000.0, aAtt = 0.0, aRel = 0.0, ratio = 4.0, knee = 8.0, y = 0.0, dcR = 0.999;
    double inPeak = 0.0, outPeak = 0.0, detPeak = 0.0, minGr = 0.0;
    std::array<double, 2> dcX {}, dcY {};
    int channels = 2;
    Harmonics activeMode = Harmonics::Clean;
    Params p;
    Oversampler os;
    Adaa1 adaa;
    DelayLine cleanDelay, dryDelay;
    std::array<Biquad, 2> detHp, detBand;
    std::array<std::array<float, chunk>, 2> comp {}, dry {}, wet {};
    GainSmoother smIn, smOut;
    LinearSmoother smMix, smOn;
};
} // namespace xaza::chr
