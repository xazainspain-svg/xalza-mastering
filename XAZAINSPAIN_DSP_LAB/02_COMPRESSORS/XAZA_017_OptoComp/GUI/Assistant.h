// The job of this plug-in: HOLD EVERY WORD. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "HOLD EVERY WORD", "Turns one knob until every word of the voice sits at the same distance.", "Play a verse with soft and loud words.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useWholeTake(); const auto dry = r.excerpt(); const double was = spread (dry, 200.0); r.set ("gain", 0); r.set ("mix", 100); r.set ("schpf", kind (r.in) == Kind::Bass ? 0 : 2); r.set ("mode", 0);
        const double is = r.search ("peakred", 0.0, 100.0, std::clamp (was * 0.45, 2.0, 6.0), [&] (const Sound& s) { return grip (dry, s).mean; }); r.match ("gain");
        const double now = spread (r.render(), 200.0);
        return "Peak Reduction " + r.text ("peakred") + ": " + dbText (is) + " on the loud words. Word-to-word distance " + dbText (was) + " -> " + dbText (now) + ", gain " + signedText (r.get ("gain")) + " brings it back to the same loudness.";
    }
};
} // namespace xazaui
