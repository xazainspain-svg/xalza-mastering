// The job of this plug-in: NAME WHAT I SEE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "NAME WHAT I SEE", "Reads the spectrum for you: lowest note, the peaks that stick out and how dark or bright it is.", "Play the track.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in, 14); double sx = 0, sy = 0, sxx = 0, sxy = 0, n = 0;
        for (double f = 60.0; f < 12000.0; f *= 1.2599) { const double x = std::log2 (f), y = sp.around (f) - db (f); sx += x; sy += y; sxx += x * x; sxy += x * y; ++n; }
        const double k = -(n * sxy - sx * sy) / (n * sxx - sx * sx); r.set ("slope", k); r.set ("longterm", 1); r.set ("peakhold", 1); r.set ("channel", 4); r.set ("smoothing", 3); r.set ("fft", 2);
        const double low = tone (r.in, 26.0, 250.0); const auto b = bumps (sp, 100.0, 12000.0, 4.0, 3); String t;
        for (const auto& x : b) t << (t.isEmpty() ? "" : ", ") << hzText (x.hz) << " (" << note (x.hz) << ") " << signedText (x.excess, 0);
        return (low > 0.0 ? "Strongest low note " + note (low) + ", " + hzText (low) + ". " : String ("No clear low note. ")) + (t.isEmpty() ? String ("Nothing sticks out") : "Sticking out: " + t) + ". It falls " + String (k, 1) + " dB per octave" + (k < 3.5 ? " (bright)" : k > 5.8 ? " (dark)" : " (balanced)") + "; the display slope now matches, so your mix reads flat.";
    }
};
} // namespace xazaui
