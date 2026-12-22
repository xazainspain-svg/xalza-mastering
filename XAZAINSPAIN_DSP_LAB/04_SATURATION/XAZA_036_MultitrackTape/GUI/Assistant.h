// The job of this plug-in: LINE UP THE MACHINE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LINE UP THE MACHINE", "Sets the recording level the way a studio would, so the tape works where it sounds right.", "Play the loudest part.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double vu = percentile (frames (r.excerpt(), 300.0), 0.9), gain = std::clamp (-18.0 - vu, -12.0, 18.0), was = crest (r.excerpt());
        const bool low = spectrum (r.in).level (20.0, 120.0) > spectrum (r.in).total() - 4.0;
        r.set ("input", gain); r.set ("speed", low ? 1 : 2); r.set ("calibration", was > 15.0 ? 2 : 1); r.set ("mix", 100); r.set ("output", 0); r.match(); const double is = crest (r.render());
        return "Your loud parts read " + dbText (vu + 18.0) + " VU (0 VU = -18 dBFS), so the input moves " + signedText (gain) + ". " + r.text ("speed") + (low ? " for the low end" : " for the detail") + ", calibration " + r.text ("calibration") + ". Peaks over the body: " + dbText (was) + " -> " + dbText (is) + ".";
    }
};
} // namespace xazaui
