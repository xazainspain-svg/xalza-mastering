// CPU of the calibrator (stereo, 512-sample blocks, 20 s of noise) with a measured room, minimum and linear phase.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/MonitorCalibratorEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace xaza::mcal;

int main()
{
    std::vector<Point> m;
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 24.0)) m.push_back ({ f, 6.0 * std::sin (std::log2 (f) * 2.1) });
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "minimum", "linear" };
    for (int cfg = 0; cfg < 2; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            const int block = 512, n = (int) (20.0 * fs);
            Params p; p.linearPhase = cfg == 1;
            Engine e; e.prepare (fs, block, 2); e.setMeasurement (m); e.snapParams (p); e.applyMeasurementNow();
            std::vector<float> l ((size_t) block), r ((size_t) block);
            unsigned s = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i) { s = s * 1664525u + 1013904223u; l[(size_t) i] = r[(size_t) i] = (float) ((s >> 9) * (1.0 / 8388608.0) - 1.0) * 0.3f; }
                float* ch[2] = { l.data(), r.data() };
                e.process (ch, block);
            }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / ((n / block) * block);
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, ns, ns * fs / 1.0e7);
        }
    return 0;
}
