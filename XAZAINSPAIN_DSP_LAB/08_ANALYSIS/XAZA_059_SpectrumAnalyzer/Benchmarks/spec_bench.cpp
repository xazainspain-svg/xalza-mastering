// CPU benchmark. Audio thread: Engine::process (capture copy + peak), stereo, 256-sample blocks.
// UI thread: Analyzer push (FFT every N/4 samples) + 500-point 1/12-oct curve redrawn 30 times a second, per FFT size, at 48 kHz.
// Output CSV: part,sample_rate,fft_size,percent_of_one_core
#include "../DSP/SpectrumAnalyzerEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::spec;
    using clk = std::chrono::steady_clock;
    const int block = 256, seconds = 4;
    unsigned long long seed = 1;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
    std::printf ("part,sample_rate,fft_size,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (fs, 2);
        std::vector<float> l ((size_t) block), r ((size_t) block);
        const int blocks = (int) (fs * seconds / block);
        double el = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.2f * u(); r[(size_t) i] = 0.2f * u(); }
            float* ch[2] = { l.data(), r.data() };
            const auto t0 = clk::now(); e.process (ch, block); el += std::chrono::duration<double> (clk::now() - t0).count();
            e.capture.read ([] (const float*, const float*, int) {});
        }
        std::printf ("audio,%.0f,-,%.3f\n", fs, 100.0 * el / seconds);
    }
    const double fs = 48000.0;
    std::vector<float> l ((size_t) fs * seconds), r (l.size());
    for (size_t i = 0; i < l.size(); ++i) { l[i] = 0.2f * u(); r[i] = 0.2f * u(); }
    for (int N : { 4096, 8192, 16384, 32768 })
    {
        Analyzer a; a.prepare (fs, N); a.setAverageMs (300.0);
        const int chunk = (int) (fs / 30.0);
        double el = 0, sink = 0;
        for (size_t pos = 0; pos + (size_t) chunk <= l.size(); pos += (size_t) chunk)
        {
            const auto t0 = clk::now();
            a.push (l.data() + pos, r.data() + pos, chunk);
            for (int i = 0; i <= 500; ++i) sink += a.level (Analyzer::Curve::Average, 20.0 * std::pow (1000.0, i / 500.0), 12.0, 4.5);
            el += std::chrono::duration<double> (clk::now() - t0).count();
        }
        std::printf ("ui,%.0f,%d,%.3f\n", fs, N, 100.0 * el / seconds + 0.0 * sink);
    }
    return 0;
}
