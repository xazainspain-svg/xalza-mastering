// XAZA PARALLEL DYN EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ParallelDynEqEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::pde;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<double (size_t)>;

struct Out { std::vector<float> l, r; double offset0 = 0.0, gr = 0.0; };

Out run (const Params& p, size_t n, const Gen& main, const Gen& sc = nullptr, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    Out o; o.l.resize (n); o.r.resize (n);
    std::vector<float> sl (n), sr (n);
    for (size_t i = 0; i < n; ++i) { o.l[i] = o.r[i] = (float) main (i); if (sc) sl[i] = sr[i] = (float) sc (i); }
    for (size_t s = 0; s < n; s += (size_t) block)
    {
        const int len = (int) std::min ((size_t) block, n - s);
        float* ch[2] = { o.l.data() + s, o.r.data() + s };
        const float* scp[2] = { sl.data() + s, sr.data() + s };
        e.process (ch, sc ? scp : nullptr, sc ? 2 : 0, len);
    }
    o.offset0 = e.currentOffsetDb (0); o.gr = e.compressorGrDb();
    return o;
}

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [hz, a] (size_t i) { return a * std::sin (twoPi * hz * (double) i / fs); }; }

/** Level (dB re the input sine amplitude) of the last whole cycles of the second half, at f. */
double gainAt (const std::vector<float>& y, double f, double inDb)
{
    const size_t n = y.size(), len = (size_t) (std::floor ((double) (n / 2) * f / fs) * fs / f);
    std::complex<double> a {};
    for (size_t i = n - len; i < n; ++i) a += (double) y[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return gainToDb (std::abs (a) * 2.0 / (double) len) - inDb;
}

Band bell (double f, double g, double q = 1.0) { Band b; b.on = true; b.freq = f; b.gainDb = g; b.q = q; return b; }
} // namespace

TEST_CASE ("Bands off / at 0 dB, compressor off: bit-exact pass-through", "[neutral]")
{
    Params p; p.bands[0] = bell (1000.0, 0.0);
    const Gen g = sine (997.0, -12.0);
    const auto o = run (p, 48000, g);
    bool exact = true;
    for (size_t i = 0; i < o.l.size(); ++i) exact = exact && o.l[i] == (float) g (i) && o.r[i] == (float) g (i);
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Static bands: exact gain at f (bell) and at DC / Nyquist (shelves)", "[static]")
{
    double worst = 0.0;
    for (double f : { 60.0, 1000.0, 8000.0 })
        for (double g : { -12.0, -3.0, 6.0, 12.0 })
        {
            Params p; p.bands[0] = bell (f, g, 2.0);
            const double v = gainAt (run (p, 48000, sine (f, -20.0)).l, f, -20.0);
            std::printf ("bell %5.0f Hz %+5.1f dB: processed %+.4f dB\n", f, g, v);
            worst = std::max (worst, std::abs (v - g));
        }
    for (double g : { -9.0, 9.0 })
    {
        Params p; p.bands[0].on = true; p.bands[0].type = BandType::LowShelf; p.bands[0].freq = 200.0; p.bands[0].gainDb = g;
        p.bands[1].on = true; p.bands[1].type = BandType::HighShelf; p.bands[1].freq = 5000.0; p.bands[1].gainDb = -g;
        const double dc = responseDb (p, fs, 0.01), ny = responseDb (p, fs, 0.5 * fs);
        std::printf ("low shelf %+g / high shelf %+g: at DC %+.4f dB, at Nyquist %+.4f dB\n", g, -g, dc, ny);
        worst = std::max ({ worst, std::abs (dc - g), std::abs (ny + g) });
    }
    CHECK (worst < 0.01);
}

TEST_CASE ("Parallel network: a neighbour moves a band's centre less than in series", "[parallel]")
{
    // Two overlapping bells; gain at the second centre when the first one cuts 12 dB.
    Params a; a.bands[0] = bell (1000.0, 0.0, 1.0); a.bands[1] = bell (2000.0, 6.0, 1.0);
    Params b = a; b.bands[0].gainDb = -12.0;
    Params only1 = b; only1.bands[1].gainDb = 0.0;
    const double alone = responseDb (a, fs, 2000.0), both = responseDb (b, fs, 2000.0);
    const double series = alone + responseDb (only1, fs, 2000.0);   // series: responses add in dB
    std::printf ("gain at 2 kHz: band 2 alone %+.3f dB; with band 1 at -12 dB: parallel %+.3f dB, series %+.3f dB\n", alone, both, series);
    CHECK (std::abs (alone - 6.0) < 0.01);
    CHECK (std::abs (both - alone) < std::abs (series - alone));
}

TEST_CASE ("Dynamic band: steady tone gives static + compression amount, limited by Range", "[dynamic]")
{
    for (double lvl : { -40.0, -24.0, -12.0 })
    {
        Params p; p.bands[0] = bell (1000.0, 2.0, 1.0);
        auto& b = p.bands[0]; b.dynamic = true; b.thresholdDb = -30.0; b.ratio = 3.0; b.rangeDb = -9.0; b.attackMs = 2.0; b.releaseMs = 50.0;
        const auto o = run (p, 96000, sine (1000.0, lvl));
        const double rms = lvl - 3.0103;                                   // detector: mean square of a sine
        const double want = 2.0 + std::max (-9.0, compressorGainDb (rms, -30.0, 3.0, kneeDb));
        const double got = gainAt (o.l, 1000.0, lvl);
        std::printf ("tone %+5.1f dBFS: band gain %+.3f dB (want %+.3f), offset %+.3f dB\n", lvl, got, want, o.offset0);
        CHECK (std::abs (got - want) < 0.1);
    }
}

TEST_CASE ("External sidechain drives the band, not the main signal", "[sidechain]")
{
    Params p; p.bands[0] = bell (1000.0, 0.0, 1.0);
    auto& b = p.bands[0]; b.dynamic = true; b.sidechain = true; b.thresholdDb = -40.0; b.ratio = 4.0; b.rangeDb = -12.0; b.attackMs = 2.0; b.releaseMs = 50.0;
    const auto loudKey = run (p, 96000, sine (1000.0, -30.0), sine (1000.0, -6.0));
    const auto quietKey = run (p, 96000, sine (1000.0, -30.0), sine (1000.0, -80.0));
    const auto otherFreq = run (p, 96000, sine (1000.0, -30.0), sine (100.0, -30.0));
    const double a = gainAt (loudKey.l, 1000.0, -30.0), c = gainAt (quietKey.l, 1000.0, -30.0), d = gainAt (otherFreq.l, 1000.0, -30.0);
    std::printf ("main 1 kHz -30 dBFS: key 1 kHz -6 dBFS %+.3f dB; key -80 dBFS %+.3f dB; key 100 Hz -30 dBFS %+.3f dB\n", a, c, d);
    CHECK (a < -11.9);
    CHECK (std::abs (c) < 0.01);
    CHECK (d > -1.0);
}

TEST_CASE ("Solo outputs the band's region", "[solo]")
{
    Params p; p.bands[0] = bell (1000.0, 6.0, 2.0); p.bands[0].solo = true;
    const double at = gainAt (run (p, 48000, sine (1000.0, -20.0)).l, 1000.0, -20.0);
    const double off = gainAt (run (p, 48000, sine (100.0, -20.0)).l, 100.0, -20.0);
    std::printf ("solo bell 1 kHz Q 2: tone at 1 kHz %+.3f dB, tone at 100 Hz %+.2f dB\n", at, off);
    CHECK (std::abs (at) < 0.01);
    CHECK (off < -24.0);
}

TEST_CASE ("Wideband compressor follows its static curve", "[comp]")
{
    for (double lvl : { -30.0, -12.0, -3.0 })
    {
        Params p; p.comp.on = true; p.comp.thresholdDb = -18.0; p.comp.ratio = 4.0; p.comp.attackMs = 5.0; p.comp.releaseMs = 100.0; p.comp.makeupDb = 2.0;
        const auto o = run (p, 96000, sine (1000.0, lvl));
        const double want = compressorGainDb (lvl - 3.0103, -18.0, 4.0, kneeDb) + 2.0, got = gainAt (o.l, 1000.0, lvl);
        std::printf ("comp, tone %+5.1f dBFS: gain %+.3f dB (want %+.3f)\n", lvl, got, want);
        CHECK (std::abs (got - want) < 0.1);
    }
}

TEST_CASE ("Output independent of the host block size (dynamics, sidechain, compressor on)", "[blocks]")
{
    Params p; p.bands[0] = bell (300.0, 3.0, 1.0); p.bands[0].dynamic = true; p.bands[0].thresholdDb = -30.0;
    p.bands[1] = bell (4000.0, -2.0, 2.0); p.bands[1].dynamic = true; p.bands[1].sidechain = true; p.bands[1].rangeDb = 6.0; p.bands[1].thresholdDb = -40.0;
    p.bands[2].on = true; p.bands[2].type = BandType::LowCut; p.bands[2].freq = 30.0;
    p.comp.on = true; p.comp.thresholdDb = -20.0;
    const Gen m = [] (size_t i) { const double t = (double) i / fs; return 0.3 * std::sin (twoPi * 300.0 * t) * (0.5 + 0.5 * std::sin (twoPi * 2.0 * t)) + 0.05 * std::sin (twoPi * 4000.0 * t); };
    const Gen k = [] (size_t i) { const double t = (double) i / fs; return 0.2 * std::sin (twoPi * 4100.0 * t) * (i % 9600 < 4800 ? 1.0 : 0.0); };
    const auto ref = run (p, 30000, m, k, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 30000, m, k, bl); same = same && o.l == ref.l && o.r == ref.r; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
