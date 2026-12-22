// CPU of the design reverb: stereo, 512-sample blocks, 20 s of noise; small and large space, modulation on.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/DesignReverbEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace xaza::dsv;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    const char* names[] = { "small", "", "", "large" };
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int m : { 0, 3 })
        {
            const int block = 512, n = (int) (20.0 * fs) / block * block;
            DesignEngine e; e.prepare (fs);
            Settings s; s.space = m == 0 ? 0.1f : 1.0f; s.decay = 3.0f; s.modulation = 0.5f; s.mix = 0.3f; e.setSettings (s);
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = u (rng); r[(size_t) i] = u (rng); }
                float* ch[2] = { l.data(), r.data() };
                e.process (ch, 2, block);
            }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / n;
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[m], fs, ns, ns * fs / 1.0e7);
        }
    return 0;
}
