// Spectrum of a 1 kHz sine at -6 dBFS with even +12 dB (mix 50 %) and odd +6 dB (mix 50 %),
// and H2 / H3 against input level for that setting.
// Output CSV: kind,x,y   (spectrum: freq_hz, dBFS; h2 / h3: input_dbfs, harmonic dBc)
#include "../DSP/TwinDriveEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::twd;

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
    Params p; p.evenDb = 12.0; p.oddDb = 6.0; p.evenMix = 0.5; p.oddMix = 0.5;
    const auto y = render (p, -6.0, 96000);
    for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spectrum,%.0f,%.3f\n", f, level (y, f));
    for (double in = -40.0; in <= 0.01; in += 2.0)
    {
        const auto z = render (p, in, 48000);
        for (int h = 2; h <= 3; ++h) std::printf ("h%d,%.1f,%.3f\n", h, in, level (z, 1000.0 * h) - level (z, 1000.0));
    }
    return 0;
}
