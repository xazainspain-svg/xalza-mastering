// The job of this plug-in: LEVEL WITHOUT PUMPING. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LEVEL WITHOUT PUMPING", "Brings loud and soft moments closer with times taken from the music itself.", "Play from a soft to a loud part.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useWholeTake(); const double was = spread (r.excerpt()), gap = gapBetween (hits (r.in));
        r.set ("ratio", 2.5); r.set ("knee", 12); r.set ("attack", punch (r.in) > 9.0 ? 30.0 : 12.0); r.set ("release", gap > 0.0 ? std::clamp (gap * 450.0, 80.0, 500.0) : 250.0); r.set ("autorel", 70);
        r.set ("detector", 60); r.set ("schpf", 90); r.set ("automakeup", 0); r.set ("makeup", 0); r.set ("mix", 100);
        const double top = percentile (frames (r.excerpt(), 10.0), 0.97); const auto dry = r.excerpt(); const double unity = r.get ("output");
        r.search ("threshold", top - 26.0, top + 3.0, was * 0.72, [] (const Sound& s) { return spread (s); });
        auto hold = [&] (const Sound& s) { return grip (dry, s, unity).mean; }; if (hold (r.render()) > 5.0) r.search ("threshold", top - 26.0, top + 3.0, 5.0, hold); const auto out = r.render();
        const auto g = grip (dry, out, unity); const double is = spread (out); r.match ("makeup");
        return "Threshold " + r.text ("threshold") + ", release " + r.text ("release") + ". Loud-to-soft distance " + dbText (was) + " -> " + dbText (is) + ", turning down " + dbText (g.mean) + " on average. Loudness matched.";
    }
};
} // namespace xazaui
