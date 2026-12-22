// Render: what the display shows for reference signals (48 kHz, FFT 8192, 1/3-oct smoothing, integrated curve).
// Pink noise (ideal, 20 Hz-20 kHz) at slopes 0 / 3 / 4.5 dB/oct, and a 1 kHz + 5.03 kHz two-tone readout check.
// Output: Benchmarks/results/display_render.csv  freq_hz,pink_slope0_db,pink_slope3_db,pink_slope45_db
#include "../DSP/SpectrumAnalyzerEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::spec;
    const double fs = 48000.0; const int M = 1 << 18;
    Fft t; t.prepare (M);
    std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    unsigned long long seed = 5;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0; };
    for (int k = 1; k <= M / 2; ++k) { const double f = k * fs / M; if (f >= 20.0 && f <= 20000.0) X[(size_t) k] = std::polar (1.0 / std::sqrt (f), twoPi * u()); }
    std::vector<double> x ((size_t) M); t.inverseReal (X.data(), x.data());
    double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
    std::vector<float> s ((size_t) 2 * M); for (size_t i = 0; i < s.size(); ++i) s[i] = (float) (0.25 * x[i % (size_t) M] / pk);
    Analyzer a; a.prepare (fs, 8192); a.setChannel (Channel::Mid); a.setAverageMs (0.0);
    a.push (s.data(), s.data(), (int) s.size());
    FILE* o = std::fopen ("display_render.csv", "w");
    std::fprintf (o, "freq_hz,pink_slope0_db,pink_slope3_db,pink_slope45_db\n");
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 12.0))
        std::fprintf (o, "%.2f,%.3f,%.3f,%.3f\n", f, a.level (Analyzer::Curve::Integrated, f, 3.0, 0.0), a.level (Analyzer::Curve::Integrated, f, 3.0, 3.0), a.level (Analyzer::Curve::Integrated, f, 3.0, 4.5));
    std::fclose (o);
    // two-tone readout
    std::vector<float> tt ((size_t) 4 * 8192);
    for (size_t i = 0; i < tt.size(); ++i) tt[i] = (float) (0.5 * std::sin (twoPi * 1000.0 * i / fs) + 0.05 * std::sin (twoPi * 5030.0 * i / fs));
    Analyzer b; b.prepare (fs, 8192); b.setChannel (Channel::Left); b.setAverageMs (0.0); b.push (tt.data(), tt.data(), (int) tt.size());
    for (double f : { 1000.0, 5030.0 }) { const auto ro = b.peakNear (f); std::printf ("tone %.0f Hz: readout %.3f Hz, %.3f dBFS\n", f, ro.freqHz, ro.levelDb); }
    std::printf ("wrote display_render.csv\n");
    return 0;
}
