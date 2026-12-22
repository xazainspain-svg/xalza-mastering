// The job of this plug-in: SHARE THE WORK. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SHARE THE WORK", "The slow stage holds the level and the fast stage only catches peaks, so neither works hard.", "Play the loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double top = percentile (frames (dry, 10.0), 0.97); r.set ("output", 0); r.set ("mix", 100); r.set ("s1On", 1); r.set ("s2On", 0);
        const double slow = r.search ("s1Threshold", top - 26.0, std::min (0.0, top + 4.0), 1.5, [&] (const Sound& s) { return grip (dry, s).mean; }); const double first = grip (dry, r.render()).deep;
        r.set ("s2On", 1); r.set ("s2Ratio", 3); r.set ("s2Attack", 5); r.set ("s2Release", 120);
        const double both = r.search ("s2Threshold", top - 14.0, 0.0, first + 2.0, [&] (const Sound& s) { return grip (dry, s).deep; }); r.match();
        return "Stage 1 holds " + dbText (slow) + " all the time, stage 2 adds up to " + dbText (std::max (0.0, both - first)) + " on the peaks. Output " + signedText (r.get ("output")) + " keeps the loudness.";
    }
};
} // namespace xazaui
