// CPU benchmark (stereo, 256-sample blocks): Tanh curve at quality 4x / 8x / 16x (48 kHz tier);
// automated = 8x with input changing every block.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/CurveClipEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::cvc;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "q4x", "q8x", "q16x", "automated" };
    for (int cfg = 0; cfg < 4; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p; p.inputDb = 12.0; p.shape = Shape::Tanh; p.quality = cfg < 3 ? cfg : 1;
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.4f * u(); r[(size_t) i] = 0.4f * u(); }
                if (cfg == 3) { p.inputDb = 12.0 + 6.0 * std::sin (b * 0.05); e.setParams (p); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
