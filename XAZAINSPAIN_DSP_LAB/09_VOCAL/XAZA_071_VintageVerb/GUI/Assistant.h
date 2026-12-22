// The job of this plug-in: BIG HALL, NO MUD. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "BIG HALL, NO MUD", "Keeps the size of the hall and shortens only the lows that would cloud your track.", "Play the track you send to the hall.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double mix = r.get ("mix"), mid = r.get ("midDecay"); const auto sp = spectrum (r.in, 13); const double body = std::clamp (sp.edge (0.35) * 1.6, 180.0, 400.0);
        r.set ("crossover", body); r.set ("mix", 100); auto mud = [&] (const Sound& s) { const auto x = spectrum (s, 12); return x.level (90.0, body) - x.level (body * 1.4, 4000.0); };
        const double own = mud (dry), was = mud (r.render());
        const double is = r.search ("bassDecay", 0.3, std::max (0.6, mid * 1.2), std::min (was, own) - 2.5, mud); r.set ("mix", mix);
        return "Lows below " + r.text ("crossover") + " now last " + r.text ("bassDecay") + " and the rest keeps its " + r.text ("midDecay") + ". Low weight of the tail: " + signedText (was - own) + " against the dry track before, " + signedText (is - own) + " now.";
    }
};
} // namespace xazaui
