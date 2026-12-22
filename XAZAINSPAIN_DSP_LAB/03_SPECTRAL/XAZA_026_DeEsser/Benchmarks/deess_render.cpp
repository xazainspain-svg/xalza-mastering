// Same "voice" as the tests (220 Hz + harmonics, 6-9 kHz noise bursts of 80 ms every 400 ms), Split, Relative -12 dB,
// ratio 4, range 12, lookahead on. Prints 5 ms frames: time, high band (>4 kHz) RMS in and out (latency removed), reduction.
// Output CSV: time_s,high_in_db,high_out_db,reduction_db
#include "../DSP/DeEsserEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::deess;
    const double fs = 48000.0; const int n = (int) (1.6 * fs);
    std::vector<float> l ((size_t) n);
    unsigned long long seed = 5;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    Biquad b1, b2; b1.setCoeffs (designBiquad (FilterType::BandPass, fs, 7350.0, 2.4)); b2.setCoeffs (designBiquad (FilterType::BandPass, fs, 7350.0, 2.4));
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        double v = 0.30 * std::sin (twoPi * 220.0 * t) + 0.12 * std::sin (twoPi * 440.0 * t) + 0.05 * std::sin (twoPi * 660.0 * t);
        const double s = b2.process (b1.process (u() + u() + u() + u()));
        if (t >= 0.2 && std::fmod (t - 0.2, 0.4) < 0.08) v += 1.2 * s;
        l[(size_t) i] = (float) (0.5 * v * (t < 0.01 ? 0.5 - 0.5 * std::cos (pi * t / 0.01) : 1.0));
    }
    auto in = l, r = l;
    Engine e; e.prepare (fs, 2); Params p; p.rangeDb = 12.0; p.lookahead = true; e.snapParams (p);
    const int frame = 240; std::vector<double> red;
    for (int pos = 0; pos < n; pos += frame)
    {
        float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (frame, n - pos));
        red.push_back (e.maxReductionDb.load());
    }
    const int L = e.latency();
    auto hp = [&] (const std::vector<float>& x) { Biquad f1, f2; const auto k = designBiquad (FilterType::HighPass, fs, 4000.0); f1.setCoeffs (k); f2.setCoeffs (k);
                                                   std::vector<double> y (x.size()); for (size_t i = 0; i < x.size(); ++i) y[i] = f2.process (f1.process (x[i])); return y; };
    const auto hi = hp (in), ho = hp (l);
    std::printf ("time_s,high_in_db,high_out_db,reduction_db\n");
    for (int f = 0; (f + 1) * frame + L < n; ++f)
    {
        double ei = 0, eo = 0;
        for (int i = f * frame; i < (f + 1) * frame; ++i) { ei += hi[(size_t) i] * hi[(size_t) i]; eo += ho[(size_t) (i + L)] * ho[(size_t) (i + L)]; }
        std::printf ("%.3f,%.2f,%.2f,%.2f\n", f * frame / fs, 10 * std::log10 (ei / frame + 1e-30), 10 * std::log10 (eo / frame + 1e-30), red[(size_t) std::min ((int) red.size() - 1, f + (L + frame - 1) / frame)]);
    }
    return 0;
}
