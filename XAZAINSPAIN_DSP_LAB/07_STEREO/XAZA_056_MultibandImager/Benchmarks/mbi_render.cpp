// Output correlation per band and overall for mono white noise as the widening of one band goes 0 .. 100 %
// (other bands at 0 %), default crossovers 120 / 800 / 5000 Hz, 3 s per point (meters after 3 s).
// Output CSV: band,widen_pct,band_correlation,overall_correlation
#include "../DSP/MultibandImagerEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::mbi;

int main()
{
    const double fs = 48000.0; const int n = (int) (3 * fs);
    std::printf ("band,widen_pct,band_correlation,overall_correlation\n");
    for (int b = 0; b < numBands; ++b)
        for (int w = 0; w <= 100; w += 25)
        {
            unsigned long long seed = 21;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
            std::vector<float> l ((size_t) n), r ((size_t) n);
            for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.3 * (u() + u()));
            Params p; p.widen = { 0, 0, 0, 0 }; p.widen[(size_t) b] = w * 0.01;
            Engine e; e.prepare (fs, 2); e.snapParams (p);
            for (int pos = 0; pos < n; pos += 512) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (512, n - pos)); }
            std::printf ("%d,%d,%.4f,%.4f\n", b + 1, w, e.correlation[(size_t) b].load(), e.outCorrelation.load());
        }
    return 0;
}
