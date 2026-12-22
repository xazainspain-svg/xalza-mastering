// Spectrum of a 1 kHz sine at the reference (drive 0, 0 dBFS) with H2..H5 = -20 / -30 / -40 / -50 dBc,
// and harmonic levels against input level for H2 and H3 alone (-20 dBc at the reference).
// Output CSV: kind,x,y   (spectrum: freq_hz, dBFS; level: input_dbfs, harmonic dBc; curves h2 / h3)
#include "../DSP/HarmonicGeneratorEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::hgn;

static std::vector<float> render (const Params& p, double dbfs, size_t n)
{
    const double fs = 48000.0, a = dbToGain (dbfs);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) (a * std::sin (twoPi * 1000.0 * (double) i / fs));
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
    Params p; p.levelDb = { -20.0, -30.0, -40.0, -50.0 };
    const auto y = render (p, 0.0, 96000);
    for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spectrum,%.0f,%.3f\n", f, level (y, f));
    for (int h = 0; h < 2; ++h)
    {
        Params q; q.levelDb = { offDb, offDb, offDb, offDb }; q.levelDb[(size_t) h] = -20.0;
        for (double in = -40.0; in <= 0.01; in += 2.0)
        {
            const auto z = render (q, in, 48000);
            std::printf ("h%d,%.1f,%.3f\n", h + 2, in, level (z, 1000.0 * (h + 2)) - level (z, 1000.0));
        }
    }
    return 0;
}
