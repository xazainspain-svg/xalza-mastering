// The job of this plug-in: FIND THE SWEET SPOT. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FIND THE SWEET SPOT", "Searches between soft and hard clipping for the most loudness at the same cleanness.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.0); const auto dry = r.excerpt(); r.set ("match", 0); r.set ("output", 0); r.set ("mix", 100); const double kept = r.get ("ceiling");
        if (peak (dry) > kept - 0.5) r.set ("ceiling", std::min (0.0, kept)); double best = -200.0, morph = 0, drive = 0, got = 0; const double was = loudness (dry), room = r.get ("ceiling") - peak (dry);
        for (double m : { 0.0, 25.0, 50.0, 75.0, 100.0 }) { r.set ("morph", m); const double h = r.search ("drive", 0.0, std::min (24.0, std::max (0.0, room) + 12.0), -34.0, [&] (const Sound& s) { return added (dry, s); }, 5); const double l = loudness (r.render()) - 0.5 * std::max (0.0, h + 34.0); if (l > best) { best = l; morph = m; drive = r.get ("drive"); got = h; } }
        r.set ("morph", morph); r.set ("drive", drive); const double is = loudness (r.render());
        return "Morph " + r.text ("morph") + " with drive " + r.text ("drive") + ": " + String (was, 1) + " -> " + String (is, 1) + " LUFS with distortion " + dbText (-got, 0) + " below the music. No other point of the five I tried is louder at that cleanness.";
    }
};
} // namespace xazaui
