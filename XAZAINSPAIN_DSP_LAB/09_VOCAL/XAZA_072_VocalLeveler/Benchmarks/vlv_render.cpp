// Renders Benchmarks/results/curves.csv (static curves) and ride.csv (a vocal-like level ride through the chain).
#include "../DSP/VocalLevelerEngine.h"
#include <cstdio>
#include <string>
#include <vector>

int main (int argc, char** argv)
{
    using namespace xaza::vlv;
    const std::string dir = argc > 1 ? argv[1] : ".";
    if (auto* f = std::fopen ((dir + "/curves.csv").c_str(), "w"))
    {
        std::fprintf (f, "in_db,c0,c30,c60,c100,c60_gate45\n");
        for (int i = 0; i <= 140; ++i)
        {
            const double x = -70.0 + 0.5 * i;
            Params p; p.gateDb = -80.0;
            std::fprintf (f, "%.1f", x);
            for (double c : { 0.0, 30.0, 60.0, 100.0 }) { p.compression = c; std::fprintf (f, ",%.4f", steadyOutputDb (x, p)); }
            p.compression = 60.0; p.gateDb = -45.0; std::fprintf (f, ",%.4f\n", steadyOutputDb (x, p));
        }
        std::fclose (f);
    }
    // ride: noise "phrases" at -30, -12, -24 dBFS RMS with pauses at -65 dBFS; compression 60, gate -50, ceiling -1
    if (auto* f = std::fopen ((dir + "/ride.csv").c_str(), "w"))
    {
        const double fs = 48000.0;
        Engine e; e.prepare (fs, 480, 2); Params p; p.compression = 60.0; p.gateDb = -50.0; p.ceilingDb = -1.0; e.snapParams (p);
        const double seg[][2] = { { 0.6, -30 }, { 0.3, -65 }, { 0.6, -12 }, { 0.3, -65 }, { 0.6, -24 }, { 0.4, -65 } };
        unsigned long long s = 7;
        auto u = [&s] { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (s >> 11) / 9007199254740992.0 * 2.0 - 1.0; };
        std::fprintf (f, "t_s,in_rms_db,out_rms_db,out_peak_db\n");
        std::vector<float> l (480), r (480);
        double t = 0.0;
        for (const auto& sg : seg)
            for (int b = 0; b < (int) (sg[0] * fs / 480); ++b)
            {
                const double a = dbToGain (sg[1]) * std::sqrt (3.0);
                double si = 0, so = 0, pk = 0;
                for (int i = 0; i < 480; ++i) { l[(size_t) i] = (float) (a * u()); r[(size_t) i] = l[(size_t) i]; si += (double) l[(size_t) i] * l[(size_t) i]; }
                float* ch[2] = { l.data(), r.data() }; e.process (ch, 480);
                for (int i = 0; i < 480; ++i) { so += (double) l[(size_t) i] * l[(size_t) i]; pk = std::max (pk, (double) std::abs (l[(size_t) i])); }
                std::fprintf (f, "%.3f,%.2f,%.2f,%.2f\n", t, 10 * std::log10 (si / 480 + 1e-30), 10 * std::log10 (so / 480 + 1e-30), gainToDb (pk, -120));
                t += 480 / fs;
            }
        std::fclose (f);
    }
    return 0;
}
