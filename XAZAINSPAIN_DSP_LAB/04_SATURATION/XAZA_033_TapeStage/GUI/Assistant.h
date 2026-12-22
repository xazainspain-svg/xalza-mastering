// The job of this plug-in: ROUND THE PEAKS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "ROUND THE PEAKS", "Pushes into the tape until the sharpest peaks round off, then returns to your level.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.5); const auto dry = r.excerpt(); const double was = crest (dry); r.set ("mix", 100); r.set ("output", 0); r.set ("bias", 1); r.set ("input", -12.0); double shift[2] {};
        const int best = r.choose ("speed", 2, [&] (int i) { return shift[i] = toneShift (dry, r.render()); });
        const double is = r.search ("input", -12.0, 18.0, was - 2.5, [] (const Sound& s) { return crest (s); }); juce::ignoreUnused (best);
        if (is > was - 0.5) { r.set ("input", 0); return "These peaks are already round (" + dbText (was) + " over the body), so tape has nothing to shave. Input stays at 0 dB, for colour only."; } r.match();
        return "Input " + signedText (r.get ("input")) + " at " + r.text ("speed") + " (the speed that keeps your tone best). Peaks over the body: " + dbText (was) + " -> " + dbText (is) + ", so you gain " + dbText (std::max (0.0, was - is)) + " of headroom without a limiter.";
    }
};
} // namespace xazaui
