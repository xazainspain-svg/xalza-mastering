// XAZA SPECTRAL DUCKER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/SpectralDuckerEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::duck;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

Stereo noise (int n, double amp, unsigned long long seed, double pole = 0.6)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double yl = 0, yr = 0;
    for (int i = 0; i < n; ++i) { yl = pole * yl + (u() + u() + u() + u()); yr = pole * yr + (u() + u() + u() + u()); s.l[(size_t) i] = (float) (amp * yl); s.r[(size_t) i] = (float) (amp * yr); }
    return s;
}
Stereo tone (int n, double f, double db, int from = 0, int to = -1)
{
    Stereo s { std::vector<float> ((size_t) n, 0.0f), std::vector<float> ((size_t) n, 0.0f) };
    const double a = dbToGain (db);
    for (int i = from; i < (to < 0 ? n : to); ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (a * std::sin (twoPi * f * i / fs));
    return s;
}

Stereo run (Engine& e, const Params& p, Stereo in, const Stereo* sc, int block = 512)
{
    e.prepare (fs, 2); e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        const float* sp[2] = { sc ? sc->l.data() + pos : nullptr, sc ? sc->r.data() + pos : nullptr };
        e.process (ptr, sc ? sp : nullptr, 2, len);
    }
    return in;
}

/** 1/3-octave band level (dB) of x[from, from + 32768) at band centre f, via a Hann-windowed FFT. */
double bandDb (const std::vector<float>& x, int from, double f)
{
    const int M = 32768; Fft t; t.prepare (M); auto win = window::hann (M, true);
    std::vector<double> buf ((size_t) M); std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    for (int i = 0; i < M; ++i) buf[(size_t) i] = x[(size_t) (from + i)] * win[(size_t) i];
    t.forwardReal (buf.data(), X.data());
    double s = 0; for (int k = (int) std::ceil (f * std::exp2 (-1.0 / 6.0) * M / fs); k < f * std::exp2 (1.0 / 6.0) * M / fs; ++k) s += std::norm (X[(size_t) k]);
    return 10.0 * std::log10 (s + 1.0e-30);
}
} // namespace

TEST_CASE ("Latency is exactly N; without sidechain the output is the delayed input", "[latency]")
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        Engine e;
        Stereo imp { std::vector<float> (12000, 0.0f), std::vector<float> (12000, 0.0f) }; imp.l[100] = imp.r[100] = 0.5f;
        e.prepare (rate, 2); e.snapParams (Params {});
        float* ptr[2] = { imp.l.data(), imp.r.data() };
        e.process (ptr, nullptr, 0, 12000);
        int peak = 0; for (int i = 0; i < 12000; ++i) if (std::abs (imp.l[(size_t) i]) > std::abs (imp.l[(size_t) peak])) peak = i;
        CHECK (peak == 100 + e.latency());
        const auto in = noise ((int) rate, 0.05, 3);
        Engine e2; e2.prepare (rate, 2); e2.snapParams (Params {});
        auto out = in; float* q[2] = { out.l.data(), out.r.data() };
        const auto silent = tone ((int) rate, 1000.0, -200.0);   // sidechain present but silent
        const float* sp[2] = { silent.l.data(), silent.r.data() };
        e2.process (q, sp, 2, (int) rate);
        const int N = e2.latency();
        double err = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) err = std::max (err, (double) std::abs (out.l[i] - in.l[i - (size_t) N]));
        std::printf ("[latency] %.0f Hz: impulse at %d (N = %d); silent sidechain: max |out - delayed in| %.2e\n", rate, peak - 100, N, err);
        CHECK (err == 0.0);
    }
}

TEST_CASE ("A sidechain tone ducks only its own region of the main signal", "[duck]")
{
    const int n = (int) (3 * fs);
    const auto in = noise (n, 0.05, 7);
    const auto sc = tone (n, 1000.0, -12.0);
    Engine e; Params p; p.amount = 0.5; p.rangeDb = 12.0;
    const auto out = run (e, p, in, &sc);
    const int N = e.latency(), at = n - 32768 - N - 10;
    double d[5]; const double fr[5] = { 125.0, 500.0, 1000.0, 2000.0, 8000.0 };
    for (int k = 0; k < 5; ++k) d[k] = bandDb (out.l, at + N, fr[k]) - bandDb (in.l, at, fr[k]);
    std::printf ("[duck] sidechain 1 kHz -12 dBFS (amount 50 %%, range 12): main 125 Hz %+.2f, 500 Hz %+.2f, 1 kHz %+.2f, 2 kHz %+.2f, 8 kHz %+.2f dB; band cut %.2f dB\n",
                 d[0], d[1], d[2], d[3], d[4], e.cutBandDb (17));
    CHECK (d[2] < -9.0);
    CHECK (std::abs (d[0]) < 0.3);
    CHECK (std::abs (d[4]) < 0.3);
    CHECK (e.cutBandDb (17) <= 12.0 + 1e-9);
}

TEST_CASE ("Below threshold: nothing; amount scales the cut; range limits it", "[threshold]")
{
    const int n = (int) (2 * fs);
    const auto in = noise (n, 0.05, 9);
    Params p; p.thresholdDb = -30.0; p.amount = 1.0; p.rangeDb = 24.0;
    const auto quiet = tone (n, 2000.0, -40.0);
    Engine e1; run (e1, p, in, &quiet);
    double mx = 0; for (int b = 0; b < e1.numBands(); ++b) mx = std::max (mx, e1.cutBandDb (b));
    const auto loud = tone (n, 2000.0, -18.0);
    Engine e2; run (e2, p, in, &loud);
    p.amount = 0.25; Engine e3; run (e3, p, in, &loud);
    p.amount = 1.0; p.rangeDb = 4.0; Engine e4; run (e4, p, in, &loud);
    double r4 = 0; for (int b = 0; b < e4.numBands(); ++b) r4 = std::max (r4, e4.cutBandDb (b));
    std::printf ("[threshold] sc -40 dBFS, thr -30: max cut %.4f dB | sc -18: amount 100 %% %.2f dB, 25 %% %.2f dB | range 4: max %.3f dB\n", mx, e2.cutBandDb (20), e3.cutBandDb (20), r4);
    CHECK (mx == 0.0);
    CHECK (std::abs (e3.cutBandDb (20) - 0.25 * e2.cutBandDb (20)) < 0.5);
    CHECK (r4 <= 4.0 + 1e-9);
    CHECK (r4 > 3.9);
}

TEST_CASE ("Release: the cut goes away after the sidechain stops", "[release]")
{
    const int n = (int) (3 * fs);
    const auto in = noise (n, 0.05, 11);
    const auto sc = tone (n, 1000.0, -12.0, 0, (int) (1.5 * fs));
    Params p; p.releaseMs = 150.0;
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    auto x = in; double atStop = 0, after = 0;
    for (int pos = 0; pos < n; pos += 480)
    {
        float* ptr[2] = { x.l.data() + pos, x.r.data() + pos }; const float* sp[2] = { sc.l.data() + pos, sc.r.data() + pos };
        e.process (ptr, sp, 2, 480);
        if (pos + 480 == (int) (1.5 * fs)) atStop = e.cutBandDb (17);
        if (pos + 480 == (int) (2.5 * fs)) after = e.cutBandDb (17);
    }
    std::printf ("[release] cut at 1 kHz when the sidechain stops %.2f dB, 1 s later %.4f dB\n", atStop, after);
    CHECK (atStop > 3.0);
    CHECK (after < 0.01);
}

TEST_CASE ("Mix / delta; block independence; NaN; mono; mono sidechain", "[misc]")
{
    const int n = (int) (1.5 * fs);
    const auto in = noise (n, 0.05, 13), sc = tone (n, 3000.0, -10.0);
    Params p; p.mix = 0.0;
    Engine e; const auto dry = run (e, p, in, &sc);
    const int N = e.latency();
    double err = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) err = std::max (err, (double) std::abs (dry.l[i] - in.l[i - (size_t) N]));
    CHECK (err == 0.0);
    p.mix = 1.0; const auto wet = run (e, p, in, &sc);
    p.delta = true; const auto del = run (e, p, in, &sc);
    double m = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) m = std::max (m, (double) std::abs (del.l[i] - (wet.l[i] - in.l[i - (size_t) N])));
    std::printf ("[misc] delta vs (processed - delayed dry): max error %.2e\n", m);
    CHECK (m < 1.0e-6);
    p.delta = false;
    const auto ref = run (e, p, in, &sc, 512);
    for (int b : { 1, 37, 4096 }) { const auto o = run (e, p, in, &sc, b); CHECK (o.l == ref.l); CHECK (o.r == ref.r); }
    auto bad = noise (9600, 0.05, 2); bad.l[50] = std::numeric_limits<float>::quiet_NaN();
    auto badSc = tone (9600, 1000.0, -10.0); badSc.r[70] = std::numeric_limits<float>::infinity();
    const auto ob = run (e, p, bad, &badSc);
    bool ok = true; for (size_t i = 0; i < ob.l.size(); ++i) ok = ok && std::isfinite (ob.l[i]) && std::isfinite (ob.r[i]);
    CHECK (ok);
    Engine mono; mono.prepare (fs, 1); mono.snapParams (Params {});
    auto x = noise (n, 0.05, 17); const auto scm = tone (n, 1000.0, -12.0);
    float* ptr[1] = { x.l.data() }; const float* sp[1] = { scm.l.data() };
    mono.process (ptr, sp, 1, n);
    std::printf ("[misc] mono main + mono sidechain: cut at 1 kHz %.2f dB\n", mono.cutBandDb (17));
    CHECK (mono.cutBandDb (17) > 3.0);
}
