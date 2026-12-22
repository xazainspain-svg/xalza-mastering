// Render (measured through the engine, 48 kHz, latency removed):
//  release_memory.csv: t_ms, gain dB after 0 dBFS bursts of 0.1 s / 1 s / 8 s drop to -60 dBFS (threshold -40, ratio 10, release 200 ms)
//  static_curves.csv : in_db, output dB (DC) for ratio 1.5 / 3 / 10 (threshold -24, knee 10 dB)
#include "../DSP/TubeOptoCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::tub;

static std::vector<double> run (const Params& p, const std::vector<double>& x)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    const int L = e.latency();
    std::vector<float> l (x.size() + (size_t) L, 0.0f), r;
    for (size_t i = 0; i < x.size(); ++i) l[i] = (float) x[i];
    r = l;
    for (size_t s = 0; s < l.size(); s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min<size_t> (512, l.size() - s)); }
    std::vector<double> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = l[i + (size_t) L];
    return y;
}

int main()
{
    std::vector<std::vector<double>> tr;
    for (size_t b : { (size_t) 4800, (size_t) 48000, (size_t) 8 * 48000 })
    {
        std::vector<double> x (b + 5 * 48000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = i < b ? 1.0 : 0.001;
        Params p; p.thresholdDb = -40.0; p.ratio = 10.0; p.attackMs = 5.0; p.releaseMs = 200.0;
        const auto y = run (p, x);
        std::vector<double> g;
        for (size_t i = b; i < x.size(); ++i) g.push_back (gainToDb (std::abs (y[i]) / 0.001));
        tr.push_back (g);
    }
    FILE* o = std::fopen ("release_memory.csv", "w");
    std::fprintf (o, "t_ms,burst_0s1,burst_1s,burst_8s\n");
    for (size_t i = 0; i < 5 * 48000; i += 48) std::fprintf (o, "%.1f,%.4f,%.4f,%.4f\n", (double) i / 48.0, tr[0][i], tr[1][i], tr[2][i]);
    std::fclose (o);
    o = std::fopen ("static_curves.csv", "w");
    std::fprintf (o, "in_db,ratio1_5,ratio3,ratio10\n");
    for (double in = -48.0; in <= 0.01; in += 1.0)
    {
        std::vector<double> x (2 * 48000, dbToGain (in));
        double v[3]; int k = 0;
        for (double ra : { 1.5, 3.0, 10.0 }) { Params p; p.thresholdDb = -24.0; p.ratio = ra; v[k++] = gainToDb (run (p, x).back()); }
        std::fprintf (o, "%.1f,%.4f,%.4f,%.4f\n", in, v[0], v[1], v[2]);
    }
    std::fclose (o);
    std::printf ("wrote release_memory.csv, static_curves.csv\n");
    return 0;
}
