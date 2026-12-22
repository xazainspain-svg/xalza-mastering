// Render (measured through the engine, 48 kHz):
//  static_curves.csv: in_db, output dB (DC) for ratio 3 with knee 0 / 12 / 24 dB (threshold -24 dBFS)
//  release_paths.csv: t_ms, gain dB after a 1 s 0 dBFS burst falls to -60 dBFS (threshold -30, ratio 4, knee 0):
//                     peak path (crest 0, peak release 200 ms) and RMS path (crest 30, RMS release 500 ms)
//  crest_clicks.csv : t_ms, gain dB on a -26 dB RMS sine with a full-scale click every 100 ms, crest 6 / 12 / 24 dB
#include "../DSP/MasterCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::mst;

static double steady (const Params& p, double inDb)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    std::vector<float> l (96000, (float) dbToGain (inDb)), r = l; float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
    return gainToDb (std::abs ((double) l.back()));
}

/** Gain (out / in in dB) sample by sample for a mono signal fed to both channels. */
static std::vector<double> gainTrace (const Params& p, const std::vector<double>& x)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    std::vector<double> g (x.size(), 0.0);
    for (size_t i = 0; i < x.size(); ++i)
    {
        float l = (float) x[i], r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
        g[i] = x[i] != 0.0 ? gainToDb (std::abs ((double) l / x[i])) : 0.0;
    }
    return g;
}

int main()
{
    FILE* o = std::fopen ("static_curves.csv", "w");
    std::fprintf (o, "in_db,knee0,knee12,knee24\n");
    for (double in = -48.0; in <= 0.01; in += 0.5)
    {
        Params a; a.thresholdDb = -24.0; a.ratio = 3.0; a.attackMs = 0.1; a.kneeDb = 0.0;
        Params b = a; b.kneeDb = 12.0;
        Params c = a; c.kneeDb = 24.0;
        std::fprintf (o, "%.1f,%.4f,%.4f,%.4f\n", in, steady (a, in), steady (b, in), steady (c, in));
    }
    std::fclose (o);

    std::vector<double> burst (3 * 48000);
    for (size_t i = 0; i < burst.size(); ++i) burst[i] = i < 48000 ? 1.0 : 0.001;
    Params pk; pk.thresholdDb = -30.0; pk.ratio = 4.0; pk.kneeDb = 0.0; pk.attackMs = 0.1; pk.crestDb = 0.0; pk.peakReleaseMs = 200.0; pk.rmsReleaseMs = 50.0;
    Params rm = pk; rm.crestDb = 30.0; rm.peakReleaseMs = 5.0; rm.rmsReleaseMs = 500.0;
    const auto g1 = gainTrace (pk, burst), g2 = gainTrace (rm, burst);
    o = std::fopen ("release_paths.csv", "w");
    std::fprintf (o, "t_ms,peak_path,rms_path\n");
    for (size_t i = 47520; i < 48000 + 48000; i += 24) std::fprintf (o, "%.2f,%.4f,%.4f\n", ((double) i - 48000.0) / 48.0, g1[i], g2[i]);
    std::fclose (o);

    std::vector<double> s (48000);
    for (size_t i = 0; i < s.size(); ++i) s[i] = 0.071 * std::sin (twoPi * 220.0 * (double) i / 48000.0) + (i % 4800 == 100 ? 0.9 : 0.0);
    std::vector<std::vector<double>> cr;
    for (double c : { 6.0, 12.0, 24.0 }) { Params p; p.crestDb = c; p.peakReleaseMs = 50.0; cr.push_back (gainTrace (p, s)); }
    o = std::fopen ("crest_clicks.csv", "w");
    std::fprintf (o, "t_ms,crest6,crest12,crest24\n");
    // envelope of the gain on the sine (skip the click samples and near-zero crossings: take the gain of the last valid sample)
    std::vector<double> last (3, 0.0);
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (std::abs (s[i]) > 0.01 && i % 4800 != 100) for (size_t k = 0; k < 3; ++k) last[k] = cr[k][i];
        if (i % 24 == 0) std::fprintf (o, "%.2f,%.4f,%.4f,%.4f\n", (double) i / 48.0, last[0], last[1], last[2]);
    }
    std::fclose (o);
    std::printf ("wrote static_curves.csv, release_paths.csv, crest_clicks.csv\n");
    return 0;
}
