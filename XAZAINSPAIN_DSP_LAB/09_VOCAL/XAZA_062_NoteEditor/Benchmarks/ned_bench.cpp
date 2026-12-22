// CPU of the note editor playback (stereo, 512-sample blocks, 20 s): a sung-like tone captured once, then played back
// with every frame edited (+0.3 st) so the shifter runs all the time.
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/NoteModel.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace xaza::ned;

int main()
{
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const int block = 512, n = (int) (20.0 * fs) / block * block;
        std::vector<float> x ((size_t) n);
        double ph = 0;
        for (int i = 0; i < n; ++i)
        {
            const double hz = 220.0 * std::exp2 ((0.3 + 0.2 * std::sin (detail::twoPi * 5.0 * i / fs)) / 12.0);
            ph += hz / fs; ph -= std::floor (ph);
            double v = 0; for (int h = 1; h <= 12; ++h) v += std::sin (detail::twoPi * h * ph) / (h * h);
            x[(size_t) i] = (float) (0.3 * v);
        }
        TuneEngine e; e.settings.mode = 1; e.prepare (fs, 2);
        auto pass = [&] (bool timed)
        {
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < n / block; ++b)
            {
                for (int i = 0; i < block; ++i) l[(size_t) i] = r[(size_t) i] = x[(size_t) (b * block + i)];
                float* ch[2] = { l.data(), r.data() };
                e.setHostPosition (true, (double) b * block / fs);
                e.process (ch, 2, block, 1.0f, 1.0f);
            }
            return timed ? std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / n : 0.0;
        };
        e.settings.capture = true; pass (false);
        e.settings.capture = false;
        for (int f = 0; f < e.graph.numFrames(); ++f) e.graph.setEdit (f, 0.3f);
        e.reset();
        const double ns = pass (true);
        std::printf ("playback_edited,%.0f,%.1f,%.3f\n", fs, ns, ns * fs / 1.0e7);
    }
    return 0;
}
