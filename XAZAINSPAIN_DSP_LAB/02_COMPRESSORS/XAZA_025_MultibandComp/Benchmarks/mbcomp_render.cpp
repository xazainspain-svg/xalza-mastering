// Measured static curves (crossovers 100 Hz / 10 kHz): band-2 tone (1 kHz) in -> out, threshold -24 dB, ratios 1.5/2/4/10, knee 0 and 12 dB.
// Output CSV: ratio,knee_db,input_db,output_db,static_db
#include "../DSP/MultibandCompEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::mbcomp;
    const double fs = 48000.0; const int n = 48000;
    std::printf ("ratio,knee_db,input_db,output_db,static_db\n");
    for (double knee : { 0.0, 12.0 })
        for (double ratio : { 1.5, 2.0, 4.0, 10.0 })
            for (double lev = -48.0; lev <= 0.01; lev += 2.0)
            {
                Engine e; e.prepare (fs, 480, 2);
                Params p; p.kneeDb = knee; p.crossoverHz = { 100.0, 10000.0, 15000.0 };   // tone fully inside band 2
                for (auto& b : p.bands) { b.thresholdDb = 0.0; b.ratio = 1.0; }
                p.bands[1].thresholdDb = -24.0; p.bands[1].ratio = ratio; p.bands[1].attackMs = 1.0; p.bands[1].releaseMs = 500.0;
                e.snapParams (p);
                std::vector<float> l ((size_t) n), r ((size_t) n);
                for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (dbToGain (lev) * std::sin (twoPi * 1000.0 * i / fs));
                for (int pos = 0; pos < n; pos += 480) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, 480); }
                double re = 0, im = 0;
                for (int i = n / 2; i < n; ++i) { re += l[(size_t) i] * std::cos (twoPi * 1000.0 * i / fs); im += l[(size_t) i] * std::sin (twoPi * 1000.0 * i / fs); }
                const double out = gainToDb (2.0 * std::sqrt (re * re + im * im) / (n / 2), -240.0);
                std::printf ("%.1f,%.0f,%.0f,%.3f,%.3f\n", ratio, knee, lev, out, lev + bandGainDb (lev, p.bands[1], knee));
            }
    return 0;
}
