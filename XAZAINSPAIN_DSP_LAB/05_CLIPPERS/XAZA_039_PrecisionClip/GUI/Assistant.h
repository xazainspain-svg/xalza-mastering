// The job of this plug-in: SHAVE THE PEAKS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SHAVE THE PEAKS", "Takes as much peak as it can before the clipping can be heard, for more level at the limiter.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.0); r.set ("match", 0); r.set ("mix", 100); r.set ("output", 0); r.set ("input", -12.0); const double c = r.get ("ceiling"); const auto base = r.render();
        const double was = loudness (r.excerpt()), p = peak (r.excerpt()), room = c - p;
        const double is = r.search ("input", std::max (-12.0, room), std::min (24.0, room + 12.0), -36.0, [&] (const Sound& s) { return added (base, s); }); const auto out = r.render();
        return "Input " + signedText (r.get ("input")) + ": the clipper shaves " + dbText (std::max (0.0, p + r.get ("input") - c)) + " off the peaks and its distortion stays " + dbText (-is, 0) + " below the music. Loudness " + String (was, 1) + " -> " + String (loudness (out), 1) + " LUFS, ceiling " + r.text ("ceiling") + ".";
    }
};
} // namespace xazaui
