// Prints the magnitude response used for documentation plots:
//   eq_response <type 0..6> <freq> <gainDb> <q> <slope 0..7> <sampleRate>
// CSV: hz, xaza_db (matched, as processed), analog_db (same band at 48 x fs), bilinear_db (RBJ cookbook)
#include "../DSP/PrecisionEqEngine.h"
#include <cstdio>
#include <cstdlib>

using namespace xaza::eq;

int main (int argc, char** argv)
{
    if (argc < 7) { std::fprintf (stderr, "usage: eq_response type freq gainDb q slope fs\n"); return 2; }
    Params p;
    auto& b = p.bands[0];
    b.on = true; b.type = (BandType) std::atoi (argv[1]); b.freq = std::atof (argv[2]); b.gainDb = std::atof (argv[3]);
    b.q = std::atof (argv[4]); b.slope = std::atoi (argv[5]);
    const double fs = std::atof (argv[6]);
    std::printf ("hz,xaza_db,analog_db,bilinear_db\n");
    for (double f = 10.0; f < 0.4999 * fs; f *= 1.01)
    {
        double bil = 0.0;
        using xaza::dsp::FilterType;
        switch (b.type)
        {
            case BandType::Bell:      bil = designBiquad (FilterType::Bell, fs, b.freq, b.q, b.gainDb).magnitudeDb (f, fs); break;
            case BandType::LowShelf:  bil = designBiquad (FilterType::LowShelf, fs, b.freq, b.q, b.gainDb).magnitudeDb (f, fs); break;
            case BandType::HighShelf: bil = designBiquad (FilterType::HighShelf, fs, b.freq, b.q, b.gainDb).magnitudeDb (f, fs); break;
            default: bil = std::nan (""); break;
        }
        std::printf ("%.3f,%.5f,%.5f,%.5f\n", f, responseDb (p, fs, f), responseDb (p, 48.0 * fs, f), bil);
    }
    return 0;
}
