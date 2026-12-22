// Render (measured through the engine, 48 kHz, latency removed):
//  stage1_recovery.csv: t_ms, gain dB after a burst at -6 dBFS (stage 1 only, threshold -30) of 50 ms / 1 s / 8 s drops to -60 dBFS
//  series_curve.csv   : in_db, output dB (DC) for stage 1 only, stage 2 only (ratio 4, threshold -14) and both (default thresholds)
#include "../DSP/DualStageCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::dst;

static std::vector<double> run (const Params& p, const std::vector<double>& x)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    const int L = e.latency();
    std::vector<double> y (x.size(), 0.0);
    std::vector<float> l (x.size() + (size_t) L, 0.0f), r;
    for (size_t i = 0; i < x.size(); ++i) l[i] = (float) x[i];
    r = l;
    for (size_t s = 0; s < l.size(); s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min<size_t> (512, l.size() - s)); }
    for (size_t i = 0; i < x.size(); ++i) y[i] = l[i + (size_t) L];
    return y;
}

int main()
{
    std::vector<std::vector<double>> tr;
    const size_t bursts[] = { 2400, 48000, 8 * 48000 };
    for (size_t b : bursts)
    {
        std::vector<double> x (b + 4 * 48000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = i < b ? 0.5 : 0.001;
        Params p; p.stage2On = false; p.stage1ThresholdDb = -30.0;
        const auto y = run (p, x);
        std::vector<double> g;
        for (size_t i = b; i < x.size(); ++i) g.push_back (gainToDb (std::abs (y[i]) / 0.001));
        tr.push_back (g);
    }
    FILE* o = std::fopen ("stage1_recovery.csv", "w");
    std::fprintf (o, "t_ms,burst_50ms,burst_1s,burst_8s\n");
    for (size_t i = 0; i < 4 * 48000; i += 48) std::fprintf (o, "%.1f,%.4f,%.4f,%.4f\n", (double) i / 48.0, tr[0][i], tr[1][i], tr[2][i]);
    std::fclose (o);
    o = std::fopen ("series_curve.csv", "w");
    std::fprintf (o, "in_db,stage1,stage2,both\n");
    for (double in = -48.0; in <= 0.01; in += 1.0)
    {
        std::vector<double> x (3 * 48000, dbToGain (in));
        Params a; a.stage2On = false;
        Params b; b.stage1On = false; b.stage2RatioIndex = 4;
        Params c; c.stage2RatioIndex = 4;
        std::fprintf (o, "%.1f,%.4f,%.4f,%.4f\n", in, gainToDb (run (a, x).back()), gainToDb (run (b, x).back()), gainToDb (run (c, x).back()));
    }
    std::fclose (o);
    std::printf ("wrote stage1_recovery.csv, series_curve.csv\n");
    return 0;
}
