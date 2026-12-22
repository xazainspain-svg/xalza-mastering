// Spectrum of a 1 kHz sine at -12 dBFS through a 1 kHz band (+12 dB, drive +18) for each mode
// (kind spec_<mode>: freq_hz, dBFS), and the small-signal response of the default band set
// (kind resp: freq_hz, dB), measured at -80 dBFS (kind resp_meas).
// Output CSV: kind,x,y
#include "../DSP/BandEnhancerEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::bde;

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
    const char* names[] = { "clean", "soft", "warm", "rectify" };
    for (int m = 0; m < 4; ++m)
    {
        Params p; p.gainDb.fill (0.0); p.gainDb[2] = 12.0; p.freqHz[2] = 1000.0; p.driveDb = 18.0; p.mode = (Mode) m;
        const auto y = render (p, -12.0, 96000);
        for (double f = 250.0; f <= 23750.0; f += 250.0) std::printf ("spec_%s,%.0f,%.3f\n", names[m], f, level (y, f));
    }
    Params p; p.gainDb = { 6, -3, 4, 8, 10 }; p.width = 1.5;
    for (double f = 20.0; f <= 24000.0; f *= 1.05) std::printf ("resp,%.2f,%.4f\n", f, smallSignalDb (p, 48000.0, f));
    for (double f : { 50.0, 100.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0, 16000.0 })
        std::printf ("resp_meas,%.0f,%.4f\n", f, level (render (p, -80.0, 48000, f), f) + 80.0);
    return 0;
}
