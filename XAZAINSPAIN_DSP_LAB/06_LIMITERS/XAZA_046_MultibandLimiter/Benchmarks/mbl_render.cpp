// Small-signal magnitude (kind flat: freq_hz, dB), output level of a 1 kHz sine vs input level with input +12 dB
// and ceiling -1 dBFS (kind io: in_dBFS, out fundamental dBFS), and the spectrum of 40 Hz -6 dBFS + 5 kHz
// -20 dBFS with the low band threshold at -18 dBFS (kind spec_lowlimit: freq_hz, dBFS).
// Output CSV: kind,x,y
#include "../DSP/MultibandLimiterEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::mbl;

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
    Params p;
    for (double f = 20.0; f <= 20000.0; f *= 1.25) std::printf ("flat,%.1f,%.4f\n", f, level (render (p, -40.0, 48000, f), f) + 40.0);
    Params io; io.inputDb = 12.0; io.ceilingDb = -1.0;
    for (double in = -30.0; in <= 0.01; in += 1.0) std::printf ("io,%.1f,%.3f\n", in, level (render (io, in, 48000, 1000.0), 1000.0));
    Params q; q.ceilingDb = 0.0; q.thresholdDb[0] = -18.0; q.releaseMs[0] = 200.0;
    const double fs = 48000.0;
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) { const double t = (double) i / fs; l[i] = r[i] = (float) (0.5 * std::sin (twoPi * 40.0 * t) + 0.1 * std::sin (twoPi * 5000.0 * t)); }
    Engine e; e.prepare (fs, 512, 2); e.snapParams (q);
    for (size_t s = 0; s < l.size(); s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) 512, l.size() - s)); }
    for (double f = 20.0; f <= 23000.0; f *= 1.02) std::printf ("spec_lowlimit,%.1f,%.3f\n", f, level (l, f));
    return 0;
}
