// CPU benchmark: real-time load of the analyzer (stereo, 256-sample blocks).
// Output CSV: sample_rate,ns_per_stereo_frame,percent_of_one_core,true_peak_factor
#include "../DSP/LoudnessAnalyzerEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::lufs;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,ns_per_stereo_frame,percent_of_one_core,true_peak_factor\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (fs, 2);
        unsigned long long seed = 1;
        auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
        std::vector<float> l ((size_t) block), r ((size_t) block);
        const int blocks = (int) (fs * seconds / block);
        double elapsed = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i) { l[(size_t) i] = u(); r[(size_t) i] = u(); }
            const float* ch[2] = { l.data(), r.data() };
            const auto t0 = std::chrono::steady_clock::now();
            e.process (ch, block);
            elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        }
        TruePeakDetector t; t.prepare (fs, 2);
        std::printf ("%.0f,%.1f,%.2f,%d\n", fs, elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds, t.getFactor());
    }
    return 0;
}
