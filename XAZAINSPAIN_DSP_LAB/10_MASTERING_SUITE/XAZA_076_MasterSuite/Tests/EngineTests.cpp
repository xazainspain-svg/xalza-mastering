// XAZA Master Suite - engine tests: constant latency, all-off = delayed input bit-exactly, each module in the chain equals the
// standalone lab engine, order = composition of the engines, limiter last holds the true-peak ceiling, order change is click-safe,
// duplicate slots, block-size independence.
#include <catch2/catch_test_macros.hpp>
#include "MasterSuiteEngine.h"
#include <cstdio>
#include <random>
#include <vector>

using namespace xaza::msu;
namespace tne = xaza::tne; namespace tcomp = xaza::tcomp; namespace mbcomp = xaza::mbcomp; namespace twd = xaza::twd; namespace mbi = xaza::mbi; namespace tpl = xaza::tpl;

namespace
{
constexpr double fs = 48000.0;
using Buf = std::array<std::vector<float>, 2>;

Buf noise (int n, float amp, unsigned seed)
{
    std::mt19937 rng (seed); std::uniform_real_distribution<float> u (-amp, amp);
    Buf b; for (auto& c : b) { c.resize ((size_t) n); }
    for (int i = 0; i < n; ++i) { const float m = u (rng), s = u (rng) * 0.4f; b[0][(size_t) i] = m + s; b[1][(size_t) i] = m - s; }
    return b;
}

template <typename E> void runBlocks (E& e, Buf& b, int block)
{
    const int n = (int) b[0].size();
    for (int s = 0; s < n; s += block) { float* ch[2] = { b[0].data() + s, b[1].data() + s }; e.process (ch, std::min (block, n - s)); }
}

Buf runSuite (const Params& p, Buf b, int block = 256)
{
    Engine e; e.prepare (fs, 2); e.snapParams (p); runBlocks (e, b, block); return b;
}

Buf delayed (const Buf& b, int d) { Buf o; for (int c = 0; c < 2; ++c) { o[c].assign (b[c].size(), 0.0f); for (size_t i = (size_t) d; i < b[c].size(); ++i) o[c][i] = b[c][i - (size_t) d]; } return o; }
double maxDiff (const Buf& a, const Buf& b, int from = 0) { double m = 0; for (int c = 0; c < 2; ++c) for (size_t i = (size_t) from; i < a[c].size(); ++i) m = std::max (m, (double) std::abs (a[c][i] - b[c][i])); return m; }

Params allOff() { Params p; for (auto& o : p.on) o = false; return p; }

Params working()
{
    Params p;
    p.eq.bands[0] = { true, tne::Shape::Shelf, 80.0, 3.0, 1.5 };
    p.eq.bands[1] = { true, tne::Shape::Bell, 400.0, -2.0, 1.5 };
    p.eq.bands[2] = { true, tne::Shape::Bell, 2500.0, 1.5, 1.5 };
    p.eq.bands[3] = { true, tne::Shape::Shelf, 10000.0, 2.0, 1.5 };
    p.dyn.thresholdDb = -24.0; p.dyn.ratio = 3.0;
    for (auto& b : p.multi.bands) { b.thresholdDb = -30.0; b.ratio = 2.5; }
    p.sat.evenDb = 6.0; p.sat.evenMix = 0.5; p.sat.oddDb = 6.0; p.sat.oddMix = 0.3;
    p.image.width = { 0.5, 1.0, 1.2, 1.4 };
    p.limit.inputDb = 6.0; p.limit.ceilingDb = -1.0;
    return p;
}

/** Standalone engine m (same params), as the lab plugin would run it. */
Buf standalone (int m, const Params& p, Buf b)
{
    switch (m)
    {
        case Eq:    { tne::Engine e; e.prepare (fs, 256, 2); e.snapParams (p.eq); runBlocks (e, b, 256); break; }
        case Dyn:   { tcomp::Engine e; e.prepare (fs, 256, 2); e.snapParams (p.dyn); runBlocks (e, b, 256); break; }
        case Multi: { mbcomp::Engine e; e.prepare (fs, 256, 2); e.snapParams (p.multi); runBlocks (e, b, 256); break; }
        case Sat:   { twd::Engine e; e.prepare (fs, 256, 2); e.snapParams (p.sat); runBlocks (e, b, 256); break; }
        case Image: { mbi::Engine e; e.prepare (fs, 2); e.snapParams (p.image); runBlocks (e, b, 256); break; }
        case Limit: { tpl::Engine e; e.prepare (fs, 256, 2); e.snapParams (p.limit); runBlocks (e, b, 256); break; }
        default: break;
    }
    return b;
}

int latencyOf (int m) { Engine e; e.prepare (fs, 2); return e.moduleLatency (m); }
} // namespace

TEST_CASE ("latency is the constant sum; all off = input delayed bit-exactly", "[latency]")
{
    Engine e; e.prepare (fs, 2);
    int sum = 0; for (int m = 1; m <= numModules; ++m) sum += e.moduleLatency (m);
    std::printf ("[MEDIDO] module latencies @48k: EQ %d, Dyn %d, Multi %d, Sat %d, Image %d, Limit %d; total %d (engine reports %d)\n",
                 e.moduleLatency (Eq), e.moduleLatency (Dyn), e.moduleLatency (Multi), e.moduleLatency (Sat), e.moduleLatency (Image), e.moduleLatency (Limit), sum, e.latency());
    CHECK (e.latency() == sum);
    const auto x = noise (48000, 0.5f, 1);
    Params p = allOff(); p.slots = { Limit, Sat, 0, Eq, 0, Dyn };
    const auto y = runSuite (p, x);
    const double d = maxDiff (y, delayed (x, sum));
    std::printf ("[MEDIDO] all modules off, shuffled slots: max difference to input delayed %d = %.3g\n", sum, d);
    CHECK (d == 0.0);
}

TEST_CASE ("each module in the chain equals the standalone lab engine", "[modules]")
{
    const auto x = noise (96000, 0.3f, 2);
    const Params w = working();
    const int L = latencyOf (Eq) + latencyOf (Dyn) + latencyOf (Multi) + latencyOf (Sat) + latencyOf (Image) + latencyOf (Limit);
    for (int m = 1; m <= numModules; ++m)
    {
        Params p = w; for (auto& o : p.on) o = false; p.on[(size_t) m] = true;
        const auto y = runSuite (p, x);
        const auto ref = delayed (standalone (m, w, x), L - latencyOf (m));
        double rms = 0; for (auto v : ref[0]) rms += (double) v * v;
        const double d = maxDiff (y, ref);
        std::printf ("[MEDIDO] %-9s alone in the suite vs standalone engine: max difference %.3g (signal rms %.3f)\n", moduleName (m), d, std::sqrt (rms / ref[0].size()));
        CHECK (d < 1e-6);
    }
}

TEST_CASE ("order = composition of the engines; different orders differ", "[order]")
{
    const auto x = noise (96000, 0.3f, 3);
    Params p = working(); for (auto& o : p.on) o = false; p.on[Eq] = p.on[Sat] = true;
    p.eq.bands[3].gainDb = 9.0; p.sat.oddDb = 18.0; p.sat.oddMix = 1.0;
    const int L = latencyOf (Sat) + latencyOf (Limit);
    p.slots = { Eq, Sat, 0, 0, 0, 0 };
    const auto ab = runSuite (p, x);
    const auto refAB = delayed (standalone (Sat, p, standalone (Eq, p, x)), L - latencyOf (Sat));
    p.slots = { Sat, Eq, 0, 0, 0, 0 };
    const auto ba = runSuite (p, x);
    const auto refBA = delayed (standalone (Eq, p, standalone (Sat, p, x)), L - latencyOf (Sat));
    const double dAB = maxDiff (ab, refAB), dBA = maxDiff (ba, refBA), dOrders = maxDiff (ab, ba);
    std::printf ("[MEDIDO] EQ->SAT vs engines composed: %.3g; SAT->EQ vs composed: %.3g; the two orders differ by up to %.3f\n", dAB, dBA, dOrders);
    CHECK (dAB < 1e-6); CHECK (dBA < 1e-6); CHECK (dOrders > 0.01);
    // duplicate slots count once; unplaced modules are off
    Params q; q.slots = { Image, Image, 0, Eq, Eq, 0 };
    const auto o = chainOrder (q);
    std::printf ("[MEDIDO] slots {IMAGE, IMAGE, -, EQ, EQ, -} -> order %s %s %s %s %s %s; DYN active %d\n", moduleName (o[0]), moduleName (o[1]), moduleName (o[2]), moduleName (o[3]), moduleName (o[4]), moduleName (o[5]), (int) isActive (q, Dyn));
    CHECK (o[0] == Image); CHECK (o[1] == Eq); CHECK (! isActive (q, Dyn)); CHECK (isActive (q, Image));
}

TEST_CASE ("limiter last holds the true-peak ceiling with every module on", "[ceiling]")
{
    Params p = working(); p.limit.inputDb = 12.0; p.eq.bands[0].gainDb = 6.0; p.outputDb = 0.0;
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    auto b = noise (48000 * 6, 0.7f, 4);
    runBlocks (e, b, 512);
    const double tp = e.loudness.readings.truePeakDb.load(), sp = e.loudness.readings.samplePeakDb.load();
    std::printf ("[MEDIDO] all modules on, limiter last at -1 dBTP, +12 dB into it: output true peak %.3f dBTP, sample peak %.3f dBFS, short-term %.2f LUFS\n",
                 tp, sp, e.loudness.readings.shortTerm.load());
    CHECK (tp <= -1.0 + 0.05);
}

TEST_CASE ("order change fades; blocks identical; stable", "[safety]")
{
    const int n = 96000;
    auto x = noise (n, 0.3f, 5);
    Engine e; Params p = working(); e.prepare (fs, 2); e.snapParams (p);
    auto y = x; double maxStep = 0, maxStepAtSwap = 0; bool fin = true;
    for (int s = 0; s < n; s += 480)
    {
        if (s == 48000) { p.slots = { Limit, Image, Sat, Multi, Dyn, Eq }; e.setParams (p); }
        float* ch[2] = { y[0].data() + s, y[1].data() + s }; e.process (ch, 480);
    }
    for (int i = 1; i < n; ++i)
    {
        const double st = std::abs (y[0][(size_t) i] - y[0][(size_t) i - 1]);
        fin = fin && std::isfinite (y[0][(size_t) i]);
        (i >= 48000 && i < 48000 + 960 ? maxStepAtSwap : maxStep) = std::max (i >= 48000 && i < 48000 + 960 ? maxStepAtSwap : maxStep, st);
    }
    double minAbs = 1; for (int i = 48000 + 200; i < 48000 + 300; ++i) minAbs = std::min (minAbs, (double) std::abs (y[0][(size_t) i]));
    std::printf ("[MEDIDO] order change: largest sample step in the 20 ms around it %.4f vs %.4f elsewhere; output at the swap point %.4f; order now %s first; finite %d\n",
                 maxStepAtSwap, maxStep, minAbs, moduleName (e.currentOrder()[0]), (int) fin);
    CHECK (maxStepAtSwap <= maxStep); CHECK (fin); CHECK (e.currentOrder()[0] == Limit);
    const auto a = runSuite (working(), x, 512), b = runSuite (working(), x, 37);
    const double db = maxDiff (a, b);
    std::printf ("[MEDIDO] blocks 512 vs 37 (all modules on): max difference %.3g\n", db);
    CHECK (db < 1e-6);
}
