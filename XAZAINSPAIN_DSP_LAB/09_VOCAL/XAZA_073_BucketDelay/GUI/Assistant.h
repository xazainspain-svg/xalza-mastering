// The job of this plug-in: ECHO IN THE GAPS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "ECHO IN THE GAPS", "Finds the delay time whose repeats fall where the voice is silent.", "Play a phrase of the voice or lead.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        auto e = frames (r.in, 10.0); const double top = percentile (e, 0.97); for (auto& v : e) v = std::max (0.0, v - (top - 24.0)); double all = 0; for (double v : e) all += v * v;
        if (all < 1.0) return "I heard too little to find the gaps."; double best = 1.0e9, worst = 0; int at = 30;
        for (int d = 12; d <= 90; ++d) { double c = 0; for (int k = 1; k <= 3; ++k) { double x = 0, y = 1.0e-9; for (size_t i = 0; i + (size_t) (d * k) < e.size(); ++i) { x += e[i] * e[i + (size_t) (d * k)]; y += e[i] * e[i]; } c += x / y * (k == 1 ? 1.0 : k == 2 ? 0.4 : 0.16); } if (c < best) { best = c; at = d; } worst = std::max (worst, c); }
        r.set ("sync", 0); r.set ("timeL", at * 10.0); r.set ("timeR", at * 10.0); r.set ("mode", 0); r.set ("feedback", 35);
        return "Repeats every " + msText (at * 10.0) + " meet the voice least: " + num (100.0 * best / 1.56, 0) + " % overlap against " + num (100.0 * worst / 1.56, 0) + " % at the worst time. The echo answers in the pauses instead of covering the words.";
    }
};
} // namespace xazaui
