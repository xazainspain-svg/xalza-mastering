// The job of this plug-in: DOUBLE, MONO-SAFE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "DOUBLE, MONO-SAFE", "Finds the delay that thickens a track in stereo and hollows it least in mono.", "Play the voice, synth or guitar.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto mono = dry.mid(); r.set ("mix", 50); r.set ("width", 100); r.set ("output", 0); double best = 1.0e9, at = 8, worst = 0;
        for (double d : { 5.0, 9.0, 13.0, 17.0, 22.0, 27.0 }) { r.set ("delay", d); const double c = toneShift (mono, r.render().mid()); worst = std::max (worst, c); if (c < best) { best = c; at = d; } }
        r.set ("delay", at);
        const double was = width (dry); const double is = r.search ("mix", 0.0, 70.0, std::max (-8.0, was + 2.0), [] (const Sound& s) { return width (s); }); r.match();
        const double mix = toneShift (mono, r.render().mid());
        return "Delay " + r.text ("delay") + ", mix " + r.text ("mix") + ". Sides against centre: " + (was < -50.0 ? String ("mono") : dbText (was)) + " -> " + dbText (is) + ". In mono the tone moves " + dbText (mix) + " per band; the worst delay I tried moved it " + dbText (worst) + ".";
    }
};
} // namespace xazaui
