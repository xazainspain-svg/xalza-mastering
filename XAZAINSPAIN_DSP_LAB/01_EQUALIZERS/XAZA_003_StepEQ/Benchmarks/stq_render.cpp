// Mid bell at 1 kHz, Q 1, gains +2 .. +12 dB in 2 dB steps: constant-Q and proportional-Q curves (design = processed, see tests).
// Output CSV: freq_hz,law,gain_db,response_db
#include "../DSP/StepEqEngine.h"
#include <cmath>
#include <cstdio>

int main()
{
    using namespace xaza::stq;
    std::printf ("freq_hz,law,gain_db,response_db\n");
    for (int law = 0; law < 2; ++law)
        for (double g = 2.0; g <= 12.0; g += 2.0)
            for (int i = 0; i <= 300; ++i)
            {
                const double f = 20.0 * std::pow (1000.0, i / 300.0);
                Params p; p.qlaw = (QLaw) law; p.sets[0].midFreq = 7; p.sets[0].midQ = 3; p.sets[0].midGain = g;
                std::printf ("%.2f,%s,%.1f,%.4f\n", f, law == 0 ? "constant" : "proportional", g, responseDb (p, 0, 48000.0, f));
            }
    return 0;
}
