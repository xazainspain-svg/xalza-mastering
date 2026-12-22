// The job of this plug-in: GONE BY THE NEXT HIT. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "GONE BY THE NEXT HIT", "Times the plate so each tail is out of the way when the next hit lands.", "Play the snare, clap or drums.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto h = hits (r.in); if (h.size() < 3) return "I need a few clear hits. Play the snare or the drums."; const double gap = gapBetween (h);
        r.set ("decay", std::clamp (gap * 60.0 / 24.0, 0.3, 8.0)); r.set ("plate", gap < 0.4 ? 1 : 0); r.set ("predelay", std::clamp (gap * 30.0, 0.0, 25.0)); r.set ("lowCut", 180); r.set ("bass", 0.7);
        const double mix = r.get ("mix"); r.set ("mix", 100); const auto wet = r.render(); double left = 0; int n = 0; const auto e = frames (wet, 10.0);
        for (size_t i = 1; i < h.size(); ++i) { const int a = (int) ((h[i - 1] - r.bestFrom) * 100.0), b = (int) ((h[i] - r.bestFrom) * 100.0) - 2; if (a < 0 || b >= (int) e.size() || b < a + 6) continue; double top = -200.0; for (int k = a; k < b; ++k) top = std::max (top, e[(size_t) k]); left += top - e[(size_t) b]; ++n; }
        r.set ("mix", mix);
        return "A hit every " + msText (gap * 1000.0) + ". " + r.text ("plate") + " plate, decay " + r.text ("decay") + (n > 0 ? ": when the next hit lands the tail has fallen " + dbText (left / n, 0) : String()) + ". Lows below 180 Hz stay out of the plate.";
    }
};
} // namespace xazaui
