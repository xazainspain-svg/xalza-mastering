// The job of this plug-in: THICKEN THE LOWS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "THICKEN THE LOWS", "Drives the core until the low end gets its own overtones, and stops there.", "Play bass, kick or the full mix.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.0); r.set ("mix", 0); r.set ("output", 0); r.set ("input", 0); const auto base = r.render(), low = band (base, 0.0, 250.0);
        if (rms (low) < rms (base) - 30.0) return "There is hardly any low end here. This one works on bass, kick or a full mix."; r.set ("mix", 100); double at[2] {}, high[2] {}, got[2] {};
        const int best = r.choose ("core", 2, [&] (int i) { got[i] = r.search ("input", -12.0, 18.0, -26.0, [&] (const Sound& s) { return added (low, band (s, 0.0, 250.0)); }, 5); at[i] = r.get ("input"); return high[i] = toneShift (base, r.render()); });
        r.set ("input", at[best]); r.match();
        return r.text ("core") + " core, input " + signedText (at[best]) + ": the lows carry overtones " + dbText (-got[best], 0) + " below them. Of the two cores it moves the rest of the tone least (" + dbText (high[best]) + "). Loudness matched.";
    }
};
} // namespace xazaui
