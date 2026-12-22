// The job of this plug-in: FIND THE HARSH ZONE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FIND THE HARSH ZONE", "Locates the ringing between 1 and 12 kHz and works only there, only as deep as needed.", "Play the harshest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto b = bumps (spectrum (r.in), 900.0, 12000.0, 3.0, 5); if (b.empty()) return "Nothing rings between 1 and 12 kHz. Leave it off for this sound.";
        double lo = 20000.0, hi = 0.0; for (const auto& x : b) { lo = std::min (lo, x.hz); hi = std::max (hi, x.hz); } r.set ("low", lo / 1.5); r.set ("high", std::min (20000.0, hi * 1.5));
        r.set ("amount", 100); r.set ("selectivity", 3); r.set ("mix", 100); r.set ("detection", 0);
        const auto dry = r.excerpt(); const auto ds = spectrum (dry); const double f = b[0].hz, was = excessAt (ds, f);
        const double is = r.search ("depth", 0.0, 18.0, was * 0.5, [&] (const Sound& s) { return excessAt (spectrum (s), f); }, 5);
        const double low = spectrum (r.render()).level (80.0, lo / 2.0) - ds.level (80.0, lo / 2.0);
        return "Worst ring at " + hzText (f) + ", " + dbText (was) + " over its surroundings, now " + dbText (is) + ". Working from " + r.text ("low") + " to " + r.text ("high") + " with depth " + r.text ("depth") + "; below that the sound moves " + dbText (std::abs (low)) + ".";
    }
};
} // namespace xazaui
