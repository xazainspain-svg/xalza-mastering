// Static curves (responseDb) for several settings, plus the measured 10 kHz gain against level (dynamic back-off, defaults:
// Mid Air +3 dB @5 kHz, High Air +4 dB @10 kHz, Sensitivity -30 dBFS, Smooth 50 %) and the 2nd harmonic of a 4 kHz sine vs Harmonics.
// Output: curves.csv (freq_hz,<settings...>) and dynamic.csv (sine_peak_dbfs,measured_gain_db,predicted_gain_db,backoff_pct)
#include "../DSP/AirExciterEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::axc;

static double sineGain (const Params& p, double hz, double ampDb, double fs)
{
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    const int n = (int) (0.6 * fs), a = n - (int) (0.25 * fs);
    const double amp = dbToGain (ampDb);
    std::vector<float> l ((size_t) n), r;
    for (int i = 0; i < n; ++i) l[(size_t) i] = (float) (amp * std::sin (twoPi * hz * i / fs));
    r = l;
    for (int b = 0; b < n; b += 480) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (480, n - b)); }
    double c = 0, s = 0; for (int i = a; i < n; ++i) { const double w = twoPi * hz * i / fs; c += l[(size_t) i] * std::cos (w); s += l[(size_t) i] * std::sin (w); }
    return gainToDb (2 * std::sqrt (c * c + s * s) / (n - a) / amp, -200.0);
}

int main()
{
    const double fs = 48000.0;
    struct S { const char* name; double m, mf, h, hf; } set[] = { { "default_3at5k_4at10k", 3, 5000, 4, 10000 }, { "mid_6at3k", 6, 3000, 0, 10000 },
                                                                 { "high_6at14k", 0, 5000, 6, 14000 }, { "max_12at8k_12at6k", 12, 8000, 12, 6000 } };
    if (FILE* f = std::fopen ("curves.csv", "w"))
    {
        std::fprintf (f, "freq_hz"); for (auto& s : set) std::fprintf (f, ",%s", s.name); std::fprintf (f, "\n");
        for (int i = 0; i <= 300; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, i / 300.0);
            std::fprintf (f, "%.2f", hz);
            for (auto& s : set) { Params p; p.midAirDb = s.m; p.midAirHz = s.mf; p.highAirDb = s.h; p.highAirHz = s.hf; std::fprintf (f, ",%.4f", responseDb (p, { s.m, s.h }, std::min (hz, 0.49 * fs), fs)); }
            std::fprintf (f, "\n");
        }
        std::fclose (f);
    }
    if (FILE* f = std::fopen ("dynamic.csv", "w"))
    {
        std::fprintf (f, "sine_peak_dbfs,measured_gain_db,predicted_gain_db,backoff_pct\n");
        Params p;
        const double det = designBiquad (FilterType::HighPass, fs, kDetHz, kHpQ).magnitudeDb (10000.0, fs);
        for (int lv = -60; lv <= 0; lv += 3)
        {
            const double r = reductionFor (p, lv - 3.0103 + det);
            std::fprintf (f, "%d,%.4f,%.4f,%.1f\n", lv, sineGain (p, 10000.0, lv, fs), responseDb (p, { p.midAirDb * (1 - r), p.highAirDb * (1 - r) }, 10000.0, fs), 100 * r);
        }
        std::fclose (f);
    }
    std::printf ("wrote curves.csv, dynamic.csv\n");
    return 0;
}
