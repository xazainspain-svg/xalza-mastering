// The job of this plug-in: MONO-SAFE BASS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "MONO-SAFE BASS", "Narrows only the bass that would vanish on a club or phone speaker.", "Play the part with the widest bass.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double f[] = { 60, 120, 250 }; for (int i = 0; i < 3; ++i) r.set ("f" + String (i + 1), f[i]);
        const double edge[] = { 20, 60, 120, 250 }, goal[] = { 0.05, 0.15, 0.6 }; String list; const double was = monoLoss (band (dry, 25.0, 250.0));
        r.set ("w4", 100); for (int i = 0; i < 3; ++i) { const String w = "w" + String (i + 1); r.set (w, 100); }
        for (int i = 0; i < 3; ++i) { const String w = "w" + String (i + 1); r.search (w, 0.0, 100.0, goal[i], [&] (const Sound& s) { return monoLoss (band (s, edge[i], edge[i + 1])); }, 6); if (r.get (w) > 97.0) r.set (w, 100); list << (i > 0 ? " / " : "") << num (r.get (w), 0); }
        const double is = monoLoss (band (r.render(), 25.0, 250.0));
        if (was < 0.1) return "The bass is already mono-safe: below 250 Hz it loses only " + dbText (was, 2) + " in mono. Widths stay at " + list + " %.";
        return "In mono your bass lost " + dbText (was) + "; now it loses " + dbText (is, 2) + ". Width below 60 / 120 / 250 Hz: " + list + " %. Everything above 250 Hz stays as wide as it was.";
    }
};
} // namespace xazaui
