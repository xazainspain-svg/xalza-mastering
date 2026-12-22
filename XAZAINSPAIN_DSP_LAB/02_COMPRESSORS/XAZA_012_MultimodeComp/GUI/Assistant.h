// The job of this plug-in: PICK THE MODE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "PICK THE MODE", "Tries Clean, Program and Smooth at the same amount of compression and keeps the most natural one.", "Play the busiest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double top = percentile (frames (dry, 10.0), 0.97), hit = punch (dry); double thr[3] {}, cost[3] {}, moved[3] {}; r.set ("output", 0); r.set ("mix", 100);
        const int best = r.choose ("mode", 3, [&] (int i) { r.search ("threshold", top - 24.0, std::min (0.0, top + 3.0), 2.5, [&] (const Sound& s) { return grip (dry, s).mean; }, 5); thr[i] = r.get ("threshold"); const auto out = r.render(); moved[i] = toneShift (dry, out); return cost[i] = 2.0 * moved[i] + std::abs (punch (out) - hit) + 0.2 * std::max (0.0, added (dry, out) + 40.0); });
        r.set ("threshold", thr[best]); r.match(); const char* n[] = { "Clean", "Program", "Smooth" }; const int worst = (int) (std::max_element (cost, cost + 3) - cost);
        return String (n[best]) + " wins on this material: at 2.5 dB of compression it moves the tone " + dbText (moved[best], 2) + " per band and keeps the hits" + (worst != best && cost[worst] > cost[best] + 0.1 ? String ("; ") + n[worst] + " changed the sound most" : String ("; the three are nearly the same here")) + ". Threshold " + r.text ("threshold") + ".";
    }
};
} // namespace xazaui
