// Output level of a 1 kHz sine vs input level with input +12 dB and ceiling -1 dBFS (kind io: in_dBFS, out dBFS),
// and H3 of a limited 50 Hz tone (-6 dBFS, +12 dB into -1, release 30 ms) vs Spectral, adaptive release 0 and 1
// (kinds h3_adapt0 / h3_adapt1: spectral_%, dBc).
// Output CSV: kind,x,y
#include "../DSP/BandMaximizerEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::bmx;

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
    Params io; io.inputDb = 12.0; io.ceilingDb = -1.0;
    for (double in = -30.0; in <= 0.01; in += 1.0) std::printf ("io,%.1f,%.3f\n", in, level (render (io, in, 48000, 1000.0), 1000.0));
    for (int ad = 0; ad < 2; ++ad)
        for (double sp = 0.0; sp <= 1.001; sp += 0.1)
        {
            Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.releaseMs = 30.0; p.spectral = sp; p.adaptive = ad;
            const auto y = render (p, -6.0, 96000, 50.0);
            std::printf ("h3_adapt%d,%.0f,%.2f\n", ad, sp * 100.0, level (y, 150.0) - level (y, 50.0));
        }
    return 0;
}
