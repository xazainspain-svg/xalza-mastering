// The job of this plug-in: LOUD, NOT DULL. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LOUD, NOT DULL", "Finds the band link that keeps your tone when the limiter pushes hard.", "Play the loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double was = loudness (dry), room = std::max (0.0, r.get ("ceiling") - peak (dry));
        r.search ("input", 0.0, 24.0, was + room + 4.0, [] (const Sound& s) { return loudness (s); }, 5); double cost[5] {}; const double tries[] = { 0, 25, 50, 75, 100 }; int best = 0, worst = 0;
        for (int i = 0; i < 5; ++i) { r.set ("spectral", tries[i]); const auto s = r.render(); cost[i] = toneShift (dry, s) + 0.1 * std::max (0.0, added (dry, s) + 35.0); if (cost[i] < cost[best]) best = i; if (cost[i] > cost[worst]) worst = i; }
        r.set ("spectral", tries[best]); const double is = r.search ("input", 0.0, 24.0, was + room + 4.0, [] (const Sound& s) { return loudness (s); }, 5); const double shift = toneShift (dry, r.render());
        return "Spectral " + r.text ("spectral") + " keeps the tone best: " + String (was, 1) + " -> " + String (is, 1) + " LUFS and the balance moves only " + dbText (shift, 2) + " per band. The worst setting was " + num (tries[worst], 0) + " %.";
    }
};
} // namespace xazaui
