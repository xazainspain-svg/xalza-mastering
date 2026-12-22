// Tilted noise + resonances at 300 Hz, 1.2 kHz, 2.5 kHz and 6 kHz (-20, -22, -20, -24 dBFS). Default settings, depth 12 dB.
// Prints the 1/12-octave spectrum (last 2 s) of input and output. Output CSV: freq_hz,input_db,output_db
#include "../DSP/ResonanceSuppressorEngine.h"
#include <cstdio>
#include <vector>
#include <algorithm>

int main()
{
    using namespace xaza::reso;
    const double fs = 48000.0; const int n = (int) (4.0 * fs);
    std::vector<float> l ((size_t) n), r;
    unsigned long long seed = 7;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double y = 0;
    const double f[4] = { 300.0, 1200.0, 2500.0, 6000.0 }, a[4] = { -20.0, -22.0, -20.0, -24.0 };
    for (int i = 0; i < n; ++i)
    {
        y = 0.6 * y + (u() + u() + u() + u());
        double v = 0.05 * y;
        for (int k = 0; k < 4; ++k) v += dbToGain (a[k]) * std::sin (twoPi * f[k] * i / fs);
        l[(size_t) i] = (float) v;
    }
    r = l; const auto in = l;
    Engine e; e.prepare (fs, 2); Params p; p.depthDb = 12.0; e.snapParams (p);
    for (int pos = 0; pos < n; pos += 480) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (480, n - pos)); }
    const int N = e.latency();
    auto tone = [&] (const std::vector<float>& x, double fr, int off) {
        double re = 0, im = 0; for (int i = n / 2; i < n; ++i) { const double v = x[(size_t) (i - off)]; re += v * std::cos (twoPi * fr * i / fs); im += v * std::sin (twoPi * fr * i / fs); }
        return gainToDb (2.0 * std::sqrt (re * re + im * im) / (n / 2), -240.0); };
    std::printf ("freq_hz,input_db,output_db\n");
    std::vector<double> grid; for (double fr = 50.0; fr < 18000.0; fr *= std::pow (2.0, 1.0 / 24.0)) grid.push_back (fr);
    for (double fr : f) grid.push_back (fr);
    std::sort (grid.begin(), grid.end());
    for (double fr : grid) std::printf ("%.2f,%.3f,%.3f\n", fr, tone (in, fr, N), tone (l, fr, 0));
    return 0;
}
