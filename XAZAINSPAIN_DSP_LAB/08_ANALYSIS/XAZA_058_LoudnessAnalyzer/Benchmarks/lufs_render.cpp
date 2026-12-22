// Runs the analyzer over a synthetic programme (pink-ish noise sections at different levels) and prints the
// readings every 100 ms. Output CSV: time_s,momentary,short_term,integrated,lra,true_peak
#include "../DSP/LoudnessAnalyzerEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::lufs;
    const double fs = 48000.0;
    Engine e; e.prepare (fs, 2);
    const double levels[] = { -30, -18, -12, -24, -9, -16 };   // 10 s each
    unsigned long long seed = 7;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double b0 = 0, b1 = 0, b2 = 0;
    std::printf ("time_s,momentary,short_term,integrated,lra,true_peak\n");
    std::vector<float> l (4800), r (4800);
    int step = 0;
    for (double lev : levels)
        for (int k = 0; k < 100; ++k, ++step)
        {
            const double a = dbToGain (lev) * 0.85;   // calibrated so each section reads close to its nominal LUFS
            for (int i = 0; i < 4800; ++i)
            {
                const double w = u();   // crude pink: three one-pole sections
                b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
                const double x = a * (b0 + b1 + b2 + w * 0.1848);
                l[(size_t) i] = (float) x; r[(size_t) i] = (float) (0.9 * x);
            }
            const float* ch[2] = { l.data(), r.data() };
            e.process (ch, 4800);
            const auto& rd = e.readings;
            std::printf ("%.1f,%.2f,%.2f,%.2f,%.2f,%.2f\n", (step + 1) * 0.1, rd.momentary.load(), rd.shortTerm.load(), rd.integrated.load(), rd.range.load(), rd.truePeakDb.load());
        }
    return 0;
}
