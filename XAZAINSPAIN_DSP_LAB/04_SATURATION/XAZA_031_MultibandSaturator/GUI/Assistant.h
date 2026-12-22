// The job of this plug-in: EVEN HEAT. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "EVEN HEAT", "Heats every band by the same amount, so the bass does not eat all the saturation.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.0); r.set ("bands", 1); r.set ("xo1", 150); r.set ("xo2", 2500); r.set ("mix", 100); r.set ("levelcomp", 1); r.set ("output", 0);
        for (int b = 1; b <= 3; ++b) { const String p = "b" + String (b) + "_"; r.set (p + "on", 1); r.set (p + "solo", 0); r.set (p + "drive", 0); r.set (p + "mix", 0); r.set (p + "trim", 0); }
        const auto base = r.render(); const double e[] = { 0, 130, 2800, 0 }; const double e2[] = { 140, 2200, 0 }; String list; double worst = -100.0, least = 0.0;
        for (int b = 0; b < 3; ++b) { const auto own = band (base, e[b], e2[b]); if (rms (own) < rms (base) - 45.0) { list << (b > 0 ? " / " : "") << "-"; continue; } const String id = "b" + String (b + 1) + "_mix"; r.set (id, 100); const double h = r.search ("b" + String (b + 1) + "_drive", 0.0, 36.0, -27.0, [&] (const Sound& s) { return added (own, band (s, e[b], e2[b])); }, 5); r.set (id, 0); worst = std::max (worst, h); least = std::min (least, h); list << (b > 0 ? " / " : "") << String (r.get ("b" + String (b + 1) + "_drive"), 1); }
        for (int b = 1; b <= 3; ++b) r.set ("b" + String (b) + "_mix", 100); r.match();
        return "Drive " + list + " dB for lows, mids and highs: each band gets its own warmth, " + num (-worst, 0) + (worst - least > 1.5 ? " to " + num (-least, 0) : String()) + " dB below its level. Loudness matched.";
    }
};
} // namespace xazaui
