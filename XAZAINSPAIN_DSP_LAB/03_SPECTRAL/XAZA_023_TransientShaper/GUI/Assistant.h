// The job of this plug-in: TIGHTEN THE HITS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "TIGHTEN THE HITS", "Gives the hits more front and stops their tails from running into the next one.", "Play the drums.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto h = hits (r.in); if (h.size() < 3) return "I need a few clear hits. Play a drum loop or a percussive part.";
        const double gap = gapBetween (h) * 1000.0, was = punch (dry);
        auto tail = [] (const Sound& s) { const auto e = sounding (frames (s, 5.0), 50.0); return percentile (e, 0.3) - percentile (e, 0.97); }; const double ring = tail (dry); r.set ("sustain", 0);
        r.set ("attack", 0); r.set ("sustime", std::clamp (gap * 0.8, 60.0, 800.0)); r.set ("atktime", 8); r.set ("output", 0); r.set ("mix", 100);
        r.search ("attack", 0.0, 70.0, was + 1.5, [] (const Sound& s) { return punch (s); }, 5); const double is = r.search ("sustain", -80.0, 0.0, ring - 4.0, tail, 5); const double now = punch (r.render());
        r.match();
        return "Hits every " + msText (gap) + ". Attack " + r.text ("attack") + ", sustain " + r.text ("sustain") + ": the hits stand out " + signedText (now - was) + " more and what rings between them drops " + dbText (ring - is) + ".";
    }
};
} // namespace xazaui
