// XAZA Bucket Delay - render data for curves.png (MEDIDO):
//  render.csv: hz, predicted and measured level (dB) of the first echo for 100 / 300 / 900 ms (4096 line, linear)
//  ir.csv: ms, left, right of a Ping-Pong impulse response (4096 line, 250 ms, feedback 0.6, drive 0.3, 6 cents)
#include "../DSP/BucketDelayEngine.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace xaza::bbd;

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double fs = 48000.0;
    FILE* f = std::fopen ((dir + "/render.csv").c_str(), "w");
    std::fprintf (f, "hz,pred100,meas100,pred300,meas300,pred900,meas900\n");
    for (double hz : { 50.0, 100.0, 200.0, 400.0, 600.0, 800.0, 1200.0, 1600.0, 2400.0, 3200.0, 4800.0, 6400.0, 9600.0, 12800.0 })
    {
        std::fprintf (f, "%.0f", hz);
        for (float ms : { 100.0f, 300.0f, 900.0f })
        {
            Settings s; s.stages = Stages::Medium; s.drive = 0.0f; s.lowCut = 20.0f; s.feedback = 0.0f; s.modCents = 0.0f; s.timeMsL = ms; s.mix = 1.0f;
            const int n = (int) ((ms * 0.001 + 0.5) * fs);
            std::vector<float> l ((size_t) n), r;
            for (int i = 0; i < n; ++i) l[(size_t) i] = 0.25f * (float) std::sin (2 * xaza::dsp::pi * hz * i / fs);
            r = l;
            BucketEngine e; e.prepare (fs); e.setSettings (s); e.reset(); e.process (l.data(), r.data(), n);
            double c = 0, si = 0; const int a = n - (int) (0.25 * fs);
            for (int i = a; i < n; ++i) { const double w = 2 * xaza::dsp::pi * hz * i / fs; c += l[(size_t) i] * std::cos (w); si += l[(size_t) i] * std::sin (w); }
            const double amp = 2 * std::sqrt (c * c + si * si) / (n - a);
            std::fprintf (f, ",%.3f,%.3f", BucketEngine::passDb (s, hz, fs), 20 * std::log10 (amp / 0.25 + 1e-12));
        }
        std::fprintf (f, "\n");
    }
    std::fclose (f);
    Settings p; p.mode = Mode::PingPong; p.timeMsL = 250.0f; p.feedback = 0.6f; p.drive = 0.3f; p.modCents = 6.0f; p.mix = 1.0f;
    std::vector<float> l ((size_t) (2.0 * fs), 0.0f), r = l; l[0] = r[0] = 1.0f;
    BucketEngine e; e.prepare (fs); e.setSettings (p); e.reset(); e.process (l.data(), r.data(), (int) l.size());
    f = std::fopen ((dir + "/ir.csv").c_str(), "w");
    std::fprintf (f, "ms,left,right\n");
    for (size_t i = 0; i < l.size(); i += 4) std::fprintf (f, "%.3f,%.6f,%.6f\n", i / fs * 1000, l[i], r[i]);
    std::fclose (f);
    std::printf ("[MEDIDO] render written\n");
    return 0;
}
