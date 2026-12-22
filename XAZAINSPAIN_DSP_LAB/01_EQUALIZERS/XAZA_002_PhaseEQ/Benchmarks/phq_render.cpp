// Impulse responses of the three phase modes for one bell (+12 dB, Q 6, 200 Hz) at 48 kHz.
// Output CSV: sample,minimum,linear,mixed50,mixed100  (minimum shifted by the FIR latency for comparison)
#include "../DSP/PhaseEqEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::phq;
    const double fs = 48000.0;
    const int n = 12000;
    std::vector<std::vector<float>> out;
    int lat = 0;
    for (int k = 0; k < 4; ++k)
    {
        Params p; p.bands[0] = { true, BandType::Bell, 200.0, 12.0, 6.0, 1, Route::Stereo };
        p.mode = k == 0 ? Mode::Minimum : k == 1 ? Mode::Linear : Mode::Mixed; p.blend = k == 3 ? 1.0 : 0.5;
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        if (k == 1) lat = e.latency();
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        l[0] = r[0] = 1.0f;
        for (int s = 0; s < n; s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, std::min (512, n - s)); }
        out.push_back (l);
    }
    std::printf ("sample,minimum,linear,mixed50,mixed100\n");
    for (int i = 0; i < n; ++i)
        std::printf ("%d,%.7f,%.7f,%.7f,%.7f\n", i - lat, i >= lat ? out[0][(size_t) (i - lat)] : 0.0f, out[1][(size_t) i], out[2][(size_t) i], out[3][(size_t) i]);
    return 0;
}
