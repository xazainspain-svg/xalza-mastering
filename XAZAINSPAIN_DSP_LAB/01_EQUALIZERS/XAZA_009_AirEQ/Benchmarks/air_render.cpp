// Renders: Air +10 dB at each frequency (48 kHz design) with the analog prototype, the Air 40 kHz
// shelf at 44.1 / 96 kHz, a bilinear (RBJ, S = 1) shelf at 20 kHz for comparison, and each bell at +/-6 dB.
// Output CSV: freq_hz,curve,gain_db
#include "../DSP/AirEqEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::air;
    using namespace xaza::dsp;
    std::printf ("freq_hz,curve,gain_db\n");
    const auto rbj = designBiquad (FilterType::HighShelf, 48000.0, 20000.0, 0.707, 10.0);
    for (double f = 10.0; f <= 23900.0; f *= 1.02)
    {
        for (int k = 0; k < (int) airFreqs.size(); ++k)
        {
            Params p; p.airFreq = k; p.airDb = 10.0;
            if (f <= 23900.0) std::printf ("%.2f,air%g_48k,%.4f\n", f, airFreqs[(size_t) k], responseDb (p, 48000.0, f));
            std::printf ("%.2f,air%g_analog,%.4f\n", f, airFreqs[(size_t) k], airPrototype (10.0).magnitudeDb (f / airFreqs[(size_t) k]));
        }
        Params p; p.airFreq = 5; p.airDb = 10.0;
        if (f < 22050.0) std::printf ("%.2f,air40000_44k1,%.4f\n", f, responseDb (p, 44100.0, f));
        std::printf ("%.2f,air40000_96k,%.4f\n", f, responseDb (p, 96000.0, f));
        std::printf ("%.2f,rbj20000_48k,%.4f\n", f, rbj.magnitudeDb (f, 48000.0));
        for (int b = 0; b < numBells; ++b)
            for (double g : { -6.0, 6.0 })
            {
                Params q; q.gainDb[(size_t) b] = g;
                std::printf ("%.2f,bell%g_%+g,%.4f\n", f, bellFreqs[(size_t) b], g, responseDb (q, 48000.0, f));
            }
    }
    return 0;
}
