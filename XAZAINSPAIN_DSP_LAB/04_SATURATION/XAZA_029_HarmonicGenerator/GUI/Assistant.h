// The job of this plug-in: BASS ON SMALL SPEAKERS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "BASS ON SMALL SPEAKERS", "Adds the overtones that let a phone suggest a bass it cannot play.", "Play the 808, bass or kick.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double f = tone (r.in, 26.0, 130.0); if (f <= 0.0) return "I hear no bass note below 130 Hz to make audible."; const auto dry = r.excerpt();
        const double a = std::max (150.0, 1.7 * f), b = 700.0, was = band (dry, a, b).size() > 0 ? rms (band (dry, a, b)) : -100.0, low = percentile (frames (band (dry, 0.0, 200.0), 10.0), 0.95);
        r.set ("route", 0); r.set ("focusLow", 20); r.set ("focusHigh", 200); r.set ("mix", 100); r.set ("output", 0); r.set ("drive", std::clamp (-(low + 3.0), -12.0, 24.0));
        const double goal = kind (r.in) == Kind::Bass ? 6.0 : 2.0; double is = 0, g = -40.0;
        for (; g <= -8.0; g += 3.0) { r.set ("h2", g); r.set ("h3", g - 1.0); r.set ("h4", g - 6.0); r.set ("h5", g - 10.0); is = rms (band (r.render(), a, b)) - was; if (is >= goal) break; } r.match();
        return "Bass note " + note (f) + " (" + hzText (f) + "). Harmonics 2 to 5 now sound " + signedText (is) + " louder between " + hzText (a) + " and 700 Hz, the range a phone does play. The bass itself is untouched.";
    }
};
} // namespace xazaui
