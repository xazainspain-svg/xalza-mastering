// XAZA Echo Delay - render data for curves.png (MEDIDO):
//  render.csv: hz, predicted and measured level (dB) of repeats 1, 2 and 4 (Tape, low cut 150 Hz, high cut 4 kHz, feedback 0.7)
//  ir.csv: ms, left, right of the Ping-Pong impulse response (Tape, 250 ms, feedback 0.6, wow/flutter 0.4)
#include "../DSP/EchoDelayEngine.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace xaza::ech;

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double fs = 48000.0;
    Settings s; s.character = Character::Tape; s.drive = 0.0f; s.lowCut = 150.0f; s.highCut = 4000.0f; s.feedback = 0.7f;
    s.wow = s.flutter = 0.0f; s.timeMsL = 50.0f; s.mix = 1.0f;
    FILE* f = std::fopen ((dir + "/render.csv").c_str(), "w");
    std::fprintf (f, "hz,pred1,meas1,pred2,meas2,pred4,meas4\n");
    for (double hz : { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0, 12800.0 })
    {
        std::vector<float> l ((size_t) (0.3 * fs), 0.0f);
        for (size_t i = 0; i < (size_t) (0.04 * fs); ++i) l[i] = 0.01f * (float) std::sin (2 * xaza::dsp::pi * hz * i / fs);
        std::vector<float> in = l, r = l;
        EchoEngine e; e.prepare (fs); e.setSettings (s); e.reset(); e.process (l.data(), r.data(), (int) l.size());
        auto rms = [&] (const std::vector<float>& v, double t0) { double a = 0; for (size_t i = (size_t) ((t0 + 0.012) * fs); i < (size_t) ((t0 + 0.032) * fs); ++i) a += (double) v[i] * v[i]; return std::sqrt (a); };
        std::fprintf (f, "%.0f", hz);
        for (int k : { 1, 2, 4 })
            std::fprintf (f, ",%.3f,%.3f", k * EchoEngine::passDb (s, hz, fs) + (k - 1) * 20 * std::log10 (s.feedback), 20 * std::log10 (rms (l, 0.05 * k) / rms (in, 0.0)));
        std::fprintf (f, "\n");
    }
    std::fclose (f);
    Settings p; p.mode = Mode::PingPong; p.character = Character::Tape; p.timeMsL = 250.0f; p.feedback = 0.6f; p.wow = p.flutter = 0.4f; p.mix = 1.0f;
    std::vector<float> l ((size_t) (2.0 * fs), 0.0f), r = l; l[0] = r[0] = 1.0f;
    EchoEngine e; e.prepare (fs); e.setSettings (p); e.reset(); e.process (l.data(), r.data(), (int) l.size());
    f = std::fopen ((dir + "/ir.csv").c_str(), "w");
    std::fprintf (f, "ms,left,right\n");
    for (size_t i = 0; i < l.size(); i += 4) std::fprintf (f, "%.3f,%.6f,%.6f\n", i / fs * 1000, l[i], r[i]);
    std::fclose (f);
    std::printf ("[MEDIDO] render written\n");
    return 0;
}
