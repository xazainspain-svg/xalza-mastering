// CPU benchmark (stereo, 256-sample blocks), each mode, lookahead on.
// Output CSV: sample_rate,mode,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/DeEsserEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::deess;
    const int block = 256, seconds = 4;
    const char* names[] = { "split", "wide", "shelf" };
    std::printf ("sample_rate,mode,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int m = 0; m < 3; ++m)
        {
            Engine e; e.prepare (fs, 2); Params p; p.mode = (Mode) m; p.lookahead = true; e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double elapsed = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.3f * u(); r[(size_t) i] = 0.3f * u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%.0f,%s,%.1f,%.3f\n", fs, names[m], elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
