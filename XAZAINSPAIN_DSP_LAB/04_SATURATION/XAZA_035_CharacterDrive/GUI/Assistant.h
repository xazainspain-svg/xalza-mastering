// The job of this plug-in: DIRT WITHOUT FIZZ. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "DIRT WITHOUT FIZZ", "Finds real grit and then removes the harsh top that distortion always leaves.", "Play the track.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.5); const auto dry = r.excerpt(); r.set ("mix", 100); r.set ("output", 0); r.set ("lowCut", 20); r.set ("highCut", 20000); r.set ("tone", 0);
        const double is = r.search ("drive", 0.0, 36.0, -17.0, [&] (const Sound& s) { return added (dry, s); });
        auto fizz = [] (const Sound& s) { const auto sp = spectrum (s); return sp.level (6000.0, 18000.0) - sp.level (200.0, 4000.0); };
        const double own = fizz (dry), raw = fizz (r.render()); double now = raw; if (raw > own + 1.0) now = r.search ("highCut", 3000.0, 20000.0, own + 1.0, fizz); r.match();
        return "Drive " + r.text ("drive") + " in " + r.text ("style") + ": grit " + dbText (-is, 0) + " below the sound. " + (raw > own + 1.0 ? "The distortion raised the top by " + dbText (raw - own) + "; High Cut " + r.text ("highCut") + " leaves " + signedText (now - own) + "." : String ("It adds no extra fizz, so High Cut stays open."));
    }
};
} // namespace xazaui
