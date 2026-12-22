// CPU benchmark (stereo, 256-sample blocks, threshold -30 dBFS, ratio 4, knee 0 and 12 dB).
// Output CSV: knee_db,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/MasterCompEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::mst;
    const int block = 256, seconds = 4;
    std::printf ("knee_db,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (double knee : { 0.0, 12.0 })
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Engine e; e.prepare (fs, block, 2); Params p; p.thresholdDb = -30.0; p.kneeDb = knee; e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.4f * u(); r[(size_t) i] = 0.4f * u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%.0f,%.0f,%.1f,%.3f\n", knee, fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
