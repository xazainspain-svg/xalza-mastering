// Renders (48 kHz, designed sections): low section at 60 Hz with boost 5 / atten 0..10 (boost and
// attenuation together), and the high boost at 10 kHz, knob 6, bandwidth 0 / 5 / 10.
// Output CSV: freq_hz,curve,gain_db
#include "../DSP/ProgramEqEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::pgm;
    const double fs = 48000.0;
    std::printf ("freq_hz,curve,gain_db\n");
    for (double f = 10.0; f <= 20000.0; f *= 1.02)
    {
        for (double a : { 0.0, 2.5, 5.0, 7.5, 10.0 })
        {
            Params p; p.lowFreq = 2; p.lowBoost = 5.0; p.lowAtten = a;
            std::printf ("%.2f,low_b5_a%g,%.4f\n", f, a, responseDb (p, fs, f));
        }
        for (double bw : { 0.0, 5.0, 10.0 })
        {
            Params p; p.highFreq = 4; p.highBoost = 6.0; p.bandwidth = bw;
            std::printf ("%.2f,high_bw%g,%.4f\n", f, bw, responseDb (p, fs, f));
        }
    }
    return 0;
}
