// Example: a two-note phrase (A4 +30 ct, C5 -20 ct, 5.5 Hz vibrato, slow upward wander) captured, then played back with
// Pitch Centre 100 %, Pitch Drift 100 % and the second note moved up 2 semitones.
// Output CSV: time_s,sung_midi,edited_midi (detected pitch of input and output, output aligned by the latency)
#include "../DSP/NoteModel.h"
#include <cstdio>
#include <vector>

using namespace xaza::ned;

static std::vector<float> track (const std::vector<float>& x, double fs, int hop)
{
    PitchDetector d; d.prepare (fs); d.setRange (80, 1000); d.setTracking (0.5f);
    std::vector<float> out; float last = kNoPitch; int k = 0;
    for (float v : x) { if (d.push (v)) last = d.voiced ? hzToMidi (d.hz, 440.0f) : kNoPitch; if (++k % hop == 0) out.push_back (last); }
    return out;
}

int main()
{
    const double fs = 48000.0; const int n = (int) (2.1 * fs);
    std::vector<float> x ((size_t) n, 0.0f);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const bool n1 = t >= 0.1 && t < 0.9, n2 = t >= 1.1 && t < 1.9;
        if (! n1 && ! n2) continue;
        const double m = (n1 ? 69.3 : 71.8) + 0.3 * std::fmod (t, 1.0) + 0.2 * std::sin (detail::twoPi * 5.5 * t);
        ph += 440.0 * std::exp2 ((m - 69.0) / 12.0) / fs; ph -= std::floor (ph);
        double v = 0; for (int h = 1; h <= 12; ++h) v += std::sin (detail::twoPi * h * ph) / (h * h);
        x[(size_t) i] = (float) (0.3 * v);
    }
    TuneEngine e; e.settings.mode = 1; e.prepare (fs, 1);
    auto run = [&] { auto y = x; for (int i = 0; i < n; i += 480) { e.setHostPosition (true, i / fs); float* p = y.data() + i; e.process (&p, 1, std::min (480, n - i), 1.0f, 1.0f); } return y; };
    e.settings.capture = true; run();
    auto notes = segmentNotes (e.graph);
    if (notes.size() > 1) notes[1].shift = std::round (notes[1].center) + 2.0f - notes[1].center;
    e.settings.capture = false; applyEdits (e.graph, notes, { 1.0f, 1.0f }); e.reset();
    auto y = run();
    y.erase (y.begin(), y.begin() + e.getLatency()); y.resize ((size_t) n, 0.0f);
    const int hop = 480;
    const auto a = track (x, fs, hop), b = track (y, fs, hop);
    std::printf ("time_s,sung_midi,edited_midi\n");
    for (size_t i = 0; i < a.size(); ++i) std::printf ("%.3f,%.3f,%.3f\n", (double) (i + 1) * hop / fs, a[i], b[i]);
    return 0;
}
