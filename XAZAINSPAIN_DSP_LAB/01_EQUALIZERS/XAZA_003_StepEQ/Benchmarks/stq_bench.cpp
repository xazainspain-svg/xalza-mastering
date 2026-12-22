// CPU benchmark (stereo, 256-sample blocks, all 7 sections on). Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/StepEqEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::stq;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "linked", "dual", "midside", "linked_stepping" };
    for (int cfg = 0; cfg < 4; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p; p.channels = (Channels) (cfg % 3);
            for (auto& s : p.sets) { s.hpf = 4; s.lsGain = 1.5; s.lowGain = 2; s.midGain = -2.5; s.highGain = 1; s.hsGain = 2; s.lpf = 2; }
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                if (cfg == 3 && b % 8 == 0) { p.sets[0].midFreq = (b / 8) % 17; e.setParams (p); }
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
