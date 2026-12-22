// Main: tilted noise (one-pole 0.6), 4 s. Sidechain: three "formant" tones 500 / 1500 / 3000 Hz at -14 dBFS from 1 to 4 s.
// Default settings. Prints per 1/3-octave band (last 1 s, latency removed): main in, main out, difference, cut reported by the engine.
// Output CSV: band_hz,main_in_db,main_out_db,difference_db,engine_cut_db
#include "../DSP/SpectralDuckerEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::duck;

int main()
{
    const double fs = 48000.0; const int n = (int) (4 * fs), M = 32768;
    std::vector<float> l ((size_t) n), r ((size_t) n), sl ((size_t) n, 0.0f);
    unsigned long long seed = 7;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double y1 = 0, y2 = 0;
    for (int i = 0; i < n; ++i)
    {
        y1 = 0.6 * y1 + (u() + u() + u() + u()); y2 = 0.6 * y2 + (u() + u() + u() + u());
        l[(size_t) i] = (float) (0.05 * y1); r[(size_t) i] = (float) (0.05 * y2);
        if (i >= (int) fs) for (double f : { 500.0, 1500.0, 3000.0 }) sl[(size_t) i] += (float) (dbToGain (-14.0) * std::sin (twoPi * f * i / fs));
    }
    const auto in = l;
    Engine e; e.prepare (fs, 2); e.snapParams (Params {});
    for (int pos = 0; pos < n; pos += 480) { float* c[2] = { l.data() + pos, r.data() + pos }; const float* s[2] = { sl.data() + pos, sl.data() + pos }; e.process (c, s, 2, 480); }
    const int N = e.latency();
    auto bands = [&] (const std::vector<float>& x, int from) {
        Fft t; t.prepare (M); auto win = window::hann (M, true);
        std::vector<double> buf ((size_t) M); std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
        for (int i = 0; i < M; ++i) buf[(size_t) i] = x[(size_t) (from + i)] * win[(size_t) i];
        t.forwardReal (buf.data(), X.data());
        std::vector<double> o;
        for (int b = 0; b < e.numBands(); ++b) { double s = 0; for (int k = (int) std::ceil (bandCentre (b) * std::exp2 (-1.0 / 6.0) * M / fs); k < bandCentre (b) * std::exp2 (1.0 / 6.0) * M / fs && k <= M / 2; ++k) s += std::norm (X[(size_t) k]); o.push_back (10 * std::log10 (s + 1e-30)); }
        return o; };
    const auto bi = bands (in, n - M - N), bo = bands (l, n - M);
    std::printf ("band_hz,main_in_db,main_out_db,difference_db,engine_cut_db\n");
    for (int b = 0; b < e.numBands(); ++b) std::printf ("%.1f,%.2f,%.2f,%.2f,%.2f\n", bandCentre (b), bi[(size_t) b], bo[(size_t) b], bo[(size_t) b] - bi[(size_t) b], -e.cutBandDb (b));
    return 0;
}
