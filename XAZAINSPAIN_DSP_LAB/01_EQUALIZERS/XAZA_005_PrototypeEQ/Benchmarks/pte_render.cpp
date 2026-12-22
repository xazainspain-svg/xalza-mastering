// Renders the four cut prototypes (8th-order / 48 dB/oct low-pass at 1 kHz, 48 kHz) from the
// designed sections: magnitude (dB) and group delay (ms). Output CSV: freq_hz,proto,magnitude_db,group_delay_ms
#include "../DSP/PrototypeEqEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::pte;
    const double fs = 48000.0;
    const char* names[] = { "Butterworth", "Bessel", "Chebyshev", "LinkwitzRiley" };
    std::printf ("freq_hz,proto,magnitude_db,group_delay_ms\n");
    for (int k = 0; k < 4; ++k)
    {
        Band b; b.on = true; b.type = BandType::HighCut; b.freq = 1000.0; b.order = 8; b.proto = (Proto) k;
        for (double f = 20.0; f <= 20000.0; f *= 1.02)
        {
            const double df = 0.25 * f * 0.001;
            double d = std::arg (bandResponse (b, fs, f + df)) - std::arg (bandResponse (b, fs, f - df));
            while (d > pi) d -= twoPi;
            while (d < -pi) d += twoPi;
            std::printf ("%.2f,%s,%.4f,%.5f\n", f, names[k], gainToDb (std::abs (bandResponse (b, fs, f))), -d / (twoPi * 2.0 * df) * 1000.0);
        }
    }
    return 0;
}
