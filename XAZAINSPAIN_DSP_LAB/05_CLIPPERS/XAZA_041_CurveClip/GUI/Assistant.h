// The job of this plug-in: BEST CURVE FOR THIS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "BEST CURVE FOR THIS", "Tries the four curves at the same extra loudness and keeps the one that distorts least.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.0); const auto dry = r.excerpt(); const double was = loudness (dry), room = r.get ("ceiling") - peak (dry); r.set ("match", 0); r.set ("output", 0); double at[4] {}, cost[4] {};
        const int best = r.choose ("shape", 4, [&] (int i) { r.search ("input", std::max (0.0, room - 3.0), std::min (24.0, std::max (0.0, room) + 12.0), was + std::max (0.0, room) + 2.0, [] (const Sound& s) { return loudness (s); }, 5); at[i] = r.get ("input"); return cost[i] = added (dry, r.render()); });
        r.set ("input", at[best]); const char* n[] = { "Hard", "Cubic", "Tanh", "Algebraic" }; const int worst = (int) (std::max_element (cost, cost + 4) - cost);
        return String (n[best]) + " is the cleanest curve here: distortion " + dbText (-cost[best], 0) + " below the music against " + dbText (-cost[worst], 0) + " with " + n[worst] + ", all equally loud. Input " + signedText (at[best]) + ", " + String (loudness (r.render()), 1) + " LUFS.";
    }
};
} // namespace xazaui
