// CPU benchmark: stereo mix + stereo reference, 256-sample blocks, listen B with short-term match (meters, 2 x true peak,
// fade, gain, captures). Output CSV: sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/ABCompareEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::abc;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (fs, 2); Params p; p.listen = Listen::B; e.snapParams (p);
        unsigned long long seed = 1;
        auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
        std::vector<float> l ((size_t) block), r ((size_t) block), rl ((size_t) block), rr ((size_t) block);
        const int blocks = (int) (fs * seconds / block);
        double el = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.2f * u(); r[(size_t) i] = 0.2f * u(); rl[(size_t) i] = 0.3f * u(); rr[(size_t) i] = 0.3f * u(); }
            float* ch[2] = { l.data(), r.data() }; const float* rf[2] = { rl.data(), rr.data() };
            const auto t0 = std::chrono::steady_clock::now();
            e.process (ch, rf, 2, block);
            el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            e.captureA.read ([] (const float*, const float*, int) {}); e.captureB.read ([] (const float*, const float*, int) {});
        }
        std::printf ("%.0f,%.1f,%.3f\n", fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
    }
    return 0;
}
