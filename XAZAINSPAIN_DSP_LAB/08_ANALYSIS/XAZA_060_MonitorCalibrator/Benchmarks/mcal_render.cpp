// Example: a synthetic room (+8 dB at 80 Hz Q 2, -5 dB at 3 kHz Q 1.5), its correction (1/6 octave, max boost 6,
// safe gain off) and the corrected response, 20 Hz - 20 kHz at 1/12 octave.
// Output CSV: kind,hz,db (kinds measured, correction, corrected)
#include "../DSP/MonitorCalibratorEngine.h"
#include <complex>
#include <cstdio>
#include <vector>

using namespace xaza::mcal;

static double bellDb (double f, double f0, double gainDb, double q)
{
    const double r = f / f0, a = std::pow (10.0, gainDb / 40.0);
    const double num = std::pow (1 - r * r, 2) + std::pow (r * a / q, 2), den = std::pow (1 - r * r, 2) + std::pow (r / (a * q), 2);
    return 10.0 * std::log10 (num / den);
}

int main()
{
    const double fs = 48000.0;
    std::vector<Point> m;
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 24.0)) m.push_back ({ f, bellDb (f, 80.0, 8.0, 2.0) + bellDb (f, 3000.0, -5.0, 1.5) });
    Params p; p.safeGain = false;
    Engine e; e.prepare (fs, 512, 2); e.setMeasurement (m); e.snapParams (p); e.applyMeasurementNow();
    std::printf ("kind,hz,db\n");
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 12.0))
    {
        std::complex<double> a {};
        const auto& h = e.kernel();
        for (size_t i = 0; i < h.size(); ++i) a += h[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
        const double c = gainToDb (std::abs (a));
        std::printf ("measured,%.1f,%.3f\ncorrection,%.1f,%.3f\ncorrected,%.1f,%.3f\n", f, measuredAt (m, f), f, c, f, measuredAt (m, f) + c);
    }
    return 0;
}
