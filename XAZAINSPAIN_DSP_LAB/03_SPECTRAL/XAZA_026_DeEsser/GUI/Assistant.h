// The job of this plug-in: CATCH ONLY THE S. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "CATCH ONLY THE S", "Finds the exact frequency of the S sounds and a threshold that leaves every other letter alone.", "Play a verse of the voice.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto all = sibilance (r.in); if (all.share < 0.01) return "I hear no hard S sounds in this passage. If there are some, play the part where they hurt."; r.set ("mode", 0); r.set ("detect", 1);
        r.set ("freq", all.hz); r.set ("width", 1.2); r.set ("ratio", 5); r.set ("range", 8); r.set ("release", 60);
        const auto on = all.on; const double a = all.hz / 1.4, b = std::min (18000.0, all.hz * 1.4), ref = levelWhere (r.in, a, b, on), rest = levelWhere (r.in, a, b, on, false);
        auto drop = [&] (const Sound& s) { return ref - levelWhere (s, a, b, on); };
        double is = 0; { double lo = -50.0, hi = 0.0; for (int i = 0; i < 6; ++i) { const double m = 0.5 * (lo + hi); r.set ("threshold", m); is = drop (r.renderAll()); if (is > 5.0) lo = m; else hi = m; } }
        const double other = rest - levelWhere (r.renderAll(), a, b, on, false);
        return "The S sounds sit at " + hzText (all.hz) + " and fill " + num (all.share * 100.0, 0) + " % of the time. Threshold " + r.text ("threshold") + " takes " + dbText (is) + " off them and " + dbText (std::max (0.0, other)) + " off everything else.";
    }
};
} // namespace xazaui
