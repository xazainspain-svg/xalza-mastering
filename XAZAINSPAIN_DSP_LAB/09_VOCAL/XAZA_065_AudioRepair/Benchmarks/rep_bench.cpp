// CPU of the audio repair engine: stereo, 512-sample blocks, 20 s of programme + noise + clicks, every module on
// (adaptive de-noise). Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/AudioRepairEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace xaza::rep;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.01f);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const int block = 512, n = (int) (20.0 * fs) / block * block;
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i) x[(size_t) i] = 0.3f * (float) std::sin (2 * xaza::dsp::pi * 220.0 * i / fs) + nd (rng) + (i % 4801 == 0 ? 0.5f : 0.0f);
        for (int mode = 0; mode < 2; ++mode)
        {
            RepairEngine e; e.prepare (fs, 2);
            Settings s; s.declip = s.declick = s.dehum = s.denoise = true; s.adaptive = true;
            if (mode == 1) { s.declip = s.declick = s.dehum = false; }
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i) l[(size_t) i] = r[(size_t) i] = x[(size_t) (b * block + i)];
                float* ch[2] = { l.data(), r.data() };
                e.process (ch, 2, block, s);
            }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / n;
            std::printf ("%s,%.0f,%.1f,%.3f\n", mode == 0 ? "all_modules" : "denoise_only", fs, ns, ns * fs / 1.0e7);
        }
    }
    return 0;
}
