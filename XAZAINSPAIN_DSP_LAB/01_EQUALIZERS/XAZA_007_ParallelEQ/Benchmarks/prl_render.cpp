// Renders (48 kHz, designed filters): two +6 dB bells (800 Hz and 1.6 kHz, Q 1) in the parallel
// network vs the same bells in series, and a +6 dB low shelf at 100 Hz for Q 0.5 / 0.7 / 1.2 / 2.
// Output CSV: freq_hz,curve,gain_db
#include "../DSP/ParallelEqEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::prl;
    const double fs = 48000.0;
    Params two;
    for (auto& b : two.bands) b.gainDb = 0.0;
    two.bands[1].gainDb = 6.0; two.bands[1].freq = 800.0; two.bands[1].q = 1.0;
    two.bands[2].gainDb = 6.0; two.bands[2].freq = 1600.0; two.bands[2].q = 1.0;
    std::printf ("freq_hz,curve,gain_db\n");
    for (double f = 10.0; f <= 20000.0; f *= 1.02)
    {
        std::printf ("%.2f,parallel,%.4f\n", f, responseDb (two, fs, f));
        std::printf ("%.2f,series,%.4f\n", f, gainToDb (std::abs (response (two, fs, f, 1, false))) + gainToDb (std::abs (response (two, fs, f, 2, false))));
        for (double q : { 0.5, 0.7, 1.2, 2.0 })
        {
            Params s; for (auto& b : s.bands) b.gainDb = 0.0;
            s.bands[0].type = BandType::LowShelf; s.bands[0].gainDb = 6.0; s.bands[0].freq = 100.0; s.bands[0].q = q;
            std::printf ("%.2f,shelf_q%g,%.4f\n", f, q, responseDb (s, fs, f));
        }
    }
    return 0;
}
