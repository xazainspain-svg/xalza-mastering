// The job of this plug-in: TAME THE LOUD NOTES. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "TAME THE LOUD NOTES", "Finds the zones that jump out only now and then and holds them only at those moments.", "Play the whole phrase.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        struct Zone { double hz, jump, thr; }; std::vector<Zone> z; double top = -200.0;
        for (double f = 90.0; f < 9000.0; f *= 1.587) { const auto e = sounding (frames (band (r.in, f / 1.3, f * 1.3), 40.0), 40.0); if (e.size() < 10) continue; z.push_back ({ f, percentile (e, 0.96) - percentile (e, 0.55), percentile (e, 0.72) }); top = std::max (top, percentile (e, 0.96)); }
        z.erase (std::remove_if (z.begin(), z.end(), [&] (const Zone& a) { return a.thr < top - 32.0 || a.jump < 4.0; }), z.end());
        std::sort (z.begin(), z.end(), [] (const Zone& a, const Zone& b) { return a.jump > b.jump; }); String list; int n = 0; std::vector<double> used;
        for (const auto& a : z)
        {
            bool apart = true; for (double u : used) apart = apart && std::abs (std::log2 (a.hz / u)) > 0.9; if (! apart || n == 3) continue; used.push_back (a.hz);
            const String b = "b" + String (3 + n++);
            for (const auto& [what, v] : { std::pair ("Type", 0.0), std::pair ("Freq", a.hz), std::pair ("Gain", 0.0), std::pair ("Q", 1.3), std::pair ("Route", 0.0), std::pair ("Thr", a.thr), std::pair ("Ratio", 3.0), std::pair ("Range", -std::clamp (a.jump * 0.7, 3.0, 8.0)), std::pair ("Att", a.hz < 250.0 ? 20.0 : 8.0), std::pair ("Rel", 140.0), std::pair ("Dyn", 1.0), std::pair ("On", 1.0) }) r.set (b + what, v);
            list << (n > 1 ? ", " : "") << hzText (a.hz) << " (jumps " << dbText (a.jump, 0) << ")";
        }
        if (n == 0) return "No zone jumps out: the tone stays steady through the phrase.";
        const double was = percentile (frames (band (r.excerpt(), used[0] / 1.3, used[0] * 1.3), 40.0), 0.97), now = percentile (frames (band (r.render(), used[0] / 1.3, used[0] * 1.3), 40.0), 0.97);
        return "Bands 3 to " + String (2 + n) + " wait at " + list + ". Loudest moment at " + hzText (used[0]) + ": " + signedText (now - was) + "; the rest stays flat.";
    }
};
} // namespace xazaui
