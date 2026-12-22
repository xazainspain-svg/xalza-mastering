// The job of this plug-in: KEEP THE SNAP. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "KEEP THE SNAP", "Squeezes the body of the drums and lets the first instant of every hit through.", "Play the drums.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto h = hits (r.in), here = hits (dry); const double gap = gapBetween (h), was = snap (dry, here);
        if (h.size() < 3) return "I need a few clear hits. Play a drum loop or a percussive part.";
        r.set ("ratio", 0); r.set ("attack", 800); r.set ("release", std::clamp (gap * 350.0, 60.0, 600.0)); r.set ("mix", 100); r.set ("output", 0);
        const double is = r.search ("input", 0.0, 36.0, 6.0, [&] (const Sound& s) { return grip (dry, s, r.get ("input")).deep; });
        if (snap (r.render(), here) < was - 1.5) r.search ("mix", 20.0, 100.0, was - 1.5, [&] (const Sound& s) { return snap (s, here); }); r.match(); const auto out = r.render();
        return "Input " + r.text ("input") + " takes " + dbText (is) + " off the loudest hits, blended at " + r.text ("mix") + ". Slowest attack, and " + r.text ("release") + " of release fits the gap between hits. First instant over the body: " + dbText (was) + " -> " + dbText (snap (out, here)) + ".";
    }
};
} // namespace xazaui
