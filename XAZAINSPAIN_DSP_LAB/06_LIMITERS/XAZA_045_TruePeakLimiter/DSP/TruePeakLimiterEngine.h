// XAZA TRUE PEAK LIMITER - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. See ALGORITHM.md for the signal flow and the design decisions.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>

namespace xaza::tpl
{
using namespace xaza::dsp;

struct Params
{
    double inputDb = 0.0;        // gain into the limiter, -12 .. +24
    double ceilingDb = -1.0;     // output true-peak ceiling, -12 .. 0 dBTP
    double releaseMs = 80.0;     // fast release, 1 .. 1000 ms
    double adaptive = 0.5;       // 0 .. 1: program-dependent release (release towards the sustained gain, not towards 0 dB)
    double lookaheadMs = 2.0;    // 0.5 .. 5 ms (latency does not change: the delay is fixed at the maximum)
    double link = 1.0;           // 0 .. 1 stereo link
    int oversamplingIndex = 2;   // 0..2 -> main stage at 1x, 2x, 4x
    bool gainMatch = false;      // output trim = -inputDb (equal-level A/B)
    bool delta = false;          // monitor what the limiter removes (driven input - limited)
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputTruePeakDb { -120.0f }, gainReductionDb { 0.0f },
                       guardDb { 0.0f }, shortTermLufs { -120.0f }, momentaryLufs { -120.0f };
};

/** Sliding-window minimum with a window that can change at run time without allocation
    (monotonic deque in a ring sized for the largest window). */
class WindowMin
{
public:
    void prepare (int maxWindow)
    {
        cap = std::max (1, maxWindow) + 1;
        vals.assign ((size_t) cap, 0.0);
        idx.assign ((size_t) cap, 0);
        setWindow (maxWindow);
    }
    void setWindow (int window) noexcept { w = std::clamp (window, 1, cap - 1); reset(); }
    void reset() noexcept { head = tail = count = 0; t = 0; }
    double process (double v) noexcept
    {
        while (count > 0)
        {
            int back = tail - 1; if (back < 0) back += cap;
            if (vals[(size_t) back] >= v) { tail = back; --count; } else break;
        }
        vals[(size_t) tail] = v; idx[(size_t) tail] = t;
        if (++tail == cap) tail = 0;
        ++count;
        while (idx[(size_t) head] <= t - w) { if (++head == cap) head = 0; --count; }
        ++t;
        return vals[(size_t) head];
    }
private:
    std::vector<double> vals;
    std::vector<long long> idx;
    int cap = 2, w = 1, head = 0, tail = 0, count = 0;
    long long t = 0;
};

/** Gain computer of the main stage for one channel (provable ceiling on the detected samples):
        gd[n] = min(1, c / |x[n]|)                          static requirement
        gm[n] = min(gd[n-L .. n])                           lookahead hold (L+1 samples)
        gs[n] = gm[n] + aS (gs[n-1] - gm[n])                 slow average of the requirement (sustained gain)
        tgt   = 1 + adaptive (gs - 1)                        release target (0 dB without adaptive release)
        gr[n] = min(gm[n], tgt + aR (gr[n-1] - tgt))         exponential release towards the target, never above gm
        g[n]  = mean(gr[n-L+1 .. n])                         box smoothing (no step in the gain)
    Every averaged term is <= gd[n-L], so the frame delayed by L samples times g[n] is <= c. */
class ProgramGain
{
public:
    void prepare (int maxLookahead)
    {
        maxL = std::max (1, maxLookahead);
        minFilt.prepare (maxL + 1);
        box.assign ((size_t) maxL, 1.0);
        setLookahead (maxL);
        gs = gr = lastGain = 1.0;
    }
    void setTimes (double fs, double releaseS, double slowS, double adaptiveAmount) noexcept
    {
        aR = timeConstantCoeff (releaseS, fs);
        aS = timeConstantCoeff (slowS, fs);
        adaptive = adaptiveAmount;
    }
    /** Re-initialises the hold and the smoothing window (no allocation). The box is filled with the
        current gain, so the gain itself does not jump. */
    void setLookahead (int L) noexcept
    {
        lookahead = std::clamp (L, 1, maxL);
        minFilt.setWindow (lookahead + 1);
        std::fill (box.begin(), box.begin() + lookahead, lastGain);
        boxSum = lastGain * lookahead; boxPos = 0;
    }
    int getLookahead() const noexcept { return lookahead; }
    void reset() noexcept { gs = gr = lastGain = 1.0; setLookahead (lookahead); }

    double next (double detector, double ceiling) noexcept
    {
        const double gd = detector > ceiling ? ceiling / detector : 1.0;
        const double gm = minFilt.process (gd);
        gs = gm + aS * (gs - gm);
        const double target = 1.0 + adaptive * (gs - 1.0);
        gr = std::min (gm, target + aR * (gr - target));
        boxSum += gr - box[(size_t) boxPos];
        box[(size_t) boxPos] = gr;
        if (++boxPos == lookahead)
        {
            boxPos = 0;
            boxSum = 0.0;
            for (int i = 0; i < lookahead; ++i) boxSum += box[(size_t) i];
        }
        lastGain = std::min (1.0, boxSum / lookahead);
        return lastGain;
    }

private:
    WindowMin minFilt;
    std::vector<double> box;
    double aR = 0.0, aS = 0.0, adaptive = 0.0, gs = 1.0, gr = 1.0, boxSum = 1.0, lastGain = 1.0;
    int maxL = 1, lookahead = 1, boxPos = 0;
};

class Engine
{
public:
    static constexpr int factors[3] = { 1, 2, 4 };
    static constexpr double maxLookaheadS = 0.005;
    /** Main stage target below the ceiling: the oversampled samples are limited, the reconstructed
        waveform between them and the decimation filter ripple are left to the guard (TEST_REPORT.md). */
    static constexpr double mainMarginDb = 0.20;
    /** Guard detector-to-reconstruction safety margin (8x / 96-tap detector, same design as 039). */
    static constexpr double guardMarginDb = 0.18;
    static constexpr int osTaps = 128;

    void prepare (double sampleRate, int maximumBlock, int numChannels)
    {
        fs = sampleRate;
        maxBlock = std::max (16, maximumBlock);
        channels = std::clamp (numChannels, 1, 2);
        // 1x main detector: 8x true-peak estimate (32 taps, latency 16); its delay is reserved in every mode
        tp1.prepare (fs, channels, 8, 32);
        dBase = std::max (1, (int) std::lround (maxLookaheadS * fs)) + tp1.latency();
        for (int i = 0; i < 3; ++i)
        {
            const int F = factors[i];
            // factor 1 with cutoff 1.0 is an exact integer delay (bit-transparent when no gain is applied)
            os[i].prepare (channels, F, osTaps, maxBlock, 0.95, 12.0);   // os[0] only defines the latency (1x runs osDelay)
            const int dF = dBase * F;
            for (int c = 0; c < 2; ++c)
            {
                ring[i][(size_t) c].assign ((size_t) (dF + 1), 0.0f);
                gain[i][(size_t) c].prepare (dF);
            }
        }
        osDelay.prepare (channels, os[0].getLatency());
        osDelay.setDelay (os[0].getLatency());
        for (auto& b : direct) b.assign ((size_t) maxBlock, 0.0f);
        dryDelay.prepare (channels, os[0].getLatency() + dBase);
        dryDelay.setDelay (os[0].getLatency() + dBase);
        guard[0].prepare (fs, channels, 0.001);
        guard[1].prepare (fs, channels, 0.0005);
        smDrive.prepare (fs, 0.02, p.inputDb);
        smCeil.prepare (fs, 0.02, p.ceilingDb);
        smTrim.prepare (fs, 0.02, 0.0);
        tpOut.prepare (fs, channels, 8, 32);
        loud.prepare (fs, channels);
        for (auto& b : dry) b.assign ((size_t) maxBlock, 0.0f);
        for (auto& v : perSample) v.assign ((size_t) maxBlock, 0.0);
        activeOs = std::clamp (p.oversamplingIndex, 0, 2);
        appliedLookahead = -1.0;
        guardFactor = dbToGain (-guardMarginDb);
        reset();
    }

    void reset()
    {
        for (int i = 0; i < 3; ++i)
        {
            os[i].reset();
            for (int c = 0; c < 2; ++c) { std::fill (ring[i][(size_t) c].begin(), ring[i][(size_t) c].end(), 0.0f); gain[i][(size_t) c].reset(); }
        }
        ringPos = 0;
        tp1.reset(); prev1 = {};
        dryDelay.reset(); osDelay.reset(); tpOut.reset(); loud.reset();
        for (auto& g : guard) g.reset();
    }

    /** Constant latency (every parameter, every factor): oversampler + fixed lookahead delay + two guard stages. */
    int latency() const noexcept { return os[0].getLatency() + dBase + guard[0].latency() + guard[1].latency(); }

    /** Audio thread, before process(); never allocates. */
    void setParams (const Params& np) noexcept
    {
        p = np;
        smDrive.setTargetDb (p.inputDb);
        smCeil.setTargetDb (p.ceilingDb);
        smTrim.setTargetDb (p.gainMatch ? -p.inputDb : 0.0);
        const int idx = std::clamp (p.oversamplingIndex, 0, 2);
        if (idx != activeOs)
        {
            os[idx].reset(); osDelay.reset(); tp1.reset(); prev1 = {};
            for (int c = 0; c < 2; ++c) { std::fill (ring[idx][(size_t) c].begin(), ring[idx][(size_t) c].end(), 0.0f); gain[idx][(size_t) c].reset(); }
            activeOs = idx;
            ringPos = 0;
            appliedLookahead = -1.0;
        }
        const int F = factors[activeOs];
        const double rel = std::clamp (p.releaseMs, 1.0, 1000.0) * 0.001;
        const double slow = std::clamp (10.0 * rel, 0.1, 3.0);
        for (int c = 0; c < 2; ++c) gain[activeOs][(size_t) c].setTimes (fs * F, rel, slow, std::clamp (p.adaptive, 0.0, 1.0));
        const double la = std::clamp (p.lookaheadMs, 0.5, maxLookaheadS * 1000.0);
        if (la < appliedLookahead || la > appliedLookahead)
        {
            const int L = std::clamp ((int) std::lround (la * 0.001 * fs) * F, 1, (dBase - tp1.latency()) * F);
            for (int c = 0; c < 2; ++c) gain[activeOs][(size_t) c].setLookahead (L);
            appliedLookahead = la;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smDrive.snapDb (np.inputDb); smCeil.snapDb (np.ceilingDb); smTrim.snapDb (np.gainMatch ? -np.inputDb : 0.0);
    }

    /** In-place, non-interleaved, any n (split into maxBlock pieces). */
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
    int getLookaheadSamples() const noexcept { return gain[activeOs][0].getLookahead() / factors[activeOs]; }

private:
    void processBlock (float* const* ch, int n) noexcept
    {
        auto& drive = perSample[0]; auto& ceil = perSample[1]; auto& trim = perSample[2];
        for (int i = 0; i < n; ++i)
        {
            drive[(size_t) i] = smDrive.next();
            ceil[(size_t) i] = smCeil.next();
            trim[(size_t) i] = smTrim.next();
        }

        double inPeak = 0.0;
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i)
            {
                ch[c][i] = (float) (ch[c][i] * drive[(size_t) i]);
                inPeak = std::max (inPeak, (double) std::abs (ch[c][i]));
                dry[(size_t) c][(size_t) i] = ch[c][i];
            }

        // main stage at F x the base rate
        const int idx = activeOs, F = factors[idx];
        const int dF = dBase * F, L = gain[idx][0].getLookahead(), cap = dF + 1;
        const double mainMargin = dbToGain (-mainMarginDb), link = std::clamp (p.link, 0.0, 1.0);
        // 1x: an exact integer delay of the same length as the oversampler (bit-transparent without gain reduction)
        float* u[2] {};
        for (int c = 0; c < channels; ++c)
        {
            if (F == 1)
            {
                u[c] = direct[(size_t) c].data();
                for (int i = 0; i < n; ++i) u[c][i] = osDelay.process (c, ch[c][i]);
            }
            else u[c] = os[idx].upsample (c, ch[c], n);
        }
        double minMain = 1.0;
        for (int j = 0; j < n * F; ++j)
        {
            const double c0 = ceil[(size_t) (j / F)] * mainMargin;
            int rDet = ringPos - (dF - L); if (rDet < 0) rDet += cap;
            int rTp = ringPos - (dF - L - tp1.latency()); if (rTp < 0) rTp += cap;
            int rOut = ringPos - dF;       if (rOut < 0) rOut += cap;
            double g[2] { 1.0, 1.0 };
            float delayed[2] {};
            for (int c = 0; c < channels; ++c)
            {
                auto& r = ring[idx][(size_t) c];
                r[(size_t) ringPos] = u[c][j];
                delayed[c] = r[(size_t) rOut];
                double det;
                if (F == 1)
                {
                    // true-peak estimate of the interval around the detected sample (reconstruction between samples)
                    const double pk = tp1.process (c, r[(size_t) rTp]);
                    det = std::max (pk, prev1[(size_t) c]);
                    prev1[(size_t) c] = pk;
                }
                else det = std::abs ((double) r[(size_t) rDet]);
                g[c] = gain[idx][(size_t) c].next (det, c0);
            }
            if (channels == 2 && link > 0.0)
            {
                const double gl = std::min (g[0], g[1]);
                g[0] += link * (gl - g[0]);
                g[1] += link * (gl - g[1]);
            }
            for (int c = 0; c < channels; ++c)
            {
                u[c][j] = (float) (delayed[c] * g[c]);
                minMain = std::min (minMain, g[c]);
            }
            if (++ringPos == cap) ringPos = 0;
        }
        for (int c = 0; c < channels; ++c)
        {
            if (F == 1) std::copy (u[c], u[c] + n, ch[c]);
            else os[idx].downsample (c, ch[c], n);
        }

        // delta / guard / trim, meters
        double minGuard = 1.0;
        for (int i = 0; i < n; ++i)
        {
            float frame[2] {};
            for (int c = 0; c < channels; ++c)
            {
                const float d = dryDelay.process (c, dry[(size_t) c][(size_t) i]);
                frame[c] = p.delta ? ch[c][i] - d : ch[c][i];
            }
            const double gc = ceil[(size_t) i] * guardFactor;
            minGuard = std::min (minGuard, guard[0].process (frame, channels, gc, link, ! p.delta)
                                         * guard[1].process (frame, channels, gc, link, ! p.delta));
            for (int c = 0; c < channels; ++c)
            {
                frame[c] = (float) (frame[c] * trim[(size_t) i]);
                ch[c][i] = frame[c];
                tpOut.process (c, frame[c]);
            }
            loud.processFrame (frame);
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputTruePeakDb.store ((float) gainToDb (tpOut.getMaxTruePeak(), -120.0));
        tpOut.resetMax();
        meters.gainReductionDb.store ((float) gainToDb (minMain * minGuard, -48.0));
        meters.guardDb.store ((float) gainToDb (minGuard, -48.0));
        meters.shortTermLufs.store ((float) std::max (-120.0, loud.getShortTerm()));
        meters.momentaryLufs.store ((float) std::max (-120.0, loud.getMomentary()));
    }


    /** True-peak guard stage: 8x interpolated detector (both intervals around a sample) + lookahead
        limiter (same design as XAZA Precision Clip 039). Two stages in series: the second removes the small
        residual created when the first stage's gain modulation folds near-Nyquist content. */
    struct GuardStage
    {
        TruePeakDetector tp;
        DelayLine align;
        LookaheadLimiter lim[2];
        std::array<double, 2> prev {};
        void prepare (double sr, int chans, double lookaheadS)
        {
            tp.prepare (sr, chans, 8, 96);
            align.prepare (chans, tp.latency());
            align.setDelay (tp.latency());
            for (auto& l : lim) l.prepare (sr, 1, lookaheadS, 0.030);
        }
        void reset() { tp.reset(); align.reset(); for (auto& l : lim) l.reset(); prev = {}; }
        int latency() const noexcept { return tp.latency() + lim[0].latency(); }
        /** Per-channel gain (each one provably below its own requirement), then linked towards the smaller one. */
        double process (float* frame, int chans, double ceiling, double link, bool active) noexcept
        {
            double g[2] { 1.0, 1.0 };
            for (int c = 0; c < chans; ++c)
            {
                const double pk = tp.process (c, frame[c]);
                const double det = std::max (pk, prev[(size_t) c]);
                prev[(size_t) c] = pk;
                lim[c].setCeiling (ceiling);
                g[c] = lim[c].computeGain (active ? det : 0.0);
                if (! active) g[c] = 1.0;
            }
            if (chans == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
            for (int c = 0; c < chans; ++c) frame[c] = (float) (lim[c].delaySample (0, align.process (c, frame[c])) * g[c]);
            return std::min (g[0], chans == 2 ? g[1] : 1.0);
        }
    };

    double fs = 48000.0, appliedLookahead = -1.0, guardFactor = 1.0;
    int maxBlock = 512, channels = 2, activeOs = 2, dBase = 240, ringPos = 0;
    Params p;
    Oversampler os[3];
    std::array<std::vector<float>, 2> ring[3];
    std::array<ProgramGain, 2> gain[3];
    DelayLine dryDelay, osDelay;
    std::array<std::vector<float>, 2> direct;
    GuardStage guard[2];
    TruePeakDetector tpOut, tp1;
    std::array<double, 2> prev1 {};
    LoudnessMeter loud;
    GainSmoother smDrive, smCeil, smTrim;
    std::array<std::vector<float>, 2> dry;
    std::array<std::vector<double>, 3> perSample;
};
} // namespace xaza::tpl
