// Spectrum of a 1 kHz sine at -6 dBFS, input +12 dB, for each curve (kind spec_<curve>: freq_hz, dBFS),
// and the spectrum of a 15 kHz sine (Hard, +12) for each oversampling mode (kind alias_os<0|2|4|8>: freq_hz, dBFS).
// Output CSV: kind,x,y
#include "../DSP/ZeroClipEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::zcl;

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
    const char* names[] = { "hard", "cubic", "tanh", "alg" };
    for (int s = 0; s < 4; ++s)
    {
        Params p; p.inputDb = 12.0; p.shape = (Shape) s;
        const auto y = render (p, -6.0, 96000);
        for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spec_%s,%.0f,%.3f\n", names[s], f, level (y, f));
    }
    for (int q = 0; q < 4; ++q)
    {
        Params p; p.inputDb = 12.0; p.oversampling = q;
        const auto y = render (p, -6.0, 96000, 15000.0);
        for (double f = 100.0; f <= 23900.0; f += 100.0) std::printf ("alias_os%d,%.0f,%.3f\n", q == 0 ? 0 : 1 << q, f, level (y, f));
    }
    return 0;
}
