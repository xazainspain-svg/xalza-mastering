// CPU benchmark: real-time load of the engine (stereo, 256-sample blocks, every band driven).
// Output CSV: sample_rate,config,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/MultibandSaturatorEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::mbsat;
    const int block = 256, seconds = 3;
    std::printf ("sample_rate,config,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int nb : { 3, 4 })
            for (int os = 0; os < numFactors; ++os)
            {
                Engine e;
                e.prepare (fs, block, 2);
                Params p; p.numBands = nb; p.oversamplingIndex = os;
                for (auto& b : p.bands) { b.driveDb = 12.0; b.even = 0.2; }
                e.snapParams (p);
                unsigned long long seed = 1;
                auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
                std::vector<float> l ((size_t) block), r ((size_t) block);
                const int blocks = (int) (fs * seconds / block);
                double elapsed = 0;
                for (int b = 0; b < blocks; ++b)
                {
                    for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.5f * u(); r[(size_t) i] = 0.5f * u(); }
                    float* ch[2] = { l.data(), r.data() };
                    const auto t0 = std::chrono::steady_clock::now();
                    e.process (ch, block);
                    elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                }
                const double frames = (double) blocks * block;
                std::printf ("%.0f,%d bands %dx,%.1f,%.2f\n", fs, nb, factors[os], elapsed / frames * 1e9, 100.0 * elapsed / seconds);
            }
    return 0;
}
