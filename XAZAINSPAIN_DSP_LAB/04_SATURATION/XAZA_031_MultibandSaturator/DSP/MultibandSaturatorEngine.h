// XAZA MULTIBAND SATURATOR (catalogue 031) - DSP engine. C++20, no JUCE, no allocation in process().
// Signal flow (per channel):
//   input -> LR4 tree, 2..4 bands (allpass-compensated, sum = allpass of the input)
//   each band: oversampled 2x/4x/8x -> u = drive * x + bias -> ADAA1 curve -> minus f(bias) -> (optional level
//              compensation = 1 / small-signal slope) -> decimate -> DC blocker (2 Hz) -> band mix with the
//              latency-aligned dry band -> trim, solo/on gains
//   sum of bands -> global mix against the sum of the dry bands (aligned) -> output gain
// Latency is constant (oversampler taps - 1 at the base rate) for every factor, so changing the oversampling
// does not move the host timeline.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>

namespace xaza::mbsat
{
using namespace xaza::dsp;

inline constexpr int maxBands = 4;
inline constexpr int numFactors = 3;
inline constexpr int factors[numFactors] = { 2, 4, 8 };

/** Saturation characters (names are descriptive of the curve, not of any product). */
enum class Character { Soft, Warm, Smooth, Knee, Hard };
inline Curve curveFor (Character c) noexcept
{
    switch (c)
    {
        case Character::Soft:   return Curve::Tanh;
        case Character::Warm:   return Curve::Cubic;
        case Character::Smooth: return Curve::Sigmoid;
        case Character::Knee:   return Curve::Knee;
        case Character::Hard:   return Curve::Hard;
    }
    return Curve::Tanh;
}

struct BandParams
{
    bool on = true, solo = false;
    double driveDb = 6.0;     // 0 .. 36
    Character character = Character::Soft;
    double even = 0.0;        // 0 .. 1 -> bias 0 .. 0.5 before the curve (even harmonics)
    double mix = 1.0;         // 0 .. 1
    double trimDb = 0.0;      // -24 .. +12
};

struct Params
{
    int numBands = 3;                                   // 2 .. 4
    std::array<double, maxBands - 1> crossoverHz { 120.0, 1000.0, 6000.0 };
    int oversamplingIndex = 1;                          // 0: 2x, 1: 4x, 2: 8x
    bool levelComp = true;                              // unity small-signal gain per band
    double mix = 1.0;
    double outputDb = 0.0;
    bool delta = false;                                 // only what the saturation adds/removes
    std::array<BandParams, maxBands> bands {};
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f };
    std::array<std::atomic<float>, maxBands> drivePeakDb {};   // peak of drive * band (dBFS before the curve)
    Meters() { for (auto& d : drivePeakDb) d.store (-120.0f); }
};

/** Small-signal slope of the band curve at the bias point (used by level compensation). */
inline double slopeAt (const Shaper& s, double b) noexcept
{
    const double e = 1.0e-4;
    return std::max (1.0e-3, (s.f (b + e) - s.f (b - e)) / (2.0 * e));
}

/** Static transfer of a band (for the editor): input level x -> output, with the given parameters. */
inline double bandTransfer (double x, const BandParams& b, bool levelComp) noexcept
{
    Shaper s; s.curve = curveFor (b.character); s.knee = 0.3;
    const double g = dbToGain (b.driveDb), bias = 0.5 * b.even;
    double y = s.f (g * x + bias) - s.f (bias);
    if (levelComp) y /= g * slopeAt (s, bias);
    return y;
}

class Engine
{
public:
    Meters meters;

    static int osTapsFor (double sr) noexcept { return sr < 80000.0 ? 128 : 2 * (int) std::lround (32.0 * sr / 96000.0); }
    static double osCutoffFor (double sr) noexcept { return sr < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / sr); }
    static double osBetaFor (double sr) noexcept { return sr < 80000.0 ? 12.0 : 10.0; }

    void prepare (double sampleRate, int maximumBlock, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        maxBlock = std::max (16, maximumBlock);
        const int taps = osTapsFor (fs);
        for (int b = 0; b < maxBands; ++b)
        {
            auto& band = bandState[(size_t) b];
            for (int f = 0; f < numFactors; ++f)
            {
                band.adaa[f].prepare (channels, factors[f]);
                band.os[f].prepare (channels, factors[f], taps, sub, osCutoffFor (fs), osBetaFor (fs), band.adaa[f].latency());
            }
            band.dry.prepare (channels, taps);
            band.dry.setDelay (taps - 1);
            for (auto& d : band.dc) d.prepare (fs * 1.0, 2.0);
            band.buf.assign ((size_t) channels, std::vector<float> ((size_t) sub, 0.0f));
            band.wet.assign ((size_t) channels, std::vector<float> ((size_t) sub, 0.0f));
        }
        lat = taps - 1;
        for (auto& band : bandState) band.prepared = false;
        rebuildSplitter (p);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        for (int i = 0; i < maxBands - 1; ++i) xoSmooth[(size_t) i] = p.crossoverHz[(size_t) i];
        snapParams (p);
        reset();
    }

    void reset()
    {
        for (auto& s : splitter) s.reset();
        for (auto& band : bandState)
        {
            for (auto& o : band.os) o.reset();
            for (auto& a : band.adaa) a.reset();
            band.dry.reset();
            for (auto& d : band.dc) d.reset();
        }
    }

    int latency() const noexcept { return lat; }

    void setParams (const Params& np)
    {
        if (np.numBands != p.numBands) { p = np; rebuildSplitter (p); }
        if (np.oversamplingIndex != p.oversamplingIndex)
            for (auto& band : bandState) { band.os[np.oversamplingIndex].reset(); band.adaa[np.oversamplingIndex].reset(); }
        for (int b = 0; b < maxBands; ++b)
            if (np.bands[(size_t) b].character != p.bands[(size_t) b].character)
                bandState[(size_t) b].curveChanged = true;
        p = np;
        applyTargets();
    }

    void snapParams (const Params& np)
    {
        p = np;
        rebuildSplitter (p);
        for (int i = 0; i < maxBands - 1; ++i) xoSmooth[(size_t) i] = p.crossoverHz[(size_t) i];
        applyTargets();
        smOut.snapDb (p.outputDb);
        smMix.snap (p.mix);
        for (auto& band : bandState) { band.drive.snap (band.drive.getTarget()); band.bias.snap (band.bias.getTarget()); band.mix.snap (band.mix.getTarget()); band.gain.snap (band.gain.getTarget()); }
    }

    /** In-place stereo (or mono: ch[1] may be null). */
    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        std::array<float, maxBands> drivePk {};

        for (int start = 0; start < n; start += sub)
        {
            const int m = std::min (sub, n - start);
            smoothCrossovers (m);
            const int nb = p.numBands;
            const int fi = p.oversamplingIndex;
            const int factor = factors[fi];

            // 1) split
            for (int c = 0; c < channels; ++c)
            {
                double bands[MultibandSplitter::maxBands];
                for (int i = 0; i < m; ++i)
                {
                    splitter[(size_t) c].process ((double) ch[c][start + i], bands);
                    for (int b = 0; b < nb; ++b) bandState[(size_t) b].buf[(size_t) c][(size_t) i] = (float) bands[b];
                }
            }

            // 2) per band: oversampled saturation
            for (int b = 0; b < nb; ++b)
            {
                auto& band = bandState[(size_t) b];
                const auto& bp = p.bands[(size_t) b];
                Shaper shp; shp.curve = curveFor (bp.character); shp.knee = 0.3;
                auto& os = band.os[fi];
                auto& adaa = band.adaa[fi];
                auto F = [&shp] (double v) { return shp.F (v); };
                auto f = [&shp] (double v) { return shp.f (v); };
                if (band.curveChanged) { for (int c = 0; c < channels; ++c) adaa.refresh (c, F); band.curveChanged = false; }

                // per-sample smoothed values at the base rate (shared by both channels)
                for (int i = 0; i < m; ++i)
                {
                    band.vDrive[(size_t) i] = (float) band.drive.next();
                    band.vBias[(size_t) i] = (float) band.bias.next();
                    band.vMix[(size_t) i] = (float) band.mix.next();
                    band.vGain[(size_t) i] = (float) band.gain.next();
                }
                const bool idle = ! bp.on && band.mix.getCurrent() <= 0.0 && ! band.mix.isSmoothing();
                if (! idle && band.needsReset) { os.reset(); adaa.reset(); for (auto& d : band.dc) d.reset(); }
                band.needsReset = idle;   // the wet path restarts from silence when the band is switched on again

                for (int c = 0; c < channels; ++c)
                {
                    auto& in = band.buf[(size_t) c];
                    auto& wet = band.wet[(size_t) c];
                    if (idle)
                    {
                        // wet path not needed: keep the dry alignment only, restart the oversampler when re-enabled
                        for (int i = 0; i < m; ++i) wet[(size_t) i] = 0.0f;
                    }
                    else
                    {
                        float* hi = os.upsample (c, in.data(), m);
                        for (int i = 0; i < m; ++i)
                        {
                            const double g = band.vDrive[(size_t) i], bias = band.vBias[(size_t) i];
                            if (! (bias == band.cBias) || ! (g == band.cG) || shp.curve != band.cCurve || p.levelComp != band.cComp)
                            {   // the bias offset and the level compensation only change while a parameter moves
                                band.cBias = bias; band.cG = g; band.cCurve = shp.curve; band.cComp = p.levelComp;
                                band.f0 = shp.f (bias);
                                band.norm = p.levelComp ? 1.0 / (g * slopeAt (shp, bias)) : 1.0;
                            }
                            const double f0 = band.f0, norm = band.norm;
                            for (int k = 0; k < factor; ++k)
                            {
                                const double u = g * (double) hi[i * factor + k] + bias;
                                drivePk[(size_t) b] = std::max (drivePk[(size_t) b], (float) std::abs (g * (double) hi[i * factor + k]));
                                hi[i * factor + k] = (float) ((adaa.process (c, u, f, F) - f0) * norm);
                            }
                        }
                        os.downsample (c, wet.data(), m);
                        for (int i = 0; i < m; ++i) wet[(size_t) i] = (float) band.dc[(size_t) c].process ((double) wet[(size_t) i]);
                    }
                }
            }

            // 3) recombine: band mix, gains, global mix / delta, output
            for (int i = 0; i < m; ++i)
            {
                const double gm = smMix.next(), go = smOut.next();
                for (int c = 0; c < channels; ++c)
                {
                    double wetSum = 0.0, drySum = 0.0;
                    for (int b = 0; b < nb; ++b)
                    {
                        auto& band = bandState[(size_t) b];
                        const double d = band.dry.process (c, band.buf[(size_t) c][(size_t) i]);
                        const double w = band.wet[(size_t) c][(size_t) i];
                        const double mixB = band.vMix[(size_t) i];
                        wetSum += band.vGain[(size_t) i] * (d + mixB * (w - d));
                        drySum += d;
                    }
                    const double y = p.delta ? wetSum - drySum : drySum + gm * (wetSum - drySum);
                    const float out = (float) (y * go);
                    ch[c][start + i] = out;
                    outPk = std::max (outPk, std::abs (out));
                }
            }
        }

        meters.inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPk, -120.0));
        for (int b = 0; b < maxBands; ++b) meters.drivePeakDb[(size_t) b].store ((float) gainToDb (drivePk[(size_t) b], -120.0));
    }

private:
    struct BandState
    {
        Oversampler os[numFactors];
        Adaa1 adaa[numFactors];
        DelayLine dry;
        std::array<DcBlocker, 2> dc;
        std::vector<std::vector<float>> buf, wet;
        LinearSmoother drive, bias, mix, gain;
        std::array<float, 32> vDrive {}, vBias {}, vMix {}, vGain {};
        bool curveChanged = false, needsReset = false, prepared = false;
        double cBias = -1.0, cG = -1.0, f0 = 0.0, norm = 1.0; Curve cCurve = Curve::Linear; bool cComp = false;
    };

    void rebuildSplitter (const Params& q)
    {
        std::array<double, maxBands - 1> xo = sortedCrossovers (q.crossoverHz);
        xoVec.clear();
        for (int i = 0; i < std::clamp (q.numBands, 2, maxBands) - 1; ++i) xoVec.push_back (xo[(size_t) i]);
        for (auto& s : splitter) s.prepare (fs, xoVec);
        for (int i = 0; i < maxBands - 1; ++i) xoSmooth[(size_t) i] = xo[(size_t) i];
    }

    std::array<double, maxBands - 1> sortedCrossovers (const std::array<double, maxBands - 1>& in) const noexcept
    {
        // keep crossovers ordered and at least a third of an octave apart, inside 20 Hz .. 0.45 fs
        std::array<double, maxBands - 1> xo = in;
        const double hiLim = std::min (20000.0, 0.45 * fs);
        for (auto& x : xo) x = std::clamp (x, 20.0, hiLim);
        for (int i = 1; i < maxBands - 1; ++i) xo[(size_t) i] = std::max (xo[(size_t) i], xo[(size_t) (i - 1)] * 1.26);
        for (auto& x : xo) x = std::min (x, hiLim);
        return xo;
    }

    void smoothCrossovers (int m) noexcept
    {
        const auto target = sortedCrossovers (p.crossoverHz);
        const double a = std::exp (-(double) m / (0.03 * fs));   // ~30 ms, in the log-frequency domain
        for (int i = 0; i < p.numBands - 1; ++i)
        {
            double& cur = xoSmooth[(size_t) i];
            const double t = target[(size_t) i];
            if (std::abs (std::log (cur / t)) < 1.0e-6) continue;
            cur = std::exp (std::log (t) + a * (std::log (cur) - std::log (t)));
            for (auto& s : splitter) s.setCrossover (i, cur);
        }
    }

    void applyTargets()
    {
        smOut.setTargetDb (p.outputDb);
        smMix.setTarget (p.mix);
        bool anySolo = false;
        for (int b = 0; b < p.numBands; ++b) anySolo = anySolo || p.bands[(size_t) b].solo;
        for (int b = 0; b < maxBands; ++b)
        {
            auto& band = bandState[(size_t) b];
            const auto& bp = p.bands[(size_t) b];
            if (! band.prepared)
            {
                band.drive.prepare (fs, 0.02, dbToGain (bp.driveDb));
                band.bias.prepare (fs, 0.02, 0.5 * bp.even);
                band.mix.prepare (fs, 0.02, bp.on ? bp.mix : 0.0);
                band.gain.prepare (fs, 0.02, 1.0);
                band.prepared = true;
            }
            band.drive.setTarget (dbToGain (bp.driveDb));
            band.bias.setTarget (0.5 * bp.even);
            band.mix.setTarget (bp.on ? bp.mix : 0.0);
            const double audible = (anySolo && ! bp.solo) ? 0.0 : 1.0;
            band.gain.setTarget (audible * (bp.on ? dbToGain (bp.trimDb) : 1.0));
        }
    }

    double fs = 48000.0;
    int channels = 2, maxBlock = 512, lat = 127;
    static constexpr int sub = 32;
    Params p;
    std::array<MultibandSplitter, 2> splitter;
    std::vector<double> xoVec = std::vector<double> (maxBands, 0.0);
    std::array<double, maxBands - 1> xoSmooth {};
    std::array<BandState, maxBands> bandState;
    LinearSmoother smMix;
    GainSmoother smOut;
};
} // namespace xaza::mbsat
