// CPU benchmark (stereo, 256-sample blocks, 4 bands on, auto gain on): static; two bands routed Mid / Side;
// automated (Low Mid gain changes every block, so coefficients and auto gain are recomputed every 32 samples).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/ToneEqEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::tne;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "static", "mid_side", "automated" };
    for (int cfg = 0; cfg < 3; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p;
            const double g[] = { 2.0, -1.5, 1.0, 2.5 }, f[] = { 90.0, 350.0, 3000.0, 11000.0 };
            for (int b = 0; b < numBands; ++b) { auto& d = p.bands[(size_t) b]; d.gainDb = g[b]; d.freq = f[b]; d.style = (Style) (b % 3); }
            p.bands[Low].shape = p.bands[High].shape = Shape::Shelf;
            if (cfg == 1) { p.bands[LowMid].route = Route::Mid; p.bands[High].route = Route::Side; }
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.4f * u(); r[(size_t) i] = 0.4f * u(); }
                if (cfg == 2) { p.bands[LowMid].gainDb = 6.0 * std::sin (b * 0.05); e.setParams (p); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
