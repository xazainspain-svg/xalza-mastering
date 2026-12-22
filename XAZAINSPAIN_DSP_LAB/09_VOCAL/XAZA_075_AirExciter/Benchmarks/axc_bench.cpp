// CPU benchmark (stereo, 256-sample blocks, defaults + Harmonics 50 % (worst case), back-off moving).
// Output CSV: sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/AirExciterEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::axc;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (fs, 2); Params p; p.harmonics = 0.5; e.snapParams (p);
        unsigned long long seed = 1;
        auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
        std::vector<float> l ((size_t) block), r ((size_t) block);
        const int blocks = (int) (fs * seconds / block);
        double elapsed = 0;
        for (int b = 0; b < blocks; ++b)
        {
            const float g = (b / 200) % 2 ? 0.02f : 0.2f;   // level changes so the back-off keeps moving
            for (int i = 0; i < block; ++i) { l[(size_t) i] = g * u(); r[(size_t) i] = g * u(); }
            float* ch[2] = { l.data(), r.data() };
            const auto t0 = std::chrono::steady_clock::now();
            e.process (ch, block);
            elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        }
        std::printf ("%.0f,%.1f,%.3f\n", fs, elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds);
    }
    return 0;
}
