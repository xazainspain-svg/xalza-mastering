// Render (measured through the engine, 48 kHz):
//  static_curves.csv: in_db, output dB for ratios 4 / 8 / 12 / 20 / All (Input +12 dB, DC levels, Color off)
//  harmonics.csv    : harmonic k, level dBc of H1..H9 for Color 25 / 50 / 100 % (1 kHz sine at -24 dBFS, below threshold)
#include "../DSP/FetCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::fet;

static double steady (const Params& p, double inDb)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    std::vector<float> l (24000, (float) dbToGain (inDb)), r = l; float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
    return gainToDb (std::abs ((double) l.back()));
}

static double amp (const std::vector<float>& x, size_t from, double hz)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < 48000; ++i) { const double ph = twoPi * hz * (double) i / 48000.0; re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph); }
    return 2.0 * std::sqrt (re * re + im * im) / 48000.0;
}

int main()
{
    FILE* o = std::fopen ("static_curves.csv", "w");
    std::fprintf (o, "in_db,r4,r8,r12,r20,all\n");
    for (double in = -48.0; in <= 0.01; in += 0.5)
    {
        std::fprintf (o, "%.1f", in);
        for (double r : { 4.0, 8.0, 12.0, 20.0, 0.0 }) { Params p; p.inputDb = 12.0; p.ratio = r; p.attackUs = 20.0; p.releaseMs = 50.0; std::fprintf (o, ",%.4f", steady (p, in)); }
        std::fprintf (o, "\n");
    }
    std::fclose (o);

    o = std::fopen ("harmonics.csv", "w");
    std::fprintf (o, "k,color25,color50,color100\n");
    std::vector<std::vector<float>> runs;
    for (double c : { 25.0, 50.0, 100.0 })
    {
        Params p; p.color = c;
        Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
        std::vector<float> l (96000), r (96000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.063 * std::sin (twoPi * 1000.0 * (double) i / 48000.0));
        float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
        runs.push_back (l);
    }
    for (int k = 1; k <= 9; ++k)
    {
        std::fprintf (o, "%d", k);
        for (auto& y : runs) std::fprintf (o, ",%.2f", gainToDb (amp (y, 48000, 1000.0 * k) / amp (y, 48000, 1000.0), -200.0));
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    std::printf ("wrote static_curves.csv, harmonics.csv\n");
    return 0;
}
