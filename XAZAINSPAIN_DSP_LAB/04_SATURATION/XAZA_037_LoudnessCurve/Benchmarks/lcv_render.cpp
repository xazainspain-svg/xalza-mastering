// Fundamental gain against input level (1 kHz) for effect 100 % and curve 0 / 50 / 100 % (kind gain_c<curve>),
// and the static curve for those settings (kind curve_c<curve>: x, y).
// Output CSV: kind,x,y
#include "../DSP/LoudnessCurveEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::lcv;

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
    for (int c : { 0, 50, 100 })
    {
        Params p; p.effect = 1.0; p.curve = c / 100.0;
        for (double in = -40.0; in <= 0.01; in += 2.0)
        {
            const auto z = render (p, in, 48000);
            std::printf ("gain_c%d,%.1f,%.3f\n", c, in, level (z, 1000.0) - in);
        }
        for (double x = 0.0; x <= 1.2001; x += 0.01) std::printf ("curve_c%d,%.2f,%.5f\n", c, x, transfer (p, x));
    }
    return 0;
}
