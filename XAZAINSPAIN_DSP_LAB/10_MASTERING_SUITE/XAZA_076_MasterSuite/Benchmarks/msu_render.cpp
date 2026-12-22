// Output loudness and true peak against the limiter input (default chain, pink-ish noise at -18 dBFS RMS, 20 s each).
// Output CSV: limiter_input_db,short_term_lufs,integrated_lufs,true_peak_dbtp,limiter_gr_db
#include "../DSP/MasterSuiteEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::msu;

int main()
{
    const double fs = 48000.0; const int n = (int) (20 * fs), block = 512;
    std::printf ("limiter_input_db,short_term_lufs,integrated_lufs,true_peak_dbtp,limiter_gr_db\n");
    for (int in = 0; in <= 18; in += 3)
    {
        Params p; p.limit.inputDb = in;
        Engine e; e.prepare (fs, 2); e.snapParams (p);
        unsigned long long seed = 7; double lp = 0;
        auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
        std::vector<float> l ((size_t) block), r ((size_t) block);
        float gr = 0;
        for (int s = 0; s < n; s += block)
        {
            for (int i = 0; i < block; ++i) { lp = 0.9 * lp + 0.1 * u(); const float v = (float) (lp * 2.2); l[(size_t) i] = v; r[(size_t) i] = 0.9f * v; }
            float* ch[2] = { l.data(), r.data() }; e.process (ch, block);
            gr = std::min (gr, e.meters.limGrDb.load());
        }
        auto& rd = e.loudness.readings;
        std::printf ("%d,%.2f,%.2f,%.3f,%.2f\n", in, rd.shortTerm.load(), rd.integrated.load(), rd.truePeakDb.load(), gr);
    }
    return 0;
}
