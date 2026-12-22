// The job of this plug-in: WIDE, STILL MONO-SAFE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "WIDE, STILL MONO-SAFE", "Opens a narrow sound to a set width and checks that the mono sum has not changed.", "Play the mono or narrow track.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double was = width (dry); if (was > -7.0) return "This sound is already wide (sides " + dbText (-was) + " below the centre). More would hollow out the middle.";
        const bool sharp = kind (r.in) == Kind::Drums || punch (r.in) > 10.0; r.set ("mode", sharp ? 1 : 0); r.set ("delay", sharp ? 12 : 14); r.set ("lowcut", 250); r.set ("width", 100); r.set ("output", 0);
        const double is = r.search ("amount", 0.0, 100.0, std::max (-9.0, was + 3.0), [] (const Sound& s) { return width (s); }); const double mono = rms (r.render().mid()) - rms (dry.mid());
        return "Amount " + r.text ("amount") + " in " + r.text ("mode") + (sharp ? " (the hits stay sharp)" : " (fuller on sustained sounds)") + ". Sides against centre: " + (was < -50.0 ? String ("mono") : dbText (was)) + " -> " + dbText (is) + ". The mono sum changes " + dbText (std::abs (mono), 2) + ", and the bass stays in the middle.";
    }
};
} // namespace xazaui
