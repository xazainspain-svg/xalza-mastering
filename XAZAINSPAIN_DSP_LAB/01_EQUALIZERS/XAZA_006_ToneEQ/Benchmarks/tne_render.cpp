// Renders the curve styles from the designed sections (48 kHz): a 1-octave bell at 1 kHz for gains
// 1.5 / 3 / 6 / 12 dB (Clean and Broad) and a +6 dB low shelf at 100 Hz (Clean, Broad, Contour).
// Output CSV: freq_hz,curve,gain_db
#include "../DSP/ToneEqEngine.h"
#include <cstdio>
#include <string>

int main()
{
    using namespace xaza::tne;
    const double fs = 48000.0;
    const char* st[] = { "Clean", "Broad", "Contour" };
    std::printf ("freq_hz,curve,gain_db\n");
    for (double f = 20.0; f <= 20000.0; f *= 1.02)
    {
        for (int s = 0; s < 2; ++s)
            for (double g : { 1.5, 3.0, 6.0, 12.0 })
            {
                Band b; b.freq = 1000.0; b.widthOct = 1.0; b.gainDb = g; b.style = (Style) s;
                BiquadCoeffs c; designBand (LowMid, b, fs, c);
                std::printf ("%.2f,bell_%s_%g,%.4f\n", f, st[s], g, gainToDb (std::abs (c.response (f, fs))));
            }
        for (int s = 0; s < 3; ++s)
        {
            Band b; b.shape = Shape::Shelf; b.freq = 100.0; b.gainDb = 6.0; b.style = (Style) s;
            BiquadCoeffs c; designBand (Low, b, fs, c);
            std::printf ("%.2f,shelf_%s,%.4f\n", f, st[s], gainToDb (std::abs (c.response (f, fs))));
        }
    }
    return 0;
}
