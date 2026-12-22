// Applied tone curve against programme level (defaults: Body +3 @120 Hz, Air +3 @10 kHz, Adapt 50 %, Reference -18 dBFS, Level Comp on).
// Programme: 50 Hz + 1 kHz + 16 kHz sines at each RMS level, 8 s (the detector starts at the reference and must settle); curve values = response of the filters the engine reports (+ level comp),
// measured_50hz_db = the same quantity measured on the output (last 1 s) for a cross-check.
// Output CSV: level_dbfs,depth,body_db,air_db,comp_db,curve_50hz_db,curve_1khz_db,curve_16khz_db,measured_50hz_db
#include "../DSP/AdaptiveToneEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::atone;

int main()
{
    const double fs = 48000.0; const int n = (int) (8 * fs);
    std::printf ("level_dbfs,depth,body_db,air_db,comp_db,curve_50hz_db,curve_1khz_db,curve_16khz_db,measured_50hz_db\n");
    for (int lv = 0; lv >= -60; lv -= 5)
    {
        // programme: 50 Hz + 1 kHz + 16 kHz sines with total RMS lv
        const double a = dbToGain ((double) lv) * std::sqrt (2.0 / 3.0);
        std::vector<float> l ((size_t) n), r ((size_t) n);
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (a * (std::sin (twoPi * 50.0 * i / fs) + std::sin (twoPi * 1000.0 * i / fs) + std::sin (twoPi * 16000.0 * i / fs)));
        const auto in = l;
        Engine e; e.prepare (fs, 2); e.snapParams (Params {});
        for (int pos = 0; pos < n; pos += 512) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (512, n - pos)); }
        const auto g = e.currentGains(); const auto k = designShape (e.params(), g, fs);
        double ic = 0, is = 0, oc = 0, os = 0;
        for (int i = n - (int) fs; i < n; ++i) { const double c = std::cos (twoPi * 50.0 * i / fs), s = std::sin (twoPi * 50.0 * i / fs); ic += in[(size_t) i] * c; is += in[(size_t) i] * s; oc += l[(size_t) i] * c; os += l[(size_t) i] * s; }
        const double comp = e.currentCompDb();
        std::printf ("%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", lv, e.depthFor ((double) lv - 0.0), g.body, g.air, comp,
                     shapeDb (k, 50.0, fs) + comp, shapeDb (k, 1000.0, fs) + comp, shapeDb (k, 16000.0, fs) + comp,
                     10.0 * std::log10 ((oc * oc + os * os) / (ic * ic + is * is)));
    }
    return 0;
}
