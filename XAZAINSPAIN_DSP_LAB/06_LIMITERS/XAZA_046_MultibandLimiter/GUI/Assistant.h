// The job of this plug-in: STOP THE BASS PUMPING. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "STOP THE BASS PUMPING", "Holds the bass in its own band, so a loud 808 no longer pulls the whole mix down.", "Play the part with the heaviest bass.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); for (int i = 1; i <= 4; ++i) r.set ("t" + String (i), 0); r.set ("x1", 120); r.set ("r1", 200); r.set ("frel", 60); const double room = r.get ("ceiling") - peak (dry);
        const double was = loudness (dry), loud = r.search ("input", 0.0, 24.0, was + std::max (0.0, room) + 3.0, [] (const Sound& s) { return loudness (s); }, 5);
        auto pump = [&] (const Sound& s) { const auto a = frames (band (dry, 700.0, 7000.0), 20.0), b = frames (band (s, 700.0, 7000.0), 20.0); std::vector<double> g; const double top = percentile (a, 0.9); for (size_t i = 0; i < a.size(); ++i) if (a[i] > top - 25.0) g.push_back (b[i] - a[i]); return percentile (g, 0.95) - percentile (g, 0.05); };
        const auto open = r.render(); const double before = pump (open), low = rms (band (open, 0.0, 120.0)); double best = 1.0e9, at = 0, now = before;
        const double start = percentile (frames (band (dry, 0.0, 120.0), 10.0), 0.99) + r.get ("input");
        for (double d : { 24.0, 1.0, -1.0, -3.0, -5.0 }) { r.set ("t1", std::clamp (start + d, -24.0, 0.0)); const auto s = r.render(); const double p = pump (s), cost = p + 0.6 * std::max (0.0, low - rms (band (s, 0.0, 120.0)) - 1.0); if (cost < best - 0.05) { best = cost; at = r.get ("t1"); now = p; } }
        r.set ("t1", at);
        return "At " + String (loud, 1) + " LUFS the bass moved voices and guitars by " + dbText (before) + ". With the low band held at " + dbText (at) + " it is " + dbText (now) + (now > before - 0.3 ? (before < 2.0 ? ". There was hardly any pumping to remove." : ". The bass is not what moves it: lower Input a little.") : ". Raise Input from here if you want it louder.");
    }
};
} // namespace xazaui
