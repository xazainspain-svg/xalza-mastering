// CPU of the pitch corrector (stereo, 512-sample blocks, 20 s of a sung-like harmonic tone with vibrato), C major, retune 20 ms.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/PitchCorrectorEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace xaza::ptc;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (int cfg = 0; cfg < 2; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            const int block = 512, n = (int) (20.0 * fs);
            TuneEngine e; e.settings.scale = 1; e.settings.transpose = cfg == 1 ? 5.0f : 0.0f; e.prepare (fs, 2);
            std::vector<float> l ((size_t) block), r ((size_t) block);
            double ph = 0;
            long long k = 0;
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i, ++k)
                {
                    const double hz = 220.0 * std::exp2 ((0.3 + 0.2 * std::sin (detail::twoPi * 5.0 * k / fs)) / 12.0);
                    ph += hz / fs; ph -= std::floor (ph);
                    double v = 0; for (int h = 1; h <= 12; ++h) v += std::sin (detail::twoPi * h * ph) / (h * h);
                    l[(size_t) i] = r[(size_t) i] = (float) (0.3 * v);
                }
                float* ch[2] = { l.data(), r.data() };
                e.process (ch, 2, block, 1.0f, 1.0f);
            }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / ((n / block) * block);
            std::printf ("%s,%.0f,%.1f,%.3f\n", cfg == 0 ? "correct" : "correct+transpose5", fs, ns, ns * fs / 1.0e7);
        }
    return 0;
}
