// XAZA MASTER SUITE (catalogue 076) - modular mastering chain. C++20, no JUCE, no allocation in process().
// Original architecture that integrates the lab's own engines unchanged (header-only, each in its own namespace):
//   EQ        xaza::tne    (006 Tone EQ)              latency 0
//   Dynamics  xaza::tcomp  (011 Transparent Comp)     latency 0
//   Multiband xaza::mbcomp (025 Multiband Comp)       latency 0
//   Saturate  xaza::twd    (032 Twin Drive)           latency = its oversampler (63 @48k)
//   Image     xaza::mbi    (056 Multiband Imager)     latency 0
//   Limit     xaza::tpl    (045 True Peak Limiter)    latency 551 @48k
//   meter     xaza::lufs   (058 Loudness Analyzer)    on the final output, passes audio untouched
//
// Chain: six slots choose the order. A module that is placed twice counts once (first slot); modules that are not placed
// run, switched off, after the placed ones. Every module is therefore always in the chain exactly once, so the latency is
// constant: L = sum of the module latencies, whatever the order and the on/off switches.
// Each module sits in a wrapper: out = dry(delayed by the module latency) + m * (module(x) - dry), m glides over 20 ms
// (0 = off, 1 = on). With m exactly 0 the wrapper outputs the delayed dry bit-exactly; with m exactly 1, the module output.
// A new order fades the output to 0 over 5 ms, swaps (module states keep running), and fades back in over 5 ms.
#pragma once
#include "xazadsp/XazaDSP.h"
#include "ToneEqEngine.h"
#include "TransparentCompEngine.h"
#include "MultibandCompEngine.h"
#include "TwinDriveEngine.h"
#include "MultibandImagerEngine.h"
#include "TruePeakLimiterEngine.h"
#include "LoudnessAnalyzerEngine.h"
#include <array>
#include <atomic>
#include <vector>

namespace xaza::msu
{
using namespace xaza::dsp;

enum Module { None = 0, Eq, Dyn, Multi, Sat, Image, Limit };
inline constexpr int numModules = 6, numSlots = 6, chunk = 256;
inline const char* moduleName (int m) { static const char* n[] = { "-", "EQ", "DYNAMICS", "MULTIBAND", "SATURATE", "IMAGE", "LIMIT" }; return n[std::clamp (m, 0, numModules)]; }

struct Params
{
    std::array<int, numSlots> slots { Eq, Dyn, Multi, Sat, Image, Limit };   // 0 = empty
    std::array<bool, numModules + 1> on { false, true, true, true, true, true, true };   // index = Module
    tne::Params eq;
    tcomp::Params dyn;
    mbcomp::Params multi;
    twd::Params sat;
    mbi::Params image;
    tpl::Params limit;
    double outputDb = 0.0;
};

/** Order actually processed: placed modules in slot order (first occurrence), then the others. */
inline std::array<int, numModules> chainOrder (const Params& p)
{
    std::array<int, numModules> o {}; std::array<bool, numModules + 1> used {}; int k = 0;
    for (int s : p.slots) if (s >= 1 && s <= numModules && ! used[(size_t) s]) { used[(size_t) s] = true; o[(size_t) k++] = s; }
    for (int m = 1; m <= numModules; ++m) if (! used[(size_t) m]) o[(size_t) k++] = m;
    return o;
}
inline bool isPlaced (const Params& p, int m) { for (int s : p.slots) if (s == m) return true; return false; }
inline bool isActive (const Params& p, int m) { return isPlaced (p, m) && p.on[(size_t) m]; }

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, dynGrDb { 0.0f }, limGrDb { 0.0f }, satColourDb { -120.0f };
    std::array<std::atomic<float>, 3> multiGrDb {};
    std::array<std::atomic<float>, numModules + 1> moduleMix {};
};

class Engine
{
public:
    Meters meters;
    lufs::Engine loudness;   // final output (readings + history for the editor)

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        eq.prepare (fs, chunk, channels);
        dyn.prepare (fs, chunk, channels);
        multi.prepare (fs, chunk, channels);
        sat.prepare (fs, chunk, channels);
        image.prepare (fs, channels);
        limit.prepare (fs, chunk, channels);
        loudness.prepare (fs, channels);
        total = 0;
        for (int m = 1; m <= numModules; ++m)
        {
            const int l = moduleLatency (m);
            total += l;
            dry[(size_t) m].prepare (2, std::max (1, l) + 1);
            dry[(size_t) m].setDelay (l);
            mix[(size_t) m].prepare (fs, 0.02, 0.0);
        }
        fadeStep = 1.0 / std::max (1.0, 0.005 * fs);
        outGain.prepare (fs, 0.02, p.outputDb);
        snapParams (p);
        reset();
    }

    void reset()
    {
        eq.reset(); dyn.reset(); multi.reset(); sat.reset(); image.reset(); limit.reset();
        for (auto& d : dry) d.reset();
        fade = 1.0; fading = false;
    }

    /** Constant: sum of the module latencies. */
    int latency() const noexcept { return total; }
    int moduleLatency (int m) const noexcept
    {
        switch (m) { case Sat: return sat.latency(); case Limit: return limit.latency(); case Eq: return eq.latency(); case Dyn: return dyn.latency();
                     case Multi: return multi.latency(); default: return 0; }
    }

    void setParams (const Params& np) noexcept
    {
        p = np;
        eq.setParams (p.eq); dyn.setParams (p.dyn); multi.setParams (p.multi); sat.setParams (p.sat); image.setParams (p.image); limit.setParams (p.limit);
        for (int m = 1; m <= numModules; ++m) mix[(size_t) m].setTarget (isActive (p, m) ? 1.0 : 0.0);
        outGain.setTargetDb (p.outputDb);
        const auto o = chainOrder (p);
        if (o != order) { pending = o; if (! fading) { fading = true; fadeDir = -1; } }
    }

    void snapParams (const Params& np) noexcept
    {
        p = np;
        eq.snapParams (p.eq); dyn.snapParams (p.dyn); multi.snapParams (p.multi); sat.snapParams (p.sat); image.snapParams (p.image); limit.snapParams (p.limit);
        for (int m = 1; m <= numModules; ++m) mix[(size_t) m].snap (isActive (p, m) ? 1.0 : 0.0);
        outGain.snapDb (p.outputDb);
        order = pending = chainOrder (p); fading = false; fade = 1.0;
    }

    const std::array<int, numModules>& currentOrder() const noexcept { return order; }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i]));
        for (int start = 0; start < n; start += chunk)
        {
            const int len = std::min (chunk, n - start);
            float* sub[2] = { ch[0] + start, channels > 1 ? ch[1] + start : nullptr };
            for (int m : order) runModule (m, sub, len);
            // order fade and output gain
            for (int i = 0; i < len; ++i)
            {
                double f = 1.0;
                if (fading)
                {
                    fade += fadeDir * fadeStep;
                    if (fade <= 0.0) { fade = 0.0; order = pending; fadeDir = 1; }   // states keep running: no gap after the swap
                    else if (fade >= 1.0) { fade = 1.0; fading = false; }
                    f = fade;
                }
                const double g = outGain.next() * f;
                for (int c = 0; c < channels; ++c) { const float y = (float) (sub[c][i] * g); sub[c][i] = y; outPk = std::max (outPk, std::abs (y)); }
            }
        }
        loudness.process (ch, n);
        meters.inPeakDb.store ((float) gainToDb (inPk, -120.0)); meters.outPeakDb.store ((float) gainToDb (outPk, -120.0));
        meters.dynGrDb.store (dyn.meters.gainReductionDb.load());
        meters.limGrDb.store (limit.meters.gainReductionDb.load());
        meters.satColourDb.store (sat.meters.colourDb.load());
        for (int b = 0; b < 3; ++b) meters.multiGrDb[(size_t) b].store (multi.meters.grDb[(size_t) b].load());
        for (int m = 1; m <= numModules; ++m) meters.moduleMix[(size_t) m].store ((float) mix[(size_t) m].getCurrent());
    }

private:
    void runModule (int m, float* const* x, int n) noexcept
    {
        auto& sm = mix[(size_t) m];
        const bool off = ! sm.isSmoothing() && sm.getCurrent() == 0.0, full = ! sm.isSmoothing() && sm.getCurrent() == 1.0;
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i) d[(size_t) c][(size_t) i] = dry[(size_t) m].process (c, x[c][i]);
        if (off)
        {
            // keep the module running (its state stays current for a click-free switch on), output the delayed dry exactly
            for (int c = 0; c < channels; ++c) std::copy (x[c], x[c] + n, w[(size_t) c].begin());
            float* wp[2] = { w[0].data(), w[1].data() };
            call (m, wp, n);
            for (int c = 0; c < channels; ++c) std::copy (d[(size_t) c].begin(), d[(size_t) c].begin() + n, x[c]);
            return;
        }
        call (m, x, n);
        if (full) return;
        for (int i = 0; i < n; ++i)
        {
            const double k = sm.next();
            for (int c = 0; c < channels; ++c) x[c][i] = (float) (d[(size_t) c][(size_t) i] + k * ((double) x[c][i] - d[(size_t) c][(size_t) i]));
        }
    }

    void call (int m, float* const* x, int n) noexcept
    {
        switch (m)
        {
            case Eq: eq.process (x, n); break;
            case Dyn: dyn.process (x, n); break;
            case Multi: multi.process (x, n); break;
            case Sat: sat.process (x, n); break;
            case Image: image.process (x, n); break;
            case Limit: limit.process (x, n); break;
            default: break;
        }
    }

    Params p;
    double fs = 48000.0, fade = 1.0, fadeStep = 0.0;
    int channels = 2, total = 0, fadeDir = 1;
    bool fading = false;
    std::array<int, numModules> order { Eq, Dyn, Multi, Sat, Image, Limit }, pending = order;
    tne::Engine eq; tcomp::Engine dyn; mbcomp::Engine multi; twd::Engine sat; mbi::Engine image; tpl::Engine limit;
    std::array<DelayLine, numModules + 1> dry;
    std::array<LinearSmoother, numModules + 1> mix;
    GainSmoother outGain;
    std::array<std::array<float, chunk>, 2> d {}, w {};
};
} // namespace xaza::msu
