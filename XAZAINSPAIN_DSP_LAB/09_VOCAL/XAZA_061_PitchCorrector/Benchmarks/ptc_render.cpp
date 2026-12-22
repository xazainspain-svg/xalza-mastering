// Example: a harmonic tone gliding 425 -> 455 Hz with 5 Hz / 30 ct vibrato, C major, retune 0 / 50 ms and Hard Tune.
// Output CSV: time_s,input_midi,out_retune0,out_retune50,out_hard (detected pitch of each signal, MIDI note numbers)
#include "../DSP/PitchCorrectorEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::ptc;

static std::vector<float> make (double fs, int n)
{
    std::vector<float> x ((size_t) n);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double hz = (425.0 + 30.0 * i / n) * std::exp2 (0.3 * std::sin (detail::twoPi * 5.0 * i / fs) / 12.0);
        ph += hz / fs; ph -= std::floor (ph);
        double v = 0; for (int h = 1; h <= 12; ++h) v += std::sin (detail::twoPi * h * ph) / (h * h);
        x[(size_t) i] = (float) (0.3 * v);
    }
    return x;
}

static std::vector<float> track (const std::vector<float>& x, double fs, int hop)
{
    PitchDetector d; d.prepare (fs); d.setRange (80, 1000); d.setTracking (0.5f);
    std::vector<float> out; float last = kNoPitch; int k = 0;
    for (float v : x) { if (d.push (v)) last = d.estimate.voiced ? hzToMidi (d.estimate.hz, 440.0f) : kNoPitch; if (++k % hop == 0) out.push_back (last); }
    return out;
}

int main()
{
    const double fs = 48000.0; const int n = (int) (2.0 * fs), hop = 480;
    const auto x = make (fs, n);
    std::vector<std::vector<float>> outs;
    for (int cfg = 0; cfg < 3; ++cfg)
    {
        TuneEngine e; e.settings.scale = 1; e.settings.retuneMs = cfg == 1 ? 50.0f : 0.0f; e.settings.hardTune = cfg == 2; e.prepare (fs, 1);
        auto y = x;
        for (int i = 0; i < n; i += 480) { float* p = y.data() + i; e.process (&p, 1, std::min (480, n - i), 1.0f, 1.0f); }
        y.erase (y.begin(), y.begin() + e.getLatency());   // align with the input
        y.resize ((size_t) n, 0.0f);
        outs.push_back (track (y, fs, hop));
    }
    const auto in = track (x, fs, hop);
    std::printf ("time_s,input_midi,out_retune0,out_retune50,out_hard\n");
    for (size_t i = 0; i < in.size(); ++i)
        std::printf ("%.3f,%.3f,%.3f,%.3f,%.3f\n", (double) (i + 1) * hop / fs, in[i], outs[0][i], outs[1][i], outs[2][i]);
    return 0;
}
