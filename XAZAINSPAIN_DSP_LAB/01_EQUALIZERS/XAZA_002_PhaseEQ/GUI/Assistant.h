// The job of this plug-in: CUT THE RUMBLE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "CUT THE RUMBLE", "Removes what lies under the lowest note, in the phase mode that suits the material.", "Play a part with the bass in.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in, 14); const double low = tone (r.in, 28.0, 220.0);
        if (low <= 0.0) return "There is no low tone to protect, so I left the filter as it was.";
        double first = low; for (double f = low / 1.26; f > 26.0; f /= 1.26) if (sp.around (f) > sp.around (low) - 14.0) first = f;   // a lower note may be a little softer
        const double cut = std::clamp (first * 0.68, 18.0, 150.0); const bool sharp = punch (r.in) > 9.0; const double before = sp.level (4.0, cut * 0.8);
        r.set ("b1Type", 3); r.set ("b1Freq", cut); r.set ("b1Slope", 1); r.set ("b1Q", 0.707); r.set ("b1Route", 0); r.set ("b1On", 1); r.set ("mode", sharp ? 0 : 1);
        const double after = spectrum (r.render(), 14).level (4.0, cut * 0.8), was = spectrum (r.excerpt(), 14).level (4.0, cut * 0.8);
        return "Lowest note " + note (first) + " (" + hzText (first) + "). Low cut at " + hzText (cut) + ", " + (sharp ? "Minimum phase so the hits keep a clean start" : "Linear phase so nothing shifts") + ". Rumble " + (before < -75.0 ? "was already very low." : signedText (after - was) + ".");
    }
};
} // namespace xazaui
