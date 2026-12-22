// Renders a test signal (pad at -20 dBFS with 1 s of -4 dBFS sustained chord, then drum-like hits) through
// the compressor with automatic release 0 % and 100 %, writing the gain reduction every 5 ms (CSV).
#include "../DSP/TransparentCompEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::tcomp;
    const double fs = 48000.0;
    const int n = (int) (fs * 4), hop = 240;
    std::vector<float> src ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        double a = 0.1 * std::sin (twoPi * 220.0 * t);
        if (t >= 0.5 && t < 1.5) a = 0.63 * (0.6 * std::sin (twoPi * 220.0 * t) + 0.4 * std::sin (twoPi * 330.0 * t));
        const double ph = std::fmod (t - 2.0, 0.25);
        if (t >= 2.0 && ph < 0.03) a += 0.6 * std::sin (twoPi * 120.0 * t) * std::exp (-ph * 120.0);
        src[(size_t) i] = (float) a;
    }
    std::vector<std::vector<float>> gr (2);
    for (int k = 0; k < 2; ++k)
    {
        Engine e; e.prepare (fs, hop, 2);
        Params p; p.thresholdDb = -24.0; p.ratio = 3.0; p.kneeDb = 6.0; p.attackMs = 5.0; p.releaseMs = 80.0; p.autoRelease = k;
        e.snapParams (p);
        std::vector<float> l = src, r = src;
        for (int pos = 0; pos + hop <= n; pos += hop)
        {
            float* ch[2] = { l.data() + pos, r.data() + pos };
            e.process (ch, hop);
            gr[(size_t) k].push_back (e.meters.gainReductionDb.load());
        }
    }
    std::printf ("time_s,gr_auto0_db,gr_auto100_db\n");
    for (size_t i = 0; i < gr[0].size(); ++i) std::printf ("%.3f,%.2f,%.2f\n", (double) (i + 1) * hop / fs, gr[0][i], gr[1][i]);
    return 0;
}
