// CPU benchmark (stereo, 256-sample blocks, both stages on, thresholds -30 / -24, M/S; Clean / Warm colour).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/DualStageCompEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::dst;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (int cfg = 0; cfg < 2; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Engine e; e.prepare (fs, block, 2); Params p; p.stage1ThresholdDb = -30.0; p.stage2ThresholdDb = -24.0; p.stereo = Stereo::MidSide;
            p.colour = cfg == 1 ? Colour::Warm : Colour::Clean; e.snapParams (p);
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
            std::printf ("%s,%.0f,%.1f,%.3f\n", cfg == 1 ? "warm" : "clean", fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
