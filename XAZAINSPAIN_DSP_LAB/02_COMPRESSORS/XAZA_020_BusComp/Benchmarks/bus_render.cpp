// Render (measured with DC levels through the engine, 48 kHz):
//  static_curves.csv: in_db, out FF and FB for ratios 2 / 4 / 10 (threshold -20 dBFS)
//  auto_release.csv : t_ms, gain reduction after a 50 ms burst and after a 5 s burst (Auto release, ratio 4, 0 dBFS bursts)
#include "../DSP/BusCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::bus;

static double steady (const Params& p, double inDb)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    std::vector<float> l (96000, (float) dbToGain (inDb)), r = l; float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
    return gainToDb (std::abs ((double) l.back()));
}

int main()
{
    FILE* o = std::fopen ("static_curves.csv", "w");
    std::fprintf (o, "in_db,ff_2,ff_4,ff_10,fb_2,fb_4,fb_10\n");
    for (double in = -40.0; in <= 0.001; in += 1.0)
    {
        std::fprintf (o, "%.1f", in);
        for (Topology t : { Topology::FeedForward, Topology::Feedback })
            for (double r : { 2.0, 4.0, 10.0 }) { Params p; p.thresholdDb = -20.0; p.ratio = r; p.attackMs = 1.0; p.releaseMs = 100.0; p.topology = t; std::fprintf (o, ",%.3f", steady (p, in)); }
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    const double fs = 48000.0;
    std::vector<std::vector<double>> traces;
    for (double burst : { 0.05, 5.0 })
    {
        Params p; p.thresholdDb = -20.0; p.ratio = 4.0; p.attackMs = 3.0; p.releaseMs = 0.0;
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        const int end = (int) (burst * fs);
        std::vector<double> tr;
        for (int i = 0; i < end + (int) (4.0 * fs); ++i)
        {
            const double inDb = i < end ? 0.0 : -40.0;
            float l = (float) dbToGain (inDb), r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
            if (i >= end && (i - end) % 48 == 0) tr.push_back (gainToDb (std::abs ((double) l)) - inDb);
        }
        traces.push_back (tr);
    }
    o = std::fopen ("auto_release.csv", "w");
    std::fprintf (o, "t_ms,gr_after_50ms_db,gr_after_5s_db\n");
    for (size_t i = 0; i < traces[0].size(); ++i) std::fprintf (o, "%.0f,%.3f,%.3f\n", i * 1.0, traces[0][i], traces[1][i]);
    std::fclose (o);
    std::printf ("wrote static_curves.csv, auto_release.csv\n");
    return 0;
}
