// Renders the demo signal (bass + transients + noise, +12 dB into a -1 dBTP ceiling) and writes a CSV with
// 5 ms frames: time_s, input_peak_db, output_true_peak_db, gain_reduction_db (for Documentation/limiting_demo.png).
#include "../DSP/TruePeakLimiterEngine.h"
#include <cstdio>
#include <random>

int main (int argc, char** argv)
{
    using namespace xaza::tpl;
    const double fs = 48000.0;
    const int n = (int) (fs * 4), hop = 240;
    std::vector<float> l ((size_t) n), r ((size_t) n);
    std::mt19937 rng (13);
    std::normal_distribution<double> g;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs, ph = std::fmod (t, 0.5);
        const double a = 0.6 * std::sin (twoPi * 55.0 * t) + (ph < 0.03 ? 0.8 * std::sin (twoPi * 3000.0 * t) * std::exp (-ph * 80.0) : 0.0) + 0.2 * g (rng);
        l[(size_t) i] = (float) (0.5 * a); r[(size_t) i] = (float) (0.5 * (0.9 * a + 0.05 * g (rng)));
    }
    Engine e; e.prepare (fs, hop, 2);
    Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.releaseMs = argc > 1 ? std::atof (argv[1]) : 80.0; p.adaptive = 0.5;
    e.snapParams (p);
    std::printf ("time_s,input_peak_db,output_true_peak_db,gain_reduction_db\n");
    for (int pos = 0; pos + hop <= n; pos += hop)
    {
        float* ch[2] = { l.data() + pos, r.data() + pos };
        e.process (ch, hop);
        std::printf ("%.3f,%.2f,%.2f,%.2f\n", (pos + hop) / fs, e.meters.inputPeakDb.load(), e.meters.outputTruePeakDb.load(), e.meters.gainReductionDb.load());
    }
    return 0;
}
