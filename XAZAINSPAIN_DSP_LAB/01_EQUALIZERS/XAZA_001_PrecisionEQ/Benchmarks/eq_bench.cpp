// CPU benchmark of the EQ engine. Output CSV: sample_rate,config,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/PrecisionEqEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace xaza::eq;

int main()
{
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,config,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 48000.0, 96000.0 })
        for (int cfg = 0; cfg < 4; ++cfg)
        {
            Params p;
            const char* name = "";
            for (int i = 0; i < numBands; ++i)
            {
                auto& b = p.bands[(size_t) i];
                b.on = cfg > 0; b.type = BandType::Bell; b.freq = 60.0 * std::pow (2.0, i); b.gainDb = 3.0; b.q = 1.0;
                if (cfg >= 2 && i == 0) { b.type = BandType::LowCut; b.slope = 7; }
                if (cfg >= 2 && i == 7) { b.type = BandType::HighCut; b.slope = 7; }
                if (cfg == 3) b.route = i % 2 ? Route::Side : Route::Mid;
            }
            name = cfg == 0 ? "all bands off" : cfg == 1 ? "8 bells" : cfg == 2 ? "6 bells + 2 cuts 96 dB/oct" : "same with alternating mid/side";
            Engine e; e.prepare (fs, block, 2);
            e.snapParams (p);
            std::mt19937 rng (1);
            std::normal_distribution<float> g (0.0f, 0.2f);
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double elapsed = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = g (rng); r[(size_t) i] = g (rng); }
                // automate one band every block so the coefficient path is included
                p.bands[3].gainDb = 3.0 + 3.0 * std::sin (b * 0.01);
                e.setParams (p);
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%.0f,%s,%.1f,%.2f\n", fs, name, elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
