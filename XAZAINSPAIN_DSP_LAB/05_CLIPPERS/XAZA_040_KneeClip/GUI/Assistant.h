// The job of this plug-in: CLIP ONLY THE HITS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "CLIP ONLY THE HITS", "Puts the ceiling between the body and the hits, so only the tips are cut.", "Play the drums or the beat.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); std::vector<double> t; { const int n = (int) (dry.rate * 0.002); for (int at = 0; at + n < dry.size(); at += n) t.push_back (peak (dry.cut (at, n))); }
        const double p = peak (dry), body = percentile (t, 0.975), cut = std::clamp (p - body, 0.5, 5.0), gain = std::clamp (-1.0 - (p - cut), 0.0, 24.0);
        r.set ("input", gain); r.set ("ceiling", std::clamp (p + gain - cut, -12.0, 0.0)); r.set ("knee", 25); r.set ("asym", 0); r.set ("guard", 1); r.set ("mix", 100); r.set ("output", 0);
        const auto out = r.render(); double touched = 0; for (double v : t) touched += v > p - cut ? 1 : 0;
        return "Ceiling " + r.text ("ceiling") + (gain > 0.05 ? " after " + signedText (gain) + " of input" : String()) + ": the tips lose " + dbText (cut) + " and only " + String (100.0 * touched / (double) std::max<size_t> (1, t.size()), 1) + " % of the time is touched. Peaks over the body: " + dbText (crest (dry)) + " -> " + dbText (crest (out)) + ".";
    }
};
} // namespace xazaui
