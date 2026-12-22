// Render (measured through the engine, 48 kHz):
//  release_modes.csv: t_ms, gain dB after 1 s at 0 dBFS drops to -60 dBFS (threshold -36, ratio 10, release 200 ms), per mode
//  attack_modes.csv : t_ms, gain dB for a step from -40 to 0 dBFS (threshold -30, ratio 10, attack 10 ms), per mode
#include "../DSP/MultimodeCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::mmc;

static std::vector<double> gainTrace (const Params& p, const std::vector<double>& x)
{
    Engine e; e.prepare (48000.0, 512, 2); e.snapParams (p);
    std::vector<double> g (x.size(), 0.0);
    for (size_t i = 0; i < x.size(); ++i) { float l = (float) x[i], r = l; float* ch[2] = { &l, &r }; e.process (ch, 1); g[i] = gainToDb (std::abs ((double) l / x[i])); }
    return g;
}

int main()
{
    std::vector<double> burst (3 * 48000), step (9600);
    for (size_t i = 0; i < burst.size(); ++i) burst[i] = i < 48000 ? 1.0 : 0.001;
    for (size_t i = 0; i < step.size(); ++i) step[i] = i < 2400 ? 0.01 : 1.0;
    std::vector<std::vector<double>> rel, att;
    for (Mode m : { Mode::Clean, Mode::Program, Mode::Smooth })
    {
        Params p; p.mode = m; p.thresholdDb = -36.0; p.ratio = 10.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0;
        rel.push_back (gainTrace (p, burst));
        Params q; q.mode = m; q.thresholdDb = -30.0; q.ratio = 10.0; q.kneeDb = 0.0; q.attackMs = 10.0; q.releaseMs = 200.0;
        att.push_back (gainTrace (q, step));
    }
    FILE* o = std::fopen ("release_modes.csv", "w");
    std::fprintf (o, "t_ms,clean,program,smooth\n");
    for (size_t i = 47520; i < 48000 + 96000; i += 48) std::fprintf (o, "%.2f,%.4f,%.4f,%.4f\n", ((double) i - 48000.0) / 48.0, rel[0][i], rel[1][i], rel[2][i]);
    std::fclose (o);
    o = std::fopen ("attack_modes.csv", "w");
    std::fprintf (o, "t_ms,clean,program,smooth\n");
    for (size_t i = 1920; i < step.size(); i += 12) std::fprintf (o, "%.2f,%.4f,%.4f,%.4f\n", ((double) i - 2400.0) / 48.0, att[0][i], att[1][i], att[2][i]);
    std::fclose (o);
    std::printf ("wrote release_modes.csv, attack_modes.csv\n");
    return 0;
}
