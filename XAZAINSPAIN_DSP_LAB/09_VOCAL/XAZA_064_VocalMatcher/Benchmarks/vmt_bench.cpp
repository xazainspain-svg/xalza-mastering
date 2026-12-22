// CPU of the vocal matcher: stereo playback with maps that shift time, pitch (+-1 st) and level every frame, 512-sample
// blocks, 20 s; plus the time of the DTW alignment of a 3-minute take (250 ms range).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core   and   dtw_3min,...,milliseconds
#include "../DSP/VocalMatcherEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace xaza::vmt;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const int block = 512, n = (int) (20.0 * fs) / block * block;
        std::vector<float> x ((size_t) n); for (auto& v : x) v = u (rng);
        MatchEngine e; e.prepare (fs, 2, 250.0);
        AlignResult r; r.f0 = 0; r.offset.assign ((size_t) (25 * kFps), 0.0f);
        r.pitch.assign (r.offset.size(), 0.0f); r.gain.assign (r.offset.size(), 0.0f);
        for (size_t i = 0; i < r.offset.size(); ++i) { r.offset[i] = 10.0f * (float) std::sin (0.01 * (double) i); r.pitch[i] = (float) std::sin (0.013 * (double) i); r.gain[i] = 3.0f * (float) std::sin (0.02 * (double) i); }
        e.setMap (r);
        std::vector<float> l ((size_t) block), rr ((size_t) block);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < n / block; ++b)
        {
            for (int i = 0; i < block; ++i) l[(size_t) i] = rr[(size_t) i] = x[(size_t) (b * block + i)];
            float* ch[2] = { l.data(), rr.data() };
            e.process (ch, 2, nullptr, 0, block, (int64_t) b * block, true, false, { 1, 1, 1 });
        }
        const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / n;
        std::printf ("playback_time_pitch_level,%.0f,%.1f,%.3f\n", fs, ns, ns * fs / 1.0e7);
    }
    Capture c;
    std::uniform_int_distribution<int> code (60, 200);
    for (int f = 0; f < 18000; ++f) { float g[kBands], d[kBands]; for (int b = 0; b < kBands; ++b) { g[b] = (float) code (rng) * 0.5f - 110.0f; d[b] = g[b]; } c.store (f, g, d, 60.0f, 60.3f); }
    AlignSettings s; s.maxShiftFrames = 25;
    const auto t0 = std::chrono::steady_clock::now();
    const auto r = computeAlignment (c, s);
    std::printf ("dtw_3min_250ms,-,-,%.0f ms (offset frames %zu)\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(), r.offset.size());
    return 0;
}
