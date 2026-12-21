// Resonance mode demonstration: noise with three resonant tones through one resonance band.
// Output CSV: freq_hz,input_db,output_db (Welch average, 4096-point Hann, last 2 s, latency removed).
#include "../DSP/PrecisionEqEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::eq;

int main()
{
    const double fs = 48000.0;
    const int n = (int) (5.0 * fs);
    std::mt19937 rng (3);
    std::normal_distribution<double> g;
    std::vector<float> l ((size_t) n), r ((size_t) n);
    double lp = 0.0;
    const double a = std::exp (-twoPi * 1500.0 / fs);   // gently darkened noise
    for (int i = 0; i < n; ++i)
    {
        lp = g (rng) * (1.0 - a) + a * lp;
        double x = 0.25 * lp + 0.01 * g (rng);
        x += 0.020 * std::sin (twoPi * 2200.0 * i / fs) + 0.030 * std::sin (twoPi * 3600.0 * i / fs) + 0.015 * std::sin (twoPi * 6100.0 * i / fs);
        l[(size_t) i] = r[(size_t) i] = (float) x;
    }
    const auto in = l;

    Params p;
    auto& b = p.bands[0];
    b.on = true; b.type = BandType::Bell; b.freq = 3500.0; b.q = 0.5; b.resonance = true;
    b.sensDb = 3.0; b.widthOct = 1.0; b.ratio = 8.0; b.attackMs = 5.0; b.releaseMs = 80.0; b.rangeDb = -9.0;
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    for (int i = 0; i < n; i += 512)
    {
        float* ch[2] = { l.data() + i, r.data() + i };
        e.process (ch, std::min (512, n - i));
    }
    const int lat = e.latency(), N = 4096, hop = N / 2;
    std::vector<double> pin ((size_t) N / 2 + 1, 0.0), pout ((size_t) N / 2 + 1, 0.0);
    Fft fft (N);
    std::vector<std::complex<double>> X ((size_t) N / 2 + 1);
    std::vector<double> fr ((size_t) N);
    const auto win = window::hann (N, true);
    int frames = 0;
    for (int s = n - (int) (2.0 * fs) - lat; s + N + lat <= n; s += hop, ++frames)
        for (int which = 0; which < 2; ++which)
        {
            for (int k = 0; k < N; ++k) fr[(size_t) k] = win[(size_t) k] * (which == 0 ? in[(size_t) (s + k)] : l[(size_t) (s + lat + k)]);
            fft.forwardReal (fr.data(), X.data());
            auto& acc = which == 0 ? pin : pout;
            for (size_t k = 0; k < acc.size(); ++k) acc[k] += std::norm (X[k]);
        }
    std::printf ("freq_hz,input_db,output_db\n");
    for (size_t k = 1; k < pin.size(); ++k)
        std::printf ("%.2f,%.3f,%.3f\n", k * fs / N, 10.0 * std::log10 (pin[k] / frames + 1e-30), 10.0 * std::log10 (pout[k] / frames + 1e-30));
    return 0;
}
