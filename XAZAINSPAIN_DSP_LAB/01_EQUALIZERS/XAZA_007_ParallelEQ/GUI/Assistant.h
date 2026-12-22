// The job of this plug-in: FILL THE HOLES. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FILL THE HOLES", "Finds the zones where the sound is empty and lifts them; it never cuts.", "Play the full part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in); struct Hole { double hz, depth; }; std::vector<Hole> all; auto dens = [&] (double f) { return sp.around (f, 0.5) - db (f / 100.0); };
        for (double f = 90.0; f < 12000.0; f *= 1.122) { const double d = 0.5 * (std::max (dens (f / 2.0), dens (f / 2.8)) + std::max (dens (f * 2.0), dens (f * 2.8))) - dens (f); if (d > 3.0 && sp.around (f, 0.5) > sp.total() - 50.0) all.push_back ({ f, d }); }
        std::sort (all.begin(), all.end(), [] (const Hole& a, const Hole& b) { return a.depth > b.depth; }); String list; int n = 0; double one = 0;
        for (const auto& h : all)
        {
            if (n == 2 || (n == 1 && std::abs (std::log2 (h.hz / one)) < 1.2)) continue; if (n == 0) one = h.hz; const String b = "b" + String (2 + n++); const double g = std::clamp (h.depth * 0.6, 1.5, 5.0);
            r.set (b + "Type", 0); r.set (b + "Freq", h.hz); r.set (b + "Q", 0.9); r.set (b + "Gain", g); r.set (b + "On", 1); list << (n > 1 ? " and " : "") << hzText (h.hz) << " " << signedText (g);
        }
        if (n == 0) return "I found no empty zone: every range is close to its neighbours.";
        r.match(); return "Empty zone" + String (n > 1 ? "s" : "") + " lifted in parallel: " + list + ". Output " + signedText (r.get ("output")) + " keeps the loudness the same.";
    }
};
} // namespace xazaui
