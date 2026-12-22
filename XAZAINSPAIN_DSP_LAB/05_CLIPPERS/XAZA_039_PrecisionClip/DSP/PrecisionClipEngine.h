// XAZA PRECISION CLIP - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. See ALGORITHM.md for the signal flow and the design decisions.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::clip
{
using namespace xaza::dsp;

enum class StereoMode { LeftRight = 0, MidSide = 1 };

struct Params
{
    double inputDb = 0.0;        // drive into the clipper, -12 .. +24
    double ceilingDb = -0.3;     // clip level, -12 .. 0 dBFS
    Curve curve = Curve::Knee;   // Hard, Knee, Cubic, Tanh, Sigmoid
    double knee = 0.25;          // Knee curve width 0.01 .. 0.99
    double asymmetry = 0.0;      // 0 .. 1: negative half blends towards the soft sigmoid (even harmonics)
    int oversamplingIndex = 3;   // 0..4 -> 1x, 2x, 4x, 8x, 16x
    bool adaa = true;            // antiderivative anti-aliasing (active from 2x)
    double outputDb = 0.0;       // -24 .. +12
    double mix = 1.0;            // 0 .. 1 (dry = driven input, latency aligned)
    bool delta = false;          // monitor output - driven input (what the clipper adds / removes)
    bool gainMatch = false;      // output trim = -inputDb (unity-gain monitoring for A/B at equal level)
    StereoMode stereo = StereoMode::LeftRight;
    bool guard = true;           // true-peak guard: lookahead limiter on an 8x-interpolated detector
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputTruePeakDb { -120.0f }, clipDepthDb { 0.0f }, clippedPercent { 0.0f }, guardDb { 0.0f };
};

class Engine
{
public:
    static constexpr int factors[5] = { 1, 2, 4, 8, 16 };
    /** Detector-to-reconstruction safety margin of the guard (worst residual measured without it: +0.06 dB, TEST_REPORT.md). */
    static constexpr double guardMarginDb = 0.10;

    /** Oversampling filter per base rate (same at every factor, so the latency never changes with the factor):
        <= 48 kHz : 128 taps/phase, cutoff 0.95 Nyquist (flat to 20 kHz within 0.03 dB, >= 65 dB down at Nyquist)
        >= 88.2 k : cutoff 24 kHz, taps scaled with the rate (64 at 96 kHz) -> the inaudible top octave, where
                    clipping products would otherwise create large inter-sample peaks, is removed from the wet path. */
    static int osTapsFor (double sr) noexcept { return sr < 80000.0 ? 128 : 2 * (int) std::lround (32.0 * sr / 96000.0); }
    static double osCutoffFor (double sr) noexcept { return sr < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / sr); }
    static double osBetaFor (double sr) noexcept { return sr < 80000.0 ? 12.0 : 10.0; }

    void prepare (double sampleRate, int maximumBlock, int numChannels)
    {
        fs = sampleRate;
        maxBlock = std::max (16, maximumBlock);
        channels = std::clamp (numChannels, 1, 2);
        for (int i = 0; i < 5; ++i)
        {
            adaa[i].prepare (channels, factors[i]);
            os[i].prepare (channels, factors[i], osTapsFor (fs), maxBlock, osCutoffFor (fs), osBetaFor (fs), factors[i] > 1 ? adaa[i].latency() : 0.0);
        }
        dryDelay.prepare (channels, osTapsFor (fs));
        dryDelay.setDelay (os[0].getLatency());
        guard[0].prepare (fs, channels, 0.001);
        guard[1].prepare (fs, channels, 0.0005);
        for (auto& d : dc) d.prepare (fs, 2.0);
        smDrive.prepare (fs, 0.02, p.inputDb);
        smCeil.prepare (fs, 0.02, p.ceilingDb);
        smOut.prepare (fs, 0.02, p.outputDb);
        tpOut.prepare (fs, channels, 8, 32);
        smMix.prepare (fs, 0.02, p.mix);
        smKnee.prepare (fs, 0.02, p.knee);
        smAsym.prepare (fs, 0.02, p.asymmetry);
        for (auto& b : dry) b.assign ((size_t) maxBlock, 0.0f);
        for (auto& v : perSample) v.assign ((size_t) maxBlock, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& o : os) o.reset();
        for (auto& a : adaa) a.reset();
        for (auto& d : dc) d.reset();
        dryDelay.reset(); tpOut.reset();
        for (auto& g : guard) g.reset();
        activeOs = p.oversamplingIndex;
    }

    /** Constant latency: oversampler (taps - 1) + two guard stages (detector alignment + lookahead). Independent of every parameter. */
    int latency() const noexcept { return os[0].getLatency() + guard[0].latency() + guard[1].latency(); }

    /** Call from the audio thread before process(); never allocates. */
    void setParams (const Params& np) noexcept
    {
        p = np;
        smDrive.setTargetDb (p.inputDb);
        smCeil.setTargetDb (p.ceilingDb);
        smOut.setTargetDb (p.outputDb + (p.gainMatch ? -p.inputDb : 0.0));
        guardCeiling = dbToGain (p.ceilingDb + (p.gainMatch ? -p.inputDb : 0.0) + p.outputDb - guardMarginDb);
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smKnee.setTarget (std::clamp (p.knee, 0.01, 0.99));
        smAsym.setTarget (std::clamp (p.asymmetry, 0.0, 1.0));
        const int idx = std::clamp (p.oversamplingIndex, 0, 4);
        if (idx != activeOs)
        {
            os[idx].reset(); adaa[idx].reset();   // fresh state; latency is identical so the host needs no update
            activeOs = idx;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smDrive.snapDb (np.inputDb); smCeil.snapDb (np.ceilingDb); smOut.snapDb (np.outputDb + (np.gainMatch ? -np.inputDb : 0.0));
        smMix.snap (np.mix); smKnee.snap (np.knee); smAsym.snap (np.asymmetry);
    }

    /** In-place, non-interleaved. Any n: split internally into maxBlock pieces. */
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

    /** Static transfer curve of the current settings (for the GUI and the documentation). */
    double transfer (double x) const noexcept
    {
        const double T = dbToGain (p.ceilingDb);
        Shaper s { p.curve, std::clamp (p.knee, 0.01, 0.99) };
        return T * shape (s, x / T, p.asymmetry);
    }

private:
    static double shape (const Shaper& s, double v, double asym) noexcept
    {
        if (v >= 0.0 || asym <= 0.0) return s.f (v);
        static const Shaper soft { Curve::Sigmoid };
        return (1.0 - asym) * s.f (v) + asym * soft.f (v);
    }
    static double shapeF (const Shaper& s, double v, double asym) noexcept
    {
        if (v >= 0.0 || asym <= 0.0) return s.F (v);
        static const Shaper soft { Curve::Sigmoid };
        return (1.0 - asym) * s.F (v) + asym * soft.F (v);
    }

    void processBlock (float* const* ch, int n) noexcept
    {
        auto& drive = perSample[0]; auto& ceil = perSample[1]; auto& outG = perSample[2];
        auto& mix = perSample[3]; auto& knee = perSample[4]; auto& asym = perSample[5];
        bool shapeMoves = false;
        for (int i = 0; i < n; ++i)
        {
            shapeMoves |= smKnee.isSmoothing() || smAsym.isSmoothing();
            drive[(size_t) i] = smDrive.next();
            ceil[(size_t) i] = smCeil.next();
            outG[(size_t) i] = smOut.next();
            mix[(size_t) i] = smMix.next();
            knee[(size_t) i] = smKnee.next();
            asym[(size_t) i] = smAsym.next();
        }

        // drive + latency-aligned dry copy (dry = driven input)
        double inPeak = 0.0;
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i)
            {
                ch[c][i] = (float) (ch[c][i] * drive[(size_t) i]);
                inPeak = std::max (inPeak, (double) std::abs (ch[c][i]));
                dry[(size_t) c][(size_t) i] = ch[c][i];
            }
        const bool ms = p.stereo == StereoMode::MidSide && channels == 2;
        if (ms) for (int i = 0; i < n; ++i) MidSide::encode (ch[0][i], ch[1][i]);

        // oversampled nonlinearity
        const int idx = activeOs, F = factors[idx];
        auto& o = os[idx];
        auto& a = adaa[idx];
        const bool useAdaa = p.adaa && F > 1;
        long long clipped = 0;
        double depth = 1.0;
        for (int c = 0; c < channels; ++c)
        {
            float* u = o.upsample (c, ch[c], n);
            Shaper s { p.curve, knee[0] };
            for (int i = 0; i < n; ++i)
            {
                const double T = ceil[(size_t) i], invT = 1.0 / T, as = asym[(size_t) i];
                if (shapeMoves) { s.knee = knee[(size_t) i]; a.refresh (c, [&] (double v) { return shapeF (s, v, as); }); }
                for (int k = 0; k < F; ++k)
                {
                    float& x = u[i * F + k];
                    const double v = x * invT;
                    if (std::abs (v) > 1.0 - (p.curve == Curve::Knee ? s.knee : 0.0)) ++clipped;
                    double y;
                    if (F == 1) y = shape (s, v, as);
                    else if (useAdaa) y = a.process (c, v, [&] (double t) { return shape (s, t, as); }, [&] (double t) { return shapeF (s, t, as); });
                    else y = a.processPlain (c, shape (s, v, as), v);
                    x = (float) (y * T);
                }
            }
            o.downsample (c, ch[c], n);
        }
        if (ms) for (int i = 0; i < n; ++i) MidSide::decode (ch[0][i], ch[1][i]);

        // distortion DC removal, mix / delta, output gain, true-peak guard
        double minGuard = 1.0;
        for (int i = 0; i < n; ++i)
        {
            float frame[2] {};
            for (int c = 0; c < channels; ++c)
            {
                const double d = dryDelay.process (c, dry[(size_t) c][(size_t) i]);
                const double wet = d + dc[(size_t) c].process (ch[c][i] - d);
                if (std::abs (d) > 1.0e-4) depth = std::min (depth, std::abs (wet) / std::abs (d) + 1.0e-9);
                double y = p.delta ? wet - d : d + mix[(size_t) i] * (wet - d);
                y *= outG[(size_t) i];
                frame[c] = (float) y;
            }
            const bool active = p.guard && ! p.delta;
            minGuard = std::min (minGuard, guard[0].process (frame, channels, guardCeiling, active)
                                         * guard[1].process (frame, channels, guardCeiling, active));
            for (int c = 0; c < channels; ++c)
            {
                ch[c][i] = frame[c];
                tpOut.process (c, frame[c]);
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputTruePeakDb.store ((float) gainToDb (tpOut.getMaxTruePeak(), -120.0));
        tpOut.resetMax();
        meters.clipDepthDb.store ((float) std::max (-48.0, gainToDb (depth)));
        meters.clippedPercent.store ((float) (100.0 * (double) clipped / std::max (1.0, (double) n * F * channels)));
        meters.guardDb.store ((float) gainToDb (minGuard, -48.0));
    }

    double fs = 48000.0;
    int maxBlock = 512, channels = 2, activeOs = 3;
    Params p;
    Oversampler os[5];
    Adaa1 adaa[5];
    /** True-peak guard stage: 8x interpolated detector (both intervals around a sample) + lookahead limiter.
        Two stages in series: the second removes the small residual created when the first stage's gain
        modulation folds near-Nyquist content (measured in TEST_REPORT.md). */
    struct GuardStage
    {
        TruePeakDetector tp;
        DelayLine align;
        LookaheadLimiter lim;
        std::array<double, 2> prev {};
        void prepare (double sr, int chans, double lookaheadS)
        {
            tp.prepare (sr, chans, 8, sr < 80000.0 ? 96 : 48);
            align.prepare (chans, tp.latency());
            align.setDelay (tp.latency());
            lim.prepare (sr, chans, lookaheadS, 0.030);
        }
        void reset() { tp.reset(); align.reset(); lim.reset(); prev = {}; }
        int latency() const noexcept { return tp.latency() + lim.latency(); }
        double process (float* frame, int chans, double ceiling, bool active) noexcept
        {
            double det = 0.0;
            for (int c = 0; c < chans; ++c)
            {
                const double pk = tp.process (c, frame[c]);
                det = std::max ({ det, pk, prev[(size_t) c] });
                prev[(size_t) c] = pk;
            }
            lim.setCeiling (ceiling);
            const double g = active ? lim.computeGain (det) : (lim.computeGain (0.0), 1.0);
            for (int c = 0; c < chans; ++c) frame[c] = (float) (lim.delaySample (c, align.process (c, frame[c])) * g);
            return g;
        }
    };

    DelayLine dryDelay;
    TruePeakDetector tpOut;
    GuardStage guard[2];
    double guardCeiling = 1.0;
    std::array<DcBlocker, 2> dc;
    GainSmoother smDrive, smCeil, smOut;
    LinearSmoother smMix, smKnee, smAsym;
    std::array<std::vector<float>, 2> dry;
    std::array<std::vector<double>, 6> perSample;
};
} // namespace xaza::clip
