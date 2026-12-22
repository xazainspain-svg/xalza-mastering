// Render (measured through the engine, 48 kHz, DC levels):
//  static_curves.csv: in_db, output dB for Compress and Limit (Peak Reduction 50 %)
//  release_memory.csv: t_ms, gain dB after a 50 ms and after an 8 s burst at 0 dBFS (Peak Reduction 50 %, Compress)
#include "../DSP/OptoCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::opto;

static std::vector<double> recovery (double burstS)
{
    Engine e; e.prepare (48000.0, 512, 2); Params p; p.peakReduction = 50.0; e.snapParams (p);
    const int nb = (int) (burstS * 48000.0), na = 6 * 48000;
    std::vector<double> g;
    for (int i = 0; i < nb + na; ++i)
    {
        const double inDb = i < nb ? 0.0 : -60.0;
        float l = (float) dbToGain (inDb), r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
        if (i >= nb - 1) g.push_back (gainToDb (std::abs ((double) l)) - inDb);
    }
    return g;
}

int main()
{
    FILE* o = std::fopen ("static_curves.csv", "w");
    std::fprintf (o, "in_db,compress,limit\n");
    for (double in = -48.0; in <= 0.01; in += 0.5)
    {
        std::fprintf (o, "%.1f", in);
        for (Mode m : { Mode::Compress, Mode::Limit })
        {
            Engine e; e.prepare (48000.0, 512, 2); Params p; p.peakReduction = 50.0; p.mode = m; e.snapParams (p);
            std::vector<float> l (480000, (float) dbToGain (in)), r = l; float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
            std::fprintf (o, ",%.4f", gainToDb (std::abs ((double) l.back())));
        }
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    const auto s = recovery (0.05), l = recovery (8.0);
    o = std::fopen ("release_memory.csv", "w");
    std::fprintf (o, "t_ms,after_50ms,after_8s\n");
    for (size_t i = 0; i < s.size() && i < l.size(); i += 48) std::fprintf (o, "%.0f,%.4f,%.4f\n", (double) i / 48.0, s[i], l[i]);
    std::fclose (o);
    std::printf ("wrote static_curves.csv, release_memory.csv\n");
    return 0;
}
