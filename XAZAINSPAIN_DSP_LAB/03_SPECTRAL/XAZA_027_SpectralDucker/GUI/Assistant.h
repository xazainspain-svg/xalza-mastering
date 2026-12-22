// The job of this plug-in: FIT THEM TOGETHER. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FIT THEM TOGETHER", "Two sounds that fight: this one ducks only in the shared zone and returns in the rhythm of the other.", "Put it on the sound that must yield, send the leader (kick, voice) to the sidechain.", 8.0, true };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto g = spectrum (r.side), m = spectrum (r.in); double lo = 0, hi = 0, top = -200.0; for (double f = 30.0; f < 16000.0; f *= 1.2599) top = std::max (top, g.around (f));
        for (double f = 30.0; f < 16000.0; f *= 1.2599) if (g.around (f) > top - 20.0 && m.around (f) > m.total() - 40.0) { if (lo == 0.0) lo = f; hi = f; }
        if (lo == 0.0) return "These two sounds do not share any zone. There is nothing to clear."; const double gap = gapBetween (hits (r.side)); r.set ("low", lo / 1.2); r.set ("high", hi * 1.2);
        r.set ("attack", 5); r.set ("release", gap > 0.0 ? std::clamp (gap * 400.0, 40.0, 400.0) : 180.0); r.set ("range", 12); r.set ("mix", 100);
        r.set ("threshold", std::clamp (rms (r.side) - 28.0, -80.0, 0.0));
        const auto dry = r.excerpt(); const auto on = present (r.sideExcerpt()); const double a = std::max (lo, 25.0), b = std::max (hi, a * 1.3), ref = levelWhere (dry, a, b, on);
        const double is = r.search ("amount", 0.0, 100.0, 5.0, [&] (const Sound& s) { return ref - levelWhere (s, a, b, on); });
        const double back = levelWhere (dry, a, b, on, false) - levelWhere (r.render(), a, b, on, false);
        return "They collide from " + hzText (lo) + " to " + hzText (hi) + ". Amount " + r.text ("amount") + " opens " + dbText (is) + " there while the leader sounds and " + dbText (std::max (0.0, back)) + " when it does not; release " + r.text ("release") + ".";
    }
};
} // namespace xazaui
