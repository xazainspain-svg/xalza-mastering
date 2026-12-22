// XAZA AB COMPARE - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ABCompareEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::abc;

namespace
{
constexpr double fs = 48000.0;

/** Pink noise 20 Hz .. 20 kHz by FFT synthesis (1/f power, random phases), period 2^16, `seconds` long, peak `peak`. */
std::vector<float> pink (unsigned long long seed, double seconds, double peak = 0.25)
{
    const int M = 1 << 16;
    Fft t; t.prepare (M);
    std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0; };
    for (int k = 1; k <= M / 2; ++k) { const double f = k * fs / M; if (f >= 20.0 && f <= 20000.0) X[(size_t) k] = std::polar (1.0 / std::sqrt (f), twoPi * u()); }
    std::vector<double> x ((size_t) M); t.inverseReal (X.data(), x.data());
    double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
    std::vector<float> o ((size_t) (seconds * fs));
    for (size_t i = 0; i < o.size(); ++i) o[i] = (float) (peak * x[i % (size_t) M] / pk);
    return o;
}

std::vector<float> sine (double f, double amp, int n, double phase = 0.0)
{
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (amp * std::sin (twoPi * f * i / fs + phase));
    return x;
}

/** Runs the engine over stereo A (in place) and stereo B, in blocks of `block`. */
void run (Engine& e, std::vector<float>& aL, std::vector<float>& aR, const std::vector<float>* bL, const std::vector<float>* bR, int block)
{
    for (int pos = 0; pos < (int) aL.size(); pos += block)
    {
        const int n = std::min (block, (int) aL.size() - pos);
        float* m[2] = { aL.data() + pos, aR.data() + pos };
        const float* r[2] = { bL ? bL->data() + pos : nullptr, bR ? bR->data() + pos : nullptr };
        e.process (m, bL ? r : nullptr, bL ? 2 : 0, n);
    }
}

double lufsOf (const std::vector<float>& l, const std::vector<float>& r, size_t from)
{
    LoudnessMeter m; m.prepare (fs, 2);
    const float* ch[2] = { l.data() + from, r.data() + from };
    m.process (ch, (int) (l.size() - from));
    return m.getIntegrated();
}
} // namespace

TEST_CASE ("Listening to A leaves the mix untouched", "[pass]")
{
    Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::A; e.snapParams (p);
    auto aL = pink (1, 4.0), aR = pink (2, 4.0); const auto bL = pink (3, 4.0), bR = pink (4, 4.0);
    const auto l0 = aL, r0 = aR;
    run (e, aL, aR, &bL, &bR, 512);
    std::printf ("listen A: output identical to the input: %s\n", (aL == l0 && aR == r0) ? "yes" : "no");
    REQUIRE (aL == l0); REQUIRE (aR == r0);
}

TEST_CASE ("Level match brings B to the loudness of A", "[match]")
{
    for (Match mode : { Match::ShortTerm, Match::Integrated })
        for (double offset : { +7.0, -9.0 })
        {
            Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::B; p.match = mode; e.snapParams (p);
            auto aL = pink (1, 12.0), aR = pink (2, 12.0);
            const double k = dbToGain (offset);
            auto bL = pink (3, 12.0), bR = pink (4, 12.0);
            for (auto* v : { &bL, &bR }) for (auto& s : *v) s = (float) (s * k);
            const double la = lufsOf (aL, aR, 0), lb = lufsOf (bL, bR, 0);
            run (e, aL, aR, &bL, &bR, 512);
            const double out = lufsOf (aL, aR, (size_t) (6.0 * fs));   // after the meters have settled
            std::printf ("%s, B %+.0f dB: A %.2f LUFS, B %.2f LUFS, gain on B %+.3f dB, output %.2f LUFS (error %+.3f LU)\n",
                         mode == Match::ShortTerm ? "short-term" : "integrated", offset, la, lb, e.gainB.load(), out, out - la);
            REQUIRE (std::abs (out - la) < 0.1);
            REQUIRE (std::abs (e.gainB.load() + (lb - la)) < 0.1);
        }
}

TEST_CASE ("Trim, Off and the held value during silence", "[trim]")
{
    Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::B; p.match = Match::Off; p.trimDb = -3.0; e.snapParams (p);
    auto aL = pink (1, 2.0), aR = pink (2, 2.0); auto bL = pink (3, 2.0), bR = pink (4, 2.0);
    const auto b0 = bL;
    run (e, aL, aR, &bL, &bR, 256);
    double err = 0; for (size_t i = 0; i < aL.size(); ++i) err = std::max (err, std::abs ((double) aL[i] - dbToGain (-3.0) * b0[i]));
    std::printf ("match off, trim -3 dB: max error against B x 0.7079 = %.3g\n", err);
    REQUIRE (err < 1.0e-6);
    // short-term match, then B goes silent: the gain is held (no jump to +24 dB)
    Engine f; f.prepare (fs, 2); p.match = Match::ShortTerm; p.trimDb = 0.0; f.snapParams (p);
    auto cL = pink (1, 10.0), cR = pink (2, 10.0); auto dL = pink (3, 10.0), dR = pink (4, 10.0);
    for (auto* v : { &dL, &dR }) for (auto& s : *v) s *= 0.5f;
    for (size_t i = (size_t) (6.0 * fs); i < dL.size(); ++i) dL[i] = dR[i] = 0.0f;
    const double before = [&] { auto x = cL, y = cR; Engine g; g.prepare (fs, 2); g.snapParams (p); std::vector<float> a (dL.begin(), dL.begin() + (long) (6.0 * fs)), b (dR.begin(), dR.begin() + (long) (6.0 * fs)); x.resize (a.size()); y.resize (b.size()); run (g, x, y, &a, &b, 512); return (double) g.gainB.load(); }();
    run (f, cL, cR, &dL, &dR, 512);
    std::printf ("B silent after 6 s: gain at 6 s %+.3f dB, at 10 s %+.3f dB\n", before, f.gainB.load());
    REQUIRE (std::abs (f.gainB.load() - before) < 1.0);
}

TEST_CASE ("The A/B switch is a smooth fade of the set length", "[fade]")
{
    Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::A; p.match = Match::Off; e.snapParams (p);
    const int n = 9600, sw = 4800;
    auto aL = sine (1000.0, 0.5, n), aR = aL;
    const auto bL = sine (1000.0, 0.5, n, pi), bR = bL;   // B = A inverted: the worst case for a fade
    for (int pos = 0; pos < n; pos += 480)
    {
        if (pos == sw) { p.listen = Listen::B; e.setParams (p); }
        float* m[2] = { aL.data() + pos, aR.data() + pos };
        const float* r[2] = { bL.data() + pos, bR.data() + pos };
        e.process (m, r, 2, 480);
    }
    double steady = 0, during = 0;
    for (int i = 1; i < n; ++i) { const double d = std::abs (aL[(size_t) i] - aL[(size_t) i - 1]); if (i < sw) steady = std::max (steady, d); else during = std::max (during, d); }
    const int len = (int) std::lround (0.02 * fs);
    double after = 0; for (int i = sw + len; i < n; ++i) after = std::max (after, std::abs ((double) aL[(size_t) i] - bL[(size_t) i]));
    std::printf ("fade 20 ms (%d samples), B = -A: largest step %.5f before, %.5f during/after (bound %.5f); after the fade max |out - B| = %.3g\n",
                 len, steady, during, steady + 2.0 * 0.5 / len, after);
    REQUIRE (during <= steady + 2.0 * 0.5 / len + 1.0e-6);
    REQUIRE (after < 1.0e-6);
    REQUIRE (std::abs (aL[(size_t) (sw + len / 2)]) < 0.01);   // half way through the fade A and -A cancel
}

TEST_CASE ("Mono check, missing reference", "[mono]")
{
    Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::A; p.mono = true; e.snapParams (p);
    auto aL = sine (440.0, 0.5, 4800), aR = sine (440.0, 0.5, 4800, pi);
    run (e, aL, aR, nullptr, nullptr, 512);
    double pk = 0; for (size_t i = 0; i < aL.size(); ++i) pk = std::max ({ pk, (double) std::abs (aL[i]), (double) std::abs (aR[i]) });
    std::printf ("mono with L = -R: output peak %.3g\n", pk);
    REQUIRE (pk < 1.0e-6);
    Engine f; f.prepare (fs, 2); p.mono = false; p.listen = Listen::B; f.snapParams (p);
    auto cL = pink (1, 1.0), cR = pink (2, 1.0);
    run (f, cL, cR, nullptr, nullptr, 512);
    double pk2 = 0; for (float v : cL) pk2 = std::max (pk2, (double) std::abs (v));
    std::printf ("listen B with no sidechain: output peak %.3g, reference present %d\n", pk2, (int) f.referencePresent.load());
    REQUIRE (pk2 == 0.0); REQUIRE (! f.referencePresent.load());
}

TEST_CASE ("Output and meters do not depend on the host block size", "[blocks]")
{
    auto make = [] (int block)
    {
        Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::B; p.match = Match::ShortTerm; e.snapParams (p);
        auto aL = pink (1, 5.0), aR = pink (2, 5.0); auto bL = pink (3, 5.0, 0.6), bR = pink (4, 5.0, 0.6);
        run (e, aL, aR, &bL, &bR, block);
        return std::make_pair (aL, (double) e.readA.integrated.load());
    };
    const auto ref = make (512);
    for (int b : { 1, 37, 4096 })
    {
        const auto r = make (b);
        double err = 0; for (size_t i = 0; i < r.first.size(); ++i) err = std::max (err, (double) std::abs (r.first[i] - ref.first[i]));
        std::printf ("block %4d: max output difference %.3g, integrated A %.3f vs %.3f\n", b, err, r.second, ref.second);
        REQUIRE (err == 0.0); REQUIRE (exactlyEqual (r.second, ref.second));
    }
}
