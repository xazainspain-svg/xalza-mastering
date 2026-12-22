// The job of this plug-in: EVEN LEFT AND RIGHT. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "EVEN LEFT AND RIGHT", "Corrects a stereo recording or sample whose two sides do not have the same tone.", "Play the stereo track.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        if (width (r.in) < -45.0) return "Both sides are identical, so there is nothing to even out.";
        if (correlation (r.in) < 0.15 && width (r.in) > -3.0) return "Left and right carry different parts, not two sides of one sound. I left them alone.";
        const auto l = spectrum (r.in.left()), rt = spectrum (r.in.right()); struct Zone { const char* freq; const char* gain; const char* q; double f0, f1, centre; };
        const Zone zones[] = { { "LowFreq", "LowGain", "LowQ", 50, 220, 100 }, { "MidFreq", "MidGain", "MidQ", 300, 1300, 630 }, { "HighFreq", "HighGain", "HighQ", 1800, 6000, 3150 }, { "HsFreq", "HsGain", "", 8000, 15000, 8000 } };
        double worst = 0; r.set ("channels", 1);
        for (const auto& z : zones)
        {
            const double d = l.level (z.f0, z.f1) - rt.level (z.f0, z.f1), half = 0.5 * std::round (std::clamp (d, -8.0, 8.0) * 0.5 / 0.5); worst = std::max (worst, std::abs (d));
            for (const char* side : { "a", "b" })
            {
                r.set (side + String (z.freq), r.nearest (side + String (z.freq), z.centre)); r.set (side + String (z.gain), side[0] == 'a' ? -half : half); if (z.q[0] != 0) r.set (side + String (z.q), 1);
            }
        }
        if (worst < 0.7) return "Left and right already agree within " + dbText (worst) + ". Nothing to correct.";
        const auto out = r.render(); const auto a = spectrum (out.left()), b = spectrum (out.right()); double left = 0;
        for (const auto& z : zones) left = std::max (left, std::abs (a.level (z.f0, z.f1) - b.level (z.f0, z.f1)));
        return "The two sides differed by up to " + dbText (worst) + ". Side A (left) and side B (right) now meet halfway: " + dbText (left) + " apart at most.";
    }
};
} // namespace xazaui
