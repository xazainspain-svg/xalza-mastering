// Spectrum of a 1 kHz sine at -6 dBFS, drive +12 dB, for morph 0 / 50 / 100 % (kind spec_m<morph>: freq_hz, dBFS),
// and harmonic levels H3..H9 against morph (kind h<n>: morph %, dBc).
// Output CSV: kind,x,y
#include "../DSP/MorphClipEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::mph;

static std::vector<float> render (const Params& p, double dbfs, size_t n, double hz = 1000.0)
{
    const double fs = 48000.0, a = dbToGain (dbfs);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) (a * std::sin (twoPi * hz * (double) i / fs));
    for (size_t s = 0; s < n; s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) 512, n - s)); }
    return l;
}

static double level (const std::vector<float>& y, double f)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> acc {}; double wsum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        acc += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / 48000.0 * (double) (s0 + i)); wsum += w;
    }
    return gainToDb (std::max (2.0 * std::abs (acc) / wsum, 1.0e-12));
}

int main()
{
    std::printf ("kind,x,y\n");
    for (int m : { 0, 50, 100 })
    {
        Params p; p.driveDb = 12.0; p.morph = m / 100.0;
        const auto y = render (p, -6.0, 96000);
        for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spec_m%d,%.0f,%.3f\n", m, f, level (y, f));
    }
    for (int m = 0; m <= 100; m += 10)
    {
        Params p; p.driveDb = 12.0; p.morph = m / 100.0;
        const auto y = render (p, -6.0, 48000);
        for (int h : { 3, 5, 7, 9 }) std::printf ("h%d,%d,%.3f\n", h, m, level (y, 1000.0 * h) - level (y, 1000.0));
    }
    return 0;
}
