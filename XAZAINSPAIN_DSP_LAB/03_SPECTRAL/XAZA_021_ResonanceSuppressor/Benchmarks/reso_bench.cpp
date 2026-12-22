// CPU benchmark (stereo, 256-sample blocks), Stereo and Mid/Side detection.
// Output CSV: sample_rate,detection,fft_size,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/ResonanceSuppressorEngine.h"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace xaza::reso;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,detection,fft_size,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int d = 0; d < 2; ++d)
        {
            Engine e; e.prepare (fs, 2); Params p; p.detection = d ? Detection::MidSide : Detection::Stereo; e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double elapsed = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.1f * u(); r[(size_t) i] = 0.1f * u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%.0f,%s,%d,%.1f,%.3f\n", fs, d ? "midside" : "stereo", e.latency(), elapsed / ((double) blocks * block) * 1e9, 100.0 * elapsed / seconds);
        }
    return 0;
}
