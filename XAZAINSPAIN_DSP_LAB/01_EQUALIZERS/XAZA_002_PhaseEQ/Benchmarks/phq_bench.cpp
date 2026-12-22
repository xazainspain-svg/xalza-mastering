// CPU benchmark (stereo, 256-sample blocks, 4 bands; static settings and continuous automation).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/PhaseEqEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::phq;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "minimum", "linear", "mixed", "minimum_automated", "linear_automated", "mixed_automated" };
    for (int cfg = 0; cfg < 6; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p;
            p.bands[0] = { true, BandType::LowCut, 30.0, 0.0, 0.707, 1, Route::Stereo };
            p.bands[1] = { true, BandType::Bell, 120.0, 3.0, 1.0, 1, Route::Stereo };
            p.bands[2] = { true, BandType::Bell, 2500.0, -2.0, 2.0, 1, Route::Mid };
            p.bands[3] = { true, BandType::HighShelf, 9000.0, 2.0, 0.707, 1, Route::Side };
            p.mode = (Mode) (cfg % 3);
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                if (cfg >= 3) { p.bands[1].gainDb = 3.0 + 3.0 * std::sin (b * 0.05); e.setParams (p); }
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.4f * u(); r[(size_t) i] = 0.4f * u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
