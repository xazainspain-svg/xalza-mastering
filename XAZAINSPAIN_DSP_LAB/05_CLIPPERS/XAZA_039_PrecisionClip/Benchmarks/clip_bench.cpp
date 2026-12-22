// CPU benchmark: real-time factor of the engine per oversampling factor and curve.
// Output CSV: sample_rate,oversampling,curve,adaa,ns_per_sample,percent_of_one_core
#include "../DSP/PrecisionClipEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

int main()
{
    using namespace xaza::clip;
    const int block = 256, seconds = 4;
    std::printf ("sample_rate,oversampling,curve,adaa,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 48000.0, 96000.0 })
        for (int os = 0; os < 5; ++os)
            for (auto curve : { Curve::Hard, Curve::Tanh })
                for (bool adaa : { false, true })
                {
                    if (os == 0 && adaa) continue;
                    Engine e;
                    e.prepare (fs, block, 2);
                    Params p; p.oversamplingIndex = os; p.curve = curve; p.adaa = adaa; p.inputDb = 9.0;
                    e.snapParams (p);
                    std::mt19937 rng (1);
                    std::normal_distribution<float> g (0.0f, 0.3f);
                    std::vector<float> l ((size_t) block), r ((size_t) block);
                    const int blocks = (int) (fs * seconds / block);
                    double elapsed = 0;
                    for (int b = 0; b < blocks; ++b)
                    {
                        for (int i = 0; i < block; ++i) { l[(size_t) i] = g (rng); r[(size_t) i] = g (rng); }
                        float* ch[2] = { l.data(), r.data() };
                        const auto t0 = std::chrono::steady_clock::now();
                        e.process (ch, block);
                        elapsed += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                    }
                    const double frames = (double) blocks * block;
                    std::printf ("%.0f,%d,%s,%d,%.1f,%.2f\n", fs, Engine::factors[os], Shaper::name (curve), adaa ? 1 : 0,
                                 elapsed / frames * 1e9, 100.0 * elapsed / seconds);
                }
    return 0;
}
