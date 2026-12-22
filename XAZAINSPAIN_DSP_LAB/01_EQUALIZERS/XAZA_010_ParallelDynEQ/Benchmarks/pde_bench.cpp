// CPU benchmark (stereo, 256-sample blocks, 6 bands on; static / 3 dynamic / 5 dynamic with one M/S band + compressor).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/ParallelDynEqEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::pde;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "static", "dynamic3", "dynamic5_ms_comp" };
    for (int cfg = 0; cfg < 3; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p;
            const BandType types[] = { BandType::LowCut, BandType::LowShelf, BandType::Bell, BandType::Bell, BandType::HighShelf, BandType::Bell };
            const double freqs[] = { 30, 120, 400, 2500, 9000, 6000 };
            for (int b = 0; b < numBands; ++b)
            {
                auto& d = p.bands[(size_t) b];
                d.on = true; d.type = types[b]; d.freq = freqs[b]; d.gainDb = b % 2 ? 1.5 : -1.0; d.q = 1.2;
                d.dynamic = (cfg == 1 && b >= 2 && b <= 4) || (cfg == 2 && b >= 1);
                d.thresholdDb = -30.0; d.rangeDb = -6.0;
                if (cfg == 2 && b == 5) d.route = Route::Side;
            }
            p.comp.on = cfg == 2; p.comp.thresholdDb = -20.0;
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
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
                e.process (ch, nullptr, 0, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
