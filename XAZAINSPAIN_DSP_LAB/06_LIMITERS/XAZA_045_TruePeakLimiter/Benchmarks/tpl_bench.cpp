// CPU benchmark: real-time load of the engine per oversampling factor (stereo, 256-sample blocks, ~6 dB GR).
// Output CSV: sample_rate,oversampling,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/TruePeakLimiterEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

int main()
{
    using namespace xaza::tpl;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,oversampling,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int os = 0; os < 3; ++os)
        {
            Engine e;
            e.prepare (fs, block, 2);
            Params p; p.oversamplingIndex = os; p.inputDb = 6.0;
            e.snapParams (p);
            std::mt19937 rng (1);
            std::normal_distribution<float> g (0.0f, 0.3f);
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double elapsed = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = g (rng); r[(size_t) i] = g (rng); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            const double frames = (double) blocks * block;
            std::printf ("%.0f,%d,%.1f,%.2f\n", fs, Engine::factors[os], elapsed / frames * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
