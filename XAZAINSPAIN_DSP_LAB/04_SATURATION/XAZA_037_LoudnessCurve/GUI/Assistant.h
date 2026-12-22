// The job of this plug-in: LOUDER, SAME PEAK. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LOUDER, SAME PEAK", "Raises the loudness and leaves the peak exactly where it was.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double p = peak (r.in), was = loudness (dry);
        if (p > 0.5) return "The track already peaks at " + signedText (p) + ", over full scale. Turn it down to 0 dB first and I will win the loudness back."; r.set ("clip", 1);
        r.set ("input", std::min (12.0, -p)); r.set ("output", std::clamp (p, -12.0, 0.0));
        if (p < -12.0) return "The track peaks at " + dbText (p) + ". Raise it first; this works best with peaks above -12 dB.";
        const double is = r.search ("effect", 0.0, 100.0, was + 3.0, [] (const Sound& s) { return loudness (s); }); const auto out = r.render();
        return "Effect " + r.text ("effect") + ": " + signedText (is - was) + " louder (" + String (was, 1) + " -> " + String (is, 1) + " LUFS) while the peak goes from " + dbText (peak (dry)) + " to " + dbText (peak (out)) + ".";
    }
};
} // namespace xazaui
