// Render (measured through the engine, 48 kHz):
//  static_curves.csv: in_db, output dB for ratios 2 / 4 / 10 / 20 / Nuke (Input +12 dB, DC levels, Clean)
//  harmonics.csv    : harmonic k, level dBc of H1..H7 for the 2nd and 3rd modes (1 kHz sine at -12 dBFS, ratio 1:1)
#include "../DSP/CharacterCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::chr;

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
    std::fprintf (o, "in_db,r2,r4,r10,r20,nuke\n");
    for (double in = -48.0; in <= 0.01; in += 0.5)
    {
        std::fprintf (o, "%.1f", in);
        for (int idx : { 1, 3, 5, 6, 7 }) { Params p; p.inputDb = 12.0; p.ratioIndex = idx; p.attackMs = 0.05; p.releaseMs = 50.0; std::fprintf (o, ",%.4f", steady (p, in)); }
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    o = std::fopen ("harmonics.csv", "w");
    std::fprintf (o, "k,second,third\n");
    std::vector<std::vector<float>> runs;
    for (Harmonics h : { Harmonics::Second, Harmonics::Third })
    {
        Params p; p.ratioIndex = 0; p.harmonics = h;
        Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
        std::vector<float> l (96000), r (96000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.25 * std::sin (twoPi * 1000.0 * (double) i / 48000.0));
        for (size_t s = 0; s < l.size(); s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min<size_t> (512, l.size() - s)); }
        runs.push_back (l);
    }
    for (int k = 1; k <= 7; ++k)
    {
        std::fprintf (o, "%d", k);
        for (auto& y : runs) std::fprintf (o, ",%.2f", gainToDb (amp (y, 48000, 1000.0 * k) / amp (y, 48000, 1000.0), -200.0));
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    std::printf ("wrote static_curves.csv, harmonics.csv\n");
    return 0;
}
