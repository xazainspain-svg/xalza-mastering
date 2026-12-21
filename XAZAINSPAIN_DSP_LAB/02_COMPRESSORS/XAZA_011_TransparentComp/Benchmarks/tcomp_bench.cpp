// CPU benchmark: real-time load of the engine (stereo, 256-sample blocks, ~6 dB GR).
// Output CSV: sample_rate,config,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/TransparentCompEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::tcomp;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,config,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int cfg = 0; cfg < 2; ++cfg)
        {
            Engine e;
            e.prepare (fs, block, 2);
            Params p; p.thresholdDb = -24.0; p.ratio = 3.0;
            if (cfg == 1) { p.detectorRms = 0.5; p.autoRelease = 0.5; p.sidechainHpfHz = 100.0; p.stereo = StereoMode::MidSide; p.mix = 0.7; }
            e.snapParams (p);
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
            const double frames = (double) blocks * block;
            std::printf ("%.0f,%s,%.1f,%.2f\n", fs, cfg ? "all features (RMS 50% + auto rel + SC HPF + M/S + mix)" : "basic (peak + stereo linked)",
                         elapsed / frames * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
