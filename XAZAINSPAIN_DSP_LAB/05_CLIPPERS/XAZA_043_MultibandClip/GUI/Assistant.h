// The job of this plug-in: LOUD KICK, CLEAN VOICE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LOUD KICK, CLEAN VOICE", "Clips the lows and highs of the beat and hardly touches the middle, where the voice lives.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.set ("final", 0); r.set ("output", 0); r.set ("knee", 40); r.set ("xoLow", 140); r.set ("xoHigh", 3500); r.set ("input", 0);
        const double a[] = { 0, 140, 3500 }, b[] = { 140, 3500, 0 }, goal[] = { 3.0, 1.2, 2.5 }; for (int i = 1; i <= 3; ++i) { r.set ("d" + String (i), 0); r.set ("c" + String (i), 0); }
        const auto base = r.render(); String list; const char* n[] = { "lows ", "middle ", "highs " };
        double tops[3]; for (int i = 0; i < 3; ++i) tops[i] = peak (band (base, a[i], b[i])); auto dirt = [&] (const Sound& s) { return added (band (base, 250.0, 3000.0), band (s, 250.0, 3000.0)); };
        for (double much : { 2.4, 1.8, 1.4, 1.0 }) { for (int i = 0; i < 3; ++i) { const double c = tops[i] - much * goal[i]; r.set ("c" + String (i + 1), std::clamp (c, -12.0, 0.0)); r.set ("d" + String (i + 1), 0); } if (dirt (r.render()) < -26.0) break; }
        const auto out = r.render(); for (int i = 0; i < 3; ++i) list << (i > 0 ? ", " : "") << n[i] << dbText (std::max (0.0, tops[i] - r.get ("c" + String (i + 1))));
        const double p = peak (out), was = peak (base); r.set ("final", 1); r.set ("finalCeiling", std::clamp (p, -12.0, 0.0));
        return "Clipped per band: " + list + ". The whole track peaks " + dbText (std::max (0.0, was - p)) + " lower, and the middle keeps its distortion " + dbText (-dirt (out), 0) + " below the voice.";
    }
};
} // namespace xazaui
