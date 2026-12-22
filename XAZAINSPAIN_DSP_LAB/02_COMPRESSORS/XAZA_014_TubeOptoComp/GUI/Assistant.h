// The job of this plug-in: EVEN BASS NOTES. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "EVEN BASS NOTES", "Makes every note of a bass line weigh the same without losing the pluck.", "Play the bass line.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useWholeTake(); const double was = spread (r.excerpt(), 120.0), gap = gapBetween (hits (r.in, 6.0)); if (was < 2.0) return "The notes already differ by only " + dbText (was) + ". Leave it as it is.";
        const double top = percentile (frames (r.excerpt(), 10.0), 0.97); r.set ("ratio", 4); r.set ("attack", 28); r.set ("release", gap > 0.0 ? std::clamp (gap * 170.0, 80.0, 400.0) : 150.0);
        r.set ("scHpf", 0); r.set ("output", 0); r.set ("mix", 100);
        double is = r.search ("threshold", top - 24.0, std::min (0.0, top + 2.0), was * 0.6, [] (const Sound& s) { return spread (s, 120.0); }); auto g = grip (r.excerpt(), r.render());
        if (g.mean > 7.0) { r.search ("threshold", r.get ("threshold"), std::min (0.0, top + 2.0), 7.0, [&] (const Sound& s) { return grip (r.excerpt(), s).mean; }); const auto s = r.render(); g = grip (r.excerpt(), s); is = spread (s, 120.0); }
        r.match();
        return "Difference between notes " + dbText (was) + " -> " + dbText (is) + ". The attack lets 28 ms of pluck through and the release (" + r.text ("release") + ") ends before the next note. Holding " + dbText (g.mean) + ".";
    }
};
} // namespace xazaui
