// XAZA FET COMP (catalogue 016) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a fast "drive into a fixed threshold" compressor; no circuit is modelled.
//
// Gain: Input (0 .. +36 dB) drives the signal into a fixed threshold (-20 dBFS); Output trims afterwards.
// Detector: peak of the driven input, fully linked (max of L and R). Ballistics in the dB domain:
//   attack 20 .. 800 us, release 50 .. 1100 ms (continuous).
// Static curves: ratios 4 / 8 / 12 / 20 with a 6 dB soft knee, and "All": ratio 20 with a 12 dB knee minus an
//   over-compression term 0.2 * softRelu(L - T, 12 dB), so far above the threshold the output level FALLS
//   (slope 1/20 - 0.2 = -0.15 dB/dB). Own design, documented, exactly reproduced by allGainDb().
// Color: optional odd saturation (tanh) after the compressor, 4x oversampled with first-order ADAA. Drive -12 .. +12 dB
//   (y = tanh(k v) / k: unity slope at low level, so Color changes timbre, not gain). The clean path is the same signal
//   delayed by the same latency; Color on/off crossfades in 20 ms, so the latency never changes and with Color off
//   the output is the compressed input delayed by latency() samples, bit for bit.
// Mix: parallel against the input delayed by the same latency. Latency: oversampler, 47 samples at every rate (48 taps per phase, cut-off 0.95 Nyquist).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::fet
{
using namespace xaza::dsp;

inline constexpr double thresholdDb = -20.0;
inline constexpr double kneeDb = 6.0, allKneeDb = 12.0, allOverSlope = 0.2;
inline constexpr int osFactor = 4, osTaps = 48;

struct Params
{
    double inputDb = 0.0;        // 0 .. +36
    double outputDb = 0.0;       // -24 .. +24
    double ratio = 4.0;          // 4, 8, 12, 20; <= 0 means All
    double attackUs = 200.0;     // 20 .. 800
    double releaseMs = 300.0;    // 50 .. 1100
    double color = 0.0;          // 0 = off, else 1 .. 100 %
    double mix = 1.0;            // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f };   // detectorDb = driven input peak
};

inline double softRelu (double d, double w) noexcept
{
    if (d <= -0.5 * w) return 0.0;
    if (d >= 0.5 * w) return d;
    return (d + 0.5 * w) * (d + 0.5 * w) / (2.0 * w);
}

/** "All" static gain (dB) for a detector level (dB, after Input). */
inline double allGainDb (double levelDb) noexcept
{
    return compressorGainDb (levelDb, thresholdDb, 20.0, allKneeDb) - allOverSlope * softRelu (levelDb - thresholdDb, allKneeDb);
}

/** Static gain (dB, <= 0) for a detector level in dB (after Input). */
inline double staticGainDb (double levelDb, double ratio) noexcept
{
    return ratio <= 0.0 ? allGainDb (levelDb) : compressorGainDb (levelDb, thresholdDb, std::max (1.0, ratio), kneeDb);
}

/** Steady-state output level (Color off, Mix 100 %) for a constant input level. */
inline double steadyOutputDb (double inDb, const Params& p) noexcept
{
    const double l = inDb + p.inputDb;
    return l + staticGainDb (l, p.ratio) + p.outputDb;
}

inline double colorDrive (double color) noexcept { return dbToGain (-12.0 + 0.24 * std::clamp (color, 0.0, 100.0)); }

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
        smColorOn.prepare (fs, 0.02, p.color > 0.0 ? 1.0 : 0.0);
        smDrive.prepare (fs, 0.02, colorDrive (p.color));
        setParams (p);
        reset();
    }

    void reset()
    {
        os.reset(); adaa.reset(); cleanDelay.reset(); dryDelay.reset();
        y = 0.0;
    }

    int latency() const noexcept { return os.getLatency(); }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smIn.setTargetDb (std::clamp (p.inputDb, 0.0, 36.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smColorOn.setTarget (p.color > 0.0 ? 1.0 : 0.0);
        if (p.color > 0.0) smDrive.setTarget (colorDrive (p.color));
        aAtt = timeConstantCoeff (std::clamp (p.attackUs, 20.0, 800.0) * 1.0e-6, fs);
        aRel = timeConstantCoeff (std::clamp (p.releaseMs, 50.0, 1100.0) * 0.001, fs);
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smIn.snapDb (std::clamp (np.inputDb, 0.0, 36.0));
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        smColorOn.snap (np.color > 0.0 ? 1.0 : 0.0);
        smDrive.snap (colorDrive (np.color));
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
        // 1. drive + detector + gain computer; compressed signal into comp[], dry copy into dry[]
        for (int i = 0; i < n; ++i)
        {
            const double in = smIn.next();
            double pk = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                inPeak = std::max (inPeak, std::abs (x));
                dry[(size_t) c][(size_t) i] = (float) x;
                pk = std::max (pk, std::abs (x * in));
            }
            detPeak = std::max (detPeak, pk);
            const double gc = staticGainDb (gainToDb (pk, -240.0), p.ratio);
            y = gc + (gc < y ? aAtt : aRel) * (y - gc);
            minGr = std::min (minGr, y);
            const double g = in * dbToGain (y);
            for (int c = 0; c < channels; ++c) comp[(size_t) c][(size_t) i] = (float) (ch[c][i] * g);
        }

        // 2. colour path (4x, ADAA) and clean path (same latency), crossfaded
        const bool colorActive = smColorOn.isSmoothing() || smColorOn.getCurrent() > 0.0;
        double k = 1.0;
        if (colorActive)
        {
            for (int i = 0; i < n; ++i) k = smDrive.next();
            const double invK = 1.0 / k;
            for (int c = 0; c < channels; ++c)
            {
                float* u = os.upsample (c, comp[(size_t) c].data(), n);
                for (int j = 0; j < n * osFactor; ++j)
                    u[j] = (float) (adaa.process (c, u[j] * k, [] (double t) { return std::tanh (t); }, [] (double t) { return logCosh (t); }) * invK);
                os.downsample (c, wet[(size_t) c].data(), n);
            }
        }
        else
        {
            // keep the oversampler history current while idle, so turning Color on starts from the right state
            for (int c = 0; c < channels; ++c) { os.upsample (c, comp[(size_t) c].data(), n); os.downsample (c, wet[(size_t) c].data(), n); }
        }

        // 3. clean delay, colour crossfade, output gain, mix against the delayed dry
        for (int i = 0; i < n; ++i)
        {
            const double on = smColorOn.next(), out = smOut.next(), mix = smMix.next();
            for (int c = 0; c < channels; ++c)
            {
                const double clean = cleanDelay.process (c, comp[(size_t) c][(size_t) i]);
                const double d = dryDelay.process (c, dry[(size_t) c][(size_t) i]);
                const double w = colorActive ? clean + on * (wet[(size_t) c][(size_t) i] - clean) : clean;
                const double o = d + mix * (w * out - d);
                ch[c][i] = (float) o;
                outPeak = std::max (outPeak, std::abs (o));
            }
        }
    }

    double fs = 48000.0, aAtt = 0.0, aRel = 0.0, y = 0.0, inPeak = 0.0, outPeak = 0.0, detPeak = 0.0, minGr = 0.0;
    int channels = 2;
    Params p;
    Oversampler os;
    Adaa1 adaa;
    DelayLine cleanDelay, dryDelay;
    std::array<std::array<float, chunk>, 2> comp {}, dry {}, wet {};
    GainSmoother smIn, smOut;
    LinearSmoother smMix, smColorOn, smDrive;
};
} // namespace xaza::fet
