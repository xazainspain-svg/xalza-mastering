// The job of this plug-in: CRUSH IN PARALLEL. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "CRUSH IN PARALLEL", "Crushes a copy completely and blends in just enough of it to add body under the hits.", "Play the drums or the full beat.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); auto body = [] (const Sound& s) { const auto e = frames (s, 30.0); return percentile (e, 0.4) - percentile (e, 0.97); }; const double was = body (dry);
        r.set ("ratio", 7); r.set ("attack", 3); r.set ("release", 140); r.set ("detector", 1); r.set ("mix", 100); r.set ("output", 0);
        const double deep = r.search ("input", 0.0, 30.0, 14.0, [&] (const Sound& s) { return grip (dry, s, r.get ("input")).deep; }, 5); r.match();
        const double is = r.search ("mix", 0.0, 100.0, was + 5.0, body); r.match();
        return "The crushed copy loses " + dbText (deep, 0) + "; I blended in " + r.text ("mix") + ". What sounds between the hits lies " + dbText (-is) + " under them instead of " + dbText (-was) + ", at the same loudness.";
    }
};
} // namespace xazaui
