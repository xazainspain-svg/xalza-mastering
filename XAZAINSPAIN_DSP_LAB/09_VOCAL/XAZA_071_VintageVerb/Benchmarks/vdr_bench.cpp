// CPU of the vintage verb: stereo, 512-sample blocks, 20 s of noise, Large Hall and Room with band limit and 12 bits on.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/VintageVerbEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace xaza::vdr;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    const char* names[] = { "largehall", "mediumhall", "plate", "room", "chamber" };
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int m : { 0, 3 })
        {
            const int block = 512, n = (int) (20.0 * fs) / block * block;
            VintageEngine e; e.prepare (fs);
            Settings s; s.program = (Program) m; s.midDecay = 3.0f; s.bits = Bits::B12; s.mix = 0.3f;
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = u (rng); r[(size_t) i] = u (rng); }
                float* ch[2] = { l.data(), r.data() };
                e.process (ch, 2, block, s);
            }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / n;
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[m], fs, ns, ns * fs / 1.0e7);
        }
    return 0;
}
