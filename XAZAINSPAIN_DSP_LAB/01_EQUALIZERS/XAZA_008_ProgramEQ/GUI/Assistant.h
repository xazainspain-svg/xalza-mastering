// The job of this plug-in: ADD WEIGHT, NOT MUD. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "ADD WEIGHT, NOT MUD", "Finds the note of the kick, 808 or bass and lifts it while the boxy zone above stays put.", "Play the kick or bass.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double f = tone (r.in, 26.0, 160.0); if (f <= 0.0) return "I hear no low note between 26 and 160 Hz to give weight to.";
        const auto dry = spectrum (r.excerpt(), 14); auto rise = [&] (const Sound& s, double a, double b) { return spectrum (s, 14).level (a, b) - dry.level (a, b); };
        r.set ("output", 0); r.set ("lowFreq", r.nearest ("lowFreq", std::min (f, 100.0))); double best = 1.0e9, boost = 0, cut = 0;
        for (double c : { 0.0, 1.5, 3.0, 4.5 }) { r.set ("lowAtten", c); r.search ("lowBoost", 0.0, 10.0, 3.0, [&] (const Sound& s) { return rise (s, f / 1.2, f * 1.2); }, 4); const auto out = r.render(); const double cost = 2.0 * std::abs (rise (out, f / 1.2, f * 1.2) - 3.0) + std::max (0.0, rise (out, 220.0, 420.0)); if (cost < best) { best = cost; boost = r.get ("lowBoost"); cut = c; } }
        r.set ("lowBoost", boost); r.set ("lowAtten", cut); const auto out = r.render(); const double weight = rise (out, f / 1.2, f * 1.2), mud = rise (out, 220.0, 420.0); r.match();
        return "The note is " + note (f) + " (" + hzText (f) + "). Boost " + String (boost, 1) + " with Atten " + String (cut, 1) + ": weight " + signedText (weight) + ", 220 to 420 Hz " + signedText (mud) + ", same loudness.";
    }
};
} // namespace xazaui
