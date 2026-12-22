// The job of this plug-in: SLOW HAND, FAST HAND. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SLOW HAND, FAST HAND", "Finds how much the slow stage should hold, so the fast one only meets the real peaks.", "Play the loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double was = loudness (dry), hit = punch (dry), room = std::max (0.0, r.get ("ceiling") - peak (dry)); const double bpm = tempo (r.in);
        r.set ("slow", bpm > 0.0 ? std::clamp (60000.0 / bpm, 200.0, 1200.0) : 500.0); r.set ("auto", 60); double best = 1.0e9, head = 2, in = 0, loss = 0;
        for (double h : { 0.5, 1.5, 3.0, 4.5 }) { r.set ("headroom", h); r.search ("input", 0.0, 24.0, was + room + 3.0, [] (const Sound& s) { return loudness (s); }, 5); const auto s = r.render(); const double l = hit - punch (s), cost = 0.4 * (added (dry, s) + 40.0) + std::max (0.0, l); if (cost < best) { best = cost; head = h; in = r.get ("input"); loss = l; } }
        r.set ("headroom", head); r.set ("input", in); const double is = loudness (r.render());
        return "Headroom " + dbText (head) + " sounds cleanest of four tries at the same loudness: " + String (was, 1) + " -> " + String (is, 1) + " LUFS, hits " + (loss < 0.1 ? String ("intact") : dbText (loss) + " softer") + (bpm > 0.0 ? ". The slow stage breathes with " + num (bpm, 0) + " BPM." : String ("."));
    }
};
} // namespace xazaui
