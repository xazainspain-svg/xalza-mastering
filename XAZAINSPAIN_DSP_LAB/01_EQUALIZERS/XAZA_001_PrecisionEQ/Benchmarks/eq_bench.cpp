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
        for (int cfg = 0; cfg < 9; ++cfg)
        {
            Params p;
            const char* name = "";
            const int used = cfg >= 4 && cfg <= 5 ? 24 : 8;
            for (int i = 0; i < used; ++i)
            {
                auto& b = p.bands[(size_t) i];
                b.on = cfg > 0; b.type = BandType::Bell; b.freq = 40.0 * std::pow (2.0, i * 9.0 / used); b.gainDb = 3.0; b.q = 1.0;
                if (cfg == 5) { b.dynamic = true; b.thresholdDb = -30.0; b.rangeDb = -6.0; }
                if (cfg >= 2 && cfg <= 3 && i == 0) { b.type = BandType::LowCut; b.slope = 7; }
                if (cfg >= 2 && cfg <= 3 && i == 7) { b.type = BandType::HighCut; b.slope = 7; }
                if (cfg == 6 && i < 4) { b.resonance = true; b.q = 0.7; b.sensDb = 6.0; b.rangeDb = -6.0; }
                if (cfg == 7) { b.resonance = true; b.q = 0.7; b.sensDb = 6.0; b.rangeDb = -6.0; b.route = (Route) (i % 5); }
                if (cfg == 8 && i < 4) { b.track = true; b.harmonic = i + 1; }
                if (cfg == 3) b.route = i % 2 ? Route::Side : Route::Mid;
            }
            const char* names[] = { "all bands off", "8 bells", "6 bells + 2 cuts 96 dB/oct", "same with alternating mid/side", "24 bells", "24 dynamic bells", "4 bells + 4 resonance bands", "8 resonance bands on all 5 routes", "8 bells with 4 tracking the pitch" };
            name = names[cfg];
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
