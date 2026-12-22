// CPU benchmark (stereo, 256-sample blocks) for 2, 3 and 4 bands.
// Output CSV: sample_rate,bands,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/MultibandCompEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::mbcomp;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,bands,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int nb : { 2, 3, 4 })
        {
            Engine e; e.prepare (fs, block, 2); Params p; p.numBands = nb; p.detectorRms = 0.5; e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double elapsed = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = u(); r[(size_t) i] = u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%.0f,%d,%.1f,%.3f\n", fs, nb, elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
