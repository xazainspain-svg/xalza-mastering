// Renders the output spectrum of a 100 Hz tone (-12 dBFS) through the low band (Soft, drive 12 dB, 4x)
// with Even 0 % and 50 %, to show odd-only vs odd+even harmonics. Output CSV: freq_hz,even0_db,even50_db
#include "../DSP/MultibandSaturatorEngine.h"
#include <cstdio>

int main()
{
    using namespace xaza::mbsat;
    const double fs = 48000.0;
    const int n = 1 << 15, k0 = 68;   // ~99.6 Hz
    std::vector<std::vector<double>> spectra;
    for (double even : { 0.0, 0.5 })
    {
        Engine e; e.prepare (fs, 512, 2);
        Params p; p.numBands = 3;
        for (auto& b : p.bands) b.on = false;
        p.bands[0].on = true; p.bands[0].driveDb = 12.0; p.bands[0].even = even;
        e.snapParams (p);
        std::vector<float> l ((size_t) (3 * n)), r;
        for (int i = 0; i < 3 * n; ++i) l[(size_t) i] = (float) (dbToGain (-12.0) * std::sin (twoPi * k0 * i / n));
        r = l;
        for (int pos = 0; pos < 3 * n; pos += 512) { float* ch[2] = { l.data() + pos, r.data() + pos }; e.process (ch, 512); }
        Fft fft (n);
        std::vector<std::complex<double>> X ((size_t) n);
        const auto w = window::blackmanHarris (n);
        double wsum = 0; for (double v : w) wsum += v;
        for (int i = 0; i < n; ++i) X[(size_t) i] = l[(size_t) (2 * n + i)] * w[(size_t) i];
        fft.forward (X.data());
        std::vector<double> s ((size_t) n / 2);
        for (int k = 0; k < n / 2; ++k) s[(size_t) k] = gainToDb (2.0 * std::abs (X[(size_t) k]) / wsum, -200.0);
        spectra.push_back (s);
    }
    std::printf ("freq_hz,even0_db,even50_db\n");
    for (int k = 1; k < n / 2 && k * fs / n <= 2000.0; ++k)
        std::printf ("%.2f,%.2f,%.2f\n", k * fs / n, spectra[0][(size_t) k], spectra[1][(size_t) k]);
    return 0;
}
