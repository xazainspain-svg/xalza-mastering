// The job of this plug-in: OPEN THE TOP. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "OPEN THE TOP", "Adds as much air as the sound lacks and picks the air frequency that wakes the S sounds least.", "Play the voice or the mix.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in); const Balance was (sp); const double d = was.at (9500.0, 16000.0);
        if (d > 1.5) return "The top is already " + dbText (d) + " over a typical finished mix. More air would only add hiss.";
        const auto dry = spectrum (r.excerpt()); const double goal = std::clamp (0.7 * (1.5 - d), 1.5, 6.0);
        auto rise = [&] (const Sound& s, double a, double b) { return spectrum (s).level (a, b) - dry.level (a, b); }; double best = 1.0e9, air = 0; int freq = 4;
        r.set ("output", 0);
        for (int i = 2; i <= 5; ++i) { r.set ("airFreq", i); r.search ("air", 0.0, 15.0, goal, [&] (const Sound& s) { return rise (s, 10000.0, 16000.0); }, 4); const auto out = r.render(); const double cost = rise (out, 4500.0, 7500.0) + 3.0 * std::abs (rise (out, 10000.0, 16000.0) - goal); if (cost < best) { best = cost; air = r.get ("air"); freq = i; } }
        r.set ("airFreq", freq); r.set ("air", air); const auto out = r.render(); const double got = rise (out, 10000.0, 16000.0), s = rise (out, 4500.0, 7500.0); r.match();
        return "Air " + r.text ("airFreq") + " at " + String (air, 1) + ": " + signedText (got) + " above 10 kHz and only " + signedText (s) + " where the S sounds are. Loudness unchanged.";
    }
};
} // namespace xazaui
