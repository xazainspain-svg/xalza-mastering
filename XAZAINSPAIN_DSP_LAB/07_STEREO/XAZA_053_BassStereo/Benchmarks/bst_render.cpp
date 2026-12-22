// Side-channel magnitude response (dB) for the default settings and two presets, measured with side-only sines
// (L = -R) at 1/6-octave steps 16 Hz .. 20 kHz, plus the mid response (L = R) of the default settings.
// Output CSV: freq_hz,side_default_db,side_club_safe_db,side_gradual_db,mid_default_db
#include "../DSP/BassStereoEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::bst;

static double measure (const Params& p, double f, bool side)
{
    const double fs = 48000.0; const int n = (int) (std::max (1.0, 40.0 / f) * fs + fs / 2);
    std::vector<float> l ((size_t) n), r ((size_t) n);
    for (int i = 0; i < n; ++i) { const float v = (float) (0.25 * std::sin (twoPi * f * i / fs)); l[(size_t) i] = v; r[(size_t) i] = side ? -v : v; }
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    for (int pos = 0; pos < n; pos += 512) { float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, std::min (512, n - pos)); }
    const int m = (int) std::lround (std::ceil (0.5 * f) * fs / f);   // whole number of periods (>= 0.5 s): no leakage
    double c = 0, s = 0;
    for (int i = n - m; i < n; ++i) { const double x = side ? 0.5 * ((double) l[(size_t) i] - r[(size_t) i]) : 0.5 * ((double) l[(size_t) i] + r[(size_t) i]); c += x * std::cos (twoPi * f * i / fs); s += x * std::sin (twoPi * f * i / fs); }
    return gainToDb (2.0 * std::sqrt (c * c + s * s) / m / 0.25, -200.0);
}

int main()
{
    Params def;
    Params club; club.crossoverHz = { 120.0, 250.0, 600.0 }; club.width = { 0.0, 1.0, 1.0, 1.0 };
    Params grad; grad.crossoverHz = { 50.0, 100.0, 200.0 }; grad.width = { 0.0, 0.3, 0.7, 1.0 };
    std::printf ("freq_hz,side_default_db,side_club_safe_db,side_gradual_db,mid_default_db\n");
    for (double f = 16.0; f <= 20000.0; f *= std::exp2 (1.0 / 6.0))
        std::printf ("%.1f,%.2f,%.2f,%.2f,%.4f\n", f, measure (def, f, true), measure (club, f, true), measure (grad, f, true), measure (def, f, false));
    return 0;
}
