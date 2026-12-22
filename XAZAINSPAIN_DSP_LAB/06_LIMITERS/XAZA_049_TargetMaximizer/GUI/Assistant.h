// The job of this plug-in: HIT THE TARGET. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "HIT THE TARGET", "Reaches the LUFS of the Target knob with each style and keeps the one that costs least.", "Choose Target, then play the loudest part.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double goal = r.get ("target"), was = loudness (dry), hit = punch (dry); r.set ("auto", 0);
        if (was > goal + 0.5) return "The track is already at " + String (was, 1) + " LUFS, above your target of " + String (goal, 1) + ". Lower the Target knob or the track.";
        double at[3] {}, cost[3] {}, got[3] {};
        const int best = r.choose ("style", 3, [&] (int i) { got[i] = r.search ("gain", 0.0, 24.0, goal, [] (const Sound& s) { return loudness (s); }, 6); at[i] = r.get ("gain"); const auto s = r.render(); return cost[i] = added (dry, s) + std::max (0.0, hit - punch (s)) + 5.0 * std::abs (got[i] - goal); });
        r.set ("gain", at[best]); const auto out = r.render();
        return r.text ("style") + " gets to " + String (got[best], 1) + " LUFS (target " + String (goal, 1) + ") with gain " + signedText (at[best]) + ". Distortion " + dbText (-added (dry, out), 0) + " below the music, hits " + dbText (std::max (0.0, hit - punch (out))) + " softer" + (got[best] < goal - 0.5 ? ". It cannot go further without a louder source." : ".");
    }
};
} // namespace xazaui
