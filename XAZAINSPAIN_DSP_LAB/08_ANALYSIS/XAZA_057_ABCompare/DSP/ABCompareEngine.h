// XAZA AB COMPARE (catalogue 057) - DSP. C++20, no JUCE.
//
// A = the main input (your mix), B = the sidechain input (reference track). Latency 0.
//   out = (1 - x) * A + x * g * B,  x = listen fade 0 -> 1 (linear, Fade ms), g = level match gain applied to B only
//   Listen A with no fade running and Mono off: the main buffer is not touched (bit exact).
// Level match (gain on B, A is never changed):
//   Off = Trim; Short-Term = (ST_A - ST_B) + Trim; Integrated = (I_A - I_B) + Trim; BS.1770-4 meters of XazaDSP Core,
//   clamped to +-24 dB. Short-Term updates only while both sides are active (above -70 LUFS and momentary no more
//   than 10 LU under their own short-term); otherwise the last matched value is held (pauses, fade-outs, silence).
//   The target is re-evaluated only when the meters close a 100 ms segment (sample-count grid), so the output does
//   not depend on the host block size; the gain glides to it in dB over 200 ms.
// Meters per side (unmatched input): momentary, short-term, integrated, maximum true peak (8x/4x/2x per rate), PLR.
// Mono: L = R = (L + R) / 2 after the switch (mono compatibility check of either side).
// Both sides are also copied (B after the match gain) into lock-free rings for the editor's spectrum overlay.
#pragma once
#include "AnalyzerCore.h"

namespace xaza::abc
{
using namespace xaza::dsp;

enum class Listen { A = 0, B = 1 };
enum class Match { Off = 0, ShortTerm = 1, Integrated = 2 };

struct Params
{
    Listen listen = Listen::A;
    Match match = Match::ShortTerm;
    double trimDb = 0.0;      // -24 .. +24, added to B
    bool mono = false;
    double fadeMs = 20.0;     // 5 .. 200
};

struct SideReadings
{
    std::atomic<float> momentary { -200.0f }, shortTerm { -200.0f }, integrated { -200.0f }, truePeak { -200.0f }, plr { 0.0f };
};

class Engine
{
public:
    static constexpr double maxMatchDb = 24.0, silenceLufs = -70.0;
    xaza::spec::Capture captureA, captureB;
    SideReadings readA, readB;
    std::atomic<float> gainB { 0.0f };          // dB currently applied to B
    std::atomic<bool> referencePresent { false };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        rate.store (fs);
        channels = std::clamp (numChannels, 1, 2);
        mA.prepare (fs, channels); mB.prepare (fs, channels);
        tpA.prepare (fs, channels); tpB.prepare (fs, channels);
        segLen = (int) std::lround (fs * 0.1);
        fade.prepare (fs, p.fadeMs * 0.001, p.listen == Listen::B ? 1.0 : 0.0);
        gain.prepare (fs, 0.2, 0.0);
        resetMeasurement();
    }

    void setParams (const Params& np) noexcept
    {
        if (! exactlyEqual (np.fadeMs, p.fadeMs))
        {
            const double cur = fade.getCurrent(), tgt = fade.getTarget();
            fade.prepare (fs, std::clamp (np.fadeMs, 5.0, 200.0) * 0.001, cur);
            fade.setTarget (tgt);
        }
        p = np;
        fade.setTarget (p.listen == Listen::B ? 1.0 : 0.0);
    }
    /** Starting state (no fade, gain at its target): for prepare-time and tests. */
    void snapParams (const Params& np) noexcept
    {
        p = np;
        fade.prepare (fs, std::clamp (p.fadeMs, 5.0, 200.0) * 0.001, p.listen == Listen::B ? 1.0 : 0.0);
        gain.snapDb (targetDb());
    }

    /** Thread-safe; executed at the start of the next process() call. Clears both meters and the held match. */
    void requestReset() noexcept { resetRequested.store (true); }

    /** main: channels() writable channels (A in, result out). ref: refChannels (0..2) read-only channels, or nullptr. */
    void process (float* const* main, const float* const* ref, int refChannels, int n) noexcept
    {
        if (resetRequested.exchange (false)) resetMeasurement();
        const bool hasRef = ref != nullptr && refChannels > 0;
        referencePresent.store (hasRef, std::memory_order_relaxed);
        const bool touch = p.mono || fade.isSmoothing() || fade.getCurrent() > 0.0;

        for (int pos = 0; pos < n; pos += chunk)
        {
            const int m = std::min (chunk, n - pos);
            float aL[chunk], aR[chunk], gL[chunk], gR[chunk];
            for (int i = 0; i < m; ++i)
            {
                const float l = main[0][pos + i], r = channels > 1 ? main[1][pos + i] : l;
                float bl = 0.0f, br = 0.0f;
                if (hasRef) { bl = ref[0][pos + i]; br = refChannels > 1 ? ref[1][pos + i] : bl; }
                meterSample (l, r, bl, br);   // may move the gain target (100 ms grid)
                const double g = gain.next();
                lastGain = g;
                aL[i] = l; aR[i] = r;
                gL[i] = (float) (g * bl); gR[i] = (float) (g * br);
                if (! touch) continue;
                const double x = fade.next();
                double ol = l + x * (gL[i] - l), orr = r + x * (gR[i] - r);
                if (p.mono) ol = orr = 0.5 * (ol + orr);
                main[0][pos + i] = (float) ol;
                if (channels > 1) main[1][pos + i] = (float) orr;
            }
            captureA.write (aL, channels > 1 ? aR : nullptr, m);
            captureB.write (gL, gR, m);
        }
        gainB.store ((float) gainToDb (lastGain, -240.0), std::memory_order_relaxed);
    }

    int numChannels() const noexcept { return channels; }
    double sampleRate() const noexcept { return rate.load(); }   // any thread
    double matchedTargetDb() const noexcept { return targetDb(); }

private:
    static constexpr int chunk = 256;

    void meterSample (float al, float ar, float bl, float br) noexcept
    {
        auto clean = [] (float v) { return std::isfinite (v) ? v : 0.0f; };
        const float fa[2] = { clean (al), clean (ar) }, fb[2] = { clean (bl), clean (br) };
        mA.processFrame (fa); mB.processFrame (fb);
        for (int c = 0; c < channels; ++c) { tpMaxA = std::max (tpMaxA, tpA.process (c, fa[c])); tpMaxB = std::max (tpMaxB, tpB.process (c, fb[c])); }
        if (++segCount == segLen) { segCount = 0; segmentClosed(); }
    }

    /** 100 ms grid: read the meters, update the held match value and the gain target, publish. */
    void segmentClosed() noexcept
    {
        const double stA = mA.getShortTerm(), stB = mB.getShortTerm();
        const double iA = mA.getIntegrated(), iB = mB.getIntegrated();
        // short-term match only while both sides are active: above -70 LUFS and momentary (400 ms) no more than 10 LU
        // under their own short-term (3 s), so a fade-out, a stop or a pause (momentary falls first) holds the gain,
        // while a lasting level change is followed once the short-term window has caught up (< 3 s)
        const bool activeA = stA > silenceLufs && mA.getMomentary() > stA - 10.0, activeB = stB > silenceLufs && mB.getMomentary() > stB - 10.0;
        if (activeA && activeB) heldShort = matchGainDb (stA, stB, maxMatchDb);
        if (iA > silenceLufs && iB > silenceLufs) heldIntegrated = matchGainDb (iA, iB, maxMatchDb);
        gain.setTargetDb (targetDb());
        publish (readA, mA, tpMaxA, iA);
        publish (readB, mB, tpMaxB, iB);
    }

    double targetDb() const noexcept
    {
        double d = p.trimDb;
        if (p.match == Match::ShortTerm) d += heldShort;
        else if (p.match == Match::Integrated) d += heldIntegrated;
        return std::clamp (d, -2.0 * maxMatchDb, 2.0 * maxMatchDb);
    }

    static void publish (SideReadings& r, const LoudnessMeter& m, double tpMax, double integ) noexcept
    {
        r.momentary.store ((float) m.getMomentary(), std::memory_order_relaxed);
        r.shortTerm.store ((float) m.getShortTerm(), std::memory_order_relaxed);
        r.integrated.store ((float) integ, std::memory_order_relaxed);
        const double tp = gainToDb (tpMax, -200.0);
        r.truePeak.store ((float) tp, std::memory_order_relaxed);
        r.plr.store (integ > LoudnessMeter::floorLufs ? (float) (tp - integ) : 0.0f, std::memory_order_relaxed);
    }

    void resetMeasurement() noexcept
    {
        mA.reset(); mB.reset(); tpA.reset(); tpB.reset();
        tpMaxA = tpMaxB = 0.0; segCount = 0; heldShort = heldIntegrated = 0.0;
        for (auto* r : { &readA, &readB })
        {
            r->momentary.store (-200.0f); r->shortTerm.store (-200.0f); r->integrated.store (-200.0f); r->truePeak.store (-200.0f); r->plr.store (0.0f);
        }
        gain.setTargetDb (targetDb());
    }

    Params p;
    double fs = 48000.0;
    int channels = 2, segLen = 4800, segCount = 0;
    LoudnessMeter mA, mB;
    TruePeakDetector tpA, tpB;
    double tpMaxA = 0.0, tpMaxB = 0.0, heldShort = 0.0, heldIntegrated = 0.0, lastGain = 1.0;
    LinearSmoother fade;
    GainSmoother gain;
    std::atomic<bool> resetRequested { false };
    std::atomic<double> rate { 48000.0 };
};
} // namespace xaza::abc
