// Spectrum of a 1 kHz sine at -6 dBFS, input +12 dB, for knee 0 / 50 / 100 % (kind spec_k<knee>: freq_hz, dBFS),
// and H3 against input level (input 0 dB, ceiling 0) for the same knees (kind h3_k<knee>: input dBFS, dBc).
// Output CSV: kind,x,y
#include "../DSP/KneeClipEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::knc;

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
    for (int kn : { 0, 50, 100 })
    {
        Params p; p.inputDb = 12.0; p.knee = kn / 100.0;
        const auto y = render (p, -6.0, 96000);
        for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spec_k%d,%.0f,%.3f\n", kn, f, level (y, f));
        Params q; q.knee = kn / 100.0;
        for (double in = -12.0; in <= 6.01; in += 0.5)
        {
            const auto z = render (q, in, 48000);
            std::printf ("h3_k%d,%.1f,%.3f\n", kn, in, level (z, 3000.0) - level (z, 1000.0));
        }
    }
    return 0;
}
