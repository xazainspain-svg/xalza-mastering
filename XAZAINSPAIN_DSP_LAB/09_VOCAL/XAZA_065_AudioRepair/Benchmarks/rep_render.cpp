// Renders the curves for the documentation:
//  render.csv: hz, noisy input, de-noised output, learned noise profile (dB, long-term average, 48 kHz)
//  clicks.csv: sample, clean, with clicks, repaired (a 600-sample excerpt around one click)
#include "../DSP/AudioRepairEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::rep;

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double fs = 48000.0;
    const int n = (int) (8 * fs);
    std::vector<float> clean ((size_t) n), x;
    for (int i = 0; i < n; ++i)
    {
        double v = 0; for (int h = 1; h <= 8; ++h) v += std::sin (2 * xaza::dsp::pi * 196.0 * h * i / fs) / h;
        clean[(size_t) i] = i < (int) (2 * fs) ? 0.0f : (float) (0.12 * v);
    }
    std::mt19937 rng (5); std::normal_distribution<float> nd (0.0f, 0.01f);
    x = clean; for (auto& v : x) v += nd (rng);
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.denoise = true; s.reductionDb = 20.0f;
    Settings l = s; l.learn = true;
    std::vector<double> in, out, nz;
    for (int i = 0; i + 480 <= n; i += 480)
    {
        std::vector<float> buf (x.begin() + i, x.begin() + i + 480);
        float* p = buf.data();
        e.process (&p, 1, 480, i < (int) (1.8 * fs) ? l : s);
        if (i > (int) (3 * fs))
        {
            if (in.empty()) { in.assign (e.dispIn.size(), 0.0); out = in; nz = in; }
            for (size_t k = 0; k < in.size(); ++k) { in[k] += std::pow (10.0, e.dispIn[k] / 10.0); out[k] += std::pow (10.0, e.dispOut[k] / 10.0); nz[k] = e.dispNoise[k]; }
        }
    }
    if (FILE* f = std::fopen ((dir + "/render.csv").c_str(), "w"))
    {
        std::fprintf (f, "hz,input_db,output_db,noise_profile_db\n");
        const double cnt = (double) ((n - (int) (3 * fs)) / 480);
        for (size_t k = 1; k < in.size(); ++k)
            std::fprintf (f, "%.2f,%.2f,%.2f,%.2f\n", (double) k * fs / (2.0 * (double) (e.numBins() - 1)), 10 * std::log10 (in[k] / cnt + 1e-14), 10 * std::log10 (out[k] / cnt + 1e-14), nz[k]);
        std::fclose (f);
    }
    // click repair excerpt
    std::vector<float> c2 (clean.begin() + (int) (3 * fs), clean.begin() + (int) (4 * fs)), d = c2;
    const int at = 24000; const float shape[] = { 0.5f, -0.35f, 0.2f, 0.4f, -0.15f, 0.1f };
    for (int k = 0; k < 6; ++k) d[(size_t) (at + k)] += shape[k];
    RepairEngine e2; e2.prepare (fs, 1);
    Settings sc; sc.declick = true;
    auto y = d;
    for (size_t i = 0; i < y.size(); i += 480) { float* p = y.data() + i; e2.process (&p, 1, (int) std::min<size_t> (480, y.size() - i), sc); }
    const int L = e2.getLatency();
    if (FILE* f = std::fopen ((dir + "/clicks.csv").c_str(), "w"))
    {
        std::fprintf (f, "sample,clean,clicks,repaired\n");
        for (int i = at - 300; i < at + 300; ++i) std::fprintf (f, "%d,%.6f,%.6f,%.6f\n", i - at, c2[(size_t) i], d[(size_t) i], y[(size_t) (i + L)]);
        std::fclose (f);
    }
    std::printf ("[MEDIDO] render written; regions repaired in excerpt: %d\n", e2.clicksFixed.load());
    return 0;
}
