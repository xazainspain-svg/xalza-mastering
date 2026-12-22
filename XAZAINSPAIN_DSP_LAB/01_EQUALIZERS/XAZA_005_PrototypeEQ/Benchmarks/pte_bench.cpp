// CPU benchmark (stereo, 256-sample blocks, 8 bands on): typical (12-24 dB/oct cuts, Stereo), steep (two 48 dB/oct cuts),
// routed (steep + Left / Mid / Side bands, so the signal changes domain several times per sample).
// Output CSV: config,sample_rate,ns_per_stereo_frame,percent_of_one_core
#include "../DSP/PrototypeEqEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::pte;
    const int block = 256, seconds = 4;
    std::printf ("config,sample_rate,ns_per_stereo_frame,percent_of_one_core\n");
    const char* names[] = { "typical", "steep48", "steep48_routed" };
    for (int cfg = 0; cfg < 3; ++cfg)
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Params p;
            const BandType types[] = { BandType::LowCut, BandType::LowShelf, BandType::Bell, BandType::Bell, BandType::Notch, BandType::Bell, BandType::HighShelf, BandType::HighCut };
            const double freqs[] = { 30, 120, 400, 2500, 50, 6000, 9000, 20000 };
            const Route routes[] = { Route::Stereo, Route::Left, Route::Stereo, Route::Mid, Route::Stereo, Route::Side, Route::Right, Route::Stereo };
            for (int b = 0; b < numBands; ++b)
            {
                auto& d = p.bands[(size_t) b];
                d.on = true; d.type = types[b]; d.freq = freqs[b]; d.gainDb = b % 2 ? 1.5 : -1.0; d.q = 1.2;
                d.order = cfg == 0 ? (b == 0 ? 2 : 4) : 8;
                d.proto = b == 0 ? Proto::Bessel : Proto::Chebyshev;
                if (cfg == 2) d.route = routes[b];
            }
            Engine e; e.prepare (fs, block, 2); e.snapParams (p);
            unsigned long long seed = 1;
            auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (float) ((double) (seed >> 11) / 9007199254740992.0 - 0.5); };
            std::vector<float> l ((size_t) block), r ((size_t) block);
            const int blocks = (int) (fs * seconds / block);
            double el = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i) { l[(size_t) i] = 0.4f * u(); r[(size_t) i] = 0.4f * u(); }
                float* ch[2] = { l.data(), r.data() };
                const auto t0 = std::chrono::steady_clock::now();
                e.process (ch, block);
                el += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            }
            std::printf ("%s,%.0f,%.1f,%.3f\n", names[cfg], fs, el / ((double) blocks * block) * 1e9, 100.0 * el / seconds);
        }
    return 0;
}
