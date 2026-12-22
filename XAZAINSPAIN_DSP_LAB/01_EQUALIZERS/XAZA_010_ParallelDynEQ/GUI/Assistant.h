// The job of this plug-in: MAKE ROOM FOR THE VOICE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "MAKE ROOM FOR THE VOICE", "The music steps back only while the voice sings, and only where the voice needs it.", "Put it on the music, send the voice to the sidechain and play.", 10.0, true };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto v = spectrum (r.side), m = spectrum (r.in); struct Zone { double hz, need; }; std::vector<Zone> z; double top = -200.0;
        for (double f = 250.0; f < 7000.0; f *= 1.414) top = std::max (top, v.around (f, 0.5));
        for (double f = 250.0; f < 7000.0; f *= 1.414) if (const double a = v.around (f, 0.5); a > top - 22.0) z.push_back ({ f, std::min (0.0, a - top) * 0.4 + (m.around (f, 0.5) - a) });
        std::sort (z.begin(), z.end(), [] (const Zone& a, const Zone& b) { return a.need > b.need; }); String list; int n = 0; std::vector<double> used;
        for (const auto& a : z)
        {
            bool apart = true; for (double u : used) apart = apart && std::abs (std::log2 (a.hz / u)) > 0.9; if (! apart || n == 3) continue; used.push_back (a.hz); const String b = "b" + String (3 + n++);
            const double thr = percentile (sounding (frames (band (r.side, a.hz / 1.4, a.hz * 1.4), 30.0), 30.0), 0.35) - 6.0;
            for (const auto& [what, x] : { std::pair ("Type", 0.0), std::pair ("Freq", a.hz), std::pair ("Gain", 0.0), std::pair ("Q", 0.9), std::pair ("Route", 0.0), std::pair ("Thr", thr), std::pair ("Ratio", 4.0), std::pair ("Range", -5.0), std::pair ("Att", 8.0), std::pair ("Rel", 180.0), std::pair ("Sc", 1.0), std::pair ("Solo", 0.0), std::pair ("Dyn", 1.0), std::pair ("On", 1.0) }) r.set (b + what, x);
            list << (n > 1 ? ", " : "") << hzText (a.hz);
        }
        const auto dry = r.excerpt(), out = r.render(); const auto on = present (r.sideExcerpt()); const double f = used[0];
        const double sung = levelWhere (out, f / 1.3, f * 1.3, on) - levelWhere (dry, f / 1.3, f * 1.3, on);
        return "The voice opens a gap in the music at " + list + ": " + signedText (sung) + " at " + hzText (f) + " while it sings. When it stops, the music comes back in 0.2 s.";
    }
};
} // namespace xazaui
