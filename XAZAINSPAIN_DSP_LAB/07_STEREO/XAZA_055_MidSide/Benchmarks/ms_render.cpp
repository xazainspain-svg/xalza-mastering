// Measures the mono-bass response: side and mid gain vs frequency for cutoffs 60 / 120 / 250 Hz (48 kHz).
// Output CSV: cutoff_hz,freq_hz,side_db,mid_db
#include "../DSP/MidSideEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::ms;
    const double fs = 48000.0; const int n = 96000;
    std::printf ("cutoff_hz,freq_hz,side_db,mid_db\n");
    for (double fc : { 60.0, 120.0, 250.0 })
        for (double f = 10.0; f <= 20000.0; f *= 1.0905077)   // 1/8 octave
        {
            Engine e; e.prepare (fs, 512, 2); Params p; p.monoBass = true; p.monoHz = fc; e.snapParams (p);
            std::vector<float> l ((size_t) n), r ((size_t) n);
            for (int i = 0; i < n; ++i) { const double m = 0.25 * std::sin (twoPi * f * i / fs), s = 0.125 * std::sin (twoPi * f * 1.0 * i / fs + 1.0);
                                          l[(size_t) i] = (float) (m + s); r[(size_t) i] = (float) (m - s); }
            float* ch[2] = { l.data(), r.data() };
            for (int pos = 0; pos < n; pos += 480) { float* c[2] = { ch[0] + pos, ch[1] + pos }; e.process (c, 480); }
            auto tone = [&] (bool sideComp) {
                double re = 0, im = 0; const int from = n / 2, cycles = (int) ((n - from) * f / fs); const int to = from + (int) (cycles * fs / f);
                for (int i = from; i < to; ++i) { const double v = sideComp ? 0.5 * (l[(size_t) i] - r[(size_t) i]) : 0.5 * (l[(size_t) i] + r[(size_t) i]);
                                                  re += v * std::cos (twoPi * f * i / fs); im += v * std::sin (twoPi * f * i / fs); }
                return 2.0 * std::sqrt (re * re + im * im) / (to - from); };
            std::printf ("%.0f,%.2f,%.3f,%.4f\n", fc, f, gainToDb (tone (true) / 0.125, -200.0), gainToDb (tone (false) / 0.25, -200.0));
        }
    return 0;
}
