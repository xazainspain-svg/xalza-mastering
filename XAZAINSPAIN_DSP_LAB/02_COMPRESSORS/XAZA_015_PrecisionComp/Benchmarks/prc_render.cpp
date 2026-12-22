// Render (measured through the engine, 48 kHz, latency removed):
//  lookahead_step.csv: t_ms, output dBFS around a -40 -> 0 dBFS step (threshold -30, 20:1, attack 1 ms), lookahead 0 / 2 / 5 / 10 ms
//  style_release.csv : t_ms, gain dB after 1 s at 0 dBFS drops to -60 dBFS (threshold -36, 10:1, release 200 ms), six styles
#include "../DSP/PrecisionCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::prc;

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
    std::vector<double> step (14400);
    for (size_t i = 0; i < step.size(); ++i) step[i] = i < 9600 ? 0.01 : 1.0;
    std::vector<std::vector<double>> la;
    for (double ms : { 0.0, 2.0, 5.0, 10.0 }) { Params p; p.thresholdDb = -30.0; p.ratio = 20.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0; p.lookaheadMs = ms; la.push_back (run (p, step)); }
    FILE* o = std::fopen ("lookahead_step.csv", "w");
    std::fprintf (o, "t_ms,la0,la2,la5,la10\n");
    for (size_t i = 9000; i < 10800; i += 4) std::fprintf (o, "%.3f,%.4f,%.4f,%.4f,%.4f\n", ((double) i - 9600.0) / 48.0, gainToDb (std::abs (la[0][i]), -120.0), gainToDb (std::abs (la[1][i]), -120.0), gainToDb (std::abs (la[2][i]), -120.0), gainToDb (std::abs (la[3][i]), -120.0));
    std::fclose (o);
    std::vector<double> burst (3 * 48000);
    for (size_t i = 0; i < burst.size(); ++i) burst[i] = i < 48000 ? 1.0 : 0.001;
    std::vector<std::vector<double>> st;
    for (int s = 0; s < 6; ++s) { Params p; p.style = (Style) s; p.thresholdDb = -36.0; p.ratio = 10.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0; st.push_back (run (p, burst)); }
    o = std::fopen ("style_release.csv", "w");
    std::fprintf (o, "t_ms,clean,bus,vocal,bass,punch,opto\n");
    for (size_t i = 47520; i < 48000 + 96000; i += 48)
    {
        std::fprintf (o, "%.2f", ((double) i - 48000.0) / 48.0);
        for (int s = 0; s < 6; ++s) std::fprintf (o, ",%.4f", gainToDb (std::abs (st[(size_t) s][i]) / burst[i]));
        std::fprintf (o, "\n");
    }
    std::fclose (o);
    std::printf ("wrote lookahead_step.csv, style_release.csv\n");
    return 0;
}
