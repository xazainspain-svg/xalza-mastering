// XAZA Detune Widener - render data for curves.png (MEDIDO):
//  render.csv: cents setting, measured pitch shift of the L and R voices (1 kHz tone, fine DFT search)
//  ir.csv: ms, voice level L and R (dB re input, 20 ms windows) for white noise in Drift style, 20 cents
#include "../DSP/DetuneWidenerEngine.h"
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace xaza::dtw;

static double peakFreq (const std::vector<float>& x, size_t a, size_t b, double f0, double fs)
{
    double best = 0, bf = f0;
    for (double f = f0 - 25; f <= f0 + 25; f += 0.01)
    {
        double re = 0, im = 0; const size_t N = b - a;
        for (size_t i = 0; i < N; i += 2)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * xaza::dsp::pi * i / N), ph = 2 * xaza::dsp::pi * f * (double) (a + i) / fs;
            re += w * x[a + i] * std::cos (ph); im += w * x[a + i] * std::sin (ph);
        }
        if (re * re + im * im > best) { best = re * re + im * im; bf = f; }
    }
    return bf;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double fs = 48000.0;
    FILE* f = std::fopen ((dir + "/render.csv").c_str(), "w");
    std::fprintf (f, "cents,measured_l,measured_r\n");
    for (double c = 0; c <= 30.01; c += 2.5)
    {
        Settings s; s.detuneCents = (float) c; s.mix = 1.0f; s.focusHz = 20.0f;
        std::vector<float> l ((size_t) (1.2 * fs)); for (size_t i = 0; i < l.size(); ++i) l[i] = 0.5f * (float) std::sin (2 * xaza::dsp::pi * 1000.0 * i / fs);
        std::vector<float> r = l;
        WidenerEngine e; e.prepare (fs); e.setSettings (s); e.reset(); e.process (l.data(), r.data(), (int) l.size());
        std::fprintf (f, "%.1f,%.3f,%.3f\n", c, 1200 * std::log2 (peakFreq (l, 9600, 57600, 1000, fs) / 1000), 1200 * std::log2 (peakFreq (r, 9600, 57600, 1000, fs) / 1000));
    }
    std::fclose (f);
    std::mt19937 rng (2); std::normal_distribution<float> nd (0.0f, 0.2f);
    std::vector<float> x ((size_t) (8.0 * fs)); for (auto& v : x) v = nd (rng);
    std::vector<float> l = x, r = x;
    Settings s; s.style = Style::Drift; s.detuneCents = 20.0f; s.mix = 1.0f; s.focusHz = 20.0f;
    WidenerEngine e; e.prepare (fs); e.setSettings (s); e.reset(); e.process (l.data(), r.data(), (int) l.size());
    f = std::fopen ((dir + "/ir.csv").c_str(), "w");
    std::fprintf (f, "ms,left,right\n");
    for (size_t a = 960; a + 960 <= x.size(); a += 960)
    {
        double ex = 0, el = 0, er = 0; for (size_t i = a; i < a + 960; ++i) { ex += (double) x[i] * x[i]; el += (double) l[i] * l[i]; er += (double) r[i] * r[i]; }
        std::fprintf (f, "%.1f,%.3f,%.3f\n", a / fs * 1000, 10 * std::log10 (el / ex), 10 * std::log10 (er / ex));
    }
    std::fclose (f);
    std::printf ("[MEDIDO] render written\n");
    return 0;
}
