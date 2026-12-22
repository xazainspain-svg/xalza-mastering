// Per-channel coloration and correlation of mono white noise, Amount 50 % and 100 %, Haas (12 ms) and Diffuse,
// Low Cut 300 Hz, High Cut 16 kHz. Left-channel level relative to the input per 1/3 octave (FFT of 2^16 samples,
// Hann, average of 4 segments). The mono sum is unchanged by construction; this shows what one channel alone does.
// Output CSV: band_hz,haas50_db,haas100_db,diffuse50_db,diffuse100_db
#include "../DSP/StereoWidenerEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::wide;

static std::vector<double> bands (const std::vector<float>& x, int from, int M, int segs, const std::vector<double>& centres, double fs)
{
    Fft t; t.prepare (M); const auto w = window::hann (M, true);
    std::vector<double> buf ((size_t) M), pw ((size_t) M / 2 + 1, 0.0); std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    for (int s = 0; s < segs; ++s)
    {
        for (int i = 0; i < M; ++i) buf[(size_t) i] = x[(size_t) (from + s * M + i)] * w[(size_t) i];
        t.forwardReal (buf.data(), X.data());
        for (int k = 0; k <= M / 2; ++k) pw[(size_t) k] += std::norm (X[(size_t) k]);
    }
    std::vector<double> o;
    for (double c : centres) { double s = 0; for (int k = (int) std::ceil (c * std::exp2 (-1.0 / 6.0) * M / fs); k < c * std::exp2 (1.0 / 6.0) * M / fs && k <= M / 2; ++k) s += pw[(size_t) k]; o.push_back (s); }
    return o;
}

int main()
{
    const double fs = 48000.0; const int M = 1 << 16, segs = 4, n = (int) fs + M * segs;
    std::vector<double> centres; for (double c = 25.0; c < 20000.0; c *= std::exp2 (1.0 / 3.0)) centres.push_back (c);
    unsigned long long seed = 11;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    std::vector<float> in ((size_t) n); for (auto& v : in) v = (float) (0.3 * (u() + u()));
    const auto ref = bands (in, (int) fs, M, segs, centres, fs);
    std::vector<std::vector<double>> cols;
    for (int m = 0; m < 2; ++m)
        for (double a : { 0.5, 1.0 })
        {
            Params p; p.mode = (Mode) m; p.amount = a;
            std::vector<float> l = in, r = in;
            Engine e; e.prepare (fs, 2); e.snapParams (p);
            for (int pos = 0; pos < n; pos += 512) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (512, n - pos)); }
            const auto b = bands (l, (int) fs, M, segs, centres, fs);
            std::vector<double> d; for (size_t k = 0; k < b.size(); ++k) d.push_back (10.0 * std::log10 (b[k] / ref[k]));
            cols.push_back (d);
        }
    std::printf ("band_hz,haas50_db,haas100_db,diffuse50_db,diffuse100_db\n");
    for (size_t k = 0; k < centres.size(); ++k) std::printf ("%.1f,%.2f,%.2f,%.2f,%.2f\n", centres[k], cols[0][k], cols[1][k], cols[2][k], cols[3][k]);
    return 0;
}
